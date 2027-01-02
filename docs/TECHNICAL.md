# APflex Technical Documentation

Project author **wavelogik**.

## Architecture

- `src/Parameters.h` defines the IDs and ranges for 56 effect parameters and the structure of eight patterns. Each pattern contributes 36 parameters, for 344 parameters in total. Parameter IDs and ordering are part of session compatibility.
- `src/Engine.cpp` implements the C++17 DSP engine independently of JUCE. Each call processes a sample from each channel. For mono VST3 tracks the processor sends the same input to both channels and averages the results.
- `src/Processor.cpp` connects the engine to JUCE AudioProcessor, AudioProcessorValueTreeState (APVTS), host transport, MIDI, and serialization. Both formats use the same processor. The CLAP wrapper exposes a stereo input and output.
- `src/Editor.cpp` implements the resizable three-column editor. Buttons and ordinary lists use APVTS attachments. Continuous dials use ParameterAttachment gestures and the measured reference scales. The step grid and XY pad send parameter gestures for host automation. The editor reads the meter and playheads at 30 Hz.
- `src/Presets.h` defines 128 original factory sounds across eight families, each with 16 variations. Seeded step variations are deterministic across builds.
- `src/MeasuredReverb.cpp` implements streaming FFT convolution of measured stereo responses. The response data is embedded through the APflexResponses binary resource target. The repository retains the earlier MIT-licensed logisth backend. [Upstream sources and notices](../licenses/THIRD-PARTY.md)

## Signal path

```mermaid
flowchart LR
    IN[Mono or stereo input] --> G[Gate]
    G --> P[Auto Pan]
    P --> F[Multimode Filter]
    F --> E[Enhancer]
    E --> FL[Flanger]
    FL --> D[Stereo Delay]
    D --> R[Reverb]
    R --> M[Global Mix and Output]
    IN --> M
    M --> O[Output]
    S[Sequencer] -.-> G
    S -.-> P
    S -.-> FM[Filter Mod]
    FM -.-> F
```

- **Gate and pan.** The step envelope applies gain to both channels. The panner blends each input channel toward the stereo average by Depth, then applies channel gains of `1 - p` and `1 + p`. A full-width change from the LFO takes at least 10 ms. Step-driven panning follows the interpolated sequencer envelope. At full depth, equal stereo inputs produce up to twice the single-channel level on either side while preserving their sum.
- **Enhancer.** Xcita uses a second-order 7 kHz high-pass and a linked stereo envelope. Softsat applies a drive-dependent gain and compression knee after Xcita. Both run at the host sample rate.
- **Filter.** Conventional biquads update their coefficients every 16 samples. LP2 Fat uses two direct-form II sections with a shared input gain. The other conventional modes use one or two direct-form I sections. All XP and MG HQ modes use four one-pole stages with feedback around the cascade. These modes advance the stages twice per input frame and update coefficients every 16 frames. SVF HQ interpolates between eight-frame coefficient targets and averages the selected tap over two substeps per input sample. K20 HQ uses a separate state-variable response with 16-frame coefficient targets. Comb returns a stereo feedback delay with a period based on Cutoff. The target period updates every 16 samples. The engine crossfades between whole-sample taps over 10 ms when their unrounded period changes. Resonance sets the repeat gain up to 99%. A first-order DC blocker filters the wet output. RingMod multiplies the signal by a carrier and averages two oscillator samples per output frame. The carrier uses a 200-point sine curve and restarts at zero on wrap. Manual Cutoff changes follow a 10 ms ramp in normalized dial space, then Filter Mod offsets that position before it is converted to frequency. The sweep stops at 80 Hz or at the existing cutoff when it is below 80 Hz. The filter frequency is capped at 45% of the sample rate. Tube, Mech and Bit Red use the Cutoff position across the legacy 80 Hz to 16 kHz range to control waveshaping or quantization.
- **Delays.** Flanger uses linear interpolation over a circular buffer. Stereo Delay uses two integer-length circular buffers and allocates up to 36 seconds per channel to cover a dotted whole note at 20 BPM. Rate changes update the length for that channel and keep its current cursor. Its feedback coefficient is 0.8 times Feedback, and the repeat passes through two-pole low-pass and 300 Hz high-pass filters. The low-pass corner follows Damping with a sample-rate ceiling and frequency-dependent Q. At full Mix, half of the filtered echo is added to full-level dry audio. Init and factory presets store a separate timing feel for each side. Stored Follow Left values and older states without a right feel retain shared timing. Reset invalidates the written span of each circular buffer. The flanger feeds both taps from a shared mono history. The history receives the average wet tap multiplied by Feedback, plus the stereo input average. Full Depth sweeps one millisecond with a quarter-cycle offset between taps. Its full Mix averages the dry and wet paths. It keeps input history while disabled and smooths wet level, base delay, sweep depth, and feedback with an 8 ms time constant. Its reference feedback loop retains first-tap gain; its sustained gain increases with feedback. The visible Feedback dial maps to a coefficient of 0–0.95.
- **Reverb.** The convolution backend sums the stereo input and applies separate left and right measured responses. It adds the wet output while retaining half of the dry signal at full Mix. The FFT head partitions exploit the measured onset delay, preserving the response timing without adding plug-in latency. Buffers and kernel spectra are allocated during prepare. Tail products are spread across incoming samples to reduce work at FFT boundaries.
- **Master.** Global Mix, Output, and Bypass use 8 ms smoothing. The Gate switch fades in or out while the sequencer supplies the per-sample gain. Deterministic Filter Mod and Auto Pan LFOs use 100-point periodic curves sampled on the 64-frame control grid. Comb retains 1 ms smoothing for step modulation. The plug-in reports zero latency and a settings-dependent tail. The output is unbounded by a limiter.

## Timing and events

The processor reads quarter-note position (PPQ), tempo, time signature, and playing status from `AudioPlayHead`. During playback with valid PPQ, each block starts at the host's reported position. Each sample advances the internal position by `BPM / (60 × sampleRate)`. The engine clamps tempo to 20–400 BPM and uses 120 BPM when the host gives none. With no position, or while the host is stopped, the engine advances an internal clock. Pattern length is measured in host bars. A 6/8 bar spans three quarter notes. LFO and delay divisions are note values relative to a quarter note.

Each destination has its own ordered list of patterns. The absolute pattern-cycle index selects a pattern modulo the list length. Positive swing postpones the second step in each pair by its setting times the unswung step duration. At 100% it skips the second step. Attack and Decay have a 5% minimum before proportionally scaling Attack, Sustain, and Decay to fit each step. The stored step levels drive playback in both edit modes. A tie between two nonzero steps interpolates between their levels in step-relative time, from the end of Sustain on the current step to the end of Attack on the next. A tie on the last step joins it to the first step of the same pattern, including when a destination cycles through several patterns.

Gate, Auto Pan and Filter Mod evaluate step envelopes on a shared 64-sample grid. The engine interpolates between successive grid values. Host block boundaries retain the grid position and a transport seek resets it.

MIDI notes reach the sequencer at their sample offset within the block. Triggering a pattern sets a temporary pattern selection and phase for one destination. A seek larger than 0.25 quarter notes, or re-anchoring to a playing transport, clears the temporary selection. MIDI CC values are staged in atomic slots and forwarded to the host on a 60 Hz message-thread timer. This gives seven-bit CC resolution and latency determined by message-thread scheduling. The engine snapshots host parameters at the start of each block. As a result, large edits from the GUI may take more than one block to apply completely.

## Audio thread and state

The processor allocates delay buffers during `prepareToPlay`. The normal audio path reads cached atomic APVTS values, uses MIDI metadata without constructing owning MIDI messages, and publishes playhead and peak values atomically. File I/O and editor changes run off the audio thread. At 48 kHz, the two stereo delay buffers use approximately 13.2 MiB combined, before reverb storage and host overhead.

Schema 1 uses the `APflexState` root for named parameter values, preset slot number, XY assignments, knob drag mode, and CC mappings. The host receives JUCE's binary XML container. User files use plain XML with distinct roots for presets, banks, and patterns. Restore matches known IDs, rejects unsupported schema versions, and constrains values to registered ranges. A bank contains a bank index and changed slots. The DAW project stores the instance's current settings. Export a separate bank file to retain its user slots across instances.

Preserve released parameter IDs across updates. When changing a field's meaning, migrate older state where appropriate and verify save and restore in both formats before changing the schema.

## Reference measurements

The reference DLL was loaded by its public VST2 host interface in an offline virtual machine. The comparison used rendered output at 48 kHz with the other modules disabled. Levels below are relative to the reference's dry output at the same master gain.

| Check | Reference observation | APflex implementation |
| --- | --- | --- |
| Auto Pan, equal stereo | Full-depth peaks approach twice the dry channel level. Square transitions span about 10 ms. | Linear gain and a 10 ms full-width slew |
| Auto Pan, left-only | At half depth, the left and right sweep ranges are 0.375–1.125 and 0.125–0.375 of the dry input. | Depth also blends the source toward mono |
| Sequencer, steps with Swing, ties, and Decay 0% | Swing postpones the second step in each pair. A tie glides from the end of Sustain to the end of the next Attack. Zero Decay produces a fade spanning 5% of the step. | Swung step boundaries, tied ramps, and a minimum release |
| Comb, dry and wet isolation | At 48 kHz and 623 Hz Cutoff, the first tap is 77 samples after an impulse. Modulated taps crossfade over 10 ms. | Whole-sample taps with short crossfades, bounded feedback, and removal of DC |
| Flanger, one-channel impulse with zero feedback | At full Mix, the dry impulse is 0.5 and each delayed channel is 0.25. At full Depth, the added delay spans about 1 ms. | Half-dry mix, mono feed, and a 1 ms stereo sweep |
| Stereo Delay, one-channel impulse | Full Mix retains the input impulse at unity and adds repeats only on the excited channel. At 120 BPM the first quarter-note triplet repeat starts after 16,000 samples at 48 kHz. | Additive, independent echoes with two-pole high-pass and low-pass filters |
| Reverb, Size 50% | Full Mix retains a 0.5 dry impulse. The opposite-channel wet response starts at about 26 ms. | Half-dry mix and measured stereo responses with their original onset |

The flanger retains the reference first-tap gain and maps maximum visible Feedback to 0.95. The reverb reproduces measured responses at its captured Size settings and interpolates between them.

## Validation

`apflex_dsp_test` tests opening and closing of the gate, independent destination routing, time signature, MIDI triggers, ties, swing and minimum decay, panner gain and slew, the Comb impulse response, independent echo timing and damping, reset, stereo flanger response and continuity across buffer wraps and bypass transitions, high-feedback stability and measured repeat gain, 34 filter selector values, reverb onset and decay, bypass, and 128 factory preset ranges. Signal tests exercise 44.1, 48, and 96 kHz.

On Linux, `apflex_format_test` loads the compiled CLAP and VST3 libraries, creates instances, supplies transport data, processes audio, and checks the actual gate output. It covers VST3 mono and stereo, CLAP stereo, and CLAP automation and state round-tripping. The `--gui` option embeds the CLAP editor in an X11 window. GitHub Actions runs this check under Xvfb. Listening comparisons and compatibility with specific DAWs require separate sessions.

## Build and release workflow

1. Increment `project(APflex VERSION …)` in CMake and update the documentation and `CHANGELOG.md`.
2. Build both formats and run CTest before committing. A push to `master` runs the three-platform build matrix.
3. Tag and push the release commit. The initial Git tag is `v0.1` for CMake version `0.1.0`. Patch releases use the full version, for example `v0.1.1`.
4. After all tag jobs pass, the workflow publishes a GitHub Release with three archives, a standalone PDF manual, and a SHA-256 checksum file. Each archive includes VST3, CLAP, the guides, and license notices.

Update `docs/MANUAL.md` alongside feature changes. Run `python scripts/build-manual.py` after updating the CMake version and commit the regenerated [PDF](APflex-Manual.pdf). The Linux workflow checks it with `--check`. Source links use the release tag and source line ranges resolved during generation.

The release targets are Windows x64, Linux x86-64, and universal macOS. The workflow produces archives without installer, signing-certificate, or notarization steps. Each binary package corresponds to its tag and pinned dependency revisions.

## Legacy program import

The legacy preset reader handles the CamelSpace CaS1 chunk variant of FXP and FXB, and version 1 CSP pattern files. Parsing validates the container signature, version, program count, finite values, and every read boundary before changing processor state. FXP accepts the zero payload length written by the supplied example. FXB requires all 64 programs to parse before replacing a bank.

The conversion maps normalized source values to APflex's named parameters, translates combined rhythmic selectors into note divisions and timing feels, and transfers all 128 step levels, ties, and 24 route flags. Output gain follows the measured power response. Cutoff uses the measured physical mapping of 80 − 3980 × log10(max(0.0001, 1 − normalizedValue)). Free echo time uses a piecewise-linear transfer recovered from isolated impulse measurements. Native preset and host state store an optional name field with schema 1.

Legacy selector values 10–33 are appended after the original ten filter modes. CombM uses negative feedback and the additional ring/formant value shares the ring branch. The SVF and K20 HQ families each select low-pass, band-pass or high-pass taps from a two-integrator core. LP2 K20 HQ inverts its wet output. The low-pass corner for the SVF modes is approximately 0.785 times Cutoff. The seven remaining parallel filters interpolate their section weights at three resonance settings. Most extended filter modes limit the wet output to a magnitude of two. SVF HQ and the calibrated XP and MG ladder modes can allow more headroom. Some reference captures exceeded a magnitude of two during abrupt LP2 Fat sweeps.

The convolution responses reproduce the measured fixed-Size stereo waveforms. Interpolation between captured settings, resampling to another sample rate, automation, input-level-dependent behavior, and the final tail fade can introduce differences. Full sonic equivalence across all imported programs has not been established.

Reference banks, proprietary DLLs, and skin graphics remain external input files. Shipped code and regression fixtures contain independently written implementations, synthetic presets, and response calibration values. Converted personal libraries can be exported locally without adding the original assets to the repository.

## Reference control layout

The editor uses an independently drawn cyan/violet skin with reference control positions and relative sizes. A single readout displays hovered parameter values and opens preset/file operations. Combined rhythmic dials write the existing division and feel parameters. LFO and SEQ source buttons retain the existing source parameter IDs. Filter Mod has an appended version-3 enable parameter so disabling modulation preserves its source. Older states default that enable parameter to On and retain the existing Off source semantics.

The format GUI smoke test resizes the editor through CLAP and sizes its parent window from the plug-in's reported dimensions. This exercises the taller layout without clipping the bottom controls.

## Response measurements and convolution

The room response dataset contains 24 independently collected public-interface impulse measurements, normalized against the reference's dry gain. The direct impulse is removed so the engine controls the dry mix separately. Responses are captured at 48 kHz, threshold-trimmed below 1e-10 and faded over their final 50 ms when they reach the capture limit. A native-endian-independent reader loads the embedded little-endian float data.

The direct convolution head contains the first 256 coefficients. FFT groups use 256, 512, 1024, and 2048 input samples, omitting groups whose coefficients are all zero. The longest group uses a frequency delay line. Products involving older FFTs are distributed across incoming samples, followed by the current-input transform and inverse transforms at the block boundary. Size changes select neighboring response spectra and interpolate them. Every partition uses a consistent Size snapshot throughout its FFT frame.

The primary filters use bilinear state-variable sections. Low-pass and high-pass Q is 1 + 6 × Resonance. The fourth-order low-pass uses the Butterworth pole pair scaled by that Q. Band-pass and peaking sections use octave bandwidth correction for the bilinear transform. The Fat band-pass combines a 4–28 dB peak with a 3–21 octave band-pass. These equations were checked against 32 reference impulse renders covering the eight primary types, three resonance settings, and two cutoff settings. Relative waveform error in those probes is below −80 dB.

## Control mapping and compatibility

`ReferenceControls.h` separates the visible dial travel from released host parameters. Cutoff uses `80 - 3980 * log10(max(0.0001, 1 - position))`. Master Vol uses `54.74 * log10(1.3 * position)` in decibels, with position zero represented by the −220 dB mute sentinel. The engine targets exactly zero gain at that sentinel. Free Stereo Delay uses three linear segments per octave and caps the first interval at 6000 ms. Its inverse prefers the current dial position to avoid jumping between equal-time segments.

Released natural-value IDs and bank fields are retained. Existing wider host ranges remain available for old APflex projects. The output range is extended downward to support mute, and free Rate ranges include zero. Hosts that store normalized automation for the changed Rate/output ranges or expanded LFO shape lists should review that automation after updating. Stored natural parameter values round-trip without conversion. The filter menu orders the existing numeric choices independently from their storage IDs; its ParameterAttachment writes the item ID rather than its displayed index. The internal legacy value 33 remains restorable but is omitted from the visible reference menu.

The room response Size positions are 0, 0.125, 0.235, 0.25, 0.34, 0.375, 0.5, 0.55, 0.575, 0.6, 0.625, 0.645, 0.7, 0.75, 0.8, 0.815, 0.875, 0.9, 0.925, 0.93, 0.95, 0.97, 0.975, and 1. The binary header includes frame counts and positions for interpolation. Positive-frequency kernel spectra reduce per-instance memory; negative frequencies are reconstructed before each inverse FFT.

## Editor state

The processor stores a bounded editor width of 570–1710 pixels. Height follows the fixed 1140:812 aspect ratio. Host state includes the `editorWidth` property with a default of 684 when the field is absent. Sound presets and bank snapshots omit this property. The editor reads its remembered size on creation and observes state restores while open. Size changes notify the host that non-parameter state changed. Settings size presets use the same editor resizing path as the host. GUI format tests save a resized instance, replace its size, reload state, and reopen the editor twice to verify persistence.

### Reverb level comparison

Fresh-instance measurements at Size 60% repeated exactly, and changing the initial silent pre-roll did not change the captured Size 50% impulse. However, normalizing impulses at input amplitudes 0.02, 0.1, and 0.5 did not yield identical waveforms. At Size 50%, the 0.02 and 0.5 responses differed from the 0.1 response by roughly 33% and 35% relative waveform RMS, respectively. This establishes a material level dependence in the reference response. The impulse bank uses the 0.1-input calibration. The additional driven bank approximates sustained excitation. Neither models the complete level-dependent response to sparse transients. Fixed-response matching must not be interpreted as complete reverb equivalence for arbitrary audio.

Flanger feedback was measured from isolated repeats at source positions 0, 0.5, 0.9, and 1. The repeat coefficients were 0, 0.475, 0.855, and 0.95. The initial wet impulse retained the same gain at every Feedback setting. The input normalization in earlier APflex versions has therefore been removed; high-feedback patches can be louder in v0.1.8. Source delay quantization and modulation remain subjects for further alignment.

## Personal library and v0.1.9 reverb checks

The editor enumerates native preset files one directory below the personal library's Presets directory when the user opens the readout menu. Each directory becomes a bank. Loading a standalone preset restores its schema-1 state through the existing processor path. The distributed personal conversion uses slot −1. Host saves contain the loaded settings, so project playback does not depend on the library path. The folder scan runs on the UI thread.

Fresh measurements at 48 kHz supplied eight additional Size anchors. Comparing the DSP wet output against the full 151552-frame stereo reference impulse gave the following RMS waveform errors relative to the reference wet energy. These numbers describe the calibration pulse at amplitude 0.1.

| Size | Relative error |
| --- | --- |
| 23.5% | −134.0 dB |
| 34% | −133.9 dB |
| 55% | −133.8 dB |
| 57.5% | −133.9 dB |
| 64.5% | −133.9 dB |
| 81.5% | −104.7 dB |
| 93% | −69.3 dB |
| 97% | −57.6 dB |

At Size 50%, isolated impulse probes with Mix at 0%, 25%, 50%, 75%, and 100% gave dry gains of 1, 0.875, 0.75, 0.625, and 0.5. The wet component scaled linearly with Mix. Left-only and right-only impulses produced the same stereo wet response. Equal, opposite inputs cancelled the wet signal. Equal, in-phase inputs matched a single input at twice the amplitude, including its level-dependent tail.


## Sustained room calibration in v0.1.11

At each of the 24 Size positions, a fresh reference instance received three periods of a 262144-sample pseudo-random waveform at 48 kHz and RMS 0.04. The transfer estimate uses the final steady period with the master gain divided out and the half-dry component removed. The response is limited to 151552 samples. Inverse-transform noise beyond the decay is trimmed using windowed energy. The APD1 block scales preserve quiet late reflections.

The audio thread uses the existing mono history and one stereo FFT convolution. Eight active input samples with no gap of two silent samples select the driven response. Silence here means a summed input magnitude at or below 1e-8. The driven selection stays latched through the duration of the longest stored response. Reset clears the latch. Each partition holds its selection for one FFT frame, with overlap-add at the boundaries. Adjacent kernels have sufficient zero padding for Size interpolation. Tail products only visit partitions covered by the selected pair.

The v0.1.11 comparison identified silent output on Formant Chops and Scribble. Both use legacy selector 33 at full filter mix. In v0.1.12 this selector uses a second-order band-pass. For center frequency f in Hz and normalized resonance r, its octave bandwidth is 200r/f and its center gain is 2r. The existing bilinear bandwidth correction applies before the state-variable stage. At r=0 the wet output and resonator state are cleared. The reference reports the selector as 33. Native program IDs and the visible reference menu are preserved.

With Stereo Delay bypassed, the Large Cavern comparison used an independent asymmetric stereo tone-and-transient signal, followed by 57344 silent input frames. The table gives the RMS error of the stereo tail relative to the reference and its RMS level difference. Size 23%, 56.5%, and 91% lie between measured positions.

| Size | Tail waveform error | Tail level difference |
| --- | --- | --- |
| 23% | −62.65 dB | +0.001 dB |
| 56.5% | −62.26 dB | +0.003 dB |
| 91% | −46.04 dB | +0.036 dB |
| 97% | −37.61 dB | +0.044 dB |

The test uses 48 kHz, 120 BPM, stereo input and 256-frame blocks. The additional calibration describes this class of sustained input. Other levels, sparse transients, sample rates and decay beyond the stored response can still differ.

## Selector 33 validation in v0.1.12

A public-interface probe at 48 kHz used a left-only impulse, a right-only impulse and independent broadband signals in both channels. Cutoff dial positions were 0%, 25%, 50%, 75%, and 100%. At zero Resonance both fully wet outputs were exactly silent. At 50% and 100% Resonance the worst aligned stereo waveform residual was −79.28 dB relative to the reference over the complete fixture. These isolated measurements use static cutoff. The full programs also include modulation, including random waveforms in Formant Chops and Scribble.

## XY, preset browsing and appearance

CamelSpace stores MorphXParam and MorphYParam at indices 40 and 41 of each 344-value program. The converter resolves their selector indices through the 23-entry destination table and saves the corresponding APflex IDs in axisX and axisY. FXB import uses the same conversion for each slot. APflex project and native preset states with explicit assignments keep them. Older converted files without these source fields require a fresh import or the updated personal library.

The XY pad uses the reference dial taper in both directions, including Cutoff, output gain and free delay. Pattern length and synced LFO rates use the same combined note and feel selectors as legacy import. Pad gestures notify the host once per participating parameter. No released automation parameter was renumbered.

The search indexes the current 128 slot names and installed APflex presets when opened. Results retain their slot or file identity, including duplicate names in different banks. Appearance files store eight RGB roles and a typeface in an APflexTheme XML element. Each editor owns its palette and loads the last applied appearance from the user's application data when created. Appearance preferences are independent of audio presets. Rendering computes foreground contrast against each opaque surface with linearized sRGB luminance and a 4.5:1 minimum. The editor keeps the stored colour in the XML and renders the adjusted foreground where needed.

## Late reverb measurements

At preparation time the decoder joins each measured tail onto the corresponding stereo response, then resamples the complete kernel to the host rate. The longest captured response determines the host tail estimate and the sustained-input latch timeout. FFT partitions of 256, 512, 1024, 2048, 4096 and 8192 frames cover successive offsets. The final stage spans the rest of the impulse response. Kernel decoding and sample-rate conversion take place outside the audio callback. The measured early responses and released Size/Mix parameter IDs are retained.

The independent reference test used a 48 kHz left-channel impulse and a half-second tone/noise burst, each followed by over 20 seconds of digital silence. Each test started with a fresh instance and an isolated, fully wet Large Cavern reverb. The comparison reports the final 256-frame stereo RMS window exceeding a specified level relative to the peak after release.

For the held-out burst, time above −60 dB relative to the release peak at Size 92.5%, 97% and 100% measured 5.552, 7.835 and 11.243 seconds in the reference. APflex v0.1.13 measured 5.552, 7.835 and 11.285 seconds. The previous build measured 3.125, 3.141 and 3.141 seconds. The 0.6-amplitude single impulse at Size 100% measured 4.165 seconds in the reference and 4.069 seconds in APflex. Excitation dependence and interpolation between calibrated Size settings remain sources of error.


## Preset file drops and editor preferences

The editor accepts one supported local file per drop and dispatches to the same processor methods as its file menu. A legacy FXB drop opens the bank selection menu before importing. Editor settings are stored under the APflex configuration directory. Presets and banks maintain separate most-recent folders. The editor records width changes after a debounce and flushes pending changes on close. A project-restored width takes precedence over the shared default for new instances.

## Modulation calibration in v0.1.15

Auto Pan uses the measured polarity for the sine and ramp shapes and the measured starting phase for triangular shapes. The LFO phase advances by the equivalent of 3.2 ms in the evaluation path. Pan driven by the sequencer retains its existing orientation. The flanger uses a calibrated positive-rate sweep and combines both wet taps before applying feedback. Wet level and feedback still ramp when the effect is switched. The Stereo Delay cutoff accepts the original 80 Hz minimum. The expanded cutoff range may affect automation lanes stored by a host as normalized positions.

## Master startup in v0.1.16

The first processing block after preparation or reset initialises Master output, mix and bypass from the saved parameters. Subsequent blocks smooth live changes with the existing time constant.


## Init and preset navigation in v0.2

The initial host parameter layout and Initialize use the same preset. The Master is bypassed, each effect switch is off, and each sequence route is cleared. Factory programs retain their own routes and module settings. The editor uses a horizontal preset selector in its header and keeps the width-based preferences and project state.


## Filter validation in v0.2

The isolated comparison used the 32-bit CamelSpace DLL through its VST2 interface and the APflex processor at 48 kHz with 256-frame stereo blocks. All 34 stored filter modes were tested at legacy Cutoff positions 25%, 38%, and 70%, with Resonance at 50% and Mix at 100%. The input alternated 220 and 997 Hz stereo sines with 110 and 440 Hz stereo square waves. Each channel peaked at 0.25. Analysis used absolute frames 2048–10239 for the sine and 14336–22527 for the square wave, after their onsets.

The three Fat modes use a measured soft knee above a wet magnitude of 0.7. RingMod and Formant divide the sample rate by a half-sample-quantized carrier period and use a calibrated starting phase. Tube and Mech interpolate the linear gain, knee and post-knee slope from the three cutoff positions. Bit Red applies cutoff-dependent sample quantization. Extended HQ responses continue to use their existing fitted sections.

Median waveform residual relative to CamelSpace, across both inputs and all three cutoff settings:

| Filter | v0.1.16 | v0.2 |
|---|---:|---:|
| LP2 Fat | −23.5 dB | −88.8 dB |
| BP2 Fat | −21.8 dB | −88.0 dB |
| HP2 Fat | −88.8 dB | −91.5 dB |
| RingMod and Formant | +2.8 dB | −41.8 dB |
| Tube | −22.6 dB | −79.6 dB |
| Mech | −4.0 dB | −94.4 dB |
| Bit Red | −32.6 dB | Identical on all six windows |

The largest remaining median error on this fixture belongs to LP2 K20 HQ at −7.3 dB. The measurements cover static controls and steady-state output at the stated sample rate and input level.


## Enhancer calibration in v0.2.1

The Xcita contribution uses a one-octave high-pass with bilinear bandwidth correction and a 3× gain. Its linked detector compares the absolute sum of both wet channels against 0.006 times the internal envelope. The contribution ramps up at 300 per second and down at 1 / 0.03 per second. The envelope may rise above unity to hold the fully engaged response through brief gaps. The processed signal is limited to ±0.999 before interpolation with the input. The Xcita control sets that interpolation amount.

Softsat follows Xcita. With Softsat above zero, positive magnitude is amplified by 1 + 4 × the normalized setting. The transfer is linear below 0.6 after drive and follows a parabola above the knee to an output of unity at unit input magnitude. Negative values follow the same curve with reversed sign.

The reference comparison uses both controls at six positions each. Sine and square waves span seven input peaks from 0.005 to 0.7. Impulses and noise test envelope startup and release. A subset of settings is checked at 44.1 and 96 kHz in addition to the complete 48 kHz sweep.


## Enhancer headroom and envelope in v0.2.2

The Xcita envelope moves toward the absolute sum of both amplified high-pass channels divided by 0.006. The attack and release increments stop at the current target. The wet multiplier is capped at unity. The envelope state tracks higher targets, so its time above unity depends on the preceding signal level. The ±0.999 limit applies to the processed branch before the dry blend.

Softsat retains the descending portion of its parabola above unit input magnitude. A positive input of 4.0 at 50% Softsat and zero Xcita measures approximately −4.625 at the output, with unity Master gain. The transfer is odd about zero. The headroom tests use float audio, including sine and square peaks from 0.0005 through 4.0, an opposed stereo ramp, impulses and broadband input. A separate burst and silence test measures the Xcita release at multiple drive levels.

## Preset comparison in v0.2.3

The supplied library and `1234.fxp` contain 769 slots and 542 distinct legacy program chunks. Each program was rendered independently from beat zero through the original 32-bit CamelSpace VST2 interface and imported through the APflex FXP loader. The baseline uses APflex v0.2.2. The bank comparison processes 131072 stereo frames at 48 kHz in 256-frame blocks. The 120 BPM input uses two triangle waves, occasional sample impulses, and a silent release. The waveform metrics compare frames 3, 35, 67, and so on in both channels.

The waveform score is `100 × max(0, 1 − RMS(APflex − CamelSpace) / RMS(CamelSpace))`. The library median gives equal weight to each distinct chunk. A score of 90% corresponds to a residual of −20 dB. The level comparison uses the separate ratio of the two output RMS values. Scores depend on the stimulus, tempo, timing, and random modulation.

A constant-step sweep in the LP2 BQ mode showed that the reference keeps the 80 Hz cutoff floor under negative modulation. A second sweep isolated the free-running oscillator. The triangle starts at the midpoint and rises, and the square starts in its low state. The rate fit uses `0.0202 + 0.99744 × rateHz` for free running. The phase offsets also apply to the corresponding inverted shapes. Host tempo still sets the synchronized rate.

The prior LP2 SVF HQ and LP2 K20 HQ fits used parallel sections whose gains could reinforce between calibration points. The replacement models use the measured resonant response of each mode and preserve the K20 output polarity. On the earlier full-rate sine and square sweep at 50% Resonance and legacy Cutoff positions 25%, 38%, and 70%, the residual across the six LP2 SVF HQ cases ranged from −43.7 to −37.3 dB. LP2 K20 HQ ranged from −34.1 to −25.5 dB. The same isolated sweep reproduced the v0.2 output of the other 32 stored filter selectors sample for sample.

Presets that use random Filter Mod still show some of the largest deviations. The reference random trajectory and APflex's seeded waveform can diverge. The preset measurements also include the effects of timing, envelope, and downstream signal processing.

## Preset comparison in v0.2.4

Reference tests compared the combined DSP path with both possible cascades for each of the 21 effect pairs. The correct cascade reproduced every combined result sample for sample. The confirmed order is Gate, Auto Pan, Multimode Filter, Enhancer, Flanger, Stereo Delay, and Reverb.

The public FXP probe selected the longer division at shared legacy dial boundaries. The importer now keeps that choice for exact boundaries. In the DSP, synchronized echoes use the earlier whole sample. The dotted offset uses the preceding sample at exact integer boundaries. The impulse tests compared 15 left and right timing positions at both 97 BPM and 120 BPM. Free-delay timing retains the existing controls.

The Stereo Delay low-pass section uses a 1.5-octave bandwidth with bilinear bandwidth correction. The high-pass remains fixed at 300 Hz. Flanger uses a quantized base delay and interpolates its stereo swept taps. The free modulation clocks use an effective rate of `0.02 + 0.9975 × rateHz`. In synchronized modes the host position still determines LFO phase.

Random Square changes its held value every half cycle. Random Triangle interpolates from the previous value in the same interval. Both begin with a neutral half cycle at beat zero. Reference runs produced different subsequent random values between runs. APflex produces repeatable, independent streams for its panner and filter.

Across the same 542 distinct legacy programs as v0.2.3, the median of each program's two waveform scores rose from 62.4% to 76.4%. The separate 120 BPM triangle and transient fixture rose from 67.7% to 81.7%. The 97 BPM tone and noise fixture rose from 57.7% to 75.1%. Across both fixtures, 252 programs scored at least 80% in v0.2.4. The combined score remains below the 80% target. Random modulation and some combinations of filter modulation and downstream effects retain substantial waveform differences.

## Preset comparison in v0.2.5

Isolated gate measurements compared zero Attack with 10% Attack on identical step levels. The linear part of the zero-Attack onset had twice the slope of the 10% onset. The engine now uses a 5% Attack floor before normalizing the three envelope segments. Square and inverted square Auto Pan transitions advance by half the depth-dependent slew plus 0.5 ms. Ramp evaluation advances only across its discontinuous wrap, preserving the slope between wraps.

The same 542 programs and two fixtures used for v0.2.4 gave a median waveform score of 86.2%, with separate fixture medians of 90.2% at 120 BPM and 83.2% at 97 BPM. Across the two tests, 306 programs averaged at least 80%. The median for programs with Trance Gate enabled rose from 71.9% to 82.4%. Random modulation, RingMod and some combined effects still have substantial differences.

## Preset comparison in v0.2.6

Constant-input probes at 97 and 120 BPM isolated Gate and step-driven Auto Pan with different envelope settings, swing and ties. After startup, comparison with the control-grid model gave residuals below −110 dB. Broadband probes through LP2 BQ with eight different modulation sequences showed that updating the direct-form I coefficients every 16 samples reduced the residual from around −14 dB to below −99 dB. APflex keeps the timing of these updates across host blocks.

The four LP4 and BP4 XP/MG HQ modes now use a ladder approximation with feedback solved at each sample. This avoids excessive gain between calibration points. In the 48 kHz broadband sweep the largest LP4 MG HQ residual measured over 23 positions fell from +40.5 dB to −2.4 dB. High resonance and some intermediate settings retain audible differences. For a fixed RingMod Cutoff, measurements matched the carrier shape from two oscillator samples per output sample, with the phase reset on wrap. RingMod with a moving Cutoff remains approximate.

Across the same 542 programs and two fixtures used for v0.2.5, the median waveform score rose from 86.2% to 91.2%. The arithmetic mean rose from 71.5% to 76.3%. The 120 BPM and 97 BPM medians were 94.2% and 90.1%. Across both fixtures, 352 programs averaged at least 80%. Random modulation and some RingMod and HQ filter settings account for substantial remaining errors.

A second CamelSpace render of 29 sampled programs used the same 97 BPM fixture. Compared with the first CamelSpace render, the eight Random Square Filter Mod programs had a median waveform score of 19.9%, the eight Random Triangle Filter Mod programs scored 34.7%, and the eight random Auto Pan programs scored 85.3%. The five deterministic controls had a median of 100.0% at one decimal place. These repeat measurements show the scale of variation in individual sample comparisons for randomly modulated presets.

## Oscillator and LFO calibration in v0.2.9

Isolated Auto Pan measurements used equal constant stereo input and recovered the bipolar pan position from half the channel difference. LP2 BQ measurements used independent stereo broadband input and solved for the cutoff coefficient held over each 16-sample interval. Both measurements identified a 100-point periodic waveform with linear interpolation across the wrap and into square transitions. The target is refreshed on the 64-frame grid and bounded at 200 bipolar units per second. Between refreshes the engine interpolates the output of that limit.

Across 26 deterministic probes per module at 97 and 120 BPM, Auto Pan had a median residual of −117.9 dB and a maximum residual of −108.9 dB. The LP2 BQ probes had a median of −110.1 dB and a maximum of −99.1 dB. The comparison window excludes the first 2048 frames. Random LFO shapes remain independently seeded. Step modulation retains separate routing and envelope behavior.

RingMod uses a 200-point sine curve at twice the host rate and averages the two subsamples. Its phase starts at zero, advances before each subsample, and restarts at zero on wrap. During the first 64 frames the normalized cutoff advances in eight-frame steps. In this release, the oscillator interpolated modulation delayed by 3.5 output frames. Across 101 fixed-cutoff probes at 48 kHz, the median residual after startup was −103.4 dB and the maximum was −80.4 dB without phase alignment. The 44 probes with RingMod settings from full programs had a median residual of −76.0 dB. Some high-depth sweeps still accumulate phase differences.

Across the same 542 programs and two fixtures used for v0.2.6, the median waveform score rose from 91.2% in v0.2.8 to 92.8%. The arithmetic mean rose from 76.3% to 78.3%. The 120 BPM and 97 BPM medians were 95.0% and 91.1%. Across both fixtures, 372 programs averaged at least 80% and 113 averaged at least 99%. The median across 44 RingMod programs rose from 45.1% to 79.8%. Programs without random LFOs had a median of 95.1%. The supplied 1234 preset remained at 86.0%.


## Delay and random modulation calibration in v0.2.10

Flanger uses a 200-point sine table with linear interpolation and a quarter-cycle stereo offset. The oscillator advances before the first tap read and accumulates its phase in single-precision table coordinates. For a nominal delay of `D` samples and a sweep spanning `S` samples, the base tap is `round(D + S) - round(S) - 1` with a one-sample minimum. The measured sweep spans one millisecond at full Depth.

Across 85 isolated sweeps at 48 kHz, the median waveform residual after the first 4096 frames fell from −4.5 dB to −97.6 dB. The fixed-delay sweep included 101 positions. Position 0.1 remained an outlier in the reference capture.

The legacy Free Delay dial holds 6000 ms until its first breakpoint at `1/21` of its travel. Each following group of three intervals visits 6000, 4000, 2666.67, and 3000 ms, scaled by a factor of one half per group. The processor floors the steady time to whole samples. The moving delay tap still interpolates between samples during smoothing. Imported FXP and FXB files use the revised position mapping. The host mapping preserves full time precision for Flanger and both Stereo Delay channels until tap computation. Native states still store time in milliseconds. In 231 detected left and right impulse onsets, the largest timing error fell from 114 samples to one sample, and 179 onsets matched exactly.

Random Square and Random Triangle in Auto Pan and Filter Mod update on the same 64-frame grid as the other LFO waveforms. The slew limit is 200 bipolar units per second at 48 kHz. Isolated legacy captures yielded successive 15-bit random draws consistent with seeds tied to load time. APflex keeps repeatable random sequences so renders can be reproduced. Independently seeded runs can differ substantially even when the waveform and rate match.


On the same 542 programs, median waveform fidelity rose from 92.8% to 95.7% and the arithmetic mean from 78.3% to 80.4%. Programs without random LFOs reached a median of 97.5%. Programs using Free Stereo Delay reached a median of 94.5%, up from 79.6%. Across the full library, 394 programs averaged at least 80% and 144 averaged at least 99%. The supplied 1234 preset stayed at 86.0%.


## Comb modulation calibration in v0.2.11

CombP and CombM read the interpolated sequencer envelope directly. Comparing the unrounded target period schedules each 10 ms crossfade, while rounding the period selects the two integer taps. A fade can therefore consume its full interval when both endpoints round to the same tap. The next target change takes effect when the current fade completes. [Filter processing](../src/Engine.cpp) and [crossfade regression](../tests/EngineTest.cpp) cover the modulation and tap weights.

Four broadband probes at 48 kHz isolate the tap with Resonance at zero and Mix at 100%. The sine LFO residual fell from +0.8 dB to −97.6 dB, and the square LFO residual fell from −18.5 dB to −99.3 dB. The step-driven probe still has a residual of −22.3 dB, improved from −8.4 dB. The static probe's residual remains about −99.6 dB.

Across the same 542 programs, the waveform-score median rose from 95.7% to 96.7% and the arithmetic mean from 80.4% to 81.1%. Across 70 programs with an active CombP or CombM, the median rose from 86.0% to 95.8%. In the full library, 403 programs averaged at least 80% and 156 averaged at least 99%. The supplied 1234 preset averaged 99.93%, up from 86.03%, with individual scores of 99.96% at 120 BPM and 99.90% at 97 BPM.


## RingMod and cutoff range calibration in v0.2.12

RingMod updates the carrier frequency once every eight output frames. Both oscillator subsamples use the held frequency. During the first 64 frames, the normalized cutoff advances in eight-frame steps toward the first control interval's endpoint. The 200-point sine table and phase reset on wrap remain part of the carrier. [Carrier and filter processing](../src/Engine.cpp) and [modulation regression](../tests/EngineTest.cpp) cover these paths.

Filter modulation limits the combined Cutoff and modulation at the two 64-frame control-grid endpoints before interpolating. The frequency conversion still applies its own limit just below 16 kHz. BP2 BQ retains the previous interpolation because applying the new trajectory increased the error on its high-resonance Waterfall fixture. The parameter layout preserves exact Cutoff, modulation depth and rate, sequencer envelope settings, and step levels through FXP and FXB import and native state restoration. IDs, normalized mappings, and advertised intervals are preserved.

At 48 kHz, the median residual across 12 synthetic sine, ramp, and square LFO probes fell from −0.7 dB to −104.1 dB. Eleven additional settings routed through isolated RingMod reach a median residual of −109.0 dB. Across the 542 complete programs, median waveform fidelity rose from 96.7% to 97.6% and the arithmetic mean from 81.1% to 83.9%. The 44 RingMod programs reached a median of 97.3%, up from 84.1%. The 427 programs without random modulation reached a median of 98.8%. In the full library, 424 programs averaged at least 80% and 199 averaged at least 99%. The supplied 1234 preset remains at 99.93%.


## Band-pass modulation and comb resonance in v0.2.13

BP2 BQ and BP2 Fat place the peak boost and constant-peak band-pass gain in the biquad numerators. Peaking and Notch include their dry terms in the numerator as well. This keeps the section's output history consistent when modulation updates the coefficients. BP2 BQ now uses bounded control-grid endpoints throughout its sweep.

On the 48 kHz broadband probes, the isolated Waterfall filter residual fell from −11.3 dB to −55.5 dB. The two BP2 Fat sweep probes moved from +8.5 dB and +11.5 dB to −50.2 dB and −48.0 dB. In 36 isolated CombP and CombM impulse captures the feedback magnitude followed `0.99 × normalized resonance`, reaching 0.99 at maximum resonance. Host tail estimates include the measured comb feedback decay.

Across the same 542 programs, the waveform-score median rose from 97.57% to 97.82% and the arithmetic mean from 83.95% to 84.78%. Across both fixtures, 429 programs averaged at least 80% and 208 averaged at least 99%. Sewer reached 96.90%, Waterfall reached 99.56%, and TalkingViolin reached 98.38%. The 1234 preset remained at 99.93%.


## Resonant HQ filters in v0.3.0

LP2, BP2 and HP2 in the SVF and K20 families share a two-integrator core per channel. The SVF modes use a mild frequency-dependent damping correction and combine the taps at the output to match the measured responses. The K20 modes use a separate pole warp and scale damping with the band-pass gain. Bounding the integrator histories to ±1 controls the response to abrupt modulation and high input levels. BP2 MG HQ uses two weighted substeps of the existing four-stage feedback ladder. These modes refresh coefficients on the 16-frame filter clock. Selector 33 keeps its resonance-dependent band-pass gain inside the direct-form I recurrence, so the state tracks the scaled output during cutoff sweeps.

The 48 kHz isolated test includes sine and step modulation, broadband inputs, a 640 Hz sine at 0.7 amplitude, and an 887 Hz square at 0.35. Waveform residual here is the RMS difference divided by the RMS of the reference, converted to dB. More negative values indicate smaller differences.

| Isolated probe | v0.2.13 | v0.3.0 |
| --- | ---: | ---: |
| BP2 SVF HQ with sine LFO | −1.5 dB | −22.1 dB |
| BP2 K20 HQ at 96% Resonance | −4.8 dB | −32.0 dB |
| BP2 MG HQ at 96% Resonance | −3.2 dB | −25.9 dB |
| Selector 33 with step modulation | +8.7 dB | −77.6 dB |

All 28 additional static tests for the seven updated HQ modes improved. The median residual fell from −6.32 dB to −32.01 dB across held-out cutoff and resonance settings.

Across the same two fixtures and 542 programs, the waveform-score median rose from 97.82% to 97.89% and the arithmetic mean from 84.78% to 85.54%. The 20 programs that use an updated filter and have no random LFO rose from 78.81% to 97.55% median fidelity. Programs without random modulation overall reached a median of 98.99%. The supplied 1234 preset remained at 99.93%. These results describe the two test signals. Independent random LFO trajectories and some rapid LP2 Fat sweeps still produce material differences in the reference.


## Fat saturation and nonlinear filter calibration in v0.3.1

The three Fat modes use a linear response below a wet magnitude of 0.7. Above the knee, they use a parabola whose peak is unity at `1 + 6 × normalized resonance`. The curve continues through polarity reversal at sufficiently high drive. APflex retains its ±2 wet limit. LP2 SVF HQ also allows lower damping at the high end of Resonance. The state bounds introduced in v0.3.0 still apply.

Tube, Mech and Bit Red refresh their controls on the 16-frame filter clock. They derive a unit value `L = log(f / 80) / log(200)` from the calibrated Cutoff frequency clamped to 80–16000 Hz. Tube and Mech use `2L / (1 + L)` to determine their gain and knee. Tube follows a parabola above the knee and can reverse polarity at high drive. Mech stays piecewise linear. Bit Red uses `floor(16 − 15L)` as the exponent of its power-of-two quantizer.

The 48 kHz isolated tests include stepped 640 Hz sine and 887 Hz square levels, bipolar amplitude ramps, and moving cutoff. The table compares waveform RMS residual against the reference within the APflex wet range.

| Isolated probe | v0.3.0 | v0.3.1 |
| --- | ---: | ---: |
| LP2 Fat at 72% Resonance, level sweep | −13.0 dB | −104.2 dB |
| BP2 Fat at 72% Resonance, level sweep | −11.0 dB | −111.1 dB |
| HP2 Fat at 72% Resonance, level sweep | −26.3 dB | −114.3 dB |
| Driven Tempo Trem, isolated Mech | −8.9 dB | −123.7 dB |
| Scampering Interference, isolated Bit Red | −21.2 dB | −65.6 dB |

Across 542 programs, median waveform fidelity rose from 97.89% to 97.96% and the mean from 85.54% to 85.93%. The nine presets using Tube, Mech or Bit Red reached a median of 99.00%, up from 81.70%. Driven Tempo Trem reached 99.94% and Scampering Interference reached 97.84%. The two benchmark fixtures still expose substantial differences during some abrupt LP2 Fat cutoff sweeps and in programs with independent random modulation.


## Independent Stereo Delay rates in v0.3.2

In the original VST2, editing either Rate preserves the other Rate's exact stored value and display text. This held across 24 edits in Free and Sync at 48 kHz. APflex Init now assigns an explicit Straight feel to R Rate. Factory presets store the feel they previously inherited, so changing one Rate leaves the other independent. Preset imports already store explicit feels. Restoring an older state that lacks the right feel still selects Follow Left. An explicitly saved Follow Left selection retains its behaviour.

The echo line length is updated for the affected side in the next processing block. The current slot is read and written before the cursor wraps at the new length. This preserves existing contents when extending the line. Unwritten slots return silence after preparation, reset or re-enabling the effect. All storage is allocated before processing.

In the 3072 frames after each Rate edit, the median wet-relative waveform residual fell from +2.10 dB to −104.82 dB across 23 windows with a reference echo. One additional window had no reference echo. Small residuals remain in a few timing transitions. Both fixed-setting renders of all 542 benchmark programs matched v0.3.1 byte for byte, and the median waveform score remained 97.96%.

## Four-stage ladder filters in v0.3.3

LP4 and BP4 XP/MG HQ use the same held input for two consecutive ladder substeps. The pole warp uses twice the input sample rate. The LP4 output reads the fourth tap and the BP4 output reads tap 2 − 2 × tap 3 + tap 4 after the second substep. Each mode applies its calibrated output gain. The XP gain rises with Resonance. Coefficients refresh every 16 input frames. BP2 MG HQ keeps its weighted tap output. All existing mode selectors and preset parameters retain their values.

The 48 kHz broadband onset grid covers 23 Cutoff and Resonance settings per mode. The table shows the median of the relative RMS waveform residuals over frames 1024 through 2399. More negative values indicate smaller differences.

| Mode | v0.3.2 | v0.3.3 |
| --- | ---: | ---: |
| LP4 XP HQ | −12.48 dB | −19.63 dB |
| LP4 MG HQ | −16.16 dB | −25.43 dB |
| BP4 XP HQ | −9.60 dB | −24.10 dB |
| BP4 MG HQ | −10.22 dB | −24.67 dB |

Across the two 48 kHz fixtures and 542 distinct legacy programs, the median waveform score rose from 97.96% to 98.05% and the mean rose from 85.93% to 86.06%. Of the 26 programs that use the recalibrated modes, the median rose from 89.33% to 93.01%. Among the 17 of those programs without a random LFO, it rose from 93.60% to 96.86%. FiltrPlucks rose from 72.30% to 92.34%, AComplex from 82.44% to 93.69%, and Acid fell from 94.95% to 93.70%. The 516 other programs kept the same scores.

The DSP regression checks each mode's first 12 output samples against a reference render of a short alternating pulse at 75% Resonance. LP2 Fat under abrupt cutoff sweeps and LP2 SVF HQ at some high-resonance settings remain approximate.


## Two-pole ladder taps and level tests in v0.3.4

LP2 and HP2 XP/MG HQ now share the four-stage feedback ladder. LP2 reads the second tap after the second substep. HP2 reads input minus the feedback contribution and twice the first tap, plus the second tap. It combines the early and late readouts in a 1:3 ratio. Both modes refresh Cutoff every 16 input frames. The wet signal remains bounded, with mode-specific peak ceilings of ±4 for LP2 XP HQ and ±8 for HP2 XP HQ.

Before the four stages, the feedback-corrected input `x` passes through `x / sqrt(1 + (drive × x)^2)`. XP drive increases with the square of normalized Resonance, followed by its existing resonance-dependent output gain. The MG modes use separate drive curves. HP2 MG HQ needs a lighter drive curve than LP2 MG HQ because its direct high-pass term remains outside the saturating ladder.

The level test uses a 1125 Hz sine on the left and a square wave on the right, with six input amplitudes and six Cutoff/Resonance combinations per mode. The table shows median relative RMS waveform error across the six settings for selected amplitudes, measured over 4096 settled samples at 48 kHz. More negative values indicate smaller differences.

| Mode | Input peak | v0.3.3 | v0.3.4 |
| --- | ---: | ---: | ---: |
| LP2 XP HQ | 0.0075 | −11.70 dB | −29.36 dB |
| LP2 MG HQ | 0.4 | −0.01 dB | −14.57 dB |
| HP2 XP HQ | 0.4 | −3.48 dB | −14.82 dB |
| HP2 MG HQ | 0.4 | −16.90 dB | −25.04 dB |

The regression checks steady-state sine and square levels at both 0.0075 and 0.4 input amplitude. Sustained high-level LP2 XP HQ tones can still depart from the reference response at high Resonance.


The median across all 542 programs remained 98.05%, and the mean rose from 86.06% to 86.14%. The 13 programs using these four modes moved from 91.80% to 96.19% median. All 11 of those programs without random modulation improved. PAN Ray Pan rose from 73.39% to 96.24%, DoubleVerb rose from 91.80% to 95.28%, and MoldFilter fell from 67.70% to 66.61% on the two recorded fixtures.


## XP band-pass filters in v0.3.5

BP2 XP HQ replaces the parallel sections with two feedback-ladder substeps. The first interpolates the previous input by 0.16423. The two tap sets use separately calibrated weights. Subtracting the final ladder tap from each input to the weighted sum gives the readout zero DC gain. BP4 XP HQ retains the second difference of taps 2–4 after the second substep. Both modes refresh Cutoff every 16 input frames.

The feedback-corrected input uses the same bounded curve as the LP2 and HP2 ladder modes. With Resonance normalized to `r`, the drive is `1.65 × r` for BP2 XP HQ and `2.1 × r²` for BP4 XP HQ. The wet ceilings are ±8 for these two modes. This accommodates peaks above ±2 measured through the original plug-in's public interface. The available headroom is a safety bound, and the drive curve determines most of the response.

The independent 48 kHz multitone test uses three fixed settings and three Cutoff modulation settings per mode, with input peak bounds of 0.1, 0.42, and 0.8. The table shows median relative RMS waveform residual across all six settings for each level.

| Mode | Input peak bound | v0.3.4 | v0.3.5 |
| --- | ---: | ---: | ---: |
| BP2 XP HQ | 0.1 | −16.71 dB | −29.64 dB |
| BP2 XP HQ | 0.42 | −11.08 dB | −15.16 dB |
| BP2 XP HQ | 0.8 | −0.83 dB | −4.07 dB |
| BP4 XP HQ | 0.1 | −23.89 dB | −27.58 dB |
| BP4 XP HQ | 0.42 | −9.18 dB | −13.42 dB |
| BP4 XP HQ | 0.8 | +0.21 dB | −3.89 dB |

The DSP regression checks resonant BP2 XP HQ at a quiet input level and compares both modes' sustained square-wave peaks at amplitude 0.4. Some sustained high-level tones still have different phase and saturation from the reference.


Across all 542 legacy programs, median waveform fidelity rose from 98.05% to 98.15% and the mean rose from 86.14% to 86.24%. The 13 programs using these two modes rose from 88.50% to 89.52% median, and from 61.57% to 65.47% mean. Lazy Auto-Wah improved from 78.14% to 98.26% and SpiderDecay from 50.27% to 65.40%. DarkSpace fell from 6.05% to 5.40% on the recorded random modulation trajectory.


## Fourth-order high-pass filters in v0.3.6

HP4 XP HQ and HP4 MG HQ advance the shared four-stage feedback ladder twice per input frame and refresh Cutoff every 16 frames. Each mode subtracts a weighted sum of early and late taps from the current input. Expressing the taps relative to the final-stage blend makes the linear readout reject DC without attenuating the high-frequency feedthrough.

The internal drive scales with normalized Resonance, with slopes of 0.42 for XP and 0.055 for MG. HP4 XP HQ applies the existing XP output gain. Its wet ceiling is ±16 to accommodate the larger peaks observed in the reference. At 48 kHz, the reference reached 14.30 on a sustained square with a peak input of 1.05, Cutoff at 45.4%, and Resonance at 90%. APflex measured 12.10, up from 2.00 in v0.3.5.

The table reports median relative RMS waveform residuals. The onset grid covers 23 Cutoff and Resonance settings per mode at 48 kHz. The independent multitone tests use three fixed and three modulated settings per mode at 48 and 96 kHz. The table shows the 0.42 peak-bound window. More negative values indicate smaller differences.

| Mode | Probe | v0.3.5 | v0.3.6 |
| --- | --- | ---: | ---: |
| HP4 XP HQ | 48 kHz onset | −19.79 dB | −48.53 dB |
| HP4 MG HQ | 48 kHz onset | −25.82 dB | −51.38 dB |
| HP4 XP HQ | 48 kHz multitone | −10.18 dB | −10.62 dB |
| HP4 MG HQ | 48 kHz multitone | −17.87 dB | −29.17 dB |
| HP4 XP HQ | 96 kHz multitone | −9.24 dB | −11.26 dB |
| HP4 MG HQ | 96 kHz multitone | −19.47 dB | −33.56 dB |

A regression compares reference onset samples at both sample rates. Sustained high-level HP4 XP HQ tones can still differ in saturation and phase.


Across the two 48 kHz fixtures and 542 legacy programs, median waveform fidelity remained 98.15% and the mean remained 86.24%. HP Chops is the only program in this bank with an active HP4 selector. Its score moved from 7.67% to 7.93% against the recorded random modulation trajectory. The other 541 programs produced identical audio.


## Cutoff automation timing in v0.3.7

Automation and live Cutoff edits update the target of an approximately 10 ms linear ramp in legacy dial space. The ramp duration is `round(0.010 × sampleRate) − 1` frames. The engine interpolates between 64-frame endpoints. It spreads the final partial interval over a full interpolation segment. Filters continue to read the smoothed position on their existing coefficient clocks. A second edit retargets from the current interpolated value. Preparation, reset, filter re-enable and type changes initialize the ramp at the selected Cutoff.

The timing was recovered by solving the LP2 BQ recurrence against the original's output. A 48 kHz step from 89% to 3.5% stays at 89% for 16 frames, then moves by about 2.856 percentage points per 16 frames until the final 64-frame segment. An independent test replaces a rising target after 128 frames while the filter is still moving. The same ramp law applies at 96 kHz.

The table reports median relative RMS waveform residual over the five Cutoff edits at each of two settings per mode. More negative values indicate smaller differences.

| Mode | Sample rate | v0.3.6 | v0.3.7 |
| --- | ---: | ---: | ---: |
| LP2 BQ | 48 kHz | −4.13 dB | −95.81 dB |
| LP2 Fat | 48 kHz | −2.15 dB | −17.68 dB |
| LP2 SVF HQ | 48 kHz | −3.95 dB | −36.76 dB |
| RingMod | 96 kHz | +2.57 dB | −108.20 dB |

The regression verifies LP2 BQ during a fast retarget at each sample rate. The LP2 Fat loud-resonance test still shows large differences following an extreme downward Cutoff change. APflex bounds the LP2 Fat wet signal to ±2 in this case.


The full 48 kHz automation matrix covers all 34 stored selectors. The median residual fell from −3.20 dB to −37.69 dB across 340 windows, with 337 improving. At 96 kHz, 158 of 160 windows improved across 16 selectors, with the median falling from −0.47 dB to −70.80 dB. The largest regression was approximately 1.21 dB in a high-resonance LP4 XP HQ case. All 542 preset renders were sample-identical to v0.3.6 on both fixed-setting fixtures. The overall median waveform score on those fixtures was 98.15%.

## Oversampled state-variable filters in v0.3.8

LP2, BP2 and HP2 SVF HQ use two explicit integrator substeps with the input held constant. Each substep advances the low state, reads the high tap from the input minus low and damped band, then advances the band state. The engine averages the two values of the selected tap. Each channel stores its own states. The coefficient clock still advances every 16 host frames.

At small signal levels, the damping coefficient is twice one minus normalized Resonance. The paired substeps reproduce the measured onset and tap relationships. At higher levels, the low integrator gain falls with band energy and a cubic term damps the new band state. The states are bounded at ±3. The wet signal is bounded at ±4, allowing the peaks above ±2 measured in the reference. K20 HQ retains its separate topology.

The level regression checks the waveform at 99.2% Resonance and compares the loud square-wave peaks at 48 kHz. Measurements also cover isolated Cutoff retargeting at 48 and 96 kHz. LP2 Fat under extreme downward Cutoff changes remains one of the larger filter discrepancies.

The level comparison uses separate 1125 Hz sine and square inputs with six peak levels from 0.001 to 1.05. It covers eight Cutoff and Resonance settings per mode. The table shows median relative RMS residual. More negative values indicate smaller differences.

| Test | Windows | v0.3.7 | v0.3.8 |
| --- | ---: | ---: | ---: |
| LP2 SVF HQ levels at 48 kHz | 96 | −13.53 dB | −29.66 dB |
| BP2 SVF HQ levels at 48 kHz | 96 | −14.01 dB | −30.56 dB |
| HP2 SVF HQ levels at 48 kHz | 96 | −14.01 dB | −27.96 dB |
| Cutoff automation at 48 kHz | 30 | −37.86 dB | −44.95 dB |
| Cutoff automation at 96 kHz | 10 | −44.10 dB | −51.63 dB |

Across 288 level windows, 283 improved. A square-wave HP2 window moved from −52.88 dB to −42.90 dB. At full Resonance, one very quiet BP2 sine window worsened from −6.85 dB to −0.88 dB. Before that input started, the reference produced peaks around 0.00018 with a silent input. The new filter starts from zero on reset.

Across the two 48 kHz preset fixtures, the 13 deterministic presets with an active SVF HQ mode improved from a mean waveform score of 86.93% to 96.69%. RiderFilter moved from 31.03% to 91.87%, Q-tronic from 27.80% to 81.56%, and Odd Organism from 84.21% to 94.27%. All 526 programs with no active SVF HQ mode produced identical audio. The mean across all 542 programs was 86.54%, compared with 86.24% in v0.3.7. The median was 98.17%.

## LP2 Fat history during Cutoff changes in v0.3.9

LP2 Fat uses two direct-form II sections. The engine multiplies the input by both section gains before it enters the first section. Each section then applies the numerator `1 + 2z⁻¹ + z⁻²` to its all-pole state. This preserves the gain of earlier inputs when the coefficients change every 16 frames. The original measurements used individual impulses at each input frame around multiple Cutoff update boundaries. The very first response sample gave the expected product of the two section gains. Impulses before an update distinguished the state recurrence and the location of that gain within the cascade.

On the isolated Cutoff automation fixture, all ten windows improved at 48 kHz and all ten improved at 96 kHz. The median relative RMS residual went from −17.68 dB to −96.12 dB at 48 kHz and from −14.89 dB to −88.55 dB at 96 kHz.

Across the two 48 kHz preset fixtures, the 29 deterministic presets with an active LP2 Fat mode improved from a mean waveform score of 87.23% to 97.48%. Deep Space rose from 26.23% to 99.30%, Fastdrops from 61.60% to 99.47%, and Firestick from 63.23% to 98.81%. The 502 presets without an active LP2 Fat mode produced identical audio. The overall median across all 542 programs is 98.35%, and the mean is 87.09%. The median across the 427 deterministic programs is 99.09%.

The resonance-dependent Fat curve can reverse polarity at very high drive. During the most extreme automation sweep the reference produced a transient of roughly 97 times full scale. APflex limits the wet output to ±2. The audit reports residuals against the raw recording and against the recording bounded to this range.

## BP2 MG HQ at high resonance in v0.3.10

BP2 MG HQ advances a four-stage feedback ladder twice per input sample. The band-pass output is the weighted sum of the substep taps. The first substep blends the previous input with the current input. The mode uses a calibrated pole coefficient and resonance feedback. Each stage divides its state increment by the square root of one plus a constant times the squared stage input. The readout still uses the trapezoidal stage output. This preserves most of the small-signal response and matches the measured frequency shift and damping at higher input levels. The wet limit is ±4, which accommodates the measured sine peak of about 3.87.

The high-resonance regression compares sample values and wet peaks using a 553 Hz sine and a 633 Hz square wave at 48 kHz. At a normalized Cutoff of 0.24 and full Resonance, the relative RMS residual on the loudest stereo burst improves from −0.63 dB to −34.02 dB. The isolated FiltrEchos filter improves from 35.70% to 95.50% on the longer noise and tone fixture. With all preset stages active, the same fixture improves from 51.07% to 97.17%.

Across the seven fixed settings and 84 channel windows per rate, the median residual improves from −23.15 dB to −33.85 dB at 48 kHz and from −22.09 dB to −32.17 dB at 96 kHz. One low-frequency sine window far below the selected cutoff moves from −39.14 dB to −25.15 dB at 48 kHz. Its reference peak is about 0.039.

Across the two 48 kHz bank fixtures, FiltrEchos rises from 67.95% to 79.66%. The other 541 programs produce identical audio on both fixtures. The 542-program mean is 87.11% and the median is 98.35%. On the full-rate triangle and transient fixture, the isolated filter still reaches only 64.51%. The largest remaining error on that fixture occurs in the final 8,192 frames of the dry input. These figures describe the recorded signals and settings.

## Triplet pattern timing in v0.3.11

The sequencer uses a double-precision two-thirds multiplier for triplet Pattern Timing. It selects the new cycle at a control endpoint that falls on an integer pattern position within PPQ roundoff. The Gate, Auto Pan and Filter Mod paths use the same 64-frame control grid. Cutoff coefficients retain their own update clock. The stored pattern divisions and sync rates use their existing mappings.

At 120 BPM, a half-bar triplet in 4/4 lasts exactly 32,000 frames. A single-precision multiplier made the prior endpoint land just before the next cycle, so the interpolation moved 64 frames late at coincident pattern and grid boundaries. A stereo-noise probe recovers the Cutoff trajectory using LP2 BQ with the same Filter Mod pattern as FiltrEchos. Across 8,191 coefficient holds, 28 exceeded 1 Hz absolute error in v0.3.10. All were within 0.03 Hz in v0.3.11. The DSP regression checks the same triplet duration with two host block sizes.

On the full-rate triangle and transient fixture, the isolated FiltrEchos filter improves from 64.51% to 95.90%. With all effects enabled, it improves from 65.49% to 96.16%.

Across the two 48 kHz bank fixtures, FiltrEchos rises from 79.66% to 94.82%. On the 120 BPM fixture it rises from 65.88% to 96.22%. Tamales rises from 86.30% to 99.93%, and Extremebeat from 92.25% to 99.80%. The median across all 542 programs is 98.41% and the mean is 87.21%. The median and mean across the 427 programs without random LFOs are 99.14% and 98.06%.

## K20 HQ coefficient interpolation in v0.3.12

LP2, BP2 and HP2 K20 HQ share a two-integrator filter. The pole coefficient is the nominal tangent coefficient multiplied by its pole gain and the band-pass readout gain. The damping is the normalized resonance loss scaled by the same readout gain. This measured relationship brings the high-cutoff response closer to the original.

Each new target enters a 16-frame coefficient ramp. Readout gain, pole and damping move together during the ramp. Filter reset, re-enable and type changes initialize the first target directly. Filter Mod and the manual Cutoff ramp still provide the target position. Independent impulses distinguish the 16-frame coefficient ramp from a coefficient jump. A separate stereo impulse at 16 kHz Cutoff checks the HP2 pole and readout.

At 48 kHz, the isolated Stutterer filter with a stereo-noise input improves from 87.55% to 97.52% at 97 BPM and from 86.63% to 96.70% at 120 BPM. The same test with BP2 K20 HQ from WahBubble improves from 62.97% to 95.33%. The measurement uses each preset's Cutoff and Filter Mod settings with the downstream effects bypassed. At 96 kHz, the 97 BPM Stutterer probe moves from 97.26% to 99.55% and WahBubble moves from 76.13% to 97.74%. Across 20 independent automation windows at 48 kHz, the median relative RMS residual drops from −24.98 dB to −47.39 dB.

Across the two 48 kHz bank fixtures, Stutterer improves from 75.50% to 89.22%, WahBubble from 80.37% to 97.17%, and Bad Sci-Fi from 87.11% to 91.33%. All 534 programs with no active K20 HQ filter produce identical audio on both fixtures. The overall median is 98.41% and the mean is 87.28%. The 427 programs without random LFOs reach a median of 99.14% and a mean of 98.15%. Large signals at high resonance can still differ because the K20 state bounds and wet ceiling limit the measured response.


## SVF HQ timing and feedback in v0.4.0

LP2, BP2 and HP2 SVF HQ move from the previous coefficient pair toward the new pole and damping targets over eight host frames. The first pair after a reset or filter change applies immediately. Both integrator substeps use the interpolated pair from the current host frame. The [Cutoff ramp regression](../tests/EngineTest.cpp) checks the first sample of five independent band-pass impulse responses during a Cutoff edit at 48 kHz.

Each substep uses the previous band state to slow the low integrator at high levels and calculate cubic feedback with a soft knee. This feedback shapes the high tap directly and affects the new band state through the integration step. The nonlinear feedback grows with Resonance. The [SVF kernel](../src/Engine.cpp) still keeps independent left and right states and preserves the measured wet headroom.


| Reference probe | Cases | v0.3.12 median RMS residual | v0.4.0 median RMS residual |
| --- | ---: | ---: | ---: |
| 48 kHz sine and square windows | 144 | −29.08 dB | −34.11 dB |
| 48 kHz Cutoff automation windows | 20 | −44.95 dB | −51.08 dB |
| 96 kHz Cutoff automation windows | 10 | −51.63 dB | −52.94 dB |

On the 48 kHz stereo-noise probe with Q-tronic modulation at 97 BPM, the isolated LP2 SVF HQ score rises from 88.65% to 95.01%. BP2 rises from 88.08% to 94.80%, and HP2 from 86.53% to 94.89%. RiderFilter's isolated LP2 response at 120 BPM improves from 94.94% to 96.72%.

Across both bank fixtures, Q-tronic improves from 81.56% to 85.29% and RiderFilter from 91.87% to 94.84%. Odd Organism moves from 94.27% to 94.07%. The 13 presets with active SVF HQ and no random LFO average 97.22%, compared with 96.69% in v0.3.12. All 526 programs with no active SVF HQ render identically. Across all 542 programs, the median is 98.41% and the mean is 87.29%. The 427 programs without random LFOs reach a median of 99.14% and a mean of 98.17%. The remaining errors depend on the stimulus, including the input level and random modulation trajectory.

## Host parameter strings in v0.4.1

The [parameter layout](../src/Processor.cpp) gives VST3 hosts a formatted value and a separate unit field. FL Studio combines them in its hint bar. CLAP includes the suffix in its value string, and the APflex editor includes units in both formats. The [format test](../tests/FormatTest.cpp) checks the VST3 value strings and unit metadata for Cutoff and Filter Mod Depth.

## CamelSpace random LFO measurements

The supplied Windows VST2 render matches the 15-bit output of the Microsoft C runtime linear congruential generator. Update the state as `state = (214013 × state + 2531011) mod 2³²` and take `draw = (state >> 16) & 32767`. Positive rightward Auto Pan follows `1 − 2 × draw / 32767`. Positive Filter Mod movement toward higher Cutoff follows `2 × draw / 32767 − 1`. The output cannot distinguish the two possible values of the top bit of the internal state.

Auto Pan tests recovered the first state by enumerating the missing low bits and testing consecutive held levels. Four levels identified the candidate state, which predicted all 240 held-out levels across four free-running Random Square captures. Two tempo-synced captures yielded another 38 matching held-out levels. Random Triangle joins consecutive target levels with a ramp. An independent LP2 BQ probe recovered all 256 Filter Mod Random Square draws from the measured Cutoff.

The recovered seeds matched the Windows guest Unix time in whole seconds at instance creation. A separate Auto Pan run inserted delays between VSTPluginMain, opening the instance, loading the preset, and starting playback. Its recovered seed matched the VSTPluginMain call, seven seconds before the first audio block. Three additional captures with both modules enabled matched 352 draws from one shared stream. At equal tested rates, Auto Pan draws first on each shared half-cycle boundary.

APflex v0.4.7 implements that generator in [Engine::updateRandomLfo](../src/Engine.cpp). The unsigned recurrence is the same on Windows, Linux, and macOS. Each processor instance owns its stream and initializes its seed from Unix time in whole seconds off the audio thread. Presets and state files retain the existing schema. A host DSP reset restores the instance's initial seed. The processor's seeded constructor supports repeatable reference renders and test hosts. Matching a specific render also requires matching the transport clock and control history.

At 48 kHz and 120 BPM, the same-seed Random Square Auto Pan probe exceeds 99.99997% in the window from frame 131072 through the end of each take. The three takes cover continuous playback, a backward seek and a forward seek. The [DSP regression](../tests/EngineTest.cpp) checks measured samples on both sides of each seek and repeats each take after resetting the engine.

## Free Stereo Delay sample precision in v0.4.2

Free delay Rate parameters convert between a physical time in milliseconds and a normalized host parameter. The [parameter layout](../src/Processor.cpp) now uses double precision for the logarithm and power operations of that conversion. The parameter interface stores floats and the delay line continues to use the whole sample length selected by truncation.

For Hyperrings at 48 kHz the legacy positions convert to approximately 33799.995 and 16619.993 samples. The previous parameter round trip moved both values just above their next integer. The [format test](../tests/FormatTest.cpp) sets both times through CLAP and checks that a stereo impulse returns at samples 33799 and 16619. On a longer reference probe, aligning both first echoes raises the full effect-chain score from 85.19% to 99.73%.

Across the two 48 kHz bank fixtures, the delay correction raises Hyperrings from 85.87% to 99.92%. Big Solo improves from 96.89% to 97.48%, and Rich Ensemble moves from 85.69% to 85.59% in single renders with independent random LFOs.


## BP4 MG HQ damping and headroom in v0.4.2

The [four-stage ladder](../src/Engine.cpp) adjusts the pole and feedback for BP4 MG HQ and slows stage-state updates with a level-dependent term. The wet ceiling rises to ±4. A 48 kHz sine sweep from 45 Hz to 17 kHz at 94% Resonance measured a peak of 3.20 in CamelSpace. The original APflex ceiling held the same probe at 2.00. The [headroom regression](../tests/EngineTest.cpp) checks the peak and eight output samples against that sweep.

Over the independent sweep fixture at that setting, the waveform score rises from 38.22% to 83.93%. A separate modulated probe at 107 BPM and 94% Resonance improves from 82.43% to 94.88%. On the longer PilotFilter probe at 97 BPM with the other effects bypassed, BP4 MG HQ improves from 79.57% to 95.14%. The full PilotFilter chain on that signal improves from 80.94% to 95.30%.

Across the two 48 kHz bank fixtures, PilotFilter improves from 81.85% to 92.43%. The four BP4 MG HQ programs without random LFOs average 94.79%, compared with 91.82% in v0.4.1. The filter and delay updates together affect 10 distinct programs. The overall median is 98.43% and the mean is 87.34%. For the 427 programs without random LFOs, the median is 99.16% and the mean is 98.23%. GrainCut remains the lowest-scoring program in that group at 81.90%.

## HP2 XP HQ readout in v0.4.3

The [HP2 XP HQ kernel](../src/Engine.cpp) adjusts the mix of the early and late high-pass taps as normalized Cutoff rises. The correction combines the direct path and differences between ladder stage taps. Those differences reject DC in the linear response. The transition begins at a tangent coefficient of 0.15 and reaches full strength at 0.37. The pass also applies a small pole warp, feedback correction and early-substep input interpolation. Both substeps still use the existing 16-frame coefficient clock and resonance-dependent drive.

A stereo impulse of peak 0.002 was rendered at four Cutoff positions near the top of the dial and four Resonance settings. The median waveform score across the 16 cases at each rate is shown below. The [DSP regression](../tests/EngineTest.cpp) checks the first 12 samples at 16 kHz Cutoff and 71.5% Resonance.

| Sample rate | v0.4.2 median score | v0.4.3 median score |
| --- | ---: | ---: |
| 44.1 kHz | 46.28% | 94.04% |
| 48 kHz | 57.22% | 94.94% |
| 96 kHz | 90.56% | 92.90% |

GrainCut improves from 81.90% to 93.09% on the two bank fixtures. Its isolated filter improves from 63.93% to 85.58% on a separate long 48 kHz render at 97 BPM. The other 541 programs render identically on the bank fixtures. The overall median is 98.43% and the mean is 87.36%. The 427 programs without random LFOs reach a median of 99.16% and a mean of 98.25%. Loud impulses at high Cutoff and high Resonance can still differ substantially. The corrected tap mix accounts for the linear response and retains the existing drive model.

## SVF HQ decay at maximum Resonance in v0.4.4

The [SVF coefficient update](../src/Engine.cpp) uses a minimum linear damping coefficient of 0.0002. CamelSpace's impulse envelopes at 100% Resonance imply this small loss even after the level-dependent feedback contribution becomes negligible. The minimum applies to the low-pass, band-pass and high-pass taps of the shared SVF core. At lower Resonance, the existing relationship between the dial and damping applies.

The [decay regression](../tests/EngineTest.cpp) measures the RMS ratio between two 1024-frame windows after an impulse at 48 kHz and 100% Resonance. The original LP2 and BP2 SVF HQ ratios from frames 4096 and 65536 are respectively 0.4194 and 0.4273. The captured stimulus reaches a peak of 0.28. Across the measured decay windows, the median absolute level error falls from 2.92 to 0.07 dB at 48 kHz and from 2.57 to 0.05 dB at 96 kHz. On a longer Q-tronic triangle and transient probe at 120 BPM with the full effect chain, the score for the window after the input stops improves from 18.13% to 89.62%.

On the two 48 kHz bank fixtures, Q-tronic improves from 85.29% to 92.20% and RiderFilter from 94.84% to 97.89%. SirenCall moves from 46.97% to 51.15% on the independently seeded renders. The other 539 programs are sample-identical. The overall median is 98.43% and the mean is 87.39%. For the 427 programs without random LFOs, the median is 99.16% and the mean is 98.28%.


## BP4 XP HQ readout in v0.4.5

The [BP4 XP HQ kernel](../src/Engine.cpp) progressively adjusts how the early and late readouts combine at high Cutoff. The correction starts at a tangent coefficient of 0.17 and reaches full strength at 0.35. The first substep blends in a fraction of the preceding input. The readout combines the two band-pass taps and differences between stage outputs, keeping the linear response at zero gain for DC. The modified feedback and stage damping shape the response near resonance. The existing 16-frame coefficient clock supplies the Cutoff target.

The median waveform score on quiet impulses at four high Cutoff positions and four Resonance settings rises from 42.17% to 84.00% at 44.1 kHz, from 49.81% to 85.23% at 48 kHz, and from 82.61% to 90.67% at 96 kHz. The [DSP regression](../tests/EngineTest.cpp) checks the first 12 samples at 16 kHz Cutoff and 39.5% Resonance. In a separate stereo-noise and tones probe at 97 BPM, the isolated Pendulum filter improves from 77.30% to 95.57% and the full effect chain rises from 84.85% to 96.35%.

On the two 48 kHz preset fixtures, Pendulum improves from 88.51% to 94.90%. The overall median is 98.43% and the mean is 87.40%. Across the 427 programs without random LFOs, the median is 99.16% and the mean is 98.29%. The other observed output change is Glassworks, whose independently drawn random modulation dominates the waveform residual. The remaining 540 programs reproduce the v0.4.4 samples exactly.

## Flanger Rate precision in v0.4.6

OilTank stores a normalized Flanger Rate of about 0.058132652, or 0.4650612 Hz on the 0–8 Hz parameter range. Earlier releases rounded that value to 0.47 Hz when setting the processor parameter. The resulting phase drift moved the wet taps over time and accumulated through the feedback path. The [parameter layout](../src/Processor.cpp) now clamps the exact input and retains the published 0.01 Hz automation interval. The parameter ID and state schema are unchanged. The [CLAP format test](../tests/FormatTest.cpp) exercises the fractional value through host automation.

In a 131,072-frame stereo noise and tones render at 48 kHz and 97 BPM, isolating the Flanger improves the sample-aligned score from 43.87% to 99.75%. With the complete OilTank effect chain, the score rises from 60.88% to 91.11%. In the same render the filter-only branch scores 91.24% and contributes most of the remaining error.

On the two 48 kHz bank fixtures, OilTank improves from 89.52% to 96.67%, Dry Gin from 90.59% to 99.86%, and Virus from 90.59% to 96.22%. The overall median is 98.60% and the mean is 87.49%. Across the 427 programs without random LFOs, the median is 99.42% and the mean is 98.40%. The v0.4.5 outputs remain sample-identical for 437 of the 542 unique programs.

## HP2 K20 HQ driven headroom in v0.4.8

The [HP2 K20 HQ kernel](../src/Engine.cpp) allows each integrator history to reach a magnitude of two through 60% Resonance. The limit tapers to one at 80% Resonance and above. The wet-output ceiling stays at two. At 48 kHz with 12,020 Hz Cutoff and 41% Resonance, a stereo 553 Hz sine and 633 Hz square with 0.65 peak improve from 74.13% to about 96.21%. The [DSP regression](../tests/EngineTest.cpp) checks four of the measured square-wave transitions.

At 48 kHz and 97 BPM, the isolated Stutterer filter improves from 91.60% to 93.28% on the measured stereo tones and noise. Doubling the input raises the score from 70.42% to 84.60%. Using the original full preset at the original stimulus level gives 93.21% to 93.40%. The seven other K20 HQ bank programs render sample-identically under the same settings and seeds in this probe.

The [CLAP format test](../tests/FormatTest.cpp) constructs an ordinary plug-in instance through the host factory and matches three successive Random Square levels from its creation-time seed. Its settings reproduce the reference's isolated free-running Auto Pan capture at 4 Hz, 80% Depth, and 48 kHz. The matched-seed preset comparisons use the seeds observed at VST2 instance creation and retain the preset's modulation settings and timing.

In the 48 kHz tones and noise fixture at 97 BPM, the bank reaches a median of 99.32% and mean of 97.95%. The 115 programs with random LFOs use the seeds recorded at VST2 creation and reach a median of 98.51% and mean of 96.12%. The 427 programs without random LFOs reach a median of 99.46% and mean of 98.44%.

Separate probes retain the original LFO settings for SandHz, Glassworks, Space Robots, and HollowHills and simplify the audio path to expose the modulation. Nine probes over 97 and 120 BPM reach 99.9894% to 99.99998%. SandHz also matches with both random generators active through the isolated Auto Pan and Filter Mod measurements. These probes localize the large full-preset differences to other parts of the signal path.

## BP2 K20 HQ driven resonance in v0.4.9

The [band-pass state update](../src/Engine.cpp) introduces cubic damping and additional integrator headroom between 96% and 100% Resonance. The correction scales down as the tangent Cutoff coefficient rises from 0.18 to 0.36. The band-pass tap controls the damping of the first integrator. The low tap controls the second.

On the 97 BPM WahBubble probe at 48 kHz, the isolated band-pass score improves from 70.57% to 89.53% at nominal input and from 80.09% to 91.63% at quarter input. The full preset rises from 83.99% to 94.60% at nominal input. In the independent 96 kHz sweep, the isolated filter rises from 97.74% to 97.82%. At 48 kHz, 1,278 Hz Cutoff, and 100% Resonance, a 0.65-peak stereo sine and square probe rises from 32.79% to 94.02%. The [DSP regression](../tests/EngineTest.cpp) checks five of the measured square-wave samples at that setting.

The 97 BPM bank fixture also exercises quieter passages. On that signal the WahBubble score moves from 97.3175% to 97.3165%, and matched-seed DeepRez moves from 95.5449% to 95.5486%. The overall 542-program and 115-program matched-seed medians round to 99.32% and 98.51% respectively.

## LP4 XP HQ resonance in v0.4.10

The [LP4 XP HQ readout](../src/Engine.cpp) adjusts the feedback, internal damping, and substep readout at low and moderate Cutoff. The amount ramps from zero at 92% Resonance to full at 95%. It fades across tangent Cutoff coefficients from 0.10 to 0.18. The two ladder steps retain the same input. A fraction of the difference between their output taps advances the resonant low-pass readout.

On the 48 kHz, 97 BPM bank fixture using the original settings and measured seeds, SandHz rises from 27.57% to 78.15%, HollowHills from 58.65% to 90.64%, and PonicBlurp from 88.96% to 97.02%. FiltrPlucks rises from 90.37% to 95.67%, and DrippySpace from 94.31% to 98.03%.

Independent stereo sine and square tests exercise three Cutoff settings, three Resonance settings, and four input levels at each sample rate. The median rises from 93.24% to 96.32% at 48 kHz and from 91.32% to 96.41% at 96 kHz. Of 72 test windows, 59 improve and 13 decrease by at most 0.85 percentage points. The [DSP regression](../tests/EngineTest.cpp) checks measured samples at 610 Hz and 100% Resonance at both rates.

In the 97 BPM bank fixture, the median is 99.32% and the mean rises from 97.95% to 98.13%. Across the 115 programs with active random LFOs, the matched-seed median is 98.51% and the mean rises from 96.12% to 96.91%.

## BP4 XP HQ resonance in v0.5.0

The [band-pass ladder](../src/Engine.cpp) shifts damping from the feedback input to the four stage updates. The correction increases linearly from 96% to 100% Resonance and fades out as the tangent coefficient rises from 0.06 to 0.09. The readout extrapolates the second band-pass tap by up to one quarter of the difference between substeps. The [driven resonance test](../tests/EngineTest.cpp) compares the square-wave output with measured samples at 610 Hz Cutoff and full Resonance.

The stereo test pairs a 553 Hz sine with a 633 Hz square. It covers Cutoff at 610, 1278.1 and 3390 Hz, Resonance at 94%, 95.5% and 100%, and four peak levels from 0.0075 to 0.65. Across 72 windows, 19 scores improve and 53 stay equal, including scores at the zero floor. Median agreement rises from 75.70% to 81.63% at 48 kHz and from 74.59% to 82.55% at 96 kHz.

At 48 kHz and 97 BPM, Glassworks rises from 50.41% to 58.95% with the reference instance seed 1797155182. The remaining error is substantial. The bank mean reaches 98.15% across 542 programs and 96.99% across 115 programs with active random LFOs. The scores compare every 32nd stereo frame starting at frame 3 over 131072 frames in the matched-seed group.

## BP4 XP HQ cutoff sweep in v0.5.1

The [band-pass ladder](../src/Engine.cpp) tapers the full-resonance damping correction across tangent coefficients from 0.07 to 0.10. The tap now extrapolates the second substep by up to one tenth of the inter-substep difference. With both instances initialized from the captured CamelSpace seed, waveform agreement rises from 61.99% to 64.07% for the isolated Glassworks filter and from 58.95% to 59.02% for the full program. The filter-only and full-preset renders use their respective captured seeds.

Independent CamelSpace captures pair a 553 Hz sine and a 633 Hz square at 850, 1790, and 2950 Hz Cutoff, at 48 and 96 kHz. At full Resonance, 21 of 24 windows improve and three lose at most 0.87 percentage points. The mean waveform score rises from 76.30% to 76.85%. The other 48 windows exercise 94% and 95.5% Resonance and produce identical audio.

## Driven BP4 XP HQ response in v0.5.2

The [band-pass ladder](../src/Engine.cpp) reduces input saturation and adds damping at each stage. The correction peaks at 97% Resonance, fades to zero at 90% and 100%, and tapers across tangent coefficients from 0.145 to 0.17. Small adjustments to feedback, the integration coefficient, and the weighting of the two band-pass substeps accompany the redistribution of damping.

Independent CamelSpace captures at 48 and 96 kHz cover a sine, square, saw, triangle, white noise, and pink noise. The Cutoff settings are 1100, 2050, and 3900 Hz. At 97% Resonance, mean waveform agreement across 72 windows rises from 72.64% to 74.35%. The 51 improvements include all six loud white-noise and all six loud pink-noise windows. Their mean scores rise from 33.90% to 37.09% and from 46.76% to 50.99%, respectively. Twenty-one windows score lower, with a maximum decrease of 5.75 percentage points. At 65% and 100% Resonance, the measured output is sample-identical to v0.5.1.

## Filter routing and driven HP4 XP HQ in v0.5.3

The *CamelSpace Version 1.1 User Manual* by Paul Sellars (Camel Audio, 2005) describes filter selection, wet and dry Mix, and LFO modulation on pages 13–15. Pages 19–21 describe independent sequencer routing, numerical pattern playback order per destination, and the practical sweep range obtained with Cutoff at the midpoint and Depth at 100%. The Filter example explicitly enables the filter and its modulation module and selects SEQ. APflex applies these three changes in [Processor::setRoute](../src/Processor.cpp) when enabling that destination in the editor. The manual describes the early filter menu. The later HQ filter kernels are characterized using rendered reference audio.

The [HP4 XP HQ readout](../src/Engine.cpp) adds a weighted difference of the cascade taps on driven samples. The correction ramps in as absolute input rises from 0.10 to 0.26 and as Resonance rises from 65% to 90%. The adjustment retains DC rejection in the linear response.

Independent noise and multitone captures at 48 and 96 kHz cover three fixed and three modulated settings per rate. Loud multitone mean waveform agreement rises from 31.14% to 37.18%, with ten improvements and two sample-identical windows. All 12 quiet multitone windows are sample-identical. Across all 48 windows the mean rises from 65.57% to 67.37%. Seven windows score lower, with a maximum decrease of 3.70 percentage points.

## Full-resonance BP4 XP HQ in v0.5.4

The [public Xpander model in SST Filters](https://github.com/surge-synthesizer/sst-filters/blob/main/include/sst/filters/OBXDFilter.h) uses the same relative BP4 tap weights of 1, -2, and 1 already used by APflex. The revised [APflex ladder](../src/Engine.cpp) retains those tap weights. It changes the drive distribution, feedback, step size, and relative weighting of the two substeps. The correction ramps between 98% and 100% Resonance and between input magnitudes 0.13 and 0.29. The amount fades as the cutoff tangent coefficient rises from 0.145 to 0.17. The coefficients were evaluated against rendered CamelSpace audio.

Independent reference captures at 48 and 96 kHz cover six waveforms and noise types at three cutoff positions expressed in Hz (720, 1520, and 2780). At 100% Resonance and a nominal peak of 0.57, mean waveform agreement rises from 31.47% to 34.90% across 36 windows. The sine mean rises from 28.67% to 41.02%, and the white-noise mean rises from 20.53% to 23.44%. The pink-noise mean rounds to 22.06% in both versions. Twenty-nine windows improve, seven score lower, and the largest decrease is 1.73 percentage points. The matched-seed full Glassworks preset still rounds to 59.02% on the previous bank fixture.

## Low-cutoff BP4 XP HQ decay in v0.5.5

The ladder applies a pole frequency correction near the bottom of the Cutoff dial. The correction fades between tangent coefficients 0.0055 and 0.0105 and ramps in from 94% to 97% Resonance. The correction increases as the absolute input magnitude rises from 0.07 to 0.31. During free decay, only the smaller correction remains. This reduces frequency drift during the ring without extending its decay through additional feedback.

A 48 kHz reference capture drives CamelSpace with 220 Hz saw and square waves at a nominal peak of 0.6 before switching to silence. At 160 Hz Cutoff and 100% Resonance, sample agreement in the first 395 ms of decay rises from 22.26% to 32.57% for saw and from 2.62% to 9.32% for square. Agreement is 100 × (1 − relative RMS error), where the error is the sample difference and the denominator is the reference RMS in the same window. In the first decay window at 80 Hz and 100% Resonance, saw agreement drops by 2.29 percentage points and square agreement rises by 3.83 points. The final-second level at 160 Hz remains 1.41 dB above CamelSpace for saw and 1.11 dB above for square.

A separate capture covers 216 windows at 48 and 96 kHz, with Cutoff at 120, 230, and 460 Hz and Resonance at 65%, 97%, and 100%. The inputs are sine, square, saw, triangle, white noise, and pink noise at two nominal peak levels (0.06 and 0.57). With the score floored at zero, mean agreement rises from 78.94% to 79.60% across the capture and from 72.80% to 73.78% across the 144 high-resonance windows. The largest decrease is 2.29 percentage points for a triangle wave at 96 kHz, 460 Hz Cutoff, and 100% Resonance. The complete preset bank was outside the scope of this measurement.

## Driven BP4 XP HQ readout in v0.5.6

The BP4 XP HQ ladder measures mean absolute signal level before the output correction with a 40 Hz envelope follower. Above 98% Resonance, the readout increases the relative contribution of the first of its two substeps as the band level rises from 0.263 to 0.427. The cutoff weight peaks at tangent coefficient 0.252 and fades to zero at 0.170 and 0.554. The correction operates on the output taps and leaves the state update equations intact. [Implementation](../src/Engine.cpp) · [Driven readout regression](../tests/EngineTest.cpp)

Across 224 full-resonance test windows at 48 and 96 kHz, mean waveform agreement rises from 43.45% to 44.04%. The windows cover eight waveform or noise types, two levels per capture, and Cutoff positions from 2.7 to 14.5 kHz. Forty windows improve and three score lower. The largest decrease is 0.04 percentage points. The held-out sine, triangle, pink noise, and two-tone windows rise from 56.10% to 56.43%. The largest gain is for a 640 Hz saw with nominal peak 0.11 and Cutoff at 7 kHz, which rises from 69.51% to 88.51%. All 224 corresponding windows at 97% Resonance are sample-identical between versions. The updated score measures BP4 XP HQ with the other effects disabled.

The measured CamelSpace period doubling remains a DSP difference. Experimental increases in feedback produced additional resonances on smooth inputs in reference comparisons.

## BP4 XP HQ near peak resonance in v0.5.7

The [band-pass readout](../src/Engine.cpp) introduces a second weighting curve from 94% to 97% Resonance. Above 98% it crossfades into the full-resonance response. The extra contribution peaks at tangent coefficient 0.299 and fades to zero at 0.228 and 0.575. The 40 Hz envelope follower controls the amount over the range 0.0465 to 0.202.

At 97% Resonance, mean BP4 XP HQ waveform agreement rises from 59.76% to 60.60% across 224 windows at 48 and 96 kHz. Forty-three improve and six score lower. A 250 Hz square at 48 kHz with 9.4 kHz Cutoff rises from 47.70% to 74.08%. The largest decrease is 1.12 percentage points for a saw at 96 kHz with 14.5 kHz Cutoff. Across 112 held-out sine, triangle, pink noise and two-tone windows, the mean rises from 72.81% to 73.09%. All full-resonance renders match v0.5.6 sample for sample. The period doubling observed in CamelSpace remains a difference.

## BP4 XP HQ upper band in v0.5.8

The [ladder readout](../src/Engine.cpp) adds differences between stage outputs and substeps above 98% Resonance. This preserves rejection of constant signals. The extra weight peaks at tangent coefficient 0.32 and fades to zero at 0.22 and 0.58. The envelope follower brings in the correction between levels 0.07 and 0.25.

Across 224 full-resonance BP4 XP HQ windows at 48 and 96 kHz, mean absolute level error falls from 3.21 to 2.99 dB. Mean waveform agreement rises from 44.04% to 44.16%. Twenty-four windows improve and seventeen score lower. A pulse wave at 10.5 kHz Cutoff rises from 60.25% to 72.11%. The largest drop is 1.11 percentage points for a saw at 96 kHz and 14.5 kHz Cutoff. The 112 held-out windows rise from 56.43% to 56.46%. All 224 corresponding windows at 97% Resonance match v0.5.7 sample for sample. The period doubling observed in CamelSpace remains a difference.

## BP4 XP HQ feedback in v0.5.9

In [processBandPass4Xp](../src/Engine.cpp), the driven feedback boost now falls with input magnitude and the absolute sample-to-sample difference. Both terms are bounded. The existing drive gate fades in from 0.13 to 0.29 absolute input above 98% Resonance and fades out between tangent coefficients 0.145 and 0.17. Pole tuning, input saturation, stage damping and output gain were adjusted together. The upper branch is unchanged.

Across 224 full-resonance calibration windows at 48 and 96 kHz, mean absolute RMS level error falls from 2.986 to 2.935 dB and mean waveform agreement rises from 44.16% to 44.40%. Agreement is 100 times the positive part of one minus the error norm divided by the reference norm. Forty-two scores rise, fifty fall and 132 stay unchanged. The largest gain is 25.30 points on a 375 Hz sine at 96 kHz and 4100 Hz Cutoff. The largest loss is 3.32 points on a triangle at 96 kHz and 2700 Hz Cutoff. All 224 corresponding windows at 97% Resonance are sample-identical to v0.5.8.

A separate check with 200 and 250 Hz saw and square waves at 48 kHz, peaks 0.30 and 0.60, compares samples 8192 through 23551 of each segment. At full Resonance, mean agreement rises from 28.47% to 28.85% at 3200 Hz Cutoff and falls from 11.82% to 11.74% at 5000 Hz. Mean absolute level error improves at both settings.

Period doubling remains unresolved. In 280 periodic windows, we averaged pairs of cycles and measured the energy of half the difference between the two cycle averages relative to total signal energy. Eleven reference windows exceed 10% alternating energy, compared with zero in APflex. These isolated filter scores do not estimate preset bank fidelity.

## BP4 XP HQ level tracking in v0.5.10

The [BP4 XP HQ output stage](../src/Engine.cpp) tracks absolute output with a separate 40 Hz envelope per channel. A smooth transition between envelope levels 0.004 and 0.094 blends a pole-dependent stopband trim of up to 11% into a 1.5% gain increase. The weight peaks at 97% Resonance and reaches zero at 94% and 100%. The correction sits outside the feedback loop.

Across 224 calibration windows at 97% Resonance and 48 or 96 kHz, mean waveform agreement rises from 60.60% to 61.81%. Mean absolute RMS level error falls from 2.168 to 2.003 dB. Agreement is 100 times the positive part of one minus the error norm divided by the reference norm. Of the 224 scores, 137 rise, 71 fall and 16 stay unchanged. At 96 kHz with 10.5 kHz Cutoff, a quiet sine rises from 88.00% to 99.73% while a louder triangle falls from 41.53% to 38.86%. All 224 corresponding windows at maximum Resonance match v0.5.9 sample for sample.

A separate 48 kHz dataset with saw and square waves at 200 and 250 Hz and peaks of 0.30 and 0.60 confirms a mean agreement increase at each Cutoff setting. Scores rise from 38.51% to 38.84% at 3200 Hz, 31.63% to 31.91% at 5000 Hz and 29.63% to 29.75% at 8000 Hz. These are isolated filter measurements. Period doubling remains unresolved.

## BP4 XP HQ stopband in v0.5.11

The [output compensation](../src/Engine.cpp) previously used one triangular resonance weight for quiet and driven signals. The quiet trim now rises from 94% to 97% Resonance and stays active through 100% at moderate cutoff. Above 97%, the additional trim fades out with a cubic smoothstep as the tangent coefficient rises from 0.22 to 0.26. This protects the high-cutoff response across sample rates. The driven gain increase still fades from 97% to 100%. The ladder feedback and pole tuning are unchanged.

The 960 comparisons below use isolated BP4 XP HQ settings and eight input signals at two levels. Each score is 100 times the positive part of one minus the waveform error norm divided by the reference norm. Each window covers samples 4096 through 15359 of a 16384-sample segment. Both APflex versions use the same inputs as the reference DLL. The measurements informed the calibration and do not estimate preset bank fidelity.

- The original 224 full-resonance windows at 48 and 96 kHz improve from 44.40% to 45.32% mean agreement. Mean absolute RMS level error falls from 2.935 to 2.826 dB. All 224 corresponding windows at 97% Resonance are sample-identical to v0.5.10.
- The 512 new windows cover 98.5% and 100% Resonance. The first set uses 44.1 and 88.2 kHz at 2400 to 7800 Hz Cutoff. The second uses 44.1 and 48 kHz at 6600 to 8900 Hz Cutoff. Mean agreement rises from 55.27% to 55.80%. Mean absolute level error falls from 1.883 to 1.823 dB.
- Across all 480 full-resonance windows, mean agreement rises from 47.49% to 48.30%. Across all 960 windows, 141 scores rise, 5 fall and 814 stay unchanged. The largest gain is 12.12 points on a two-tone input at 44.1 kHz and 5350 Hz Cutoff. The largest loss is 0.70 points on a triangle at 48 kHz and 7440 Hz Cutoff. Period doubling remains unresolved.

## BP4 XP HQ phase in v0.5.12

The [output compensation](../src/Engine.cpp) tracks absolute sample differences with a second 40 Hz envelope per channel. A quiet signal with a low slope receives a fractional delay of up to 0.8 samples from the current and previous uncompensated outputs. A small gain term offsets interpolation loss. The correction fades in between tangent coefficients 0.22 and 0.31 and fades out from 0.35 to 0.43. It is outside the feedback path. The regression test compares the complex amplitude of 100 cycles of a 441 Hz sine at 44.1 kHz against the reference capture.

The same 960 calibration windows described in v0.5.11 compare both versions with saved CamelSpace outputs at 44.1, 48, 88.2 and 96 kHz. Mean waveform agreement rises from 54.76% to 54.91%. Of these scores, 72 increase and 888 stay unchanged. Mean absolute RMS level error stays close to 2.099 dB. The largest gain is 4.94 percentage points for two tones at 44.1 kHz, 7800 Hz Cutoff and full Resonance. In that window the level error rises slightly from 0.238 to 0.241 dB.

Mean agreement at 97% Resonance rises from 61.81% to 61.92% across 224 windows. At 98.5% it rises from 60.71% to 60.90% across 256 windows. At 100% it rises from 48.30% to 48.45% across 480 windows. These results cover isolated BP4 XP HQ settings. Period doubling remains unresolved.

## Intel-hosted macOS builds in v0.5.13

The [release workflow](../.github/workflows/build-release.yml) requires an Intel macOS runner. CMake builds x86_64 natively and cross-compiles arm64. The workflow checks both Mach-O executables with lipo before packaging. Runtime tests run on Intel. ARM64 execution requires separate testing on Apple Silicon.

In v0.5.14 the workflow reads the architecture list from each binary with `lipo -archs` and checks both names as whole words.

## BP4 XP HQ phase in v0.5.15

The [output compensation](../src/Engine.cpp) continuously updates a first-order all-pass stage with transfer function (z⁻¹ − 0.63) / (1 − 0.63 z⁻¹). Its output difference is mixed into the compensated signal outside the ladder feedback path. The correction is strongest at tangent coefficients 0.285 to 0.31 and fades to zero at 0.19 and 0.375. It requires Resonance above 94%. The mix fades out when the 40 Hz envelope of absolute sample differences reaches 10.8% of the signal envelope or the latter reaches 0.04. A regression test compares the complex amplitude of 100 cycles of a 441 Hz sine at 44.1 kHz to the DLL capture.

Across the same 960 isolated BP4 XP HQ calibration windows, mean waveform agreement rises from 54.91% to 55.56%. Sixty sine and four two-tone scores rise. The other 896 scores stay unchanged. The largest gain is 70.69% to 89.94% on a 375 Hz sine with 9400 Hz Cutoff at 48 kHz and full Resonance. Mean absolute RMS level error changes from 2.0988 to 2.0982 dB overall and rises slightly from 2.0029 to 2.0038 dB at 97% Resonance.

Mean agreement at 97% Resonance rises from 61.92% to 62.22% across 224 windows. At 98.5% it rises from 60.90% to 61.85% across 256 windows. At 100% it rises from 48.45% to 49.09% across 480 windows. Period doubling remains unresolved. These measurements do not estimate preset bank fidelity.

## RingMod phase and preset bank in v0.5.16

Full Cutoff corresponds to a dial position of 1. The displayed frequency saturates at 16 kHz. Inverting that frequency yields a position of 0.9999. The difference shifts the oscillator's phase resets when modulation pulls the carrier away from the limit. The [cutoff target](https://github.com/logik93/APflex/blob/v0.5.16/src/Engine.cpp#L819-L824) now preserves zero distance to the endpoint for the two selectors sharing the carrier. The [oscillator](https://github.com/logik93/APflex/blob/v0.5.16/src/Engine.cpp#L632-L667) still limits the frequency after modulation.

At full travel, the [periodic synced LFO](https://github.com/logik93/APflex/blob/v0.5.16/src/Engine.cpp#L1365-L1379) uses a single-precision frequency in Hz with double-precision transport time. The [carrier control](https://github.com/logik93/APflex/blob/v0.5.16/src/Engine.cpp#L1392-L1408) adds eight single-precision increments in normalized dial space per 64-frame interval. The oscillator advances twice per audio frame and zeroes its phase on wrap. Rounding just once across the interval can shift a wrap by one oscillator sample. The [regression test](https://github.com/logik93/APflex/blob/v0.5.16/tests/EngineTest.cpp#L274-L315) checks Random Square, Sine and Ramp Up with 256- and 113-frame host blocks. The changes apply by signal path and dial position. Preset names, saved parameters and the random number generator are unchanged.

### Full presets

The test loads 542 legacy programs into the APflex processor and compares stereo output with recorded CamelSpace VST2 output at 48 kHz and 97 BPM. Each program receives the same 131,072 frames of tones and noise in 256-frame blocks. The comparison uses 4,096 stereo frames per program, starting at frame 3 and taking every 32nd frame. For all 115 programs with active random LFOs, APflex uses the seed recorded at creation of the corresponding reference instance.

Each score is `100 × max(0, 1 − RMS(APflex − reference) / RMS(reference))`. The mean weights every program equally. Results describe this signal and timing. They do not predict every input, host or random seed.

| Programs | Count | v0.5.15 mean | v0.5.16 mean | v0.5.16 median |
| --- | ---: | ---: | ---: | ---: |
| Entire bank | 542 | 98.15% | 98.23% | 99.32% |
| Active random LFOs | 115 | 96.99% | 97.38% | 98.55% |
| No active random LFO | 427 | 98.46% | 98.46% | 99.46% |

Space Robots improves from 53.71% to 99.18%. It is the only program in this bank with the carrier active at full Cutoff. The other 541 programs produce identical samples at all measured positions. Of the 542 programs, 300 reach 99% and 488 reach 95%. Four score below 90% — Glassworks (59.02%), SandHz (78.15%), Pychodel (88.56%) and Bad Sci-Fi (89.07%).

### Isolated RingMod

Separate captures from the reference DLL use a constant 0.13 on both channels and a fully wet carrier at 48 kHz and 97 BPM. The scores below include every left-channel sample from startup. The first 28 cases include six independently seeded Random Square runs, periodic and random sweeps, five reduced Cutoff positions and two zero-depth controls. The second set uses four new combinations of Cutoff, Depth and synced Rate for each of the ten shapes.

| Capture | Frames per case | v0.5.15 mean | v0.5.16 mean | v0.5.16 minimum |
| --- | ---: | ---: | ---: | ---: |
| 28 calibration cases | 131,072 | 53.58% | 99.52% | 99.44% |
| 40 additional cases | 65,536 | 65.27% | 99.36% | 99.22% |

One zero-depth calibration case drops by 0.00036 percentage points. No additional case declines. Most remaining error occurs in the first 64 frames. Excluding that interval raises the minimum above 99.99% in both sets. The bank scores above include startup.

## Synced random LFO timing in v0.5.17

A Random Square or Random Triangle LFO draws a new target when it crosses a half-cycle boundary. At 48 kHz, moving a draw by one 64-frame control interval shifts it by 1.33 ms. The result can remain audible much longer in RingMod because the change in frequency affects the phase of every subsequent oscillator cycle.

The [synced clock](https://github.com/logik93/APflex/blob/v0.5.17/src/Engine.cpp#L994-L1031) rounds its frequency to single precision in Hz, adds 64 frames of travel to a double-precision phase and checks for a crossing before wrapping. The timing follows measurements at the plug-in output. The previous clock reconstructed phase from the host beat at every control interval, which could schedule the next draw too early. The generator and the order in which the two LFOs consume draws stay the same.

A [transport seek](https://github.com/logik93/APflex/blob/v0.5.17/src/Engine.cpp#L979-L992) sets the phase from the new host position without rewinding the random sequence. Changing the sync division or feel also realigns phase. [Random Triangle](https://github.com/logik93/APflex/blob/v0.5.17/src/Engine.cpp#L1032-L1043) uses transport progress within the selected half-cycle for interpolation so that rounding in the clock does not accumulate in the slope.

### Timing tests

The reference DLL processed a constant 0.13 on both channels through Auto Pan with Random Square, Sync enabled and Depth at 80%. Thirty recordings cover five straight periods from 1/8 to 2 quarter notes at five tempos, with a second pass at 120 BPM. We detected the start of each transition in the left channel sampled every eight frames. Captures used 48 kHz, 256-frame blocks and 131,072 frames per run. Each comparison uses the seed recorded at instance creation.

| Tempo | Measured transitions | Aligned in v0.5.16 | Aligned in v0.5.17 |
| --- | ---: | ---: | ---: |
| 90 BPM | 125 | 125 | 125 |
| 100 BPM | 139 | 99 | 139 |
| 120 BPM | 332 | 304 | 332 |
| 125 BPM | 174 | 46 | 174 |
| 150 BPM | 209 | 141 | 209 |
| Total | 979 | 715 | 979 |

The [boundary tests](https://github.com/logik93/APflex/blob/v0.5.17/tests/EngineTest.cpp#L2155-L2197) check both sides of selected transitions with 113- and 256-frame blocks. Three additional [transport probes](https://github.com/logik93/APflex/blob/v0.5.17/tests/EngineTest.cpp#L2199-L2250) cover continuous playback, a loop and a forward seek. The maximum absolute left-channel error after the first 64 frames stays below 0.000001 on all three. The 68 isolated RingMod measurements from v0.5.16 retain their scores.

### Two-tempo bank results

Both tests use the [same waveform metric and sample positions](#full-presets) as v0.5.16. The 97 BPM test uses stereo tones and noise. The 120 BPM test uses triangle waves with transients. For each of 115 programs with active random LFOs, we captured a separate reference seed at each tempo. Each score compares APflex to the DLL with that tempo's seed. These two tests change the input, tempo and seed together.

| Input | Programs | v0.5.16 mean | v0.5.17 mean | v0.5.17 median |
| --- | ---: | ---: | ---: | ---: |
| 97 BPM | 542 | 98.23% | 98.23% | 99.32% |
| 120 BPM | 542 | 97.52% | 98.09% | 99.28% |
| 97 BPM, active random LFOs | 115 | 97.38% | 97.38% | 98.55% |
| 120 BPM, active random LFOs | 115 | 94.38% | 97.05% | 98.77% |
| Both inputs, equally weighted | 1,084 renders | 97.88% | 98.16% | 99.29% |

At 120 BPM, RSandH rises from the score floor of 0% to 97.58%, Cave Troll from 0% to 94.16%, and Kick Drops from 10.68% to 98.80%. Long Paws improves from 81.88% to 94.56%. Twenty scores rise by more than 0.001 percentage points. The largest decrease is below 0.00001 points on Shimmer. No 97 BPM score changes at six decimal places.

Of 542 programs, 465 reach 95% or more on both inputs. The lowest scores are HollowHills at 120 BPM (55.44%) and Glassworks at 97 BPM (59.02%). A zero score means the waveform error is as large as the reference or larger. Phase differences alone can produce this result. The scores quantify waveform agreement on the recorded inputs and cannot establish compatibility across all sessions.

## XP resonance in v0.6.1

[Engine::Ladder::processResonantXp](../src/Engine.cpp) uses two substeps per sample. A quiet impulse revealed nearly equal dominant pole pairs for LP4 XP HQ and BP4 XP HQ. The new shared feedback loop fits their decay and phase. A positive quadratic function of each stage input and output slows the integrator under drive. LP4 reads the last stage with phase compensation. BP4 combines the last three taps with weights of 1, −2 and 1 and applies a cutoff-dependent gain.

[Engine::processFilter](../src/Engine.cpp) fades the model in between 96 and 97.5% Resonance and out between normalized tangent coefficients 0.135 and 0.16. Both paths start with identical integrator histories in the transition. Interpolation covers the four states and the audio output. For BP4 a peak follower with a 0.9995 per-sample release fades back to the existing strong-drive path between 0.22 and 0.32 input amplitude. No preset names or seeds enter this decision. [testXpResonantDecay](../tests/EngineTest.cpp) checks the relative waveform error at eleven points after a 0.025 impulse at 610 Hz and 48 kHz.

The isolated 48 kHz calibration set spans 15 cutoffs from 80 to 7350 Hz, two filter modes and 95.5% and 100% Resonance. Each capture contains two impulses (0.025 and 0.75), triangle, noise, a 47–6400 Hz sine sweep and square. Score each successive 8192-frame window from frame 512, ending the last at frame 49152. The mean of 360 window scores rises from 69.74% to 79.40%. At full resonance across the 13 cutoffs through 4000 Hz, LP4 rises from 65.87% to 89.98% and BP4 from 66.17% to 86.65%. These are calibration results. High cutoff and lower resonance remain on the previous path.
| Factory preset | 97 BPM, before → after | 120 BPM, before → after |
|---|---:|---:|
| Glassworks | 59.02 → 75.29% | 87.48 → 88.79% |
| SandHz | 78.15 → 92.35% | 93.89 → 96.61% |
| FiltrPlucks | 95.67 → 96.90% | 97.43 → 97.93% |

Across 542 programs and two 48 kHz fixtures the mean waveform score moves from 98.16% to 98.20%. The median is 99.29%. The separate 360-window XP calibration set improves from 69.74% to 79.40%. These scores describe specific signals and seeds. They do not measure perceived similarity or guarantee an exact match.

## LP4 XP HQ resonance transition in v0.6.2

[Engine::processFilter](../src/Engine.cpp) now ramps the LP4 contribution of the shared XP model linearly from 92.5% through 97.5% Resonance. BP4 retains the 96–97.5% ramp and its peak follower. Both retain the cutoff taper. At 95.5% Resonance below the taper the driven path contributes 60% of the output and integrator update. Switching fully to that path worsened HollowHills at 120 BPM. [testXpResonantDecay](../tests/EngineTest.cpp) now checks the intermediate blend against an impulse capture at 610 Hz.

Across the 90 LP4 windows at 95.5% Resonance described above, the mean increases from 79.68% to 85.87%. The 15 sine sweeps improve from 47.61% to 65.00%. Across all 360 XP windows the mean rises from 79.40% to 80.95%.

A separate stereo fixture uses a 553 Hz sine and a 633 Hz square, peaks of 0.0075, 0.04, 0.15 and 0.65, cutoff settings of 610, 1278.1 and 2582 Hz, and resonance settings of 94%, 95.5% and 100%. The mean of 36 windows per sample rate rises from 89.65% to 92.62% at 48 kHz and from 89.27% to 92.03% at 96 kHz.

| Program | 97 BPM, before → after | 120 BPM, before → after |
|---|---:|---:|
| HollowHills | 90.64 → 92.44% | 55.44 → 71.03% |
| PonicBlurp | 97.02 → 97.75% | 81.20 → 92.80% |
| DrippySpace | 98.03 → 98.95% | 98.69 → 99.27% |

The 542-program mean across both fixtures rises from 98.20% to 98.23%. The median stays at 99.29%. These waveform scores use the same recorded random seeds at 48 kHz. HollowHills at 120 BPM still differs substantially from the reference.

## Upper XP cutoff in v0.6.3

[Engine::processFilter](../src/Engine.cpp) now uses the same 92.5–97.5% resonance ramp for both XP four-pole modes. The coefficient taper moves from 0.135–0.16 to 0.195–0.24. BP4 retains the input peak follower for strong signals.

[Engine::Ladder::processResonantXp](../src/Engine.cpp) interpolates two loss terms as the tangent coefficient rises from 0.11 to 0.175. The quadratic input saturation coefficient falls from 0.906 to 0.356 while the integrator damping multiplier rises from 1 to 1.4. This preserves the small-signal feedback equation and changes the decay under drive. The mapping is shared across presets and channels. [testXpUpperSweep](../tests/EngineTest.cpp) checks 15 samples per mode near the end of a 47–6400 Hz sine sweep at 48 kHz, with 5800 Hz cutoff and maximum resonance.

The same 542 programs and two recorded-seed fixtures average 98.24% versus 98.23% in v0.6.2. Glassworks rises from 75.29% to 87.79% at 97 BPM and remains at 88.79% rounded at 120 BPM. The other programs retain their scores.

The separate 360-window XP calibration set rises from 80.95% to 85.19%. In the 960-window BP4 set, mean waveform agreement rises from 57.97% to 59.73% and mean absolute level error falls from 1.98 to 1.91 dB. Of these windows, 189 improve, 88 decline and 683 retain their score. The largest loss is 6.13 percentage points on a triangle at 96 kHz with 9400 Hz cutoff and full resonance. These measurements describe the specified signals and do not guarantee a match on other inputs.

## Reverb onset in v0.6.4

[MeasuredReverb::Partition::tick](../src/MeasuredReverb.cpp) previously chose a response bank at the start of each FFT block. When a phrase started mid-block, the first input spectrum could use the impulse bank even after the sustained-input detector had latched. This was especially audible in the 4096 and 8192 frame partitions.

When the detector switches to sustained during a block, the current input spectrum now uses the driven bank at render time. The products for older input spectra retain the bank used throughout their accumulation. Both paths use the same Size index and blend captured at the start of the block. The eight-sample detector, impulse response data and tail release are unchanged.

[testRoomPhraseAlignment](../tests/EngineTest.cpp) aligns a 4096-frame triangle burst after 2048 and 7168 frames of silence at Size 23.5%. Relative stereo waveform error over 24576 frames fell from 0.40524 to below 0.000001 at 48 kHz. This checks alignment within APflex. Phrases that cross a block boundary before the detector can latch may still differ.

Eight selected programs were compared with the original DLL at 48 kHz using the same two inputs and matching random seeds where applicable. The mean across these 16 renders rose from 88.00% to 93.47%. The full bank was not retested for this release.

| Program | 97 BPM, before → after | 120 BPM, before → after |
|---|---:|---:|
| Metal Box | 92.29 → 99.21% | 80.42 → 99.79% |
| RYM Metal Box | 92.56 → 99.23% | 80.40 → 99.79% |
| Trippin | 92.00 → 99.83% | 90.58 → 99.83% |
| Bright Infinity | 92.80 → 98.85% | 90.44 → 97.41% |
| Glassworks | 87.79 → 88.26% | 88.79 → 93.12% |
| CoastDelay | 95.25 → 95.45% | 82.71 → 82.78% |
| Stutterer | 94.38 → 94.40% | 84.06 → 84.08% |
| HollowHills | 92.44 → 92.44% | 71.03 → 71.03% |

A separate capture from fresh DLL instances at the Metal Box settings isolated Reverb at Size 23.5% and full Mix. With Reverb alone the score rose from 96.3947% to 99.9991% at 120 BPM and from 97.1765% to 99.9990% at 97 BPM. With every stage except Reverb active, scores were unchanged at 99.8166% and 99.1463%, respectively. The full chain on those fresh seeds rose from 79.7004% to 99.7808% and from 92.4453% to 99.2230%. These measurements apply only to the tested room, input levels and signals.

## Low cutoff XP response in v0.7.0

[Engine::Ladder::processResonantXp](../src/Engine.cpp) reduces LP4 input saturation in the transition between the two ladder responses. The reduction fades out as the tangent coefficient rises from 0.015 to 0.030 or as Resonance reaches 100%. The BP4 branch is unchanged.

[Engine::Ladder::processBandPass2](../src/Engine.cpp) shifts some BP2 XP loss from the feedback input to the four integrators. The amount ramps from zero at 65% Resonance to full at 82%, then falls toward zero above 85%. It also falls to zero between stage coefficients 0.04 and 0.08. At full correction the input drive multiplier is 0.35 and the stage damping coefficient is 1.65. BP2 MG retains its previous constants.

[testXpLowSweep](../tests/EngineTest.cpp) compares 12 points during a rising 47–6400 Hz sine sweep at 48 kHz and 0.19 peak with Cutoff at 315 Hz. LP4 uses 95.5% Resonance and BP2 uses 83.5%. The regression checks the early part of the sweep after reset. The calibration windows include the preceding noise and decay.

| Program | 97 BPM, before → after | 120 BPM, before → after |
|---|---:|---:|
| HollowHills | 92.44 → 94.27% | 71.03 → 80.77% |
| CoastDelay | 95.45 → 96.92% | 82.78 → 90.40% |
| PonicBlurp | 97.75 → 98.08% | 92.80 → 96.26% |
| DrippySpace | 98.95 → 98.96% | 99.27 → 99.25% |

Across the 542-program bank at 48 kHz, mean waveform agreement over both tempos rises from 99.39% to 99.41%. The median stays at 99.92%. The same reference recordings and random seeds were used for both versions.

Separate filter measurements cover two impulses, triangle, white noise, a sine sweep and square. Mean LP4 agreement rises from 87.24% to 87.96% over 180 windows at 95.5% and 100% Resonance. BP2 rises from 80.70% to 81.34% over 144 windows at 62%, 83.5% and 100% Resonance. Across the two sets, 64 windows improve and 14 decline by more than 0.00001 percentage points. The tests cover specific signals and settings. The bank average does not predict every isolated filter response.

## HP2 K20 HQ cutoff response in v0.7.1

Across the static impulse grid, the first sample followed `1 - sin(pi * cutoff / sampleRate)` independently of Resonance. After a Cutoff edit it moved linearly between control updates. [Engine::updateControl](../src/Engine.cpp) now sets the high-pass target to `p = sin(pi * cutoff / sampleRate)` with feedback `k = 1.98 * resonance / 100`. The control interval remains 16 frames. LP2 and BP2 K20 keep their previous coefficients.

[Filter::processK20HighPass](../src/Engine.cpp) carries a band state `a` and a low state `b` through the ramp. For input `x` and `d = 1 - p`, the output is `d * (x - b - (1 + k*p)*a)`. Both state updates use the previous pair. The normalized quantities `sqrt(d * (d + k*p)) * a` and `b + p*a` retain the previous headroom limits. The 0.45 sample-rate cutoff cap keeps the scale positive. This model was derived from input and output measurements.

### Targeted checks at 48 kHz

The waveform score is `100 * max(0, 1 - norm(error) / norm(reference))`. The following sets use different inputs and are reported separately.

| HP2 K20 HQ measurement | Cases | v0.7.0 | v0.7.1 |
|---|---:|---:|---:|
| Static impulses | 360 | 97.05% | 99.14% |
| Rising and falling Cutoff edits | 128 | 92.15% | 99.83% |
| Falling edits at 83% Resonance, included above | 32 | 74.21% | 99.74% |
| High-cutoff level sequences | 21 | 78.81% | 79.57% |

Static measurements use opposite-polarity impulses of amplitude 0.005 after 512 silent samples. Compare 256 samples of the stereo difference divided by 0.01 across 20 cutoff values from 300 Hz to 16 kHz and 18 resonance values from 5% to 100%. Of 360 cases, 314 improved and 41 declined by more than 0.00001 percentage points. The largest decline was 0.0443 points or less. At 12,020 Hz and 41% Resonance the score rose from 97.62% to 99.90%.

For the moving test, switch from 300 Hz to 16 kHz or from 16 kHz to about 301 Hz after 512 frames. Place one impulse at offsets 0 through 124 in steps of four, resetting between trials. Test at 41% and 83% Resonance. [testK20CutoffRamp](../tests/EngineTest.cpp) checks eight samples at a fixed cutoff and eight more during a falling edit.

The level test includes a 553 Hz sine and a 633 Hz square up to 0.65 peak, with 49,152 frames per case. At 16 kHz and 75% Resonance the score dropped from 88.53% to 84.63%. At 16 kHz and 100% Resonance both versions scored zero, meaning the error was at least as large as the reference in this metric. Strong drive near full resonance remains an open problem.

Eight K20 programs were replayed with the same input and seeds as v0.7.0. Stutterer was the only one using HP2 K20 HQ. Agreement rose from 94.40% to 96.22% at 97 BPM and from 84.08% to 84.28% at 120 BPM. The other seven stayed within 0.001 percentage points. The most recent full-bank result is still the v0.7.0 measurement.

## Driven HP2 K20 HQ in v0.7.2

[Filter::processK20HighPass](../src/Engine.cpp) now reduces feedback when the squared band state exceeds a frequency-dependent threshold. Below the threshold the original feedback stays intact. The denominator grows with excess energy, resonance above 60% and the square of the remaining pole factor. Both the state update and output use the reduced feedback. State normalization uses the original coefficient. A separate headroom floor reduces early clipping. Both corrections fade out as the sine coefficient approaches 0.83.

The 48 kHz reference grid uses ten cutoff frequencies from 1.3 to 16 kHz and five resonance values from 70% to 100%. The left channel carries a 553 Hz sine and the right a 633 Hz square. Compare 2,048 stereo frames starting at frame 37,000 for 0.15 peak and frame 44,000 for 0.65 peak. Use the v0.7.1 waveform metric per window and average the scores equally. These measurements informed tuning.

At 0.65 peak agreement rose from 61.63% to 72.05%. At 0.15 peak it rose from 88.68% to 89.09%. The largest drop was 2.64 percentage points at 13 kHz and 70% Resonance. The earlier 21 level sequences improved from 79.57% to 82.61%. The 16 kHz full-resonance sequence still scores zero. [testK20CutoffRamp](../tests/EngineTest.cpp) checks the driven square at 7 kHz and 90% Resonance.

## Peak-dependent feedback in v0.7.3

[Filter::processK20HighPass](../src/Engine.cpp) tracks absolute input per channel with instant attack and a 2 ms exponential release. The product of two linear ramps, 0.45 to 0.65 peak and 90% to 95% Resonance, moves the band threshold toward 0.2 and extends the feedback correction into the upper cutoff range. The follower acts on the filter coefficients and headroom. It applies no output gain. Reset clears both peaks along with the integrators.

The v0.7.2 grid improved from 72.05% to 77.14% at 0.65 peak and held at 89.09% at 0.15. [testK20CutoffRamp](../tests/EngineTest.cpp) checks 16 samples of the 633 Hz square response at 9 kHz and full resonance.

A second grid uses a 441 Hz saw and a 777 Hz square at eight cutoff frequencies between 2,250 and 15,800 Hz with 92.5%, 97.5% and 100% Resonance. Compare 2,048 stereo frames starting at frames 12,000 and 44,000 at 48 kHz. At 0.42 peak the score held at 70.71%. At 0.85 it rose from 44.89% to 51.55%. Both grids informed tuning.

The 21 high-cutoff level sequences rose from 82.61% to 83.30%. At 16 kHz and full resonance the 0.65 peak window improved from 14.69% to 31.73%, while the complete sequence still scored zero. The full preset bank was not repeated.

## HP2 K20 HQ near the sample-rate limit in v0.7.4

[Engine::updateControl](../src/Engine.cpp) uses a feedback ceiling derived from paired impulse responses. Let f be the requested cutoff, Fs the sample rate and R the resonance fraction.

```
p = sin(pi * min(f / Fs, 0.4))
k = 1.98 * R
feedback = min(k, 1 + 3 * k * (1 - p))
```

The measured first sample stops changing at 0.4 Fs. In the region where the feedback ceiling applies, the fitted ratio (feedback − 1) / (1 − p) is approximately 5.94 at full resonance. At 16 kHz Cutoff and 48 kHz sampling, the resulting feedback is about 1.796. The usual 16-frame ramp interpolates both targets.

[Filter::processK20HighPass](../src/Engine.cpp) blends in a driven response as p rises from 0.83 to 0.84 and feedback rises from 1 to 1.25. An estimate of excitation uses both state variables. Bounded rational curves lower the integration step and vary feedback with excitation. The original pole remains the basis for normalizing the state limits. These curves are empirical fits to the measured ringing. They are applied globally in this filter mode.

### Reference measurements

The v0.7.1 relative waveform metric is averaged per window. The impulse grid uses opposite stereo impulses of magnitude 0.025 after 512 silent samples. Each score compares 256 frames of the channel difference divided by 0.05. [testK20HighPassFeedback](../tests/EngineTest.cpp) checks three eight-sample responses and the relative error of a driven square at full resonance.

| HP2 K20 HQ dataset | Windows | v0.7.3 | v0.7.4 |
|---|---:|---:|---:|
| Impulses at 32, 44.1, 48 and 96 kHz | 414 | 77.70% | 99.83% |
| Original 48 kHz static grid | 360 | 99.14% | 99.82% |
| Moving cutoff | 128 | 99.83% | 99.83% |
| Sine and square | 100 | 83.12% | 87.09% |
| Saw and square | 48 | 61.13% | 65.90% |
| High-cutoff level sequences | 21 | 83.30% | 86.04% |
| White noise and square | 480 | 44.91% | 65.98% |

These checks include tuning data. At 16 kHz and full resonance the 48 kHz impulse score rose from zero to 99.71%. The full level sequence rose from zero to 53.72%. The noise test uses a fixed random input and a square on opposite channels at 32, 44.1, 48 and 88.2 kHz. Compare the last 1,024 frames of each 4,096-frame segment at 0.06, 0.26 and 0.7 peak. Thirteen noise windows declined by more than 0.0001 percentage points. The largest decline was 9.27 points. Eight K20 presets were checked at 97 and 120 BPM. The full bank was not repeated.

A separate two-tone and triangle check used 60 configurations at 44.1, 48 and 96 kHz. The stimulus uses two sines on the left and a triangle on the right, with identical sample sequences at each rate. Measurements cover three amplitudes per configuration (0.1, 0.35 and 0.8), following the noise test window timing. This set did not inform tuning. Mean agreement rose from 82.11% to 91.51% over 180 windows. Of those, 84 improved and 96 were unchanged within 0.0001 percentage points. The unchanged windows include all 60 at 96 kHz, where the tested cutoffs stay below the new correction range.

## LP2 and BP2 K20 HQ in v0.7.5

[Engine::updateControl](../src/Engine.cpp) now uses the v0.7.4 high-pass pole and feedback ceiling for all K20 modes. The previous low-pass and band-pass approximation drifted at high cutoff. For a unit impulse from rest, with pole p, the measured first output samples are −p² for LP2 and p(1 − p) for BP2.

[Filter::processK20LowOrHighPass](../src/Engine.cpp) shares the two integrator updates and driven frequency shift between LP2 and HP2. LP2 reads the inverted low-pass output and skips the HP2 input peak follower. BP2 retains its own coefficient ramp and low-frequency saturation. For capped feedback k, the band-pass target uses the following normalization.

```
corner = p / (1 - p)
gain = 1 / sqrt(1 + k * corner)
pole target = corner * gain
damping target = (2 - k) * gain
```

[Impulse regression tests](../tests/EngineTest.cpp) check both modes at 16 kHz and full resonance, LP2 at 32 kHz sampling and BP2 at 12,020 Hz with 41% Resonance. The paired measurements use the relative waveform score and input conventions described for v0.7.4.

| Measurement | Cases | v0.7.4 | v0.7.5 |
|---|---:|---:|---:|
| LP2 impulses | 280 | 81.80% | 99.90% |
| BP2 impulses | 280 | 80.08% | 99.87% |
| LP2 noise and square | 336 | 73.46% | 82.27% |
| BP2 noise and square | 336 | 63.14% | 73.99% |
| BP2 high-cutoff level sequences | 21 | 65.11% | 69.21% |

The impulse grid covers 32, 44.1, 48 and 96 kHz. The noise grid uses 32, 44.1, 48 and 88.2 kHz. Of 672 noise windows, 495 improved and 168 declined by more than 0.001 percentage points. The largest decline was 5.79 points. At 16 kHz Cutoff and full resonance, the BP2 level sequence rose from zero to 62.59%. All 414 HP2 impulse scores stayed unchanged. These results include tuning data. The full preset bank was not repeated.

The targeted replay used eight K20 programs at 97 and 120 BPM with the same input and seeds. Mean agreement rose from 96.44% to 96.62%. DeepRez and WahBubble gained 1.70 and 1.21 percentage points at 97 BPM. At 120 BPM they lost 0.16 and 0.24 points respectively.

## BP2 K20 HQ headroom in v0.7.6

[Engine::processFilter](../src/Engine.cpp) previously clamped both integrator states to ±1 outside the low-cutoff drive region. The resulting loss of ringing was most apparent after square-wave transitions. BP2 now advances the integrators without clipping, applies the existing cubic loss, then clamps the two states separately. Limits depend on cutoff and resonance and never exceed ±3. The feedback estimate uses the interpolated coefficient ratio `2 - damping / bandGain`. As feedback rises from 1.81 to 1.89 at high cutoff, the limits return toward ±1. The thresholds are empirical and apply across presets. The small-signal coefficient targets are unchanged.

[testK20CutoffRamp](../tests/EngineTest.cpp) checks 16 samples of the 633 Hz square at 0.65 peak, 16 kHz Cutoff and 90% Resonance. This regression fails on v0.7.5. The 21 high-cutoff level sequences improved from 69.21% to 92.31% on average. At 16 kHz and maximum resonance the score rose from 62.59% to 89.00%. At 12,020 Hz and maximum resonance the score remains only 0.55%.

Using the v0.7.5 noise grid, BP2 rose from 73.99% to 82.64%. Of 336 windows, 131 improved and 10 declined by more than 0.001 percentage points. The largest decline was 1.14 points. These measurements informed tuning. All 560 low-pass and band-pass impulse scores stayed unchanged.

The original low-cutoff limits remain active for prewarped cutoff g at or below 0.18. The new headroom fades in up to g = 0.36. This transition protects low-cutoff ringing. A second check uses two tones and a triangle at three amplitudes across 168 configurations at 32, 44.1, 48 and 96 kHz. This check informed the transition. Mean agreement rose from 94.62% to 95.93%. With a threshold of 0.001 percentage points, 49 windows improved and 455 stayed unchanged.

## BP2 K20 HQ limiting in v0.7.7

In [Engine::processFilter](../src/Engine.cpp), the high-feedback limiting transition now spans g = 0.85 to 1.0, where g = tan(pi × Cutoff / sample rate). This delays the reduction in headroom without changing the linear transfer function. The adjustment applies across presets.

Against archived DLL renders, mean waveform agreement across 336 BP2 stereo windows (uniform noise on the left and a square wave on the right) increased from 82.64% to 82.71%. At 9 kHz and full resonance, the strongest stereo window improved from 49.79% to 62.99% at 44.1 kHz and from 73.58% to 75.15% at 48 kHz. Three windows improved and one declined by 0.36 percentage points at a 0.001-point threshold. These data informed tuning.

The 504 tone and triangle windows retained 95.93% mean agreement. The 21 level sequences retained 92.31%. The 12,020 Hz full-resonance sequence at 48 kHz still scores 0.55%. No full bank rerun.

Scoring channels independently at 44.1 kHz, 9 kHz Cutoff, full Resonance and 0.7 peak input, noise improved from 54.54% to 66.12% and the square wave from 43.79% to 59.00%. Each level uses 4,096 frames with the last 1,024 scored. The square wave uses a phase increment of 911/48000 cycles per sample at every test rate.

## Low-cutoff LP4 XP HQ damping in v0.7.8

[Engine::processFilter](../src/Engine.cpp) blends the two ladder responses and their states. For LP4, define g as the oversampled tangent coefficient and L = clamp((0.08 − g) / 0.04, 0, 1). The blend starts at 92.5% Resonance and spans 5 − 4L percentage points. At low cutoff this brings the resonant path to full weight at 93.5%. The high-cutoff taper is unchanged.

[Engine::Ladder::processResonantXp](../src/Engine.cpp) scales the new damping law by L. Above 95.5% Resonance this contribution fades by a factor of 1 − t², where t rises linearly from zero at 95.5% to one at full Resonance. At full contribution, the input saturation coefficient is 0.08. Each integrator with input x and output y uses a loss term of 2.25(x − 0.75y)² + 1.1y². Both terms are nonnegative. This slows the state update under drive. BP4 sets L to zero. No preset identifier enters the calculation.

[EngineTest.cpp](../tests/EngineTest.cpp) checks the impulse decay and a 200 Hz triangle at 610 Hz Cutoff and 95.5% Resonance. Across 180 isolated LP4 windows at 48 kHz, mean agreement rose from 87.962% to 88.627%. At a threshold of 0.00001 percentage points, 49 improved, 120 were unchanged and 11 declined. The largest loss was 1.63 points on a loud impulse at 80 Hz Cutoff. These comparisons include tuning data.

A second black-box run captured 50 settings from the original DLL at 48 kHz. Ten cutoff values from 106 to 2300 Hz were paired with five resonance values from 93.5% to 97.4%. Each recording includes two impulses, a triangle, uniform noise, a sine sweep and a square wave. This set informed the final resonance transition. Across the 300 windows, agreement rose from 91.831% to 96.588%. There were 258 improvements and 42 declines. The largest decline was 2.86 points on a sweep at 727 Hz Cutoff and 96.5% Resonance.

| Program | 97 BPM, v0.7.7 → v0.7.8 | 120 BPM, v0.7.7 → v0.7.8 |
|---|---:|---:|
| HollowHills | 94.27 → 98.71% | 80.77 → 97.17% |
| PonicBlurp | 98.08 → 99.16% | 96.26 → 98.84% |
| DrippySpace | 98.96 → 99.61% | 99.25 → 99.68% |
| FiltrPlucks | 97.13 → 97.75% | 98.68 → 98.87% |

The full bank mean increased from 99.4145% to 99.4389%. The remaining 538 programs had unchanged scores at both tempos. For each of 542 programs, the test compares 4,096 stereo frames sampled every 32 frames from a 131,072-frame render at 48 kHz against archived reference output. Each tempo uses its own input fixture. Random modulation uses the recorded seeds. The score is 100 × max(0, 1 − ‖output − reference‖₂ / ‖reference‖₂). It measures agreement on those fixtures and cannot predict every input or host.

## Windows random sequence in v0.7.9

[LegacyRandom.h](../src/LegacyRandom.h) advances the existing instance-local 32-bit state. [testLegacyRandom](../tests/EngineTest.cpp) checks five known values on every platform and compares 4,096 consecutive draws for each of four seeds against the Windows runtime on MSVC. Only the test executable calls the runtime generator.

A separate Windows VST2 probe under Wine called srand before construction and again before processing. Across 32 silent renders at 48 kHz, the next host rand() value was always the first expected draw (41 for seed 1 and 45 for seed 2). For HP2 K20 HQ at 41% resonance, each of the two seeds produced eight distinct stereo buffers in the first 16 trials. Seeding the host CRT did not synchronize the noise. This experiment cannot exclude a private generator or a separate runtime inside the reference plug-in.

An offline prototype added a shared uniform signal of ±0.0001 before HP2 K20 HQ. Over seeds 1 through 8, Stutterer averaged 94.64% at 97 BPM and 85.19% at 120 BPM. With the generator off the scores were 96.22% and 84.28%. The prototype was discarded. All 1,084 bank scores matched v0.7.8.

## HP2 K20 HQ and the linked Xcita detector in v0.8.0

The reference HP2 K20 HQ produces the same disturbance in both channels. The shared Xcita detector sums the channels, so the disturbance affects its gain even when the signal of interest is mostly in the stereo difference. Tests of a slower detector across all filters reduced agreement on other programs. The correction therefore applies only to the measured HP2 K20 HQ path, independently of preset identity.

[hp2ExciterTarget in Engine.cpp](../src/Engine.cpp) integrates the usual detector update over a uniform bipolar disturbance. The target is the absolute sum of the two boosted high-pass outputs divided by 0.006. At full wet the normalized half-width is 0.1, giving an RMS of about 0.058, consistent with the measured 48 kHz response at 41% Resonance. The half-width scales linearly with filter Mix. A dry or disabled filter uses the original update.

For a target m, half-width w and envelope limits L and H, the new value is the average of clamp(abs(m + u), L, H) for u between −w and w. The helper adds the two ramp areas and the saturated portions above L. This is a deterministic approximation of one update. It does not reconstruct the original noise sequence, consume random draws or inject audio. [testHp2ExciterDetector](../tests/EngineTest.cpp) checks digital silence and stereo difference peaks with 200 and 300 Hz triangles at 48 kHz.

The original DLL was rendered 76 times across 17 configurations. Each configuration includes a filter-only pass and three or four Xcita passes. Each score compares a 49,152-frame APflex render against the mean of the corresponding Xcita waveforms. The five 48 kHz HP2 settings informed tuning. The nine additional settings use different waveforms, cutoff and resonance values, including 50% filter Mix.

| Measurement | Settings | v0.7.9 | v0.8.0 |
|---|---:|---:|---:|
| HP2 at 48 kHz | 5 | 91.90% | 98.20% |
| HP2 at 32, 44.1 and 96 kHz | 9 | 94.13% | 97.59% |

All 14 HP2 scores increased. The three control scores with no filter, LP2 K20 HQ and BP2 K20 HQ were unchanged. The separate full bank uses single reference renders, so the two sets of percentages are not directly comparable.

Across the 542-program bank at 97 and 120 BPM the mean score rose from 99.4389% to 99.4435%. Stutterer was the only program with HP2 K20 HQ feeding Xcita. At 120 BPM it improved from 84.28% to 89.25%. Against the mean waveform of 12 reference renders at that tempo it rose from 87.25% to 95.55%. The latter comparison informed tuning. Every one of those 12 individual scores increased. At 97 BPM the changes across repeated renders were below 0.001 percentage points in either direction.

## BP4 XP HQ damping in v0.8.1

The BP4 XP HQ response to a quiet impulse already tracked the reference more closely than its response to a sustained triangle. Changing the pole frequency alone did little for Glassworks. The new [processResonantXp](../src/Engine.cpp) keeps the pole, feedback coefficient and output tap intact. At low cutoff and high resonance it reduces input saturation and shifts the nonlinear loss into the four integrators.

For pole coefficient `g` and normalized resonance `r`, the BP4 blend is `clamp((0.07 − g) / 0.04) × clamp((r − 0.955) / 0.045)`, with both factors limited to [0, 1]. At full blend the input drive is 0.05 and the loss per stage is `2.7 × (source − 0.83 × signal)² + 0.5 × signal²`. Both substeps use positive damping. The existing input peak and headroom controls still fade the resonant path under strong drive. LP4 retains its own response. The algorithm never reads the preset name.

[The triangle regression](../tests/EngineTest.cpp) measures 20 samples of a 200 Hz triangle at 48 kHz with 610 Hz Cutoff and full BP4 Resonance. After two impulses the relative RMS error fell from 19.20% to 0.73%. The test allows 2%. The companion LP4 test still runs at 95.5% Resonance.

| Reference comparison | Windows or renders | v0.8.0 | v0.8.1 |
|---|---:|---:|---:|
| BP4 calibration at 48 kHz, 80–7350 Hz | 180 | 83.14% | 84.89% |
| Additional BP4 inputs at 48 kHz, 110–1800 Hz | 360 | 89.98% | 91.97% |
| Wider high-resonance test across sample rates | 960 | 59.73% | 59.91% |
| Glassworks with fixed Cutoff, Delay and Reverb off | 8 | 93.97% | 96.54% |
| Glassworks with modulation, Delay and Reverb off | 8 | 83.42% | 94.47% |
| Glassworks with all saved settings | 8 | 88.20% | 91.01% |

The first two sets use quiet and loud impulses, triangle, uniform noise, a sine sweep and square. The second set changes frequencies and levels and uses a different noise sequence. Some windows lost accuracy. The largest drops were 3.24 percentage points for square at 80 Hz Cutoff and 2.51 points for noise at 1800 Hz Cutoff. Both used full Resonance. The wider test remains sensitive to phase and ringing.

For each Glassworks configuration we recorded four new DLL runs per tempo. Each APflex version used the same creation-time seed as the corresponding DLL render. Seeds differ between configurations. The complete preset improved in all eight runs, with scores ranging from 73.76% to 96.14%. These results show the remaining dependence on the random modulation sequence.

The separate 542-program comparison uses stored DLL references at 48 kHz and matched seeds for random LFOs. Each render contributes 4096 stereo samples taken every 32 frames. The score is `100 × max(0, 1 − RMS(error) / RMS(reference))`. The two Glassworks bank renders informed tuning. Their scores rose from 88.26% to 92.96% at 97 BPM and from 93.12% to 95.30% at 120 BPM. The other 541 program scores were unchanged. The mean across both tempos rose from 99.4435% to 99.4498%. This measures waveform agreement for these inputs and seeds only.

## Driven LP2 K20 HQ in v0.8.2

The reference LP2 rings more slowly under drive, loses energy before the internal peak limit and allows a larger peak than the previous fixed limit. [Filter::processK20LowOrHighPass](../src/Engine.cpp) uses the band integrator to adjust the pole step and feedback inside the existing loop. The initial pole, state coordinates and wet tap remain unchanged. The calculation uses no preset identity, random draws, new state or allocation.

For pole `p` and normalized feedback `r = feedback / 1.98`, the LP2 weight is `w = clamp(min((0.4 − p) / 0.13, (r − 0.8) / 0.12), 0, 1)`. Let `s = min(band², 2)` and `e = s × clamp((s − 0.01) / 0.03, 0, 1)`. The step becomes `p × (1 − 0.007 × w × e)`. The feedback reduction is `w × e × (0.006 + 0.035 × e + 0.02 × e²)` and the state limit rises to `1 + 0.24 × w`. The bound on energy keeps the step positive through abrupt edits. Below a band magnitude of 0.1 the nonlinear correction is zero.

### Signal comparisons

The first two sets use opposite-polarity stereo inputs and compare half the channel difference to reject the DLL's shared idle signal. Each setting contributes six 8192-frame windows containing a sine, triangle, uniform noise, sine sweep, square and saw. Each waveform runs for 7168 frames with 512 frames of silence on either side. The additional set uses different levels, frequencies, noise and cutoff settings. The score for each window is `100 × max(0, 1 − RMS(error) / RMS(reference))`.

| LP2 K20 HQ test | Windows | v0.8.1 | v0.8.2 |
|---|---:|---:|---:|
| Calibration, 48 kHz | 252 | 98.36% | 99.35% |
| Additional, 32, 44.1, 88.2 and 96 kHz | 288 | 97.95% | 99.28% |
| Previous stereo noise and square grid | 336 | 82.27% | 83.11% |
| Previous impulse grid | 280 | 99.90% | 99.90% |

Across the first 540 windows, 365 improved and four declined by more than 0.001 percentage points. All four declines were saw waves. The largest was 1.21 points at 96 kHz, 720 Hz Cutoff and full Resonance. The separate noise and square grid had two declines over 0.001 points, the largest 0.24 points.

[The sweep regression](../tests/EngineTest.cpp) checks 20 samples around the resonant peak of a 60–7060 Hz linear sweep at 48 kHz, 4100 Hz Cutoff, full Resonance and 0.13 input peak. Relative RMS error fell from 17.29% to 3.90% with a 6% tolerance. A separate burst test covered 702 combinations of rate, cutoff and resonance. All outputs stayed finite. At the three lowest cutoff settings and 98–100% Resonance, the final 1024 samples after four seconds of silence stayed below 0.000001 at all six rates.

### Bad Sci-Fi and the flanger feedback loop

A stage comparison used 24 configurations at each of 97 and 120 BPM. At 97 BPM the reference minus APflex mean after LP2 and Xcita was about −0.000064. Adding Flanger increased its magnitude to about 0.000647. With Flanger alone after pan and gate the score exceeded 99.97%. The shared history accumulates the reference filter's DC offset at high Feedback. APflex deliberately leaves silent input silent.

In the stored bank references, the squared mean error accounts for about 98% of the mean squared error for Bad Sci-Fi at both tempos. For diagnosis only, subtracting each channel's mean from each render gives 98.45% at 97 BPM and 99.10% at 120 BPM. The published bank comparison keeps the original unadjusted scores of 89.13% and 93.60%.

A separate, louder Bad Sci-Fi input at 97 BPM activates the new damping. Across all 131072 stereo frames the score improved from 92.50% to 94.95%. The largest absolute sample fell from 0.398 to 0.367, compared with 0.368 in the reference.

Repeating all 542 programs at 97 and 120 BPM with the existing input signals and matched random seeds gave the same 1084 individual scores as v0.8.1. The bank mean remains 99.4498%.

## Imported free delay timing in v0.8.3

The first echo of Pychodel exposed a one-sample timing error. The FXP stores a normalized dial position. Converting that position to a millisecond parameter, passing it through the host's logarithmic range and truncating to samples can move the tap in either direction. A fixed one-sample correction would move some correctly timed repeats.

[The importer](../src/LegacyPreset.cpp) retains both dials. [The processor](../src/Processor.cpp) stores each position and the corresponding host value together in a lock-free atomic pair. On recall, it checks that each optional `legacyDelayLeftDial` or `legacyDelayRightDial` property is in range and produces the saved host value. A different value from the knob or automation uses the regular millisecond path on that channel. Saving at the edited value omits that dial. States without these properties keep the earlier timing. The state schema, parameter IDs and Sync divisions are unchanged.

[The measured rate model](../src/ReferenceControls.h) rounds the reversed dial travel to single precision, interpolates the period between adjacent endpoints and rounds the period and its reciprocal separately. [The delay](../src/Engine.cpp) truncates the sample rate divided by that frequency. For example, at 48 kHz, positions 0.370 and 0.619 give 53519 and 17998 samples. The previous calculation gave 53520 and 17997. [Import tests](../tests/LegacyPresetTest.cpp) check the boundaries, and [the impulse test](../tests/EngineTest.cpp) checks both taps before and after independent edits.

### Reference measurements

For each stereo case, send a half-scale impulse to both channels at frame 1024 with Free Stereo Delay enabled, Feedback at zero and other effects off. Measure the first later frame above 0.00001 in absolute amplitude relative to the impulse. APflex imported each test program, saved its state, cleared it and restored it before rendering in blocks of 256 frames. The baseline uses the v0.8.2 engine with the same host parameters.

| First echo at exactly the DLL frame | Cases | v0.8.2 | v0.8.3 |
|---|---:|---:|---:|
| 24 bank positions at 32, 44.1, 48 and 96 kHz | 96 | 87 | 96 |
| Additional sample boundaries at 48 kHz | 168 | 101 | 168 |
| New combinations at 32, 44.1, 48, 88.2 and 96 kHz | 151 | 100 | 151 |
| **Distinct position and sample rate pairs** | **415** | **288** | **415** |

The separate validation run also included 11 repeats, excluded from the table. All 11 matched in v0.8.3. This test checks the first echo's arrival only.

A second comparison used 24 variations of Pychodel at each tempo. With the full chain, the score rose from 88.59% to 98.79% at 97 BPM and from 94.99% to 99.28% at 120 BPM. With Delay off, it stayed at 98.73% and 99.28% respectively. Disabling Auto Pan alone raised the v0.8.3 scores to 99.96% and 99.97%. This points to Auto Pan as a useful next test for this preset.

### Preset bank comparison

The same 542 programs, 48 kHz reference renders, inputs and matched random seeds at 97 and 120 BPM gave a mean of **99.4671%**, up from 99.4498%. Each render scores `100 × max(0, 1 − RMS(error) / RMS(reference))`. The table averages the two tempos per program.

| Program | v0.8.2 | v0.8.3 |
|---|---:|---:|
| Pychodel | 91.79% | 99.03% |
| Solidudal | 98.83% | 99.92% |
| Rich Ensemble | 98.91% | 99.95% |

All three programs improved at both tempos. The remaining 1078 scores were unchanged. In total, 470 of 542 programs averaged at least 99%. The largest remaining differences were Bad Sci-Fi (91.37%), Q-tronic (92.20%) and PilotFilter (92.43%). These results describe the tested signals and settings. They do not establish equivalence for all input levels, automation or sample rates.

## Free Auto Pan rate in v0.8.4

Disabling Auto Pan in Pychodel brought the v0.8.3 score above 99.95% at both tempos. To isolate the oscillator, compare the dry render with Gate and Auto Pan alone. For each channel, mix 33% of the dry signal with 67% of the stereo average. Divide the processed channels by those respective mixtures to estimate the gains. The ratio `(rightGain − leftGain) / (rightGain + leftGain)` cancels the shared gate level. Exclude samples where either mixture is below 0.0005 in magnitude or either output is below 0.0001. Fit a sine, cosine and constant offset at each frequency between 0.54 and 0.56 Hz in 0.00001 Hz steps.

The FXP dial value 0.0667 maps to 0.5336 on the host's 0–25 Hz range. Rounding to 0.53 before the [free LFO conversion](../src/Engine.cpp) changes the oscillator rate from `0.02 + 0.9975 × 0.5336 = 0.552266 Hz` to 0.548675 Hz. [Pan Rate now uses the same precision handling as Filter Mod Rate and Flange Rate](../src/Processor.cpp). It accepts values between the advertised 0.01 Hz steps. Existing projects keep their stored rates. Host automation that supplies intermediate values now retains that precision. Sync still follows the beat divisions.

[The CLAP regression](../tests/FormatTest.cpp) sends the normalized value `0.5336 / 25` and reads the parameter back with a tolerance of 0.000001. The test failed on v0.8.3.

| Input | Reference fit | v0.8.3 fit | v0.8.4 fit | Full Pychodel v0.8.3 | Full Pychodel v0.8.4 |
|---|---:|---:|---:|---:|---:|
| 97 BPM, 2466 usable stereo samples | 0.55227 Hz | 0.54866 Hz | 0.55225 Hz | 98.79% | 99.91% |
| 120 BPM, 1940 usable stereo samples | 0.55227 Hz | 0.54867 Hz | 0.55227 Hz | 99.28% | 99.95% |

These are estimates from short stereo recordings. The remaining fit residual and waveform differences rule out a claim of sample identity. With Auto Pan disabled, the scores stayed at 99.96% and 99.97% respectively.

### Bank results

The [same bank test](#preset-bank-comparison) gave **99.4747%** over 1084 comparisons, up from 99.4671%. The median of the two-tempo preset means was 99.9003%. Of 542 presets, 471 averaged at least 99%. The random LFO subset with matched seeds rose from 99.2894% to 99.2968%.

| Preset | v0.8.3 mean | v0.8.4 mean |
|---|---:|---:|
| Laserbrain | 98.9060% | 99.8951% |
| Pychodel | 99.0340% | 99.9334% |
| Extremecomb | 99.2929% | 99.9604% |
| Tundramop | 99.2773% | 99.8988% |
| Squarerings | 99.4445% | 99.9031% |

Across single-tempo scores, 21 improved and one declined by more than 0.01 percentage points. Space Drift fell from 98.4400% to 98.3399% at 120 BPM and rose from 99.2024% to 99.3255% at 97 BPM. Its two-tempo mean rose by 0.0115 points. Eleven preset means improved by more than 0.01 points. The largest decrease in any preset mean was less than 0.000004 points.

## SVF HQ saturation and damping in v0.8.5

The three SVF HQ filters share one state-variable core. A comparison of the low, band and high outputs with opposite-polarity inputs showed that both integrators respond nonlinearly to strong signals. In v0.8.4 the low integrator slowed down at high levels, while the band integrator always received the full high-pass signal. This affected both phase and gain around resonance.

### Signal model

[The SVF HQ kernel](../src/Engine.cpp) uses an odd curve `S(x) = u − u³ × (1 − |u| / 16) / 64`, where `u` is the input limited to ±8. It has unity slope at zero and a horizontal tangent at ±8, where the output reaches ±4. Each host frame runs two substeps. With band state B, low state L, input X, pole g and damping k, each substep evaluates the following equations in order.

```text
L = L + g × S(B)
H = X − L − 2 × B + S((2 − k) × B)
B = B + g × S(H)
```

The existing ±3 state limits apply after each substep. Each output averages its two tap values. The shared feedback curve approaches linear damping at low level. This is a model inferred from input and output measurements on the reference VST2.

For cutoff f, sample rate Fs and normalized resonance R, the control update uses `p = 2 sin(π² f / (8 Fs))`, `d = 2 (1 − 0.9999 R)` and `c = d p² / 6`. The two targets are `g = p − c` and `k = d − c`. Both retain the eight-frame interpolation. The existing parameter IDs, modulation controls and state format are unchanged.

### Isolated measurements

A fresh capture used 10 Cutoff and Resonance pairs in each of LP2, BP2 and HP2 SVF HQ at 48 and 96 kHz. A continuous 32768-frame sequence contained eight 4096-frame windows, each with a 3072-frame active interval and 512 silent frames on either side. The stimuli were an impulse, sine, square, saw, rising sine sweep, noise, a stronger sine and quieter noise. Both rates used the same input samples, so frequencies double at 96 kHz. The comparison scores both channels over every window, including silence, with `100 × max(0, 1 − RMS(error) / RMS(reference))`. The 48 and 96 kHz measurements informed the model and are calibration results.

| Comparison | Windows | v0.8.4 | v0.8.5 |
|---|---:|---:|---:|
| LP2 SVF HQ | 160 | 97.27% | 99.80% |
| BP2 SVF HQ | 160 | 97.41% | 99.88% |
| HP2 SVF HQ | 160 | 97.62% | 99.82% |
| All three modes | 480 | 97.43% | 99.83% |
| Earlier 48 kHz sine and square level test | 144 | 97.14% | 98.92% |

At a 0.001 percentage point threshold, 473 of 480 windows improved and three declined. All three declines occurred on the first sine at 96 kHz with the Cutoff dial at 0.993 and full Resonance. The largest loss was 0.063 points or less. In the earlier level test, 132 windows improved and six declined, with a maximum loss of 0.122 points. The weakest signals remain sensitive to the reference's idle output.

[The driven regression](../tests/EngineTest.cpp) checks half the channel difference for the strong sine at 98% Resonance and a Cutoff dial of 0.57. This rejects the reference's shared idle signal. It compares eight points per tap and rate after 2112 frames with a relative RMS tolerance of 0.001. A separate stability check ran 1890 combinations of filter, rate, Cutoff, Resonance and input peak with square and saw bursts followed by silence. All samples were finite and the largest magnitude was 4.

### Timing of modulated SVF coefficients

A separate test revealed a timing error that is invisible at a fixed Cutoff. The earlier engine used the same coefficient pair for both substeps. A BP2 impulse at frame 520, just after a Cutoff change at frame 512, produced a normalized first sample of 0.01731353 in the DLL. Keeping the same coefficients for both substeps gave about 0.017279. [The ramp regression](../tests/EngineTest.cpp) now checks this onset and four subsequent positions within the transition.

The ramp still runs for eight host frames. For frame j within the ramp, the two substeps use fractions `j / 8` and `(j + 0.5) / 8`. Both substeps see the same input. This changes neither latency nor the K20 coefficient clock.

The following comparison uses 131072 stereo frames of noise, tone and square bursts at 48 kHz, with the original gate, pan and modulation controls. Effects after the filter are disabled. The middle column isolates the saturation and damping changes, before advancing the second substep.

| Filter and controls | v0.8.4 | Revised core only | v0.8.5 |
|---|---:|---:|---:|
| LP2, Q-tronic at 97 BPM | 94.93% | 95.74% | 99.95% |
| BP2, Q-tronic at 97 BPM | 94.72% | 95.53% | 99.95% |
| HP2, Q-tronic at 97 BPM | 94.80% | 95.63% | 99.93% |
| LP2, RiderFilter at 120 BPM | 96.95% | 97.93% | 99.80% |
| BP2, RiderFilter at 120 BPM | 96.77% | 97.81% | 99.79% |
| HP2, RiderFilter at 120 BPM | 96.79% | 97.82% | 99.72% |

A fresh DLL capture tested 16 variations of Q-tronic at each tempo. The full chain improved from 90.47% to 99.64% at 97 BPM and from 93.89% to 99.21% at 120 BPM. With filter modulation off, v0.8.5 scored 99.74% and 99.90%. With the filter bypassed, both versions scored 99.95% at both tempos. Fresh captures can differ slightly from the stored bank references.

### Bank comparison

Using the same 542 programs and reference signals at 48 kHz, with matched random seeds at 97 and 120 BPM, the mean waveform score rose from **99.4747% to 99.5042%**. The median preset score was 99.9024%. The number of programs averaging at least 99% rose from 471 to 476.

| Preset | v0.8.4 mean | v0.8.5 mean |
|---|---:|---:|
| Q-tronic | 92.20% | 99.43% |
| Odd Organism | 94.08% | 99.04% |
| Dubbbious | 98.24% | 99.59% |
| RiderFilter | 98.54% | 99.81% |
| SirenCall | 98.91% | 99.42% |

All 16 affected program means improved. The remaining 526 means were unchanged. Of 1084 individual comparisons, 30 improved and two declined by less than 0.001 percentage points each (WireDelay at 97 BPM and Spacemen at 120 BPM). These scores measure the tested signals and settings only.

## BP4 MG HQ in v0.8.6

### Gain, frequency and decay

On a quiet impulse, the BP4 tap multiplier fitted at 48 kHz and 98.7% Resonance falls from about 2.98 at Cutoff position 0.07 to 2.34 at 0.98. The fixed multiplier of 2.75 underestimated low-cutoff energy and overestimated the upper response. This is especially audible when the filter travels through both regions.

[The BP4 MG model](../src/Engine.cpp) uses the existing twice-per-frame ladder. With the tangent coefficient p, the tap gain is now `3 − 3.26p + 1.54p²`. A separate fit adjusts the step and feedback for the ringing frequency and decay. The correction uses g = min(p, 0.32) so the polynomial stays bounded at high Cutoff. The integrator increment at each stage is divided by `sqrt(1 + A × input² + B × output²)`. A decreases and B increases with g. This retains the low-level response while slowing the stages under drive. Both coefficients remain non-negative. The two substeps, 16-frame coefficient clock and ±4 wet ceiling are unchanged. No preset names or bank IDs enter the model.

### Calibration against the 32-bit VST2

Each render uses a fresh instance with all other effects disabled, full Filter Mix and Master Mix, and the Master Vol dial at 0.5. At 44.1, 48 and 96 kHz, combine Cutoff positions 0.025, 0.12, 0.43, 0.73, 0.83, 0.94 and 0.995 with 61%, 98.7% and 100% Resonance. Send a 0.25 impulse to both channels at frame 256. At frame 8192 start a 4096-frame sine sweep with peaks of 0.055 and 0.5. Its phase at sweep frame j is `2π × 45 × 4096 / (6 × sampleRate) × expm1(6j / 4096)`. Score the impulse from frame 256 through 8191 and the sweep separately over all stereo samples. The [regression test](../tests/EngineTest.cpp) checks low-cutoff decay and selected samples of the louder sweep after removing the master gain.

| Window | Count | v0.8.5 | v0.8.6 | Improved |
|---|---:|---:|---:|---:|
| Impulse and decay | 63 | 85.79% | 99.22% | 62 |
| Sine sweep | 63 | 81.18% | 98.71% | 63 |
| Upper-limit impulse | 27 | 40.84% | 83.14% | 25 |

The 48 kHz impulse at position 0.73 and 61% Resonance fell from 98.894% to 98.848%. The upper-limit grid used 32, 48 and 96 kHz, positions 0.997, 0.999 and 0.9999, 15%, 97% and 100% Resonance, and impulses of 0.2 and 1.0. At 32 kHz and position 0.9999, both versions scored zero at 97% and 100% Resonance. The discrepancy near Nyquist remains unresolved.

### Independent modulation check

After fixing the model, 24 additional tests combined four Cutoff positions (0.09, 0.26, 0.54 and 0.79), three Resonance settings (68%, 96% and 99.5%) and two free LFO shapes (Sine and Ramp Up). Depth was 48% and the rate dial was 0.17. Each stereo render ran for 32768 frames at 48 kHz, with 512 silent frames at the start and 4096 at the end. The left input combined a 137 Hz sine and an 811 Hz square, and the right input combined a 521 Hz sine and uniform noise. Every case improved. The mean score over all samples rose from **88.18% to 98.63%**.

### Rebuilt bank comparison

The earlier bank recordings and exact signal generators were unavailable. This comparison therefore uses a fresh 32-bit VST2 render under Wine and QEMU for each distinct program and tempo. Both APflex versions use that same capture, the same input and the seed logged in whole seconds at instance creation. A clock tick during creation can still affect random modulation. This series has a separate baseline from the historical 99.5042% result.

At 48 kHz, send 131072 stereo frames in blocks of 256 from beat zero. With t in seconds, the 97 BPM input is a sine at 193 Hz on the left and 283 Hz on the right (peak 0.15), plus a sine at 6.37 times that frequency (peak 0.07) and uniform noise from −0.08 to +0.08 (NumPy default_rng, seed 42, left channel first). At 120 BPM use triangles at 113 and 217 Hz, starting at +0.21, with a +0.35 transient every 4001 frames starting at frame zero. Silence the last 16384 frames of each input. Score both channels at offsets 3, 35, …, 227 of each block, including startup and release. Use the same relative RMS formula as before with no DC removal and average the two scores per program before computing the median.

| Rebuilt test | v0.8.5 | v0.8.6 |
|---|---:|---:|
| 97 BPM mean | 95.20132% | 95.23990% |
| 120 BPM mean | 93.37178% | 93.38975% |
| Mean across 1084 comparisons | 94.28655% | 94.31483% |
| Median of 542 program means | 95.59547% | 95.62090% |

All seven program means using BP4 MG HQ increased. The other 535 were unchanged. PilotFilter rose from 92.69188% to 98.75503%, followed by AComplex (+2.62345 points) and Wobble (+2.36159). Of 14 affected tempo scores, 13 improved. Ambient BP at 120 BPM fell from 80.41432% to 80.29548%. See the [per-program scores and seeds](../measurements/v0.8.6/bank.csv).

The rebuilt inputs start immediately. Across the 1084 baseline comparisons the median share of squared error in the first 1024 frames was 87.48%. Startup differences warrant further investigation. All scores above include those frames. The difference between the historical and rebuilt baselines cannot be attributed to the filter change.

## Imported startup in v0.8.7

### Separating master and filter controls

A constant stereo input of 0.25 with unity output and all effects disabled gave 0 at frame zero, 0.125 at frame 32 and 0.25 at frame 64. The frame count stayed fixed at 44.1, 48 and 96 kHz. A separate set of 28 measurements paired seven stages, including single-stage controls. Fading the output of each stage independently failed when a gate fed the enhancer. The reference instead blends dry input with the output of the running chain once, then applies the rising master gain. Auto Pan channel blending and Flanger mix and feedback start at the stored values.

For frame n from 0 to 63 let p = n / 64. Effective master gain and mix are the current linear values multiplied by p. Filter Mix starts at −1 and rises to its saved fraction m as `−1 + p × (1 + m)`. It crosses zero at frame 32 for m = 1. This internal starting value leaves the host parameter range unchanged. The normalized cutoff distance starts at 2 and approaches the first target including modulation. Clamp the distance at 1 for the 80 Hz floor. RingMod keeps its existing startup interpolation. At frame 64 the normal control path takes over.

The [engine](../src/Engine.cpp) arms the ramp on the first block after preparation or reset for active programs marked by the [legacy importer](../src/LegacyPreset.cpp). The optional legacyStartup state property survives a project or bank save. An absent property selects the earlier response. The [engine regression](../tests/EngineTest.cpp) checks LP2 BQ samples across blocks of 1, 17 and 256 frames, master timing at three rates, bypass and native startup.

### Matched comparison

Replay the [v0.8.6 inputs and captures](#rebuilt-bank-comparison) from beat zero with identical 256-frame blocks, program order and seeds. The reference captures and both APflex render sets use the same per-tempo seeds recorded in the previous bank table. All 1084 v0.8.6 scores were checked against that table before averaging. Include startup, silence and tails without any gain matching, DC removal or alignment.

| Window | v0.8.6 | v0.8.7 |
|---|---:|---:|
| First 256 frames | 23.52371% | 99.37537% |
| First 1024 frames | 51.73509% | 99.15468% |
| First 4096 frames | 73.16325% | 99.33828% |
| Full render at 97 BPM | 95.23990% | 98.87906% |
| Full render at 120 BPM | 93.38975% | 98.92932% |
| Both tempos | 94.31483% | 98.90419% |
| Median program mean | 95.62090% | 99.96861% |

All 542 program averages and all 1084 individual full-render scores increased. The number of program averages reaching 99% rose from 39 to 451. FX Pluckster and Pluckster gained 30.598 points each. Irishjig (51.47%) and Glassworks (56.91%) still differ substantially. The historical 99.5042% used different signals and cannot be compared directly to this series.

For the 115 programs with random pan or filter LFOs enabled, the matched mean rose from 93.05630% to 98.80389%. As a sensitivity check, keep the same reference audio and shift only the APflex seed by one second. The means drop to 47.68568% for −1 and 47.67471% for +1. Of 230 comparisons, the logged seed beats both alternatives in 204, ties the better alternative in 22 and trails it by less than 0.0001 percentage points in four. Keep the logged seed in every case. The [seed table](../measurements/v0.8.7/seeds.csv) records all three results. This check does not change how host instances initialize their random stream.

A separate 30-case validation used six processing chains at five sample rates. Scoring every stereo frame of each 4096-frame render gave a mean of 86.87% before and 99.66% after. All 30 cases improved. See the [archived input definitions and scores](../measurements/v0.8.7/README.md).

## Comb level control in v0.8.8

### Locating the difference

At 97 BPM the Irishjig render tracked the reference for more than 12000 frames, then both channels diverged together. Disabling Delay, Reverb and Flanger left the difference in place. With the comb isolated, sustained resonant tones produced nearly the same ratio between reference and APflex on the left and right, even when only one side was loud. Isolated peaks could pass at much higher levels. Measurements at 45% Filter Mix placed the gain on the wet path after feedback and before the dry blend.

### Detector and recovery

The [engine](../src/Engine.cpp) still writes each tap back to its own delay line with signed feedback of 0.99 times normalized Resonance. After DC removal, the larger absolute wet sample drives a shared envelope. At sample rate R, the envelope moves toward that sample by at most 340 / (3R) on the way up or 20 / R on the way down. When the current gain times the envelope exceeds one, the gain falls to the reciprocal of the envelope. Each such event sets a linear step back toward unity over 7.5 seconds. The step stays constant until another peak takes over. Reset, changing modes or re-enabling the filter clears this history. A brief transient can exceed unity.

A separate series of 28 impulses revealed two DC responses. Let p be 1 − 2π × 5 / R rounded to float32. Each channel subtracts its low-pass state from the tap and adds (1 − p) times that difference to the state. CombM uses the host rate for R. CombP uses 44100 at all tested rates. The measured coefficient is the negative ratio of the first residual sample to the first tap.

The [regression tests](../tests/EngineTest.cpp) check both DC coefficients, stereo levels under partial mix, filter changes and the response to three quieter bursts after a strong signal in the opposite channel. The [measurement archive](../measurements/v0.8.8/README.md) defines the stimuli and all scoring windows.

### Results

The [rebuilt bank comparison](#rebuilt-bank-comparison) uses identical inputs, reference captures and logged seeds for both versions. All 1084 baseline scores and seeds match the v0.8.7 table. The other 472 programs outside the comb subset retained identical samples at all scored positions. The historical 99.50416% used different signals and recordings.

| Comparison | v0.8.7 | v0.8.8 |
|---|---:|---:|
| Bank at 97 BPM | 98.87906% | 99.17663% |
| Bank at 120 BPM | 98.92932% | 99.27872% |
| Bank mean | 98.90419% | 99.22767% |
| Median program mean | 99.96861% | 99.97335% |
| Programs averaging at least 99% | 451 | 461 |
| 115 programs with random LFOs | 98.80389% | 98.80833% |
| 70 programs with a comb enabled | 97.09985% | 99.60453% |
| Irishjig | 51.47194% | 98.68693% |
| Timebandit | 68.79016% | 99.99863% |
| 1234 | 99.99716% | 99.99953% |

Of the 70 comb programs, 67 improved. Phazite lost 0.000232 percentage points, Slowfaze lost 0.000133 and Hardcomb lost 0.000009. At individual tempos 128 scores rose and 12 fell. The largest single loss was 0.000472 points rounded up. Glassworks uses BP4 XP HQ and remains at 56.91%. Its feedback and random modulation need further study.

The 48 sustained-tone probes at six rates rose from 29.34910% to 99.99472%. Eight recovery tests rose from 4.16345% to 99.99774%. These measurements informed the model. After choosing the recovery slope, eight new four-burst tests with unequal channel levels scored 99.99909% on average. All eight had scored zero with v0.8.7 because the waveform residual exceeded the reference level. These deliberately resonant signals test the gain detector and do not estimate general listening quality.

## BP4 XP HQ level tracking in v0.8.9

The earlier BP4 XP HQ model held an input peak across many cycles. A short transient could therefore keep the filter on the strong-drive response during a quieter passage. The [engine](../src/Engine.cpp) now tracks rectified amplitude per channel. Each frame moves the level 4% toward the absolute input sample. The resonant response has full level weight up to 0.148 and fades linearly to zero at 0.208. This empirical smoothing is in samples, so its duration varies with sample rate. The cutoff and resonance weights, integrator equations and random generator are unchanged.

The [triangle regression](../tests/EngineTest.cpp) checks 18 samples of a 217 Hz triangle at peak 0.38, full resonance, Cutoff dial 0.79 and 48 kHz. Relative RMS error at these positions fell from 8.65% to 5.42%. The test allows 7%.

The [measurement archive](../measurements/v0.8.9/README.md) includes all results. On 48 isolated sine and triangle calibration cases at three rates, the mean rose from 76.16796% to 84.74570%. Of these, 31 improved, 12 stayed unchanged and five declined, all at peak 0.26. The largest loss was 10.52351 percentage points at 44.1 kHz and dial 0.255. The change improved all 12 additional Glassworks renders at four tempos, from 40.16269% to 56.11968% on average. These separate inputs still show substantial differences from the reference.

### Matched bank

The [rebuilt protocol](#rebuilt-bank-comparison) uses the same reference audio and 1084 initialization seeds as v0.8.8. All baseline scores were verified. Glassworks was used during calibration. Both tempos improved, while the other 541 programs produced identical full renders. The historical 99.50416% used different signals.

| Comparison | v0.8.8 | v0.8.9 |
|---|---:|---:|
| Bank mean | 99.22767% | 99.26218% |
| Bank median | 99.97335% | 99.97335% |
| 115 random LFO programs | 98.80833% | 98.97098% |
| Six BP4 XP HQ programs | 87.36534% | 90.48271% |
| Glassworks at 97 BPM | 34.83017% | 64.14306% |
| Glassworks at 120 BPM | 78.99689% | 87.09245% |
| Glassworks mean | 56.91353% | 75.61776% |
