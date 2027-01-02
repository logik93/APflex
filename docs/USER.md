# APflex User Guide

For an illustrated walkthrough and engineering reference, see the [APflex manual (PDF)](APflex-Manual.pdf).

APflex adds rhythm and movement to incoming audio. Insert it on a synth, guitar, drum loop, or bus in your DAW. Use a stereo track to hear the full panning range and separate left and right echoes.

## Install

Download the archive for your operating system from [GitHub Releases](https://github.com/logik93/APflex/releases). Extract it and copy the entire `APflex.vst3` bundle or the `APflex.clap` file or bundle to a directory your DAW scans. Refresh the DAW's plug-in list if needed.

| System | VST3 location | CLAP location |
| --- | --- | --- |
| Windows x64 | `C:\Program Files\Common Files\VST3` | `C:\Program Files\Common Files\CLAP` |
| Linux x86-64 | `~/.vst3` | `~/.clap` |
| macOS Universal (Apple Silicon and Intel) | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/CLAP` |

VST3 supports mono and stereo tracks. CLAP exposes stereo ports in this version. Confirm that your DAW supports the selected format and scans its installation directory. macOS can restrict loading based on its Gatekeeper and signing settings.

## Make a rhythm

1. Insert APflex on a stereo track and start playback. **Init** starts with every effect and route off. To make a rhythm from Init, turn on **Master** and **Trance Gate**. The first gate activation assigns the selected pattern.
2. Select **Steps → Vol Every 4**. With a 4/4 project and **Bars = 1**, the gate opens on each quarter note.
3. Drag over the columns to change step levels. Right-click a column to clear it. Click the button under a column to tie the step to the next one.
4. Shorten **Sustain** for a tighter pulse or increase **Decay** for a softer close. Turn down **Global Mix** to bring some of the input back into the blend.
5. Browse the 128 factory presets with the arrows beside the preset name in the top bar. Click the name to open the category menu or select **Initialize**.

## Step sequencer

The eight tabs select a pattern for editing. Each pattern has 16 steps. With **VOL** enabled, drag a column to set any level from 0% to 100%. With **VOL** disabled, editing toggles steps between off and full. Switching **VOL** preserves the stored levels and their playback.

**GATE**, **PAN**, and **FILTER** assign the selected pattern to a destination. Assigning a destination enables its module and selects **Steps** for Auto Pan or Filter Mod where applicable. Each destination loops through its routed patterns in ascending order. The colored marks at the top of each column show the current step for each destination. The gate can alternate between patterns 1 and 2 while the filter loops pattern 3.

- **Length** sets a complete pattern from 16/1 dotted to 1/2 triplet. Dotted (*), straight, and triplet (T) values share the knob.
- **Attack**, **Sustain**, and **Decay** set envelope times as percentages of the current step. Decay has a minimum fade of 5% of the step. A tie glides directly to the next level from the end of Sustain through the next Attack.
- **Shuffle** delays the second step of each pair while keeping the pair's total duration fixed.
- **Copy** and **Paste** transfer levels, ties, step mode, and assignments. **Steps** opens the pattern menu listed below.

For the sequence to start at the right musical position, the DAW must supply its beat position. If that position is unavailable, the sequencer uses an internal clock at the host's tempo or 120 BPM when the host supplies no tempo.

## Effect modules

The XY pad and output meter are above the sequencer. Auto Pan, Multimode Filter, Filter Mod, and Enhancer are on the left. Flanger, Stereo Delay, Reverb, and Master are on the right.

| Module | Controls and behavior |
| --- | --- |
| Trance Gate | Changes the signal level with the sequencer. The on/off switch is beside the step editing tools. |
| Enhancer | Xcita blends a processed high-frequency contribution, followed by Softsat gain and compression. |
| Auto Pan | Depth sets the range of motion and blends the input toward mono. At full depth the panner moves the combined signal between the channels. Choose an LFO with one of ten shapes or use Steps. With Steps, a full step pans toward the left and a zero step pans toward the right. |
| Multimode Filter | Select the original named BQ, Fat, HQ, CombP, CombM, RingMod, Formant, Tube, Mech, or Bit Red modes. Cutoff sets the frequency, Resonance sets the emphasis or feedback, and Mix blends the output. Comb uses a short feedback delay that replaces the input at full Mix. |
| Filter Mod | Modulates Cutoff using an LFO or Steps. Depth sets the modulation range. Start around the middle of the cutoff control for a wide bidirectional sweep. |
| Flanger | Uses a short, changing delay. Delay, Rate, and Depth shape the sweep. Feedback changes the resonances and increases the sustained wet level. The wet signal is stereo from a summed input. With Mix at 100%, half of the original stereo signal remains. |
| Stereo Delay | Sets independent echo times for left and right. Feedback adds repeats, Damping darkens them, and Mix adds the echoes while retaining the original level. With Sync selected, each Rate knob includes straight, triplet, and dotted divisions. |
| Reverb | Size changes the dimensions and decay of the room. Mix sets how much reverb you hear. With Mix at 100%, half of the original signal remains. |
| Master | Global Mix blends the input and processed signal. Output changes their combined level. Bypass crossfades to the original input. The two meters next to XY show output peaks. |

For Auto Pan, Filter Mod, and Stereo Delay, enable **Sync** for note divisions with straight, triplet, or dotted timing. **Free** uses Hz for LFO rates and milliseconds for delay times. Click a knob, type its value in the displayed unit, and press Enter. Escape cancels. A synced timing dial accepts its note label, including T for triplets or * for dotted notes. Drag to adjust continuously. Double-click a continuous knob to restore its default. Use the knob's context menu to switch between linear and circular dragging.


At full Xcita, its output is limited to ±0.999 before Softsat. Lower Xcita settings blend that signal with the input and can retain peaks above unity. With Softsat active, the transfer peaks at unit input magnitude and descends beyond it. Driving the input well above unity can reverse polarity and produce peaks above 0 dBFS in the floating-point signal path.

## XY pad and MIDI

Assign a continuous parameter to each axis with the **X** and **Y** menus. Drag the point to change both parameters. A DAW can record the movement as automation for the assigned parameters.

To learn a MIDI CC, right-click the control or the XY pad, choose **MIDI Learn** for the control or axis, and move a MIDI controller routed to the plug-in. Use **Remove MIDI mapping** to remove an assignment or **Cancel Learn** to stop waiting for a CC.

Enable **MIDI Trigger** to switch patterns with notes. Use MIDI note numbers because DAWs can label octaves differently.

| Destination | MIDI note numbers for patterns 1 to 8 |
| --- | --- |
| Gate | 48–55 |
| Filter | 60–67 |
| Pan | 72–79 |

A note restarts the chosen pattern for that destination. A transport seek or switching off **MIDI Trigger** restores the normal pattern order. Enable the destination effect and select **Steps** for Auto Pan or Filter Mod to hear the change.

## Save settings

Your DAW project stores the current sound, all eight patterns, CC mappings, and the XY assignments. Use **Files** to transfer settings between hosts.

| Extension | Contents |
| --- | --- |
| `.apflexpreset` | Parameters, patterns, and mappings for one instance |
| `.apflexbank` | User overrides for up to 64 slots in bank A or B. Remaining slots use factory settings. |
| `.apflexpattern` | The levels, ties, step mode, and assignments for one pattern, available from the **Steps** menu |

To save a custom bank slot, select a preset slot, edit the sound, and choose **Files → Store current in selected slot**. Then export it with **Save bank A** or **Save bank B**. Bank A covers the first 64 slots. Bank B covers the remaining 64. Export the bank to keep its custom slots outside the current instance.

**Randomize** changes settings in active modules and generates new levels and ties for the selected pattern when step modulation is active. Save any sound you want to keep before randomizing.

CamelSpace FXP files open through **preset readout → Files → Load preset**. Use the **preset readout → Files → Import CamelSpace bank into A** or **B** for a 64-program FXB bank. The import replaces the selected bank. Export the current bank first to retain its custom slots. Select imported programs with the preset menu or previous/next buttons, and export converted banks as .apflexbank.

Drop one `.apflexpreset`, `.fxp`, `.apflexbank`, or `.fxb` file onto the editor to open it. For a CamelSpace bank, choose **Bank A** or **Bank B** to replace those slots. Preset and bank dialogs remember their most recent successful load or save folders separately, including files opened by dropping them.

Use **Steps → Load Preset** for CamelSpace CSP files. The import preserves the selected pattern's destination assignments. Converted programs retain their original names and all eight step patterns. Imported names are saved with presets and DAW project state.

Filter names follow the reference menu while preserving the selector values found in legacy banks. These modes use calibrated responses and original DSP implementations. Some extended modes and interpolated reverb settings still differ from CamelSpace. The imported bank settings provide the basis for further comparisons.

In v0.2.3, Filter Mod follows the reference dial's 80 Hz lower limit. Existing APflex presets that set Cutoff below 80 Hz keep their saved setting. LP2 SVF HQ and LP2 K20 HQ use recalibrated responses, which can change the level and tone of projects that use those modes. Settings and imported bank slots carry over automatically.

The editor uses an original dark, cyan, and violet design. The panner and filter modules occupy the left column, XY and the sequencer occupy the center, and flanger, delay, reverb, and master occupy the right. Reverb and Master are next to each other below the delay. Filter mode and LFO shape selectors include previous/next buttons.

The header uses the supplied wavelogik AP mark with a flex wordmark on a transparent background. The editor follows the reference control positions and proportions in a compact 1140 × 812 layout. On and Sync are buttons. LFO and SEQ are separate source buttons. Rate and Length remain rotary controls when synchronized, with triplet and dotted divisions included in their travel. Parameter values appear in the shared readout when a control is under the pointer. Open the readout menu for presets and file operations. The Filter Mod On button retains the selected source while the module is off.

The reverb uses 24 measured room sizes. Sustained instruments use responses measured with continuous audio, while isolated single-sample impulses retain their original calibration. The room holds the sustained response through the decay. The reference also changes its response with input level; that behavior is not fully reproduced by the current convolution model. Size blends between the captured settings, and Mix retains half of the dry signal at its maximum. Large rooms use extended stereo measurements past 3.16 seconds. Tail duration depends on Size and on whether the input is an isolated impulse or a sustained sound. Changing sample rate resamples the captured response. Imported settings retain their physical cutoff frequency, including the precision hidden by the original integer display.

## Settings, About, and window size

Drag the lower-right corner to resize the interface. New instances use the most recently chosen width on this computer, starting at 684 × 546 pixels. An instance saved in a DAW project reopens at its saved width. Sound presets and banks carry sound settings.

**Settings** offers interface sizes from 50% to 150% and linear or circular knob dragging. **About** shows the version, author wavelogik, feature description, supported platforms, project address, and open-source license.

## Reference control ranges

The visible knobs follow the measured reference ranges and dial direction. Older APflex projects may retain values outside these ranges through host automation; the editor shows the nearest endpoint without changing the stored value until the knob is edited.

| Control | Visible range |
| --- | --- |
| Auto Pan, Filter Mod, Flanger free Rate | 0–8 Hz |
| Filter and Stereo Delay Cutoff | 80–16000 Hz, using the measured nonlinear taper |
| Flanger Delay | 0.1–10 ms |
| Flanger Feedback | 0–95% |
| Stereo Delay free L/R Rate | 6000–42 ms, decreasing clockwise with the reference lookup |
| Auto Pan and Filter Mod synced Rate | 32/1 dotted–1/32 triplet |
| Stereo Delay synced L/R Rate | 2/1 dotted–1/32 triplet |
| Master Vol | Mute (−inf dB) to approximately +6.24 dB |
| Depth, Mix, Resonance, Size, envelope, Shuffle | 0–100% |

Both LFO menus contain Sine, Triangle, Ramp Up, Ramp Down, Square, Random Square, Random Triangle, Inverted Sine, Inverted Triangle, and Inverted Square.

The **Steps** menu follows this order: Load Preset, Save Preset, Clear, Vol All, Vol Every 2, Vol Every 4, Tie All, Randomize, Move Left, Move Right, Midi Trigger On, Midi Trigger Off. The Vol commands set full-level steps at the specified interval and clear the others. Move Left and Move Right rotate both levels and ties. Randomize edits the selected pattern without changing other modules. Midi Trigger On/Off sets the global note-triggering mode and marks the current choice.

The Multimode Filter menu offers these named families:

| Family | Names |
| --- | --- |
| BQ | LP2 BQ, BP2 BQ, HP2 BQ |
| Fat | LP2 Fat, BP2 Fat, HP2 Fat |
| Additional | Formant, Peaking, Notch, CombP, CombM, RingMod, Tube, Mech, Bit Red |
| SVF HQ | LP2 SVF HQ, BP2 SVF HQ, HP2 SVF HQ |
| K20 HQ | LP2 K20 HQ, BP2 K20 HQ, HP2 K20 HQ |
| XP HQ | LP2 XP HQ, LP4 XP HQ, BP2 XP HQ, BP4 XP HQ, HP2 XP HQ, HP4 XP HQ |
| MG HQ | LP2 MG HQ, LP4 MG HQ, BP2 MG HQ, BP4 MG HQ, HP2 MG HQ, HP4 MG HQ |

## Install the personal preset library

Extract the supplied APflex personal library ZIP into your **Documents** folder. One example of the resulting path is `Documents/APflex/Library/Presets/Personal/1234.apflexpreset`. On systems with a relocated Documents folder, use that folder.

Click the preset readout and open **Library**. Choose a bank and program, or choose **Personal → 1234**. The arrows beside the readout step through the selected library bank during the current editor session. Loading a program leaves your editable bank slots available. **Steps → Load Preset** opens the library's Patterns folder. Reopen the preset menu after adding files to pick up the changes.

The library comes as a separate personal download. The public plug-in packages contain the APflex factory sounds. You can add your own native presets under `Documents/APflex/Library/Presets/<bank name>/`.

Presets that store legacy filter value 33 use a narrow band-pass centered on Cutoff. Resonance increases both its bandwidth and output level. At zero Resonance the fully wet signal is silent. Existing converted programs, including **Formant Chops** and **Scribble**, use this response when opened.

## Finding banks, library presets and themes

Click **Banks** on the top row. **Bank A** and **Bank B** each show 64 numbered slots. Click a slot to hear it. Choose **Banks → Import CamelSpace bank into A...** or **B...** and select an FXB to populate those slots. Importing replaces that bank in this instance. Export custom banks from the same menu before replacing them.

Click **Search** and type any part of a preset or bank name, such as `Bank B` or `1234`. The list includes both work banks and native presets installed under **Documents/APflex/Library/Presets**. Click a match, or use the arrow keys and Enter. Escape dismisses the search. To use the supplied personal collection, extract the updated library ZIP into Documents. Reload the preset after replacing an older conversion to pick up its original XY destinations.

The XY labels follow the CamelSpace selector names. For example, the original `1234.fxp` opens with **MmFilterCutoff** on X and **MmFilterMix** on Y. The dot follows the dial positions, so 623 Hz lies about 27% across this pad and 74% filter mix lies about three quarters of the way up. In this preset the original Reverb switch is off.

Under **Settings → Appearance**, choose from ten factory skins, including **Paper**, **Deep Ocean**, and **Neon District**. In **Edit appearance...**, choose a labelled swatch, pick a colour or enter its hex value, and check the live preview. Select an installed typeface and click **Apply theme** to remember the appearance for future editors. **Reset edits** restores the palette from when you opened the editor. APflex adjusts text and navigation arrows for contrast as surfaces change. **Save custom theme...** exports a portable `.apflextheme` file. **Load custom theme...** opens it on another installation. Install the same typeface on both systems to match lettering. Both output meter channels use the same accent and overload colour.

## Playback changes in v0.2.4

The sequencer now fits Attack, Sustain, and Decay proportionally into each step when their total exceeds its duration. Full Shuffle gives the second step of each pair zero duration. Auto Pan and Filter Mod update Random Square and Random Triangle at every half cycle. They start at the center when playback begins at beat zero.

Enhancer processes the output of the Multimode Filter. Flanger and synchronized Stereo Delay follow the measured delay timing. Stereo Delay Damping follows the updated low-pass response. These changes apply to loaded APflex projects and presets as well as new imports. Reimport a CamelSpace bank or FXP to refresh timing divisions that were converted exactly at a legacy dial boundary.

## Playback changes in v0.2.5

Zero Attack retains the short onset ramp measured in CamelSpace. The step's Attack is at least 5% of its duration before fitting the full envelope into the step. Square and ramp Auto Pan transitions follow the reference more closely at waveform edges.

## Playback changes in v0.2.6

Trance Gate, step-driven Auto Pan, and Filter Mod follow the measured CamelSpace step timing more closely. A tie only connects steps with a nonzero level on both sides. The LP4 and BP4 XP/MG HQ modes have revised resonance behavior. These changes apply when opening existing projects and presets as well as importing CamelSpace FXP and FXB files.

## Playback changes in v0.2.9

The deterministic Auto Pan and Filter Mod waveforms now follow the measured reference curves and transition timing. RingMod starts its carrier with a short frequency ramp and follows cutoff changes more closely. Existing projects and imported presets use the updated DSP with their saved settings.


## Playback changes in v0.2.10

Flanger delay and depth interact as they do in the measured reference. Stereo Delay in Free mode uses a more precise timing curve when importing a CamelSpace preset or turning the dial. Saved APflex delay times are still stored in milliseconds. Random Square and Random Triangle use the measured transition timing with repeatable random sequences.


## Playback changes in v0.2.11

CombP and CombM follow the sequencer envelope and crossfade between delay taps at the measured timing. This affects both opened projects and imported presets that modulate Comb Cutoff. The supplied 1234 preset scores 99.93% across the two reference fixtures.


## Playback changes in v0.2.12

RingMod follows the measured carrier timing when Cutoff is driven by an LFO or the step sequencer. Several other filter modes also follow the measured transitions near the ends of the Cutoff dial. CamelSpace imports preserve more precision for Cutoff, modulation, and sequencer settings. Existing projects keep their stored values and automation mappings.


## Playback changes in v0.2.13

BP2 BQ, BP2 Fat, Peaking, and Notch retain calibrated filter behaviour during cutoff sweeps. CombP and CombM match the measured feedback at full Resonance, which lengthens their highest-resonance tails. Left and right chevrons step through presets, waveforms, filter modes, and XY destinations. The compact layout preserves the saved editor width.


## Playback changes in v0.3.0

The SVF and K20 HQ filter families retain more of the reference response at high Resonance. BP2 MG HQ follows the measured high-resonance response more closely during cutoff sweeps. The legacy selector labelled 33 applies its resonance gain throughout modulation. Imported CamelSpace banks and saved APflex projects use these updated responses automatically.


## Playback changes in v0.3.1

Resonance controls the saturation curve of LP2 Fat, BP2 Fat and HP2 Fat. Cutoff changes the drive and shape in Tube and Mech, and moves between 16-bit and 1-bit resolution in Bit Red. The imported parameter values stay the same. Presets such as Driven Tempo Trem, Scampering Interference and the two Glitcher programs follow the measured reference more closely.


## Playback changes in v0.3.2

L Rate and R Rate are independent in Init and factory presets. In Sync, selecting a dotted or triplet division on one side leaves the other Rate as set. In Free, each side has its own time in milliseconds. If a saved project uses Follow Left for the right timing, it keeps that link. Turn R Rate to select a separate rhythm, or choose Straight, Triplet or Dotted with the host's Delay Right Timing parameter.

When you edit a Rate while a delay is playing, APflex adjusts the corresponding echo buffer at its current position. This matches the measured behaviour of CamelSpace more closely during tempo or Rate changes.


## Playback changes in v0.3.3

LP4 and BP4 in the XP HQ and MG HQ families use updated feedback and Cutoff timing based on measurements of CamelSpace. Try FiltrPlucks or AComplex to hear the updated response. APflex applies it automatically to existing projects and imported presets while preserving the saved control values.


## Playback changes in v0.3.4

LP2 XP HQ, LP2 MG HQ, HP2 XP HQ and HP2 MG HQ use an updated resonant response. LP2 MG HQ rounds off louder resonant signals more gradually. LP2 XP HQ and HP2 XP HQ can produce larger wet peaks at high Resonance. Try PAN Ray Pan or DoubleVerb to hear the updated LP2 MG HQ response. Your saved settings, automation and imported presets carry over.


## Playback changes in v0.3.5

BP2 XP HQ follows the measured CamelSpace response more closely during Cutoff modulation. Try Lazy Auto-Wah, Wonk or SpiderDecay to hear the updated response. BP2 XP HQ and BP4 XP HQ can produce larger peaks on louder resonant signals. Saved parameter values and imported presets carry over, and Master Vol still controls the output level.


## Playback changes in v0.3.6

HP4 XP HQ and HP4 MG HQ follow the measured high-pass response more closely during transients and cutoff sweeps. HP4 XP HQ can produce larger peaks on louder resonant audio. The updated response applies automatically to saved APflex projects and imported CamelSpace presets.


## Playback changes in v0.3.7

Turning Cutoff or sending Cutoff automation during playback moves the filter toward the new value over approximately 10 ms. If another value arrives during the move, APflex starts from the current dial position. Preset values, host automation ranges and Filter Mod depth retain their existing mappings.

## Playback changes in v0.3.8

LP2, BP2 and HP2 SVF HQ follow the measured CamelSpace response more closely at high Resonance. Try RiderFilter or Q-tronic with a sustained tone to hear the updated response. These filters can produce larger peaks on louder signals. Master Vol controls the final level. The new response applies automatically to saved APflex projects and imported presets.

## Playback changes in v0.3.9

LP2 Fat follows the measured CamelSpace response more closely while Cutoff sweeps. The update applies to manual moves, host automation, and step or LFO modulation. Try Deep Space, Fastdrops, or Firestick to hear the difference. Very loud Cutoff sweeps can still differ because APflex limits the LP2 Fat wet signal.

## Playback changes in v0.3.10

BP2 MG HQ follows the measured CamelSpace response more closely at high Resonance, especially when Cutoff moves while the filter is ringing. Try FiltrEchos to hear the change. Resonant audio can produce larger peaks in this mode. Use Master Vol to set the final output level. Saved settings and imported programs use the updated response automatically.

## Playback changes in v0.3.11

Triplet patterns now hand off to the next pattern at the intended beat when a loop reaches a sequencer control point. FiltrEchos sounds closer to CamelSpace at 120 BPM. The timing correction applies to Gate, Auto Pan and Filter Mod sequences in saved and imported projects.

## Playback changes in v0.3.12

LP2, BP2 and HP2 K20 HQ follow the measured CamelSpace response more closely during Cutoff sweeps. The update applies to manual moves, host automation, and step or LFO modulation. Try Stutterer, WahBubble, or Bad Sci-Fi to hear the updated response. Saved settings and imported programs use it automatically.

## Playback changes in v0.4.0

LP2, BP2 and HP2 SVF HQ now follow the measured CamelSpace response more closely when Cutoff moves or a strong signal drives the filter at high Resonance. Try Q-tronic or RiderFilter. Saved APflex projects and imported CamelSpace presets use the updated response automatically.

## Host readouts in v0.4.1

VST3 host hints in FL Studio display parameter units once. This applies to Cutoff in Hz, modulation Depth in percent, and the other controls with units.

## Playback changes in v0.4.2

The Free delay controls preserve timing more accurately near sample boundaries. On Hyperrings at 48 kHz, the first echo on each channel now falls on the corresponding CamelSpace sample.

BP4 MG HQ follows the measured high-resonance response more closely on presets such as PilotFilter. Strong peaks can pass through this mode. Master Vol controls the final level.

## Playback changes in v0.4.3

HP2 XP HQ follows the measured CamelSpace response more closely at high Cutoff. Try GrainCut to hear the difference during a Filter Mod sweep. Imported presets and saved APflex projects use the updated filter response.

## Playback changes in v0.4.4

LP2, BP2 and HP2 SVF HQ now decay closer to CamelSpace at maximum Resonance. Try Q-tronic with a short note followed by silence to hear the change.

## Playback changes in v0.4.5

BP4 XP HQ follows the measured CamelSpace response more closely during high-Cutoff sweeps. Try Pendulum to hear the difference.

## Playback changes in v0.4.6

Flanger Rate preserves the original precision of newly imported CamelSpace presets. Reimport a legacy FXP or FXB to restore its original Rate if an earlier APflex version rounded the value when saving an APflex preset or project. OilTank is one example.

## Playback changes in v0.4.7

Auto Pan and Filter Mod now share the random sequence measured in CamelSpace. Random Square holds each draw, and Random Triangle glides between consecutive draws. Each plug-in instance seeds its sequence from the current time in whole seconds when it opens. Seeking keeps the current sequence position. A host reset restarts the stream from the instance's seed. When you reopen a project, its new instance can follow a different random trajectory. This playback change applies to existing projects and presets that use either random shape.

## Playback changes in v0.4.8

HP2 K20 HQ follows the reference more closely when loud signals hit the filter at moderate Resonance. Try Stutterer with sharp transients or a louder input to hear the difference.

## Playback changes in v0.4.9

BP2 K20 HQ follows the original more closely with lower Cutoff, high Resonance, and a driven signal. WahBubble shows the revised response during its Filter Mod sweep.

## Playback changes in v0.4.10

LP4 XP HQ follows the original more closely as Filter Mod sweeps a highly resonant filter. Try SandHz or HollowHills with short transients to hear the revised response.

## Playback changes in v0.5.0

Glassworks uses BP4 XP HQ at maximum Resonance. Listen to the ringing after a short note as Filter Mod sweeps the cutoff. The revised response also applies to existing projects with BP4 XP HQ above 96% Resonance at lower Cutoff.

## Playback changes in v0.5.1

BP4 XP HQ now follows the reference more closely while Cutoff sweeps at high Resonance. This applies to imported presets, existing projects, and manual or automated Cutoff changes.

## Playback changes in v0.5.2

BP4 XP HQ responds differently to strong input at high Resonance. Listen to the change on broadband sounds or sharp transients around 97% Resonance.

## Playback changes in v0.5.3

Click **Filter** under the pattern buttons to route the selected sequence to Cutoff. This enables Multimode Filter and Filter Mod and selects **SEQ**. With Cutoff at the midpoint and Depth at 100%, low and high steps sweep across the dial. Pattern timing determines the sweep in SEQ mode.

HP4 XP HQ responds differently to strong input above 65% Resonance. Listen to the revised response with a bright, sustained signal and an animated cutoff.

## Playback changes in v0.5.4

BP4 XP HQ has a revised response when the input is strong and Resonance approaches its maximum. The correction varies continuously with the input, Resonance, and Cutoff.

## Playback changes in v0.5.5

BP4 XP HQ rings closer to the CamelSpace reference at the bottom of the Cutoff dial and near maximum Resonance. Try a short saw or square note and listen to the decay after the input stops.

## Playback changes in v0.5.6

BP4 XP HQ has a revised response when the resonant band is strong at higher Cutoff settings. Try a sustained saw wave with Cutoff at 7 kHz and Resonance at 100% in a 48 kHz project.

## Playback changes in v0.5.7

For an example of the new BP4 XP HQ response, play a quiet 250 Hz square wave in a 48 kHz session with Cutoff at 9.4 kHz and Resonance at 97%. The upper harmonics come through more strongly as the filter rings.

## Playback changes in v0.5.8

BP4 XP HQ brings out more of the upper harmonics at high Cutoff and full Resonance. Try a 250 Hz pulse wave with a 25% duty cycle at 48 kHz, Cutoff at 10.5 kHz and Resonance at 100%.

## Playback changes in v0.5.9

BP4 XP HQ responds differently to loud notes and sharp attacks above 98% Resonance at lower Cutoff settings. Check the level of existing sounds that use these settings. Presets and automation retain their values.

## Playback changes in v0.5.10

BP4 XP HQ now lets less of a quiet low note through when Cutoff is well above the note and Resonance is close to 97%. Louder signals can gain up to 0.13 dB. The adjustment fades out at 94% and 100% Resonance. Existing presets and automation need no conversion.

## Playback changes in v0.5.11

With BP4 XP HQ selected, turn Resonance from 97% to 100% while playing a quiet note well below Cutoff. At moderate Cutoff settings, the low note now stays attenuated as you turn the knob. This adjustment fades away at high Cutoff settings. The small gain increase on louder signals still fades out at maximum Resonance. Existing presets and automation work without conversion.

## Playback changes in v0.5.12

BP4 XP HQ adjusts the timing of quiet signals below the passband at high Cutoff and above 94% Resonance. The correction fades away as the signal gets louder or changes faster. It adds no host latency. Preset and automation values stay unchanged.

## macOS in v0.5.14

The Universal download includes Intel and Apple Silicon code in both plug-ins. Install the same bundles on either processor.

## Playback changes in v0.5.15

BP4 XP HQ now adjusts the phase of quiet, sustained low tones at high Cutoff and Resonance. This can change how a filtered note combines with the dry signal. The correction fades away on fast edges. No new controls or preset conversion are required.

## Playback changes in v0.5.16

RingMod now follows Filter Mod more closely when Cutoff starts fully clockwise. To hear the change, play a sustained chord through Space Robots, or set RingMod to full Mix, turn Cutoff all the way up and sweep it with a synced Ramp Up LFO. The carrier keeps its timing as the filter moves away from the top of the dial. Existing projects pick up the change automatically. Random LFO shapes can still vary between instances.

## Playback changes in v0.5.17

With Sync enabled, the timing of Random Square and Random Triangle now follows the reference more closely in Auto Pan and Filter Mod. This is easiest to hear on a sustained sound with RingMod and a large Filter Mod Depth. A small change in the timing of one random value can affect the pitch and phase of the carrier for the rest of the note.

If you use RSandH, Cave Troll or Kick Drops, try playing the same passage at 120 BPM. Keep the tempo and playback start point fixed when comparing renders. Opening a new instance can give you a different sequence of random values. Existing banks and automation need no conversion.

## Resonant XP filters in v0.6.1

Load SandHz and play a sustained chord. Lower your monitor level before turning Resonance up. Listen to the ringing as Cutoff moves. LP4 XP HQ retains bass below the peak, while BP4 XP HQ isolates the moving band. Both now follow the measured decay more closely at maximum resonance. Existing sessions keep their settings. For an exact recall of an older mix, retain a render from the previous version.

## LP4 XP HQ in v0.6.2

Try HollowHills at 120 BPM on a sustained note. As Filter Mod sweeps Cutoff, listen for the ringing around the note. The revised response fades in from 92.5% to 97.5% Resonance. Existing sessions keep their saved controls, but the sound can change within this range. At 100% Resonance the response is unchanged.

## Upper cutoff sweeps in v0.6.3

Load Glassworks and play a sustained chord at 97 BPM. Listen for changes in the ringing as Filter Mod moves BP4 XP HQ between cutoff settings. Random Square can choose different positions each time you open a new instance. For a repeatable comparison, switch off Filter Mod and sweep Cutoff manually with Resonance near maximum. Start at a low monitor level.

Both LP4 XP HQ and BP4 XP HQ now transition into the driven response between 92.5 and 97.5% Resonance. The update also affects maximum resonance at higher cutoff settings. Existing projects keep their control values.

## Reverb onset in v0.6.4

The first reflections of sustained notes now depend less on how much silence precedes them. To hear the change, load Metal Box or Trippin and play a chord after a short pause. For a repeatable comparison, bypass the other effects and move a recorded chord slightly later on the timeline. Align the starts of the two recordings before comparing the reverb. Size and Mix retain their saved values.

## Low cutoff sweeps in v0.7.0

Try HollowHills and CoastDelay at 120 BPM. Listen to the ringing as Filter Mod sweeps past the fundamental of a held note. For a repeatable comparison, turn off Filter Mod and move Cutoff slowly through 315 Hz. Try LP4 XP HQ with Resonance at 95.5% or BP2 XP HQ at 83.5%. Start with a low monitoring level.

Both filters now respond differently to strong signals at low cutoff. The behavior at 100% Resonance is unchanged. Existing sessions retain their settings.

## HP2 K20 HQ in v0.7.1

Load Stutterer at 97 BPM and play a sustained chord. Listen to the attack as the high-pass filter sweeps up and back. To hear the filter on its own, start from Init, enable Multimode Filter, select HP2 K20 HQ and set Mix to 100%. Set Resonance to 41% and sweep Cutoff from 300 Hz to 12 kHz over a held sawtooth.

The change applies to all uses of HP2 K20 HQ. Saved settings and automation stay intact.

## Driven high-pass filter in v0.7.2

Start at low monitor volume. Select HP2 K20 HQ and set Mix to 100%, Cutoff to 7 kHz and Resonance to 90%. Play a square wave and raise its level before the filter. Listen to the ringing after each transition. The filter now reduces feedback progressively as the signal gets stronger. Lower the input level for less saturation. Existing sessions keep their saved controls.

## High resonance in v0.7.3

Try HP2 K20 HQ at 9 kHz with Resonance above 90%. Keep the monitor volume low and raise the level before APflex. As the input peak rises from about −7 to −4 dBFS, the filter progressively reduces feedback on strong transitions. Each channel responds independently. Turn down the input for the previous response. The change needs no new controls.

## High cutoff at different sample rates in v0.7.4

In HP2 K20 HQ, the highest effective cutoff is 40% of the project sample rate. At 32 kHz the sound stops changing above 12.8 kHz, even if the dial reads 16 kHz. At 44.1 and 48 kHz you can use the full 16 kHz range. Saved dial positions and automation stay intact.

Try a square wave at low monitor volume. Set Resonance near maximum and move Cutoff from 14 to 16 kHz at 48 kHz. The feedback now decreases near the top of the sweep. Stronger input can lower the pitch of the ringing. Existing projects using this part of the range may sound different.

## Low-pass and band-pass K20 filters in v0.7.5

The 40% sample-rate cutoff limit now applies to LP2 K20 HQ and BP2 K20 HQ as well. Automation and saved dial positions stay intact. The loudness and ringing of existing presets may change, especially near maximum Resonance.

To hear the difference, start at low monitor volume, enable the filter and set Mix to 100%. Play a bright chord and sweep Cutoff upward at 90% Resonance. Switch between LP2 K20 HQ and BP2 K20 HQ. Listen for changes in the ringing as you approach the upper end of the sweep.

## BP2 K20 HQ on strong signals in v0.7.6

Start with low monitor volume. Select BP2 K20 HQ, set Mix to 100% and play a bright square wave. With Resonance at 90%, sweep Cutoff from 8 to 16 kHz. Strong transitions now have more room to ring before the filter limits its internal signal. If a saved session sounds louder, reduce the input level before the effect. Your saved settings and automation stay intact.

## BP2 K20 HQ in v0.7.7

At full Resonance, try a bright signal with Cutoff around 9 kHz. The band-pass filter now lets stronger peaks through before limiting its internal states. Check the output level when reopening a project that uses these settings.

## LP4 XP HQ in v0.7.8

Load HollowHills, set your project to 120 BPM and play a short rhythmic phrase. Listen to the pitch and decay of the ringing as the filter moves. LP4 XP HQ now responds differently to signal level at low Cutoff and high Resonance. The same change applies to your own patches, including saved projects. Your parameter values and automation stay intact.

## Random modulation in v0.7.9

Random Square and Random Triangle retain their existing timing and sequence for a given seed. The new Windows compatibility test runs outside the plug-in. No noise generator has been added to the K20 filters.

## HP2 K20 HQ and Xcita in v0.8.0

Try Stutterer at 120 BPM with a quiet, bright sound. Compare the attack of the repeated notes with Xcita at zero and at the saved value. The change follows the filter Mix control. At zero filter Mix the detector behaves as it did in v0.7.9.

The reference filter produces a low noise floor even on silent input. APflex accounts for its effect on Xcita without adding noise to the audio. Existing projects pick up the change automatically. Check the level of quiet attacks if you use this pair of effects.

## BP4 XP HQ in v0.8.1

Load Glassworks and play a sustained, harmonically rich note at a moderate level. Listen to the ringing as the filter sweeps down. Switch off Stereo Delay and Reverb to hear the filter on its own. Random Square can give you a different sequence each time you open the plug-in.

The change applies to any BP4 XP HQ patch above 95.5% Resonance. It is strongest at full Resonance and low Cutoff. For a repeatable comparison, switch off Filter Mod, set Cutoff to 610 Hz and play a quiet 200 Hz triangle. Start with the monitor level down because the filter can produce large peaks. Existing projects need no conversion.

## LP2 K20 HQ in v0.8.2

Try Bad Sci-Fi with a sustained saw wave. Turn down your monitors, then switch off Flanger, Stereo Delay and Reverb. Listen to the ringing as you raise the input level. The change is most audible at high Resonance when the filter sweeps through a strong harmonic. Compare at the same input level, since the filter now responds differently to louder signals.

The adjustment starts above 80% Resonance and reaches full strength from 92% at low Cutoff. The reference effect also produces a small DC offset that Flanger can amplify. APflex leaves that offset out. If you compare recordings, check the DC level separately before judging the sound.

## Free Stereo Delay timing in v0.8.3

If you use an imported sound such as Pychodel, open the original FXP again and save a new APflex preset. For a bank, back up any edited slots before importing the FXB again. This lets APflex read the exact L Rate and R Rate dial positions. Older projects continue to play with the millisecond values they already contain.

A delay can land one sample early or late even when the displayed milliseconds look identical. In Free mode each repeat feeds that difference back into the next one. Try a short, bright sound and listen to the repeats with Reverb off. Editing one Rate takes control of that channel alone. Sync mode continues to use the beat divisions. Saving a project, preset or user slot preserves the extra precision for channels still at their imported values.

## Free Auto Pan rate in v0.8.4

If the stereo movement gradually drifts away from the original, reimport the source FXP or FXB and save a new preset. Back up edited bank slots first. Free Auto Pan now keeps the fine rate stored in the original file, even when the display rounds it. Existing projects keep their saved rates. Rate automation can now use values between hundredths of a hertz. With Sync on, the selected beat division still sets the speed.

## SVF HQ filters in v0.8.5

LP2, BP2 and HP2 SVF HQ now respond more like the reference when the signal is strong or Resonance is high. Fast Cutoff sweeps also track the modulation more accurately. This change applies to every preset and project using those modes. You can reopen a project without importing the bank again.

To hear the difference, start with a quiet saw or square wave, turn on the Multimode Filter and choose BP2 SVF HQ. Set Mix to 100%, then raise Resonance gradually while sweeping Cutoff. Listen for changes in the loudness and pitch of the resonant peak. Try LP2 and HP2 with the same settings. Lower the input or monitor level before trying maximum Resonance. If a finished mix relies on the earlier response, keep a bounce from the previous version for comparison.

## BP4 MG HQ in v0.8.6

BP4 MG HQ passes a little more signal at low Cutoff settings and less at high settings. Resonant notes also ring differently as input level changes. Existing projects use the new response automatically. You can keep your current presets and automation.

Try PilotFilter with a sustained bass note. Lower the monitor level first, then compare the movement of the resonant peak with Filter Mod on and off. To hear the filter alone, bypass Delay and Reverb. If a mix depends on the earlier sound, keep a bounce from v0.8.5 for comparison.

## Starting an imported program in v0.8.7

A fresh FXP or FXB import now starts like the reference when the host prepares or resets the audio engine. Master Vol and Mix rise over 64 samples (about 1.33 ms at 48 kHz). The filter starts moving toward its saved settings during this interval. Listen to the first attack and its echoes, particularly when the input starts immediately. A silent lead-in can make this change hard to hear.

The ramp runs once at startup. Changing notes, moving the playhead or switching a program during playback does not restart it by itself. Bypass stays dry. Native presets and sessions saved before v0.8.7 keep their previous startup. To use the new response in an older project, back up your edits, import the original FXP or FXB again, save the project and reopen it.

## Comb resonance in v0.8.8

CombP and CombM now turn down the wet signal when a sustained note builds up in the feedback loop. The louder channel controls both sides, so the stereo balance stays intact. The direct signal keeps its level. Short peaks can still pass through. Start with low monitor volume.

Try Irishjig or Timebandit on a sustained sound and listen to the repeats after a loud note. The change applies automatically to existing sessions. If you need the earlier sound for a mix, keep a bounce from v0.8.7.

## BP4 XP HQ in v0.8.9

At high Resonance, BP4 XP HQ responds more quickly to quieter notes after a strong attack. Try Glassworks on a repeating phrase with alternating loud and soft notes. The random modulation can change when a project reopens. Existing sessions use the new filter response automatically. Save a bounce first if you need to preserve the previous sound.
