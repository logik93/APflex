// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace apflex
{
// Parallel second-order responses fitted to public-interface impulse renders.
// Each row contains feedthrough and two frequency, damping, low-pass, band-pass sections.
inline constexpr float extendedFilterCalibration[2][3][9] {
    // HP4 XP HQ
    {
        {0.95288091f, 0.7918601f, 1.8475081f, -2.9525466f, -2.1164994f, 1.3103449f, 1.950031f, 1.9992589f, -1.6200082f},
        {4.7380913f, 0.85286639f, 0.37733493f, 0.86994865f, -0.025171699f, 2.0121694f, 1.8212239f, -5.6077294f, -9.3775807f},
        {7.3877774f, 0.95754635f, 0.08791442f, 1.0463068f, -0.75716016f, 2.1693103f, 1.7985741f, -8.4323054f, -13.241549f},
    },
    // HP4 MG HQ
    {
        {0.95290018f, 0.82540638f, 1.7831679f, -1.4203878f, -0.33080917f, 1.3356088f, 1.953143f, 0.46665814f, -2.6402682f},
        {0.95292522f, 0.85323071f, 0.37536371f, 0.17408568f, -0.0054386572f, 2.010715f, 1.821217f, -1.1266662f, -1.8874109f},
        {0.95288371f, 0.95754248f, 0.087970527f, 0.13495706f, -0.097818603f, 2.1714392f, 1.7973352f, -1.0876034f, -1.7065302f},
    },
};
}
