// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Parameters.h"
#include "MeasuredReverb.h"
#include <cstdint>
#include <vector>

namespace apflex
{
struct Transport
{
    double bpm = 120.0;
    double beatsPerBar = 4.0;
    double beat = 0.0;
    bool hasPosition = false;
    bool playing = false;
};

struct Playheads
{
    std::array<int, destinationCount> patterns {};
    std::array<int, destinationCount> steps {};
};

class Engine
{
public:
    explicit Engine(std::uint32_t randomSeed = 1) : initialRandomSeed(randomSeed) {}
    void prepare(double sampleRate);
    void reset();
    void beginBlock(const Settings&, Transport);
    void trigger(int midiNote);
    void process(float& left, float& right);
    Playheads getPlayheads() const;

private:
    struct DelayLine
    {
        void prepare(std::size_t size);
        void clear();
        float read(float offset) const;
        void push(float value);
        std::vector<float> data;
        std::size_t head = 0, written = 0;
    };

    struct EchoLine
    {
        void prepare(std::size_t capacity);
        void clear();
        void setLength(std::size_t samples);
        float read() const;
        void push(float value);
        std::vector<float> data;
        std::size_t head = 0, written = 0, length = 1;
    };

    struct HqCoefficients
    {
        float pole = 0.f, damping = 0.f, bandGain = 0.f;
    };

    struct Filter
    {
        struct Outputs { float low, band; };
        Outputs advance(float input, float coefficient, float damping, float stateLimit = 0.f);
        float s1 = 0, s2 = 0, inputPeak = 0;
        float process(float input, float coefficient, float damping, int type);
        float processK20LowOrHighPass(float input, float pole, float feedback, float limit, float release, bool lowPass);
        float processSvfHq(float input, int type, float fraction,
                           const HqCoefficients& start, const HqCoefficients& target);
    };

    struct Biquad
    {
        struct Coefficients
        {
            double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        };
        static Coefficients coefficients(double g, double damping, int response);
        float process(float input, const Coefficients&);
        double processUnitLowPass(double input, const Coefficients&);
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };

    struct Ladder
    {
        double processFourthOrder(float input, double coefficient, double feedback, bool bandPass,
                                  double drive, double stageDamping, double outputDamping = 0.0);
        double processBandPass4Mg(float input, double pole, float resonancePercent);
        double processResonantXp(float input, double pole, double resonance, bool bandPass, double lowCutoff);
        double processLowPass4Xp(float input, double pole, float resonancePercent);
        double processHighPass2Xp(float input, double pole, float resonancePercent);
        double processHighPass4(float input, double coefficient, double feedback, double drive, bool xp);
        double processBandPass4Xp(float input, double pole, float resonancePercent, float envelopeCoefficient);
        double processTwoPole(float input, double coefficient, double feedback, double drive, bool highPass);
        float processBandPass2(float input, double coefficient, double feedback, double drive, bool xp);
        std::array<double, 4> advance(double input, double coefficient, double feedback,
                                      double drive = 0.0, double stageDamping = 0.0, double outputDamping = 0.0);
        std::array<double, 4> states {};
        float previousInput = 0.f;
        float inputLevel = 0.f;
        double bandPassLevel = 0.0;
        double bandOutputLevel = 0.0;
        double previousBandOutput = 0.0;
        double bandSlopeLevel = 0.0;
        double bandAllpassState = 0.0;
    };

    struct LfoRamp
    {
        void retarget(float target, double sampleRate);
        float value(float fraction) const;
        float start = 0.f, end = 0.f;
        bool ready = false;
    };

    struct CutoffSlew
    {
        void snap(float value);
        void retarget(float value, int duration);
        float advance();

        float target = -1.f;
        float start = 1.f, end = 1.f, increment = 0.f;
        int remaining = 0, frame = stepControlFrames;
    };

    struct RingCarrier
    {
        float process(double cutoffDistance, float modulation, float targetModulation, double sampleRate);
        int controlFrame = 0, startupFrame = 0;
        double phase = 0.0, increment = 0.0;
    };

    struct Route
    {
        std::array<int, patternCount> patterns {};
        int count = 0;
        int triggered = -1;
        double origin = 0.0;
    };

    struct RandomLfo
    {
        double phase = 0.0;
        float previous = 0.f, next = 0.f, value = 0.f;
        int syncIndex = -1;
    };

    static constexpr int stepControlFrames = 64;
    static constexpr int filterControlFrames = 16;
    static constexpr int shortFilterControlFrames = 8;
    double sequencePosition(Destination, double atBeat) const;
    float sequence(Destination, double position, Playheads* = nullptr) const;
    void updateStepControl();
    double lfoPhase(double& freePhase, Param sync, Param division, Param feel, double frequency);
    void seekRandomLfo(RandomLfo&, LfoRamp&, Param shape, Param sync, Param division, Param feel);
    void updateRandomLfo(RandomLfo&, int shape, double phase, Param sync, Param division,
                         Param feel, double frequency, float polarity);
    void updateControl();
    void retargetHqFilter(HqCoefficients target);
    float rawCutoffFrequency() const;
    float cutoffFrequency() const;
    float processFilter(float input, int channel, int type);
    void processReverb(float& left, float& right);

    double rate = 48000.0, beat = 0.0, beatIncrement = 0.0;
    float bandPassEnvelopeCoefficient = 0.f;
    double beatsPerPattern = 4.0, bpm = 120.0;
    double panPhase = 0.0, modPhase = 0.0;
    float flangePhase = 0.f, flangePhaseIncrement = 0.f;
    bool wasPositioned = false;
    const std::uint32_t initialRandomSeed;
    std::uint32_t randomState = 0;
    RandomLfo panRandom, filterRandom;
    Settings settings = defaults();
    std::array<Route, destinationCount> routes;
    std::array<float, destinationCount> stepStart {}, stepEnd {};
    int stepControlFrame = 0;
    bool stepControlDirty = true;
    DelayLine flange;
    std::array<DelayLine, 2> comb;
    std::array<EchoLine, 2> delay;
    MeasuredReverb room;
    float configuredRoomSize = -1.f;
    std::array<Filter, 2> filters, echoLowFilters, echoHighFilters, exciterFilters;
    std::array<Biquad, 2> primaryBiquads, secondaryBiquads;
    std::array<Ladder, 2> ladders;
    RingCarrier ringCarrier;
    LfoRamp filterRamp, panRamp;
    CutoffSlew cutoffSlew;
    Biquad::Coefficients primaryCoefficients, secondaryCoefficients;
    HqCoefficients hqStart, hqTarget;
    std::array<float, 2> combDC {};
    float gateMix = 0, panPosition = 0, panBlend = 0, modValue = 0, active = 1;
    float mix = 1, gain = 1, targetGain = 1;
    bool initialiseMaster = true;
    int startupFrame = stepControlFrames;
    float bitRedSteps = 1.f, driveGain = 1.f, driveKnee = 1.f, mechSlope = 1.f;
    float filterCoefficient = 0, damping = 1, bandDamping = 1;
    float cutoffControlDistance = 1;
    float exciterCoefficient = 0, exciterDamping = 1, exciterEnvelope = 0;
    float exciterAttack = 0, exciterRelease = 0;
    float combEnvelope = 0.f, combGain = 1.f, combGainStep = 0.f;
    float combMinusDC = 0.f, combAttack = 0.f, combRelease = 0.f, combRecovery = 0.f;
    float echoLowPass = 0, echoHighPass = 0, echoDamping = 1;
    float combOffset = 0.f, previousCombOffset = 0.f;
    float combTargetPeriod = 0.f, activeCombPeriod = 0.f;
    int combFadeSamples = 1, combFadeRemaining = 0;
    float flangeWet = 0.f, flangeLoop = 0.f, flangeBase = 0.f, flangeSweep = 0.f;
    float flangeTargetBase = 0.f, flangeTargetSweep = 0.f;
    float coefficient = 0, modCoefficient = 0, peakRelease = 0;
    int controlCountdown = 0;
};
}
