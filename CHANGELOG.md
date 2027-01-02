# Changelog

## v0.8.9

- Follow short-term input level in BP4 XP HQ near full resonance. A transient has less influence on subsequent notes.
- Add a driven triangle regression and archive matched bank scores, isolated filter measurements and additional Glassworks captures.

## v0.8.8

- Match the level changes of CombP and CombM during sustained resonance. The louder channel controls both wet outputs before Filter Mix.
- Keep feedback and dry audio independent of the gain adjustment. Use the measured DC removal across sample rates.
- Add a stereo regression for both polarities and archive the bank scores, initialization seeds and independent comb measurements.

## v0.8.7

- Restore the first 64 frames of newly imported FXP and FXB programs. Master gain and mix rise together while Filter Mix and Cutoff approach their initial targets.
- Start Auto Pan and Flanger at the imported settings so downstream effects receive the intended opening signal.
- Preserve the previous startup for native presets, bypass and older sessions. No parameter IDs or ranges changed.
- Archive the matched-seed comparison, onset windows and random LFO checks with the release.

## v0.8.6

- Match BP4 MG HQ gain and ringing more closely across the Cutoff range. Each ladder stage now responds to both input and output level under drive.
- Add low-cutoff impulse and full-resonance sweep tests, including 48 and 96 kHz playback.
- Existing sessions using BP4 MG HQ pick up the revised sound. Parameter IDs, ranges, automation and preset formats are unchanged.

## v0.8.5

- Refine LP2, BP2 and HP2 SVF HQ saturation in both integrators and the resonance feedback path. The three filters now track strong signals and high Cutoff settings more closely.
- Advance Cutoff and damping between the two SVF substeps to keep fast sweeps in time with the reference. Correct the frequency dependence of damping. Add a driven gain and phase regression at 48 and 96 kHz.
- Existing projects using these filters pick up the revised sound automatically. Parameter ranges, automation IDs and preset formats are unchanged.

## v0.8.4

- Keep the full Free Auto Pan rate from imported programs and host automation. Rounding to hundredths of a hertz could gradually shift stereo movement in presets such as Pychodel and Laserbrain.
- Add a CLAP test for Pan Rate values between the advertised steps. The parameter ID, range and tempo divisions are unchanged.

## v0.8.3

- Preserve the original Free Stereo Delay dial positions on FXP and FXB import. Converting a dial to milliseconds and back through the host could move an echo by one sample.
- Recall the extra precision independently for each channel in APflex presets, user slots and projects. Existing projects keep their saved times. Sync timing and host parameter IDs are unchanged.

## v0.8.2

- Refine LP2 K20 HQ damping, frequency and headroom for strong signals at low Cutoff above 80% Resonance. Quiet signals retain the previous response.
- Add a driven sweep regression and document how the reference filter's DC offset affects Bad Sci-Fi. The audio path stays silent at rest. Existing controls, presets and automation remain compatible.

## v0.8.1

- Refine BP4 XP HQ damping at low cutoff above 95.5% Resonance. The correction follows the filter settings in any project, including Glassworks.
- Check the driven band-pass response against a measured 200 Hz triangle and retain the existing LP4 XP HQ test. Parameter IDs, preset data and automation are unchanged.

## v0.8.0

- Improve quiet stereo transients when HP2 K20 HQ feeds Xcita. The detector accounts for the reference noise floor without generating audio noise.
- Test silence and stereo triangle peaks through the combined effects. Existing presets and automation retain their parameter values.

## v0.7.9

- Isolate the per-instance Windows-compatible random draw and check 16,384 values against the Windows CRT in MSVC builds.
- Document the K20 silence test. Audio settings and preset behavior are unchanged.

## v0.7.8

- Improve LP4 XP HQ ringing at low cutoff and high resonance, including HollowHills, PonicBlurp and DrippySpace.
- Tighten the impulse decay check and add a driven triangle regression at 610 Hz.

## v0.7.7

- Delay internal limiting in BP2 K20 HQ near full resonance to improve the driven response around 9 kHz.

## v0.7.6

- Give BP2 K20 HQ more internal headroom on strong signals while preserving the tighter limits near full feedback.
- Add a driven 633 Hz square-wave regression at 16 kHz Cutoff and 90% Resonance.

## v0.7.5

- Match the measured cutoff and feedback limits of LP2 K20 HQ and BP2 K20 HQ.
- Update the low-pass response under strong drive and normalize the band-pass gain.
- Add impulse regressions at high cutoff and full resonance.

## v0.7.4

- Match the sample-rate-dependent cutoff and resonance limits measured in HP2 K20 HQ.
- Model the shift in ringing frequency under strong drive near the top of the cutoff range.
- Test high-pass impulses at 32, 44.1 and 48 kHz and a driven square wave at full resonance.

## v0.7.3

- Adapt HP2 K20 HQ feedback to the input peak above 90% Resonance.
- Check driven ringing at 9 kHz Cutoff and full Resonance.

## v0.7.2

- Reduce feedback progressively under strong drive in HP2 K20 HQ.
- Add a driven square-wave regression at 7 kHz Cutoff and 90% Resonance.

## v0.7.1

- Improve HP2 K20 HQ during fast Cutoff sweeps and at high frequencies.
- Add regression tests for the high-pass response at 12,020 Hz and a fast falling Cutoff edit at 83% Resonance.

## v0.7.0

- Refine saturation and damping for LP4 XP HQ and BP2 XP HQ during resonant low-cutoff sweeps.
- Add a 315 Hz sweep regression for both modes and update the bank comparison.

## v0.6.4

- Fix early reverb reflections when sustained input starts partway through an FFT block. Keep the existing response for isolated impulses.
- Add a regression test that aligns the same phrase after two different lengths of silence.

## v0.6.3

- Extend the shared LP4 and BP4 XP HQ response through the upper cutoff range. Shift more of the level-dependent loss into the integrators.
- Bring BP4 onto the same resonance transition as LP4 and test both modes with a rising sine sweep.

## v0.6.2

- Widen the LP4 XP HQ resonance transition. Improve modulated sweeps in HollowHills, PonicBlurp and DrippySpace.
- Extend the impulse decay regression test to 95.5% Resonance.

## v0.6.1

- Refresh the manual source links after the final BP4 strong-drive adjustment. DSP is unchanged from the v0.6.0 tag.

## v0.6.0

- Share the high-resonance response of LP4 XP HQ and BP4 XP HQ. Improve ringing and driven sweeps in Glassworks, SandHz and FiltrPlucks.
- Add a phase and decay regression test for both filters.

## v0.5.17

- Align synced Random Square and Random Triangle draws with the measured half-cycle boundaries in Auto Pan and Filter Mod. This improves RSandH, Cave Troll and Kick Drops at 120 BPM.

## v0.5.16

- Correct RingMod phase resets when Filter Mod moves away from maximum Cutoff. This improves Space Robots and other sounds that sweep down from the top of the dial.

## v0.5.15

- Improve quiet BP4 XP HQ phase alignment using a slope-sensitive all-pass stage.

## v0.5.14

- Check the architecture list reported by lipo before packaging each Intel-hosted Universal build.

## v0.5.13

- Build macOS Universal plug-ins on Intel, cross-compile the ARM64 slice and verify both slices before packaging. Includes the v0.5.12 DSP changes.

## v0.5.12

- Improve BP4 XP HQ phase alignment for quiet, slowly varying signals at high Cutoff and Resonance.

## v0.5.11

- Keep the BP4 XP HQ quiet stopband trim active above 97% Resonance. Preserve the existing gain curve for louder signals.

## v0.5.10

- Improve BP4 XP HQ output levels near 97% Resonance, especially for quiet signals outside the passband.

## v0.5.9

- Reduce driven BP4 XP HQ level error by adjusting feedback on strong signals and steep edges above 98% Resonance.

## v0.5.8

- Reduce BP4 XP HQ output level error at high Cutoff and full Resonance.

## v0.5.7

- Refine BP4 XP HQ at high Cutoff around 97% Resonance with a level-dependent mix of the two band-pass taps.

## v0.5.6

- Refine the BP4 XP HQ readout when the upper part of the Cutoff range and near-maximum Resonance produce a strong output.
- Add a regression test for the driven response against a CamelSpace saw-wave capture.

## v0.5.5

- Refine the BP4 XP HQ pole frequency and decay at low Cutoff and high Resonance.
- Compare the driven response and free decay against original CamelSpace captures.

## v0.5.4

- Refine BP4 XP HQ for strong input at 98% to 100% Resonance.
- Compare the driven response against independent CamelSpace waveforms and noise.

## v0.5.3

- Improve the driven HP4 XP HQ readout at higher Resonance.
- Enable Filter Mod when assigning a pattern to Filter and select SEQ automatically.

## v0.5.2

- Rebalance BP4 XP HQ input saturation, stage damping, and the band-pass readout around 97% Resonance.
- Compare the driven response to independent waveform and noise captures from CamelSpace.

## v0.5.1

- Refine the BP4 XP HQ substep readout and extend its high-resonance damping across a wider cutoff range.
- Validate the response against independent sine and square captures at 48 and 96 kHz.

## v0.5.0

- Improve the BP4 XP HQ response near maximum Resonance, including Glassworks.
- Extend driven resonance tests to BP4 XP HQ at 48 and 96 kHz and refresh the English manual.

## v0.4.10

- Improve LP4 XP HQ phase and resonance at lower Cutoff and high Resonance.
- Add matched-seed preset measurements, driven waveform coverage, and an updated English manual.

## v0.4.9

- Match BP2 K20 HQ peaks at lower Cutoff and near maximum Resonance with level-dependent damping and state headroom.
- Extend the driven K20 waveform regression and update the English manual.

## v0.4.8

- Match driven HP2 K20 HQ transitions more closely at moderate Resonance.
- Verify normal CLAP instance seeding against the measured CamelSpace draws and update the English manual.

## v0.4.7

- Match the measured CamelSpace random LFO sequence in Auto Pan and Filter Mod using a shared 15-bit generator per plug-in instance.
- Preserve the generator position when seeking and add a seeded transport regression.

## v0.4.6

- Preserve fractional Flanger Rate values from legacy presets and host automation to prevent modulation phase drift.
- Add a host-automation regression and update the English manual.

## v0.4.5

- Correct the BP4 XP HQ response during high-Cutoff sweeps.
- Add a maximum-Cutoff impulse regression and update the English manual.

## v0.4.4

- Preserve the measured SVF HQ decay at maximum Resonance.
- Add a long-tail regression for LP2 and BP2 SVF HQ and update the English manual.

## v0.4.3

- Correct the HP2 XP HQ readout at high Cutoff, including the response to Filter Mod sweeps.
- Add maximum-Cutoff impulse regressions at 44.1, 48, and 96 kHz and update the English manual.

## v0.4.2

- Preserve Stereo Delay timing near whole-sample boundaries when converting free delay values through host automation.
- Refine BP4 MG HQ damping at high Resonance and preserve the larger wet peaks measured in the reference.
- Add reference regressions for free delay timing and BP4 MG HQ headroom and update the English manual.

## v0.4.1

- Fix duplicate unit suffixes in VST3 host readouts such as Filter Cutoff and Filter Mod Depth in FL Studio.
- Document the random LFO generator measured in CamelSpace.

## v0.4.0

- Interpolate LP2, BP2 and HP2 SVF HQ coefficients across eight host frames.
- Apply level-dependent damping in the shared SVF feedback path so all three taps follow the measured resonant response.
- Add a reference impulse regression for SVF Cutoff automation and update the English user and engineering manual.

## v0.3.12

- Interpolate K20 HQ coefficients between filter control updates.
- Calibrate the shared K20 pole and output taps at high Cutoff.
- Add K20 reference regressions and update the English manual.

## v0.3.11

- Correct sequencer timing when a triplet pattern ends exactly on the control grid.
- Keep on-grid pattern endpoints stable across host block sizes and update the English manual.

## v0.3.10

- Match the level-dependent BP2 MG HQ response at high Resonance.
- Preserve the larger wet peaks measured in BP2 MG HQ.
- Add a sine and square reference regression and update the English manual.

## v0.3.9

- Match the LP2 Fat state carried through Cutoff coefficient updates.
- Add an impulse regression for LP2 Fat and update the English manual.

## v0.3.8

- Rebuild LP2, BP2 and HP2 SVF HQ with two filter substeps per input sample and calibrate damping at high Resonance.
- Preserve the larger wet peaks measured in the reference SVF filters.
- Add sine and square reference tests and update the English manual.

## v0.3.7

- Match the measured Cutoff automation ramp on the normalized legacy dial.
- Retarget an active ramp from its current value and preserve the filter coefficient clock.
- Add reference tests for rapid Cutoff changes at 48 and 96 kHz and update the English manual.

## v0.3.6

- Replace the HP4 XP HQ and HP4 MG HQ parallel approximations with the oversampled feedback ladder.
- Match the measured HP4 high-pass readouts and input-dependent response. Preserve the larger HP4 XP HQ wet peaks.
- Add reference onset tests at 48 and 96 kHz and update the English manual.

## v0.3.5

- Rebuild BP2 XP HQ around the oversampled feedback ladder and match its measured band-pass taps.
- Calibrate resonance-dependent saturation in BP2 XP HQ and BP4 XP HQ. Preserve wet peaks observed above the previous ceiling.
- Add a reference headroom regression and update the English manual.

## v0.3.4

- Match the measured low-pass and high-pass taps of LP2 XP HQ, LP2 MG HQ, HP2 XP HQ and HP2 MG HQ using the oversampled feedback ladder.
- Match the measured saturation at different input levels and allow the two XP modes to retain their larger wet peaks.
- Add a sine and square regression at two input amplitudes and update the English manual.

## v0.3.3

- Recalibrate LP4 XP HQ, LP4 MG HQ, BP4 XP HQ and BP4 MG HQ from isolated CamelSpace measurements.
- Advance the four-stage ladders twice per input frame and refresh Cutoff on the measured 16-frame clock.
- Add a reference onset regression for all four modes and update the English manual.

## v0.3.2

- Give Init and factory presets independent left and right Stereo Delay timing.
- Preserve saved Follow Left settings and support older projects with a shared timing feel.
- Match the measured Stereo Delay buffer behaviour when changing Rate or tempo.
- Verify both formats, update the English manual, and confirm stable preset audio across both full-bank fixtures.

## v0.3.1

- Match the resonance-dependent saturation curve in LP2 Fat, BP2 Fat and HP2 Fat.
- Match the Tube and Mech transfer curves and the 16-to-1-bit mapping of Bit Red across the legacy Cutoff dial.
- Track cutoff modulation in those nonlinear modes on the 16-sample filter grid.
- Improve high-resonance LP2 SVF HQ response and update the English manual.

## v0.3.0

- Rework the SVF and K20 HQ filter families and the BP2 MG HQ ladder to match measured resonance and modulation behaviour.
- Preserve the scaled band-pass history of legacy selector 33 while cutoff changes.
- Add a sine and square regression for five HQ filter modes at high resonance.
- Raise median waveform fidelity for the affected programs without random modulation from 78.81% to 97.55%, and update the English manual.

## v0.2.13

- Keep band-pass, peaking, and notch output histories consistent through cutoff sweeps.
- Match the measured maximum CombP and CombM feedback and report the longer tail to the host.
- Add seven factory skins and a visual theme editor with a live preview and automatic foreground contrast.
- Compact the layout, draw chevrons on selector buttons, centre the Reverb and Master headings, and move meter ticks outside the level lanes.
- Raise median waveform fidelity to 97.82% across 542 distinct legacy programs and update the English manual.

## v0.2.12

- Hold RingMod carrier frequency for eight frames and ramp toward the first control-grid target at startup.
- Limit filter cutoff at control-grid endpoints before interpolation in the calibrated modes.
- Preserve full precision in the imported cutoff, sequencer level, and modulation values while keeping existing parameter IDs and intervals.
- Raise median waveform fidelity from 96.7% to 97.6% across 542 distinct legacy programs.
- Update the English user and engineering manual and PDF.

## v0.2.11

- Schedule CombP and CombM crossfades from the unrounded target period and use the sequencer envelope directly.
- Raise median waveform fidelity from 95.7% to 96.7% across 542 distinct legacy programs. The supplied 1234 preset reaches 99.93%.
- Update the English user and engineering manual and PDF.

## v0.2.10

- Match the measured Flanger tap rounding, one-millisecond sweep span, and interpolated stereo oscillator.
- Recover the continuous Free Stereo Delay timing curve from impulse tests and use whole-sample offsets at rest.
- Align Random Square and Random Triangle transitions with the 64-frame LFO control grid.
- Raise median waveform fidelity from 92.8% to 95.7% across 542 distinct legacy programs.
- Update the English user and engineering manual and PDF.

## v0.2.9

- Match the reference control grid, waveform interpolation and slew for deterministic Auto Pan and Filter Mod.
- Reconstruct RingMod carrier startup and its modulation timing across host blocks.
- Update the illustrated manual and add regressions for RingMod startup and the filter LFO slew.

## v0.2.8

- Make PDF generation reproducible across checkout paths so the manual can be verified and published on GitHub Actions.

## v0.2.7

- Add an illustrated English user and engineering manual as a PDF, with code links pinned to the release tag.
- Verify the versioned manual in CI and publish it as a download and in each platform archive.

## v0.2.6

- Match the measured 64-sample sequencer timing for Trance Gate, Auto Pan and Filter Mod. Ignore ties into and out of muted steps.
- Refine the conventional filter coefficient timing and the fixed RingMod carrier.
- Reduce excess gain in the LP4 and BP4 XP/MG HQ modes between calibration points.
- Raise the median waveform score across 542 distinct legacy programs from 86.2% to 91.2% on the same two fixtures.

## v0.2.5

- Preserve the measured sequencer onset at zero Attack.
- Align square and ramp Auto Pan transitions with the reference slew.
- Raise the median waveform score across the supplied legacy programs to 86.2% on the two comparison fixtures.

## v0.2.4

- Preserve stored step levels in either VOL editing mode. Normalize overlong step envelopes, restore full Shuffle, and preserve the legacy timing choice at exact divisions.
- Process Enhancer after Auto Pan and Multimode Filter, following the measured signal path.
- Calibrate the free modulation clocks and the half-cycle timing of random modulation. Improve the RingMod carrier phase and smoothing.
- Match the measured synchronized Stereo Delay sample offsets and Damping response. Refine the Flanger delay and modulation clock.

## v0.2.3

- Constrain Filter Mod to the reference cutoff range while preserving lower cutoff values already stored in APflex projects.
- Match the measured free-running Filter Mod rate and the triangle and square start phases.
- Recalibrate LP2 SVF HQ and LP2 K20 HQ to remove excess gain at intermediate resonance settings.
- Compare the supplied CamelSpace library against the original DLL and document the per-preset waveform and level measurements.

## v0.2.2

- Match the Xcita envelope target and its level-dependent release through silent passages. Preserve the reference clipping threshold on its processed branch.
- Continue the Softsat transfer above unity, including its measured polarity reversal at high input levels.

## v0.2.1

- Match the measured Xcita filter, linked stereo envelope and Softsat transfer. Verify both controls alone and together on sine and square inputs.

## v0.2

- Start new instances and Initialize with all effects and pattern routes off.
- Place the preset name between horizontal navigation arrows in the header and compact the editor.
- Match measured Fat filter compression, RingMod and Formant carrier timing, Tube and Mech drive, and Bit Red quantization. Compare all 34 filter slots with sine and square inputs.

## v0.1.16

- Apply saved Master output, mix, and bypass settings from the first audio sample after preparation or reset. Keep smoothing changes made during playback.

## v0.1.15

- Match the shared stereo flanger feedback path and calibrate its sweep against reference renders.
- Correct deterministic Auto Pan waveform phase and polarity. Restore the Stereo Delay cutoff minimum of 80 Hz.
- Open APflex presets, APflex banks, and CamelSpace FXP/FXB files by dragging them onto the editor.
- Remember the last preset and bank folders independently. Reuse the last editor size for new instances and retain project-specific sizes.
- Compact the header and align the preset, bank, search, settings, and about controls.

## v0.1.14

- Fix the Windows editor build for typed knob values and use conforming C++17 lambda handling on MSVC. This release includes the long reverb, XY import and interface updates from v0.1.13.

## v0.1.13

- Extend isolated and sustained reverb tails using longer stereo measurements at the 24 calibrated room sizes. Report the extended decay to the host.
- Restore CamelSpace XY assignments from FXP and FXB, and use the reference dial scales for pad display and gestures.
- Open new editors at 684 × 600, add direct A/B bank access and searchable preset names, and allow typed knob and timing values.
- Add three skins, an eight-colour theme editor, installed typefaces and portable theme files. Both meter channels share their colours.

## v0.1.12

- Restore the resonance-dependent band-pass response of legacy selector 33 in imported programs such as Formant Chops and Scribble.
- Preserve the original preset values and expose the reference's numeric label for the legacy selector to the host.

## v0.1.11

- Add sustained-input room measurements at all 24 Size settings and retain isolated impulse responses.
- Keep the selected response through its decay. Limit convolution work and storage to the required tail partitions.
- Add a driven-signal regression for the Size 97 reverb tail and document the two silent legacy filter programs.

## v0.1.10

- Fix the preset library menu build on MSVC. This release includes the library browser and room measurements from v0.1.9.

## v0.1.9

- Browse installed personal presets by bank from the preset readout. Step through programs in the selected bank and load patterns from the installed library.
- Calibrate eight additional reverb Size settings used in imported programs, including REV Small Hall, REV Medium Mix, REV Church Hall, and REV Large Cavern.

## v0.1.8

- Match the reference filter menu names and order, all ten LFO shapes, and the Steps popup actions.
- Use measured reference ranges and tapers for visible knobs while retaining older natural-value host settings.
- Remember each editor size in host project state and add Settings and About buttons.
- Keep new factory and randomized values within the reference dial ranges.
- Calibrate Flanger Feedback to the measured 0–0.95 range and retain its original first-tap gain.
- Give CombM negative feedback while preserving existing selector IDs.
- Match primary low-pass, band-pass, high-pass, Fat, peaking, and notch responses using calibrated equations.
- Import the physical cutoff value with its full precision.
- Reproduce measured stereo room responses through streaming convolution with no added plug-in latency.
- Spread long-tail spectral products across incoming samples and retain preset/state parameter IDs.
- Verify primary filter gains, stereo room onset, late tails, reset, and convolution history wraps.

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
