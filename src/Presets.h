// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Parameters.h"
#include <algorithm>
#include <random>

namespace apflex
{
inline constexpr std::array<const char*, 8> categories {
    "Pulse", "Stutter", "Stereo", "Filter", "Metal", "Echo", "Space", "Motion"
};
inline constexpr std::array<const char*, 16> variations {
    "Beacon", "Vector", "Orbit", "Relay", "Coil", "Flux", "Tide", "Arc",
    "Sparks", "Glide", "Phase", "Bloom", "Prism", "Drift", "Cascade", "Horizon"
};
inline constexpr int factoryCount = static_cast<int>(categories.size() * variations.size());

inline Settings factoryPreset(int index)
{
    const int family = index / 16;
    const int variant = index % 16;
    auto settings = defaults();
    auto& v = settings.values;
    auto& primary = settings.patterns[0];
    auto& secondary = settings.patterns[1];
    std::mt19937 random(static_cast<unsigned>(6031 + index * 977));
    const auto unit = [&random] { return static_cast<float>(random() >> 8) * (1.f / 16777216.f); };

    v[length] = variant < 4 ? 2.f : (variant < 13 ? 3.f : 4.f);
    v[lengthFeel] = variant == 7 ? 1.f : (variant == 15 ? 2.f : 0.f);
    v[swing] = static_cast<float>(variant % 5) * 5.f;
    v[attack] = 3.f + 2.f * static_cast<float>(variant % 5);
    v[sustain] = 36.f + 5.f * static_cast<float>(variant % 11);
    v[decay] = 16.f + 4.f * static_cast<float>(variant % 6);

    for (int step = 0; step < stepCount; ++step)
    {
        const bool accent = step % 4 == 0;
        primary.levels[step] = accent ? 1.f : (unit() > .48f ? .25f + unit() * .64f : 0.f);
        primary.ties[step] = !accent && primary.levels[step] > .55f && unit() > .88f;
        secondary.levels[step] = static_cast<float>((step + variant) % stepCount) / 15.f;
        secondary.ties[step] = true;
    }

    switch (family)
    {
        case 1:
            v[length] = static_cast<float>(2 + variant % 2);
            v[sustain] *= .55f;
            v[colorOn] = 1;
            v[saturation] = 10.f + static_cast<float>(variant) * 2.f;
            break;
        case 2:
            v[gateOn] = variant % 2 == 0 ? 0.f : 1.f;
            v[panOn] = 1;
            v[panShape] = static_cast<float>(variant % 7);
            v[panDepth] = 44.f + static_cast<float>(variant) * 3.f;
            v[panDivision] = static_cast<float>(3 + variant % 5);
            if (variant > 7)
            {
                v[panSource] = 1;
                secondary.routes[pan] = true;
            }
            break;
        case 3:
            v[gateOn] = 0;
            v[filterOn] = 1;
            v[filterType] = static_cast<float>(variant % 8);
            v[cutoff] = 320.f + static_cast<float>(variant) * 125.f;
            v[modSource] = variant < 6 ? 1.f : 2.f;
            v[modDepth] = 28.f + static_cast<float>(variant) * 3.f;
            v[modShape] = static_cast<float>(variant % 7);
            secondary.routes[filter] = true;
            break;
        case 4:
            v[gateOn] = variant < 5 ? 0.f : 1.f;
            v[flangeOn] = 1;
            v[flangeFeedback] = variant % 2 == 0 ? 41.f : 57.f;
            v[flangeRate] = .07f + static_cast<float>(variant) * .045f;
            v[filterOn] = variant > 7 ? 1.f : 0.f;
            v[filterType] = variant > 11 ? 9.f : 8.f;
            v[filterMix] = 36;
            v[cutoff] = 80.f + static_cast<float>(variant) * 44.f;
            break;
        case 5:
            v[delayOn] = 1;
            v[delayLeftDivision] = static_cast<float>(2 + variant % 4);
            v[delayRightDivision] = static_cast<float>(3 + variant % 4);
            v[delayFeel] = static_cast<float>(variant % 3);
            v[delayFeedback] = 25.f + static_cast<float>(variant) * 3.f;
            break;
        case 6:
            v[reverbOn] = 1;
            v[reverbSize] = 24.f + static_cast<float>(variant) * 5.f;
            v[reverbMix] = 22.f + static_cast<float>(variant) * 3.f;
            v[gateOn] = variant < 6 ? 0.f : 1.f;
            v[delayOn] = variant > 10 ? 1.f : 0.f;
            break;
        case 7:
            v[panOn] = v[filterOn] = v[delayOn] = 1;
            v[panSource] = 1;
            v[modSource] = 2;
            v[cutoff] = 690.f + static_cast<float>(variant) * 95.f;
            secondary.routes[filter] = true;
            settings.patterns[2].routes[pan] = true;
            for (int step = 0; step < stepCount; ++step)
            {
                settings.patterns[2].ties[step] = true;
                settings.patterns[2].levels[step] = step % 8 < 4 ? .25f : .75f;
            }
            break;
        default:
            v[colorOn] = variant > 9 ? 1.f : 0.f;
            break;
    }
    // Keep the factory rhythm and store it explicitly so each Rate can be edited independently.
    v[delayRightFeel] = v[delayFeel] + 1.f;
    return settings;
}
}
