// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <array>
#include <complex>
#include <vector>

namespace apflex
{
// Streaming convolution with a direct head and progressively larger FFT blocks.
// The leading delay in each partition allows its FFT to finish before the first output sample is due.
class MeasuredReverb
{
public:
    static double maximumTailSeconds();
    void prepare(double sampleRate);
    void reset();
    void configure(float size);
    std::array<float, 2> tick(float left, float right);

private:
    using Complex = std::complex<float>;
    using Stereo = std::array<float, 2>;
    static constexpr int sizeCount = 24;
    static constexpr int responseCount = sizeCount * 2;
    static constexpr int headSize = 256;

    struct Partition
    {
        void prepare(int blockSize, const std::array<std::vector<Stereo>, responseCount>& responses);
        void reset();
        Stereo tick(float input, int response, float blend);
        void transform(std::vector<Complex>& data, bool inverse) const;
        void render(int response, float blend);
        void accumulatePast(int response, float blend);

        int block = 0, parts = 0, position = 0, historyPosition = 0, outputPosition = 0;
        std::vector<int> permutation;
        std::vector<Complex> roots, input, spectrum, history;
        std::array<std::array<std::vector<Complex>, 2>, responseCount> kernels;
        std::array<int, responseCount> interpolationParts {};
        std::array<std::vector<float>, 2> output;
        std::array<std::vector<Complex>, 2> pending;
        int frameResponse = 0;
        float frameBlend = 0;
    };

    std::array<std::array<Stereo, headSize>, responseCount> head {};
    std::array<float, headSize> inputHistory {};
    std::vector<Partition> partitions;
    int headPosition = 0, currentResponse = 0;
    float responseBlend = 0;
    std::array<float, sizeCount> responsePositions {};
    int activeSamples = 0, silenceSamples = 0, tailSamples = 0;
    bool activeHead = false, sustained = false;
};
}
