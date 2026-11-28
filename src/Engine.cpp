// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"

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

float smoothCoefficient(double seconds, double sampleRate)
{
    return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * sampleRate)));
}

float hashNoise(double cycle)
{
    auto seed = static_cast<std::uint32_t>(std::fmod(cycle + 4294967296.0, 4294967296.0));
    seed ^= seed >> 16;
    seed *= 0x7feb352du;
    seed ^= seed >> 15;
    seed *= 0x846ca68bu;
    seed ^= seed >> 16;
    return static_cast<float>(seed >> 8) / 8388607.5f - 1.f;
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
        case 5: return hashNoise(std::floor(phase));
        case 6: return interpolate(hashNoise(std::floor(phase)), hashNoise(std::floor(phase) + 1.0),
                                   t * t * (3.f - 2.f * t));
        default: return static_cast<float>(std::sin(phase * tau));
    }
}

double noteBeats(int division, int feel)
{
    return std::ldexp(1.0 / 16.0, division) * timing[feel];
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

float Engine::Filter::process(float input, float g, float k, int type)
{
    if (type >= 3 && type <= 5)
        input = std::tanh(2.4f * input) / 1.5f;

    const auto v1 = (s1 + g * (input - s2)) / (1.f + g * (g + k));
    const auto v2 = s2 + g * v1;
    s1 = 2.f * v1 - s1;
    s2 = 2.f * v2 - s2;
    const auto high = input - k * v1 - v2;

    switch (type)
    {
        case 1: case 4: return v1;
        case 2: case 5: return high;
        case 6: return input + v1 * (2.f - k);
        case 7: return v2 + high;
        default: return v2;
    }
}

void Engine::prepare(double sampleRate)
{
    rate = sampleRate;
    for (auto& line : flange) line.prepare(static_cast<std::size_t>(rate * .04));
    for (auto& line : delay) line.prepare(static_cast<std::size_t>(rate * 18.0));
    for (auto& line : comb) line.prepare(static_cast<std::size_t>(rate * .055));
    room.prepare(rate, 1);
    coefficient = smoothCoefficient(.008, rate);
    gateCoefficient = smoothCoefficient(.001, rate);
    highPassCoefficient = smoothCoefficient(1.0 / (tau * 2400.0), rate);
    reset();
}

void Engine::reset()
{
    for (auto& line : flange) line.clear();
    for (auto& line : delay) line.clear();
    for (auto& line : comb) line.clear();
    room.reset();
    configuredRoomSize = -1.f;
    beat = panPhase = modPhase = flangePhase = ringPhase = 0.0;
    wasPositioned = false;
    routes = {};
    filters = {};
    exciterLow = echoLow = echoOffset = {};
    active = gateGain = mix = gain = 1.f;
    panPosition = modValue = 0.f;
    flangeWet = flangeLoop = flangeBase = flangeSweep = 0.f;
    controlCountdown = 0;
}

void Engine::beginBlock(const Settings& newSettings, Transport time)
{
    // Clear history when a module is re-enabled so muted tails cannot reappear.
    if (!settings[filterOn] || settings[filterType] != newSettings[filterType])
    {
        filters = {};
        for (auto& line : comb) line.clear();
    }
    if (!settings[delayOn] && newSettings[delayOn])
    {
        for (auto& line : delay) line.clear();
        echoLow = echoOffset = {};
    }
    if (!settings[reverbOn] && newSettings[reverbOn])
    {
        room.reset();
        configuredRoomSize = -1.f;
    }
    settings = newSettings;
    bpm = std::clamp(time.bpm, 20.0, 400.0);
    beatIncrement = bpm / (60.0 * rate);
    beatsPerPattern = std::clamp(time.beatsPerBar, .25, 32.0)
                    * std::ldexp(1.0, static_cast<int>(settings[length]) - 3)
                    * timing[static_cast<int>(settings[lengthFeel])];
    const bool positioned = time.playing && time.hasPosition;
    const bool seek = positioned && (!wasPositioned || std::abs(time.beat - beat) > .25);
    if (positioned)
        beat = time.beat;
    wasPositioned = positioned;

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

    const auto samplesPerMs = static_cast<float>(rate * .001);
    flangeTargetBase = settings[flangeDelay] * samplesPerMs;
    flangeTargetSweep = settings[flangeDepth] * .18f * samplesPerMs;
    if (flangeBase == 0.f)
    {
        flangeBase = flangeTargetBase;
        flangeSweep = flangeTargetSweep;
    }
    targetGain = std::pow(10.f, settings[output] / 20.f);
    echoCoefficient = smoothCoefficient(1.0 / (tau * settings[delayCutoff]), rate);
    damping = interpolate(1.8f, .14f, settings[resonance] * .01f);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto seconds = settings[delaySync]
            ? noteBeats(static_cast<int>(settings[ch == 0 ? delayLeftDivision : delayRightDivision]),
                        static_cast<int>(settings[delayFeel])) * 60.0 / bpm
            : settings[ch == 0 ? delayLeft : delayRight] * .001;
        targetEcho[ch] = static_cast<float>(seconds * rate);
        if (echoOffset[ch] == 0.f)
            echoOffset[ch] = targetEcho[ch];
    }

    if (settings[reverbOn] && settings[reverbSize] != configuredRoomSize)
    {
        configuredRoomSize = settings[reverbSize];
        const float size = configuredRoomSize * .01f;
        logisth::ReverbControls controls;
        controls.reverbDecay = interpolate(.3f, 5.f, size);
        room.configure(controls, size, .45f);
    }
    controlCountdown = 0;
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
        }
    }
}

float Engine::sequence(Destination destination, double position)
{
    const auto& route = routes[destination];
    auto& visiblePattern = playheads.patterns[destination];
    auto& visibleStep = playheads.steps[destination];
    if (route.triggered < 0 && route.count == 0)
    {
        visiblePattern = visibleStep = -1;
        return destination == gate ? 1.f : .5f;
    }

    const auto cycle = std::floor(position);
    const auto index = static_cast<int>(std::fmod(cycle, std::max(1, route.count)));
    visiblePattern = route.triggered >= 0 ? route.triggered
        : route.patterns[(index + route.count) % route.count];

    const auto cursor = static_cast<float>(wrap(position) * stepCount);
    const auto pair = std::min(7, static_cast<int>(cursor) / 2);
    const auto local = cursor - 2.f * static_cast<float>(pair);
    const auto split = 1.f - .009f * settings[swing];
    const bool second = local >= split;
    const auto fraction = second ? (local - split) / (2.f - split) : local / split;
    const int step = pair * 2 + (second ? 1 : 0);
    visibleStep = step;

    const auto& pattern = settings.patterns[visiblePattern];
    const auto previous = (step + stepCount - 1) % stepCount;
    const bool continues = pattern.ties[previous] && (step != 0 || route.count <= 1 || route.triggered >= 0);
    const bool extends = pattern.ties[step] && (step != stepCount - 1 || route.count <= 1 || route.triggered >= 0);
    const float a = settings[attack] * .01f;
    const float h = settings[sustain] * .01f;
    const float d = settings[decay] * .01f;
    const auto level = [&pattern](int at)
    {
        const auto value = pattern.levels[at];
        return pattern.velocity ? value : (value > 0.f ? 1.f : 0.f);
    };

    if (a > 0.f && fraction < a)
        return interpolate(continues ? level(previous) : 0.f, level(step), fraction / a);
    if (extends || fraction < (continues ? h : a + h))
        return level(step);
    const auto elapsed = fraction - (continues ? h : a + h);
    return d > 0.f ? level(step) * std::max(0.f, 1.f - elapsed / d) : 0.f;
}

double Engine::lfoPhase(double& phase, Param sync, Param division, Param feel, Param speed)
{
    const auto free = phase;
    phase += settings[speed] / rate;
    if (phase >= 1048576.0)
        phase -= 1048576.0;
    return settings[sync]
        ? beat / noteBeats(static_cast<int>(settings[division]), static_cast<int>(settings[feel]))
        : free;
}

void Engine::updateControl()
{
    const auto modulated = std::clamp(settings[cutoff] * std::exp2(modValue * 4.98f), 20.f,
                                     static_cast<float>(std::min(20000.0, rate * .45)));
    filterCoefficient = static_cast<float>(std::tan(tau * .5 * modulated / rate));
}

void Engine::processReverb(float& left, float& right)
{
    const auto wet = room.tick(left, right);
    const auto blend = settings[reverbMix] * .01f;
    left = interpolate(left, wet[0], blend);
    right = interpolate(right, wet[1], blend);
}

void Engine::process(float& left, float& right)
{
    const float dryL = left, dryR = right;
    const auto position = [this](Destination d)
    {
        return (beat - (routes[d].triggered < 0 ? 0.0 : routes[d].origin)) / beatsPerPattern;
    };
    const auto gateStep = sequence(gate, position(gate));
    const auto panStep = sequence(pan, position(pan));
    const auto filterStep = sequence(filter, position(filter));

    const auto panLfo = lfoPhase(panPhase, panSync, panDivision, panFeel, panRate);
    const auto modLfo = lfoPhase(modPhase, modSync, modDivision, modFeel, modRate);
    const auto panTarget = settings[panOn] * settings[panDepth] * .01f
        * (settings[panSource] ? 1.f - 2.f * panStep : waveform(panLfo, static_cast<int>(settings[panShape])));
    const auto modTarget = settings[modDepth] * .01f * (settings[modSource] == 2.f ? 2.f * filterStep - 1.f
        : settings[modSource] == 1.f ? waveform(modLfo, static_cast<int>(settings[modShape])) : 0.f);
    gateGain += gateCoefficient * ((settings[gateOn] ? gateStep : 1.f) - gateGain);
    panPosition += gateCoefficient * (panTarget - panPosition);
    modValue += gateCoefficient * (modTarget - modValue);
    left *= gateGain;
    right *= gateGain;

    if (settings[colorOn])
    {
        const auto presence = settings[excite] * .01f;
        const auto drive = 1.f + settings[saturation] * .045f;
        float* channels[] {&left, &right};
        for (int c = 0; c < 2; ++c)
        {
            auto& x = *channels[c];
            exciterLow[c] += highPassCoefficient * (x - exciterLow[c]);
            const auto high = x - exciterLow[c];
            x += presence * (std::tanh(3.f * high) - high * .8f) * .48f;
            if (drive > 1.f)
                x = interpolate(x, std::tanh(x * drive) / std::tanh(drive), settings[saturation] * .01f);
        }
    }

    left *= std::sqrt(1.f - panPosition);
    right *= std::sqrt(1.f + panPosition);

    if (controlCountdown-- <= 0)
    {
        if (settings[filterOn])
            updateControl();
        controlCountdown = 7;
    }

    const auto type = static_cast<int>(settings[filterType]);
    float combOffset = 1.f, ring = 0.f;
    if (settings[filterOn] && type >= 8)
    {
        const auto hz = std::clamp(settings[cutoff] * std::exp2(4.98 * modValue), 20.0, rate * .45);
        if (type == 8)
            combOffset = static_cast<float>(rate / hz);
        else
        {
            ringPhase = wrap(ringPhase + hz / rate);
            ring = static_cast<float>(std::sin(tau * ringPhase));
        }
    }

    const float wetTarget = settings[flangeOn] ? settings[flangeMix] * .01f : 0.f;
    const float loopTarget = settings[flangeOn] ? settings[flangeFeedback] * .01f : 0.f;
    flangeWet += coefficient * (wetTarget - flangeWet);
    flangeLoop += coefficient * (loopTarget - flangeLoop);
    flangeBase += coefficient * (flangeTargetBase - flangeBase);
    flangeSweep += coefficient * (flangeTargetSweep - flangeSweep);

    float* channels[] {&left, &right};
    for (int c = 0; c < 2; ++c)
    {
        auto& x = *channels[c];
        if (settings[filterOn])
        {
            float wet;
            if (type == 8)
            {
                const auto tap = comb[c].read(combOffset);
                comb[c].push(x + tap * settings[resonance] * .009f);
                wet = (x + tap) * .5f;
            }
            else if (type == 9)
                wet = x * ring;
            else
                wet = filters[c].process(x, filterCoefficient, damping, type);
            x = interpolate(x, wet, settings[filterMix] * .01f);
        }

        if (settings[flangeOn] || flangeWet > .0001f)
        {
            const auto sweep = static_cast<float>(.5 + .5 * std::sin((flangePhase + .25 * c) * tau));
            const auto tap = flange[c].read(flangeBase + sweep * flangeSweep);
            // Keep the sum of the absolute gains in the feedback line at unity.
            flange[c].push(x * (1.f - std::abs(flangeLoop)) + tap * flangeLoop);
            x = interpolate(x, tap, flangeWet);
        }
        else
        {
            // Keep dry history available when the module is switched back on.
            flange[c].push(x);
        }

        if (settings[delayOn])
        {
            echoOffset[c] += coefficient * (targetEcho[c] - echoOffset[c]);
            const auto tap = delay[c].read(echoOffset[c]);
            echoLow[c] += echoCoefficient * (tap - echoLow[c]);
            delay[c].push(x + echoLow[c] * settings[delayFeedback] * .01f);
            x = interpolate(x, echoLow[c], settings[delayMix] * .01f);
        }
    }

    if (settings[reverbOn])
        processReverb(left, right);

    flangePhase = wrap(flangePhase + settings[flangeRate] / rate);
    beat += beatIncrement;
    mix += coefficient * (settings[masterMix] * .01f - mix);
    gain += coefficient * (targetGain - gain);
    active += coefficient * ((1.f - settings[bypass]) - active);
    left = interpolate(dryL, gain * interpolate(dryL, left, mix), active);
    right = interpolate(dryR, gain * interpolate(dryR, right, mix), active);
}
}
