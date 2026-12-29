// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Parameters.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace apflex::reference
{
inline double freeDelayAt(double position)
{
    // At each octave the same three segments run from 6 s to 4 s,
    // then to 8/3 s before rising to 3 s. The first interval is capped at 6 s.
    constexpr std::array<double, 4> endpoints {6000.0, 4000.0, 8000.0 / 3.0, 3000.0};
    const auto travel = std::max(0.0, 21.0 * std::clamp(position, 0.0, 1.0) - 1.0);
    const auto octave = std::min(6, static_cast<int>(travel / 3.0));
    const auto local = travel - 3.0 * octave;
    const auto segment = std::min(2, static_cast<int>(local));
    const auto fraction = local - segment;
    const auto time = endpoints[segment] + fraction * (endpoints[segment + 1] - endpoints[segment]);
    return std::ldexp(time, -octave);
}

inline float freeDelay(float position)
{
    return static_cast<float>(freeDelayAt(position));
}

// The measured free-running echo uses a rate in Hz. Rounding the reversed
// dial, the interpolated period and the reciprocal separately determines
// which side of a whole-sample boundary the first echo falls on.
inline float freeDelayHz(float position)
{
    const auto travel = static_cast<float>(21.0 * (1.0 - std::clamp(position, 0.f, 1.f)));
    const auto index = std::min(19, static_cast<int>(travel));
    const auto fraction = std::min(1.0, static_cast<double>(travel) - index);
    constexpr std::array<float, 4> seconds {1.f / 24.f, 1.f / 16.f, 3.f / 32.f, 1.f / 12.f};
    const auto segment = index % 3;
    const double start = seconds[segment];
    const double end = seconds[segment + 1];
    const auto period = std::ldexp(static_cast<float>(start + fraction * (end - start)), index / 3);
    return 1.f / period;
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
            // Several segments represent the same time. Keep the nearest dial position.
            double error = std::numeric_limits<double>::max(), distance = error;
            for (int i = 0; i < 21; ++i)
            {
                const auto a = freeDelayAt(i / 21.0);
                const auto b = freeDelayAt((i + 1) / 21.0);
                const auto fraction = a == b ? std::clamp(hint * 21.0 - i, 0.0, 1.0)
                                             : std::clamp((value - a) / (b - a), 0.0, 1.0);
                const auto candidate = (i + fraction) / 21.0;
                const auto difference = std::abs(a + fraction * (b - a) - value);
                const auto proximity = std::abs(candidate - hint);
                if (difference < error - .001 || (std::abs(difference - error) <= .001 && proximity < distance))
                {
                    error = difference;
                    distance = proximity;
                    result = static_cast<float>(candidate);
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
