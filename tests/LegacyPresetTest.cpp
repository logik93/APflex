// SPDX-License-Identifier: AGPL-3.0-only
#include "LegacyPreset.h"
#include "ReferenceControls.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace
{
using namespace apflex;

void require(bool condition, const char* message)
{
    if (condition) return;
    std::cerr << message << '\n';
    std::exit(1);
}

void text(juce::MemoryOutputStream& out, std::string_view value)
{
    out.write(value.data(), value.size());
}

void writeProgram(juce::MemoryOutputStream& out, float patternLength)
{
    out.writeFloat(1.f);
    out.writeString("Triplet");
    out.writeInt(344);
    std::array<float, 344> values {};
    values[1] = 1;
    values[2] = .01f;
    values[3] = .09f;
    values[14] = .07f;
    values[23] = values[24] = values[26] = values[33] = 1.f;
    values[9] = .08f;
    values[10] = .27f;
    values[27] = values[32] = values[37] = values[38] = values[47] = 1;
    values[30] = .525f;
    values[31] = .55f;
    values[39] = .50385f;
    values[40] = .01f;
    values[41] = 0.f;
    values[46] = patternLength;
    values[52] = .25f;
    values[68] = values[315] = values[326] = 1;
    for (auto v : values)
        out.writeFloat(v);
}

void writeFile(const juce::File& file, bool bank, float patternLength = .615f)
{
    juce::MemoryOutputStream chunk;
    for (int i = 0; i < (bank ? 64 : 1); ++i)
        writeProgram(chunk, patternLength);

    juce::MemoryOutputStream out;
    text(out, "CcnK");
    out.writeIntBigEndian(0);
    text(out, bank ? "FBCh" : "FPCh");
    out.writeIntBigEndian(1);
    text(out, "CaS1");
    out.writeIntBigEndian(1);
    out.writeIntBigEndian(bank ? 64 : 344);
    out.writeRepeatedByte(0, bank ? 128 : 28);
    out.writeIntBigEndian(bank ? static_cast<int>(chunk.getDataSize()) : 0);
    out.write(chunk.getData(), chunk.getDataSize());
    require(file.replaceWithData(out.getData(), out.getDataSize()), "Write a temporary legacy file");
}
}

int main()
{
    const juce::TemporaryFile fxp(".fxp");
    writeFile(fxp.getFile(), false);
    const auto preset = legacy::readPreset(fxp.getFile());
    require(preset.has_value(), "Import an FXP with an omitted payload length");
    require(preset->axes[0] == cutoff && preset->axes[1] == filterMix, "Restore the cutoff and filter mix XY assignments");
    const auto& s = preset->settings;
    require(s.legacyStartup, "New FXP imports retain the reference startup");
    require(preset->name == "Triplet" && s[filterType] == 8 && std::abs(s[output] + 10.06f) < .02f,
            "Convert the legacy filter, preset name and gain");
    require(std::abs(s[cutoff] - 623.9751f) < .001f, "Import the unrounded physical cutoff");
    require(s[panRate] == 0.f && s[flangeRate] == 8.f && s[flangeDelay] == 10.f
            && s[flangeFeedback] == 95.f && s[delayCutoff] == 16000.f,
            "Keep measured knob endpoints through legacy conversion");
    require(s[panShape] == 9.f && s[modShape] == 7.f, "Import inverted LFO shapes without truncation");
    require(std::abs(reference::fromPosition(cutoff, .5f) - 1278.0994f) < .001f
            && reference::fromPosition(delayLeft, 0.f) == 6000.f
            && reference::fromPosition(delayLeft, .5f) == 625.f
            && std::abs(reference::fromPosition(delayLeft, 1.f) - 125.f / 3.f) < .001f
            && std::abs(reference::fromPosition(delayLeft, .2404f) - 1967.7333f) < .001f,
            "Use measured cutoff taper and continuous free echo dial transfer");
    require(reference::fromPosition(output, 0.f) == -220.f
            && std::abs(reference::fromPosition(output, 1.f) - 6.2371f) < .001f,
            "Master dial spans true mute to the measured positive gain");
    require(std::abs(reference::toPosition(delayLeft, reference::freeDelay(.155f), .155f) - .155f) < .0001f,
            "Overlapping free echo segments retain their dial position");
    require(s[length] == 4 && s[lengthFeel] == 1 && s[delayLeftDivision] == 4
            && s[delayRightDivision] == 4 && s[delayFeel] == 1 && s[delayRightFeel] == 2,
            "Preserve triplet lengths and independent echo timing");
    require(s.importedDelays[0].position == .525f && s.importedDelays[0].matches(s[delayLeft])
            && s.importedDelays[1].position == .55f && s.importedDelays[1].matches(s[delayRight]),
            "Keep both source dials alongside the host delay values even when Sync is enabled");
    const auto echoFrame = [](double rate, float position)
    {
        return static_cast<int>(rate / reference::freeDelayHz(position));
    };
    require(echoFrame(48000, 0.f) == 287999 && echoFrame(48000, .5f) == 29999
            && echoFrame(48000, .52375f) == 24015 && echoFrame(48000, 1.f) == 2000
            && echoFrame(32000, .37f) == 35679 && echoFrame(96000, .895f) == 8795,
            "The original free delay rate rounds on both sides of whole-sample boundaries");
    require(s[filterModOn] == 0 && s[modSource] == 1, "Preserve the source while legacy filter modulation is disabled");
    require(s.patterns[0].levels[0] == .25f && s.patterns[0].ties[0]
            && s.patterns[0].routes[filter] && s.patterns[3].routes[pan], "Restore levels, ties and routes");
    writeFile(fxp.getFile(), false, .5f);
    const auto boundary = legacy::readPreset(fxp.getFile());
    require(boundary && boundary->settings[length] == 5.f && boundary->settings[lengthFeel] == 1.f,
            "The midpoint belongs to the four-bar triplet division");

    const juce::TemporaryFile fxb(".fxb");
    writeFile(fxb.getFile(), true);
    const auto programs = legacy::readBank(fxb.getFile());
    require(programs.size() == 64 && programs.back().settings.legacyStartup,
            "Import all 64 bank slots with the reference startup");
    require(!legacy::readPreset(fxb.getFile()).has_value(), "Reject the wrong container type");

    const juce::TemporaryFile csp(".csp");
    juce::MemoryOutputStream steps;
    steps.writeInt(1);
    steps.writeInt(16);
    for (int i = 0; i < 32; ++i) steps.writeFloat(i == 0 ? .25f : i == 16 ? 1.f : 0.f);
    require(csp.getFile().replaceWithData(steps.getData(), steps.getDataSize()), "Write a temporary pattern");
    const auto pattern = legacy::readPattern(csp.getFile());
    require(pattern && pattern->levels[0] == .25f && pattern->ties[0], "Import a CSP pattern");
    require(csp.getFile().replaceWithData(steps.getData(), steps.getDataSize() - 1)
            && !legacy::readPattern(csp.getFile()), "Reject a truncated CSP");
    return 0;
}
