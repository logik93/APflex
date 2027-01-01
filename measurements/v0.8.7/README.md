# APflex v0.8.7 measurements

The mean across 542 programs rose from 94.31483% to 98.90419% on the [rebuilt test](https://github.com/logik93/APflex/blob/v0.8.7/docs/TECHNICAL.md#rebuilt-bank-comparison). All 1084 full-render comparisons improved. The historical 99.50416% used different signals and recordings. This archive contains scores, stimulus definitions and initialization seeds. Repeating the captures requires the original plug-in and programs, which are kept private along with the recordings.

## Bank and onset windows

Use the [v0.8.6 IDs](https://github.com/logik93/APflex/blob/v0.8.6/measurements/v0.8.6/README.md) to join rows. Traverse the 12 FXB files in case-sensitive path order, walk slots in order, append 1234.fxp and keep the first occurrence of each distinct chunk. Names can repeat. For each program and tempo start from beat zero in 4/4 with fresh DSP state. The reference is the same 32-bit VST2 capture used in v0.8.6. Pass the corresponding seed logged at instance creation to the APflex engine for both versions. All 1084 seeds and baseline scores were checked against the previous bank table.

Use 131072 stereo frames at 48000 Hz in 256-frame blocks. Let n start at zero and t = n / 48000. Calculate in double precision, silence the last 16384 frames and convert to float32.

- At 97 BPM use f = 193 Hz left and 283 Hz right. Generate `0.15 sin(2πft) + 0.07 sin(2π × 6.37ft)` and add `numpy.random.default_rng(42).uniform(-0.08, 0.08, (2, 131072))` in channel order. Repeat the same input for each program. Seed 42 generates only the input noise.
- At 120 BPM use f = 113 Hz left and 217 Hz right. Generate `0.21 × (abs(4 × frac(ft) − 2) − 1)` and add 0.35 to both channels every 4001 frames starting at zero.

Score stereo frames at offsets 3, 35, …, 227 of each block. Compute `100 × max(0, 1 − RMS(APflex − reference) / RMS(reference))` over the entire selected window, without shifting, gain matching or removing DC. Changes are percentage points.

- **bank.csv** gives the two seeds, four full-render scores and both program means. Average the two unrounded tempo scores before computing the bank mean and median.
- **onsets.csv** compares the first 256, 1024 and 4096 frames of each render with the same sampling offsets. These windows overlap.
- **seeds.csv** isolates the 115 programs with Random Square or Random Triangle selected on an enabled pan or filter LFO. For each tempo, hold the reference fixed and render v0.8.7 with the recorded seed and each adjacent integer. The mean is 98.80389% with the recorded seed, 47.68568% at −1 and 47.67471% at +1. The bank always uses the recorded value, including the four cases where a neighbor scores slightly higher. The logged time has one-second resolution.

## Additional startup tests

**startup.csv** scores every stereo frame of 4096 frames at 103 BPM in 256-frame blocks. Repeat at 32000, 44100, 48000, 88200 and 96000 Hz. Use `0.18 cos(2π × 419n / rate)` left and `0.15 sin(2π × 273n / rate)` right. Add 0.08 to both channels every 241 frames starting at frame zero. Convert to float32. Each row includes the logged seed.

Use PilotFilter and edit the zero-based normalized legacy values before conversion. Set indices 0, 1, 7, 12, 18, 21, 27 and 34 to zero, 8, 37 and 38 to one, 9 to 0.26 and 39 to 0.5. Apply each row independently to that starting state.

| Case | Additional index=value pairs |
|---|---|
| Master | None |
| LP2 BQ | 7=1, 8=.34, 9=0, 10=.79, 11=.36 |
| RingMod | 7=1, 8=.9, 9=.09, 10=.71, 11=.85, 12=1, 13=0, 14=0, 15=.33 |
| Enhancer | 18=1, 19=.76, 20=.43, 38=.35 |
| Gate + Pan + Enhancer + Flanger | 0=1, 1=1, 4=.75, 18=1, 19=.72, 20=.44, 21=1, 22=.78, 38=.92 |
| Pan + BP4 MG HQ + Enhancer + Reverb | 1=1, 4=.5, 7=1, 8=1, 9=.26, 10=.4, 11=.67, 18=1, 19=.22, 34=1, 35=.27, 36=.28, 38=.73 |

Run `sha256sum --check SHA256SUMS.txt` in this directory to verify the four tables and these instructions.
