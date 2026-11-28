# APflex v0.1.7 Technical Documentation

Project author **wavelogik**.

## Architecture

- `src/Parameters.h` defines the IDs and ranges for 56 effect parameters and the structure of eight patterns. Each pattern contributes 36 parameters, for 344 parameters in total. Parameter IDs and ordering are part of session compatibility.
- `src/Engine.cpp` implements the C++17 DSP engine independently of JUCE. Each call processes a sample from each channel. For mono VST3 tracks the processor sends the same input to both channels and averages the results.
- `src/Processor.cpp` connects the engine to JUCE AudioProcessor, AudioProcessorValueTreeState (APVTS), host transport, MIDI, and serialization. Both formats use the same processor. The CLAP wrapper exposes a stereo input and output.
- `src/Editor.cpp` implements the resizable three-column editor. Ordinary controls use APVTS attachments. The step grid and XY pad send parameter gestures for host automation. The editor reads the meter and playheads at 30 Hz.
- `src/Presets.h` defines 128 original factory sounds across eight families, each with 16 variations. Seeded step variations are deterministic across builds.
- `src/vendor/LogisthReverb.h` contains the MIT-licensed logisth feedback delay network. APflex uses its Hall algorithm. [Upstream sources and notices](../licenses/THIRD-PARTY.md)

## Signal path

```mermaid
flowchart LR
    IN[Mono or stereo input] --> G[Gate]
    G --> E[Enhancer]
    E --> P[Auto Pan]
    P --> F[Multimode Filter]
    F --> FL[Flanger]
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

- **Gate and pan.** The step envelope applies gain to both channels. The panner blends each input channel toward the stereo average by Depth, then applies channel gains of `1 - p` and `1 + p`. The maximum full-width change takes 10 ms. At full depth, equal stereo inputs produce up to twice the single-channel level on either side while preserving their sum.
- **Enhancer.** A one-pole filter separates the upper band for harmonic shaping. Saturation blends the signal with a `tanh` response. Both run at the host sample rate.
- **Filter.** A topology-preserving state variable filter provides low-pass, band-pass, high-pass, Peak, and Notch outputs. The driven modes shape the input before the state update. Comb returns a stereo feedback delay with a period based on Cutoff. The target period updates every 16 samples and rounds to a whole-sample tap. The engine takes 10 ms to crossfade between the old and new taps. Resonance sets the repeat gain up to 94%. A first-order DC blocker filters the wet output. Ring multiplies the input by a sinusoid. Modulation maps to frequency logarithmically and uses a narrower sweep in Comb mode. The filter frequency is capped at 45% of the sample rate. The SVF coefficient updates every eight samples.
- **Delays.** Flanger and Stereo Delay use circular buffers and linear interpolation. Stereo Delay allocates up to 36 seconds per channel to cover a dotted whole note at 20 BPM. Its feedback coefficient is 0.8 times Feedback, and the repeat passes through two-pole low-pass and 300 Hz high-pass filters. The low-pass corner follows Damping with a sample-rate ceiling and frequency-dependent Q. At full Mix, half of the filtered echo is added to full-level dry audio. The right timing feel may follow or override the left, with Follow Left as the default for older states. Reset invalidates the written span of each circular buffer. The flanger feeds both taps with the stereo average and sweeps over one millisecond at full depth, with a quarter-cycle offset between taps. Its full Mix averages the dry and wet paths. It keeps input history while disabled and smooths wet level, base delay, sweep depth, and feedback with an 8 ms time constant. Its feedback line scales the input by one minus the absolute feedback coefficient, keeping the loop bounded by the peak of its input.
- **Reverb.** The logisth Hall algorithm uses 16 feedback delay lines, a Householder matrix, input diffusion, and damping. Size changes the target RT60 from 0.2 to 6.09 seconds. The delay lengths stay fixed so the wet onset is independent of Size. Full Mix retains half of the dry signal. At Size 50%, the first wet response starts around 25 ms, with a diffuse tail.
- **Master.** Global Mix, Output, and Bypass use 8 ms smoothing. Gate and modulation use 1 ms smoothing. The plug-in reports zero latency and a settings-dependent tail. The output is unbounded by a limiter.

## Timing and events

The processor reads quarter-note position (PPQ), tempo, time signature, and playing status from `AudioPlayHead`. During playback with valid PPQ, each block starts at the host's reported position. Each sample advances the internal position by `BPM / (60 × sampleRate)`. The engine clamps tempo to 20–400 BPM and uses 120 BPM when the host gives none. With no position, or while the host is stopped, the engine advances an internal clock. Pattern length is measured in host bars. A 6/8 bar spans three quarter notes. LFO and delay divisions are note values relative to a quarter note.

Each destination has its own ordered list of patterns. The absolute pattern-cycle index selects a pattern modulo the list length. Positive swing postpones the second step in each pair by its setting times the unswung step duration, up to 90%. Decay spans at least 5% of the current step. A tied transition interpolates between levels in step-relative time, from the end of Sustain on the current step to the end of Attack on the next. A tie on the last step joins it to the first step of the same pattern, including when a destination cycles through several patterns.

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
| Reverb, Size 50% | Full Mix retains a 0.5 dry impulse. The opposite-channel wet response starts at about 26 ms. | Half-dry mix and a tuned open-source Hall network with fixed onset |

The flanger retains a peak bound in its feedback loop. The reverb retains an independently implemented decay and stereo response.

## Validation

`apflex_dsp_test` tests opening and closing of the gate, independent destination routing, time signature, MIDI triggers, ties, swing and minimum decay, panner gain and slew, the Comb impulse response, independent echo timing and damping, reset, stereo flanger response and continuity across buffer wraps and bypass transitions, high feedback peak bounds, 34 filter selector values, reverb onset and decay, bypass, and 128 factory preset ranges. Signal tests exercise 44.1, 48, and 96 kHz.

On Linux, `apflex_format_test` loads the compiled CLAP and VST3 libraries, creates instances, supplies transport data, processes audio, and checks the actual gate output. It covers VST3 mono and stereo, CLAP stereo, and CLAP automation and state round-tripping. The `--gui` option embeds the CLAP editor in an X11 window. GitHub Actions runs this check under Xvfb. Listening comparisons and compatibility with specific DAWs require separate sessions.

## Build and release workflow

1. Increment `project(APflex VERSION …)` in CMake and update the documentation and `CHANGELOG.md`.
2. Build both formats and run CTest before committing. A push to `master` runs the three-platform build matrix.
3. Tag and push the release commit. The initial Git tag is `v0.1` for CMake version `0.1.0`. Patch releases use the full version, for example `v0.1.1`.
4. After all tag jobs pass, the workflow publishes a GitHub Release with three archives and a SHA-256 checksum file. Each archive includes VST3, CLAP, the guides, and license notices.

The release targets are Windows x64, Linux x86-64, and universal macOS. The workflow produces archives without installer, signing-certificate, or notarization steps. Each binary package corresponds to its tag and pinned dependency revisions.

## Legacy program import

The legacy preset reader handles the CamelSpace CaS1 chunk variant of FXP and FXB, and version 1 CSP pattern files. Parsing validates the container signature, version, program count, finite values, and every read boundary before changing processor state. FXP accepts the zero payload length written by the supplied example. FXB requires all 64 programs to parse before replacing a bank.

The conversion maps normalized source values to APflex's named parameters, translates combined rhythmic selectors into note divisions and timing feels, and transfers all 128 step levels, ties, and 24 route flags. Output gain follows the measured power response. Cutoff and free echo time use lookup interpolation from the DLL's displayed parameter values. Native preset and host state store an optional name field with schema 1.

Legacy selector values 10–33 are appended after the original ten filter modes. The two additional delay/ring values share the corresponding engine branches. Extended linear responses use two parallel state-variable sections fitted from reference impulse responses at three resonance settings. Interpolation constrains positive frequency ratios and damping. Fitted responses and nonlinear modes remain approximations, especially outside measured frequency and resonance settings. Filter output clips at a magnitude of two, following the reference's observed peak bound.

The reverb uses the logisth Hall network with decay and damping interpolated from five measured Size settings. Its onset and decay envelope are calibrated, while individual reflections and the stereo waveform remain independently implemented. Full sonic equivalence across all imported programs has not been established.

Reference banks, proprietary DLLs, and skin graphics remain external input files. Shipped code and regression fixtures contain independently written implementations, synthetic presets, and response calibration values. Converted personal libraries can be exported locally without adding the original assets to the repository.

## Reference control layout

The editor uses an independently drawn cyan/violet skin with reference control positions and relative sizes. A single readout displays hovered parameter values and opens preset/file operations. Combined rhythmic dials write the existing division and feel parameters. LFO and SEQ source buttons retain the existing source parameter IDs. Filter Mod has an appended version-3 enable parameter so disabling modulation preserves its source. Older states default that enable parameter to On and retain the existing Off source semantics.

The format GUI smoke test resizes the editor through CLAP and sizes its parent window from the plug-in's reported dimensions. This exercises the taller layout without clipping the bottom controls.
