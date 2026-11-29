// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Parameters.h"
#include <juce_core/juce_core.h>
#include <optional>
#include <vector>

namespace apflex::legacy
{
struct Program
{
    Settings settings;
    juce::String name;
    std::array<Param, 2> axes;
};

std::optional<Program> readPreset(const juce::File&);
std::vector<Program> readBank(const juce::File&);
std::optional<Pattern> readPattern(const juce::File&);
}
