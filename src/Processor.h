// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Engine.h"
#include "Presets.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

namespace apflex
{
class Processor final : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    explicit Processor(std::uint32_t randomSeed);
    ~Processor() override;

    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    const juce::String getName() const override { return "APflex"; }
    double getTailLengthSeconds() const override;
    juce::AudioProcessorParameter* getBypassParameter() const override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::RangedAudioParameter& parameter(Param p) const { return *parameters[p].control; }
    juce::String parameterText(Param p) const;
    juce::AudioProcessorValueTreeState& controls() { return state; }
    float get(Param p) const { return parameters[p].read(); }
    void set(Param, float);
    Pattern readPattern(int index) const;
    juce::RangedAudioParameter& stepControl(int pattern, int step) const;
    void setTie(int pattern, int step, bool);
    void setRoute(int pattern, Destination, bool);
    void setVelocity(int pattern, bool);
    void writePattern(int index, const Pattern&);
    void selectFactory(int index);
    void clearPreset();
    void randomize(int selectedPattern);
    static juce::String factoryName(int index);
    juce::String presetName() const;
    juce::String slotName(int index) const;
    int currentSlot() const { return presetSlot.load(); }

    void storeSlot(int index);
    bool saveBank(const juce::File&, int bank);
    bool loadBank(const juce::File&);
    bool importBank(const juce::File&, int bank);
    bool savePreset(const juce::File&);
    bool loadPreset(const juce::File&);
    bool savePattern(const juce::File&, int index) const;
    bool loadPattern(const juce::File&, int index);

    void learn(Param p) { learning.store(static_cast<int>(p)); }
    void cancelLearn() { learning.store(-1); }
    int learningTarget() const { return learning.load(); }
    void clearMidi(Param);
    int midiController(Param) const;
    Param axis(int i) const;
    void setAxis(int i, Param p);
    int editorWidth(int fallback = 684) const
    {
        const auto width = savedEditorWidth.load();
        return width == 0 ? fallback : width;
    }
    void initialiseEditorWidth(int width)
    {
        int unset = 0;
        savedEditorWidth.compare_exchange_strong(unset, width);
    }
    void setEditorWidth(int);
    bool circularKnobs() const { return circular.load(); }
    void setCircularKnobs(bool enabled);
    float peak(int ch) const { return peaks[ch].load(std::memory_order_relaxed); }
    int playingPattern(Destination d) const { return currentPattern[d].load(std::memory_order_relaxed); }
    int playingStep(Destination d) const { return currentStep[d].load(std::memory_order_relaxed); }

private:
    struct Control
    {
        juce::RangedAudioParameter* control = nullptr;
        std::atomic<float>* raw = nullptr;
        float read() const { return raw->load(std::memory_order_relaxed); }
        void bind(juce::AudioProcessorValueTreeState&, const juce::String&);
        void write(float) const;
    };

    struct PatternControls
    {
        std::array<Control, stepCount> levels, ties;
        std::array<Control, destinationCount> routes;
        Control velocity;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout(bool separateUnits);
    Settings readSettings() const;
    void applySettings(const Settings&);
    juce::ValueTree snapshot();
    bool restore(const juce::ValueTree&);
    void handleMidi(const juce::MidiMessageMetadata&);
    void timerCallback() override;

    juce::AudioProcessorValueTreeState state;
    std::array<Control, paramCount> parameters;
    // Publish the original dial and its matching host value together.
    static_assert(std::atomic<ImportedDelay>::is_always_lock_free);
    std::array<std::atomic<ImportedDelay>, 2> importedDelays {};
    std::atomic<bool> legacyStartup {false};
    std::array<PatternControls, patternCount> patternParameters;
    Engine engine;
    std::array<std::atomic<int>, 128> midiMap;
    std::array<std::atomic<int>, paramCount> pendingCc;
    std::array<std::atomic<int>, 2> axes;
    std::atomic<int> learning {-1}, presetSlot {-1}, savedEditorWidth {0};
    std::atomic<bool> circular {false}, learnedMapping {false};
    std::array<std::atomic<float>, 2> peaks {};
    std::array<std::atomic<int>, destinationCount> currentPattern {}, currentStep {};
    std::array<juce::ValueTree, factoryCount> userSlots;
    mutable juce::CriticalSection presetNameLock;
    juce::String importedName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
}
