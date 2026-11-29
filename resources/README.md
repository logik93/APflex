# Room response measurements

RoomResponses.bin contains numerical system-response measurements collected for the wavelogik APflex project through the supplied reference plug-in's public VST2 interface in an offline virtual machine. The source was a synthetic impulse. The direct path was removed and the stereo wet response normalized to input gain. These calibration measurements are distributed with the APflex source under AGPL-3.0-only.

The file begins with APIR, followed by a little-endian 32-bit sample rate and response count. Frame counts and response positions precede interleaved little-endian 32-bit float samples. The engine prepares the FFT kernels before audio processing begins. There are 24 measured Size settings, using a 0.1-amplitude left-input impulse at 48 kHz. The capture limit is 151552 frames. Threshold-trimmed responses retain 50 ms of extra silence, and responses reaching the limit are faded over their final 50 ms.

DrivenRooms.bin adds a sustained-excitation response at each of the same 24 positions. The APD1 header uses the APIR count, length and position layout. Each block of up to 256 stereo frames begins with a little-endian float scale followed by interleaved little-endian signed 16-bit coefficients. Multiply each coefficient by the block scale to reconstruct its amplitude.

The driven calibration uses the final cycle of three repetitions of a flat-magnitude, random-phase 262144-frame signal at 48 kHz and 0.04 RMS. Divide the stereo wet spectrum by the input spectrum, retain the causal response and fade its final 50 ms. The first 2048 samples use the impulse calibration, with a 512-frame crossfade into the driven response.

These kernels reproduce different measured excitation conditions. The reference exhibits level-dependent differences that a fixed convolution response cannot reproduce. See docs/TECHNICAL.md for the measured limitations.

The source DLL, preset banks, and skin artwork are external inputs.
