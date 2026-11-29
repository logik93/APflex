// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Parameters.h"

namespace apflex
{
struct XYTarget
{
    Param parameter;
    const char* name;
};

// Selector indices stored in CamelSpace FXP and FXB chunks.
inline constexpr std::array<XYTarget, 23> legacyXYTargets {{
    {filterMix, "MmFilterMix"}, {cutoff, "MmFilterCutoff"}, {resonance, "MmFilterRes"},
    {modDepth, "CutoffModDepth"}, {modRate, "CutoffModRate"}, {excite, "DistXcita"},
    {saturation, "DistSoftSat"}, {flangeMix, "FlangerMix"}, {flangeRate, "FlangerRate"},
    {flangeFeedback, "FlangerFeedback"}, {delayMix, "DelayMix"}, {delayFeedback, "DelayFeedback"},
    {delayCutoff, "DelayCutoff"}, {reverbMix, "ReverbMix"}, {masterMix, "MasterMix"},
    {output, "MasterVolume"}, {attack, "SeqAttack"}, {sustain, "SeqSustain"},
    {decay, "SeqDecay"}, {swing, "SeqShuffle"}, {length, "SeqLength"},
    {panDepth, "PanDepth"}, {panRate, "PanRate"}
}};
}
