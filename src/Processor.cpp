// SPDX-License-Identifier: AGPL-3.0-only
#include "Processor.h"
#include "Editor.h"
#include "LegacyPreset.h"
#include "ReferenceControls.h"

#include <algorithm>
#include <cmath>

namespace apflex
{
namespace
{
const juce::Identifier stateID("APflexState");
const juce::Identifier stateVersion("schema");
constexpr int schemaVersion = 1;
const juce::Identifier legacyStartupID("legacyStartup");
constexpr std::array<const char*, 2> delayDialIDs {"legacyDelayLeftDial", "legacyDelayRightDial"};
constexpr std::array<Param, 2> delayTimes {delayLeft, delayRight};
constexpr auto maxFileBytes = 4 * 1024 * 1024;
constexpr std::array<const char*, destinationCount> routeIDs {"gate", "pan", "filter"};
constexpr std::array<const char*, destinationCount> routeNames {"Gate", "Pan", "Filter"};

juce::String appendParameterUnit(const juce::String& text, const juce::String& unit)
{
    if (unit.isEmpty())
        return text;
    return text + (unit == "%" ? unit : " " + unit);
}

juce::String patternID(int p, const juce::String& field)
{
    return "p" + juce::String(p + 1) + "_" + field;
}

juce::String itemID(int p, const char* kind, int s)
{
    return patternID(p, juce::String(kind) + juce::String(s + 1));
}

juce::String axisID(int i) { return i == 0 ? "axisX" : "axisY"; }
juce::Identifier ccID(int i) { return juce::Identifier("cc" + juce::String(i)); }

bool validState(const juce::ValueTree& tree)
{
    return tree.hasType(stateID) && static_cast<int>(tree.getProperty(stateVersion, 0)) == schemaVersion;
}

juce::ValueTree readFile(const juce::File& file)
{
    const auto size = file.getSize();
    if (size <= 0 || size > maxFileBytes)
        return {};
    return juce::ValueTree::fromXml(file.loadFileAsString());
}

bool writeFile(const juce::File& file, const juce::ValueTree& tree)
{
    juce::TemporaryFile temporary(file);
    return tree.createXml()->writeTo(temporary.getFile()) && temporary.overwriteTargetFileWithTemporary();
}

int boundedInt(juce::var value, int low, int high)
{
    return juce::jlimit(low, high, static_cast<int>(value));
}

juce::ValueTree importedState(const legacy::Program& program, int slot)
{
    juce::ValueTree tree(stateID);
    tree.setProperty(stateVersion, schemaVersion, nullptr);
    tree.setProperty("slot", slot, nullptr);
    tree.setProperty("name", program.name, nullptr);
    tree.setProperty(legacyStartupID, program.settings.legacyStartup, nullptr);
    for (std::size_t i = 0; i < delayTimes.size(); ++i)
        tree.setProperty(delayDialIDs[i], program.settings.importedDelays[i].position, nullptr);
    for (int i = 0; i < 2; ++i)
        tree.setProperty(axisID(i), static_cast<int>(program.axes[i]), nullptr);
    const auto add = [&tree](const juce::String& id, float value)
    {
        juce::ValueTree child("PARAM");
        child.setProperty("id", id, nullptr);
        child.setProperty("value", value, nullptr);
        tree.appendChild(child, nullptr);
    };
    for (std::size_t i = 0; i < paramCount; ++i)
        add(specs[i].id, program.settings.values[i]);
    for (int p = 0; p < patternCount; ++p)
    {
        const auto& pattern = program.settings.patterns[p];
        for (int s = 0; s < stepCount; ++s)
        {
            add(itemID(p, "level", s), pattern.levels[s]);
            add(itemID(p, "tie", s), pattern.ties[s] ? 1.f : 0.f);
        }
        for (int d = 0; d < destinationCount; ++d)
            add(patternID(p, routeIDs[d]), pattern.routes[d] ? 1.f : 0.f);
        add(patternID(p, "velocity"), pattern.velocity ? 1.f : 0.f);
    }
    return tree;
}
}

void Processor::Control::bind(juce::AudioProcessorValueTreeState& tree, const juce::String& id)
{
    control = tree.getParameter(id);
    raw = tree.getRawParameterValue(id);
    jassert(control != nullptr && raw != nullptr);
}

void Processor::Control::write(float natural) const
{
    const auto value = control->convertTo0to1(natural);
    if (value == control->getValue())
        return;
    control->beginChangeGesture();
    control->setValueNotifyingHost(value);
    control->endChangeGesture();
}

juce::AudioProcessorValueTreeState::ParameterLayout Processor::makeLayout(bool separateUnits)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto initial = initPreset();
    const auto preciseRange = [](float minimum, float maximum, float interval)
    {
        juce::NormalisableRange<float> range(minimum, maximum,
            [](float min, float max, float position) { return min + position * (max - min); },
            [](float min, float max, float value) { return (value - min) / (max - min); },
            [](float min, float max, float value) { return std::clamp(value, min, max); });
        // Preserve the published automation interval while accepting exact values from presets.
        range.interval = interval;
        return range;
    };
    const auto addEffectParameter = [&layout, &initial, &preciseRange, separateUnits](Param parameter, int version)
    {
        const auto& spec = specs[parameter];
        const auto start = initial[parameter];
        const juce::ParameterID id {spec.id, version};
        if (spec.choices == "Off|On")
            layout.add(std::make_unique<juce::AudioParameterBool>(id, spec.name, start != 0.f));
        else if (!spec.choices.empty())
        {
            const auto choices = juce::StringArray::fromTokens(juce::String(spec.choices.data()), "|", "");
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, spec.name, choices, static_cast<int>(start)));
        }
        else
        {
            const bool preciseControl = parameter == attack || parameter == sustain || parameter == decay
                || parameter == swing || parameter == modDepth || parameter == modRate
                || parameter == flangeRate || parameter == panRate;
            auto range = preciseControl ? preciseRange(spec.minimum, spec.maximum, .01f)
                                        : juce::NormalisableRange<float>(spec.minimum, spec.maximum, .01f);
            if (parameter == delayLeft || parameter == delayRight)
            {
                // A float intermediate can move a free delay across a whole-sample boundary.
                range = juce::NormalisableRange<float>(spec.minimum, spec.maximum,
                    [](float min, float max, float position)
                    {
                        return static_cast<float>(min * std::pow(static_cast<double>(max) / min, position));
                    },
                    [](float min, float max, float value)
                    {
                        const auto ratio = static_cast<double>(std::clamp(value, min, max)) / min;
                        return static_cast<float>(std::log(ratio) / std::log(static_cast<double>(max) / min));
                    });
            }
            else if (spec.logarithmic)
            {
                const bool preservePrecision = parameter == cutoff || parameter == flangeDelay;
                range = juce::NormalisableRange<float>(spec.minimum, spec.maximum,
                    [](float min, float max, float position) { return min * std::pow(max / min, position); },
                    [](float min, float max, float value) { return std::log(std::clamp(value, min, max) / min) / std::log(max / min); },
                    [preservePrecision](float min, float max, float value)
                    {
                        const auto snapped = preservePrecision ? value : std::round(value * 100.f) * .01f;
                        return std::clamp(snapped, min, max);
                    });
            }
            const juce::String unit(spec.units);
            const auto attributes = juce::AudioParameterFloatAttributes().withLabel(unit)
                .withStringFromValueFunction([unit, separateUnits, outputLevel = parameter == output,
                    flangeTime = std::string_view(spec.id) == "flangeDelay"](float value, int maxLength)
                {
                    const bool integerFrequency = unit == "Hz" && value >= 20.f;
                    if (integerFrequency) value = std::floor(value);
                    const auto precision = unit == "%" || outputLevel || integerFrequency || (unit == "ms" && !flangeTime) ? 0 : 1;
                    auto text = outputLevel && value <= -220.f ? juce::String("-inf") : juce::String(value, precision);
                    if (!separateUnits)
                        text = appendParameterUnit(text, unit);
                    return maxLength > 0 ? text.substring(0, maxLength) : text;
                })
                .withValueFromStringFunction([outputLevel = std::string_view(spec.id) == "output"](const juce::String& text)
                {
                    return outputLevel && text.trimStart().startsWithIgnoreCase("-inf") ? -220.f : text.getFloatValue();
                });
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, spec.name, range, start, attributes));
        }
    };
    for (std::size_t i = 0; i < delayRightFeel; ++i)
        addEffectParameter(static_cast<Param>(i), 1);

    for (int p = 0; p < patternCount; ++p)
    {
        const auto title = "Pattern " + juce::String(p + 1) + " ";
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>(patternID(p, "steps"), title.trimEnd(), " / ");
        for (int s = 0; s < stepCount; ++s)
        {
            const auto number = juce::String(s + 1);
            group->addChild(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID {itemID(p, "level", s), 1}, "Step " + number,
                preciseRange(0.f, 1.f, .001f), initial.patterns[p].levels[s]));
            group->addChild(std::make_unique<juce::AudioParameterBool>(
                juce::ParameterID {itemID(p, "tie", s), 1}, "Tie " + number, false));
        }

        for (int d = 0; d < destinationCount; ++d)
            group->addChild(std::make_unique<juce::AudioParameterBool>(
                juce::ParameterID {patternID(p, routeIDs[d]), 1}, routeNames[d], initial.patterns[p].routes[d]));
        group->addChild(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID {patternID(p, "velocity"), 1}, "Variable Level Editing", true));
        layout.add(std::move(group));
    }
    addEffectParameter(delayRightFeel, 2);
    addEffectParameter(filterModOn, 3);
    return layout;
}

Processor::Processor()
    : Processor(static_cast<std::uint32_t>(juce::Time::currentTimeMillis() / 1000))
{
}

Processor::Processor(std::uint32_t randomSeed)
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, stateID, makeLayout(wrapperType == wrapperType_VST3)),
      engine(randomSeed)
{
    for (std::size_t i = 0; i < paramCount; ++i)
    {
        parameters[i].bind(state, specs[i].id);
        pendingCc[i].store(-1);
    }

    for (int p = 0; p < patternCount; ++p)
    {
        auto& controls = patternParameters[p];
        for (int s = 0; s < stepCount; ++s)
        {
            controls.levels[s].bind(state, itemID(p, "level", s));
            controls.ties[s].bind(state, itemID(p, "tie", s));
        }
        for (int d = 0; d < destinationCount; ++d)
            controls.routes[d].bind(state, patternID(p, routeIDs[d]));
        controls.velocity.bind(state, patternID(p, "velocity"));
    }

    for (auto& dial : importedDelays)
        dial.store(ImportedDelay {});
    for (auto& mapping : midiMap)
        mapping.store(-1);
    axes[0].store(cutoff);
    axes[1].store(masterMix);
    reset();
}

Processor::~Processor() { stopTimer(); }

void Processor::prepareToPlay(double sampleRate, int)
{
    engine.prepare(sampleRate);
    startTimerHz(60);
}

void Processor::releaseResources() { stopTimer(); }

void Processor::reset()
{
    engine.reset();
    for (auto& value : currentPattern) value.store(-1);
    for (auto& value : currentStep) value.store(-1);
    for (auto& value : peaks) value.store(0);
}

bool Processor::isBusesLayoutSupported(const BusesLayout& buses) const
{
    const auto out = buses.getMainOutputChannelSet();
    return out == buses.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    Transport transport;
    if (const auto* playhead = getPlayHead())
    {
        if (auto position = playhead->getPosition())
        {
            transport.bpm = position->getBpm().orFallback(120.0);
            if (auto timeSig = position->getTimeSignature(); timeSig && timeSig->denominator > 0)
                transport.beatsPerBar = 4.0 * timeSig->numerator / timeSig->denominator;
            if (auto ppq = position->getPpqPosition(); ppq && std::isfinite(*ppq))
            {
                transport.beat = *ppq;
                transport.hasPosition = true;
            }
            transport.playing = position->getIsPlaying();
        }
    }
    if (!std::isfinite(transport.bpm))
        transport.bpm = 120.0;
    engine.beginBlock(readSettings(), transport);

    if (audio.getNumChannels() == 0)
    {
        midi.clear();
        return;
    }

    auto event = midi.cbegin();
    const bool stereo = audio.getNumChannels() > 1;
    auto* left = audio.getWritePointer(0);
    auto* right = stereo ? audio.getWritePointer(1) : nullptr;
    std::array<float, 2> blockPeak {};
    for (int sample = 0; sample < audio.getNumSamples(); ++sample)
    {
        while (event != midi.cend() && (*event).samplePosition <= sample)
            handleMidi(*event++);
        float l = left[sample], r = stereo ? right[sample] : l;
        engine.process(l, r);
        left[sample] = stereo ? l : .5f * (l + r);
        if (stereo)
            right[sample] = r;
        blockPeak[0] = std::max(blockPeak[0], std::abs(left[sample]));
        blockPeak[1] = std::max(blockPeak[1], std::abs(stereo ? r : left[sample]));
    }

    midi.clear();
    for (std::size_t ch = 0; ch < blockPeak.size(); ++ch)
    {
        const auto falloff = static_cast<float>(std::exp(-audio.getNumSamples() / (.25 * getSampleRate())));
        peaks[ch].store(std::max(blockPeak[ch], peaks[ch].load(std::memory_order_relaxed) * falloff),
                        std::memory_order_relaxed);
    }
    const auto playback = engine.getPlayheads();
    for (int d = 0; d < destinationCount; ++d)
    {
        currentPattern[d].store(playback.patterns[d], std::memory_order_relaxed);
        currentStep[d].store(playback.steps[d], std::memory_order_relaxed);
    }
}

double Processor::getTailLengthSeconds() const
{
    const auto repeatsBelowThreshold = [](double feedback)
    {
        return feedback > 0.0 ? std::ceil(std::log(.001) / std::log(feedback)) : 1.0;
    };
    double combTail = 0.0;
    const auto type = get(filterType);
    if (get(filterOn) != 0.f && (type == 8.f || type == 10.f))
    {
        const auto frequency = get(cutoff);
        const auto canModulate = get(filterModOn) != 0.f && get(modSource) != 0.f && get(modDepth) > 0.f;
        const auto minimum = canModulate ? std::min(frequency, 80.f) : frequency;
        combTail = std::max(1.0, (1.0 + repeatsBelowThreshold(get(resonance) * combFeedbackPerPercent)) / minimum);
    }
    const auto reverbTail = get(reverbOn) != 0.f ? MeasuredReverb::maximumTailSeconds() : 0.0;
    if (get(delayOn) != 0.f)
    {
        const auto repeats = repeatsBelowThreshold(get(delayFeedback) * .008);
        const auto delaySeconds = get(delaySync) ? 36.0 : .001 * std::max(get(delayLeft), get(delayRight));
        return combTail + delaySeconds * repeats + reverbTail;
    }
    if (combTail > 0.0 || reverbTail > 0.0)
        return combTail + reverbTail;
    return get(flangeOn) != 0.f || get(filterOn) != 0.f ? 1.0 : 0.0;
}

juce::AudioProcessorParameter* Processor::getBypassParameter() const { return parameters[bypass].control; }
void Processor::set(Param p, float value) { parameters[p].write(value); }

Pattern Processor::readPattern(int p) const
{
    const auto& source = patternParameters[p];
    Pattern pattern;
    for (int s = 0; s < stepCount; ++s)
    {
        pattern.levels[s] = source.levels[s].read();
        pattern.ties[s] = source.ties[s].read() != 0.f;
    }
    for (int d = 0; d < destinationCount; ++d)
        pattern.routes[d] = source.routes[d].read() != 0.f;
    pattern.velocity = source.velocity.read() != 0.f;
    return pattern;
}

juce::RangedAudioParameter& Processor::stepControl(int p, int s) const { return *patternParameters[p].levels[s].control; }
void Processor::setTie(int p, int s, bool value) { patternParameters[p].ties[s].write(value ? 1.f : 0.f); }
void Processor::setVelocity(int p, bool value) { patternParameters[p].velocity.write(value ? 1.f : 0.f); }

void Processor::setRoute(int p, Destination d, bool value)
{
    patternParameters[p].routes[d].write(value ? 1.f : 0.f);
    if (!value)
        return;
    switch (d)
    {
        case gate: set(gateOn, 1); break;
        case pan: set(panOn, 1); set(panSource, 1); break;
        case filter:
            set(filterOn, 1);
            set(modSource, 2);
            set(filterModOn, 1);
            break;
        default: break;
    }
}

void Processor::writePattern(int p, const Pattern& pattern)
{
    for (int s = 0; s < stepCount; ++s)
    {
        patternParameters[p].levels[s].write(pattern.levels[s]);
        setTie(p, s, pattern.ties[s]);
    }
    for (int d = 0; d < destinationCount; ++d)
        patternParameters[p].routes[d].write(pattern.routes[d] ? 1.f : 0.f);
    setVelocity(p, pattern.velocity);
}

Settings Processor::readSettings() const
{
    Settings settings;
    settings.legacyStartup = legacyStartup.load(std::memory_order_relaxed);
    for (std::size_t i = 0; i < delayTimes.size(); ++i)
        settings.importedDelays[i] = importedDelays[i].load(std::memory_order_relaxed);
    for (std::size_t i = 0; i < paramCount; ++i)
        settings.values[i] = parameters[i].read();
    for (int p = 0; p < patternCount; ++p)
        settings.patterns[p] = readPattern(p);
    return settings;
}

juce::String Processor::parameterText(Param p) const
{
    const auto& param = parameter(p);
    const auto text = param.getCurrentValueAsText();
    return wrapperType == wrapperType_VST3 ? appendParameterUnit(text, param.getLabel()) : text;
}

void Processor::applySettings(const Settings& settings)
{
    legacyStartup.store(settings.legacyStartup, std::memory_order_relaxed);
    for (std::size_t i = 0; i < delayTimes.size(); ++i)
        importedDelays[i].store(settings.importedDelays[i], std::memory_order_relaxed);
    for (std::size_t i = 0; i < paramCount; ++i)
        parameters[i].write(settings.values[i]);
    for (int p = 0; p < patternCount; ++p)
        writePattern(p, settings.patterns[p]);
}

juce::String Processor::factoryName(int index)
{
    return juce::String(categories[index / 16]) + " / " + variations[index % 16];
}

juce::String Processor::presetName() const
{
    const auto slot = currentSlot();
    const juce::ScopedLock lock(presetNameLock);
    if (importedName.isNotEmpty())
        return importedName;
    return slot >= 0 ? slotName(slot) : "Init";
}

juce::String Processor::slotName(int slot) const
{
    if (slot >= 0 && userSlots[slot].isValid())
    {
        const auto name = userSlots[slot].getProperty("name", "").toString();
        return name.isNotEmpty() ? name : "User / " + juce::String(slot + 1);
    }
    return slot >= 0 ? factoryName(slot) : "Init";
}

void Processor::selectFactory(int index)
{
    if (userSlots[index].isValid())
        restore(userSlots[index]);
    else
    {
        applySettings(factoryPreset(index));
        const juce::ScopedLock lock(presetNameLock);
        importedName.clear();
    }
    presetSlot.store(index);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void Processor::clearPreset()
{
    applySettings(initPreset());
    {
        const juce::ScopedLock lock(presetNameLock);
        importedName.clear();
    }
    presetSlot.store(-1);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void Processor::randomize(int selectedPattern)
{
    auto settings = readSettings();
    auto& v = settings.values;
    juce::Random& random = juce::Random::getSystemRandom();
    const auto vary = [&v, &random](Param p, float min, float max)
    {
        v[p] = min + (max - min) * random.nextFloat();
    };

    if (v[gateOn] || (v[panOn] && v[panSource]) || (v[filterOn] && v[modSource] == 2.f))
    {
        auto& p = settings.patterns[selectedPattern];
        for (int step = 0; step < stepCount; ++step)
        {
            p.levels[step] = step % 4 == 0 ? 1.f
                : (random.nextFloat() < .5f ? 0.f : .25f + .75f * random.nextFloat());
            p.ties[step] = p.levels[step] > .6f && random.nextFloat() < .16f;
        }
        vary(attack, 2, 22); vary(sustain, 43, 84); vary(decay, 10, 28); vary(swing, 0, 32);
    }
    if (v[colorOn]) { vary(excite, 6, 48); vary(saturation, 8, 56); }
    if (v[panOn]) { vary(panDepth, 35, 92); vary(panRate, .08f, 2.5f); v[panShape] = static_cast<float>(random.nextInt(10)); }
    if (v[filterOn])
    {
        vary(cutoff, 310, 4200); vary(resonance, 12, 58); vary(filterMix, 53, 94);
        if (v[modSource] != 0.f) { vary(modDepth, 26, 78); vary(modRate, .08f, 2.f); }
    }
    if (v[flangeOn]) { vary(flangeRate, .08f, 1.3f); vary(flangeFeedback, 0, 65); vary(flangeMix, 20, 55); }
    if (v[delayOn]) { vary(delayFeedback, 24, 62); vary(delayMix, 18, 49); vary(delayCutoff, 2200, 9000); }
    if (v[reverbOn]) { vary(reverbSize, 22, 87); vary(reverbMix, 14, 42); }
    applySettings(settings);
}

void Processor::handleMidi(const juce::MidiMessageMetadata& event)
{
    if (event.numBytes < 3)
        return;
    const auto status = event.data[0] & 0xf0;
    const auto key = event.data[1] & 0x7f;
    const auto value = event.data[2] & 0x7f;
    if (status == 0x90 && value > 0)
        engine.trigger(key);
    else if (status == 0xb0)
    {
        const auto target = learning.exchange(-1);
        if (target >= 0)
        {
            for (auto& mapping : midiMap)
            {
                auto previous = target;
                mapping.compare_exchange_strong(previous, -1);
            }
            midiMap[key].store(target);
            learnedMapping.store(true);
        }
        const auto mapped = midiMap[key].load();
        if (mapped >= 0)
            pendingCc[static_cast<std::size_t>(mapped)].store(value);
    }
}

void Processor::timerCallback()
{
    if (learnedMapping.exchange(false))
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    for (std::size_t i = 0; i < paramCount; ++i)
    {
        const auto value = pendingCc[i].exchange(-1);
        if (value >= 0)
            parameters[i].write(parameters[i].control->convertFrom0to1(static_cast<float>(value) / 127.f));
    }
}

void Processor::clearMidi(Param p)
{
    for (auto& mapping : midiMap)
    {
        int current = static_cast<int>(p);
        mapping.compare_exchange_strong(current, -1);
    }
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

int Processor::midiController(Param p) const
{
    for (std::size_t cc = 0; cc < midiMap.size(); ++cc)
        if (midiMap[cc].load() == static_cast<int>(p))
            return static_cast<int>(cc);
    return -1;
}

Param Processor::axis(int i) const { return static_cast<Param>(axes[i].load()); }
void Processor::setAxis(int i, Param p)
{
    axes[i].store(p);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void Processor::setCircularKnobs(bool enabled)
{
    circular.store(enabled);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

juce::ValueTree Processor::snapshot()
{
    auto tree = state.copyState();
    tree.setProperty(legacyStartupID, legacyStartup.load(), nullptr);
    for (std::size_t i = 0; i < delayTimes.size(); ++i)
    {
        const auto dial = importedDelays[i].load();
        if (dial.matches(get(delayTimes[i])))
            tree.setProperty(delayDialIDs[i], dial.position, nullptr);
    }
    tree.setProperty(stateVersion, schemaVersion, nullptr);
    tree.setProperty("slot", currentSlot(), nullptr);
    {
        const juce::ScopedLock lock(presetNameLock);
        if (importedName.isNotEmpty())
            tree.setProperty("name", importedName, nullptr);
        else
            tree.removeProperty("name", nullptr);
    }
    tree.setProperty("circularKnobs", circularKnobs(), nullptr);
    for (int i = 0; i < 2; ++i)
        tree.setProperty(axisID(i), static_cast<int>(axis(i)), nullptr);
    for (std::size_t i = 0; i < midiMap.size(); ++i)
        tree.setProperty(ccID(static_cast<int>(i)), midiMap[i].load(), nullptr);
    return tree;
}

bool Processor::restore(const juce::ValueTree& tree)
{
    if (!validState(tree))
        return false;

    // Start from the registered layout. Copy only known, finite parameter values.
    auto replacement = state.copyState();
    juce::HashMap<juce::String, juce::var> incoming;
    for (auto child : tree)
        if (child.hasProperty("id") && child.hasProperty("value"))
            incoming.set(child["id"].toString(), child["value"]);
    for (auto child : replacement)
    {
        const auto id = child["id"].toString();
        auto* control = state.getParameter(id);
        if (control == nullptr)
            continue;
        // States that predate the right timing parameter used the left feel on both channels.
        const auto fallback = id == specs[delayRightFeel].id ? specs[delayRightFeel].initial
                                                            : control->convertFrom0to1(control->getDefaultValue());
        const auto saved = incoming.contains(id) ? static_cast<float>(incoming[id]) : fallback;
        const auto value = std::isfinite(saved) ? control->getNormalisableRange().snapToLegalValue(saved)
                                               : fallback;
        child.setProperty("value", value, nullptr);
    }
    state.replaceState(replacement);
    legacyStartup.store(static_cast<bool>(tree.getProperty(legacyStartupID, false)));
    // Older projects have only the millisecond parameters. Keep those intact.
    for (std::size_t i = 0; i < delayTimes.size(); ++i)
    {
        ImportedDelay dial;
        const auto position = static_cast<float>(tree.getProperty(delayDialIDs[i], -1.f));
        if (position >= 0.f && position <= 1.f)
        {
            const auto& control = parameter(delayTimes[i]);
            const auto expected = control.convertFrom0to1(control.convertTo0to1(reference::freeDelay(position)));
            if (get(delayTimes[i]) == expected)
                dial = {position, expected};
        }
        importedDelays[i].store(dial);
    }
    for (int i = 0; i < 2; ++i)
        axes[i].store(boundedInt(tree.getProperty(axisID(i), static_cast<int>(i == 0 ? cutoff : masterMix)), 0, paramCount - 1));
    for (std::size_t i = 0; i < midiMap.size(); ++i)
        midiMap[i].store(boundedInt(tree.getProperty(ccID(static_cast<int>(i)), -1), -1, paramCount - 1));
    for (auto& pending : pendingCc)
        pending.store(-1);
    cancelLearn();
    circular.store(static_cast<bool>(tree.getProperty("circularKnobs", false)));
    presetSlot.store(boundedInt(tree.getProperty("slot", -1), -1, factoryCount - 1));
    {
        const juce::ScopedLock lock(presetNameLock);
        importedName = tree.getProperty("name", "").toString().substring(0, 255);
    }
    return true;
}

void Processor::setEditorWidth(int width)
{
    width = juce::jlimit(570, 1710, width);
    if (savedEditorWidth.exchange(width) != width)
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void Processor::getStateInformation(juce::MemoryBlock& data)
{
    auto tree = snapshot();
    tree.setProperty("editorWidth", editorWidth(), nullptr);
    if (const auto xml = tree.createXml())
        copyXmlToBinary(*xml, data);
}

void Processor::setStateInformation(const void* data, int size)
{
    if (size <= 0 || size > maxFileBytes)
        return;
    if (const auto xml = getXmlFromBinary(data, size))
    {
        const auto tree = juce::ValueTree::fromXml(*xml);
        if (restore(tree))
            savedEditorWidth.store(boundedInt(tree.getProperty("editorWidth", 684), 570, 1710));
    }
}

void Processor::storeSlot(int index)
{
    presetSlot.store(index);
    userSlots[index] = snapshot();
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

bool Processor::saveBank(const juce::File& file, int bank)
{
    auto tree = juce::ValueTree("APflexBank");
    tree.setProperty(stateVersion, schemaVersion, nullptr);
    tree.setProperty("bank", bank, nullptr);
    for (int i = bank * 64; i < (bank + 1) * 64; ++i)
        if (userSlots[i].isValid())
            tree.addChild(userSlots[i].createCopy(), -1, nullptr);
    return writeFile(file, tree);
}

bool Processor::loadBank(const juce::File& file)
{
    const auto tree = readFile(file);
    const int bank = tree.getProperty("bank", -1);
    if (!tree.hasType("APflexBank") || static_cast<int>(tree.getProperty(stateVersion)) != schemaVersion || bank < 0 || bank > 1
        || tree.getNumChildren() > 64)
        return false;
    for (const auto& child : tree)
    {
        const int slot = child.getProperty("slot", -1);
        if (!validState(child) || slot < bank * 64 || slot >= (bank + 1) * 64)
            return false;
    }
    for (int i = bank * 64; i < (bank + 1) * 64; ++i)
        userSlots[i] = {};
    for (const auto& child : tree)
        userSlots[static_cast<int>(child["slot"])] = child.createCopy();
    selectFactory(bank * 64);
    return true;
}

bool Processor::savePreset(const juce::File& file) { return writeFile(file, snapshot()); }
bool Processor::importBank(const juce::File& file, int bank)
{
    if (bank < 0 || bank > 1)
        return false;
    const auto programs = legacy::readBank(file);
    if (programs.size() != 64)
        return false;
    for (int i = 0; i < 64; ++i)
    {
        const auto slot = bank * 64 + i;
        auto program = programs[static_cast<std::size_t>(i)];
        if (program.name.isEmpty())
            program.name = "Program " + juce::String(i + 1);
        userSlots[slot] = importedState(program, slot);
    }
    selectFactory(bank * 64);
    return true;
}

bool Processor::loadPreset(const juce::File& file)
{
    juce::ValueTree tree;
    if (file.hasFileExtension("fxp"))
    {
        if (auto program = legacy::readPreset(file))
        {
            if (program->name.isEmpty())
                program->name = file.getFileNameWithoutExtension();
            tree = importedState(*program, -1);
        }
    }
    else
        tree = readFile(file);
    const auto loaded = restore(tree);
    if (loaded)
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    return loaded;
}

bool Processor::savePattern(const juce::File& file, int index) const
{
    const auto pattern = readPattern(index);
    auto tree = juce::ValueTree("APflexPattern");
    tree.setProperty(stateVersion, schemaVersion, nullptr);
    tree.setProperty("velocity", pattern.velocity, nullptr);
    for (int d = 0; d < destinationCount; ++d)
        tree.setProperty(routeIDs[d], pattern.routes[d], nullptr);
    for (int s = 0; s < stepCount; ++s)
    {
        auto child = juce::ValueTree("step");
        child.setProperty("level", pattern.levels[s], nullptr);
        child.setProperty("tie", pattern.ties[s], nullptr);
        tree.addChild(child, -1, nullptr);
    }
    return writeFile(file, tree);
}

bool Processor::loadPattern(const juce::File& file, int index)
{
    if (file.hasFileExtension("csp"))
    {
        auto pattern = legacy::readPattern(file);
        if (!pattern) return false;
        pattern->routes = readPattern(index).routes;
        writePattern(index, *pattern);
        return true;
    }
    const auto tree = readFile(file);
    if (!tree.hasType("APflexPattern") || static_cast<int>(tree.getProperty(stateVersion)) != schemaVersion
        || tree.getNumChildren() != stepCount)
        return false;
    Pattern pattern;
    pattern.velocity = static_cast<bool>(tree["velocity"]);
    for (int d = 0; d < destinationCount; ++d)
        pattern.routes[d] = static_cast<bool>(tree[routeIDs[d]]);
    for (int s = 0; s < stepCount; ++s)
    {
        const auto child = tree.getChild(s);
        const auto level = static_cast<float>(child["level"]);
        if (!child.hasType("step") || !std::isfinite(level) || level < 0.f || level > 1.f)
            return false;
        pattern.levels[s] = level;
        pattern.ties[s] = static_cast<bool>(child["tie"]);
    }
    writePattern(index, pattern);
    return true;
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new apflex::Processor(); }
