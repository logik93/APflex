# APflex v0.1.4 Technical Documentation

Project author **wavelogik**.

## Architecture

- `src/Parameters.h` defines the IDs and ranges for 53 effect parameters and the structure of eight patterns. Each pattern contributes 36 parameters, for 341 parameters in total. Parameter IDs and ordering are part of session compatibility.
- `src/Engine.cpp` implements the C++17 DSP engine independently of JUCE. Each call processes a sample from each channel. For mono VST3 tracks the processor sends the same input to both channels and averages the results.
- `src/Processor.cpp` connects the engine to JUCE AudioProcessor, AudioProcessorValueTreeState (APVTS), host transport, MIDI, and serialization. Both formats use the same processor. The CLAP wrapper exposes a stereo input and output.
- `src/Editor.cpp` implements the resizable three-column editor. Ordinary controls use APVTS attachments. The step grid and XY pad send parameter gestures for host automation. The editor reads the meter and playheads at 30 Hz.
- `src/Presets.h` defines 128 original factory sounds across eight families, each with 16 variations. Seeded step variations are deterministic across builds.
- `src/vendor/LogisthReverb.h` contains the MIT-licensed logisth feedback delay network. APflex uses its Room algorithm. [Upstream sources and notices](../licenses/THIRD-PARTY.md)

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

- **Gate and pan.** The step envelope applies gain to both channels. The panner uses gains of `sqrt(1 - p)` and `sqrt(1 + p)` for `p ∈ [-1, 1]`. Gain is unity at center, and an extreme pan position can add about 3 dB to the remaining channel.
- **Enhancer.** A one-pole filter separates the upper band for harmonic shaping. Saturation blends the signal with a `tanh` response. Both run at the host sample rate.
- **Filter.** A topology-preserving state variable filter provides low-pass, band-pass, high-pass, Peak, and Notch outputs. The driven modes shape the input before the state update. Comb uses short feedback delay, and Ring multiplies the input by a sinusoid. Modulation maps to frequency logarithmically. The filter frequency is capped at 45% of the sample rate. The SVF coefficient updates every eight samples.
- **Delays.** Flanger, comb, and stereo delay use circular buffers and linear interpolation. The stereo delay allocates up to 18 seconds per channel to cover a dotted whole note at 20 BPM. Its feedback is limited to 94% and passes through a low-pass filter. Reset invalidates the written span, which remains valid when the write position wraps. The flanger keeps dry input history while disabled and smooths wet level, base delay, sweep depth, and feedback with an 8 ms time constant. Its feedback line scales the input by one minus the absolute feedback coefficient, keeping the loop bounded by the peak of its input.
- **Reverb.** The logisth Room algorithm uses 16 feedback delay lines, a Householder matrix, input diffusion, early reflections, and damping. Size changes the line lengths and the target decay between 0.3 and 5 seconds.
- **Master.** Global Mix, Output, and Bypass use 8 ms smoothing. Gate and modulation use 1 ms smoothing. The plug-in reports zero latency and a settings-dependent tail. The output is unbounded by a limiter.

## Timing and events

The processor reads quarter-note position (PPQ), tempo, time signature, and playing status from `AudioPlayHead`. During playback with valid PPQ, each block starts at the host's reported position. Each sample advances the internal position by `BPM / (60 × sampleRate)`. The engine clamps tempo to 20–400 BPM and uses 120 BPM when the host gives none. With no position, or while the host is stopped, the engine advances an internal clock. Pattern length is measured in host bars. A 6/8 bar spans three quarter notes. LFO and delay divisions are note values relative to a quarter note.

Each destination has its own ordered list of patterns. The absolute pattern-cycle index selects a pattern modulo the list length. Swing moves the boundary within each two-step pair. Attack starts at zero or from the level of the preceding tied step. A tie on the last step wraps around when a single pattern is looping.

MIDI notes reach the sequencer at their sample offset within the block. Triggering a pattern sets a temporary pattern selection and phase for one destination. A seek larger than 0.25 quarter notes, or re-anchoring to a playing transport, clears the temporary selection. MIDI CC values are staged in atomic slots and forwarded to the host on a 60 Hz message-thread timer. This gives seven-bit CC resolution and latency determined by message-thread scheduling. The engine snapshots host parameters at the start of each block. As a result, large edits from the GUI may take more than one block to apply completely.

## Audio thread and state

The processor allocates delay buffers during `prepareToPlay`. The normal audio path reads cached atomic APVTS values, uses MIDI metadata without constructing owning MIDI messages, and publishes playhead and peak values atomically. File I/O and editor changes run off the audio thread. At 48 kHz, the two stereo delay buffers use approximately 6.6 MiB combined, before reverb storage and host overhead.

Schema 1 uses the `APflexState` root for named parameter values, preset slot number, XY assignments, knob drag mode, and CC mappings. The host receives JUCE's binary XML container. User files use plain XML with distinct roots for presets, banks, and patterns. Restore matches known IDs, rejects unsupported schema versions, and constrains values to registered ranges. A bank contains a bank index and changed slots. The DAW project stores the instance's current settings. Export a separate bank file to retain its user slots across instances.

Preserve released parameter IDs across updates. When changing a field's meaning, migrate older state where appropriate and verify save and restore in both formats before changing the schema.

## Validation

`apflex_dsp_test` tests opening and closing of the gate, independent destination routing, time signature, MIDI triggers, ties, echo timing, reset, flanger continuity across buffer wraps and bypass transitions, high feedback peak bounds, ten filter modes, tails, bypass, and 128 factory preset ranges. Signal tests exercise 44.1, 48, and 96 kHz.

On Linux, `apflex_format_test` loads the compiled CLAP and VST3 libraries, creates instances, supplies transport data, processes audio, and checks the actual gate output. It covers VST3 mono and stereo, CLAP stereo, and CLAP automation and state round-tripping. The `--gui` option embeds the CLAP editor in an X11 window. GitHub Actions runs this check under Xvfb. Listening comparisons and compatibility with specific DAWs require separate sessions.

## Build and release workflow

1. Increment `project(APflex VERSION …)` in CMake and update the documentation and `CHANGELOG.md`.
2. Build both formats and run CTest before committing. A push to `master` runs the three-platform build matrix.
3. Tag and push the release commit. The initial Git tag is `v0.1` for CMake version `0.1.0`. Patch releases use the full version, for example `v0.1.1`.
4. After all tag jobs pass, the workflow publishes a GitHub Release with three archives and a SHA-256 checksum file. Each archive includes VST3, CLAP, the guides, and license notices.

The release targets are Windows x64, Linux x86-64, and universal macOS. The workflow produces archives without installer, signing-certificate, or notarization steps. Each binary package corresponds to its tag and pinned dependency revisions.
