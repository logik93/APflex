# Room response measurements

RoomResponses.bin contains numerical system-response measurements collected for the wavelogik APflex project through the supplied reference plug-in's public VST2 interface in an offline virtual machine. The source was a synthetic impulse. The direct path was removed and the stereo wet response normalized to input gain. These calibration measurements are distributed with the APflex source under AGPL-3.0-only.

The file begins with APIR, followed by a little-endian 32-bit sample rate and response count. Frame counts and response positions precede interleaved little-endian 32-bit float samples. The engine prepares the FFT kernels before audio processing begins. There are 16 measured Size settings, using a 0.1-amplitude left-input impulse at 48 kHz. The capture limit is 151552 frames. Threshold-trimmed responses retain 50 ms of extra silence, and responses reaching the limit are faded over their final 50 ms.

These kernels reproduce the measured linear responses at the calibration input level. The reference exhibits level-dependent differences that a fixed convolution response cannot reproduce. See docs/TECHNICAL.md for the measured limitations.

The source DLL, preset banks, and skin artwork are external inputs.
