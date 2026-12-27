// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstdint>

namespace apflex
{
// Windows CRT rand() sequence without touching the host's runtime state.
constexpr std::uint32_t nextLegacyDraw(std::uint32_t& state) noexcept
{
    state = 214013u * state + 2531011u;
    return (state >> 16) & 32767u;
}
}
