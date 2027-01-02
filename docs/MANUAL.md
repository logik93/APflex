# APflex Manual

## Install and make your first rhythm

APflex is a rhythmic audio effect for synths, drums, guitars, and buses. It works on incoming audio. Begin with a stereo track so you can hear the full panning range and the separate left and right repeats.

### Install the plug-in

Download the package for your system from [APflex {{version}}]({{release}}). Extract the archive and copy the complete VST3 bundle or CLAP file or bundle into a location scanned by your DAW. Use the format your host supports, then rescan its plug-ins.

- **Windows x64** · `C:\Program Files\Common Files\VST3` or `C:\Program Files\Common Files\CLAP`
- **Linux x86-64** · `~/.vst3` or `~/.clap`
- **macOS Universal** · `~/Library/Audio/Plug-Ins/VST3` or `~/Library/Audio/Plug-Ins/CLAP`

VST3 supports mono and stereo buses. CLAP exposes stereo audio ports. On macOS, the release archive contains unsigned and unnotarized plug-ins. Host and system security settings can affect discovery.

### Create a quarter-note gate

1. Insert APflex on a stereo track with a steady sound or loop. Start the DAW transport in 4/4.
2. Select **Initialize** from the preset name menu. **Init** passes audio through with effects and routes off. Turn on **Master** and **Trance Gate**. The first activation assigns the selected pattern to Gate.
3. Set **Length** to a straight bar and open **Steps → Vol Every 4**. At 4/4, the four active steps correspond to the four quarter notes.
4. Shorten **Sustain** for narrower pulses. Increase **Decay** for a softer close. Lower Master **Mix** to blend some dry audio back in.

For an immediate starting point, browse the 128 factory presets with the arrows next to the preset name. Click the name to browse by category. If you hear only the input, check that **Master** is on and the module you want is enabled. If a sequence sounds out of time, start the DAW transport and check its meter and tempo.

---

## Find your way around the editor

![APflex in the AP Midnight theme with Init loaded. The preset bar spans the top, modulation sits on the left, the XY pad and sequencer run down the middle, and the time effects are on the right.](manual/editor.jpg)

- **Top bar** · Browse presets with the centered arrows. Use **Search** for presets and **Banks** for the editable slots. **Settings** includes appearance and sizing.
- **Left column** · Auto Pan, Multimode Filter, Filter Mod, and Enhancer control motion and tone.
- **Center** · The XY pad and stereo meter sit above the pattern tabs, routing buttons, and step lanes.
- **Right column** · Flanger, Stereo Delay, and Reverb feed **Master**, where **Vol** and **Mix** set the final level and blend.

Drag a knob for continuous adjustment, or click it and type a value in its displayed unit. Press **Enter** to accept or **Escape** to cancel. A timing knob accepts its note label, with **T** for triplet and **\*** for dotted. Drag the lower-right corner to resize the editor. Its width is remembered for that project instance.

---

## Program movement and control it live

### Patterns, routing, and envelopes

Select one of eight pattern tabs. Each pattern contains 16 levels and 16 tie switches. With **VOL** active, drag a column to set a level from 0% to 100%. With **VOL** off, editing toggles between off and full. Switching mode preserves the stored levels. Right-click a column to clear it. Use the switch underneath to tie it to the next step.

Use **GATE**, **PAN**, and **FILTER** to assign the pattern to one or more destinations. For example, assign patterns 1 and 2 to Gate and pattern 3 to Filter. Gate cycles through 1 and 2 while Filter loops 3. Assigning a destination enables the effect and selects **SEQ** where appropriate.

**Length** sets the pattern duration. **Shuffle** delays the second step of each pair. At full Shuffle it skips that step. **Attack**, **Sustain**, and **Decay** shape each step relative to its duration. A tie between two nonzero steps glides between their levels. At the end of a pattern, a tie connects to the first step of that same pattern.

### LFOs, XY, and MIDI

Choose **LFO** or **SEQ** on Auto Pan and Filter Mod. **Sync** follows the host tempo. Free LFO rates use Hz. In the panner's sequence mode, a full step moves toward the left and a zero step moves toward the right. Use **Depth** to reduce the sweep.

**Random Square** holds each draw for a half-cycle. **Random Triangle** glides between draws. Both modules share one stream seeded when the plug-in opens, so a new instance may have a different trajectory. Moving the playhead preserves the sequence position.

Choose a parameter for each axis below the XY pad. Drag the point to change both at once. Automation follows the assigned parameters. To map hardware, right-click a control or the XY pad, select **MIDI Learn**, then move a CC on a controller routed to APflex.

Enable **MIDI Trigger** from the **Steps** menu to select and restart patterns 1 to 8. Use MIDI note numbers because octave labels differ among hosts.

- **Gate** · notes 48–55
- **Filter** · notes 60–67
- **Pan** · notes 72–79

A note resets the chosen destination's pattern phase. Disable **MIDI Trigger** or seek in the host to return to the normal routed order.

---

## Shape the sound and tails

### Movement and tone

**Auto Pan** changes stereo position. At high Depth it blends the source toward mono before panning, so start at lower Depth when preserving stereo width matters.

**Multimode Filter** offers BQ, Fat, HQ, Comb, RingMod and other responses. Set **Cutoff**, use **Resonance** to emphasize the response or strengthen feedback, and blend with **Mix**. **Filter Mod** sweeps Cutoff. A midrange starting Cutoff leaves room to sweep in either direction.

**Enhancer** runs **Xcita** before **Softsat**. Xcita adds an upper-frequency contribution through a linked stereo envelope. Softsat adds drive and changes the transfer at higher levels. Listen at matched output levels when comparing settings. APflex can produce peaks above unity in a floating-point host, so leave headroom and watch the output meter.

### Time effects

**Flanger** sweeps a short delay from a summed stereo feed. Set **Delay**, **Rate**, and **Depth** for motion. **Feedback** strengthens the resonant repeats. At full Mix, half of the dry signal remains.

**Stereo Delay** adds separate left and right repeats. Set each Rate in milliseconds when free or in note divisions with **Sync**. **Feedback** controls repeats and **Damping** darkens them. Even at full Mix, the direct signal stays at unity before Master.

**Reverb** uses measured stereo room responses. **Size** changes the response and decay. **Mix** retains half the dry signal at its maximum. The tail depends on Size and on whether the input is isolated or sustained. Leave time after the last note when printing a track with a long room or delay.

### Level and bypass

Master **Mix** blends the original input with the processed signal. **Vol** applies the output level to that blend. Turn Master off to return to the original input. The two meters beside XY show output peaks.

---

## Save, find, and migrate sounds

### What each file contains

- **DAW project state** · The instance sound, eight patterns, XY assignments, CC mappings, and editor width.
- **.apflexpreset** · A single sound with patterns and mappings. Use **Files → Save preset**.
- **.apflexbank** · The changed slots from one of the two 64-slot banks. Use **Files → Store current in selected slot** before exporting it with **Save bank A** or **Save bank B**.
- **.apflexpattern** · One pattern with levels, ties, edit mode, and assignments. Open the **Steps** menu to save or load it.

Use **Banks** to open the two slot lists or **Search** and type part of a preset name. Personal library presets can be installed beneath `Documents/APflex/Library/Presets/<bank name>/`. The library is separate from the public plug-in archives. Reopen the preset menu after adding files.

### Import a CamelSpace file

Drop one FXP preset or FXB bank onto the editor, or use the corresponding command in the preset menu. Bank import replaces the selected A or B slots, so export that bank first if it contains edits you want to keep. For a CSP pattern choose **Steps → Load Preset**. A CSP import keeps the destination assignments of the selected APflex pattern. Preset and bank dialogs remember successful folders separately.

An imported sound keeps its program name and the supported legacy settings. Changes in random modulation, some filter responses, and reverb can still make it sound different. Save the result as an APflex preset or bank for later use.

### Make the interface yours

**Settings → Appearance** offers ten factory skins. Select a swatch in **Edit appearance...** and use the colour picker or hex field. The preview updates as you edit and text adapts to its surface colour. Choose a typeface and click **Apply theme** to remember the palette. Export a portable `.apflextheme` file to reuse it on another computer. Install the same typeface there to match text rendering.

[Contrast calculation](<code:src/Appearance.h#static%20Colour%20readable>) · [Theme editor](<code:src/Appearance.h#class%20ThemeEditor>)

---

## Engineering · host, state, and timing

### Host boundary and audio thread

Both wrappers use one JUCE processor. VST3 adds mono processing alongside stereo, and CLAP exposes the stereo layout. The processor reads the host playhead, snapshots cached atomic parameter values per block, and delivers MIDI notes at their offsets. It publishes block peaks and sequence playheads with atomics. Allocate delay and room storage during preparation. Keep file operations and UI work off the audio thread.

VST3 supplies units through parameter metadata. CLAP includes them in the display text. This lets FL Studio show a single suffix in VST3 host hints.

[Processor preparation](<code:src/Processor.cpp#Processor::prepareToPlay>) · [Bus layout](<code:src/Processor.cpp#Processor::isBusesLayoutSupported>) · [Audio block](<code:src/Processor.cpp#Processor::processBlock>) · [Engine preparation](<code:src/Engine.cpp#Engine::prepare>)

### Sequencer timebase

When a running host supplies PPQ, its block position anchors playback. Each sample advances the internal position by `BPM / (60 × sampleRate)`. With no usable host position, the engine advances its internal clock. Tempo defaults to 120 BPM. Pattern lengths follow the host bar, so 6/8 spans three quarter notes.

The engine evaluates Gate, Pan, and Filter step envelopes on a shared 64-sample grid and interpolates between grid points. The grid retains its position across host blocks and resets on a transport seek. Attack and Decay have a 5% floor before segments are normalized to fit. Note triggers temporarily replace the destination's routed pattern and establish a new origin.

[Transport and routing](<code:src/Engine.cpp#Engine::beginBlock>) · [Control grid](<code:src/Engine.cpp#Engine::updateStepControl>) · [Envelope](<code:src/Engine.cpp#Engine::sequence(Destination>) · [MIDI dispatch](<code:src/Processor.cpp#Processor::handleMidi>)

### Compatibility boundaries

Host state uses JUCE binary XML and the `APflexState` schema. Preset, bank, and pattern files use separate XML roots. Preserve released parameter IDs, natural units, and filter selector values when changing the editor. Legacy FXB parsing validates all 64 programs before replacing a target bank. GUI layout preferences are distinct from exported sound settings.

[Parameter definitions](<code:src/Parameters.h#specs%20%7B%7B>) · [State restore](<code:src/Processor.cpp#Processor::restore>) · [Legacy bank reader](<code:src/LegacyPreset.cpp#readBank(const>) · [File drop](<code:src/Editor.cpp#Editor::filesDropped>)

### Map dial travel to physical values

The editor and importer translate legacy dial positions into natural units. For a normalized Cutoff position `p`, the frequency in Hz is `80 − 3980 × log10(max(0.0001, 1 − p))`. The conversion preserves precision beyond the display. Free delay uses a measured piecewise-linear curve with overlapping regions. Its inverse accepts the current dial position as a hint to keep dragging continuous. Check host automation when changing any published normalized range.

[Dial conversion](<code:src/ReferenceControls.h#inline%20float%20fromPosition>) · [Inverse mapping](<code:src/ReferenceControls.h#inline%20float%20toPosition>)

---

## Engineering · signal path and calibration

```text
Input -> Gate -> Auto Pan -> Multimode Filter -> Enhancer
      -> Flanger -> Stereo Delay -> Reverb -> Master -> Output
Input -------------------------------------> Master dry input
```

Filter Mod changes the cutoff control entering Multimode Filter. Gate and Auto Pan run before the enhancer and any delay feedback paths.

Deterministic Auto Pan and Filter Mod derive their LFOs from 100-point periodic curves. A shared 64-frame control grid interpolates the constrained change between targets. At full scale, moving between the extremes takes at least 10 ms. Triplet patterns use double-precision beat lengths so handoffs at a grid point start on time. [Waveform interpolation](<code:src/Engine.cpp#float%20periodicControlWaveform>) · [Control slew](<code:src/Engine.cpp#Engine::LfoRamp::retarget>) · [Triplet pattern regression](<code:tests/EngineTest.cpp#void%20testTripletPatternBoundary>)

### Filters and modulation

Cutoff ramps over 10 ms in dial space. Biquads, XP, MG and K20 HQ update every 16 samples. SVF HQ interpolates between eight-frame targets. LP2 Fat applies gain before both stages. XP and MG HQ run the four-stage ladder twice per frame. BP2 MG tracks stage input. BP4 MG also tracks stage output. SVF HQ averages the selected tap over two substeps and damps resonant peaks in its feedback path. K20 HQ interpolates targets. HP2 K20 HQ increases state headroom at moderate Resonance. BP2 K20 HQ damps driven peaks near maximum Resonance. Comb taps crossfade over 10 ms. Both wet channels share gain before Mix. RingMod averages two samples from a 200-point sine curve and reads modulation 3.5 frames behind the control grid. Fat saturation follows Resonance. Tube, Mech and Bit Red follow the legacy Cutoff curve.

[Biquad recurrence](<code:src/Engine.cpp#Engine::Biquad::process(float>) · [Ladder feedback](<code:src/Engine.cpp#Engine::Ladder::advance>) · [Four-stage substeps](<code:src/Engine.cpp#Engine::Ladder::processFourthOrder>) · [Two-pole taps](<code:src/Engine.cpp#Engine::Ladder::processTwoPole>) · [HP4 taps](<code:src/Engine.cpp#Engine::Ladder::processHighPass4>) · [BP2 substeps](<code:src/Engine.cpp#Engine::Ladder::processBandPass2>) · [SVF substeps](<code:src/Engine.cpp#Engine::Filter::processSvfHq>) · [Coefficient update](<code:src/Engine.cpp#Engine::updateControl>) · [Fat saturation](<code:src/Engine.cpp#float%20compressFatFilter>) · [LP2 Fat state](<code:src/Engine.cpp#Engine::Biquad::processUnitLowPass>) · [RingMod carrier](<code:src/Engine.cpp#Engine::RingCarrier::process>) · [DSP chain](<code:src/Engine.cpp#Engine::process(float>)

### Delay and reverb

Flanger uses two swept taps on one shared mono feedback buffer. Delay and Depth jointly determine its base tap. Flanger Rate keeps the fractional value from legacy imports and host automation. Stereo Delay uses two independent integer-length rings. Each Rate edits only its own channel in Init and factory presets. A Rate change retains that ring’s cursor and updates its wrap point. Saved Follow Left timing remains available through the host. Its repeat path combines a variable low-pass and fixed 300 Hz high-pass. The room convolves a summed input with separate stereo kernels, using a direct head and FFT partitions. Size interpolates between measured responses. The embedded responses were measured at 48 kHz and are resampled during preparation. The plug-in reports zero latency and a settings-dependent tail.

[Flanger interpolation](<code:src/Engine.cpp#Engine::DelayLine::read>) · [Echo wrap](<code:src/Engine.cpp#Engine::EchoLine::push>) · [Room preparation](<code:src/MeasuredReverb.cpp#MeasuredReverb::prepare>) · [FFT partition](<code:src/MeasuredReverb.cpp#MeasuredReverb::Partition::tick>) · [Tail reporting](<code:src/Processor.cpp#Processor::getTailLengthSeconds>)

---

## Engineering · measuring fidelity

### Measure wet and dry gains

The wet mix laws differ by stage. For a normalized Mix `m`, flanger uses `dry × (1 − 0.5m) + tap × 0.5m`, stereo delay uses `dry + repeat × 0.5m`, and reverb uses `dry × (1 − 0.5m) + room × m`. Measure wet and dry gains independently when comparing impulse responses.

[Flanger and delay mixes](<code:src/Engine.cpp#x%20%3D%20interpolate(x%2C%20flangeTaps>) · [Room mix](<code:src/Engine.cpp#Engine::processReverb>)

### Interpreting fidelity results

For 542 legacy programs at 48 kHz, score each stereo render against the original VST2 with `100 × max(0, 1 − RMS(APflex − reference) / RMS(reference))`. The two inputs are triangle and transients at 120 BPM and tones and noise at 97 BPM.

**v0.8.9** updates BP4 XP HQ level tracking. [Test](<code:tests/EngineTest.cpp#void%20testXpBandPass4TriangleLevel>) · [Comb]({{source}}/docs/TECHNICAL.md#comb-level-control-in-v088) · [Test](<code:tests/EngineTest.cpp#void%20testCombLevelControl>) · [FXP/FXB startup]({{source}}/docs/TECHNICAL.md#imported-startup-in-v087) · [Test](<code:tests/EngineTest.cpp#void%20testImportedStartup>) · [BP4 MG]({{source}}/docs/TECHNICAL.md#bp4-mg-hq-in-v086) · [Model](<code:src/Engine.cpp#double%20Engine::Ladder::processBandPass4Mg>) · [Test](<code:tests/EngineTest.cpp#void%20testMgBandPass4Response>) · [SVF HQ](<code:src/Engine.cpp#float%20Engine::Filter::processSvfHq>) · [Driven test](<code:tests/EngineTest.cpp#void%20testSvfDrivenIntegrators>) · [Results]({{source}}/docs/TECHNICAL.md#svf-hq-saturation-and-damping-in-v085) · [Pan Rate](<code:src/Processor.cpp#const%20bool%20preciseControl>) · [Pan test](<code:tests/FormatTest.cpp#panRate.value%20%3D%208.0>) · [Results]({{source}}/docs/TECHNICAL.md#free-auto-pan-rate-in-v084) · [Dial curve](<code:src/ReferenceControls.h#inline%20float%20freeDelayHz>) · [Echo test](<code:tests/EngineTest.cpp#void%20testEchoAndReset>) · [Sweep test](<code:tests/EngineTest.cpp#void%20testK20LowPassSweep>) · [Measurements]({{source}}/docs/TECHNICAL.md#imported-free-delay-timing-in-v083) · [BP4 damping](<code:src/Engine.cpp#double%20Engine::Ladder::processResonantXp>) · [Triangle test](<code:tests/EngineTest.cpp#void%20testXpLowTriangle>) · [Detector](<code:src/Engine.cpp#float%20hp2ExciterTarget>) · [Stereo test](<code:tests/EngineTest.cpp#void%20testHp2ExciterDetector>) · [Random sequence](<code:tests/EngineTest.cpp#void%20testLegacyRandom>) · [Band-pass test](<code:tests/EngineTest.cpp#void%20testK20CutoffRamp>) · [High cutoff test](<code:tests/EngineTest.cpp#void%20testK20HighPassFeedback>) · [Feedback](<code:src/Engine.cpp#float%20Engine::Filter::processK20LowOrHighPass>) · [K20 test](<code:tests/EngineTest.cpp#void%20testK20CutoffRamp>) · [Low cutoff test](<code:tests/EngineTest.cpp#void%20testXpLowSweep>) · [Room onset](<code:src/MeasuredReverb.cpp#MeasuredReverb::Partition::tick>) · [Alignment test](<code:tests/EngineTest.cpp#void%20testRoomPhraseAlignment>) · [XP sweep](<code:tests/EngineTest.cpp#void%20testXpUpperSweep>) · [LFO clock](<code:src/Engine.cpp#void%20Engine::updateRandomLfo>) · [Timing test](<code:tests/EngineTest.cpp#void%20testSeededRandomPanBoundaries>) · [Cutoff target](<code:src/Engine.cpp#const%20bool%20usesCarrier>) · [Carrier test](<code:tests/EngineTest.cpp#void%20testRingCarrierAtMaximumCutoff>) · [Seeded transport test](<code:tests/EngineTest.cpp#void%20testSeededRandomPanTransport>) · [HP4 XP HQ]({{source}}/docs/TECHNICAL.md#filter-routing-and-driven-hp4-xp-hq-in-v053) · [Low-cutoff BP4 XP HQ]({{source}}/docs/TECHNICAL.md#low-cutoff-bp4-xp-hq-decay-in-v055) · [Full-resonance BP4 XP HQ]({{source}}/docs/TECHNICAL.md#full-resonance-bp4-xp-hq-in-v054) · [Driven BP4 XP HQ]({{source}}/docs/TECHNICAL.md#driven-bp4-xp-hq-response-in-v052) · [BP4 XP HQ sweep]({{source}}/docs/TECHNICAL.md#bp4-xp-hq-cutoff-sweep-in-v051) · [BP4 XP HQ]({{source}}/docs/TECHNICAL.md#bp4-xp-hq-resonance-in-v050)

BP4 XP HQ at high Resonance averages **59.91%** across 960 isolated windows. [Measurements]({{source}}/docs/TECHNICAL.md#bp4-xp-hq-damping-in-v081) · [Output stage](<code:src/Engine.cpp#double%20Engine::Ladder::processBandPass4Xp>) · [Phase test](<code:tests/EngineTest.cpp#void%20testXpBandPass4DrivenLevel>) · [Intel to ARM64 build]({{source}}/docs/TECHNICAL.md#intel-hosted-macos-builds-in-v0513)

[Two-pole level test](<code:tests/EngineTest.cpp#void%20testTwoPoleLadderLevels>) · [XP band-pass test](<code:tests/EngineTest.cpp#void%20testXpBandPassHeadroom>) · [MG band-pass test](<code:tests/EngineTest.cpp#void%20testMgBandPassResonantWaveforms>) · [Ladder onset test](<code:tests/EngineTest.cpp#void%20testFourthOrderLadderOnset>) · [HP4 test](<code:tests/EngineTest.cpp#void%20testFourthOrderHighPass>) · [Cutoff retarget test](<code:tests/EngineTest.cpp#void%20testFilterCutoffRetarget>) · [K20 test](<code:tests/EngineTest.cpp#void%20testK20CutoffRamp>) · [SVF waveform test](<code:tests/EngineTest.cpp#void%20testSvfHqResonantWaveforms>) · [SVF Cutoff test](<code:tests/EngineTest.cpp#void%20testSvfCutoffRamp>) · [HP2 XP test](<code:tests/EngineTest.cpp#void%20testXpHighPassAtMaximumCutoff>) · [SVF decay test](<code:tests/EngineTest.cpp#void%20testSvfMaximumResonanceDecay>) · [BP4 XP test](<code:tests/EngineTest.cpp#void%20testXpBandPass4AtMaximumCutoff>)

### Isolate a modulation path

Disable downstream effects to measure one stage at a time. Drive Auto Pan with equal constant inputs and recover its pan position from half the difference between the two normalized outputs. For LP2 BQ, use stereo broadband excitation and solve for the cutoff coefficient over each 16-sample hold. Separate RingMod tests with constant input expose carrier phase and wrap timing directly.

[Filter coefficients](<code:src/Engine.cpp#Engine::Biquad::coefficients>) · [LFO cutoff regression](<code:tests/EngineTest.cpp#void%20testFilterLfoControlRamp>) · [Fat saturation regression](<code:tests/EngineTest.cpp#void%20testFatFilterSaturation>) · [LP2 Fat impulse regression](<code:tests/EngineTest.cpp#void%20testLp2FatCutoffHistory>) · [Drive and quantization regression](<code:tests/EngineTest.cpp#void%20testWaveshaperTransfer>) · [RingMod modulation regression](<code:tests/EngineTest.cpp#void%20testRingCarrierModulation>) · [Comb crossfade regression](<code:tests/EngineTest.cpp#void%20testModulatedCombCrossfade>)

---

## Engineering · build, validate, and release

### Build and test

Use CMake 3.25+, a C++17 toolchain, and the platform dependencies in the repository README. Use Visual Studio 2022 on Windows or Xcode tools on macOS. The published macOS target includes arm64 and x86_64.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
```

`apflex_dsp_test` exercises envelopes, routing, DSP and stability, including 44.1, 48, and 96 kHz. `apflex_preset_test` checks legacy parsing. On Linux, `apflex_format_test` loads both binaries and checks audio, state, and automation. The release workflow also embeds the CLAP editor under Xvfb.

[DSP regression entry point](<code:tests/EngineTest.cpp#int%20main>) · [Grid regression](<code:tests/EngineTest.cpp#void%20testSequencerControlGrid>) · [Binary format checks](<code:tests/FormatTest.cpp#int%20main>) · [Build matrix](<code:.github/workflows/build-release.yml#matrix:>)

### Publishing updates to this manual

Update the CMake version and changelog, revise the affected sections in `docs/MANUAL.md`, and refresh screenshots if the interface changes. Regenerate and commit the PDF with the same change.

```sh
python -m pip install -r scripts/manual-requirements.txt
python scripts/build-manual.py
python scripts/build-manual.py --check
```

The generator reads the version from CMake and resolves source anchors against the checkout. The PDF links to the corresponding Git tag and line ranges. The release workflow verifies the committed manual and publishes it as a standalone download and inside each platform archive.

[Manual source]({{source}}/docs/MANUAL.md) · [PDF generator](<code:scripts/build-manual.py#def%20main>) · [Package staging](<code:scripts/package.py#def%20main>) · [License]({{source}}/LICENSE)
