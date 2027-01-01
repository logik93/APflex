// SPDX-License-Identifier: AGPL-3.0-only
#include "LegacyPreset.h"
#include "ReferenceControls.h"
#include "XYTargets.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace apflex::legacy
{
namespace
{
constexpr std::size_t valueCount = 344;
constexpr std::size_t bankPrograms = 64;
using Values = std::array<float, valueCount>;

class Reader
{
public:
    explicit Reader(const juce::MemoryBlock& block)
        : data(static_cast<const char*>(block.getData())), size(block.getSize()) {}

    std::size_t remaining() const { return size - position; }

    bool skip(std::size_t bytes)
    {
        if (bytes > remaining()) return false;
        position += bytes;
        return true;
    }

    bool match(std::string_view token)
    {
        return token.size() <= remaining() && std::memcmp(data + position, token.data(), token.size()) == 0
            && skip(token.size());
    }

    std::optional<std::uint32_t> number(bool bigEndian = false)
    {
        if (remaining() < 4) return {};
        const auto* start = data + position;
        position += 4;
        return bigEndian ? juce::ByteOrder::bigEndianInt(start) : juce::ByteOrder::littleEndianInt(start);
    }

    bool floatValues(float* out, std::size_t count)
    {
        if (remaining() / 4 < count) return false;
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto bits = *number();
            std::memcpy(&out[i], &bits, sizeof(bits));
            if (!std::isfinite(out[i])) return false;
        }
        return true;
    }

    std::optional<juce::String> name()
    {
        if (remaining() == 0) return {};
        const auto* start = data + position;
        const auto* end = static_cast<const char*>(std::memchr(start, 0, std::min<std::size_t>(remaining(), 256)));
        if (end == nullptr) return {};
        const auto length = static_cast<std::size_t>(end - start);
        position += length + 1;
        return juce::String::createStringFromData(start, static_cast<int>(length)).trim();
    }

private:
    const char* data;
    std::size_t size, position = 0;
};

juce::MemoryBlock readFile(const juce::File& file)
{
    juce::MemoryBlock bytes;
    const auto size = file.getSize();
    if (size > 0 && size <= 1024 * 1024 && file.loadFileAsData(bytes))
        return bytes;
    return {};
}

bool readHeader(Reader& reader, bool bank)
{
    if (!reader.match("CcnK") || !reader.skip(4) || !reader.match(bank ? "FBCh" : "FPCh")
        || reader.number(true) != 1u || !reader.match("CaS1") || reader.number(true) != 1u
        || reader.number(true) != (bank ? bankPrograms : valueCount) || !reader.skip(bank ? 128 : 28))
        return false;
    const auto length = reader.number(true);
    return length && ((bank && *length > 0 && *length <= reader.remaining())
        || (!bank && (*length == reader.remaining() || *length == 0)));
}

float unit(float value) { return std::clamp(value, 0.f, 1.f); }
int choice(float value) { return static_cast<int>(std::round(100.f * unit(value))); }

void setClock(Settings& settings, Param division, Param feel, float value, int longest, int divisions)
{
    const auto count = divisions * 3;
    const auto index = std::max(0, static_cast<int>(std::ceil(unit(value) * static_cast<float>(count))) - 1);
    constexpr std::array<int, 3> feels {2, 0, 1};
    settings.values[division] = static_cast<float>(longest - index / 3);
    settings.values[feel] = static_cast<float>(feels[index % 3] + (feel == delayRightFeel ? 1 : 0));
}

float frequency(float value)
{
    return 80.f - 3980.f * std::log10(std::max(.0001f, 1.f - unit(value)));
}


Settings convert(const Values& v)
{
    auto result = defaults();
    result.legacyStartup = true;
    auto& p = result.values;
    p[bypass] = v[37] < .5f;
    p[masterMix] = unit(v[38]) * 100.f;
    p[output] = reference::fromPosition(output, unit(v[39]));
    p[gateOn] = v[0] >= .5f;
    p[attack] = unit(v[42]) * 100.f;
    p[sustain] = unit(v[43]) * 100.f;
    p[decay] = unit(v[44]) * 100.f;
    p[swing] = unit(v[45]) * 100.f;
    setClock(result, length, lengthFeel, v[46], 7, 6);
    p[midiTrigger] = v[48] >= .5f;
    p[colorOn] = v[18] >= .5f;
    p[excite] = unit(v[19]) * 100.f;
    p[saturation] = unit(v[20]) * 100.f;
    p[panOn] = v[1] >= .5f;
    p[panSource] = choice(v[2]) != 0;
    p[panDepth] = unit(v[4]) * 100.f;
    p[panShape] = static_cast<float>(std::min(9, choice(v[3])));
    p[panSync] = v[6] >= .5f;
    p[panRate] = 8.f * unit(v[5]);
    setClock(result, panDivision, panFeel, v[5], 11, 11);
    p[filterOn] = v[7] >= .5f;
    p[filterType] = static_cast<float>(std::min(33, choice(v[9])));
    p[cutoff] = frequency(v[10]);
    p[resonance] = unit(v[11]) * 100.f;
    p[filterMix] = unit(v[8]) * 100.f;
    p[filterModOn] = v[12] >= .5f;
    p[modSource] = choice(v[13]) != 0 ? 2.f : 1.f;
    p[modShape] = static_cast<float>(std::min(9, choice(v[14])));
    p[modDepth] = unit(v[15]) * 100.f;
    p[modSync] = v[17] >= .5f;
    p[modRate] = 8.f * unit(v[16]);
    setClock(result, modDivision, modFeel, v[16], 11, 11);
    p[flangeOn] = v[21] >= .5f;
    p[flangeMix] = unit(v[22]) * 100.f;
    p[flangeDelay] = .1f + 9.9f * unit(v[23]);
    p[flangeRate] = 8.f * unit(v[24]);
    p[flangeDepth] = unit(v[25]) * 100.f;
    p[flangeFeedback] = reference::fromPosition(flangeFeedback, unit(v[26]));
    p[delayOn] = v[27] >= .5f;
    p[delayMix] = unit(v[28]) * 100.f;
    p[delayFeedback] = unit(v[29]) * 100.f;
    p[delaySync] = v[32] >= .5f;
    p[delayLeft] = reference::freeDelay(v[30]);
    p[delayRight] = reference::freeDelay(v[31]);
    result.importedDelays[0] = {unit(v[30]), p[delayLeft]};
    result.importedDelays[1] = {unit(v[31]), p[delayRight]};
    setClock(result, delayLeftDivision, delayFeel, v[30], 7, 7);
    setClock(result, delayRightDivision, delayRightFeel, v[31], 7, 7);
    p[delayCutoff] = frequency(v[33]);
    p[reverbOn] = v[34] >= .5f;
    p[reverbMix] = unit(v[35]) * 100.f;
    p[reverbSize] = unit(v[36]) * 100.f;

    for (int i = 0; i < patternCount; ++i)
    {
        auto& pattern = result.patterns[i];
        const auto base = 52 + 33 * i;
        for (int step = 0; step < stepCount; ++step)
        {
            pattern.levels[step] = unit(v[base + step]);
            pattern.ties[step] = v[base + stepCount + step] >= .5f;
        }
        pattern.routes = {v[331 + i] >= .5f, v[323 + i] >= .5f, v[315 + i] >= .5f};
        pattern.velocity = v[47] >= .5f;
    }
    return result;
}

std::optional<Program> readProgram(Reader& reader)
{
    if (reader.number() != 0x3f800000u) return {};
    auto name = reader.name();
    Values values;
    if (!name || reader.number() != valueCount || !reader.floatValues(values.data(), values.size()))
        return {};
    const auto target = [&values](int index)
    {
        const auto selector = choice(values[index]);
        return legacyXYTargets[std::min(selector, static_cast<int>(legacyXYTargets.size()) - 1)].parameter;
    };
    return Program {convert(values), std::move(*name), {target(40), target(41)}};
}
}

std::optional<Program> readPreset(const juce::File& file)
{
    const auto bytes = readFile(file);
    Reader reader(bytes);
    if (!readHeader(reader, false)) return {};
    auto program = readProgram(reader);
    return reader.remaining() == 0 ? program : std::nullopt;
}

std::vector<Program> readBank(const juce::File& file)
{
    const auto bytes = readFile(file);
    Reader reader(bytes);
    if (!readHeader(reader, true)) return {};
    std::vector<Program> programs;
    programs.reserve(bankPrograms);
    for (std::size_t i = 0; i < bankPrograms; ++i)
    {
        auto program = readProgram(reader);
        if (!program) return {};
        programs.push_back(std::move(*program));
    }
    return programs;
}

std::optional<Pattern> readPattern(const juce::File& file)
{
    const auto bytes = readFile(file);
    Reader reader(bytes);
    Pattern pattern;
    std::array<float, stepCount> ties;
    if (reader.number() != 1u || reader.number() != stepCount
        || !reader.floatValues(pattern.levels.data(), pattern.levels.size())
        || !reader.floatValues(ties.data(), ties.size()) || reader.remaining() != 0)
        return {};
    for (int step = 0; step < stepCount; ++step)
    {
        pattern.levels[step] = unit(pattern.levels[step]);
        pattern.ties[step] = ties[step] >= .5f;
    }
    return pattern;
}
}
