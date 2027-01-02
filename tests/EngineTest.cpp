// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "LegacyRandom.h"
#include "Presets.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace apflex;

namespace
{
constexpr double rate = 48000.0;

void require(bool result, const char* assertion)
{
    if (result) return;
    std::cerr << assertion << '\n';
    std::exit(1);
}

float processConstant(Engine& e, int samples, float value = 1.f)
{
    float left = 0.f, right = 0.f;
    for (int n = 0; n < samples; ++n)
    {
        left = right = value;
        e.process(left, right);
    }
    return left;
}

void testSequence()
{
    auto s = defaults();
    s.values[attack] = s.values[decay] = 0;
    s.values[sustain] = 100;
    s.patterns[0].levels = {};
    s.patterns[0].levels[0] = 1.f;
    s.patterns[1].routes[gate] = true;
    s.patterns[2].routes[pan] = true;
    s.patterns[3].routes[filter] = true;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {120, 4, 0, true, true});
    require(processConstant(e, 1000) > .99f, "First gate step must let audio through");
    require(processConstant(e, 7000) < 1.e-5f, "Following zero gate step must close");
    const auto heads = e.getPlayheads();
    require(heads.patterns[gate] == 0 && heads.patterns[pan] == 2 && heads.patterns[filter] == 3,
            "Three independent route chains");
    e.beginBlock(s, {120, 4, 4, true, true});
    require(processConstant(e, 1000) > .99f && e.getPlayheads().patterns[gate] == 1,
            "A second routed gate pattern starts at bar two");
    e.beginBlock(s, {120, 3, 3, true, true});
    require(processConstant(e, 1000) > .99f && e.getPlayheads().patterns[gate] == 1,
            "Pattern length counts beats in the current time signature");

    s.values[midiTrigger] = 1;
    s.patterns[4].levels = {};
    e.beginBlock(s, {120, 4, 0, true, true});
    e.trigger(52);
    e.trigger(63);
    e.trigger(74);
    require(processConstant(e, 800) < 1.e-5f, "MIDI-selected gate pattern closes");
    const auto afterMidi = e.getPlayheads();
    require(afterMidi.patterns[gate] == 4 && afterMidi.patterns[filter] == 3 && afterMidi.patterns[pan] == 2,
            "MIDI note octaves select the correct destination");

    s.values[midiTrigger] = 0;
    s.patterns[1].routes[gate] = false;
    s.patterns[0].levels[1] = .4f;
    s.patterns[0].ties[0] = true;
    s.values[sustain] = 20.f;
    s.values[attack] = 20.f;
    e.beginBlock(s, {120, 4, .15, true, true});
    const auto descent = processConstant(e, 400);
    require(descent > .78f && descent < .88f, "Tie begins to glide after the first step's sustain");
    e.beginBlock(s, {120, 4, .25, true, true});
    const auto boundary = processConstant(e, 700);
    require(boundary > .458f && boundary < .475f, "The tie continues across the boundary into the next attack");
    require(std::abs(processConstant(e, 1500) - .4f) < .002f, "The tied step holds its level after its attack");

    s.patterns[1].routes[gate] = true;
    s.patterns[1].levels.front() = .2f;
    s.patterns[1].levels.back() = .6f;
    s.patterns[1].ties.back() = true;
    e.beginBlock(s, {120, 4, 4, true, true});
    const auto wrapped = processConstant(e, 600);
    require(wrapped > .24f && wrapped < .27f, "A chained pattern's first step uses its own last-step tie");
}

void testSwingAndRelease()
{
    auto s = defaults();
    s.values[attack] = 0;
    s.values[sustain] = 25;
    s.values[decay] = 0;
    s.values[swing] = 25;
    s.patterns[0].levels.fill(1.f);
    Engine e;
    e.prepare(rate);
    const auto firstBeat = [&](float beat)
    {
        e.beginBlock(s, {120, 4, beat, true, true});
        float l = 1.f, r = 1.f;
        e.process(l, r);
        return e.getPlayheads().steps[gate];
    };
    require(firstBeat(.29f) == 0, "Swing lengthens the first step of a pair");
    require(firstBeat(.33f) == 1, "Swing delays the second step without shifting the next pair");
    require(firstBeat(.50f) == 2, "Swing preserves the duration of the step pair");

    // The 7500-sample first step has 375 samples of attack, 1875 of sustain, and 375 of release.
    e.reset();
    e.beginBlock(s, {120, 4, 0, true, true});
    const auto fade = processConstant(e, 2355);
    require(fade > .65f && fade < .85f, "Zero Decay still provides a short fade at the end of sustain");
    require(processConstant(e, 1200) < .001f, "The minimum release ends before the next step");

    s.values[swing] = 100.f;
    require(firstBeat(.49f) == 0 && firstBeat(.50f) == 2,
            "Full swing gives the second step of each pair zero duration");
}

void testSequenceEditingAndEnvelope()
{
    auto s = defaults();
    s.values[gateOn] = 1.f;
    s.values[attack] = s.values[sustain] = s.values[decay] = 100.f;
    s.patterns[0].routes[gate] = true;
    s.patterns[0].levels.fill(.25f);
    s.patterns[0].velocity = false;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {120, 4, .125, true, true});
    require(std::abs(processConstant(e, 500) - .25f) < .001f,
            "The binary editor retains stored levels and the normalized attack reaches its plateau");
    e.beginBlock(s, {120, 4, .2167, true, true});
    const auto release = processConstant(e, 500);
    require(release > .01f && release < .08f, "An overlong envelope reaches the release before the next step");

    e.reset();
    s.values[attack] = 0.f;
    s.values[sustain] = 30.f;
    s.values[decay] = 0.f;
    s.patterns[0].levels[0] = 0.f;
    s.patterns[0].levels[1] = 1.f;
    e.beginBlock(s, {120, 4, 0, true, true});
    processConstant(e, 3000);
    e.beginBlock(s, {120, 4, .25, true, true});
    const auto onset = processConstant(e, 30);
    require(onset > .04f && onset < .22f, "The zero Attack setting retains the measured onset ramp");
}

void testFilterLfoControlRamp()
{
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 0.f;
    settings.values[filterMix] = 100.f;
    settings.values[resonance] = 0.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.5f);
    settings.values[filterModOn] = 1.f;
    settings.values[modSource] = 1.f;
    settings.values[modShape] = 4.f;
    settings.values[modDepth] = 80.f;
    settings.values[modSync] = 0.f;
    settings.values[modRate] = 5.f;

    Engine engine;
    engine.prepare(rate);
    engine.beginBlock(settings, {120, 4, 0, true, true});
    processConstant(engine, 128, 0.f);
    // At frame 128 the square has moved Cutoff by two intervals of 64/480.
    const auto distance = .5 + 128. / 480.;
    const auto frequency = 80. - 3980. * std::log10(distance);
    const auto g = std::tan(3.141592653589793 * frequency / rate);
    const auto firstImpulseSample = g * g / (1. + g + g * g);
    require(std::abs(processConstant(engine, 1) - firstImpulseSample) < 1.e-6,
            "The square Filter Mod follows the measured cutoff slew");
}

void testBandPassCoefficientChanges()
{
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 4.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.49f);
    settings.values[resonance] = 72.f;
    settings.values[filterModOn] = 1.f;
    settings.values[modSource] = 1.f;
    settings.values[modDepth] = 100.f;
    settings.values[modRate] = 5.04f;
    settings.values[modSync] = 0.f;

    Engine engine;
    engine.prepare(rate);
    engine.beginBlock(settings, {});
    float peak = 0.f;
    for (int n = 0; n < 8000; ++n)
    {
        // Keep this coefficient test below the Fat saturation knee.
        float left = .044f * std::sin(n * .18f) + .036f * std::sin(n * .521f);
        float right = 0.f;
        engine.process(left, right);
        peak = std::max(peak, std::abs(left));
    }
    require(std::abs(peak - .55330f) < .01f,
            "BP2 Fat retains the band-pass state across changing cutoff and damping");
}

void testImportedStartup()
{
    Engine engine;
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.legacyStartup = true;

    for (double sampleRate : {44100.0, 48000.0, 96000.0})
    {
        engine.prepare(sampleRate);
        for (int n = 0; n < 128; ++n)
        {
            if (n % 13 == 0)
                engine.beginBlock(settings, {});
            float left = .25f, right = -.5f;
            engine.process(left, right);
            const auto progress = std::min(n, 64) / 64.f;
            require(left == .25f * progress && right == -.5f * progress,
                    "Imported master gain reaches unity in 64 frames across short host blocks");
        }
    }

    // LP2 BQ, constant 0.25 input, Cutoff dial at 0.5. Remove the master
    // gain from the measured VST2 samples but retain both startup ramps.
    engine.prepare(rate);
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[filterType] = 0.f;
    settings.values[resonance] = 0.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.5f);
    constexpr std::array<int, 8> frames {1, 16, 32, 48, 63, 64, 80, 127};
    constexpr std::array<float, 8> targets {
        .00396537f, .07020251f, .12499998f, .12482656f, .08252544f, .08401233f, .27462345f, .25079351f
    };
    for (int block : {1, 17, 256})
    {
        engine.reset();
        std::size_t next = 0;
        for (int n = 0; n <= frames.back(); ++n)
        {
            if (n % block == 0)
                engine.beginBlock(settings, {});
            float left = .25f, right = 0.f;
            engine.process(left, right);
            if (n == frames[next])
            {
                require(std::abs(left - targets[next]) < .00015f && right == 0.f,
                        "Imported Cutoff and Filter Mix follow the first control interval");
                ++next;
            }
        }
    }

    settings.values[bypass] = 1.f;
    engine.reset();
    engine.beginBlock(settings, {});
    require(processConstant(engine, 1, .25f) == .25f, "Imported bypass stays dry at startup");
    engine.reset();
    settings = initPreset();
    settings.values[bypass] = 0.f;
    engine.beginBlock(settings, {});
    require(processConstant(engine, 1, .25f) == .25f, "Native programs retain immediate output");
}

void testRingCarrierStartup()
{
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 9.f;
    settings.values[filterMix] = 100.f;
    settings.values[filterModOn] = 0.f;
    settings.values[cutoff] = 360.9127f;
    Engine engine;
    engine.prepare(rate);
    const auto render = [&](int blockSize)
    {
        engine.reset();
        float output = 0.f;
        constexpr int sample = 64;
        for (int offset = 0; offset <= sample; offset += blockSize)
        {
            engine.beginBlock(settings, {120, 4, offset / 24000., true, true});
            output = processConstant(engine, std::min(blockSize, sample + 1 - offset));
        }
        return output;
    };
    // Reference capture at normalized Cutoff 0.15 and unity wet mix.
    require(std::abs(render(256) - .65701f) < .0002f && std::abs(render(23) - .65701f) < .0002f,
            "RingMod reaches its measured phase after startup, independent of host block size");
}

void testRingCarrierModulation()
{
    struct Probe { float position, shape; int frame; float expected; };
    const std::array<Probe, 2> probes {{
        {.17f, 4.f, 259, .1186022f},
        {.72f, 0.f, 4232, -.0326699f},
    }};
    Engine engine;
    engine.prepare(rate);
    for (const auto& probe : probes)
    {
        auto settings = defaults();
        settings.values[gateOn] = 0.f;
        settings.values[filterOn] = 1.f;
        settings.values[filterType] = 9.f;
        settings.values[filterMix] = 100.f;
        settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - probe.position);
        settings.values[filterModOn] = 1.f;
        settings.values[modSource] = 1.f;
        settings.values[modShape] = probe.shape;
        settings.values[modDepth] = 71.f;
        settings.values[modRate] = 5.04f;
        settings.values[modSync] = 0.f;

        engine.reset();
        engine.beginBlock(settings, {120, 4, 0, true, true});
        require(std::abs(processConstant(engine, probe.frame + 1) - probe.expected) < .00025f,
                "RingMod holds its carrier frequency and interpolates bounded cutoff targets");
    }
}

void testRingCarrierAtMaximumCutoff()
{
    // Samples of a 0.13 DC input in the reference at 97 BPM and 48 kHz.
    // A one-subsample slip at a phase reset is audible many blocks later.
    struct Probe { std::uint32_t seed; float shape, depth, division, feel; int frame; float expected; };
    const std::array<Probe, 4> probes {{
        {1797638235u, 5.f, 100.f, 4.f, 0.f, 59526, -.05628541f},
        {1797638244u, 0.f,  50.f, 2.f, 2.f, 43769, -.12695628f},
        {1797638251u, 2.f,  50.f, 2.f, 2.f, 94206,  .11425332f},
        {1797638720u, 6.f,  95.f, 6.f, 0.f, 60704, -.03768947f},
    }};
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 9.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 16000.f;
    settings.values[filterModOn] = 1.f;
    settings.values[modSource] = 1.f;
    settings.values[modSync] = 1.f;
    for (const auto& probe : probes)
    {
        settings.values[modShape] = probe.shape;
        settings.values[modDepth] = probe.depth;
        settings.values[modDivision] = probe.division;
        settings.values[modFeel] = probe.feel;
        Engine engine(probe.seed);
        engine.prepare(rate);
        for (const int blockSize : {256, 113})
        {
            engine.reset();
            float output = 0.f;
            for (int n = 0; n <= probe.frame; n += blockSize)
            {
                engine.beginBlock(settings, {97, 4, n * 97.0 / (60.0 * rate), true, true});
                output = processConstant(engine, std::min(blockSize, probe.frame + 1 - n), .13f);
            }
            require(std::abs(output - probe.expected) < .00025f,
                    "RingMod preserves carrier phase at maximum Cutoff across host blocks");
        }
    }
}

void testPanLaws()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[panOn] = 1;
    s.values[panDepth] = 100;
    s.values[panRate] = 8;
    s.values[panSync] = 0;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {});
    float peak = 0.f;
    for (int n = 0; n < 15000; ++n)
    {
        float l = .25f, r = .25f;
        e.process(l, r);
        require(std::abs(l + r - .5f) < .00001f, "Auto Pan preserves the sum of equal stereo inputs");
        peak = std::max(peak, l);
    }
    require(peak > .499f && peak <= .5f, "Full-depth panning doubles the gain at the extreme");

    s.values[panDepth] = 50;
    e.reset();
    e.beginBlock(s, {});
    float minLeft = 1.f, maxLeft = 0.f, minRight = 1.f, maxRight = 0.f;
    for (int n = 0; n < 18000; ++n)
    {
        float l = 1.f, r = 0.f;
        e.process(l, r);
        if (n < 6000)
            continue;
        minLeft = std::min(minLeft, l);
        maxLeft = std::max(maxLeft, l);
        minRight = std::min(minRight, r);
        maxRight = std::max(maxRight, r);
    }
    require(std::abs(minLeft - .375f) < .001f && std::abs(maxLeft - 1.125f) < .001f
                && std::abs(minRight - .125f) < .001f && std::abs(maxRight - .375f) < .001f,
            "At half depth, a left-only input retains 75% on the left and mixes 25% into the right before panning");

    s.values[panDepth] = 100;
    s.values[panShape] = 4;
    e.reset();
    e.beginBlock(s, {});
    float last = .25f, jump = 0.f;
    for (int n = 0; n < 15000; ++n)
    {
        const float l = processConstant(e, 1, .25f);
        jump = std::max(jump, std::abs(l - last));
        last = l;
    }
    require(jump > .00103f && jump < .00105f, "Square panning slews across its full range in 10 ms");
}

void testSequencerControlGrid()
{
    auto settings = defaults();
    settings.values[attack] = settings.values[decay] = 0.f;
    settings.values[sustain] = 30.f;
    settings.patterns[0].levels = {};
    settings.patterns[0].levels[1] = 1.f;
    Engine engine;
    engine.prepare(rate);
    constexpr int sample = 5984;
    const auto render = [&](int blockSize)
    {
        engine.reset();
        float output = 0.f;
        for (int offset = 0; offset <= sample; offset += blockSize)
        {
            engine.beginBlock(settings, {120, 4, offset / 24000., true, true});
            output = processConstant(engine, std::min(blockSize, sample + 1 - offset));
        }
        return output;
    };
    // At 5952 the step is still muted. At 6016 the 300-sample attack
    // has advanced 16 samples. Frame 5984 lies halfway between them.
    constexpr float midpoint = 8.f / 300.f;
    require(std::abs(render(256) - midpoint) < 2.e-6f
                && std::abs(render(173) - midpoint) < 2.e-6f,
            "The 64-sample gate interpolation is independent of host block boundaries");

    settings.patterns[0].levels[0] = .8f;
    settings.patterns[0].levels[1] = 0.f;
    settings.patterns[0].ties[0] = true;
    engine.reset();
    engine.beginBlock(settings, {120, 4, 0, true, true});
    require(processConstant(engine, 5000) == 0.f, "A tie to a muted step does not extend the preceding step");
}

void testTripletPatternBoundary()
{
    auto settings = defaults();
    settings.values[length] = 2.f;
    settings.values[lengthFeel] = 1.f;
    settings.values[attack] = settings.values[decay] = 0.f;
    settings.values[sustain] = 100.f;
    settings.patterns[0].routes[gate] = settings.patterns[1].routes[gate] = true;
    settings.patterns[0].levels.fill(1.f);
    settings.patterns[1].levels.fill(.25f);
    settings.patterns[0].ties.fill(true);
    settings.patterns[1].ties.fill(true);
    Engine engine;
    engine.prepare(rate);

    // A half-bar triplet at 120 BPM lasts exactly 32,000 frames. Its new
    // value is the right endpoint of the preceding 64-frame control ramp.
    constexpr int midpoint = 31968;
    for (const int blockSize : {256, 173})
    {
        engine.reset();
        float output = 0.f;
        for (int offset = 0; offset <= midpoint; offset += blockSize)
        {
            engine.beginBlock(settings, {120, 4, offset / 24000., true, true});
            output = processConstant(engine, std::min(blockSize, midpoint + 1 - offset));
        }
        require(std::abs(output - .625f) < 2.e-6f,
                "The sequencer reaches the next triplet pattern at an exact control-grid boundary");
    }
}

void testEchoAndReset()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[delayOn] = 1;
    s.values[delaySync] = 0;
    s.values[delayLeft] = 100;
    s.values[delayRight] = 200;
    s.values[delayFeedback] = 0;
    s.values[delayMix] = 100;
    s.values[delayCutoff] = 18000;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {});
    int firstLeft = -1, firstRight = -1;
    for (int n = 0; n < 10000; ++n)
    {
        float l = n == 0 ? 1.f : 0.f, r = l;
        e.process(l, r);
        if (n == 0)
            require(l == 1.f && r == 1.f, "Maximum delay mix retains the dry signal at full gain");
        if (n > 0 && firstLeft < 0 && std::abs(l) > .0001f) firstLeft = n;
        if (n > 0 && firstRight < 0 && std::abs(r) > .0001f) firstRight = n;
    }
    require(firstLeft == 4800 && firstRight == 9600, "Independent stereo echoes at 100 and 200 ms");
    s.values[delayLeft] = 100.01f;
    s.values[delayRight] = 100.02f;
    e.reset();
    e.beginBlock(s, {});
    for (int n = 0; n <= 4801; ++n)
    {
        float l = n == 0 ? 1.f : 0.f, r = l;
        e.process(l, r);
        if (n > 0 && n < 4800)
            require(l == 0.f && r == 0.f, "Free echo cannot precede its integer tap");
        if (n == 4800)
            require(l > .0001f && l == r, "Free echo truncates both steady tap offsets to whole samples");
    }
    e.reset();
    e.beginBlock(s, {});
    require(processConstant(e, 10000, 0.f) == 0.f, "Reset invalidates stored echoes");

    const auto firstEcho = [&](float rightTiming)
    {
        s.values[delayRightFeel] = rightTiming;
        e.reset();
        e.beginBlock(s, {120, 4, 0, true, true});
        std::array<int, 2> first {-1, -1};
        for (int n = 0; n < 54000 && (first[0] < 0 || first[1] < 0); ++n)
        {
            float l = n == 0 ? 1.f : 0.f, r = l;
            e.process(l, r);
            if (n > 0 && first[0] < 0 && std::abs(l) > .0001f) first[0] = n;
            if (n > 0 && first[1] < 0 && std::abs(r) > .0001f) first[1] = n;
        }
        return first;
    };
    // FXP dial values can round to the next sample in the host's millisecond
    // parameter. The original tap should survive that round trip on each side.
    s.values[delayLeft] = 1115.000244140625f;
    s.values[delayRight] = 374.95831298828125f;
    s.importedDelays[0] = {.37f, s[delayLeft]};
    s.importedDelays[1] = {.619f, s[delayRight]};
    require(firstEcho(0) == std::array<int, 2>{53519, 17998}, "Both imported free delays retain their sample positions");
    s.values[delayRight] = 100.f;
    require(firstEcho(0) == std::array<int, 2>{53519, 4800}, "Editing the right time keeps the left dial precise");
    s.values[delayLeft] = 1115.f;
    require(firstEcho(0) == std::array<int, 2>{53520, 4800}, "An edited time uses the host value");

    s.values[delaySync] = 1;
    s.values[delayLeftDivision] = s.values[delayRightDivision] = 3;
    s.values[delayFeel] = 1;
    require(firstEcho(0) == std::array<int, 2>{8000, 8000}, "Legacy Follow Left timing applies to both channels");
    require(firstEcho(3) == std::array<int, 2>{8000, 17999}, "Left triplet and right dotted echo run independently");
}

void testEchoResize()
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[delayOn] = 1.f;
    settings.values[delaySync] = 0.f;
    settings.values[delayLeft] = 5.f;
    settings.values[delayRight] = 7.f;
    settings.values[delayFeedback] = 0.f;
    settings.values[delayMix] = 100.f;
    Engine engine;
    engine.prepare(rate);

    for (const auto& [newTime, firstExpected] : std::array<std::pair<float, int>, 2> {{{10.f, 480}, {2.f, 129}}})
    {
        engine.reset();
        engine.beginBlock(settings, {});
        int firstLeft = -1, firstRight = -1;
        for (int n = 0; n < 800; ++n)
        {
            if (n == 128)
            {
                auto changed = settings;
                changed.values[delayLeft] = newTime;
                engine.beginBlock(changed, {});
            }
            float left = n == 0 ? 1.f : 0.f, right = left;
            engine.process(left, right);
            if (n != 0 && firstLeft < 0 && std::abs(left) > .0001f) firstLeft = n;
            if (n != 0 && firstRight < 0 && std::abs(right) > .0001f) firstRight = n;
        }
        require(firstLeft == firstExpected && firstRight == 336,
                "Changing an echo length preserves or wraps only that channel's buffer cursor");
    }
}

void testEchoDamping()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[delayOn] = 1;
    s.values[delaySync] = 0;
    s.values[delayLeft] = s.values[delayRight] = 100;
    s.values[delayFeedback] = 0;
    s.values[delayCutoff] = 1278;
    s.values[delayMix] = 100;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {});
    float peak = 0.f, minimum = 0.f;
    for (int n = 0; n < 5400; ++n)
    {
        float l = n == 0 ? 1.f : 0.f, r = 0.f;
        e.process(l, r);
        require(r == 0.f, "A left-only echo must not leak to the right");
        if (n >= 4800)
        {
            peak = std::max(peak, l);
            minimum = std::min(minimum, l);
        }
    }
    require(std::abs(peak - .0359f) < .001f && std::abs(minimum + .0223f) < .001f,
            "Echo damping rounds the onset and removes the DC component of the repeat");
}

void testCombResponse()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[filterOn] = 1;
    s.values[filterType] = 8;
    s.values[cutoff] = 623;
    s.values[resonance] = 76.5f;
    s.values[filterMix] = 100;
    Engine e;
    e.prepare(rate);
    for (int type : {8, 10})
    {
        s.values[filterType] = static_cast<float>(type);
        e.reset();
        e.beginBlock(s, {});
        for (int n = 0; n <= 154; ++n)
        {
            float l = n == 0 ? .5f : 0.f, r = 0.f;
            e.process(l, r);
            require(r == 0.f, "Comb keeps its feedback paths independent");
            if (n < 77)
                require(l == 0.f, "A fully wet comb has no undelayed output");
            if (n == 77)
                require(std::abs(l - .5f) < .0001f, "The first comb tap is one cutoff period later at unity gain");
            if (n == 78)
            {
                const auto residual = type == 8 ? -.00035619736f : -.00032725930f;
                require(std::abs(l - residual) < 1.e-7f, "CombP and CombM retain distinct DC poles at 48 kHz");
            }
            if (n == 154)
                require(std::abs(l - (type == 8 ? .37834f : -.37901f)) < .0001f, "CombP and CombM use opposite feedback polarities");
        }

        s.values[resonance] = 100.f;
        e.reset();
        e.beginBlock(s, {});
        for (int n = 0; n <= 154; ++n)
        {
            float l = n == 0 ? .5f : 0.f, r = 0.f;
            e.process(l, r);
            if (n == 154)
                require(std::abs(l - (type == 8 ? .495f : -.495f)) < .001f,
                        "Both Comb modes reach the measured feedback magnitude of 0.99");
        }
        s.values[resonance] = 76.5f;
    }
}

void testCombLevelControl()
{
    auto s = defaults();
    s.values[gateOn] = 0.f;
    s.values[filterOn] = 1.f;
    s.values[cutoff] = 1000.f;
    s.values[resonance] = 94.f;
    s.values[filterMix] = 45.f;
    // Left-channel VST2 measurements with the master gain removed.
    // The right input has 33% of the left amplitude, below the detector
    // threshold during much of the attack.
    constexpr std::array<int, 7> frames {2533, 2701, 3281, 5115, 8054, 10601, 12615};
    constexpr std::array<float, 7> positive {
        -1.073181f, 1.198550f, .757319f, -.257882f, -.596634f, -.222687f, -.013196f
    };
    constexpr std::array<float, 7> negative {
        -.505488f, -.674967f, -.582942f, -.350202f, .184265f, -.121642f, -.007626f
    };
    Engine engine;
    engine.prepare(rate);
    for (int type : {8, 10, 8})
    {
        s.values[filterType] = static_cast<float>(type);
        const auto& targets = type == 8 ? positive : negative;
        const double frequency = type == 8 ? 1000.0 : 500.0;
        std::size_t next = 0;
        for (int n = 0; n <= frames.back(); ++n)
        {
            if (n % 127 == 0)
                engine.beginBlock(s, {});
            float left = n >= 2048 && n < 10240
                ? static_cast<float>(.28 * std::sin(6.283185307179586 * n * frequency / rate)) : 0.f;
            float right = .33f * left;
            engine.process(left, right);
            if (n == frames[next])
            {
                require(std::abs(left - targets[next]) < .003f && std::abs(right - .33f * targets[next]) < .001f,
                        "Comb gain follows both channels before blending with the dry signal");
                ++next;
            }
        }
        if (type == 10)
            engine.reset();
    }

    // A loud burst in the left channel controls three later, quieter
    // right-channel bursts. Check the recovery slope over 2.46 seconds.
    engine.reset();
    s.values[filterType] = 8.f;
    s.values[cutoff] = static_cast<float>(rate / 33.0);
    s.values[resonance] = 98.5f;
    s.values[filterMix] = 100.f;
    constexpr std::array<int, 3> probes {26086, 67584, 118074};
    constexpr std::array<float, 3> expected {-.12528446f, .27979115f, .51770167f};
    std::size_t next = 0;
    for (int n = 0; n <= probes.back(); ++n)
    {
        if (n % 256 == 0)
            engine.beginBlock(s, {});
        const auto wave = std::cos(6.283185307179586 * n / 33.0);
        float left = n >= 2048 && n < 16384 ? static_cast<float>(.285 * wave) : 0.f;
        const bool quiet = (n >= 24576 && n < 32768) || (n >= 65536 && n < 73728) || n >= 114688;
        float right = quiet ? static_cast<float>(.04 * wave) : 0.f;
        engine.process(left, right);
        if (n == probes[next])
        {
            require(std::abs(right - expected[next]) < .001f, "Comb gain recovers linearly across silent gaps");
            ++next;
        }
    }
}

void testModulatedCombCrossfade()
{
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 8.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 623.9751f;
    settings.values[resonance] = 0.f;
    settings.values[filterModOn] = 1.f;
    settings.values[modSource] = 1.f;
    settings.values[modShape] = 0.f;
    settings.values[modRate] = 5.04f;
    settings.values[modDepth] = 12.f;
    settings.values[modSync] = 0.f;

    Engine e;
    e.prepare(rate);
    e.beginBlock(settings, {});
    for (int n = 0; n <= 1668; ++n)
    {
        float l = n == 1600 ? 1.f : 0.f, r = 0.f;
        e.process(l, r);
        if (n == 1665)
            require(std::abs(l - .46875f) < .001f, "The new comb tap enters at the measured crossfade weight");
        if (n == 1668)
            require(std::abs(l - .525f) < .001f, "The previous comb tap leaves at the measured crossfade weight");
    }
}

void testFlangerContinuity()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[flangeDelay] = 15;
    s.values[flangeDepth] = 0;
    s.values[flangeFeedback] = 0;
    s.values[flangeMix] = 100;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {});
    require(processConstant(e, 5000, .5f) == .5f, "Disabled flanger passes the input");

    s.values[flangeOn] = 1;
    e.beginBlock(s, {});
    // A filled delay with zero feedback must reproduce a constant input across every wrap.
    for (int i = 0; i < 12000; ++i)
        require(std::abs(processConstant(e, 1, .5f) - .5f) < .001f,
                "Enabling the flanger and wrapping its buffer must not interrupt a steady signal");

    s.values[flangeFeedback] = 90;
    e.beginBlock(s, {});
    for (int i = 0; i < 48000; ++i)
    {
        const auto sample = processConstant(e, 1, .5f);
        require(std::isfinite(sample) && std::abs(sample) <= 2.751f,
                "High flanger feedback remains finite across repeated buffer wraps");
    }

    require(std::abs(processConstant(e, 1000, .5f) - 2.75f) < .02f,
            "Flanger steady gain follows the reference feedback loop");

    s.values[flangeFeedback] = -90;
    e.beginBlock(s, {});
    const auto previous = processConstant(e, 13000, .5f);
    s.values[flangeOn] = 0;
    e.beginBlock(s, {});
    require(std::abs(processConstant(e, 1, .5f) - previous) < .005f,
            "Disabling the flanger must fade out the wet signal");
}

void testFlangerSpread()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[flangeOn] = 1;
    s.values[flangeDelay] = 5;
    s.values[flangeRate] = .02f;
    s.values[flangeMix] = 100;
    s.values[flangeFeedback] = 0;
    Engine e;
    e.prepare(rate);
    for (const auto depth : {0.f, 100.f})
    {
        s.values[flangeDepth] = depth;
        e.reset();
        e.beginBlock(s, {});
        processConstant(e, 6000, 0.f);
        int firstLeft = -1, firstRight = -1;
        for (int n = 0; n < 320; ++n)
        {
            float l = n == 0 ? 1.f : 0.f, r = 0.f;
            e.process(l, r);
            if (n == 0)
                require(std::abs(l - .5f) < .001f && r == 0.f, "Maximum flanger mix retains half the dry signal");
            if (n > 0 && firstLeft < 0 && l > .0001f) firstLeft = n;
            if (firstRight < 0 && r > .0001f) firstRight = n;
            if (depth == 0.f && n == 239)
                require(std::abs(l - .25f) < .001f && std::abs(r - .25f) < .001f,
                        "A left-only impulse feeds both wet flanger taps at quarter gain");
        }
        if (depth == 0.f)
            require(firstLeft == 239 && firstRight == 239, "Both flat flanger taps use the rounded base delay");
        else
            require(firstLeft == 263 && firstRight == 286,
                    "A full-depth flanger sweeps over one millisecond with offset stereo phases");
    }
}

void testFlangerBaseQuantization()
{
    auto s = defaults();
    s.values[gateOn] = 0.f;
    s.values[flangeOn] = 1;
    s.values[flangeDelay] = .298f;
    s.values[flangeMix] = 100;
    s.values[flangeRate] = s.values[flangeDepth] = s.values[flangeFeedback] = 0;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {});
    processConstant(e, 6000, 0.f);
    for (int n = 0; n <= 14; ++n)
    {
        float l = n == 0 ? 1.f : 0.f, r = 0.f;
        e.process(l, r);
        if (n > 0)
            require(std::abs(r - (n == 13 ? .25f : 0.f)) < .0001f, "The .298 ms flat flanger tap lands at sample 13");
    }

    s.values[flangeDepth] = 30.f;
    e.reset();
    e.beginBlock(s, {});
    processConstant(e, 6000, 0.f);
    for (int n = 0; n <= 21; ++n)
    {
        float l = n == 0 ? 1.f : 0.f, r = 0.f;
        e.process(l, r);
        if (n > 0)
            require((l > .01f) == (n == 21), "Sweep depth also participates in rounding the flanger base tap");
    }
}

void testFlangerFeedback()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[flangeOn] = 1;
    s.values[flangeDelay] = 5;
    s.values[flangeRate] = s.values[flangeDepth] = 0;
    s.values[flangeFeedback] = 47.5f;
    s.values[flangeMix] = 100;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {});
    processConstant(e, 6000, 0.f);
    float first = 0.f;
    for (int n = 0; n <= 478; ++n)
    {
        float l = n == 0 ? .02f : 0.f, r = 0.f;
        e.process(l, r);
        if (n == 239) first = l;
        if (n == 478)
            require(std::abs(first - .005f) < 1.e-6f && std::abs(l / first - .475f) < .00001f,
                    "Flanger feedback retains first-tap gain and repeats at the measured 0.475 coefficient");
    }

    s.values[flangeDepth] = 100;
    e.reset();
    e.beginBlock(s, {});
    processConstant(e, 6000, 0.f);
    float crossRepeatLeft = 0.f, crossRepeatRight = 0.f;
    for (int n = 0; n <= 556; ++n)
    {
        float l = n == 0 ? .02f : 0.f, r = 0.f;
        e.process(l, r);
        if (n >= 543)
        {
            crossRepeatLeft += l;
            crossRepeatRight += r;
        }
    }
    require(std::abs(crossRepeatLeft - .0011875f) < 1.e-5f
            && std::abs(crossRepeatRight - .0011875f) < 1.e-5f,
            "The interpolated wet taps feed back into the opposite channel");
}

void testReverbResponse()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[reverbOn] = 1;
    s.values[reverbSize] = 50;
    s.values[reverbMix] = 100;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {});

    int firstRight = -1, lastWet = -1;
    float wetPeak = 0.f;
    for (int n = 0; n < 45000; ++n)
    {
        float l = n == 0 ? .5f : 0.f, r = 0.f;
        e.process(l, r);
        if (n == 0)
            require(l == .25f && r == 0.f, "Maximum reverb mix retains half the dry signal");
        if (std::abs(r) > .00005f && firstRight < 0)
            firstRight = n;
        if (n > 0 && (std::abs(l) > .00005f || std::abs(r) > .00005f))
            lastWet = n;
        wetPeak = std::max(wetPeak, std::abs(r));
        if (n == 1215)
            require(std::abs(l - .000171356f) < 2.e-8f, "The first left reverb reflection matches the measured onset");
        if (n == 1240)
            require(std::abs(r - .000171356f) < 2.e-8f, "The first right reverb reflection matches the measured stereo offset");
    }
    require(firstRight >= 1152 && firstRight <= 1296, "Mid-size reverb starts around 25 ms");
    require(wetPeak > .0015f && wetPeak < .004f, "Mid-size reverb has a diffuse wet return");
    require(lastWet >= 34740 && lastWet <= 34780, "Mid-size reverb matches the measured decay threshold");
}

void testRoomPhraseAlignment()
{
    MeasuredReverb room;
    room.prepare(48000.0);
    room.configure(.235f);
    const auto render = [&](int preRoll)
    {
        room.reset();
        for (int i = 0; i < preRoll; ++i)
            room.tick(0.f, 0.f);

        std::vector<std::array<float, 2>> wet(24576);
        for (int n = 0; n < static_cast<int>(wet.size()); ++n)
        {
            const auto tone = (std::abs(n % 240 - 120) - 60) / 512.f;
            wet[n] = room.tick(n < 4096 ? tone : 0.f, 0.f);
        }
        return wet;
    };

    // The same phrase fills different fractions of the first long FFT block.
    const auto first = render(2048);
    const auto second = render(7168);
    double energy = 0.0, error = 0.0;
    for (std::size_t n = 0; n < first.size(); ++n)
        for (int c = 0; c < 2; ++c)
        {
            const auto difference = first[n][c] - second[n][c];
            error += difference * difference;
            energy += first[n][c] * first[n][c];
        }
    require(energy > 0.0 && std::sqrt(error / energy) < .0001,
            "Room onset must follow the phrase across FFT block offsets");
}

void testDrivenRoomDecay()
{
    MeasuredReverb room;
    room.prepare(rate);
    room.configure(.97f);
    constexpr int release = 73728, frames = 131072;
    double energy = 0., lateEnergy = 0.;
    for (int n = 0; n < release + 216000; ++n)
    {
        float left = 0.f, right = 0.f;
        if (n >= 2048 && n < release)
        {
            left = (std::abs(n % 240 - 120) - 60) / 512.f + (n % 6000 == 2048 ? .25f : 0.f);
            right = (std::abs(n % 160 - 80) - 40) / 512.f - (n % 9000 == 2048 ? .125f : 0.f);
        }
        const auto wet = room.tick(left, right);
        if (n >= release && n < frames) energy += wet[0] * wet[0] + wet[1] * wet[1];
        if (n >= release + 192000) lateEnergy += wet[0] * wet[0] + wet[1] * wet[1];
    }
    const auto rms = std::sqrt(energy / (2. * (frames - release)));
    require(std::sqrt(lateEnergy / 48000.) > .00001, "Driven Size 97 continues ringing four seconds after release");
    require(std::abs(rms - .016563) < .0007, "Driven Size 97 room retains its measured stereo decay");
}

void testReverbLongTail()
{
    MeasuredReverb room;
    room.prepare(rate);
    room.configure(1.f);
    double lateEnergy = 0.;
    for (int n = 0; n < 240000; ++n)
    {
        const auto wet = room.tick(n == 0 ? 1.f : 0.f, 0.f);
        if (n == 100000)
            require(std::abs(wet[0] - .0000452844f) < 2.e-8f,
                    "The late reverb matches its measured response across FFT history wraps");
        if (n >= 168000 && n < 180000) lateEnergy += wet[0] * wet[0] + wet[1] * wet[1];
        if (n > 216000)
            require(std::abs(wet[0]) + std::abs(wet[1]) < 1.e-7f,
                    "Completed convolution tails must not reappear when history wraps");
    }
    require(std::abs(std::sqrt(lateEnergy / 24000.) - .0000127823) < .0000002,
            "Keep the measured isolated Size 100 tail after 3.5 seconds");
    room.reset();
    for (int n = 0; n < 10000; ++n)
    {
        const auto wet = room.tick(0.f, 0.f);
        require(wet[0] == 0.f && wet[1] == 0.f, "Reset clears every convolution partition");
    }
}

void testPrimaryFilters()
{
    constexpr std::array<float, 8> firstSample {.001650073f, .138532251f, .988253772f, .000002706f,
                                              .767618418f, .994949937f, 1.042530775f, .907802045f};
    Engine e;
    e.prepare(rate);
    for (int type = 0; type < 8; ++type)
    {
        auto s = defaults();
        s.values[gateOn] = 0;
        s.values[filterOn] = 1;
        s.values[filterMix] = 100;
        s.values[filterType] = static_cast<float>(type);
        s.values[cutoff] = 623.9751f;
        s.values[resonance] = 50.f;
        e.reset();
        e.beginBlock(s, {});
        float l = .02f, r = 0.f;
        e.process(l, r);
        require(std::abs(l / .02f - firstSample[type]) < .00001f,
                "Primary filter impulse gain matches the reference at half resonance");
    }
}

void testFatFilterSaturation()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.49f);
    settings.values[resonance] = 72.f;
    // Measured with a 2.5-amplitude 640 Hz sine and an 887 Hz square.
    constexpr std::array<std::array<float, 3>, 3> reference {{
        {3.f, .49049f, .34481f},
        {4.f, .49880f, .32445f},
        {5.f, .30045f, .32261f}
    }};
    for (const auto& [mode, sineGain, squareGain] : reference)
    {
        engine.reset();
        settings.values[filterType] = mode;
        engine.beginBlock(settings, {});
        std::array<double, 2> inputEnergy {}, outputEnergy {};
        for (int n = 147456; n < 155648; ++n)
        {
            const auto time = 6.283185307179586 * n / rate;
            const auto sine = 2.5f * static_cast<float>(std::sin(640.0 * time));
            const auto square = std::sin(887.0 * time) < 0.f ? -2.5f : 2.5f;
            float left = sine, right = square;
            engine.process(left, right);
            if (n >= 151552)
            {
                inputEnergy[0] += sine * sine;
                inputEnergy[1] += square * square;
                outputEnergy[0] += left * left;
                outputEnergy[1] += right * right;
            }
        }
        require(std::abs(std::sqrt(outputEnergy[0] / inputEnergy[0]) - sineGain) < .003
                && std::abs(std::sqrt(outputEnergy[1] / inputEnergy[1]) - squareGain) < .003,
                "The Fat filters match the resonance-dependent compression of the reference");
    }
}

void testLp2FatCutoffHistory()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 3.f;
    settings.values[filterMix] = 100.f;
    settings.values[resonance] = 97.3f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.11f);
    engine.beginBlock(settings, {});

    // The reference used two staggered impulses just before the first
    // coefficient change. Each channel received one impulse.
    constexpr std::array<float, 12> referenceLeft {
        .095581299f, .220118345f, .382279177f, .539218927f, .633664167f, .613315933f,
        .452241620f, .161629596f, -.209676291f, -.585111848f, -.878300634f, -1.014396694f
    };
    constexpr std::array<float, 12> referenceRight {
        0.f, .003693868f, .027497076f, .099119134f, .235749103f, .423400634f,
        .616256657f, .751016341f, .767276651f, .627877016f, .333327080f, -.073834776f
    };
    constexpr float impulse = .0001f;
    for (int n = 0; n < 538; ++n)
    {
        if (n == 512)
        {
            settings.values[cutoff] = 80.f - 3980.f * std::log10(.965f);
            engine.beginBlock(settings, {});
        }
        float left = n == 524 ? impulse : 0.f;
        float right = n == 527 ? impulse : 0.f;
        engine.process(left, right);
        if (n >= 526)
        {
            const auto i = static_cast<std::size_t>(n - 526);
            require(std::abs(left / impulse - referenceLeft[i]) < .002f
                        && std::abs(right / impulse - referenceRight[i]) < .002f,
                    "LP2 Fat retains the measured impulse history across a Cutoff coefficient update");
        }
    }
}

void testWaveshaperTransfer()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;

    constexpr std::array<std::array<float, 4>, 6> reference {{
        {12.f, .38f,  .3999414f, .79020935f},
        {12.f, .38f, 2.3999414f, -.26944998f},
        {13.f, .38f,  .3999414f, .85043544f},
        {13.f, 1.f,  2.3999414f, 1.0316955f},
        {14.f, 0.f,   .2000122f, .30001831f},
        {14.f, 1.f,   .3999414f, .75f}
    }};
    for (const auto& [mode, cutoffPosition, input, measured] : reference)
    {
        settings.values[filterType] = mode;
        settings.values[cutoff] = 80.f - 3980.f * std::log10(std::max(.0001f, 1.f - cutoffPosition));
        engine.reset();
        engine.beginBlock(settings, {});
        float left = input, right = -input;
        engine.process(left, right);
        require(std::abs(left - measured) < 3.e-6f && std::abs(right + measured) < 3.e-6f,
                "Tube, Mech and Bit Red reproduce the measured shape and polarity");
    }
}

void testLegacyBandpass()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[filterOn] = 1;
    s.values[filterMix] = 100;
    s.values[filterType] = 33;
    s.values[cutoff] = 623.9751f;
    Engine e;
    e.prepare(rate);
    constexpr std::array<float, 3> amounts {0.f, 50.f, 85.f};
    constexpr std::array<float, 3> firstTap {0.f, .00451847f, .01302978f};
    for (std::size_t i = 0; i < amounts.size(); ++i)
    {
        e.reset();
        s.values[resonance] = amounts[i];
        e.beginBlock(s, {});
        float left = .1f, right = 0.f;
        e.process(left, right);
        require(std::abs(left / .1f - firstTap[i]) < 2.e-6f && right == 0.f,
                "Legacy selector 33 follows the measured resonance-dependent impulse gain");
    }
}

void testHqLowPassGain()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    constexpr std::array<std::array<float, 5>, 2> cases {{
        {15.f, 1278.1f, 32.5f, 220.f, .9238f},
        {16.f, 962.9351f, 80.5f, 220.f, -1.0634f}
    }};
    for (const auto& test : cases)
    {
        const auto [mode, cutoffHz, resonancePercent, inputHz, referenceGain] = test;
        settings.values[filterType] = mode;
        settings.values[cutoff] = cutoffHz;
        settings.values[resonance] = resonancePercent;
        engine.reset();
        engine.beginBlock(settings, {});
        double inputEnergy = 0.0, inPhase = 0.0;
        for (int n = 0; n < 9600; ++n)
        {
            const auto input = .08f * static_cast<float>(std::sin(6.283185307179586 * inputHz * n / rate));
            float left = input, right = input;
            engine.process(left, right);
            if (n >= 4800)
            {
                inputEnergy += input * input;
                inPhase += left * input;
            }
        }
        require(std::abs(inPhase / inputEnergy - referenceGain) < .07,
                "HQ low-pass gain and polarity agree with the reference at intermediate resonance");
    }
}

void testHqResonantWaveforms()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.175f);
    settings.values[resonance] = 96.f;

    // Relative RMS from the 48 kHz reference at 96% Resonance. The left input
    // is a 640 Hz sine at 0.7 and the right a 887 Hz square at 0.35.
    constexpr std::array<std::array<float, 3>, 5> reference {{
        {16.f, 1.04256f, 1.43854f},
        {21.f, .28400f, 1.40049f},
        {22.f, .17370f, .80654f},
        {24.f, .06611f, .55086f},
        {28.f, .16088f, 1.09202f}
    }};
    for (const auto& [mode, sineGain, squareGain] : reference)
    {
        engine.reset();
        settings.values[filterType] = mode;
        engine.beginBlock(settings, {});
        std::array<double, 2> inputEnergy {}, outputEnergy {};
        for (int n = 32768; n < 62976; ++n)
        {
            const auto time = 6.283185307179586 * n / rate;
            const auto sine = .7f * static_cast<float>(std::sin(640.0 * time));
            const auto square = std::sin(887.0 * time) < 0.f ? -.35f : .35f;
            float left = sine, right = square;
            engine.process(left, right);
            if (n >= 46592)
            {
                inputEnergy[0] += sine * sine;
                inputEnergy[1] += square * square;
                outputEnergy[0] += left * left;
                outputEnergy[1] += right * right;
            }
        }
        require(std::abs(std::sqrt(outputEnergy[0] / inputEnergy[0]) - sineGain) < .02,
                "The resonant HQ sine response matches the measured level");
        require(std::abs(std::sqrt(outputEnergy[1] / inputEnergy[1]) - squareGain) < .09,
                "The resonant HQ square response matches the measured level");
    }
}

void testK20CutoffRamp()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 22.f;
    settings.values[filterMix] = 100.f;
    settings.values[resonance] = 41.f;

    // Independent impulses through BP2 K20 HQ during an upward Cutoff edit.
    constexpr std::array<int, 5> frames {529, 534, 540, 548, 555};
    constexpr std::array<float, 5> reference {.01456537f, .01547452f, .01660655f, .01796045f, .01927547f};
    constexpr float amplitude = .08f;
    for (std::size_t test = 0; test < frames.size(); ++test)
    {
        engine.reset();
        settings.values[cutoff] = 80.f - 3980.f * std::log10(.92f);
        engine.beginBlock(settings, {});
        processConstant(engine, 512, 0.f);
        settings.values[cutoff] = 80.f - 3980.f * std::log10(.235f);
        engine.beginBlock(settings, {});
        processConstant(engine, frames[test] - 512, 0.f);
        const auto output = processConstant(engine, 1, amplitude);
        require(std::abs(output / amplitude - reference[test]) < .00055f,
                "K20 coefficients follow the reference between Cutoff control updates");
    }

    engine.reset();
    settings.values[filterType] = 28.f;
    settings.values[cutoff] = 16000.f;
    engine.beginBlock(settings, {});
    // Alternating stereo impulse at 16 kHz Cutoff. The signed stereo difference
    // suppresses the small idle signal in the reference measurement.
    constexpr std::array<float, 8> highReference {
        .13398470f, -.39520395f, .49745917f, -.34836890f,
        .08407189f, .14507608f, -.24597064f, .20867743f
    };
    for (std::size_t n = 0; n < highReference.size(); ++n)
    {
        float left = n == 0 ? .02f : 0.f;
        float right = -left;
        engine.process(left, right);
        require(std::abs((left - right) / .04f - highReference[n]) < .012f,
                "HP2 K20 follows the measured high-cutoff impulse response");
    }

    const auto checkImpulse = [&](const std::array<float, 8>& expected, const char* message)
    {
        for (std::size_t n = 0; n < expected.size(); ++n)
        {
            float left = n == 0 ? .005f : 0.f;
            float right = -left;
            engine.process(left, right);
            require(std::abs((left - right) / .01f - expected[n]) < .003f, message);
        }
    };

    engine.reset();
    settings.values[cutoff] = 12020.f;
    engine.beginBlock(settings, {});
    checkImpulse({.29196274f, -.65119481f, .38899180f, .13837096f,
                  -.26666641f, .06192352f, .10503488f, -.08373338f},
                 "HP2 K20 matches the measured 12020 Hz impulse at 41% resonance");

    // Impulse 24 samples after a downward edit, midway through the first active ramp.
    engine.reset();
    settings.values[cutoff] = 16000.f;
    settings.values[resonance] = 83.f;
    engine.beginBlock(settings, {});
    processConstant(engine, 512, 0.f);
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.88f);
    engine.beginBlock(settings, {});
    processConstant(engine, 24, 0.f);
    checkImpulse({.37050387f, -1.00015295f, -.00873063f, .88620698f,
                  .60047245f, -.29108754f, -.77711391f, -.54264885f},
                 "HP2 K20 follows a fast falling cutoff at 83% resonance");
    settings.values[resonance] = 41.f;

    const auto checkDrivenWave = [&](const auto& frames, const auto& reference, float tolerance, const char* message)
    {
        engine.reset();
        engine.beginBlock(settings, {});
        std::size_t sample = 0;
        for (int n = 0; n <= frames.back(); ++n)
        {
            const auto angle = 6.283185307179586 * n / rate;
            float left = .65f * static_cast<float>(std::sin(553.0 * angle));
            float right = n == 0 ? 0.f : std::sin(633.0 * angle) < 0.0 ? -.65f : .65f;
            engine.process(left, right);
            if (n == frames[sample])
            {
                require(std::abs(right - reference[sample]) < tolerance, message);
                ++sample;
            }
        }
    };

    settings.values[cutoff] = 12020.f;
    // At moderate Resonance the measured HP2 state preserves the square wave's transitions.
    checkDrivenWave(std::array {534, 913, 951, 989}, std::array {.218505f, .218347f, -.218458f, .218392f},
                    .025f, "HP2 K20 preserves the measured driven square-wave transitions");

    settings.values[cutoff] = 7000.f;
    settings.values[resonance] = 90.f;
    checkDrivenWave(std::array {2242}, std::array {-.55959255f}, .025f,
                    "HP2 K20 retains the driven 633 Hz square response at high resonance");

    // Reference samples from the 0.65 peak square at maximum resonance.
    settings.values[cutoff] = 9000.f;
    settings.values[resonance] = 100.f;
    checkDrivenWave(std::array {2016, 2024, 2032, 2040, 2048, 2056, 2064, 2072,
                                2080, 2088, 2096, 2104, 2112, 2120, 2128, 2136},
                    std::array {.26577f, -.25700f, .23461f, -.19861f, .75487f, -.17004f, .02910f, .03859f,
                                -.05922f, .99354f, -.43152f, .25259f, -.15444f, .09582f, .67124f, -.46108f},
                    .18f, "HP2 K20 controls driven ringing at full resonance");

    settings.values[filterType] = 22.f;
    settings.values[cutoff] = 16000.f;
    settings.values[resonance] = 90.f;
    checkDrivenWave(std::array {2016, 2024, 2032, 2040, 2048, 2056, 2064, 2072,
                                2080, 2088, 2096, 2104, 2112, 2120, 2128, 2136},
                    std::array {-.11064f, .02455f, .06192f, -.01927f, .11822f, -.06221f, -.06184f, .04185f,
                                .03266f, .10591f, .04960f, -.06722f, -.02306f, .04084f, -.02245f, .09171f},
                    .02f, "BP2 K20 preserves driven square transitions at 16 kHz and 90% resonance");
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.5f);
    settings.values[resonance] = 100.f;
    // Measured driven band-pass response at maximum Resonance and 1,278 Hz Cutoff.
    checkDrivenWave(std::array {932, 933, 934, 1805, 1806},
                    std::array {-.4190292f, -.4824714f, -.5321921f, .4590516f, .5222499f},
                    .065f, "BP2 K20 follows the measured driven response at maximum Resonance");
}

void testK20LowPassSweep()
{
    // Opposite-polarity inputs cancel the reference's shared idle signal.
    // These samples span the peak of a 60–7060 Hz sweep at 48 kHz.
    constexpr std::array<float, 20> reference {
        .8241415f, -.7649409f, -.9056672f, .6123544f, 1.1087652f,
        -.1896620f, -1.1843121f, -.5276306f, .7483109f, 1.1617508f,
        .2831075f, -.7812234f, -1.1533312f, -.5597819f, .3528754f,
        .9743018f, 1.0175447f, .5462469f, -.0723023f, -.5548880f
    };
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 16.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 4100.f;
    settings.values[resonance] = 100.f;
    Engine engine;
    engine.prepare(48000.0);
    engine.beginBlock(settings, {});
    double energy = 0., error = 0.;
    std::size_t sample = 0;
    for (int n = 0; sample < reference.size(); ++n)
    {
        const double seconds = n / 48000.0;
        const double cycles = seconds * (60.0 + 3500.0 * n / 7167.0);
        float left = static_cast<float>(.13 * std::sin(6.283185307179586 * cycles));
        float right = -left;
        engine.process(left, right);
        if (n >= 4060 && (n - 4060) % 21 == 0)
        {
            const double target = reference[sample++];
            const double difference = .5 * (left - right) - target;
            energy += target * target;
            error += difference * difference;
        }
    }
    require(std::sqrt(error / energy) < .06, "LP2 K20 follows the driven sweep at full Resonance");
}

void testK20HighPassFeedback()
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 28.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 16000.f;
    // Signed stereo impulses after 512 silent samples.
    const auto check = [&](double sampleRate, float amount, const std::array<float, 8>& expected)
    {
        Engine engine;
        engine.prepare(sampleRate);
        settings.values[resonance] = amount;
        engine.beginBlock(settings, {});
        processConstant(engine, 512, 0.f);
        for (std::size_t n = 0; n < expected.size(); ++n)
        {
            float left = n == 0 ? .025f : 0.f;
            float right = -left;
            engine.process(left, right);
            require(std::abs((left - right) / .05f - expected[n]) < .003f,
                    "K20 limits feedback and cutoff relative to the sample rate");
        }
    };
    check(48000., 100.f, {.1339852f, -.5929958f, .8122857f, -.2853224f,
                          -.4747593f, .7691547f, -.3529297f, -.3629870f});
    check(44100., 100.f, {.0914571f, -.3992347f, .6475703f, -.5228532f,
                          .1216015f, .3153248f, -.5469605f, .4619766f});
    check(32000., 95.f, {.0489451f, -.2061099f, .3767290f, -.4429139f,
                         .3945696f, -.2514379f, .0559981f, .1398055f});

    settings.values[filterType] = 16.f;
    check(48000., 100.f, {-.7499820f, -.7146038f, .7129094f, -.0654897f,
                          -.6103521f, .7017300f, -.1531185f, -.5079464f});
    check(32000., 75.f, {-.9045060f, -.2797528f, .4075453f, -.4295948f,
                         .3478750f, -.1896299f, -.0016145f, .1783805f});
    settings.values[filterType] = 22.f;
    check(48000., 100.f, {.1160333f, -.1215460f, -.0992790f, .2198029f,
                          -.1356123f, -.0673663f, .1997379f, -.1450287f});
    settings.values[cutoff] = 12020.f;
    check(48000., 41.f, {.2067212f, -.1026278f, -.2609614f, .1817358f,
                         .0425129f, -.1135219f, .0347464f, .0404973f});

    // Reference square channel, every 32nd frame of the last 1024 at peak 0.7.
    {
        constexpr std::array<float, 32> reference {
            0.4908897f, -0.6444105f, -0.2048931f, 0.7633718f, -0.4450394f, 0.0140778f, 0.5359317f, -0.4081928f,
            -0.3954016f, 0.5415301f, -0.4051565f, -0.2333342f, 0.7353221f, -0.0139630f, -0.4909715f, 0.6444559f,
            0.3999456f, -0.8257753f, 0.4042309f, 0.2833034f, -0.6733582f, -0.0994169f, 0.6737316f, -0.6477114f,
            0.0119346f, 0.4897855f, -0.7810040f, -0.0559746f, 0.5440373f, -0.6514372f, -0.4005939f, 0.8261552f
        };
        Engine bp;
        bp.prepare(44100.);
        settings.values[cutoff] = 9000.f;
        settings.values[resonance] = 100.f;
        bp.beginBlock(settings, {});
        double squaredError = 0., power = 0.;
        for (int n = 0; n < 12288; ++n)
        {
            const int phase = ((n % 4096) * 911) % 48000;
            const float peak = n < 4096 ? .06f : n < 8192 ? .26f : .7f;
            float left = 0.f, right = phase == 0 ? 0.f : phase < 24000 ? peak : -peak;
            bp.process(left, right);
            if (n >= 11264 && n % 32 == 0)
            {
                const auto target = reference[static_cast<std::size_t>((n - 11264) / 32)];
                squaredError += (right - target) * (right - target);
                power += target * target;
            }
        }
        require(std::sqrt(squaredError / power) < .5, "BP2 K20 retains driven square peaks at 9 kHz");
    }

    settings.values[filterType] = 28.f;
    settings.values[cutoff] = 16000.f;
    // Sample every eighth frame of the driven 633 Hz square after warm-up.
    constexpr std::array<float, 16> driven {
        -.047973f, -.231705f, .077392f, .119830f, .104242f, .281879f, -.153705f, -.106494f,
        .109301f, -.374719f, .253842f, .071760f, -.148564f, -.020981f, -.388914f, -.017724f
    };
    Engine engine;
    engine.prepare(rate);
    settings.values[resonance] = 100.f;
    engine.beginBlock(settings, {});
    double error = 0., energy = 0.;
    for (int n = 0; n < 2016 + 8 * static_cast<int>(driven.size()); ++n)
    {
        const auto angle = 6.283185307179586 * n / rate;
        float left = .65f * static_cast<float>(std::sin(553.0 * angle));
        float right = n == 0 ? 0.f : std::sin(633.0 * angle) < 0.0 ? -.65f : .65f;
        engine.process(left, right);
        if (n >= 2016 && (n - 2016) % 8 == 0)
        {
            const auto target = driven[static_cast<std::size_t>((n - 2016) / 8)];
            error += (right - target) * (right - target);
            energy += target * target;
        }
    }
    require(std::sqrt(error / energy) < .5, "HP2 K20 bounds driven error at 16 kHz and full resonance");
}

void testMgBandPassResonantWaveforms()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 24.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.76f);
    settings.values[resonance] = 100.f;
    engine.beginBlock(settings, {});

    constexpr std::array<float, 6> levels {0.f, .0003f, .0075f, .035f, .15f, .65f};
    // Sample pairs from the 48 kHz reference at 100% Resonance. The left input
    // is a 553 Hz sine and the right a 633 Hz square, both with peak 0.65.
    constexpr std::array<std::array<float, 2>, 8> reference {{
        {-1.27078378f, -1.40677488f}, {-3.57016850f, .14615352f},
        {-3.63920045f, 1.20124555f}, {-1.76752806f, 1.50790000f},
        {1.44073415f, .38150746f}, {3.62893820f, -.80233079f},
        {3.58635139f, -1.38511944f}, {1.61660290f, -.96317226f}
    }};
    constexpr int firstComparedFrame = 44032;
    constexpr int stride = 11;
    constexpr float referenceSinePeak = 3.86595f;
    std::array<double, 2> error {}, energy {};
    float sinePeak = 0.f;
    for (int n = 0; n < firstComparedFrame + 4096; ++n)
    {
        const auto frame = n % 8192 - 1024;
        const auto t = frame / rate;
        const auto level = frame >= 0 && frame < 6144 ? levels[static_cast<std::size_t>(n / 8192)] : 0.f;
        constexpr auto tau = 6.283185307179586;
        const auto squarePhase = std::sin(tau * 633.0 * t);
        float left = level * static_cast<float>(std::sin(tau * 553.0 * t));
        float right = squarePhase < 0.0 ? -level : squarePhase > 0.0 ? level : 0.f;
        engine.process(left, right);
        const auto comparedFrame = n - firstComparedFrame;
        if (comparedFrame >= 0)
        {
            sinePeak = std::max(sinePeak, std::abs(left));
            const auto sample = static_cast<std::size_t>(comparedFrame / stride);
            if (sample < reference.size() && comparedFrame % stride == 0)
            {
                const std::array<float, 2> actual {left, right};
                for (std::size_t channel = 0; channel < actual.size(); ++channel)
                {
                    const auto expected = reference[sample][channel];
                    const auto residual = actual[channel] - expected;
                    error[channel] += residual * residual;
                    energy[channel] += expected * expected;
                }
            }
        }
    }
    for (std::size_t channel = 0; channel < error.size(); ++channel)
        require(std::sqrt(error[channel] / energy[channel]) < .08,
                "The full-resonance BP2 MG waveform follows the measured sine and square reference");
    require(std::abs(sinePeak - referenceSinePeak) < .20f,
            "BP2 MG retains the measured peak above the old wet limit");
}

void testSvfCutoffRamp()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 21.f;
    settings.values[filterMix] = 100.f;
    settings.values[resonance] = 100.f;

    // First samples of independent BP2 SVF HQ impulse responses during a Cutoff edit.
    // Even offsets use the channel difference to reject the shared idle signal.
    constexpr std::array<int, 10> frames {520, 522, 524, 526, 528, 521, 525, 530, 537, 550};
    constexpr std::array<float, 10> reference {
        .01731353f, .01773036f, .01814719f, .01856401f, .01898127f,
        .01753717f, .01837187f, .01943935f, .02083631f, .02364904f
    };
    constexpr float amplitude = .08f;
    for (std::size_t test = 0; test < frames.size(); ++test)
    {
        engine.reset();
        settings.values[cutoff] = 80.f - 3980.f * std::log10(.92f);
        engine.beginBlock(settings, {});
        processConstant(engine, 512, 0.f);
        settings.values[cutoff] = 80.f - 3980.f * std::log10(.235f);
        engine.beginBlock(settings, {});
        processConstant(engine, frames[test] - 512, 0.f);
        const auto output = processConstant(engine, 1, amplitude);
        const auto tolerance = test < 5 ? .000005f : .00045f;
        require(std::abs(output / amplitude - reference[test]) < tolerance,
                "SVF HQ coefficients follow the reference between Cutoff control updates");
    }
}

void testSvfHqResonantWaveforms()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.443f);
    settings.values[resonance] = 99.2f;

    constexpr std::array<int, 3> modes {15, 21, 27};
    constexpr std::array<float, 6> levels {.001f, .0075f, .04f, .15f, .4f, 1.05f};
    // Samples eight frames apart, from the 48 kHz reference at 99.2% Resonance.
    // Each pair carries the steady-state sine and square responses at 1125 Hz.
    constexpr std::array<std::array<std::array<float, 2>, 8>, 3> reference {{
        {{{-.24300784f, -.35882649f}, {.32763797f, .33823365f}, {.49459440f, .61643213f},
          {.04985800f, .13746457f}, {-.45513314f, -.51335740f}, {-.39935225f, -.52645421f},
          {.15051499f, .10920385f}, {.51398796f, .61367691f}}},
        {{{.44994831f, .50291848f}, {.37233961f, .50010395f}, {-.16167225f, -.13063711f},
          {-.49849951f, -.59724599f}, {-.21863165f, -.32777590f}, {.33133733f, .34212548f},
          {.47066236f, .59808600f}, {.03159795f, .10605477f}}},
        {{{.22669151f, .29838145f}, {-.30420136f, -.32315043f}, {-.46395320f, -.57487512f},
          {-.04323714f, -.14518096f}, {.42107040f, .48494411f}, {.37592980f, .47817868f},
          {-.14276031f, -.10404867f}, {-.47809082f, -.57644224f}}}
    }};
    constexpr std::array<float, 3> referenceSquarePeaks {2.6971f, 2.6670f, 3.7565f};
    for (std::size_t c = 0; c < modes.size(); ++c)
    {
        engine.reset();
        settings.values[filterType] = static_cast<float>(modes[c]);
        engine.beginBlock(settings, {});
        std::array<double, 2> error {}, energy {};
        float squarePeak = 0.f;
        for (int n = 0; n < 49152; ++n)
        {
            const auto time = n % 8192 - 1024;
            const auto wave = std::sin((6.283185307179586 * 1125.0) * (time / rate));
            const auto level = time >= 0 && time < 6144 ? levels[static_cast<std::size_t>(n / 8192)] : 0.f;
            float left = level * static_cast<float>(wave);
            float right = wave < 0.0 ? -level : wave > 0.0 ? level : 0.f;
            engine.process(left, right);
            if (n >= 19456 && n < 19520 && n % 8 == 0)
            {
                const auto& expected = reference[c][static_cast<std::size_t>((n - 19456) / 8)];
                const std::array<float, 2> actual {left, right};
                for (std::size_t channel = 0; channel < actual.size(); ++channel)
                {
                    const auto residual = actual[channel] - expected[channel];
                    error[channel] += residual * residual;
                    energy[channel] += expected[channel] * expected[channel];
                }
            }
            if (n >= 44032 && n < 48128)
                squarePeak = std::max(squarePeak, std::abs(right));
        }
        for (std::size_t channel = 0; channel < error.size(); ++channel)
            require(std::sqrt(error[channel] / energy[channel]) < .10,
                    "The high-resonance SVF waveform matches the 48 kHz reference");
        require(std::abs(squarePeak - referenceSquarePeaks[c]) < .45f,
                "The SVF square-wave peaks retain measured wet headroom");
    }
}

void testSvfDrivenIntegrators()
{
    // Opposite-polarity sines isolate the filter from the reference's shared idle signal.
    // The same samples run at 48 and 96 kHz (1100 and 2200 Hz respectively).
    constexpr std::array<int, 3> modes {15, 21, 27};
    constexpr std::array<double, 2> rates {48000.0, 96000.0};
    constexpr std::array<std::array<float, 8>, 6> reference {{
        {1.93451887f, -1.77856731f, 1.55074847f, -1.26177984f, 0.92283657f, -0.54559743f, 0.14265714f, 0.27184150f},
        {0.44676861f, -0.79501164f, 1.10483462f, -1.37238222f, 1.59343147f, -1.76183599f, 1.86857492f, -1.90171993f},
        {-1.62572283f, 1.44757855f, -1.25413865f, 1.04709971f, -0.81993303f, 0.56109858f, -0.25716655f, -0.10194619f},
        {-0.13966685f, 0.18209588f, -0.21543181f, 0.23847956f, -0.25223759f, 0.25498220f, -0.24579088f, 0.22625641f},
        {0.39798386f, -0.33820193f, 0.26496352f, -0.17898910f, 0.08509434f, 0.01127480f, -0.10726884f, 0.19909120f},
        {0.47095366f, -0.61183721f, 0.72401264f, -0.80280045f, 0.84684104f, -0.85350466f, 0.82235458f, -0.75644884f}
    }};
    Engine engine;
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.43f);
    settings.values[resonance] = 98.f;
    for (std::size_t r = 0; r < rates.size(); ++r)
    {
        engine.prepare(rates[r]);
        for (std::size_t m = 0; m < modes.size(); ++m)
        {
            engine.reset();
            settings.values[filterType] = static_cast<float>(modes[m]);
            engine.beginBlock(settings, {});
            const auto& expected = reference[r * modes.size() + m];
            double error = 0., energy = 0.;
            for (int n = 0; n < 2624; ++n)
            {
                float left = static_cast<float>(.6 * std::sin(6.283185307179586 * 1100.0 * n / 48000.0));
                float right = -left;
                engine.process(left, right);
                if (n < 2112 || n % 64 != 0)
                    continue;
                const auto target = expected[static_cast<std::size_t>((n - 2112) / 64)];
                const auto delta = .5 * (left - right) - target;
                error += delta * delta;
                energy += target * target;
            }
            require(std::sqrt(error / energy) < .001, "SVF HQ retains driven gain and phase at both sample rates");
        }
    }
}

void testSvfMaximumResonanceDecay()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.54f);
    settings.values[resonance] = 100.f;

    constexpr std::array<int, 2> modes {15, 21};
    // Ratio of the reference RMS between two equal windows after a single impulse.
    constexpr std::array<double, 2> referenceRatio {.41936592, .42727818};
    constexpr int first = 4096, second = 65536, window = 1024;
    for (std::size_t test = 0; test < modes.size(); ++test)
    {
        engine.reset();
        settings.values[filterType] = static_cast<float>(modes[test]);
        engine.beginBlock(settings, {});
        double earlyEnergy = 0.0, lateEnergy = 0.0;
        for (int n = 0; n < second + window; ++n)
        {
            float left = 0.f, right = n == 2048 ? -.28f : 0.f;
            engine.process(left, right);
            if (n >= first && n < first + window)
                earlyEnergy += static_cast<double>(right) * right;
            if (n >= second)
                lateEnergy += static_cast<double>(right) * right;
        }
        require(std::abs(std::sqrt(lateEnergy / earlyEnergy) - referenceRatio[test]) < .025,
                "SVF HQ retains the measured decay at maximum Resonance");
    }
}

void testFourthOrderLadderOnset()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[resonance] = 75.f;

    constexpr std::array<int, 4> modes {19, 20, 25, 26};
    constexpr std::array<float, 4> cutoffPositions {.60f, .82f, .60f, .82f};
    constexpr std::array<float, 12> excitation {.15f, -.15f, -.15f, .15f};
    // The first twelve samples of the original response at 48 kHz.
    constexpr std::array<std::array<float, 12>, 4> reference {{
        {.00013768f, .00101223f, .00244600f, .00318309f, .00283697f, .00189574f,
         .00076367f, -.00033443f, -.00128467f, -.00203718f, -.00257754f, -.00291014f},
        {.00017919f, .00114157f, .00216629f, .00171327f, .00015448f, -.00134933f,
         -.00231698f, -.00268312f, -.00252458f, -.00196373f, -.00113970f, -.00019730f},
        {.03447282f, .05785507f, -.02401496f, -.07792999f, -.04322562f, -.01542360f,
         .00001881f, .00798066f, .01159512f, .01278910f, .01269324f, .01193501f},
        {.01246119f, .01177147f, -.02343530f, -.02779199f, -.00158715f, .00892946f,
         .01072530f, .00961242f, .00758776f, .00522874f, .00272640f, .00024224f}
    }};
    for (std::size_t c = 0; c < modes.size(); ++c)
    {
        engine.reset();
        settings.values[filterType] = static_cast<float>(modes[c]);
        settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - cutoffPositions[c]);
        engine.beginBlock(settings, {});
        double error = 0.0, energy = 0.0;
        for (std::size_t n = 0; n < excitation.size(); ++n)
        {
            float left = excitation[n], right = 0.f;
            engine.process(left, right);
            const auto target = reference[c][n];
            const auto delta = left - target;
            error += delta * delta;
            energy += target * target;
            require(right == 0.f, "The fourth-order ladder preserves independent stereo histories");
        }
        require(std::sqrt(error / energy) < .18, "The fourth-order ladder matches the measured response onset");
    }
}

void testXpDrivenResonance()
{
    Engine engine;
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 610.f;
    settings.values[resonance] = 100.f;

    constexpr std::array rates {48000.0, 96000.0};
    constexpr std::array frames {9600, 10120, 10640, 11160, 11680, 12200, 12720, 13240, 13760, 14280, 14800};
    constexpr std::array<std::array<float, frames.size()>, rates.size()> lowPass {{
        {-.17049985f, .38188046f, .67656088f, .10055894f, -.47261781f, -.54938686f,
         -.32260317f, .13600378f, .55287540f, .52985072f, .09658542f},
        {.46103638f, .82769221f, -.46310204f, .29406732f, -.69954795f, .12460008f,
         .16286826f, -.11501512f, .52706122f, -.62636364f, .48287970f}
    }};

    constexpr std::array<std::array<float, frames.size()>, rates.size()> bandPass {{
        {.32765692f, -1.3061776f, -2.0585175f, -.31176138f, 1.5686793f, 1.7540436f,
         1.0363903f, -.5160866f, -1.7755046f, -1.6748255f, -.29385865f},
        {-1.152894f, -2.4720201f, 1.540975f, -1.0561855f, 2.1265035f, -.4482634f,
         -.5155841f, .51897895f, -1.7162876f, 1.9818629f, -1.584373f}
    }};

    const auto check = [&](float type, const auto& reference, double tolerance, const char* message)
    {
        settings.values[filterType] = type;
        for (std::size_t test = 0; test < rates.size(); ++test)
        {
            engine.prepare(rates[test]);
            engine.beginBlock(settings, {});
            double error = 0.0, energy = 0.0;
            std::size_t sample = 0;
            for (int n = 0; n <= frames.back(); ++n)
            {
                const auto start = n < 9216 ? 1024 : 9216;
                float left = 0.f, right = 0.f;
                if (n >= start && n < start + 6144)
                {
                    const auto angle = 6.283185307179586 * (n - start) / rates[test];
                    const auto peak = start == 1024 ? .0075f : .04f;
                    left = peak * static_cast<float>(std::sin(553.0 * angle));
                    right = n == start ? 0.f : std::sin(633.0 * angle) < 0.0 ? -peak : peak;
                }
                engine.process(left, right);
                if (n == frames[sample])
                {
                    const auto target = reference[test][sample];
                    const auto delta = right - target;
                    error += delta * delta;
                    energy += target * target;
                    ++sample;
                }
            }
            require(std::sqrt(error / energy) < tolerance, message);
        }
    };
    check(19.f, lowPass, .38, "LP4 XP follows the measured driven resonance at low Cutoff");
    check(25.f, bandPass, .34, "BP4 XP follows the measured driven resonance at low Cutoff");
}

void testXpResonantDecay()
{
    // Reference impulse at frame 512, sampled every 187 frames from frame 530.
    constexpr std::array<std::array<float, 11>, 3> reference {{
        {.00213033f, .00043128f, -.00242155f, .00274964f, -.00132618f, -.00083083f,
         .00231386f, -.00223812f, .00076078f, .00109087f, -.00212673f},
        {-.00328989f, -.00140909f, .00717501f, -.00802481f, .00377059f, .00255476f,
         -.00682935f, .00651053f, -.00212144f, -.00329254f, .00625615f},
        {.00204746f, .00081130f, -.00197956f, .00120120f, .00025521f, -.00101893f,
         .00072581f, .00003699f, -.00051277f, .00042576f, -.00003453f}
    }};
    for (std::size_t mode = 0; mode < reference.size(); ++mode)
    {
        auto settings = initPreset();
        settings.values[bypass] = 0.f;
        settings.values[filterOn] = 1.f;
        settings.values[filterType] = mode == 1 ? 25.f : 19.f;
        settings.values[filterMix] = 100.f;
        settings.values[cutoff] = 610.f;
        settings.values[resonance] = mode == 2 ? 95.5f : 100.f;
        Engine engine;
        engine.prepare(48000.0);
        engine.beginBlock(settings, {});
        double error = 0.0, energy = 0.0;
        for (int n = 0; n <= 2400; ++n)
        {
            float left = n == 512 ? .025f : 0.f, right = 0.f;
            engine.process(left, right);
            if (n >= 530 && (n - 530) % 187 == 0)
            {
                const auto target = reference[mode][(n - 530) / 187];
                error += (left - target) * (left - target);
                energy += target * target;
            }
        }
        require(std::sqrt(error / energy) < (mode == 2 ? .002 : .01), "XP resonance preserves impulse phase and decay");
    }
}

double xpTriangleError(float mode, float feedback, const std::array<float, 20>& reference)
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = mode;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 610.f;
    settings.values[resonance] = feedback;
    Engine engine;
    engine.prepare(48000.0);
    engine.beginBlock(settings, {});
    double error = 0., energy = 0.;
    constexpr int start = 16896;
    for (int n = 0; n < start + 3000; ++n)
    {
        float left = n == 512 ? .025f : n == 8704 ? .75f : 0.f;
        if (n >= start)
        {
            const auto phase = ((n - start) % 240) / 240.0;
            left = static_cast<float>(.116 * (1.0 - 4.0 * std::abs(phase - .5)));
        }
        float right = left;
        engine.process(left, right);
        const auto offset = n - start - 100;
        if (offset >= 0 && offset % 151 == 0)
        {
            const auto target = reference[static_cast<std::size_t>(offset / 151)];
            error += (left - target) * (left - target);
            energy += target * target;
        }
    }
    return std::sqrt(error / energy);
}

void testXpLowTriangle()
{
    // 48 kHz reference capture, 200 Hz triangle after two separated impulses.
    constexpr std::array<float, 20> lowPass {
        .1885831f, -.0797906f, .3266849f, .2889218f, .0928424f, .2459775f,
        -.3024033f, -.4138747f, -.2279878f, -.3639782f, .2281242f, .4409202f,
        .2798238f, .4507970f, -.1214977f, -.4080386f, -.2866350f, -.5258161f,
        -.0136518f, .3295368f
    };
    constexpr std::array<float, 20> bandPass {
        -.2003812f, -.3043021f, -.7834770f, -1.1346781f, -1.0804031f, -.5213016f,
        .7799464f, 1.7584094f, 1.7610570f, .7239532f, -1.1616068f, -2.1706526f,
        -1.7466464f, -.2973509f, 1.4808116f, 2.1467595f, 1.5570331f, .3240571f,
        -1.1670346f, -1.8900240f
    };
    require(xpTriangleError(19.f, 95.5f, lowPass) < .035, "LP4 XP retains the driven low-cutoff triangle response");
    require(xpTriangleError(25.f, 100.f, bandPass) < .02, "BP4 XP retains the full-resonance triangle response");
}

void testXpLowSweep()
{
    // Reference samples from a 47–6400 Hz sweep through a 315 Hz cutoff.
    constexpr std::array<std::array<float, 12>, 2> reference {{
        {.318312f, -.139446f, .758271f, -.570099f, -.814166f, .179412f,
         .721485f, .073066f, -.587878f, -.291874f, .372782f, .397421f},
        {.168508f, -.347996f, -1.321033f, 1.439892f, .627033f, -.148858f,
         -.423848f, -.188655f, .902964f, -.303767f, -.416078f, .269150f}
    }};
    Engine engine;
    engine.prepare(48000.0);
    for (std::size_t mode = 0; mode < reference.size(); ++mode)
    {
        auto settings = initPreset();
        settings.values[bypass] = 0.f;
        settings.values[filterOn] = 1.f;
        settings.values[filterType] = mode == 0 ? 19.f : 23.f;
        settings.values[filterMix] = 100.f;
        settings.values[cutoff] = 315.f;
        settings.values[resonance] = mode == 0 ? 95.5f : 83.5f;
        engine.reset();
        engine.beginBlock(settings, {});
        double error = 0.0, energy = 0.0;
        for (int n = 0; n < 1600; ++n)
        {
            const auto time = n / 48000.0;
            const auto cycles = 47.0 * time + (6400.0 - 47.0) * time * time / (2.0 * 7167.0 / 48000.0);
            float left = static_cast<float>(.19 * std::sin(6.283185307179586 * cycles)), right = 0.f;
            engine.process(left, right);
            if (n >= 100 && (n - 100) % 125 == 0)
            {
                const auto target = reference[mode][(n - 100) / 125];
                error += (left - target) * (left - target);
                energy += target * target;
            }
        }
        require(std::sqrt(error / energy) < (mode == 0 ? .12 : .30),
                "Resonant XP filters follow the measured low-cutoff sweep");
    }
}

void testXpUpperSweep()
{
    // Reference samples near the end of a 7168-frame linear sweep from 47 to 6400 Hz.
    constexpr std::array<std::array<float, 15>, 2> reference {{
        {.989954f, .961492f, .643506f, .453801f, .499019f, .724077f, .893095f, .561754f,
         -.388695f, -.757319f, .411311f, .411686f, -.732093f, .663874f, -.542721f},
        {-2.655959f, -2.260767f, -1.299524f, -.725553f, -.897206f, -1.660707f, -2.364349f,
         -2.022497f, .640849f, 2.299462f, -.768057f, -1.694180f, 2.188117f, -1.780811f, 1.349821f}
    }};
    for (std::size_t mode = 0; mode < reference.size(); ++mode)
    {
        auto settings = initPreset();
        settings.values[bypass] = 0.f;
        settings.values[filterOn] = 1.f;
        settings.values[filterType] = mode == 0 ? 19.f : 25.f;
        settings.values[filterMix] = 100.f;
        settings.values[cutoff] = 5800.f;
        settings.values[resonance] = 100.f;
        Engine engine;
        engine.prepare(48000.0);
        engine.beginBlock(settings, {});
        double error = 0.0, energy = 0.0;
        for (int n = 0; n < 6420 + 49 * static_cast<int>(reference[mode].size()); ++n)
        {
            const auto time = n / 48000.0;
            const auto cycles = 47.0 * time + (6400.0 - 47.0) * time * time / (2.0 * 7167.0 / 48000.0);
            float left = static_cast<float>(.19 * std::sin(6.283185307179586 * cycles)), right = 0.f;
            engine.process(left, right);
            if (n >= 6420 && (n - 6420) % 49 == 0)
            {
                const auto target = reference[mode][(n - 6420) / 49];
                error += (left - target) * (left - target);
                energy += target * target;
            }
        }
        require(std::sqrt(error / energy) < .20, "XP tracks the upper sweep at maximum resonance");
    }
}

void testXpBandPass4TriangleLevel()
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 25.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.21f);
    settings.values[resonance] = 100.f;
    // 217 Hz triangle at dial 0.79, with the VST2 master gain removed.
    constexpr std::array reference {
        -.077414f, .024790f, .112844f, .186021f, .211269f, .196675f,
        -.003151f, -.100452f, -.176276f, -.212981f, -.205642f, -.156039f,
        .084313f, .166032f, .212388f, .213191f, .171040f, .094610f
    };
    Engine engine;
    engine.prepare(rate);
    engine.beginBlock(settings, {});
    double error = 0., energy = 0.;
    std::size_t next = 0;
    for (int n = 0; next < reference.size(); ++n)
    {
        const auto phase = std::fmod(n * 217.0 / rate, 1.0);
        float left = 0.f;
        float right = n < 256 ? 0.f : static_cast<float>(.38 * (std::abs(4.0 * phase - 2.0) - 1.0));
        engine.process(left, right);
        if (n >= 4096 && (n - 4096) % 461 == 0)
        {
            const auto target = reference[next++];
            error += (right - target) * (right - target);
            energy += target * target;
        }
    }
    require(error < .07 * .07 * energy, "BP4 XP follows the driven triangle at full resonance");
}

void testXpBandPass4DrivenSine()
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 25.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 2050.f;
    settings.values[resonance] = 100.f;
    constexpr int start = 1024;
    constexpr int first = 1720;
    constexpr int interval = 250;
    constexpr std::array rates {48000.0, 96000.0};
    constexpr std::array<std::array<float, 13>, rates.size()> reference {{
        {.11075234f, .20692644f, -.02799082f, .24867135f, -.03500435f, -.14540213f,
         -.06540406f, -.18243304f, -.01206509f, .10752330f, .10593832f, .15769628f, .04160556f},
        {-.28964570f, -.16776891f, .43531110f, -.28294390f, -.01411289f, .08422941f,
         .09224492f, -.23002689f, .12612516f, .11629966f, -.25345504f, .19532508f, -.07210850f}
    }};

    for (std::size_t test = 0; test < rates.size(); ++test)
    {
        Engine engine;
        engine.prepare(rates[test]);
        engine.beginBlock(settings, {});
        double error = 0.0, energy = 0.0;
        const int end = first + interval * static_cast<int>(reference[test].size() - 1);
        for (int n = 0; n <= end; ++n)
        {
            float left = 0.f;
            const auto phase = 6.283185307179586 * 553.0 * (n - start) / rates[test];
            float right = n < start ? 0.f : static_cast<float>(.38 * std::sin(phase));
            engine.process(left, right);
            if (n >= first && (n - first) % interval == 0)
            {
                const auto target = reference[test][static_cast<std::size_t>((n - first) / interval)];
                const auto delta = right - target;
                error += delta * delta;
                energy += target * target;
            }
        }
        require(std::sqrt(error / energy) < .60,
                "BP4 XP follows the driven sine capture at full resonance");
    }
}

void testXpBandPass4DrivenLevel()
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 25.f;
    settings.values[filterMix] = 100.f;
    const auto measure = [&](double rate, float frequency, float resonancePercent, double peak, double tone, bool checkPhase = false)
    {
        settings.values[cutoff] = frequency;
        settings.values[resonance] = resonancePercent;

        Engine engine;
        engine.prepare(rate);
        engine.beginBlock(settings, {});
        double energy = 0.0, cosine = 0.0, sine = 0.0;
        for (int n = 0; n < 14336; ++n)
        {
            float left = 0.f;
            const double phase = 6.283185307179586 * tone * (n - 1024) / rate;
            float right = n < 1024 ? 0.f : static_cast<float>(peak * std::sin(phase));
            engine.process(left, right);
            if (checkPhase && n >= 4096 && n < 14096)
            {
                cosine += right * std::cos(phase);
                sine += right * std::sin(phase);
            }
            if (n >= 4096)
                energy += right * right;
        }
        if (checkPhase)
        {
            // Compare the complex amplitude against 100 cycles of the measured 441 Hz tone.
            const auto error = std::hypot(cosine / 5000.0 - .0000365685, sine / 5000.0 + .0011800393);
            require(error < .00014, "BP4 XP HQ tracks the quiet 441 Hz tone in amplitude and phase");
        }
        return std::sqrt(energy / 10240.0);
    };
    require(std::abs(measure(96000.0, 4100.f, 100.f, .52, 375.0) - .01621182) < .0036,
            "BP4 XP HQ tracks the measured 375 Hz sine level at maximum resonance");
    require(std::abs(measure(48000.0, 6150.f, 97.f, .15, 375.0) - .0017046572) < .00006,
            "BP4 XP HQ tracks the quiet 375 Hz stopband level near peak resonance");
    require(std::abs(measure(48000.0, 6150.f, 100.f, .15, 375.0) - .0017091568) < .00006,
            "BP4 XP HQ retains the quiet 375 Hz stopband trim at maximum resonance");
    require(std::abs(measure(44100.0, 7800.f, 100.f, .095, 441.0, true) - .0008346528) < .000025,
            "BP4 XP HQ avoids excess attenuation at high cutoff and 44.1 kHz");
}

void testXpBandPass4AtMaximumCutoff()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 25.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 16000.f;
    settings.values[resonance] = 39.5f;
    engine.beginBlock(settings, {});
    processConstant(engine, 256, 0.f);

    // Signed stereo difference from the reference at 48 kHz, divided by twice the input amplitude.
    constexpr std::array<double, 12> reference {
        .63881537, -1.20518287, .19916934, .67484775, -.19464233, -.26334095,
        .12380446, .09570226, -.06801292, -.03133634, .03418667, .00847818
    };
    constexpr float amplitude = .002f;
    double error = 0.0, energy = 0.0;
    for (std::size_t n = 0; n < reference.size(); ++n)
    {
        float left = n == 0 ? amplitude : 0.f;
        float right = -left;
        engine.process(left, right);
        const auto difference = (left - right) / (2.0 * amplitude) - reference[n];
        error += difference * difference;
        energy += reference[n] * reference[n];
    }
    require(std::sqrt(error / energy) < .25, "BP4 XP HQ matches the measured impulse at maximum Cutoff");
}

void testXpBandPass4DrivenReadout()
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 25.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 7000.f;
    settings.values[resonance] = 100.f;

    Engine engine;
    engine.prepare(rate);
    engine.beginBlock(settings, {});
    processConstant(engine, 1024, 0.f);

    // Steady-state samples from CamelSpace with a 640 Hz saw wave at 48 kHz.
    constexpr std::array reference {
        -.05448613f, .21937558f, .01187924f, -.21053089f, .36673796f, .18236724f, .05746738f,
        -.25865698f, .41212887f, .14348236f, .10305427f, -.30619144f, .45619944f, -.55076146f,
        .14838231f, -.35292965f, .49879062f, -.58505833f, .19321033f
    };
    constexpr int first = 6600;
    constexpr int stride = 17;
    constexpr int end = first + stride * (static_cast<int>(reference.size()) - 1);
    double error = 0.0, energy = 0.0;
    for (int n = 0; n <= end; ++n)
    {
        float left = .11f * (2.f * static_cast<float>(n % 75) / 75.f - 1.f);
        float right = 0.f;
        engine.process(left, right);
        if (n >= first && (n - first) % stride == 0)
        {
            const auto target = reference[static_cast<std::size_t>((n - first) / stride)];
            const auto delta = left - target;
            error += delta * delta;
            energy += target * target;
        }
    }
    require(std::sqrt(error / energy) < .24, "BP4 XP HQ matches the driven high-Cutoff readout");
}

void testMgBandPass4Response()
{
    // Reference VST2 captures with the master gain factored out. Both channels
    // receive a 0.25 impulse, then the right channel gets a 0.5 peak sweep.
    constexpr std::array<std::array<float, 8>, 2> reference {{
        {-.0954201f, .2176109f, -.4034276f, .4990812f, .6216913f, -.5319099f, .4357286f, -.1985904f},
        {.0220317f, .2354620f, -.3263107f, -1.3911078f, -.8875599f, .1924154f, .6104038f, .3836861f}
    }};
    Engine engine;
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 26.f;
    settings.values[filterMix] = 100.f;
    settings.values[resonance] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - .995f);
    for (std::size_t i = 0; i < reference.size(); ++i)
    {
        const auto sampleRate = i == 0 ? 48000.0 : 96000.0;
        engine.prepare(sampleRate);
        engine.beginBlock(settings, {});
        const auto scale = 6.283185307179586 * 45.0 * 4096 / (6.0 * sampleRate);
        double error = 0.0, energy = 0.0;
        for (int n = 0; n < 12288; ++n)
        {
            float left = n == 256 ? .25f : 0.f;
            const auto phase = scale * std::expm1(6.0 * (n - 8192) / 4096);
            float right = n < 8192 ? left : static_cast<float>(.5 * std::sin(phase));
            engine.process(left, right);
            if (n >= 11520 && (n - 11520) % 96 == 0)
            {
                const auto target = reference[i][static_cast<std::size_t>((n - 11520) / 96)];
                const auto delta = right - target;
                error += delta * delta;
                energy += target * target;
            }
        }
        require(std::sqrt(error / energy) < .10, "BP4 MG HQ tracks the driven upper sweep at full resonance");
    }

    engine.prepare(rate);
    settings.values[resonance] = 98.7f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - .025f);
    engine.beginBlock(settings, {});
    for (int n = 0; n <= 1000; ++n)
    {
        float left = n == 256 ? .25f : 0.f, right = 0.f;
        engine.process(left, right);
        if (n == 280 || n == 1000)
            require(std::abs(left - (n == 280 ? .00202350f : .00196525f)) < .000025f,
                    "BP4 MG HQ preserves low-cutoff impulse gain and decay");
    }
}

void testMgBandPass4Headroom()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 26.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(.17f);
    settings.values[resonance] = 94.f;
    engine.beginBlock(settings, {});

    constexpr int start = 4096;
    constexpr int sweepFrames = 6144;
    const auto logRatio = std::log(17000.0 / 45.0);
    const auto phaseScale = 6.283185307179586 * 45.0 * sweepFrames / (rate * logRatio);
    // Samples and peak from the reference after an impulse and a 45 Hz to 17 kHz sweep.
    constexpr std::array<float, 8> reference {
        -.10681097f, .23323505f, -3.14388418f, .52162689f,
        -.31813741f, -.12258077f, .04794558f, -.11980072f
    };
    double error = 0.0, energy = 0.0;
    float peak = 0.f;
    for (int n = 0; n < start + sweepFrames; ++n)
    {
        float left = 0.f;
        const auto phase = phaseScale * std::expm1((n - start) * logRatio / sweepFrames);
        float right = n >= start ? static_cast<float>(.55 * std::sin(phase)) : n == 1024 ? -.15f : 0.f;
        engine.process(left, right);
        peak = std::max(peak, std::abs(right));
        if (n >= 8200 && n < 9480 && (n - 8200) % 160 == 0)
        {
            const auto expected = reference[static_cast<std::size_t>((n - 8200) / 160)];
            const auto difference = right - expected;
            error += difference * difference;
            energy += expected * expected;
        }
    }
    require(std::sqrt(error / energy) < .20, "BP4 MG HQ follows the measured high-resonance sweep");
    require(std::abs(peak - 3.19554f) < .45f, "BP4 MG HQ preserves the measured wet headroom");
}

void testFilterCutoffRetarget()
{
    Engine engine;
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[filterType] = 0.f;
    settings.values[resonance] = 93.f;
    constexpr std::array<double, 2> sampleRates {48000.0, 96000.0};
    constexpr std::array<double, 5> frequencies {229.0, 703.0, 1121.0, 1913.0, 3229.0};
    constexpr std::array<int, 12> frames {8195, 8224, 8257, 8295, 8320, 8337, 8368, 8415, 8480, 8560, 8656, 8800};
    // Original LP2 BQ output after Cutoff moves from .43 to .95 then retargets to .13.
    constexpr std::array<std::array<float, 12>, 2> reference {{
        {.08202093f, -.05953886f, -.08664907f, -.08710505f, .07382325f, -.08048970f,
         -.01075365f, .05932294f, -.02468414f, .01349187f, -.04761532f, .04862817f},
        {.05088459f, -.07052872f, .06955092f, -.13304842f, -.03355972f, .08553426f,
         -.01894200f, .09123830f, -.04612377f, -.14866710f, -.10379548f, .04309375f}
    }};
    const auto setCutoff = [&](float position)
    {
        settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - position);
        engine.beginBlock(settings, {});
    };
    for (std::size_t sampleRateIndex = 0; sampleRateIndex < sampleRates.size(); ++sampleRateIndex)
    {
        const auto sampleRate = sampleRates[sampleRateIndex];
        engine.prepare(sampleRate);
        setCutoff(.43f);
        std::size_t readout = 0;
        for (int n = 0; n <= frames.back(); ++n)
        {
            if (n == 8192) setCutoff(.95f);
            if (n == 8320) setCutoff(.13f);
            double input = 0.0;
            if (n >= 4096)
                for (std::size_t tone = 0; tone < frequencies.size(); ++tone)
                    input += .02 * std::sin(6.283185307179586 * frequencies[tone] * n / sampleRate
                                           + (static_cast<double>(tone) + 1.0) / 7.0);
            float left = static_cast<float>(input), right = 0.f;
            engine.process(left, right);
            if (n == frames[readout])
            {
                require(std::abs(left - reference[sampleRateIndex][readout]) < .00015f,
                        "Cutoff automation follows the measured ramp and retarget timing");
                ++readout;
            }
        }
    }
}

void testFourthOrderHighPass()
{
    Engine engine;
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    const auto compare = [&](double sampleRate, float cutoffPosition, float q,
                             const auto& input, const auto& reference)
    {
        engine.prepare(sampleRate);
        settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - cutoffPosition);
        settings.values[resonance] = q;
        for (std::size_t mode = 0; mode < reference.size(); ++mode)
        {
            engine.reset();
            settings.values[filterType] = static_cast<float>(31 + mode);
            engine.beginBlock(settings, {});
            double error = 0.0, energy = 0.0;
            for (std::size_t n = 0; n < input.size(); ++n)
            {
                float left = input[n], right = 0.f;
                engine.process(left, right);
                const auto target = reference[mode][n];
                error += (left - target) * (left - target);
                energy += target * target;
                require(right == 0.f, "The fourth-order high-pass ladder preserves independent stereo histories");
            }
            require(std::sqrt(error / energy) < .025,
                    "The fourth-order high-pass ladder matches the measured response onset");
        }
    };

    constexpr std::array<float, 12> pulse {.15f, -.15f, -.15f, .15f};
    constexpr std::array<std::array<float, 12>, 2> reference48 {{
        {.60090697f, -1.06562591f, -.38157302f, 1.19844902f, -.14516792f, -.09191725f,
         -.05599631f, -.03275897f, -.01835532f, -.00983391f, -.00505791f, -.00255093f},
        {.08565457f, -.15290050f, -.05320489f, .17241965f, -.02124469f, -.01345999f,
         -.00820768f, -.00480898f, -.00270155f, -.00145409f, -.00075367f, -.00038506f}
    }};
    compare(48000.0, .60f, 75.f, pulse, reference48);

    constexpr std::array<float, 16> noise {
        -.05630575f, -.03121072f, -.21483985f, -.07490944f, .02792042f, .00659953f, .08606898f, .02334338f,
        -.05427900f, -.03803864f, -.01354955f, -.06412391f, .02487152f, .02567117f, .01089531f, -.07827643f
    };
    constexpr std::array<std::array<float, 16>, 2> reference96 {{
        {-.28992730f, -.00432613f, -.91953397f, .32010275f, .81504405f, .38340402f, .62794220f, -.02967390f,
         -.47987098f, -.20876926f, .00231008f, -.26865211f, .32214773f, .16664129f, -.02119731f, -.51338756f},
        {-.03883206f, -.00053081f, -.12258087f, .04503583f, .11061164f, .05219245f, .08434077f, -.00417429f,
         -.06452487f, -.02818343f, .00010462f, -.03619596f, .04297081f, .02208418f, -.00308614f, -.06898897f}
    }};
    compare(96000.0, .71f, 81.2f, noise, reference96);
}

void testTwoPoleLadderLevels()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[resonance] = 90.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - .454f);

    struct Probe { int mode; float amplitude; double sineRms, squareRms, tolerance; };
    // Settled 1125 Hz measurements from the reference at 48 kHz.
    constexpr std::array<Probe, 7> probes {{
        {17, .0075f, .19383, .24383, .015},
        {18, .0075f, .02402, .03040, .002},
        {29, .0075f, .18777, .23786, .015},
        {30, .0075f, .02345, .03000, .002},
        {23, .0075f, .28602, .36009, .012},
        {18, .4f, .32872, .35935, .065},
        {29, .4f, 2.91375, 3.81553, .6},
    }};
    for (const auto& probe : probes)
    {
        engine.reset();
        settings.values[filterType] = static_cast<float>(probe.mode);
        engine.beginBlock(settings, {});
        double sineEnergy = 0.0, squareEnergy = 0.0;
        constexpr int settle = 2048, measure = 4096;
        for (int n = 0; n < settle + measure; ++n)
        {
            const auto cycle = (n * 3) % 128;
            const auto phase = 6.283185307179586 * cycle / 128.0;
            float left = probe.amplitude * static_cast<float>(std::sin(phase));
            float right = cycle == 0 ? 0.f : cycle <= 64 ? probe.amplitude : -probe.amplitude;
            engine.process(left, right);
            if (n >= settle)
            {
                sineEnergy += left * left;
                squareEnergy += right * right;
            }
        }
        require(std::abs(std::sqrt(sineEnergy / measure) - probe.sineRms) < probe.tolerance,
                "The two-pole ladder matches the measured resonant sine level");
        require(std::abs(std::sqrt(squareEnergy / measure) - probe.squareRms) < probe.tolerance,
                "The two-pole ladder matches the measured resonant square level");
    }
}

void testXpHighPassAtMaximumCutoff()
{
    Engine engine;
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 29.f;
    settings.values[filterMix] = 100.f;
    settings.values[cutoff] = 16000.f;
    settings.values[resonance] = 71.5f;

    struct Probe { double sampleRate, tolerance; std::array<double, 12> response; };
    // Signed stereo difference from independent reference impulses, divided by twice the input amplitude.
    constexpr std::array<Probe, 3> probes {{
        {44100.0, .08, {.14867325, -.69524150, 1.18091761, -.79086010, -.15880837, .69459464,
                        -.47942686, -.08274318, .40949709, -.29033398, -.04223142, .24127581}},
        {48000.0, .08, {.26982246, -1.02238776, 1.33778126, -.39964783, -.72042111, .72069422,
                        .09040526, -.57638111, .27970260, .25013846, -.35249580, .02986383}},
        {96000.0, .14, {1.77807949, -2.84381991, -.36037184, .81266288, 1.15013804, .54328382,
                        -.39761137, -.87687463, -.58618496, .12417909, .62554533, .55279559}},
    }};
    for (const auto& probe : probes)
    {
        engine.prepare(probe.sampleRate);
        engine.beginBlock(settings, {});
        processConstant(engine, 256, 0.f);
        double error = 0.0, energy = 0.0;
        constexpr float amplitude = .002f;
        for (std::size_t n = 0; n < probe.response.size(); ++n)
        {
            float left = n == 0 ? amplitude : 0.f;
            float right = -left;
            engine.process(left, right);
            const auto target = probe.response[n];
            const auto difference = (left - right) / (2.0 * amplitude) - target;
            error += difference * difference;
            energy += target * target;
        }
        require(std::sqrt(error / energy) < probe.tolerance,
                "HP2 XP HQ matches the measured impulse at maximum Cutoff across sample rates");
    }
}

void testXpBandPassHeadroom()
{
    Engine engine;
    engine.prepare(rate);
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterMix] = 100.f;
    settings.values[resonance] = 50.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - .454f);

    // The original's settled 1125 Hz square peaks at 0.4 input amplitude.
    constexpr std::array<int, 2> modes {23, 25};
    constexpr std::array<float, 2> reference {2.77874f, 2.75488f};
    for (std::size_t i = 0; i < modes.size(); ++i)
    {
        engine.reset();
        settings.values[filterType] = static_cast<float>(modes[i]);
        engine.beginBlock(settings, {});
        float peak = 0.f;
        for (int n = 0; n < 6144; ++n)
        {
            const auto cycle = (n * 3) % 128;
            float left = 0.f;
            float right = cycle == 0 ? 0.f : cycle <= 64 ? .4f : -.4f;
            engine.process(left, right);
            require(left == 0.f, "The XP band-pass ladder preserves independent stereo histories");
            if (n >= 2048)
                peak = std::max(peak, std::abs(right));
        }
        require(std::abs(peak - reference[i]) < .55f,
                "The XP band-pass ladder retains the measured peak above the old wet ceiling");
    }
}

void testEnhancer()
{
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[colorOn] = 1.f;
    settings.values[excite] = 0.f;
    settings.values[saturation] = 50.f;
    Engine engine;
    engine.prepare(48000);
    engine.beginBlock(settings, {});
    float left = .1f, right = -.8f;
    engine.process(left, right);
    require(std::abs(left - .3f) < 1.e-6f && std::abs(right + .975f) < 1.e-6f,
            "Softsat applies the measured linear gain and compression knee");

    left = 4.f;
    right = -4.f;
    engine.process(left, right);
    require(std::abs(left + 4.625f) < 1.e-5f && std::abs(right - 4.625f) < 1.e-5f,
            "Softsat continues its descending curve above unit input");

    settings.values[excite] = 100.f;
    settings.values[saturation] = 0.f;
    engine.reset();
    engine.beginBlock(settings, {});
    left = .1f;
    right = -.1f;
    engine.process(left, right);
    require(left == .1f && right == -.1f, "Opposite stereo transients cancel in the Xcita detector");

    engine.reset();
    engine.beginBlock(settings, {});
    left = right = .1f;
    engine.process(left, right);
    require(std::abs(left - .10113732f) < 1.e-6f && left == right,
            "A cold Xcita instance ramps the reference high-pass contribution");

    engine.reset();
    engine.beginBlock(settings, {});
    left = 2.f;
    right = -2.f;
    engine.process(left, right);
    require(left == .999f && right == -.999f, "Full Xcita limits the processed path exactly");

    settings.values[excite] = 50.f;
    engine.reset();
    engine.beginBlock(settings, {});
    left = 2.f;
    right = -2.f;
    engine.process(left, right);
    require(std::abs(left - 1.4995f) < 1.e-6f && right == -left,
            "Partial Xcita retains input headroom through its dry contribution");
}

void testHp2ExciterDetector()
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 28.f;
    settings.values[cutoff] = 80.f - 3980.f * std::log10(1.f - .765f);
    settings.values[resonance] = 41.f;
    settings.values[filterMix] = 100.f;
    settings.values[colorOn] = 1.f;
    settings.values[excite] = 100.f;
    settings.values[saturation] = 0.f;
    Engine engine;
    engine.prepare(48000.0);
    engine.beginBlock(settings, {});
    for (int i = 0; i < 512; ++i)
    {
        float left = 0.f, right = 0.f;
        engine.process(left, right);
        require(left == 0.f && right == 0.f, "HP2 detector leaves digital silence intact");
    }

    // Subtract channels to cancel shared noise in four reference renders.
    // Sample one frame after opposite triangle corners every 480 frames.
    const auto triangle = [](int frame, int period)
    {
        return 1.f - 4.f * std::abs(static_cast<float>(frame % period) / period - .5f);
    };
    for (int n = 0; n < 4096; ++n)
    {
        float left = .016f * triangle(n, 240);
        float right = .01056f * triangle(n, 160);
        engine.process(left, right);
        if (n >= 720 && n % 480 == 241)
            require(std::abs((left - right) - .000790f) < .00004f,
                    "HP2 K20 into Xcita preserves quiet stereo transients");
    }
}

void testFilterBeforeEnhancer()
{
    Engine combined, filterOnly, enhancerOnly;
    combined.prepare(rate);
    filterOnly.prepare(rate);
    enhancerOnly.prepare(rate);
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[colorOn] = 1.f;
    settings.values[saturation] = 80.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 2.f;
    combined.beginBlock(settings, {});
    settings.values[colorOn] = 0.f;
    filterOnly.beginBlock(settings, {});
    settings.values[colorOn] = 1.f;
    settings.values[filterOn] = 0.f;
    enhancerOnly.beginBlock(settings, {});
    for (int n = 0; n < 1280; ++n)
    {
        float left = .3f * std::sin(.025f * n), right = .25f * std::cos(.028f * n);
        float stagedLeft = left, stagedRight = right;
        combined.process(left, right);
        filterOnly.process(stagedLeft, stagedRight);
        enhancerOnly.process(stagedLeft, stagedRight);
        require(std::abs(left - stagedLeft) < 1.e-6f && std::abs(right - stagedRight) < 1.e-6f,
                "The enhancer takes the output of the multimode filter");
    }
}

void testMasterInitialGain()
{
    auto s = defaults();
    s.values[gateOn] = 0;
    s.values[output] = -12;
    Engine e;
    e.prepare(rate);
    e.beginBlock(s, {});
    require(std::abs(processConstant(e, 1, .5f) - .5f * std::pow(10.f, -.6f)) < 1.e-6f,
            "The first sample uses the saved output gain");
    s.values[output] = 0;
    e.beginBlock(s, {});
    require(processConstant(e, 1, .5f) < .13f, "Live output gain changes are smoothed");
    s.values[bypass] = 1;
    s.values[output] = -12;
    e.reset();
    e.beginBlock(s, {});
    require(processConstant(e, 1, .5f) == .5f, "A saved bypass applies to the first sample");
}

void testModesAndBypass()
{
    Engine e;
    for (double sampleRate : {44100.0, 48000.0, 96000.0})
    {
        e.prepare(sampleRate);
        for (int type = 0; type < 34; ++type)
        {
            auto s = defaults();
            s.values[gateOn] = 0;
            s.values[filterOn] = s.values[flangeOn] = s.values[delayOn] = s.values[reverbOn] = 1;
            s.values[filterType] = static_cast<float>(type);
            s.values[modSource] = 1;
            s.values[modDepth] = s.values[reverbSize] = 100;
            s.values[resonance] = 100;
            s.values[delayFeedback] = 94;
            e.reset();
            e.beginBlock(s, {});
            float tailEnergy = 0.f;
            for (int n = 0; n < 18000; ++n)
            {
                float l = n < 256 ? std::sin(static_cast<float>(n) * .4f) : 0.f, r = l;
                e.process(l, r);
                require(std::isfinite(l) && std::isfinite(r) && std::abs(l) < 8.f && std::abs(r) < 8.f,
                        "Active filter, delay, flanger and reverb must remain finite and bounded");
                if (n > 2000) tailEnergy += std::abs(l) + std::abs(r);
            }
            require(tailEnergy > .001f, "Time-based effects produce an audible tail for active filter outputs");
            s.values[bypass] = 1;
            e.beginBlock(s, {});
            require(std::abs(processConstant(e, 12000, .37f) - .37f) < 1.e-5f, "Bypass yields the original input");
        }
    }
}

void testInvertedLfos()
{
    for (const auto shapes : {std::array<int, 2>{0, 7}, std::array<int, 2>{1, 8}, std::array<int, 2>{4, 9}})
    {
        Engine ordinary, inverted;
        ordinary.prepare(rate);
        inverted.prepare(rate);
        auto s = defaults();
        s.values[gateOn] = 0;
        s.values[panOn] = 1;
        s.values[panDepth] = 100;
        s.values[panSync] = 0;
        s.values[panRate] = 8;
        s.values[panShape] = static_cast<float>(shapes[0]);
        ordinary.beginBlock(s, {});
        s.values[panShape] = static_cast<float>(shapes[1]);
        inverted.beginBlock(s, {});
        for (int n = 0; n < 12000; ++n)
        {
            float l = 1.f, r = 1.f, il = 1.f, ir = 1.f;
            ordinary.process(l, r);
            inverted.process(il, ir);
            require(std::abs(l + il - 2.f) < .00001f && std::abs(r + ir - 2.f) < .00001f,
                    "Inverted LFO shapes reverse the complete panning trajectory");
        }
    }
}

void testRandomPanControlRamp()
{
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[panOn] = 1.f;
    settings.values[panDepth] = 100.f;
    settings.values[panRate] = 8.f;
    settings.values[panSync] = 0.f;
    Engine engine;
    engine.prepare(rate);
    for (const float shape : {5.f, 6.f})
    {
        settings.values[panShape] = shape;
        engine.reset();
        engine.beginBlock(settings, {});
        float start = 0.f, midpoint = 0.f, end = 0.f;
        for (int n = 0; n <= 3008; ++n)
        {
            float left = 1.f, right = 1.f;
            engine.process(left, right);
            const auto position = .5f * (right - left);
            if (n == 2944) start = position;
            if (n == 2976) midpoint = position;
            if (n == 3008) end = position;
        }
        require(start == 0.f && std::abs(midpoint) > .0001f
                && std::abs(2.f * midpoint - end) < .000001f,
                "Random LFO transitions interpolate across the 64-frame control grid");
    }
}

void testLegacyRandom()
{
    std::uint32_t state = 1;
    for (const auto expected : {41u, 18467u, 6334u, 26500u, 19169u})
        require(nextLegacyDraw(state) == expected, "Windows rand sequence");
#if defined(_MSC_VER)
    for (auto seed : {0u, 1u, 2u, 0xffffffffu})
    {
        std::srand(seed);
        state = seed;
        for (int i = 0; i < 4096; ++i)
            require(nextLegacyDraw(state) == static_cast<unsigned>(std::rand()), "Windows CRT parity");
    }
#endif
}

void testSeededRandomPanBoundaries()
{
    // At nominal half-cycle boundaries the next draw can already be in the
    // ramp or it can still be pending. Check both cases against the VST2.
    struct Probe { std::uint32_t seed; double bpm; float division; int frame; float left, next; };
    constexpr std::array probes {
        Probe {1797640027u,  90., 4.f, 16000, .11676155f, .11676155f},
        Probe {1797640023u, 100., 5.f, 28800, .13000000f, .11667903f},
        Probe {1797640020u, 120., 5.f, 48000, .11661556f, .14526975f},
        Probe {1797640020u, 120., 4.f, 24000, .14526975f, .14526975f},
        Probe {1797640021u, 120., 3.f, 24000, .19665559f, .16198893f},
        Probe {1797640021u, 120., 2.f, 24000, .18369858f, .16824897f},
        Probe {1797640030u, 125., 1.f,  2880, .11682503f, .15149170f},
        Probe {1797640025u, 150., 4.f, 19200, .11671712f, .08205046f}
    };
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[panOn] = 1.f;
    settings.values[panDepth] = 80.f;
    settings.values[panShape] = 5.f;
    settings.values[panSync] = 1.f;
    settings.values[panFeel] = 0.f;
    for (const auto& probe : probes)
    {
        settings.values[panDivision] = probe.division;
        Engine engine(probe.seed);
        engine.prepare(rate);
        for (const int blockSize : {256, 113})
        {
            engine.reset();
            for (int n = 0; n <= probe.frame + 64; ++n)
            {
                if (n % blockSize == 0)
                    engine.beginBlock(settings, {probe.bpm, 4, n * probe.bpm / (60.0 * rate), true, true});
                float l = .13f, r = .13f;
                engine.process(l, r);
                if (n == probe.frame || n == probe.frame + 64)
                    require(std::abs(l - (n == probe.frame ? probe.left : probe.next)) < 2.e-6f,
                            "Synced Random Square draws on the measured control frame");
            }
        }
    }
}

void testSeededRandomPanTransport()
{
    auto settings = initPreset();
    settings.values[bypass] = 0.f;
    settings.values[panOn] = 1.f;
    settings.values[panDepth] = 80.f;
    settings.values[panShape] = 5.f;
    settings.values[panSync] = 1.f;
    settings.values[panDivision] = 3.f;
    settings.values[panFeel] = 1.f;

    struct Probe
    {
        std::uint32_t seed;
        int jump;
        std::array<int, 5> frames;
        std::array<float, 5> left;
    };
    // Sampled left channel from three matched-seed stereo VST2 captures.
    constexpr std::array probes {
        Probe {1797114721u, 0, {3900, 4500, 8500, 129000, 132200},
               {.129999995f, .043812063f, .119129300f, .054965239f, .114939727f}},
        Probe {1797114722u, -131072, {130000, 131100, 134900, 135300, 139300},
               {.189139739f, .189139739f, .189139739f, .203371614f, .215743572f}},
        Probe {1797114723u, 131072, {130000, 131100, 132900, 133200, 137200},
               {.115307897f, .115307897f, .115307897f, .083797172f, .170997575f}}
    };
    for (const auto& probe : probes)
    {
        Engine engine(probe.seed);
        engine.prepare(rate);
        for (int pass = 0; pass < 2; ++pass)
        {
            engine.reset();
            std::size_t sample = 0;
            for (int n = 0; n <= probe.frames.back(); ++n)
            {
                if (n % 256 == 0)
                {
                    const auto position = n + (n >= 131072 ? probe.jump : 0);
                    engine.beginBlock(settings, {120., 4., position / 24000., true, true});
                }
                float left = .13f, right = .13f;
                engine.process(left, right);
                if (n == probe.frames[sample])
                {
                    require(std::abs(left - probe.left[sample]) < 2.e-6f,
                            "Seeded Random Square matches the reference through transport seeks and DSP reset");
                    ++sample;
                }
            }
        }
    }
}

void testFilterModCutoffFloor()
{
    Engine stationary, modulated;
    stationary.prepare(rate);
    modulated.prepare(rate);
    auto settings = defaults();
    settings.values[gateOn] = 0.f;
    settings.values[filterOn] = 1.f;
    settings.values[filterType] = 0.f;
    settings.values[filterMix] = 100.f;
    settings.values[modSource] = 2.f;
    settings.values[modDepth] = 100.f;
    settings.values[attack] = 0.f;
    settings.values[sustain] = 100.f;
    settings.patterns[0].routes[filter] = true;
    settings.patterns[0].levels.fill(0.f);
    for (const float frequency : {80.f, 40.f})
    {
        stationary.reset();
        modulated.reset();
        settings.values[cutoff] = frequency;
        settings.values[filterModOn] = 0.f;
        stationary.beginBlock(settings, {});
        settings.values[filterModOn] = 1.f;
        modulated.beginBlock(settings, {});
        for (int n = 0; n < 8000; ++n)
        {
            const auto input = .2f * std::sin(static_cast<float>(n) * .029f);
            float left = input, right = input;
            float modLeft = input, modRight = input;
            stationary.process(left, right);
            modulated.process(modLeft, modRight);
            require(std::abs(left - modLeft) < 1.e-6f && std::abs(right - modRight) < 1.e-6f,
                    "Negative Filter Mod stops at the reference dial floor or an existing lower cutoff");
        }
    }
}

void testFactory()
{
    for (int i = 0; i < factoryCount; ++i)
    {
        const auto settings = factoryPreset(i);
        require(settings.values == factoryPreset(i).values
                && settings.patterns[0].levels == factoryPreset(i).patterns[0].levels, "Repeatable presets");
        require(settings[cutoff] >= 80.f && settings[flangeFeedback] >= 0.f && settings[length] >= 2.f,
                "New factory settings fit the reference cutoff, feedback, and Length dials");
        for (std::size_t p = 0; p < paramCount; ++p)
            require(settings.values[p] >= specs[p].minimum && settings.values[p] <= specs[p].maximum,
                    "All factory values inside their registered ranges");
    }
}
}

int main()
{
    testSequence();
    testSwingAndRelease();
    testSequenceEditingAndEnvelope();
    testSequencerControlGrid();
    testTripletPatternBoundary();
    testFilterLfoControlRamp();
    testBandPassCoefficientChanges();
    testImportedStartup();
    testRingCarrierStartup();
    testRingCarrierModulation();
    testRingCarrierAtMaximumCutoff();
    testPanLaws();
    testEchoAndReset();
    testEchoResize();
    testEchoDamping();
    testCombResponse();
    testCombLevelControl();
    testModulatedCombCrossfade();
    testFlangerContinuity();
    testFlangerSpread();
    testFlangerBaseQuantization();
    testFlangerFeedback();
    testReverbResponse();
    testReverbLongTail();
    testRoomPhraseAlignment();
    testDrivenRoomDecay();
    testPrimaryFilters();
    testFatFilterSaturation();
    testLp2FatCutoffHistory();
    testWaveshaperTransfer();
    testLegacyBandpass();
    testHqLowPassGain();
    testHqResonantWaveforms();
    testK20CutoffRamp();
    testK20LowPassSweep();
    testK20HighPassFeedback();
    testMgBandPassResonantWaveforms();
    testSvfCutoffRamp();
    testSvfHqResonantWaveforms();
    testSvfDrivenIntegrators();
    testSvfMaximumResonanceDecay();
    testFourthOrderLadderOnset();
    testXpDrivenResonance();
    testXpResonantDecay();
    testXpLowTriangle();
    testXpLowSweep();
    testXpUpperSweep();
    testXpBandPass4TriangleLevel();
    testXpBandPass4DrivenSine();
    testXpBandPass4DrivenLevel();
    testXpBandPass4AtMaximumCutoff();
    testXpBandPass4DrivenReadout();
    testMgBandPass4Response();
    testMgBandPass4Headroom();
    testFilterCutoffRetarget();
    testFourthOrderHighPass();
    testTwoPoleLadderLevels();
    testXpHighPassAtMaximumCutoff();
    testXpBandPassHeadroom();
    testEnhancer();
    testHp2ExciterDetector();
    testFilterBeforeEnhancer();
    testMasterInitialGain();
    testModesAndBypass();
    testInvertedLfos();
    testRandomPanControlRamp();
    testLegacyRandom();
    testSeededRandomPanBoundaries();
    testSeededRandomPanTransport();
    testFilterModCutoffFloor();
    testFactory();
    std::cout << "Sequencer, MIDI, panning, echoes, flanger, filter modes, tails, bypass and all 128 factory presets passed.\n";
}
