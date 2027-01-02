# APflex v0.8.9 measurements

Use `sha256sum --check SHA256SUMS.txt` in this directory to verify the tables and these instructions. The tables store measurements and initialization seeds. The original programs, plug-in and audio captures are private. Reproducing the VST2 captures requires the original materials.

## Matched bank

**bank.csv** follows the [v0.8.8 protocol](https://github.com/logik93/APflex/blob/v0.8.8/measurements/v0.8.8/README.md). Join by Run ID. The 542 programs come from 12 FXB banks in case-sensitive path and slot order followed by 1234.fxp, retaining the first occurrence of each distinct chunk. Names can repeat. Both APflex versions use the same 1084 reference renders from the 32-bit DLL and the same creation-time seeds, logged in whole seconds. A clock tick during creation can affect random modulation. All per-tempo seeds and baseline scores were checked against the previous release. The random LFO subset is the 115 IDs in [seeds.csv](https://github.com/logik93/APflex/blob/v0.8.7/measurements/v0.8.7/seeds.csv).

Start each render at beat zero in 4/4 with fresh state. At 48 kHz send 131072 stereo frames in blocks of 256. Set t = n / 48000 with n starting at zero. Silence the last 16384 frames and convert to float32.

- At 97 BPM use f = 193 Hz left and 283 Hz right. Generate `0.15 sin(2πft) + 0.07 sin(2π × 6.37ft)` plus `numpy.random.default_rng(42).uniform(-0.08, 0.08, (2, 131072))` in channel order. Repeat the same input for each program. Seed 42 applies only to the noise.
- At 120 BPM use f = 113 Hz left and 217 Hz right. Generate `0.21 × (abs(4 × frac(ft) − 2) − 1)` and add 0.35 to both channels every 4001 frames from frame zero.

Score stereo frames at offsets 3, 35, …, 227 of each block. Compute `100 × max(0, 1 − RMS(APflex − reference) / RMS(reference))` over the entire selected window without alignment, DC subtraction or gain matching. A zero score means the residual is at least as large as the reference. Average both unrounded scores per program before computing the median. Changes are percentage points. The historical 99.50416% used different signals.

## BP4 XP HQ measurements

The additional tables **xp.csv** and **glass.csv** report separate experiments. They do not enter the bank averages.

For both tests start fresh in 4/4 at beat zero with 256-frame blocks. Use zero-based frame number n and t = n / sampleRate. Send stereo float32 samples. Score **all** frames using the bank formula. Each row uses the seed logged at DLL instance creation for both APflex versions.

- **xp.csv** compares 48 calibration renders of 16384 frames at 97 BPM. Start from Glassworks, disable Gate, Pan, Filter Mod, Enhancer, Flanger, Delay and Reverb. Enable BP4 XP HQ at full Resonance, full Filter Mix and full Master Mix. Master Vol is 0.5. Set the Cutoff dial as listed. Multiply the left sine `sin(2π × 193t)` and the right triangle `abs(4 × frac(217t) − 2) − 1` by Peak. Silence frames before 256 and from 14336 onwards.
- **glass.csv** uses 12 additional captures of the complete Glassworks program at 48 kHz, each 65536 frames long. Multiply sines at 151 Hz left and 373 Hz right by Peak, add `numpy.random.default_rng(89).uniform(-0.07, 0.07, (2, 65536))` in channel order, then add 0.27 to both channels every 2399 frames starting at zero. Silence the last 8192 frames. Regenerate the same noise for each case. The noise seed is separate from the recorded LFO seeds.
