// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace apflex
{
enum Param : std::size_t
{
    bypass, masterMix, output,
    gateOn, attack, sustain, decay, swing, length, lengthFeel, midiTrigger,
    colorOn, excite, saturation,
    panOn, panSource, panDepth, panShape, panSync, panRate, panDivision, panFeel,
    filterOn, filterType, cutoff, resonance, filterMix,
    modSource, modDepth, modShape, modSync, modRate, modDivision, modFeel,
    flangeOn, flangeDelay, flangeRate, flangeDepth, flangeFeedback, flangeMix,
    delayOn, delaySync, delayLeft, delayRight, delayLeftDivision, delayRightDivision,
    delayFeel, delayFeedback, delayCutoff, delayMix,
    reverbOn, reverbSize, reverbMix,
    delayRightFeel, filterModOn,
    paramCount
};

struct Spec
{
    const char* id;
    const char* name;
    float minimum, maximum, initial;
    const char* units = "";
    bool logarithmic = false;
    std::string_view choices {};
};

inline constexpr std::array<Spec, paramCount> specs {{
    {"bypass", "Bypass", 0, 1, 0, "", false, "Off|On"},
    {"masterMix", "Global Mix", 0, 100, 100, "%"},
    {"output", "Output", -220, 12, 0, "dB"},
    {"gateOn", "Gate", 0, 1, 1, "", false, "Off|On"},
    {"attack", "Step Attack", 0, 100, 5, "%"},
    {"sustain", "Step Sustain", 0, 100, 80, "%"},
    {"decay", "Step Decay", 0, 100, 12, "%"},
    {"swing", "Step Swing", 0, 100, 0, "%"},
    {"length", "Pattern Bars", 0, 7, 3, "", false, "1/8|1/4|1/2|1|2|4|8|16"},
    {"lengthFeel", "Pattern Timing", 0, 2, 0, "", false, "Straight|Triplet|Dotted"},
    {"midiTrigger", "MIDI Pattern Trigger", 0, 1, 0, "", false, "Off|On"},
    {"colorOn", "Enhancer", 0, 1, 0, "", false, "Off|On"},
    {"excite", "Exciter", 0, 100, 20, "%"},
    {"saturation", "Saturation", 0, 100, 20, "%"},
    {"panOn", "Auto Pan", 0, 1, 0, "", false, "Off|On"},
    {"panSource", "Pan Source", 0, 1, 0, "", false, "LFO|Steps"},
    {"panDepth", "Pan Depth", 0, 100, 70, "%"},
    {"panShape", "Pan Shape", 0, 9, 0, "", false, "Sine|Triangle|Ramp Up|Ramp Down|Square|Random Square|Random Triangle|Inverted Sine|Inverted Triangle|Inverted Square"},
    {"panSync", "Pan Clock", 0, 1, 1, "", false, "Free|Sync"},
    {"panRate", "Pan Rate", 0.f, 25, 0.5f, "Hz", false},
    {"panDivision", "Pan Division", 0, 11, 7, "", false, "1/64|1/32|1/16|1/8|1/4|1/2|1/1|2/1|4/1|8/1|16/1|32/1"},
    {"panFeel", "Pan Timing", 0, 2, 0, "", false, "Straight|Triplet|Dotted"},
    {"filterOn", "Filter", 0, 1, 0, "", false, "Off|On"},
    {"filterType", "Filter Mode", 0, 33, 0, "", false, "LP2 BQ|BP2 BQ|HP2 BQ|LP2 Fat|BP2 Fat|HP2 Fat|Peaking|Notch|CombP|RingMod|CombM|Formant|Tube|Mech|Bit Red|LP2 SVF HQ|LP2 K20 HQ|LP2 XP HQ|LP2 MG HQ|LP4 XP HQ|LP4 MG HQ|BP2 SVF HQ|BP2 K20 HQ|BP2 XP HQ|BP2 MG HQ|BP4 XP HQ|BP4 MG HQ|HP2 SVF HQ|HP2 K20 HQ|HP2 XP HQ|HP2 MG HQ|HP4 XP HQ|HP4 MG HQ|33"},
    {"cutoff", "Filter Cutoff", 20, 20000, 1300, "Hz", true},
    {"resonance", "Filter Resonance", 0, 100, 30, "%"},
    {"filterMix", "Filter Mix", 0, 100, 100, "%"},
    {"modSource", "Filter Mod Source", 0, 2, 0, "", false, "Off|LFO|Steps"},
    {"modDepth", "Filter Mod Depth", 0, 100, 60, "%"},
    {"modShape", "Filter Mod Shape", 0, 9, 0, "", false, "Sine|Triangle|Ramp Up|Ramp Down|Square|Random Square|Random Triangle|Inverted Sine|Inverted Triangle|Inverted Square"},
    {"modSync", "Filter Mod Clock", 0, 1, 1, "", false, "Free|Sync"},
    {"modRate", "Filter Mod Rate", 0.f, 25, 0.25f, "Hz", false},
    {"modDivision", "Filter Mod Division", 0, 11, 7, "", false, "1/64|1/32|1/16|1/8|1/4|1/2|1/1|2/1|4/1|8/1|16/1|32/1"},
    {"modFeel", "Filter Mod Timing", 0, 2, 0, "", false, "Straight|Triplet|Dotted"},
    {"flangeOn", "Flanger", 0, 1, 0, "", false, "Off|On"},
    {"flangeDelay", "Flange Delay", 0.1f, 15, 2.5f, "ms", true},
    {"flangeRate", "Flange Rate", 0.f, 8, 0.25f, "Hz", false},
    {"flangeDepth", "Flange Depth", 0, 100, 55, "%"},
    {"flangeFeedback", "Flange Feedback", -90, 99, 35, "%"},
    {"flangeMix", "Flange Mix", 0, 100, 45, "%"},
    {"delayOn", "Stereo Delay", 0, 1, 0, "", false, "Off|On"},
    {"delaySync", "Delay Clock", 0, 1, 1, "", false, "Free|Sync"},
    {"delayLeft", "Delay Left", 1, 6000, 280, "ms", true},
    {"delayRight", "Delay Right", 1, 6000, 420, "ms", true},
    {"delayLeftDivision", "Delay Left Division", 0, 7, 3, "", false, "1/64|1/32|1/16|1/8|1/4|1/2|1/1|2/1"},
    {"delayRightDivision", "Delay Right Division", 0, 7, 4, "", false, "1/64|1/32|1/16|1/8|1/4|1/2|1/1|2/1"},
    {"delayFeel", "Delay Timing", 0, 2, 0, "", false, "Straight|Triplet|Dotted"},
    {"delayFeedback", "Delay Feedback", 0, 100, 38, "%"},
    {"delayCutoff", "Delay Cutoff", 80, 18000, 4800, "Hz", true},
    {"delayMix", "Delay Mix", 0, 100, 30, "%"},
    {"reverbOn", "Reverb", 0, 1, 0, "", false, "Off|On"},
    {"reverbSize", "Reverb Size", 0, 100, 60, "%"},
    {"reverbMix", "Reverb Mix", 0, 100, 22, "%"},
    {"delayRightFeel", "Delay Right Timing", 0, 3, 0, "", false, "Follow Left|Straight|Triplet|Dotted"},
    {"filterModOn", "Filter Mod", 0, 1, 1, "", false, "Off|On"},
}};

inline constexpr float combFeedbackPerPercent = .0099f;

inline constexpr int patternCount = 8;
inline constexpr int stepCount = 16;
enum Destination { gate, pan, filter, destinationCount };

struct Pattern
{
    std::array<float, stepCount> levels {};
    std::array<bool, stepCount> ties {};
    std::array<bool, destinationCount> routes {};
    bool velocity = true;
};

struct ImportedDelay
{
    float position = -1.f;
    float milliseconds = 0.f;

    bool matches(float value) const { return position >= 0.f && milliseconds == value; }
};

struct Settings
{
    std::array<float, paramCount> values {};
    std::array<Pattern, patternCount> patterns {};
    std::array<ImportedDelay, 2> importedDelays {};
    bool legacyStartup = false;
    float operator[](Param param) const { return values[param]; }
};

inline Settings defaults()
{
    Settings result;
    for (std::size_t i = 0; i < paramCount; ++i)
        result.values[i] = specs[i].initial;

    result.patterns[0].levels = {1.f, 0.f, .65f, 0.f, .9f, 0.f, .75f, .34f,
                                 1.f, 0.f, .62f, 0.f, .95f, .43f, 0.f, .65f};
    result.patterns[0].routes[gate] = true;
    for (int p = 1; p < patternCount; ++p)
        result.patterns[p].levels.fill(1.f);
    return result;
}

inline Settings initPreset()
{
    auto result = defaults();
    result.values[bypass] = 1.f;
    result.values[gateOn] = 0.f;
    result.values[filterModOn] = 0.f;
    result.values[delayRightFeel] = 1.f; // Straight, with an independent right clock.
    result.patterns[0].routes[gate] = false;
    result.patterns[0].levels.fill(1.f);
    return result;
}

}
