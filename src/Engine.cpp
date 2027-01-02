// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "LegacyRandom.h"
#include "ReferenceControls.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace apflex
{
namespace
{
constexpr double tau = 6.283185307179586;
constexpr std::array<float, 3> timing {1.f, 2.f / 3.f, 1.5f};

float interpolate(float a, float b, float t) { return a + (b - a) * t; }
double wrap(double x) { return x - std::floor(x); }

bool isSvfHq(int type) { return type == 15 || type == 21 || type == 27; }
bool isK20Hq(int type) { return type == 16 || type == 22 || type == 28; }
bool isWaveshaper(int type) { return type >= 12 && type <= 14; }
bool isFourthOrderLadder(int type) { return type == 19 || type == 20 || type == 25 || type == 26; }
bool isTwoPoleLadder(int type) { return type == 17 || type == 18 || type == 29 || type == 30; }
bool isLadderMode(int type)
{
    return isFourthOrderLadder(type) || isTwoPoleLadder(type)
        || type == 23 || type == 24 || type == 31 || type == 32;
}

// Average the detector's slew-limited target over a uniform bipolar
// disturbance. Only the envelope sees the HP2 K20 noise floor.
float hp2ExciterTarget(float magnitude, float low, float high, float width)
{
    if (magnitude >= high + width)
        return high;

    // Integrate the ramp from low to high on both sides of zero.
    // The part above the ramp contributes its full height.
    const auto height = high - low;
    const auto area = [=](float centre)
    {
        const auto start = centre - low - width;
        const auto end = centre - low + width;
        const auto a = std::clamp(start, 0.f, height);
        const auto b = std::clamp(end, 0.f, height);
        return .5f * (b - a) * (a + b) + std::max(0.f, end - height) * height;
    };
    return std::clamp(low + (area(magnitude) + area(-magnitude)) / (2.f * width), low, high);
}

float compressFatFilter(float sample, float damping)
{
    constexpr float knee = .7f;
    const auto magnitude = std::abs(sample);
    const auto excess = magnitude - knee;
    if (excess <= 0.f)
        return sample;
    // The curve reaches unity at the reciprocal of the filter damping.
    const auto amount = excess * damping / (1.f - knee * damping);
    const auto shaped = knee + (1.f - knee) * amount * (2.f - amount);
    return sample < 0.f ? -shaped : shaped;
}

float softSaturate(float sample, float gain)
{
    constexpr float knee = .6f;
    const auto driven = std::abs(sample) * gain;
    if (driven <= knee)
        return sample * gain;
    // Continue the measured parabola above unity. Its descending branch can cross zero.
    const auto amount = (driven - knee) / (gain - knee);
    const auto shaped = knee + (1.f - knee) * amount * (2.f - amount);
    return sample < 0.f ? -shaped : shaped;
}

float smoothCoefficient(double seconds, double sampleRate)
{
    return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * sampleRate)));
}

bool isRandomLfo(int shape)
{
    return shape == 5 || shape == 6;
}

double randomLfoHalfCycles(double phase, bool triplet)
{
    // Triplet boundaries for random draws use the exact note ratio.
    return 2.0 * (triplet ? phase * ((2.f / 3.f) / (2.0 / 3.0)) : phase);
}

float waveform(double phase, int shape)
{
    const auto t = static_cast<float>(wrap(phase));
    switch (shape)
    {
        case 1: return 1.f - 4.f * std::abs(t - .5f);
        case 2: return 2.f * t - 1.f;
        case 3: return 1.f - 2.f * t;
        case 4: return t < .5f ? 1.f : -1.f;
        case 7: return -static_cast<float>(std::sin(phase * tau));
        case 8: return 4.f * std::abs(t - .5f) - 1.f;
        case 9: return t < .5f ? -1.f : 1.f;
        default: return static_cast<float>(std::sin(phase * tau));
    }
}

constexpr int carrierSinePoints = 200;
constexpr int carrierHoldFrames = 8;
constexpr int modulatorWavePoints = 100;
const auto sineCycle = []
{
    std::array<float, carrierSinePoints + 1> values {};
    for (int i = 0; i <= carrierSinePoints; ++i)
        values[i] = static_cast<float>(std::sin(tau * i / carrierSinePoints));
    return values;
}();

float tableSine(double phase, int points)
{
    const auto position = std::min(wrap(phase) * points, std::nextafter(static_cast<double>(points), 0.0));
    const auto index = static_cast<int>(position);
    const auto stride = carrierSinePoints / points;
    return interpolate(sineCycle[index * stride], sineCycle[(index + 1) * stride],
                       static_cast<float>(position - index));
}

float periodicControlWaveform(double phase, int shape)
{
    if (shape == 0 || shape == 7)
        return tableSine(phase, modulatorWavePoints) * (shape == 7 ? -1.f : 1.f);
    if (shape == 1 || shape == 8)
        return waveform(phase, shape);

    // The last table cell blends into the first, so a square or a ramp
    // starts its edge one cell before the ideal discontinuity.
    const auto position = wrap(phase) * modulatorWavePoints;
    const auto first = std::min(static_cast<int>(position), modulatorWavePoints - 1);
    const auto next = (first + 1) % modulatorWavePoints;
    return interpolate(waveform(static_cast<double>(first) / modulatorWavePoints, shape),
                       waveform(static_cast<double>(next) / modulatorWavePoints, shape),
                       static_cast<float>(position - first));
}

double noteBeats(int division, int feel)
{
    return std::ldexp(1.0 / 16.0, division) * timing[feel];
}

double freeModulationRate(float rateHz)
{
    return .02 + .9975 * rateHz;
}
}

void Engine::DelayLine::prepare(std::size_t size)
{
    data.assign(size + 2, 0.f);
    head = written = 0;
}

void Engine::DelayLine::clear()
{
    head = written = 0;
}

float Engine::DelayLine::read(float offset) const
{
    offset = std::clamp(offset, 1.f, static_cast<float>(data.size() - 2));
    if (offset > static_cast<float>(written))
        return 0.f;
    const auto integral = static_cast<std::size_t>(offset);
    const auto a = head >= integral ? head - integral : data.size() + head - integral;
    const auto b = a == 0 ? data.size() - 1 : a - 1;
    return interpolate(data[a], data[b], offset - static_cast<float>(integral));
}

void Engine::DelayLine::push(float value)
{
    data[head] = value;
    written = std::min(written + 1, data.size());
    if (++head == data.size())
        head = 0;
}

void Engine::EchoLine::prepare(std::size_t capacity)
{
    data.assign(std::max(std::size_t {1}, capacity), 0.f);
    length = 1;
    clear();
}

void Engine::EchoLine::clear()
{
    head = written = 0;
}

void Engine::EchoLine::setLength(std::size_t samples)
{
    length = std::clamp(samples, std::size_t {1}, data.size());
}

float Engine::EchoLine::read() const
{
    return head < written ? data[head] : 0.f;
}

void Engine::EchoLine::push(float value)
{
    data[head++] = value;
    written = std::max(written, head);
    // On a time change the current slot still supplies this sample.
    // The following sample starts at the new wrap point.
    if (head >= length)
        head = 0;
}

Engine::Filter::Outputs Engine::Filter::advance(float input, float g, float k, float stateLimit)
{
    const auto v1 = (s1 + g * (input - s2)) / (1.f + g * (g + k));
    const auto v2 = s2 + g * v1;
    s1 = 2.f * v1 - s1;
    s2 = 2.f * v2 - s2;
    if (stateLimit > 0.f)
    {
        s1 = std::clamp(s1, -stateLimit, stateLimit);
        s2 = std::clamp(s2, -stateLimit, stateLimit);
    }
    return {v2, v1};
}

float Engine::Filter::processK20LowOrHighPass(float input, float pole, float feedback, float limit, float release, bool lowPass)
{
    // Keep both integrator states in the same coordinates across cutoff edits.
    const auto dry = 1.f - pole;
    const auto residual = input - s2;
    const auto band = s1;
    const auto shape = 1.f - pole * pole;
    auto effective = feedback;
    if (!lowPass)
    {
        // A short per-channel peak hold lowers the feedback knee under strong
        // drive near full resonance. It never multiplies the audio output.
        inputPeak = std::max(std::abs(input), inputPeak * release);
        const auto hot = std::clamp((inputPeak - .45f) * 5.f, 0.f, 1.f)
            * std::clamp((feedback / 1.98f - .9f) * 20.f, 0.f, 1.f);
        const auto weight = interpolate(std::clamp((.83f - pole) * 12.f, 0.f, 1.f), 1.f, hot);
        const auto drive = .8f * weight * std::max(0.f, feedback / 1.98f - .6f);
        const auto knee = interpolate(.45f + .4f * pole * pole, .2f, hot);
        const auto excess = std::max(0.f, band * band - knee * knee);
        effective = feedback / (1.f + drive * shape * shape * excess);
        limit = std::max(limit, 1.f + .36f * weight);
    }

    const auto scale = std::sqrt(dry * (dry + feedback * pole));
    // Crossfade into the measured high-cutoff response near the feedback knee.
    const auto high = std::clamp(std::min((pole - .83f) * 100.f, (feedback - 1.f) * 4.f), 0.f, 1.f);
    auto step = pole;
    if (lowPass && pole < .4f && feedback > .8f * 1.98f)
    {
        // At low cutoff the driven LP2 resonance slows and loses energy
        // before the integrators reach their peak limits.
        const auto cutoffBlend = (.4f - pole) / .13f;
        const auto resonanceBlend = (feedback / 1.98f - .8f) / .12f;
        const auto amount = std::clamp(std::min(cutoffBlend, resonanceBlend), 0.f, 1.f);
        // Keep small signals linear and bound the loss during cutoff edits.
        const auto squared = std::min(band * band, 2.f);
        const auto energy = squared * std::clamp((squared - .01f) / .03f, 0.f, 1.f);
        step -= amount * pole * .007f * energy;
        effective -= amount * energy * (.006f + energy * (.035f + .02f * energy));
        limit += .24f * amount;
    }
    if (high > 0.f)
    {
        // Driven impulses ring at a lower frequency. Estimate the excitation
        // from both states and bound the fitted frequency and feedback changes.
        const auto error = residual - pole * band;
        const auto energy = std::clamp(error * error + shape * band * band - .004f, 0.f, 64.f);
        const auto squared = energy * energy;
        const auto shift = energy / (1.f + .42f * energy);
        step -= high * (.011f + .5f * std::max(0.f, pole - .866f)) * shift;
        const auto loss = .4f * squared / (1.f + squared);
        effective = interpolate(effective, std::min(1.98f, feedback + .18f * shift - loss), high);
        limit = interpolate(limit, 2.6f, high);
    }
    const auto delta = step * (residual - (2.f - effective * (1.f - step)) * band);
    const auto update = band + 2.f * delta;
    const auto low = s2 + 2.f * step * band;
    // Use the unshifted pole for both directions of the state transform.
    const auto bandLimit = limit / scale;
    s1 = std::clamp(update, -bandLimit, bandLimit);
    s2 = std::clamp(low + pole * update, -limit, limit) - pole * s1;
    return lowPass ? -(low + step * delta) : (1.f - step) * (residual - (1.f + effective * step) * band);
}

float Engine::Filter::process(float input, float g, float k, int type)
{
    const auto [low, band] = advance(input, g, k);
    switch (type)
    {
        case 1: return band;
        case 2: return input - k * band - low;
        default: return low;
    }
}

float Engine::Filter::processSvfHq(float input, int type, float fraction,
                                   const HqCoefficients& start, const HqCoefficients& target)
{
    // The three taps share the same soft saturation in the integrators
    // and resonance path. At +/-8 the slope reaches zero and the output is +/-4.
    const auto saturate = [](float value)
    {
        const auto x = std::clamp(value, -8.f, 8.f);
        return x - x * x * x * (1.f - std::abs(x) / 16.f) / 64.f;
    };
    constexpr float stateLimit = 3.f;
    float sum = 0.f;
    // Both substeps see the same input. Averaging the taps preserves their onset timing.
    for (int step = 0; step < 2; ++step)
    {
        // The second substep advances the coefficient ramp by half a host frame.
        const auto position = fraction + static_cast<float>(step) * (.5f / shortFilterControlFrames);
        const auto g = interpolate(start.pole, target.pole, position);
        const auto damping = interpolate(start.damping, target.damping, position);
        s2 += g * saturate(s1);
        const auto feedback = saturate((2.f - damping) * s1);
        const auto high = input - s2 - 2.f * s1 + feedback;
        s1 = std::clamp(s1 + g * saturate(high), -stateLimit, stateLimit);
        s2 = std::clamp(s2, -stateLimit, stateLimit);
        sum += type == 15 ? s2 : type == 21 ? s1 : high;
    }
    return sum * .5f;
}

Engine::Biquad::Coefficients Engine::Biquad::coefficients(double g, double damping, int response)
{
    const auto square = g * g;
    const auto dampingTerm = g * damping;
    const auto norm = 1.0 / (1.0 + square + dampingTerm);
    const auto b0 = (response == 0 ? square : response == 1 ? g : 1.0) * norm;
    const auto b1 = response == 0 ? 2.0 * b0 : response == 1 ? 0.0 : -2.0 * b0;
    const auto b2 = response == 1 ? -b0 : b0;
    return {b0, b1, b2, 2.0 * (square - 1.0) * norm, (1.0 + square - dampingTerm) * norm};
}

float Engine::Biquad::process(float input, const Coefficients& c)
{
    const auto output = c.b0 * input + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;
    x2 = x1;
    x1 = input;
    y2 = y1;
    y1 = std::clamp(output, -1.0e6, 1.0e6);
    return static_cast<float>(y1);
}

double Engine::Biquad::processUnitLowPass(double input, const Coefficients& c)
{
    const auto state = std::clamp(input - c.a1 * y1 - c.a2 * y2, -1.0e6, 1.0e6);
    const auto output = state + 2.0 * y1 + y2;
    y2 = y1;
    y1 = state;
    return output;
}

std::array<double, 4> Engine::Ladder::advance(double input, double coefficient, double feedback,
                                             double drive, double stageDamping, double outputDamping)
{
    const auto loss = 1.0 - coefficient;
    const auto last = loss * (states[3] + coefficient * (states[2] + coefficient
        * (states[1] + coefficient * states[0])));
    const auto square = coefficient * coefficient;
    auto signal = (input - feedback * last) / (1.0 + feedback * square * square);
    if (drive > 0.0)
    {
        const auto level = drive * signal;
        signal /= std::sqrt(1.0 + level * level);
    }
    std::array<double, 4> taps;
    for (std::size_t i = 0; i < states.size(); ++i)
    {
        const auto stageInput = signal;
        signal = coefficient * signal + loss * states[i];
        if (stageDamping > 0.0)
        {
            // The MG band-pass stages slow down with local signal level.
            const auto response = std::sqrt(1.0 + stageDamping * stageInput * stageInput
                                            + outputDamping * signal * signal);
            states[i] += 2.0 * (signal - states[i]) / response;
        }
        else
            states[i] = 2.0 * signal - states[i];
        taps[i] = signal;
    }
    return taps;
}

double Engine::Ladder::processFourthOrder(float input, double coefficient, double feedback, bool bandPass,
                                         double drive, double stageDamping, double outputDamping)
{
    // Both substeps see the same input. Read the taps after the second step.
    advance(input, coefficient, feedback, drive, stageDamping, outputDamping);
    const auto taps = advance(input, coefficient, feedback, drive, stageDamping, outputDamping);
    return bandPass ? taps[1] - 2.0 * taps[2] + taps[3] : taps[3];
}

double Engine::Ladder::processBandPass4Mg(float input, double pole, float resonancePercent)
{
    // Fit the ringing frequency and decay separately from the band-pass gain.
    // Bound the pole correction above the measured low-cutoff region.
    const auto g = std::min(pole, .32);
    const auto q = resonancePercent * .01;
    const auto correction = .99831 + g * (.028 - .05 * (1.0 - q) + g * (.213 * g - .141));
    const auto step = pole * correction;
    const auto feedback = q * (3.96155 + g * (.056 * g - .0255));

    // At higher cutoff, more of the measured loss follows the stage output.
    // Both terms stay non-negative over the bounded coefficient range.
    const auto inputLoss = .011 - g * (.013 + .04 * g);
    const auto outputLoss = g * (.098 + .26 * g);
    const auto gain = 3.0 - pole * (3.26 - 1.54 * pole);
    return gain * processFourthOrder(input, step / (1.0 + step), feedback, true, 0.0, inputLoss, outputLoss);
}

double Engine::Ladder::processResonantXp(float input, double pole, double resonance, bool bandPass, double lowCutoff)
{
    // Fit the ringing frequency and decay independently of the output tap.
    const auto step = pole * (.9983 + pole * (.026 - .094 * pole));
    const auto c = step / (1.0 + step);
    const auto loss = 1.0 - c;
    const auto feedback = (3.9616 - .023 * pole) * resonance;
    // At higher cutoff, measured sweeps lose less energy at the input
    // and slow down more within the four integrators.
    const auto upper = std::clamp((pole - .11) / .065, 0.0, 1.0);
    // At low cutoff the measured loss shifts from input saturation to the
    // individual integrators. This is strongest near full feedback for BP4
    // and below full feedback for LP4.
    const auto feedbackRise = std::clamp((resonance - .955) / .045, 0.0, 1.0);
    const auto low = bandPass ? std::clamp((.07 - pole) / .04, 0.0, 1.0) * feedbackRise
                              : lowCutoff * (1.0 - feedbackRise * feedbackRise);
    const auto inputRelief = bandPass ? 0.0 : std::clamp((.03 - pole) / .015, 0.0, 1.0)
        * std::clamp((1.0 - resonance) / .045, 0.0, 1.0);
    const auto inputDrive = (1.0 - low) * (.906 - .55 * (upper + inputRelief)) + low * (bandPass ? .05 : .08);
    const auto stageLoss = 1.0 + .40 * upper;
    const auto advanceXp = [&]()
    {
        const auto last = loss * (states[3] + c * (states[2] + c * (states[1] + c * states[0])));
        auto signal = (input - feedback * last) / (1.0 + feedback * c * c * c * c);
        signal /= std::sqrt(1.0 + inputDrive * signal * signal);
        std::array<double, 4> taps;
        for (std::size_t i = 0; i < states.size(); ++i)
        {
            const auto source = signal;
            signal = c * source + loss * states[i];
            // Positive quadratic loss slows each integrator under drive.
            const auto difference = source - 1.56 * signal;
            const auto lossAtFullFeedback = 1.58 * difference * difference + 3.0 * signal * signal;
            const auto local = source - (bandPass ? .83 : .75) * signal;
            const auto lossAtLowCutoff = bandPass ? 2.7 * local * local + .5 * signal * signal
                                                  : 2.25 * local * local + 1.1 * signal * signal;
            const auto damping = (1.0 - low) * lossAtFullFeedback + low * lossAtLowCutoff;
            states[i] += 2.0 * (signal - states[i]) / std::sqrt(1.0 + stageLoss * damping);
            taps[i] = signal;
        }
        return bandPass ? taps[1] - 2.0 * taps[2] + taps[3] : taps[3];
    };
    const auto early = advanceXp();
    const auto late = advanceXp();
    const auto gain = 1.0 + 7.92 * resonance;
    if (bandPass)
        return late * (3.0 - 2.84 * pole) * gain;
    return (late + .54 * (late - early)) * (1.004 - .208 * pole) * gain;
}

double Engine::Ladder::processLowPass4Xp(float input, double pole, float resonancePercent)
{
    const auto resonance = resonancePercent * .01;
    const auto gain = 1.0 + 7.92 * resonance;
    const auto amount = std::clamp((resonance - .92) / .03, 0.0, 1.0)
        * std::clamp((.18 - pole) / .08, 0.0, 1.0);
    if (amount == 0.0)
        return processFourthOrder(input, pole / (1.0 + pole), .03958 * resonancePercent, false, 0.0, 0.0) * gain;

    const auto step = pole * (1.0 - .00131 * amount);
    const auto coefficient = step / (1.0 + step);
    const auto feedback = (3.958 + .01177 * amount) * resonance;
    const auto drive = .06777 * amount * resonance * resonance;
    const auto stageDamping = 2.5672 * amount;
    const auto early = advance(input, coefficient, feedback, drive, stageDamping);
    const auto late = advance(input, coefficient, feedback, drive, stageDamping);
    // The difference between substeps advances the measured resonant low-pass readout.
    const auto low = late[3] + .35785 * amount * (late[3] - early[3]);
    return low * gain * (1.0 + .02145 * amount);
}

double Engine::Ladder::processBandPass4Xp(float input, double pole, float resonancePercent,
                                         float envelopeCoefficient)
{
    const auto resonance = resonancePercent * .01;
    const auto gain = 1.0 + 7.92 * resonance;
    const auto drive = 2.1 * resonance * resonance;
    // Track the uncompensated output independently of the upper ladder tap envelope.
    const auto compensate = [&](double output)
    {
        bandOutputLevel += envelopeCoefficient * (std::abs(output) - bandOutputLevel);
        const auto delta = output - previousBandOutput;
        previousBandOutput = output;
        bandSlopeLevel += envelopeCoefficient * (std::abs(delta) - bandSlopeLevel);
        // Keep the all-pass state warm when the correction is inactive.
        constexpr double phaseCoefficient = .63;
        const auto shifted = bandAllpassState - phaseCoefficient * output;
        bandAllpassState = output + phaseCoefficient * shifted;
        if (resonance <= .94)
            return output;

        // The driven boost peaks at 97% resonance and fades back to unity at 100%.
        const auto peak = std::clamp(std::min((resonance - .94) / .03, (1.0 - resonance) / .03), 0.0, 1.0);
        const auto level = std::clamp((bandOutputLevel - .004) / .09, 0.0, 1.0);
        const auto blend = level * level * (3.0 - 2.0 * level);

        // Retain the quiet stopband trim above 97%, tapering it out at high cutoff.
        const auto trim = std::clamp(std::min(.85 * (pole - .05), 1.1 * (.325 - pole)), 0.0, .11);
        const auto full = std::clamp((resonance - .97) / .03, 0.0, 1.0);
        const auto position = std::clamp((.26 - pole) / .04, 0.0, 1.0);
        const auto taper = position * position * (3.0 - 2.0 * position);
        const auto attenuation = (1.0 - blend) * trim;
        const auto adjusted = output * (1.0 + peak * (blend * .015 - attenuation) - full * taper * attenuation);

        // Align quiet, slowly varying stopband signals without delaying resonant peaks.
        const auto activity = bandOutputLevel + 30.0 * bandSlopeLevel;
        if (pole <= .19 || pole >= .43)
            return adjusted;

        const auto smooth = [](double value)
        {
            const auto x = std::clamp(value, 0.0, 1.0);
            return x * x * (3.0 - 2.0 * x);
        };
        // A low slope relative to amplitude distinguishes slow tones from fast resonant edges.
        const auto slow = smooth((.108 * bandOutputLevel - bandSlopeLevel) / (.05 * bandOutputLevel + 1.e-10));
        const auto window = smooth(std::min((pole - .19) / .095, (.375 - pole) / .065));
        const auto depth = (peak + full) * window * slow * smooth(1.0 - bandOutputLevel / .04);
        const auto aligned = adjusted + depth * (shifted - output);
        if (activity >= .025 || pole <= .22)
            return aligned;

        const auto quiet = 1.0 - activity / .025;
        const auto region = std::min({1.0, (pole - .22) / .09, (.43 - pole) / .08});
        const auto delay = .8 * region * (peak + full) * quiet * quiet * (3.0 - 2.0 * quiet);
        return aligned - delay * (delta - .004 * output);
    };

    if (pole <= .17)
    {
        const auto edge = std::min(2.0, std::abs(static_cast<double>(input) - previousInput));
        previousInput = input;
        bandPassLevel = 0.0;
        const auto amount = std::clamp((resonance - .96) / .04, 0.0, 1.0)
            * std::clamp((.10 - pole) / .03, 0.0, 1.0);
        const auto drivenAmount = std::clamp((resonance - .90) / .07, 0.0, 1.0)
            * std::clamp((1.0 - resonance) / .03, 0.0, 1.0)
            * std::clamp((.17 - pole) / .025, 0.0, 1.0);
        const auto fullResonanceDrive = std::clamp((resonance - .98) / .02, 0.0, 1.0)
            * std::clamp((.17 - pole) / .025, 0.0, 1.0)
            * std::clamp((std::abs(static_cast<double>(input)) - .13) / .16, 0.0, 1.0);
        if (amount == 0.0 && drivenAmount == 0.0 && fullResonanceDrive == 0.0)
            return compensate(processFourthOrder(input, pole / (1.0 + pole), .03958 * resonancePercent, true, drive, 0.0)
                * 2.85 * gain);

        // Correct the resonant frequency near the bottom of the cutoff range.
        const auto lowCutoffResonance = std::clamp((.0105 - pole) / .005, 0.0, 1.0)
            * std::clamp((resonance - .94) / .03, 0.0, 1.0);
        const auto drivenPole = std::clamp((std::abs(static_cast<double>(input)) - .07) / .24, 0.0, 1.0);
        const auto poleCorrection = lowCutoffResonance * (.0015 + .008 * drivenPole);

        // Near self-oscillation, move the damping from the input to each ladder stage.
        const auto step = pole * (1.0 - .001 * amount - .00033 * drivenAmount + .00509 * fullResonanceDrive
            - poleCorrection);
        const auto coefficient = step / (1.0 + step);
        // Back off feedback on strong signals and steep edges near maximum resonance.
        const auto boost = .0274 - .022 * std::min(1.0f, std::abs(input)) - .0148 * edge;
        const auto feedback = (3.958 + .007 * amount + .0043 * drivenAmount
            + boost * fullResonanceDrive) * resonance;
        const auto inputDrive = drive * (1.0 - .95238 * amount) * (1.0 - .199 * drivenAmount)
            * (1.0 - .156 * fullResonanceDrive);
        const auto damping = 2.5 * amount + .754 * drivenAmount + (.608 - .066 * amount) * fullResonanceDrive;
        const auto early = advance(input, coefficient, feedback, inputDrive, damping);
        const auto late = advance(input, coefficient, feedback, inputDrive, damping);
        const auto earlyBand = early[1] - 2.0 * early[2] + early[3];
        const auto lateBand = late[1] - 2.0 * late[2] + late[3];
        const auto readout = .10 * amount - .404 * drivenAmount - .469 * fullResonanceDrive;
        const auto band = lateBand + readout * (lateBand - earlyBand);
        return compensate(band * (2.85 + .05 * amount) * gain * (1.0 + .0144 * fullResonanceDrive));
    }

    const auto transition = std::min((pole - .17) / .18, 1.0);
    const auto blend = transition * transition * (3.0 - 2.0 * transition);
    const auto step = pole * (1.0 + blend * (.0029707 - .0166694 * pole));
    const auto coefficient = step / (1.0 + step);
    const auto feedback = (3.958 + blend * (.2379441 * resonance - .2179866)) * resonance;
    const auto driven = drive + .6100394 * blend * resonance * resonance;
    const auto stageDamping = .5227461 * blend;
    const auto firstInput = input + .39 * blend * (previousInput - input);
    previousInput = input;

    // Weight the two substeps and express the extra taps relative to the low-pass output.
    const auto early = advance(firstInput, coefficient, feedback, driven, stageDamping);
    const auto late = advance(input, coefficient, feedback, driven, stageDamping);
    const auto earlyBand = early[1] - 2.0 * early[2] + early[3];
    const auto lateBand = late[1] - 2.0 * late[2] + late[3];
    const auto last = .25 * early[3] + .75 * late[3];
    const auto normalized = std::min(pole / .5774, 1.15);
    const auto correction = (-.31296381 + 1.52743292 * normalized) * (earlyBand - lateBand)
        + normalized * (-.5720228 * earlyBand - 2.09945573 * lateBand
            + .17138463 * (early[2] - late[2]) + .57142253 * (late[0] - early[0])
            - .06416054 * (early[2] - last) - .23554516 * (late[2] - last));
    const auto band = (2.85 * lateBand + blend * correction) * gain;
    bandPassLevel += envelopeCoefficient * (std::abs(band) - bandPassLevel);

    // Crossfade the driven readout toward the full-resonance response.
    const auto full = std::clamp((resonance - .98) / .02, 0.0, 1.0);
    const auto nearPeak = std::clamp((resonance - .94) / .03, 0.0, 1.0) * (1.0 - full);
    const auto readoutWeight = [pole, this](double start, double peak, double end,
                                            double threshold, double range)
    {
        const auto position = std::clamp(std::min((pole - start) / (peak - start),
                                                  (end - pole) / (end - peak)), 0.0, 1.0);
        const auto level = std::clamp((bandPassLevel - threshold) / range, 0.0, 1.0);
        return position * position * (3.0 - 2.0 * position) * level * level * (3.0 - 2.0 * level);
    };
    const auto difference = gain * (earlyBand - lateBand);
    // Compensate high-cutoff loss using differences between ladder taps to reject DC.
    const auto upperBand = .057 * band - .146 * difference + gain * (
        .347 * (late[0] - early[0]) + .320 * (early[2] - late[2])
        + .691 * (late[2] - late[3]) - .024 * (late[1] - late[0]));
    return compensate(band + full * readoutWeight(.22, .32, .58, .07, .18) * upperBand
        + full * readoutWeight(.17, .252, .554, .263, .164) * (.062 * band + 1.86 * difference)
        + nearPeak * readoutWeight(.228, .299, .575, .0465, .1555) * (.683 * band + .92 * difference));
}

double Engine::Ladder::processTwoPole(float input, double coefficient, double feedback,
                                      double drive, bool highPass)
{
    const auto early = advance(input, coefficient, feedback, drive);
    const auto late = advance(input, coefficient, feedback, drive);
    if (!highPass)
        return .975 * late[1];

    // The high-pass tap subtracts the feedback and the first two low-pass stages.
    const auto readHighPass = [input, feedback](const std::array<double, 4>& taps)
    {
        return input - feedback * taps[3] - 2.0 * taps[0] + taps[1];
    };
    return .25 * readHighPass(early) + .75 * readHighPass(late);
}

double Engine::Ladder::processHighPass2Xp(float input, double pole, float resonancePercent)
{
    // Match the different early and late readouts as Cutoff approaches the top of the range.
    const auto resonance = resonancePercent * .01;
    const auto drive = .28 + 1.65 * resonance * resonance;
    const auto gain = static_cast<float>(1.0 + 7.92 * resonance);
    if (pole <= .15)
    {
        previousInput = input;
        return processTwoPole(input, pole / (1.0 + pole), .03958 * resonancePercent, drive, true) * gain;
    }

    const auto transition = std::min((pole - .15) / .22, 1.0);
    const auto blend = transition * transition * (3.0 - 2.0 * transition);
    const auto feedback = (3.958 + blend * (.2321224 * resonance - .2313498)) * resonance;
    const auto warp = 1.0 + blend * (.0007927 - .003386 * pole);
    const auto coefficient = pole * warp / (1.0 + pole * warp);
    const auto firstInput = input + .0033629 * blend * (previousInput - input);
    previousInput = input;
    const auto early = advance(firstInput, coefficient, feedback, drive);
    const auto late = advance(input, coefficient, feedback, drive);
    const auto highEarly = input - feedback * early[3] - 2.0 * early[0] + early[1];
    const auto highLate = input - feedback * late[3] - 2.0 * late[0] + late[1];
    const auto last = .25 * early[3] + .75 * late[3];
    const auto direct = input - (1.0 + feedback) * last;
    const auto normalized = std::min(pole / .5774, 1.15);
    const auto substepWeight = -.0901476 + normalized * (.56897975 - .41641608 * normalized);
    const auto directWeight = .15761653 - .83822319 * normalized;
    const auto midStages = -.55012528 * (early[2] - late[2])
        + .31898594 * ((early[2] - last) + (late[2] - last));
    const auto firstStages = -.53854592 * normalized * (early[0] - late[0])
        - .8918823 * (early[1] - late[1]);
    const auto correction = substepWeight * (highEarly - highLate)
        + normalized * (directWeight * direct + midStages + firstStages);
    return (.25 * highEarly + .75 * highLate + blend * correction) * (1.0 + 7.92 * resonance);
}

double Engine::Ladder::processHighPass4(float input, double coefficient, double feedback, double drive, bool xp)
{
    const auto early = advance(input, coefficient, feedback, drive);
    const auto late = advance(input, coefficient, feedback, drive);
    // Express the other taps relative to the final stage to reject DC in the linear response.
    const auto last = .25 * early[3] + .75 * late[3];
    if (xp)
    {
        const auto output = input - (1.0 + feedback) * last - 1.0082 * (early[0] - last)
            - .1445 * (early[1] - last) + 1.8356 * (early[2] - last) - 2.3705 * (early[3] - last)
            - 2.9731 * (late[0] - last) + 6.1341 * (late[1] - last) - 5.8613 * (late[2] - last)
            + .7902 * (late[3] - last);
        // Keep the small-signal response and blend in the driven readout above a tenth of full scale.
        const auto resonanceBlend = std::clamp((feedback / 3.958 - .65) / .25, 0.0, 1.0);
        const auto inputBlend = std::clamp((std::abs(static_cast<double>(input)) - .10) / .16, 0.0, 1.0);
        const auto blend = resonanceBlend * inputBlend;
        const auto correction = .07303 * (early[0] - last) - .05059 * (early[1] - last)
            + .11023 * (early[2] - last) + .08426 * (early[3] - last)
            + .20125 * (late[0] - last) - .20277 * (late[1] - last) - .08961 * (late[2] - last);
        return output + blend * correction;
    }
    return input - (1.0 + feedback) * last - .9996 * (early[0] - last)
        - .1712 * (early[1] - last) + 1.7731 * (early[2] - last) - 2.5464 * (early[3] - last)
        - 3.0039 * (late[0] - last) + 6.2145 * (late[1] - last) - 5.8685 * (late[2] - last)
        + .8488 * (late[3] - last);
}

float Engine::Ladder::processBandPass2(float input, double coefficient, double feedback, double drive, bool xp)
{
    const auto history = xp ? .16423f : .172f;
    // Shift some loss from the input to the integrators for resonant
    // low-frequency sweeps. Keep the fully resonant response intact.
    const auto resonance = feedback / 3.958;
    const auto amount = xp ? std::clamp((.08 - coefficient) / .04, 0.0, 1.0)
        * std::clamp((resonance - .65) / .17, 0.0, 1.0)
        * std::clamp((1.0 - resonance) / .15, 0.0, 1.0) : 0.0;
    drive *= 1.0 - .65 * amount;
    const auto stageDamping = xp ? 1.65 * amount : .011107;
    const auto early = advance(interpolate(input, previousInput, history), coefficient, feedback, drive, stageDamping);
    previousInput = input;
    const auto late = advance(input, coefficient, feedback, drive, stageDamping);
    if (xp)
    {
        // Differences from the last tap make the XP readout reject DC.
        const auto last = late[3];
        return static_cast<float>(.1298 * (early[0] - last) + .2754 * (early[1] - last)
            - .6098 * (early[2] - last) + .0793 * (early[3] - last)
            + 1.3739 * (late[0] - last) - 1.8269 * (late[1] - last) + .6763 * (late[2] - last));
    }

    const auto weightedTaps = [](const std::array<double, 4>& taps)
    {
        return 1.471001 * taps[0] - 1.633539 * taps[1] + .28929 * taps[2] - .128157 * taps[3];
    };
    return static_cast<float>(1.0505 * (weightedTaps(early) * .164234 + weightedTaps(late) * .835766));
}

void Engine::LfoRamp::retarget(float target, double sampleRate)
{
    // At full scale an LFO needs 10 ms to move from -1 to +1.
    const auto maximumChange = static_cast<float>(200.0 * stepControlFrames / sampleRate);
    start = end;
    end += std::clamp(target - end, -maximumChange, maximumChange);
    ready = true;
}

float Engine::LfoRamp::value(float fraction) const
{
    return interpolate(start, end, fraction);
}

void Engine::CutoffSlew::snap(float value)
{
    start = end = target = value;
    increment = 0.f;
    frame = stepControlFrames;
    remaining = 0;
}

void Engine::CutoffSlew::retarget(float value, int duration)
{
    if (value == target)
        return;

    end = interpolate(start, end, static_cast<float>(frame) / stepControlFrames);
    target = value;
    increment = (value - end) / static_cast<float>(duration);
    frame = stepControlFrames;
    remaining = duration;
}

float Engine::CutoffSlew::advance()
{
    if (frame == stepControlFrames)
    {
        if (remaining == 0)
            return end;

        // The reference interpolates between 64-frame endpoints, including its final partial interval.
        start = end;
        end = remaining <= stepControlFrames ? target : start + stepControlFrames * increment;
        remaining = std::max(0, remaining - stepControlFrames);
        frame = 0;
    }

    return interpolate(start, end, static_cast<float>(frame++) / stepControlFrames);
}

float Engine::RingCarrier::process(double cutoffDistance, float modulation, float targetModulation, double sampleRate)
{
    constexpr int startupFrames = 64;
    if (controlFrame == 0)
    {
        const auto maximumDistance = std::max(1.0, cutoffDistance);
        // Keep the upper frequency just below 16 kHz, including at the end of the dial.
        constexpr double minimumDistance = .0001000002;
        auto distance = cutoffDistance - .5 * modulation;
        if (startupFrame < startupFrames)
        {
            // The first control interval ramps from the startup position to its final target.
            const auto targetDistance = cutoffDistance - .5 * targetModulation;
            const auto progress = startupFrame / static_cast<double>(startupFrames);
            distance = 2.0 - (2.0 - targetDistance) * progress;
        }
        distance = std::clamp(distance, minimumDistance, maximumDistance);
        const auto frequency = static_cast<float>(std::clamp(80.0 - 3980.0 * std::log10(distance),
                                                 20.0, std::min(20000.0, .45 * sampleRate)));
        increment = frequency / (2.0 * sampleRate);
    }
    controlFrame = (controlFrame + 1) % carrierHoldFrames;
    startupFrame = std::min(startupFrame + 1, startupFrames);

    double output = 0.0;
    for (int subSample = 0; subSample < 2; ++subSample)
    {
        phase += increment;
        if (phase >= 1.0 - 1.e-10)
            phase = 0.0;
        output += tableSine(phase, carrierSinePoints);
    }
    return static_cast<float>(.5 * output);
}

void Engine::prepare(double sampleRate)
{
    rate = sampleRate;
    flange.prepare(static_cast<std::size_t>(rate * .04));
    for (auto& line : delay) line.prepare(static_cast<std::size_t>(rate * 36.0));
    for (auto& line : comb) line.prepare(static_cast<std::size_t>(rate * .055));
    room.prepare(rate);
    coefficient = smoothCoefficient(.008, rate);
    modCoefficient = smoothCoefficient(.001, rate);
    peakRelease = 1.f - smoothCoefficient(.002, rate);
    bandPassEnvelopeCoefficient = smoothCoefficient(1.0 / (tau * 40.0), rate);
    // Round the 5 Hz pole to single precision before taking its complement.
    combMinusDC = 1.f - static_cast<float>(1.0 - tau * 5.0 / rate);
    combAttack = static_cast<float>((340.0 / 3.0) / rate);
    combRelease = static_cast<float>(20.0 / rate);
    combRecovery = static_cast<float>(1.0 / (7.5 * rate));
    echoHighPass = static_cast<float>(std::tan(tau * .5 * 300.0 / rate));
    combFadeSamples = std::max(1, static_cast<int>(std::round(.010 * rate)));
    const auto exciterAngle = tau * std::min(7000.0 / rate, .45);
    exciterCoefficient = static_cast<float>(std::tan(.5 * exciterAngle));
    exciterDamping = static_cast<float>(2.0 * std::sinh(.5 * std::log(2.0) * exciterAngle / std::sin(exciterAngle)));
    exciterAttack = static_cast<float>(300.0 / rate);
    exciterRelease = static_cast<float>(1.0 / (.03 * rate));
    reset();
}

void Engine::reset()
{
    flange.clear();
    for (auto& line : delay) line.clear();
    for (auto& line : comb) line.clear();
    room.reset();
    configuredRoomSize = -1.f;
    beat = panPhase = modPhase = 0.0;
    flangePhase = 0.f;
    ringCarrier = {};
    filterRamp = panRamp = {};
    cutoffSlew = {};
    wasPositioned = false;
    randomState = initialRandomSeed;
    panRandom = filterRandom = {};
    routes = {};
    filters = echoLowFilters = echoHighFilters = exciterFilters = {};
    primaryBiquads = secondaryBiquads = {};
    hqStart = hqTarget = {};
    ladders = {};
    combDC = {};
    combEnvelope = 0.f;
    combGain = 1.f;
    combGainStep = 0.f;
    exciterEnvelope = 0.f;
    active = mix = gain = 1.f;
    gateMix = 0.f;
    stepControlFrame = 0;
    stepControlDirty = true;
    initialiseMaster = true;
    startupFrame = stepControlFrames;
    panPosition = panBlend = modValue = 0.f;
    combOffset = previousCombOffset = combTargetPeriod = activeCombPeriod = 0.f;
    combFadeRemaining = 0;
    flangeWet = flangeLoop = flangeBase = flangeSweep = 0.f;
    controlCountdown = 0;
}

void Engine::beginBlock(const Settings& newSettings, Transport time)
{
    // Clear history when a module is re-enabled so muted tails cannot reappear.
    const auto resetFilter = !settings[filterOn] || settings[filterType] != newSettings[filterType];
    if (resetFilter)
    {
        filters = {};
        primaryBiquads = secondaryBiquads = {};
        hqStart = hqTarget = {};
        ladders = {};
        ringCarrier = {};
        filterRamp = {};
        controlCountdown = 0;
        combDC = {};
        combEnvelope = 0.f;
        combGain = 1.f;
        combGainStep = 0.f;
        combOffset = 0.f;
        combFadeRemaining = 0;
        for (auto& line : comb) line.clear();
    }
    if (!settings[delayOn] && newSettings[delayOn])
    {
        for (auto& line : delay) line.clear();
        echoLowFilters = echoHighFilters = {};
    }
    if (!settings[colorOn] && newSettings[colorOn])
    {
        exciterFilters = {};
        exciterEnvelope = 0.f;
    }
    if (!settings[reverbOn] && newSettings[reverbOn])
    {
        room.reset();
        configuredRoomSize = -1.f;
    }
    settings = newSettings;
    bpm = std::clamp(time.bpm, 20.0, 400.0);
    beatIncrement = bpm / (60.0 * rate);
    const auto feel = static_cast<int>(settings[lengthFeel]);
    const auto patternTiming = feel == 1 ? 2.0 / 3.0 : static_cast<double>(timing[feel]);
    beatsPerPattern = std::clamp(time.beatsPerBar, .25, 32.0)
                    * std::ldexp(1.0, static_cast<int>(settings[length]) - 3) * patternTiming;
    const bool positioned = time.playing && time.hasPosition;
    const bool seek = positioned && (!wasPositioned || std::abs(time.beat - beat) > .25);
    if (positioned)
        beat = time.beat;
    wasPositioned = positioned;
    if (seek)
    {
        stepControlFrame = 0;
        seekRandomLfo(panRandom, panRamp, panShape, panSync, panDivision, panFeel);
        seekRandomLfo(filterRandom, filterRamp, modShape, modSync, modDivision, modFeel);
        controlCountdown = 0;
    }
    stepControlDirty = true;

    for (int d = 0; d < destinationCount; ++d)
    {
        auto& route = routes[d];
        route.count = 0;
        if (seek || !settings[midiTrigger])
            route.triggered = -1;
        for (int p = 0; p < patternCount; ++p)
            if (settings.patterns[p].routes[d])
                route.patterns[route.count++] = p;
    }

    const auto samplesPerMs = rate * .001;
    flangePhaseIncrement = static_cast<float>(freeModulationRate(settings[flangeRate]) * carrierSinePoints / rate);
    const auto delaySamples = settings[flangeDelay] * samplesPerMs;
    const auto sweepSamples = static_cast<double>(settings[flangeDepth]) * .01 * samplesPerMs;
    // The setup quantizes maximum delay and sweep span separately.
    const auto roundedBase = std::round(delaySamples + sweepSamples)
                           - std::round(sweepSamples) - 1.0;
    flangeTargetBase = static_cast<float>(std::max(1.0, roundedBase));
    flangeTargetSweep = static_cast<float>(sweepSamples);
    if (flangeBase == 0.f)
    {
        flangeBase = flangeTargetBase;
        flangeSweep = flangeTargetSweep;
    }
    targetGain = settings[output] <= -220.f ? 0.f : std::pow(10.f, settings[output] / 20.f);
    if (initialiseMaster)
    {
        // Imported programs start with the modules configured. Only the master
        // controls and the filter dials ramp over the first control interval.
        if (settings.legacyStartup && !settings[bypass])
        {
            startupFrame = 0;
            panBlend = settings[panOn] * settings[panDepth] * .01f;
            flangeWet = settings[flangeOn] * settings[flangeMix] * .01f;
            flangeLoop = settings[flangeOn] * settings[flangeFeedback] * .01f;
        }
        gateMix = settings[gateOn];
        gain = targetGain;
        mix = settings[masterMix] * .01f;
        active = 1.f - settings[bypass];
        initialiseMaster = false;
    }
    const auto echoCutoff = std::min(static_cast<double>(settings[delayCutoff]), rate * .44);
    const auto echoAngle = tau * echoCutoff / rate;
    echoLowPass = static_cast<float>(std::tan(.5 * echoAngle));
    echoDamping = static_cast<float>(2.0 * std::sinh(.75 * std::log(2.0) * echoAngle / std::sin(echoAngle)));
    const auto q = settings[resonance] * .01f;
    damping = 1.f / (1.f + 6.f * q);
    // At full travel, the carrier modulates from the dial endpoint. Inverting
    // the 16 kHz limit here leaves a 0.0001 offset that shifts phase resets.
    const bool usesCarrier = settings[filterType] == 9.f || settings[filterType] == 11.f;
    const auto targetCutoffDistance = usesCarrier && settings[cutoff] >= 16000.f
        ? 0.f : std::pow(10.f, (80.f - settings[cutoff]) / 3980.f);
    if (resetFilter || cutoffSlew.target < 0.f)
    {
        cutoffSlew.snap(targetCutoffDistance);
        cutoffControlDistance = targetCutoffDistance;
    }
    else
    {
        cutoffSlew.retarget(targetCutoffDistance, std::max(1, static_cast<int>(std::round(.010 * rate)) - 1));
    }
    const auto leftFeel = static_cast<int>(settings[delayFeel]);
    const auto rightFeel = static_cast<int>(settings[delayRightFeel]);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto feel = ch == 0 || rightFeel == 0 ? leftFeel : rightFeel - 1;
        double samples;
        if (settings[delaySync])
        {
            const auto division = static_cast<int>(settings[ch == 0 ? delayLeftDivision : delayRightDivision]);
            samples = noteBeats(division, feel) * 60.0 / bpm * rate;
            if (feel == 2)
                samples = std::nextafter(samples, 0.0);
        }
        else
        {
            // Use the original dial only while this channel retains its imported value.
            const auto timeMs = settings[ch == 0 ? delayLeft : delayRight];
            const auto& imported = settings.importedDelays[ch];
            samples = imported.matches(timeMs) ? rate / reference::freeDelayHz(imported.position)
                                               : timeMs * .001 * rate;
        }
        delay[ch].setLength(static_cast<std::size_t>(samples));
    }

    if (settings[reverbOn] && settings[reverbSize] != configuredRoomSize)
    {
        configuredRoomSize = settings[reverbSize];
        const float size = configuredRoomSize * .01f;
        room.configure(size);
    }
}

void Engine::trigger(int note)
{
    if (!settings[midiTrigger])
        return;

    for (int d = 0; d < destinationCount; ++d)
    {
        constexpr std::array<int, destinationCount> firstNote {48, 72, 60};
        const int pattern = note - firstNote[d];
        if (pattern >= 0 && pattern < patternCount)
        {
            routes[d].triggered = pattern;
            routes[d].origin = beat;
            stepControlDirty = true;
        }
    }
}

double Engine::sequencePosition(Destination destination, double atBeat) const
{
    const auto& route = routes[destination];
    return (atBeat - (route.triggered < 0 ? 0.0 : route.origin)) / beatsPerPattern;
}

Playheads Engine::getPlayheads() const
{
    Playheads heads;
    for (int d = 0; d < destinationCount; ++d)
    {
        const auto destination = static_cast<Destination>(d);
        sequence(destination, sequencePosition(destination, beat - beatIncrement), &heads);
    }
    return heads;
}

void Engine::updateStepControl()
{
    const auto firstBeat = beat - stepControlFrame * beatIncrement;
    const auto lastBeat = firstBeat + stepControlFrames * beatIncrement;
    for (int d = 0; d < destinationCount; ++d)
    {
        const auto destination = static_cast<Destination>(d);
        const auto& route = routes[d];
        const auto start = route.triggered < 0 ? firstBeat : std::clamp(route.origin, firstBeat, beat);
        const auto first = sequence(destination, sequencePosition(destination, start));
        const auto last = sequence(destination, sequencePosition(destination, lastBeat));
        // After a MIDI trigger inside a control interval, begin its ramp at the note.
        const auto offset = start > firstBeat ? static_cast<float>((start - firstBeat) / (lastBeat - start)) : 0.f;
        stepStart[d] = first + (first - last) * offset;
        stepEnd[d] = last;
    }
    stepControlDirty = false;
}

float Engine::sequence(Destination destination, double position, Playheads* heads) const
{
    const auto& route = routes[destination];
    if (route.triggered < 0 && route.count == 0)
    {
        if (heads != nullptr)
            heads->patterns[destination] = heads->steps[destination] = -1;
        return destination == gate ? 1.f : .5f;
    }

    // Keep an on-grid pattern endpoint in the new cycle despite PPQ roundoff.
    const auto boundary = std::round(position);
    if (std::abs(position - boundary) < 1.e-10)
        position = boundary;
    const auto cycle = std::floor(position);
    const auto index = static_cast<int>(std::fmod(cycle, std::max(1, route.count)));
    const auto actualPattern = route.triggered >= 0 ? route.triggered
        : route.patterns[(index + route.count) % route.count];

    const auto cursor = static_cast<float>(wrap(position) * stepCount);
    const auto pair = std::min(7, static_cast<int>(cursor) / 2);
    const auto local = cursor - 2.f * static_cast<float>(pair);
    const auto split = 1.f + .01f * settings[swing];
    const bool second = split < 2.f && local >= split;
    const auto fraction = second ? (local - split) / (2.f - split) : local / split;
    const int step = pair * 2 + (second ? 1 : 0);
    if (heads != nullptr)
    {
        heads->patterns[destination] = actualPattern;
        heads->steps[destination] = step;
    }

    const auto& pattern = settings.patterns[actualPattern];
    const auto previous = (step + stepCount - 1) % stepCount;
    const auto next = (step + 1) % stepCount;
    const auto& level = pattern.levels;
    const bool continues = pattern.ties[previous] && level[previous] > 0.f && level[step] > 0.f;
    const bool extends = pattern.ties[step] && level[step] > 0.f && level[next] > 0.f;
    const float attackTime = std::max(.05f, settings[attack] * .01f);
    const float sustainTime = settings[sustain] * .01f;
    const float decayTime = std::max(.05f, settings[decay] * .01f);
    const float scale = 1.f / std::max(1.f, attackTime + sustainTime + decayTime);
    const float a = attackTime * scale;
    const float d = decayTime * scale;
    const float release = (attackTime + sustainTime) * scale;
    const float tieLead = 1.f - release;

    if (fraction < a)
    {
        if (continues)
            return interpolate(level[previous], level[step], (tieLead + fraction) / (tieLead + a));
        return level[step] * fraction / a;
    }
    if (fraction <= release)
        return level[step];
    const auto elapsed = fraction - release;
    if (extends)
        return interpolate(level[step], level[next], elapsed / (tieLead + a));
    return level[step] * std::max(0.f, 1.f - elapsed / d);
}

double Engine::lfoPhase(double& phase, Param sync, Param division, Param feel, double frequency)
{
    const auto free = phase;
    phase += frequency / rate;
    if (phase >= 1048576.0)
        phase -= 1048576.0;
    return settings[sync]
        ? beat / noteBeats(static_cast<int>(settings[division]), static_cast<int>(settings[feel]))
        : free;
}

void Engine::seekRandomLfo(RandomLfo& lfo, LfoRamp& ramp, Param shape, Param sync, Param division, Param feel)
{
    if (!isRandomLfo(static_cast<int>(settings[shape])))
    {
        ramp = {};
        return;
    }
    if (settings[sync])
    {
        const auto phase = beat / noteBeats(static_cast<int>(settings[division]), static_cast<int>(settings[feel]));
        // A seek moves the clock without consuming or rewinding any random draws.
        lfo.phase = wrap(phase);
    }
}

void Engine::updateRandomLfo(RandomLfo& lfo, int shape, double phase, Param sync, Param division,
                             Param feel, double frequency, float polarity)
{
    if (!isRandomLfo(shape))
    {
        lfo.syncIndex = -1;
        return;
    }

    const bool synced = settings[sync] != 0.f;
    const auto divisionIndex = static_cast<int>(settings[division]);
    const auto feelIndex = static_cast<int>(settings[feel]);
    const int syncIndex = synced ? divisionIndex * 3 + feelIndex : -1;
    if (syncIndex != lfo.syncIndex)
    {
        lfo.phase = synced ? wrap(phase) : phase;
        lfo.syncIndex = syncIndex;
    }

    // The synced clock advances in double precision from a single-precision
    // rate. Recomputing phase from PPQ can move a draw by one control block
    // when the half-cycle ends exactly on the 64-frame grid.
    double end = phase + stepControlFrames * (frequency / rate);
    if (synced)
    {
        const auto hz = static_cast<float>(bpm / (60.0 * noteBeats(divisionIndex, feelIndex)));
        end = lfo.phase + stepControlFrames * static_cast<double>(hz) / rate;
    }
    const auto tolerance = synced ? 0.0 : 1.e-10;
    const auto position = 2.0 * end;
    const auto segment = std::floor(position + tolerance);
    if (segment > std::floor(2.0 * lfo.phase + tolerance))
    {
        lfo.previous = lfo.next;
        const auto draw = nextLegacyDraw(randomState);
        lfo.next = polarity * (1.f - 2.f * static_cast<float>(draw) / 32767.f);
    }
    lfo.phase = synced ? wrap(end) : end;
    lfo.value = lfo.next;
    if (shape == 6)
    {
        // Random Triangle follows the host between draws. Use the nearest
        // matching half-cycle when rounding keeps a boundary in the old one.
        const auto increment = synced ? beatIncrement / noteBeats(divisionIndex, feelIndex) : frequency / rate;
        const auto progress = randomLfoHalfCycles(phase + stepControlFrames * increment, synced && feelIndex == 1);
        const auto start = std::round(progress - (position - segment));
        lfo.value = interpolate(lfo.previous, lfo.next, static_cast<float>(std::clamp(progress - start, 0.0, 1.0)));
    }
}

float Engine::rawCutoffFrequency() const
{
    // Modulation stops at the reference dial's 80 Hz floor. Native values below
    // 80 Hz can still be set directly and can be modulated upwards.
    const auto distance = std::clamp(cutoffControlDistance - .5f * modValue,
                                     std::min(.0001f, cutoffControlDistance),
                                     std::max(1.f, cutoffControlDistance));
    return 80.f - 3980.f * std::log10(distance);
}

float Engine::cutoffFrequency() const
{
    return std::clamp(rawCutoffFrequency(), 20.f, static_cast<float>(std::min(20000.0, rate * .45)));
}

void Engine::updateControl()
{
    const auto type = static_cast<int>(settings[filterType]);
    if (isWaveshaper(type))
    {
        // These modes use the full legacy dial range as a shape control.
        const auto frequency = std::clamp(rawCutoffFrequency(), 80.f, 16000.f);
        const auto logRatio = std::log(frequency / 80.f) / std::log(200.f);
        if (type == 14)
        {
            bitRedSteps = std::ldexp(1.f, static_cast<int>(16.f - 15.f * logRatio));
            return;
        }

        const auto position = 2.f * logRatio / (1.f + logRatio);
        if (type == 12)
        {
            driveGain = 1.5f + 2.25f * position;
            driveKnee = (.9f - .45f * position) / driveGain;
        }
        else
        {
            driveGain = 1.5f + 6.75f * position;
            driveKnee = (1.125f - .5625f * position) / driveGain;
            mechSlope = (1.5f + position * (6.f - 3.375f * position)) / (1.f + 19.5f * position);
        }
        return;
    }

    const auto modulated = cutoffFrequency();
    const auto angle = static_cast<float>(tau * modulated / rate);
    const auto bandwidthScale = .3465735903f * angle / std::sin(angle);
    const auto band = [bandwidthScale](float octaves)
    {
        return std::min(1.e6f, 2.f * std::sinh(bandwidthScale * octaves));
    };
    const auto resonanceAmount = settings[resonance] * .01f;
    if (isSvfHq(type))
    {
        // A small loss remains at full resonance. The same cutoff correction
        // reduces both the pole and the damping of the two-substep filter.
        const auto anglePerStep = tau * .5 * (tau / 8.0) * modulated / rate;
        const auto basePole = 2.0 * std::sin(.5 * anglePerStep);
        const auto loss = 2.0 * (1.0 - .9999 * resonanceAmount);
        const auto correction = loss * basePole * basePole / 6.0;
        retargetHqFilter({static_cast<float>(basePole - correction),
                          static_cast<float>(loss - correction), 0.f});
        return;
    }
    if (isK20Hq(type))
    {
        // All three K20 modes share the measured cutoff and feedback limits.
        const auto pole = std::sin(std::min(.5f * angle, static_cast<float>(tau * .2)));
        const auto k = 1.98f * resonanceAmount;
        const auto feedback = std::min(k, 1.f + 3.f * k * (1.f - pole));
        if (type != 22)
            retargetHqFilter({pole, feedback, 0.f});
        else
        {
            // Keep the band-pass state coordinates and coefficient ramps.
            // This normalization gives a first impulse sample of pole * (1 - pole).
            filterCoefficient = static_cast<float>(std::tan(tau * .5 * modulated / rate));
            const auto corner = pole / (1.f - pole);
            const auto gain = 1.f / std::sqrt(1.f + feedback * corner);
            retargetHqFilter({corner * gain, (2.f - feedback) * gain, gain});
        }
        return;
    }
    filterCoefficient = static_cast<float>(std::tan(tau * .5 * modulated / rate));
    if (isLadderMode(type))
    {
        // The ladder advances at twice the input rate.
        filterCoefficient = static_cast<float>(1.000024 * std::tan(tau * .25 * modulated / rate));
        return;
    }
    if (settings[filterType] == 33.f)
    {
        bandDamping = band(200.f * resonanceAmount / modulated);
        const auto gain = 2.f * resonanceAmount * bandDamping;
        primaryCoefficients = Biquad::coefficients(filterCoefficient, bandDamping, 1);
        primaryCoefficients.b0 *= gain;
        primaryCoefficients.b2 *= gain;
        return;
    }
    const auto baseDamping = band(1.f);
    const auto peakAmplitude = std::pow(10.f, (3.f + 18.f * resonanceAmount) / 40.f);
    const auto peakDamping = baseDamping / peakAmplitude;
    const auto peakBoost = baseDamping * (peakAmplitude - 1.f / peakAmplitude);
    const auto wideBandDamping = band(1.f + 6.f * resonanceAmount);
    const auto notchDamping = band(.01f + 6.f * resonanceAmount);
    const auto fatAmplitude = std::pow(10.f, (4.f + 24.f * resonanceAmount) / 40.f);
    const auto fatPeakDamping = baseDamping / fatAmplitude;
    const auto fatPeakBoost = baseDamping * (fatAmplitude - 1.f / fatAmplitude);
    const auto fatBandDamping = band(3.f + 18.f * resonanceAmount);
    const auto g = filterCoefficient;
    // Keep the gain and any dry term inside the recurrence so delay states
    // represent the actual output of each section during coefficient changes.
    const auto combineBand = [g](double damping, double gain, bool addDry)
    {
        auto coefficients = Biquad::coefficients(g, damping, 1);
        coefficients.b0 *= gain;
        coefficients.b1 *= gain;
        coefficients.b2 *= gain;
        if (addDry)
        {
            coefficients.b0 += 1.0;
            coefficients.b1 += coefficients.a1;
            coefficients.b2 += coefficients.a2;
        }
        return coefficients;
    };
    switch (type)
    {
        case 0: primaryCoefficients = Biquad::coefficients(g, damping, 0); break;
        case 1:
            primaryCoefficients = combineBand(peakDamping, peakBoost, true);
            secondaryCoefficients = combineBand(wideBandDamping, wideBandDamping, false);
            break;
        case 2: primaryCoefficients = Biquad::coefficients(g, damping, 2); break;
        case 3:
            primaryCoefficients = Biquad::coefficients(g, .76536686f * damping, 0);
            secondaryCoefficients = Biquad::coefficients(g, 1.84775907f * damping, 0);
            break;
        case 4:
            primaryCoefficients = combineBand(fatPeakDamping, fatPeakBoost, true);
            secondaryCoefficients = combineBand(fatBandDamping, fatBandDamping, false);
            break;
        case 5: primaryCoefficients = Biquad::coefficients(g, damping / 3.f, 2); break;
        case 6: primaryCoefficients = combineBand(peakDamping, peakBoost, true); break;
        case 7: primaryCoefficients = combineBand(notchDamping, -notchDamping, true); break;
        default: break;
    }
}

void Engine::retargetHqFilter(HqCoefficients target)
{
    hqStart = hqTarget.pole == 0.f ? target : hqTarget;
    hqTarget = target;
}

float Engine::processFilter(float input, int channel, int type)
{
    auto& first = filters[channel];
    const auto g = filterCoefficient;
    const auto svf = isSvfHq(type);
    if (svf || isK20Hq(type))
    {
        const auto frames = svf ? shortFilterControlFrames : filterControlFrames;
        const auto fraction = 1.f - static_cast<float>(controlCountdown + 1) / static_cast<float>(frames);
        if (svf)
            return first.processSvfHq(input, type, fraction, hqStart, hqTarget);
        const auto pole = interpolate(hqStart.pole, hqTarget.pole, fraction);
        const auto damping = interpolate(hqStart.damping, hqTarget.damping, fraction);
        if (type != 22)
        {
            const auto limit = type == 16 ? 1.f : 1.f + std::clamp((80.f - settings[resonance]) / 20.f, 0.f, 1.f);
            return first.processK20LowOrHighPass(input, pole, damping, limit, peakRelease, type == 16);
        }

        const auto bandGain = interpolate(hqStart.bandGain, hqTarget.bandGain, fraction);
        // The band-pass state develops level-dependent loss near maximum Resonance at lower Cutoff.
        const auto lowCutoff = std::clamp((.36f - g) / .18f, 0.f, 1.f);
        const auto drive = std::clamp((settings[resonance] - 96.f) / 4.f, 0.f, 1.f) * lowCutoff;
        const auto [low, band] = first.advance(input, pole, damping);
        const auto bp = bandGain * band;
        const auto margin = 4.f * (1.f - .01f * settings[resonance]);
        // Preserve the tighter limits when high cutoff and full feedback coincide.
        const auto feedback = 2.f - damping / bandGain;
        const auto tight = std::clamp((feedback - 1.81f) * 12.5f, 0.f, 1.f)
            * std::clamp((g - .85f) * (1.f / .15f), 0.f, 1.f);
        const auto headroom = std::min(3.f, 1.3f + std::min(.75f * g, 1.f) + margin);
        const auto blend = (1.f - lowCutoff) * (1.f - tight);
        const auto bandLimit = interpolate(1.f + .34f * drive, headroom, blend);
        const auto lowLimit = interpolate(1.f + .59f * drive, std::min(3.f, 2.f + margin), blend);
        first.s1 = std::clamp(first.s1 - pole * .05f * drive * bp * bp * bp, -bandLimit, bandLimit);
        first.s2 = std::clamp(first.s2 - pole * .021f * drive * low * low * low, -lowLimit, lowLimit);
        return bp;
    }
    if (type == 23 || type == 24)
    {
        const auto amount = settings[resonance] * .01;
        const auto xp = type == 23;
        const auto step = xp ? static_cast<double>(g) : g * (.99843 + .01353 * g);
        const auto feedback = (xp ? .03958 : .039623) * settings[resonance];
        const auto output = ladders[channel].processBandPass2(input, step / (1.0 + step), feedback,
            xp ? 1.65 * amount : 0.0, xp);
        return output * static_cast<float>(xp ? 1.0 + 7.92 * amount : 1.0);
    }
    if (type == 29)
        return static_cast<float>(ladders[channel].processHighPass2Xp(input, g, settings[resonance]));
    if (isTwoPoleLadder(type))
    {
        const auto amount = settings[resonance] * .01;
        const auto xp = type == 17;
        const auto drive = xp ? .28 + 1.65 * amount * amount : type == 18 ? .72 + .28 * amount : .15 * amount;
        const auto output = ladders[channel].processTwoPole(input, g / (1.0 + g),
            .03958 * settings[resonance], drive, type == 30);
        return static_cast<float>(output * (xp ? 1.0 + 7.92 * amount : 1.0));
    }
    if (type == 19 || type == 25)
    {
        auto& ladder = ladders[channel];
        const auto q = settings[resonance];
        // A brief peak should not keep the band-pass ladder in the driven
        // response through quieter notes. Track rectified level per channel.
        float headroom = 1.f;
        if (type == 25)
        {
            ladder.inputLevel += .04f * (std::abs(input) - ladder.inputLevel);
            headroom = std::clamp((.208f - ladder.inputLevel) / .06f, 0.f, 1.f);
        }
        // LP4 reaches the resonant path earlier at low cutoff. The same
        // taper controls its stage losses so cutoff sweeps stay continuous.
        const auto lowCutoff = type == 19 ? std::clamp((.08 - g) / .04, 0.0, 1.0) : 0.0;
        const auto width = static_cast<float>(5.0 - 4.0 * lowCutoff);
        const auto weight = headroom * std::clamp((q - 92.5f) / width, 0.f, 1.f)
            * std::clamp((.24f - g) / .045f, 0.f, 1.f);
        const auto standard = [&]()
        {
            return type == 19 ? ladder.processLowPass4Xp(input, g, q)
                              : ladder.processBandPass4Xp(input, g, q, bandPassEnvelopeCoefficient);
        };
        if (weight <= 0.f)
            return static_cast<float>(standard());

        // Start both responses from the same history and blend the integrators
        // as well as the output while crossing the resonance or cutoff boundary.
        const auto initial = ladder.states;
        const auto driven = ladder.processResonantXp(input, g, .01 * q, type == 25, lowCutoff);
        if (weight >= 1.f)
        {
            ladder.previousInput = input;
            return static_cast<float>(driven);
        }
        const auto updated = ladder.states;
        ladder.states = initial;
        const auto normal = standard();
        for (std::size_t i = 0; i < updated.size(); ++i)
            ladder.states[i] += weight * (updated[i] - ladder.states[i]);
        return static_cast<float>(normal + weight * (driven - normal));
    }
    if (type == 26)
        return static_cast<float>(ladders[channel].processBandPass4Mg(input, g, settings[resonance]));
    if (type == 20)
        return static_cast<float>(.98 * ladders[channel].processFourthOrder(
            input, g / (1.0 + g), .03958 * settings[resonance], false, 0.0, 0.0));
    if (type == 31 || type == 32)
    {
        const auto amount = settings[resonance] * .01;
        const auto xp = type == 31;
        const auto drive = xp ? .42 * amount : .055 * amount;
        const auto output = ladders[channel].processHighPass4(input, g / (1.0 + g),
            .03958 * settings[resonance], drive, xp);
        return static_cast<float>(output * (xp ? 1.0 + 7.92 * amount : 1.0));
    }
    if (type == 14)
        return 1.5f * std::floor(input * bitRedSteps + .5f) / bitRedSteps;
    if (type == 12 || type == 13)
    {
        const auto magnitude = std::abs(input);
        if (magnitude <= driveKnee)
            return input * driveGain;
        const auto excess = magnitude - driveKnee;
        const auto kneeOutput = driveKnee * driveGain;
        if (type == 13)
            return std::copysign(kneeOutput + excess * mechSlope, input);
        const auto amount = excess / (1.f - driveKnee);
        const auto driven = kneeOutput + (2.f / 3.f) * kneeOutput * amount * (2.f - amount);
        return input < 0.f ? -driven : driven;
    }
    if (type == 33)
    {
        if (primaryCoefficients.b0 == 0.0)
        {
            primaryBiquads[channel] = {};
            return 0.f;
        }
        return primaryBiquads[channel].process(input, primaryCoefficients);
    }
    if (type == 3)
    {
        // Apply both gains before the cascade so coefficient edits preserve the gain of past inputs.
        const auto driven = input * (primaryCoefficients.b0 * secondaryCoefficients.b0);
        const auto primary = primaryBiquads[channel].processUnitLowPass(driven, primaryCoefficients);
        const auto wet = secondaryBiquads[channel].processUnitLowPass(primary, secondaryCoefficients);
        return compressFatFilter(static_cast<float>(wet), damping);
    }
    const auto primary = primaryBiquads[channel].process(input, primaryCoefficients);
    switch (type)
    {
        case 0: return primary;
        case 1: return secondaryBiquads[channel].process(primary, secondaryCoefficients);
        case 2: return primary;
        case 4: return compressFatFilter(secondaryBiquads[channel].process(primary, secondaryCoefficients), damping);
        case 5: return compressFatFilter(primary, damping);
        case 6: case 7: return primary;
        default: return input;
    }
}

void Engine::processReverb(float& left, float& right)
{
    const auto wet = room.tick(left, right);
    const auto blend = settings[reverbMix] * .01f;
    left = left * (1.f - .5f * blend) + wet[0] * blend;
    right = right * (1.f - .5f * blend) + wet[1] * blend;
}

void Engine::process(float& left, float& right)
{
    const float dryL = left, dryR = right;
    const auto starting = startupFrame < stepControlFrames;
    const auto progress = static_cast<float>(startupFrame) / stepControlFrames;
    cutoffControlDistance = cutoffSlew.advance();
    if (stepControlDirty || stepControlFrame == 0)
        updateStepControl();
    const auto stepFraction = static_cast<float>(stepControlFrame) / stepControlFrames;
    const auto stepValue = [this, stepFraction](Destination d)
    {
        return interpolate(stepStart[d], stepEnd[d], stepFraction);
    };
    const auto gateStep = stepValue(gate);
    const auto panStep = stepValue(pan);
    const auto filterStep = stepValue(filter);
    const auto controlFrame = stepControlFrame;
    stepControlFrame = (stepControlFrame + 1) % stepControlFrames;
    const auto selectedType = static_cast<int>(settings[filterType]);
    const auto type = selectedType == 10 ? 8 : selectedType == 11 ? 9 : selectedType;

    const auto panFrequency = freeModulationRate(settings[panRate]);
    const auto modFrequency = freeModulationRate(settings[modRate]);
    const auto panLfo = lfoPhase(panPhase, panSync, panDivision, panFeel, panFrequency);
    const auto modLfo = lfoPhase(modPhase, modSync, modDivision, modFeel, modFrequency);
    const auto panAmount = settings[panOn] * settings[panDepth] * .01f;
    const auto panShapeIndex = static_cast<int>(settings[panShape]);
    const auto modShapeIndex = static_cast<int>(settings[modShape]);
    if (controlFrame == 0)
    {
        updateRandomLfo(panRandom, panShapeIndex, panLfo, panSync, panDivision, panFeel, panFrequency, 1.f);
        updateRandomLfo(filterRandom, modShapeIndex, modLfo, modSync, modDivision, modFeel, modFrequency, -1.f);
    }
    const bool triangle = panShapeIndex == 1 || panShapeIndex == 8;
    const bool reverse = triangle || panShapeIndex == 0 || panShapeIndex == 7
        || panShapeIndex == 2 || panShapeIndex == 3;
    const auto panPhaseOffset = triangle ? .25 : 0.0;
    if (settings[panSource])
    {
        panPosition = panAmount * (1.f - 2.f * panStep);
        panRamp = {panPosition, panPosition, false};
    }
    else
    {
        if (controlFrame == 0 || !panRamp.ready)
        {
            const auto increment = settings[panSync]
                ? beatIncrement / noteBeats(static_cast<int>(settings[panDivision]), static_cast<int>(settings[panFeel]))
                : panFrequency / rate;
            const auto nextPhase = panLfo + (stepControlFrames - controlFrame) * increment + panPhaseOffset;
            const auto target = panAmount * (isRandomLfo(panShapeIndex)
                ? panRandom.value : periodicControlWaveform(nextPhase, panShapeIndex));
            panRamp.retarget(reverse ? -target : target, rate);
        }
        panPosition = panRamp.value(stepFraction);
    }
    const auto modPhaseOffset = modShapeIndex == 1 || modShapeIndex == 8 ? .25
        : modShapeIndex == 4 || modShapeIndex == 9 ? .5 : 0.0;
    const bool stepModulation = settings[modSource] == 2.f;
    const bool lfoModulation = settings[modSource] == 1.f;
    const bool carrierAtLimit = type == 9 && cutoffControlDistance == 0.f;
    const auto modAmount = settings[filterModOn] * settings[modDepth] * .01f;
    float modTarget = 0.f;
    float finalModTarget = 0.f;
    if (lfoModulation)
    {
        if (controlFrame == 0 || !filterRamp.ready)
        {
            const auto increment = settings[modSync]
                ? beatIncrement / noteBeats(static_cast<int>(settings[modDivision]), static_cast<int>(settings[modFeel]))
                : modFrequency / rate;
            auto nextPhase = modLfo + (stepControlFrames - controlFrame) * increment + modPhaseOffset;
            if (carrierAtLimit && settings[modSync] && !isRandomLfo(modShapeIndex))
            {
                // At the ceiling, even rounding the LFO rate can change which
                // carrier subsample wraps. Keep the clock in seconds and Hz.
                const auto hz = static_cast<float>(increment * rate);
                const auto seconds = beat * 60.0 / bpm + (stepControlFrames - controlFrame) / rate;
                nextPhase = seconds * hz + modPhaseOffset;
            }
            const auto target = modAmount * (isRandomLfo(modShapeIndex)
                ? filterRandom.value : periodicControlWaveform(nextPhase, modShapeIndex));
            filterRamp.retarget(target, rate);
        }
        modTarget = filterRamp.value(stepFraction);
        finalModTarget = filterRamp.end;
    }
    else if (stepModulation)
    {
        modTarget = modAmount * (2.f * filterStep - 1.f);
        finalModTarget = modAmount * (2.f * stepEnd[filter] - 1.f);
    }
    if (settings[filterOn] && (stepModulation || lfoModulation))
    {
        // Limit the cutoff position at both grid points before interpolating.
        const auto minimum = 2.f * (cutoffControlDistance - std::max(1.f, cutoffControlDistance));
        const auto maximum = 2.f * cutoffControlDistance;
        const auto start = stepModulation ? modAmount * (2.f * stepStart[filter] - 1.f) : filterRamp.start;
        finalModTarget = std::clamp(finalModTarget, minimum, maximum);
        const auto initial = std::clamp(start, minimum, maximum);
        modTarget = interpolate(initial, finalModTarget, stepFraction);
        if (carrierAtLimit && lfoModulation && ringCarrier.controlFrame == 0)
        {
            // Reconstruct the held dial from its grid point. Each of the eight
            // increments rounds in dial space, independently of host block size.
            float position = 1.f + .5f * initial;
            const auto delta = (1.f + .5f * finalModTarget - position) / (stepControlFrames / carrierHoldFrames);
            for (int i = carrierHoldFrames; i <= controlFrame; i += carrierHoldFrames)
                position += delta;
            modTarget = 2.f * (position - 1.f);
        }
    }
    gateMix += coefficient * (settings[gateOn] - gateMix);
    panBlend += coefficient * (panAmount - panBlend);
    if (stepModulation || lfoModulation || (settings[filterOn] && type == 8 && combOffset == 0.f))
        modValue = modTarget;
    else
        modValue += modCoefficient * (modTarget - modValue);
    if (!lfoModulation)
        filterRamp = {modValue, modValue, false};
    const auto gateGain = interpolate(1.f, gateStep, gateMix);
    left *= gateGain;
    right *= gateGain;

    const auto panCenter = .5f * (left + right);
    left = interpolate(left, panCenter, panBlend) * (1.f - panPosition);
    right = interpolate(right, panCenter, panBlend) * (1.f + panPosition);

    // The first normalized Cutoff target includes modulation. The dial
    // starts at -1 (distance 2), with an 80 Hz floor. RingMod already
    // performs this ramp on its own eight-frame clock.
    if (starting && settings[filterOn] && type != 9)
    {
        const auto target = cutoffControlDistance - .5f * finalModTarget;
        cutoffControlDistance = std::min(1.f, interpolate(2.f, target, progress));
        modValue = 0.f;
    }
    if (controlCountdown-- <= 0)
    {
        if (settings[filterOn] && type == 8)
        {
            combTargetPeriod = static_cast<float>(rate / cutoffFrequency());
            if (combOffset == 0.f)
            {
                activeCombPeriod = combTargetPeriod;
                combOffset = previousCombOffset = std::round(activeCombPeriod);
                combFadeRemaining = combFadeSamples;
            }
        }
        else if (settings[filterOn] && type != 9)
            updateControl();
        controlCountdown = (type <= 8 || isWaveshaper(type) || isK20Hq(type)
                            || isLadderMode(type) || type == 33) ? filterControlFrames - 1 : shortFilterControlFrames - 1;
    }

    float ring = 0.f;
    // A changed target period starts a fade even when both taps round to the same sample.
    if (settings[filterOn] && type == 8 && combFadeRemaining == 0 && activeCombPeriod != combTargetPeriod)
    {
        activeCombPeriod = combTargetPeriod;
        previousCombOffset = combOffset;
        combOffset = std::round(activeCombPeriod);
        combFadeRemaining = combFadeSamples;
    }
    if (settings[filterOn] && type == 9)
        ring = ringCarrier.process(cutoffControlDistance, modValue, finalModTarget, rate);

    const float wetTarget = settings[flangeOn] ? settings[flangeMix] * .01f : 0.f;
    const float loopTarget = settings[flangeOn] ? settings[flangeFeedback] * .01f : 0.f;
    flangeWet += coefficient * (wetTarget - flangeWet);
    flangeLoop += coefficient * (loopTarget - flangeLoop);
    flangeBase += coefficient * (flangeTargetBase - flangeBase);
    flangeSweep += coefficient * (flangeTargetSweep - flangeSweep);

    const auto filterAmount = settings[filterMix] * .01f;
    const auto wetFraction = starting ? interpolate(-1.f, filterAmount, progress) : filterAmount;
    float* channels[] {&left, &right};
    if (settings[filterOn])
    {
        std::array<float, 2> wet {};
        if (type == 8)
        {
            // CombP retains the 44.1 kHz pole even when the host rate changes.
            constexpr auto combPlusDC = 1.f - static_cast<float>(1.0 - tau * 5.0 / 44100.0);
            const auto dc = selectedType == 10 ? combMinusDC : combPlusDC;
            for (int c = 0; c < 2; ++c)
            {
                auto tap = comb[c].read(combOffset);
                if (combFadeRemaining > 0)
                {
                    const auto amount = static_cast<float>(combFadeRemaining) / static_cast<float>(combFadeSamples);
                    tap = interpolate(tap, comb[c].read(previousCombOffset), amount);
                }
                comb[c].push(*channels[c] + tap * (selectedType == 10 ? -1.f : 1.f)
                    * (settings[resonance] * combFeedbackPerPercent));
                wet[c] = tap - combDC[c];
                combDC[c] += dc * wet[c];
            }
            // Both taps share a gain after the feedback paths. Follow the
            // louder channel and recover linearly over 7.5 seconds after each new peak.
            const auto peak = std::max(std::abs(wet[0]), std::abs(wet[1]));
            combEnvelope = std::clamp(peak, combEnvelope - combRelease, combEnvelope + combAttack);
            combGain = std::min(1.f, combGain + combGainStep);
            if (combEnvelope * combGain > 1.f)
            {
                combGain = 1.f / combEnvelope;
                combGainStep = (1.f - combGain) * combRecovery;
            }
            for (auto& sample : wet)
                sample *= combGain;
        }
        else if (type == 9)
            wet = {left * ring, right * ring};
        else
        {
            const auto wetLimit = type == 31 ? 16.f : type == 23 || type == 25 || type == 29 ? 8.f
                : type == 17 || type == 24 || type == 26 || isSvfHq(type) ? 4.f : 2.f;
            for (int c = 0; c < 2; ++c)
                wet[c] = std::clamp(processFilter(*channels[c], c, type), -wetLimit, wetLimit);
        }
        left = interpolate(left, wet[0], wetFraction);
        right = interpolate(right, wet[1], wetFraction);
    }
    if (combFadeRemaining > 0)
        --combFadeRemaining;

    if (settings[colorOn])
    {
        const auto presence = static_cast<double>(settings[excite]) * .01;
        const auto drive = 1.f + settings[saturation] * .04f;
        const std::array<float, 2> band {
            3.f * exciterFilters[0].process(left, exciterCoefficient, exciterDamping, 2),
            3.f * exciterFilters[1].process(right, exciterCoefficient, exciterDamping, 2)
        };
        // A shared detector follows its target without overshooting on either slope.
        const auto envelopeTarget = std::abs(band[0] + band[1]) / .006f;
        const auto low = std::max(0.f, exciterEnvelope - exciterRelease);
        const auto high = exciterEnvelope + exciterAttack;
        // At full wet, a uniform half-width of 0.1 gives a detector RMS of 0.058.
        const auto width = type == 28 && settings[filterOn] ? .001f * settings[filterMix] : 0.f;
        exciterEnvelope = width > 1.e-5f ? hp2ExciterTarget(envelopeTarget, low, high, width)
                                         : std::clamp(envelopeTarget, low, high);
        const auto wetGain = std::min(1.f, exciterEnvelope);
        float* channels[] {&left, &right};
        for (int c = 0; c < 2; ++c)
        {
            auto& x = *channels[c];
            const auto limited = std::clamp(x + wetGain * band[c], -.999f, .999f);
            x = static_cast<float>(x + presence * (static_cast<double>(limited) - x));
            if (drive > 1.f)
                x = softSaturate(x, drive);
        }
    }

    // Accumulate in single-precision table coordinates before reading the taps.
    const auto nextFlangePhase = flangePhase + flangePhaseIncrement;
    flangePhase = nextFlangePhase >= carrierSinePoints ? nextFlangePhase - carrierSinePoints : nextFlangePhase;
    const auto flangeInput = .5f * (left + right);
    const bool flangeAudible = settings[flangeOn] || flangeWet > .0001f;
    std::array<float, 2> flangeTaps {};
    if (flangeAudible)
    {
        for (int c = 0; c < 2; ++c)
        {
            const auto phase = static_cast<double>(flangePhase) / carrierSinePoints + .25 * c;
            const auto sweep = .5f + .5f * tableSine(phase, carrierSinePoints);
            flangeTaps[c] = flange.read(flangeBase + sweep * flangeSweep);
        }
    }
    // The two wet taps share one mono feedback history.
    flange.push(flangeInput + .5f * (flangeTaps[0] + flangeTaps[1]) * flangeLoop);
    for (int c = 0; c < 2; ++c)
    {
        auto& x = *channels[c];
        if (flangeAudible)
            x = interpolate(x, flangeTaps[c], .5f * flangeWet);

        if (settings[delayOn])
        {
            const auto tap = delay[c].read();
            const auto lowPassed = echoLowFilters[c].process(tap, echoLowPass, echoDamping, 0);
            const auto wet = echoHighFilters[c].process(lowPassed, echoHighPass, 1.0875f, 2);
            delay[c].push(x + wet * settings[delayFeedback] * .008f);
            x += wet * settings[delayMix] * .005f;
        }
    }

    if (settings[reverbOn])
        processReverb(left, right);

    beat += beatIncrement;
    mix += coefficient * (settings[masterMix] * .01f - mix);
    gain += coefficient * (targetGain - gain);
    active += coefficient * ((1.f - settings[bypass]) - active);
    if (starting)
    {
        // One dry/wet blend for the entire chain preserves the history of
        // downstream stages. Keep the bypass path independent of the ramp.
        const auto level = gain * progress;
        const auto blend = mix * progress;
        left = interpolate(dryL, level * interpolate(dryL, left, blend), active);
        right = interpolate(dryR, level * interpolate(dryR, right, blend), active);
        ++startupFrame;
    }
    else if (mix == 1.f && active == 1.f)
    {
        left *= gain;
        right *= gain;
    }
    else
    {
        left = interpolate(dryL, gain * interpolate(dryL, left, mix), active);
        right = interpolate(dryR, gain * interpolate(dryR, right, mix), active);
    }
}
}
