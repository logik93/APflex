# Changelog

## v0.1.7

- Match reference control positions, proportions, and module ordering while retaining the APflex palette.
- Add a transparent geometric rendition of the supplied wavelogik AP mark with a flex wordmark.
- Use On, Sync, LFO, and SEQ buttons and rotary synchronized Rate and Length controls.
- Display parameter values in the shared readout and place file operations in its menu.
- Keep the selected Filter Mod source when its enable button is switched off.
- Resize the embedded editor host window to the reported plug-in dimensions.

## v0.1.6

- Import CamelSpace FXP presets, 64-program FXB banks, and CSP step patterns.
- Retain imported program names in native presets, banks, and host state.
- Preserve all 34 filter selector values found in the supplied banks and add calibrated extended responses.
- Calibrate primary filters, gain mapping, rhythmic selectors, and reverb decay range from reference renders.
- Expand synchronized timing and free echo ranges for legacy programs.
- Place Reverb and Master side by side and add previous/next controls to filter and LFO selectors.
- Add synthetic regression coverage for legacy file parsing and all filter selector values.

## v0.1.5

- Delay the second step of each swing pair, glide directly between tied levels, and retain a short envelope fade at minimum Decay.
- Calibrate Auto Pan gain, stereo width, and square-wave transitions against black-box reference renders.
- Calibrate the Comb filter's delayed wet path, resonance, and modulation range.
- Match Flanger's mono feed, stereo tap spread, and Mix response while retaining its feedback gain bound.
- Preserve dry gain in Stereo Delay, calibrate the repeat damping, and add separate left and right timing feels.
- Match Reverb's dry gain at full Mix and tune the diffuse onset and decay against the reference impulse response.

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
