# APflex v0.8.8 measurements

Use `sha256sum --check SHA256SUMS.txt` in this directory to verify the five tables and these instructions. The tables store measurements and initialization seeds. The original programs, plug-in and audio captures are private. Reproducing the VST2 captures requires the original materials.

## Matched bank

**bank.csv** follows the [v0.8.7 protocol](https://github.com/logik93/APflex/blob/v0.8.7/measurements/v0.8.7/README.md). Join by Run ID. The 542 programs come from 12 FXB banks in case-sensitive path and slot order followed by 1234.fxp, retaining the first occurrence of each distinct chunk. Names can repeat. Both APflex versions use the same 1084 reference renders from the 32-bit DLL and the same creation-time seeds, logged in whole seconds. A clock tick during creation can affect random modulation. All per-tempo seeds and baseline scores were checked against the previous release. The random LFO subset is the 115 IDs in [seeds.csv](https://github.com/logik93/APflex/blob/v0.8.7/measurements/v0.8.7/seeds.csv).

Start each render at beat zero in 4/4 with fresh state. At 48 kHz send 131072 stereo frames in blocks of 256. Set t = n / 48000 with n starting at zero. Silence the last 16384 frames and convert to float32.

- At 97 BPM use f = 193 Hz left and 283 Hz right. Generate `0.15 sin(2πft) + 0.07 sin(2π × 6.37ft)` plus `numpy.random.default_rng(42).uniform(-0.08, 0.08, (2, 131072))` in channel order. Repeat the same input for each program. Seed 42 applies only to the noise.
- At 120 BPM use f = 113 Hz left and 217 Hz right. Generate `0.21 × (abs(4 × frac(ft) − 2) − 1)` and add 0.35 to both channels every 4001 frames from frame zero.

Score stereo frames at offsets 3, 35, …, 227 of each block. Compute `100 × max(0, 1 − RMS(APflex − reference) / RMS(reference))` over the entire selected window without alignment, DC subtraction or gain matching. A zero score means the residual is at least as large as the reference. Average both unrounded scores per program before computing the median. Changes are percentage points. The historical 99.50416% used different signals.

## Isolated comb measurements

For all four tables below, start with Irishjig. Disable Gate, Auto Pan, Filter Mod, Enhancer, Flanger, Delay and Reverb. Enable Filter and Master, set Master Mix to 1 and Master Vol to 0.5. Select CombP (legacy value 0.08) or CombM (0.10). For cutoff f in Hz set the normalized dial to `1 − 10^((80 − f) / 3980)`. Mix and Resonance are normalized. Use a fresh instance per row or capture, 4/4 from beat zero and 256-frame blocks. Send stereo float32 samples. Score every frame of both channels in each specified window. All intervals below include the start and exclude the end.

- **dc.csv** records 28 calibration captures at 120 BPM. Use 4096 frames, cutoff 1000 Hz, Resonance 0 and Mix 1. Send a 0.5 impulse at frame 2560 to both channels. For the first left tap at j, the measured DC coefficient is `−output[j+1] / output[j]`. The APflex columns give the coefficients calculated by each version. The repeated captures check the order of mode and rate changes.
- **comb.csv** covers 48 combinations of sample rate, polarity, level, resonance and mix at 111 BPM. Use 32768 frames at cutoff 1250 Hz. Let d be the nearest integer to sampleRate / 1250 and k be 1 for CombP or 0.5 for CombM. Multiply `sin(2πk(n − 2560) / d)` by the signed peak for each channel. Play at full level in [2560, 14848) and at 12% in [24576, 32768). Send silence elsewhere. Score the full render. These probes helped identify the need to check the DC coefficients independently.
- **recovery.csv** tests eight additional cases at 48 kHz and 113 BPM with 131072 frames and Mix 1. For period d set cutoff to 48000 / d Hz. With the same polarity factor k, use `cos(2πkn / d)`. Send a left-only burst at peak 0.285 in [2048, 16384). Send three right-only bursts at peak 0.04, each 8192 frames long, starting at frames 24576, 65536 and 114688. Send silence elsewhere. Score each full render and each quieter burst separately. The windows overlap the full render. This series informed the linear recovery model.
- **bursts.csv** checks eight new cases after fitting the recovery model. Use 131072 frames at 48 kHz, 117 BPM, cutoff 48000 / d Hz and Mix 0.73. Generate `sin(2πk(n + 0.375) / d)`. Each burst lasts 10240 frames. The (start, left peak, right peak) triples are (1024, 0.135, 0.015), (35712, −0.05, 0.315), (55040, 0.22, 0.025) and (104448, 0.012, 0.024). Send silence elsewhere and score the full render.

See the [technical notes](https://github.com/logik93/APflex/blob/v0.8.8/docs/TECHNICAL.md#comb-level-control-in-v088) for the detector and limitations.
