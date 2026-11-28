// SPDX-License-Identifier: AGPL-3.0-only
#include "LegacyPreset.h"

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
    const auto index = std::min(count - 1, static_cast<int>(unit(value) * static_cast<float>(count)));
    constexpr std::array<int, 3> feels {2, 0, 1};
    settings.values[division] = static_cast<float>(longest - index / 3);
    settings.values[feel] = static_cast<float>(feels[index % 3] + (feel == delayRightFeel ? 1 : 0));
}

float frequency(float value)
{
    constexpr std::array<int, 201> hertz {
        80, 88, 97, 106, 114, 123, 132, 141, 150, 159, 168, 177, 186, 196,
        205, 214, 224, 233, 243, 252, 262, 271, 281, 291, 300, 310, 320, 330,
        340, 350, 360, 371, 381, 391, 402, 412, 423, 433, 444, 454, 465, 476,
        487, 498, 509, 520, 531, 543, 554, 565, 577, 588, 600, 612, 623, 635,
        647, 659, 671, 684, 696, 708, 721, 733, 746, 759, 772, 785, 798, 811,
        824, 837, 851, 864, 878, 892, 906, 920, 934, 948, 962, 977, 992, 1006,
        1021, 1036, 1051, 1066, 1082, 1097, 1113, 1129, 1145, 1161, 1177, 1193, 1210, 1227,
        1243, 1260, 1278, 1295, 1313, 1330, 1348, 1366, 1385, 1403, 1422, 1441, 1460, 1479,
        1499, 1518, 1538, 1559, 1579, 1600, 1621, 1642, 1663, 1685, 1707, 1729, 1752, 1775,
        1798, 1822, 1845, 1870, 1894, 1919, 1944, 1970, 1996, 2022, 2049, 2076, 2104, 2132,
        2161, 2190, 2219, 2249, 2280, 2311, 2343, 2375, 2408, 2441, 2476, 2511, 2546, 2583,
        2620, 2658, 2697, 2736, 2777, 2819, 2861, 2905, 2950, 2996, 3044, 3092, 3142, 3194,
        3247, 3302, 3359, 3417, 3478, 3541, 3606, 3674, 3744, 3818, 3895, 3975, 4059, 4148,
        4242, 4340, 4445, 4557, 4676, 4804, 4942, 5093, 5258, 5440, 5643, 5874, 6141, 6456,
        6841, 7339, 8039, 9238, 16000
    };
    const auto at = 200.f * unit(value);
    const auto left = std::min(199, static_cast<int>(at));
    return static_cast<float>(hertz[left]) + (at - static_cast<float>(left))
        * static_cast<float>(hertz[left + 1] - hertz[left]);
}

float freeDelay(float value)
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
    const auto at = 200.f * unit(value);
    const auto left = std::min(199, static_cast<int>(at));
    return static_cast<float>(milliseconds[left]) + (at - static_cast<float>(left))
        * static_cast<float>(milliseconds[left + 1] - milliseconds[left]);
}

Settings convert(const Values& v)
{
    auto result = defaults();
    auto& p = result.values;
    p[bypass] = v[37] < .5f;
    p[masterMix] = unit(v[38]) * 100.f;
    p[output] = 54.74f * std::log10(std::max(.0001f, 1.3f * unit(v[39])));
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
    p[panShape] = static_cast<float>(std::min(6, choice(v[3])));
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
    p[modShape] = static_cast<float>(std::min(6, choice(v[14])));
    p[modDepth] = unit(v[15]) * 100.f;
    p[modSync] = v[17] >= .5f;
    p[modRate] = 8.f * unit(v[16]);
    setClock(result, modDivision, modFeel, v[16], 11, 11);
    p[flangeOn] = v[21] >= .5f;
    p[flangeMix] = unit(v[22]) * 100.f;
    p[flangeDelay] = .1f + 9.9f * unit(v[23]);
    p[flangeRate] = 8.f * unit(v[24]);
    p[flangeDepth] = unit(v[25]) * 100.f;
    p[flangeFeedback] = unit(v[26]) * 100.f;
    p[delayOn] = v[27] >= .5f;
    p[delayMix] = unit(v[28]) * 100.f;
    p[delayFeedback] = unit(v[29]) * 100.f;
    p[delaySync] = v[32] >= .5f;
    p[delayLeft] = freeDelay(v[30]);
    p[delayRight] = freeDelay(v[31]);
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
    return Program {convert(values), std::move(*name)};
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
