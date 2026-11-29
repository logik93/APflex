// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Parameters.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace apflex::reference
{
inline float freeDelay(float value)
{
    // The legacy free-time dial combines a rhythmic lookup and a continuous offset.
    constexpr std::array<int, 201> milliseconds {
        6000, 6000, 6000, 6000, 6000, 6000, 6000, 6000, 6000, 6000, 5900, 5690, 5480, 5270,
        5060, 4850, 4640, 4430, 4220, 4010, 3867, 3727, 3587, 3447, 3307, 3167, 3027, 2887,
        2747, 2682, 2717, 2752, 2787, 2822, 2857, 2892, 2927, 2962, 2997, 2905, 2800, 2695,
        2590, 2485, 2380, 2275, 2170, 2065, 1973, 1903, 1833, 1763, 1693, 1623, 1553, 1483,
        1413, 1343, 1348, 1366, 1383, 1401, 1418, 1436, 1453, 1471, 1488, 1483, 1430, 1378,
        1325, 1273, 1220, 1168, 1115, 1062, 1010, 972, 937, 902, 867, 832, 797, 762,
        727, 692, 669, 678, 687, 695, 704, 713, 722, 730, 739, 748, 730, 704,
        678, 651, 625, 599, 572, 546, 520, 496, 478, 461, 443, 426, 408, 391,
        373, 356, 338, 336, 341, 345, 350, 354, 358, 363, 367, 371, 373, 359,
        346, 333, 320, 307, 294, 281, 268, 254, 244, 235, 227, 218, 209, 200,
        192, 183, 174, 167, 169, 171, 174, 176, 178, 180, 182, 184, 187, 183,
        177, 170, 164, 157, 151, 144, 138, 131, 125, 120, 116, 111, 107, 103,
        98, 94, 90, 85, 84, 85, 86, 87, 88, 89, 91, 92, 93, 94,
        90, 87, 84, 80, 77, 74, 71, 67, 64, 61, 59, 57, 55, 53,
        50, 48, 46, 44, 42
    };
    const auto at = 200.f * std::clamp(value, 0.f, 1.f);
    const auto left = std::min(199, static_cast<int>(at));
    return static_cast<float>(milliseconds[left]) + (at - static_cast<float>(left))
        * static_cast<float>(milliseconds[left + 1] - milliseconds[left]);
}


inline float fromPosition(Param id, float position)
{
    const auto p = std::clamp(position, 0.f, 1.f);
    switch (id)
    {
        case cutoff: case delayCutoff:
            return 80.f - 3980.f * std::log10(std::max(.0001f, 1.f - p));
        case output:
            return p == 0.f ? -220.f : 54.74f * std::log10(1.3f * p);
        case delayLeft: case delayRight: return freeDelay(p);
        case panRate: case modRate: case flangeRate: return 8.f * p;
        case flangeDelay: return .1f + 9.9f * p;
        case flangeFeedback: return 95.f * p;
        default: return specs[id].minimum + (specs[id].maximum - specs[id].minimum) * p;
    }
}

inline float toPosition(Param id, float value, float hint = .5f)
{
    float result = 0.f;
    switch (id)
    {
        case cutoff: case delayCutoff:
            result = value >= 16000.f ? 1.f : 1.f - std::pow(10.f, (80.f - value) / 3980.f);
            break;
        case output:
            result = value <= -220.f ? 0.f : std::pow(10.f, value / 54.74f) / 1.3f;
            break;
        case delayLeft: case delayRight:
        {
            // Some reference lookup segments overlap. Prefer the current position when several
            // positions represent the same time, so dragging stays on the selected segment.
            float error = std::numeric_limits<float>::max(), distance = error;
            for (int i = 0; i < 200; ++i)
            {
                const auto a = freeDelay(static_cast<float>(i) / 200.f);
                const auto b = freeDelay(static_cast<float>(i + 1) / 200.f);
                const auto fraction = a == b ? std::clamp(hint * 200.f - static_cast<float>(i), 0.f, 1.f)
                                             : std::clamp((value - a) / (b - a), 0.f, 1.f);
                const auto candidate = (static_cast<float>(i) + fraction) / 200.f;
                const auto difference = std::abs(a + fraction * (b - a) - value);
                const auto proximity = std::abs(candidate - hint);
                if (difference < error - .001f || (std::abs(difference - error) <= .001f && proximity < distance))
                {
                    error = difference;
                    distance = proximity;
                    result = candidate;
                }
            }
            break;
        }
        case panRate: case modRate: case flangeRate: result = value / 8.f; break;
        case flangeDelay: result = (value - .1f) / 9.9f; break;
        case flangeFeedback: result = value / 95.f; break;
        default: result = (value - specs[id].minimum) / (specs[id].maximum - specs[id].minimum); break;
    }
    return std::clamp(result, 0.f, 1.f);
}
}
