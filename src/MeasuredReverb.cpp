// SPDX-License-Identifier: AGPL-3.0-only
#include "MeasuredReverb.h"
#include "APflexResponses.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

namespace apflex
{
namespace
{
constexpr int lastPartition = 8192;
constexpr double tau = 6.283185307179586;

float readFloat(const char* bytes)
{
    const auto bits = static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[0]))
        | static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[1])) << 8
        | static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[2])) << 16
        | static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[3])) << 24;
    float result;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

float readSample(const char* data, float scale)
{
    const int bits = static_cast<unsigned char>(data[0]) | (static_cast<int>(static_cast<unsigned char>(data[1])) << 8);
    return static_cast<float>(bits >= 32768 ? bits - 65536 : bits) * scale;
}

std::uint32_t readInt(const char* bytes)
{
    std::uint32_t result = 0;
    for (int i = 0; i < 4; ++i)
        result |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i])) << (8 * i);
    return result;
}
}

void MeasuredReverb::Partition::transform(std::vector<Complex>& data, bool inverse) const
{
    const int count = block * 2;
    for (int i = 0; i < count; ++i)
        if (i < permutation[i])
            std::swap(data[i], data[permutation[i]]);
    for (int length = 2; length <= count; length *= 2)
    {
        const int half = length / 2, step = count / length;
        for (int start = 0; start < count; start += length)
            for (int i = 0; i < half; ++i)
            {
                const auto root = inverse ? std::conj(roots[i * step]) : roots[i * step];
                const auto odd = data[start + i + half] * root;
                const auto even = data[start + i];
                data[start + i] = even + odd;
                data[start + i + half] = even - odd;
            }
    }
    if (inverse)
        for (auto& value : data)
            value /= static_cast<float>(count);
}

void MeasuredReverb::Partition::prepare(int blockSize, const std::array<std::vector<Stereo>, responseCount>& responses)
{
    block = blockSize;
    std::size_t longest = 0;
    for (const auto& response : responses)
        longest = std::max(longest, response.size());
    const auto end = block < lastPartition ? std::min(longest, static_cast<std::size_t>(block * 2)) : longest;
    parts = static_cast<int>((end - static_cast<std::size_t>(block) + block - 1) / block);
    const int count = block * 2;
    roots.resize(block);
    permutation.resize(count);
    int bits = 0;
    for (int size = count; size > 1; size /= 2) ++bits;
    for (int i = 0; i < count; ++i)
    {
        int value = i, reverse = 0;
        for (int bit = 0; bit < bits; ++bit)
        {
            reverse = (reverse << 1) | (value & 1);
            value >>= 1;
        }
        permutation[i] = reverse;
    }
    for (int i = 0; i < block; ++i)
        roots[i] = std::polar(1.f, static_cast<float>(-tau * i / count));
    input.assign(count, {});
    spectrum.resize(count);
    history.assign(static_cast<std::size_t>(parts * (block + 1)), {});
    for (auto& channel : output) channel.assign(count, 0.f);
    for (auto& channel : pending) channel.assign(block + 1, {});
    // Both neighbors of an interpolated pair need the same accessible bin range.
    std::array<int, responseCount> used {};
    for (int r = 0; r < responseCount; ++r)
    {
        const auto frames = static_cast<int>(responses[r].size());
        used[r] = std::clamp((frames - 1) / block, 1, parts);
    }
    for (int r = 0; r < responseCount; ++r)
        interpolationParts[r] = r % sizeCount == sizeCount - 1 ? used[r] : std::max(used[r], used[r + 1]);
    for (int response = 0; response < responseCount; ++response)
        for (int channel = 0; channel < 2; ++channel)
        {
            auto& target = kernels[response][channel];
            const int previousPair = response % sizeCount == 0 ? response : response - 1;
            const int capacity = std::max(interpolationParts[response], interpolationParts[previousPair]);
            target.assign(static_cast<std::size_t>(capacity * (block + 1)), {});
            for (int part = 0; part < used[response]; ++part)
            {
                std::fill(spectrum.begin(), spectrum.end(), Complex{});
                for (int i = 0; i < block; ++i)
                {
                    const auto at = static_cast<std::size_t>(block + part * block + i);
                    if (at < responses[response].size()) spectrum[i] = responses[response][at][channel];
                }
                transform(spectrum, false);
                std::copy_n(spectrum.begin(), block + 1, target.begin() + part * (block + 1));
            }
        }
    reset();
}

void MeasuredReverb::Partition::reset()
{
    position = historyPosition = outputPosition = 0;
    std::fill(input.begin(), input.end(), Complex{});
    std::fill(history.begin(), history.end(), Complex{});
    for (auto& channel : output) std::fill(channel.begin(), channel.end(), 0.f);
    for (auto& channel : pending) std::fill(channel.begin(), channel.end(), Complex{});
}

void MeasuredReverb::Partition::render(int response, float blend)
{
    const int count = block * 2;
    transform(input, false);
    std::copy_n(input.begin(), block + 1, history.begin() + historyPosition * (block + 1));
    for (int channel = 0; channel < 2; ++channel)
    {
        const auto& first = kernels[response][channel];
        const auto& second = kernels[response + 1][channel];
        for (int i = 0; i <= block; ++i)
        {
            const auto kernel = first[i] + blend * (second[i] - first[i]);
            const auto value = pending[channel][i] + input[i] * kernel;
            spectrum[i] = value;
            if (i > 0 && i < block) spectrum[count - i] = std::conj(value);
        }
        spectrum[0].imag(0.f);
        spectrum[block].imag(0.f);
        transform(spectrum, true);
        for (int i = 0; i < count - 1; ++i)
            output[channel][(outputPosition + i) % count] += spectrum[i].real();
    }
    std::fill(input.begin(), input.end(), Complex{});
    historyPosition = (historyPosition + 1) % parts;
}

void MeasuredReverb::Partition::accumulatePast(int response, float blend)
{
    const int count = block + 1;
    const int bins = position == block - 1 ? 2 : 1;
    for (int channel = 0; channel < 2; ++channel)
    {
        const auto& first = kernels[response][channel];
        const auto& second = kernels[response + 1][channel];
        Complex sums[2] {};
        int past = historyPosition == 0 ? parts - 1 : historyPosition - 1;
        for (int part = 1; part < interpolationParts[response]; ++part)
        {
            const int offset = part * count + position;
            const int inputOffset = past * count + position;
            for (int i = 0; i < bins; ++i)
            {
                const auto kernel = first[offset + i] + blend * (second[offset + i] - first[offset + i]);
                sums[i] += history[inputOffset + i] * kernel;
            }
            if (--past < 0) past = parts - 1;
        }
        for (int i = 0; i < bins; ++i) pending[channel][position + i] = sums[i];
    }
}

MeasuredReverb::Stereo MeasuredReverb::Partition::tick(float value, int response, float blend)
{
    if (position == 0)
    {
        frameResponse = response;
        frameBlend = blend;
    }
    // Spread the long-tail frequency products across the incoming audio samples.
    // Only the current input FFT and the first kernel partition remain at the block boundary.
    accumulatePast(frameResponse, frameBlend);
    Stereo result {output[0][outputPosition], output[1][outputPosition]};
    output[0][outputPosition] = output[1][outputPosition] = 0.f;
    outputPosition = (outputPosition + 1) % (block * 2);
    input[position] = value;
    if (++position == block)
    {
        // The phrase may have qualified as sustained while this block filled.
        // Promote only the new input. Older products already used the bank
        // selected at frame start, and Size must stay fixed across all bins.
        const bool becameSustained = frameResponse < sizeCount && response >= sizeCount;
        render(becameSustained ? frameResponse + sizeCount : frameResponse, frameBlend);
        position = 0;
    }
    return result;
}

double MeasuredReverb::maximumTailSeconds()
{
    static const double seconds = []
    {
        std::uint32_t longest = 0;
        for (const auto* data : {APflexResponses::ImpulseTails_bin, APflexResponses::DrivenTails_bin})
            for (int i = 0; i < sizeCount; ++i)
            {
                const auto start = readInt(data + 12 + i * 8);
                const auto frames = readInt(data + 16 + i * 8);
                longest = std::max(longest, start + frames);
            }
        return std::max(3.2, longest / 48000.);
    }();
    return seconds;
}

void MeasuredReverb::prepare(double sampleRate)
{
    std::array<std::vector<Stereo>, responseCount> responses;
    for (int bank = 0; bank < 2; ++bank)
    {
        const char* data = bank == 0 ? APflexResponses::RoomResponses_bin : APflexResponses::DrivenRooms_bin;
        const char* tails = bank == 0 ? APflexResponses::ImpulseTails_bin : APflexResponses::DrivenTails_bin;
        const char* tailValues = tails + 12 + sizeCount * 8;
        const auto increment = static_cast<double>(readInt(data + 4)) / sampleRate;
        const char* values = data + 12 + sizeCount * 8;
        for (int r = 0; r < sizeCount; ++r)
        {
            responsePositions[r] = readFloat(data + 12 + sizeCount * 4 + r * 4);
            const auto length = readInt(data + 12 + r * 4);
            std::vector<Stereo> source(length);
            float scale = 1.f;
            for (std::uint32_t i = 0; i < length; ++i)
            {
                if (bank == 1 && i % 256 == 0)
                {
                    scale = readFloat(values);
                    values += 4;
                }
                for (auto& coefficient : source[i])
                {
                    if (bank == 0)
                    {
                        coefficient = readFloat(values);
                        values += 4;
                    }
                    else
                    {
                        coefficient = readSample(values, scale);
                        values += 2;
                    }
                }
            }
            const auto start = readInt(tails + 12 + r * 8);
            const auto frames = readInt(tails + 16 + r * 8);
            if (frames > 0)
            {
                source.resize(start + frames);
                for (std::uint32_t i = 0; i < frames; ++i)
                {
                    if (i % 256 == 0)
                    {
                        scale = readFloat(tailValues);
                        tailValues += 4;
                    }
                    for (auto& coefficient : source[start + i])
                    {
                        coefficient = readSample(tailValues, scale);
                        tailValues += 2;
                    }
                }
            }
            auto& response = responses[bank * sizeCount + r];
            if (increment == 1.0)
                response = std::move(source);
            else
            {
                response.resize(static_cast<std::size_t>(std::ceil(source.size() / increment)));
                for (std::size_t i = 0; i < response.size(); ++i)
                {
                    const auto at = std::min(static_cast<double>(source.size() - 1), i * increment);
                    const auto first = static_cast<std::uint32_t>(at);
                    const auto second = std::min(first + 1, static_cast<std::uint32_t>(source.size() - 1));
                    const auto blend = static_cast<float>(at - first);
                    for (int c = 0; c < 2; ++c)
                        response[i][c] = static_cast<float>(increment) * (source[first][c]
                            + blend * (source[second][c] - source[first][c]));
                }
            }
        }
    }
    tailSamples = static_cast<int>(std::ceil(sampleRate * maximumTailSeconds()));
    activeHead = false;
    head = {};
    for (int r = 0; r < responseCount; ++r)
        for (std::size_t i = 0; i < std::min<std::size_t>(headSize, responses[r].size()); ++i)
        {
            head[r][i] = responses[r][i];
            activeHead = activeHead || head[r][i][0] != 0.f || head[r][i][1] != 0.f;
        }
    partitions.clear();
    partitions.reserve(6);
    for (int size : {256, 512, 1024, 2048, 4096, lastPartition})
    {
        bool nonzero = false;
        for (const auto& response : responses)
        {
            const auto end = size < lastPartition ? std::min(response.size(), static_cast<std::size_t>(size * 2)) : response.size();
            for (std::size_t i = size; i < end; ++i)
                nonzero = nonzero || response[i][0] != 0.f || response[i][1] != 0.f;
        }
        if (nonzero)
        {
            partitions.emplace_back();
            partitions.back().prepare(size, responses);
        }
    }
    reset();
}

void MeasuredReverb::reset()
{
    inputHistory.fill(0.f);
    headPosition = activeSamples = silenceSamples = 0;
    sustained = false;
    for (auto& partition : partitions) partition.reset();
}

void MeasuredReverb::configure(float size)
{
    const auto position = std::clamp(size, 0.f, 1.f);
    const auto upper = std::upper_bound(responsePositions.begin(), responsePositions.end(), position);
    currentResponse = std::clamp(static_cast<int>(upper - responsePositions.begin()) - 1, 0, sizeCount - 2);
    responseBlend = (position - responsePositions[currentResponse])
        / (responsePositions[currentResponse + 1] - responsePositions[currentResponse]);
}

std::array<float, 2> MeasuredReverb::tick(float left, float right)
{
    Stereo result {};
    const auto input = left + right;
    // Latch the driven response for a phrase, including its entire decay.
    if (std::abs(input) > 1.e-8f)
    {
        silenceSamples = 0;
        if (!sustained && ++activeSamples >= 8) sustained = true;
    }
    else
    {
        if (silenceSamples < tailSamples) ++silenceSamples;
        if (silenceSamples >= 2) activeSamples = 0;
        if (silenceSamples >= tailSamples) sustained = false;
    }
    const int response = currentResponse + (sustained ? sizeCount : 0);
    if (activeHead)
    {
        inputHistory[headPosition] = input;
        for (int tap = 0; tap < headSize; ++tap)
        {
            const auto past = inputHistory[(headPosition + headSize - tap) % headSize];
            for (int c = 0; c < 2; ++c)
                result[c] += past * (head[response][tap][c]
                    + responseBlend * (head[response + 1][tap][c] - head[response][tap][c]));
        }
        headPosition = (headPosition + 1) % headSize;
    }
    for (auto& partition : partitions)
    {
        const auto wet = partition.tick(input, response, responseBlend);
        result[0] += wet[0];
        result[1] += wet[1];
    }
    return result;
}
}
