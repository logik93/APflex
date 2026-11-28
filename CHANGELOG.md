# Changelog

## v0.1.4

- Preserve delay-line history across buffer wraps to prevent recurring audio interruptions in Flanger, Comb, and Stereo Delay.
- Fade the flanger in and out, smooth its delay and feedback controls, and normalize its feedback input to control peak gain.

## v0.1.3

- Fix the output meter build on Windows with MSVC.

## v0.1.2

- Expose compiler errors in GitHub Actions annotations to make cross-platform build failures easier to diagnose.

## v0.1.1

- Translated the user guide, technical documentation, build instructions, changelog, and third-party notices to English.
- Rebuilt the VST3 and CLAP packages with the updated documentation and version metadata.

## v0.1

- Initial APflex rhythmic multi-effect in VST3 and CLAP.
- Eight 16-step patterns with step envelopes, ties, swing, and independent routing to the gate, panner, and filter.
- Ten filter modes, two LFOs, an enhancer, a flanger, stereo delay, and reverb from the open-source logisth project.
- A three-column editor with the XY pad, output meter, and sequencer in the center. Includes MIDI CC learn, note-triggered patterns, host automation, and project state.
- 128 original factory presets, file operations for presets, banks, and patterns, and randomization for active modules.
- GitHub Actions builds for Windows x64, Linux x86-64, and macOS Universal. Successful tagged builds publish release packages.
