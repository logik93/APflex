// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Parameters.h"
#include "MeasuredReverb.h"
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
    void prepare(double sampleRate);
    void reset();
    void beginBlock(const Settings&, Transport);
    void trigger(int midiNote);
    void process(float& left, float& right);
    Playheads getPlayheads() const { return playheads; }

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

    struct Filter
    {
        float s1 = 0, s2 = 0;
        float process(float input, float coefficient, float damping, int type);
    };

    struct Route
    {
        std::array<int, patternCount> patterns {};
        int count = 0;
        int triggered = -1;
        double origin = 0.0;
    };

    float sequence(Destination, double position);
    double lfoPhase(double& freePhase, Param sync, Param division, Param feel, double frequency);
    void updateControl();
    float cutoffFrequency() const;
    float processFilter(float input, int channel, int type);
    void processReverb(float& left, float& right);

    double rate = 48000.0, beat = 0.0, beatIncrement = 0.0;
    double beatsPerPattern = 4.0, bpm = 120.0;
    double flangePhaseIncrement = 0.0, panEdgeLead = 0.0;
    double panPhase = 0.0, modPhase = 0.0, flangePhase = 0.0, ringPhase = 0.0;
    bool wasPositioned = false;
    Settings settings = defaults();
    Playheads playheads;
    std::array<Route, destinationCount> routes;
    DelayLine flange;
    std::array<DelayLine, 2> delay, comb;
    MeasuredReverb room;
    float configuredRoomSize = -1.f;
    std::array<Filter, 2> filters, secondaryFilters, echoLowFilters, echoHighFilters, exciterFilters;
    std::array<float, 2> combDC {}, echoOffset {};
    float gateGain = 1, panPosition = 0, panBlend = 0, modValue = 0, active = 1;
    float mix = 1, gain = 1, targetGain = 1;
    bool initialiseMaster = true, initialiseRing = true;
    float bitRedSteps = 1.f, driveGain = 1.f, driveSlope = 1.f, driveKnee = 1.f;
    float filterCoefficient = 0, damping = 1, peakDamping = 1, bandDamping = 1;
    float cutoffControlDistance = 1, legacyBandGain = 0;
    float peakBoost = 0, notchDamping = 1;
    float exciterCoefficient = 0, exciterDamping = 1, exciterEnvelope = 0;
    float exciterAttack = 0, exciterRelease = 0;
    float fatPeakDamping = 1, fatPeakBoost = 0, fatBandDamping = 1;
    float combDCCoefficient = 0, echoLowPass = 0, echoHighPass = 0, echoDamping = 1;
    float combOffset = 0, previousCombOffset = 0, targetCombOffset = 0;
    int combFadeSamples = 1, combFadeRemaining = 0;
    float targetEcho[2] {};
    float flangeWet = 0.f, flangeLoop = 0.f, flangeBase = 0.f, flangeSweep = 0.f;
    float flangeTargetBase = 0.f, flangeTargetSweep = 0.f;
    float coefficient = 0, gateCoefficient = 0, modCoefficient = 0, ringModCoefficient = 0, panSlew = 0;
    int controlCountdown = 0;
};
}
