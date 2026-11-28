// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "Presets.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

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
    e.beginBlock(s, {120, 4, .2, true, true});
    require(processConstant(e, 850) > .99f, "Tie holds first step beyond sustain");
    e.beginBlock(s, {120, 4, .25, true, true});
    require(processConstant(e, 100) > .8f, "A tied step starts from the previous level");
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
        if (firstLeft < 0 && std::abs(l) > .0001f) firstLeft = n;
        if (firstRight < 0 && std::abs(r) > .0001f) firstRight = n;
    }
    require(firstLeft == 4800 && firstRight == 9600, "Independent stereo echoes at 100 and 200 ms");
    e.reset();
    e.beginBlock(s, {});
    require(processConstant(e, 10000, 0.f) == 0.f, "Reset invalidates stored echoes");

    s.values[delaySync] = 1;
    s.values[delayLeftDivision] = 3;
    s.values[delayFeel] = 1;
    e.reset();
    e.beginBlock(s, {120, 4, 0, true, true});
    firstLeft = -1;
    for (int n = 0; n < 9000; ++n)
    {
        float l = n == 0 ? 1.f : 0.f, r = l;
        e.process(l, r);
        if (firstLeft < 0 && std::abs(l) > .0001f) firstLeft = n;
    }
    require(firstLeft == 8000, "Synced eighth-note triplet at 120 BPM");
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
    for (int i = 0; i < 18000; ++i)
    {
        const auto sample = processConstant(e, 1, .5f);
        require(std::isfinite(sample) && std::abs(sample) <= .501f,
                "High flanger feedback must not boost a steady signal above its input peak");
    }

    s.values[flangeFeedback] = -90;
    e.beginBlock(s, {});
    const auto previous = processConstant(e, 13000, .5f);
    s.values[flangeOn] = 0;
    e.beginBlock(s, {});
    require(std::abs(processConstant(e, 1, .5f) - previous) < .005f,
            "Disabling the flanger must fade out the wet signal");
}

void testModesAndBypass()
{
    Engine e;
    for (double sampleRate : {44100.0, 48000.0, 96000.0})
    {
        e.prepare(sampleRate);
        for (int type = 0; type < 10; ++type)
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
            require(tailEnergy > .001f, "Time-based effects produce an audible tail");
            s.values[bypass] = 1;
            e.beginBlock(s, {});
            require(std::abs(processConstant(e, 12000, .37f) - .37f) < 1.e-5f, "Bypass yields the original input");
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
        for (std::size_t p = 0; p < paramCount; ++p)
            require(settings.values[p] >= specs[p].minimum && settings.values[p] <= specs[p].maximum,
                    "All factory values inside their registered ranges");
    }
}
}

int main()
{
    testSequence();
    testEchoAndReset();
    testFlangerContinuity();
    testModesAndBypass();
    testFactory();
    std::cout << "Sequencer, MIDI, echoes, flanger continuity, filter modes, tails, bypass and all 128 factory presets passed.\n";
}
