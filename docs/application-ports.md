# Synth and Analyzer port candidates

Application paths below refer to the hello_ymfm checkout at 3cac10bf. This is a shortlist of recent application engines reviewed for Native SDK integration.

## Nuked-OPN2

Ported the timed write path from hello_ymfm commit d79e9b8a. Use the raw Native constructor `tetorica_nuked_create_timed()` or the WASM export `_ym2612_create_timed()` when replaying timestamped register writes. Each address or data write advances 24 internal clocks and contributes one stereo source frame. Generate consumes these frames first. Reset discards pending frames. The buffer holds 4096 frames; writes beyond capacity still advance the chip but their audio is discarded. Drain the buffer regularly. The existing constructors retain their original timing and allocation behavior. The optional Nuked backend retains its existing LGPL license.

The Native co-link fixture and `node tests/nuked_timed_wasm_smoke.mjs BUILD_DIRECTORY` compare held FM with 1024 writes to the disabled DAC against the same phrase without those writes. The WASM test takes an optional second build directory for sample-by-sample comparison with the application. This covers 6144 stereo frames of this stimulus.

## T6W28 — integrated

The BSD-3-Clause C11 core is available through `tetorica::t6w28` and `<tetorica/t6w28.h>`. Create a handle with the host output rate, write PSG bytes to port 0 (right) or 1 (left), render into two caller-owned float arrays, then destroy the handle. The left bank supplies the three audible tone periods; the right bank supplies the noise control and Tone 3 period used by the variable noise clock. Both banks have independent attenuation. Rendering and register writes allocate no memory. The handheld DAC is a separate device.

The comparison oracle is a byte-identical copy of hello_ymfm's `docs/synth-ngp/t6w28.js` at commit `2e9d6ec7394780aec1e8c6ae0b554a3a9377fad0`. At 32000, 44100, 48000 and 96000 Hz, the Native library and WASM each matched both JS float32 channels over 85195 frames per rate. Stimuli include silent reset, independent port latches, all attenuation codes, both noise modes at all four clocks, changing the variable clock, per-side mutes and rendering with different block boundaries. These are comparisons to the application model; hardware accuracy remains unmeasured.

```sh
cmake -S . -B build/t6w28-native -DCMAKE_BUILD_TYPE=Release
cmake --build build/t6w28-native --target tetorica_t6w28_fixture
sh scripts/build-wasm.sh t6w28 build/t6w28-wasm
node tests/t6w28_parity.mjs build/t6w28-wasm build/t6w28-native/native/tetorica_t6w28_fixture
```

## MEA8000 — integrated

Use the BSD-3-Clause C11 target `tetorica::mea8000` and header `tetorica/mea8000.h`. Supply packed four-byte frames with `mea8000_set_frames`, start the voice with its pitch byte, and render mono float PCM at 8000 Hz. Frame replacement during speech takes effect at a frame boundary. The host handles output resampling and any note-off fade.

The reference files in `reference/mea8000` come from hello_ymfm at `6d8dcd5ca60cf579ab56b0756646b7ed0b3cfea8`. Six cases exercise pitch, amplitude, formants, voiced/noise transitions, live frame replacement and stop/retrigger. Both Native and WASM matched the JavaScript float32 output over 7478 samples with zero measured peak error. The noise case supplies identical seeded excitation to both implementations. Hardware accuracy and the physical chip bus remain unverified.

```sh
cmake -S . -B build/mea8000-native -DCMAKE_BUILD_TYPE=Release
cmake --build build/mea8000-native --target tetorica_mea8000_fixture
sh scripts/build-wasm.sh mea8000 build/mea8000-wasm
node tests/mea8000_parity.mjs build/mea8000-wasm build/mea8000-native/native/tetorica_mea8000_fixture
```

## C140 and C219

Use `tetorica::namco_pcm` and `tetorica/namco_pcm.h`. Choose the C140 System 2, C140 System 21 or C219 model at creation. Load VGM-order ROM blocks using the declared total size and byte offset. Render stereo at the rate returned by `namco_pcm_sample_rate` for the VGM clock. Reset keeps the ROM and mute settings. Muted voices continue advancing.

The BSD-3-Clause Analyzer references are pinned to hello_ymfm commit `6cec62b5fd352b8ad0314c52e358fa9539ae6696`. The fixture compares both output channels for linear and compressed decoding, bank addressing, pan, one-shot and looped playback, mute, partial ROM updates and reset. C219 also exercises mirrored bank registers, inversion and multiple voices using the shared noise generator. Using synthetic ROM data, Native and WASM each matched both JS output channels exactly across 2,632 frames per C140 configuration and 3,188 C219 frames. Physical hardware remains unmeasured.

```sh
cmake -S . -B build/namco-native -DCMAKE_BUILD_TYPE=Release
cmake --build build/namco-native --target tetorica_namco_pcm_fixture
sh scripts/build-wasm.sh namco_pcm build/namco-wasm
node tests/namco_pcm_parity.mjs build/namco-wasm build/namco-native/native/tetorica_namco_pcm_fixture
```

## K053260

Use `tetorica::k053260` and `tetorica/k053260.h` to load VGM ROM blocks and render four voices at clock/64. The comparison covers linear PCM and packed KADPCM, reverse playback, natural end, looping, independent stereo gains, mute/unmute during playback, ROM patches and the output-enable register. All 659 stereo frames matched the Analyzer exactly on Native and WASM. Test data is synthetic. The reference is the BSD-licensed Analyzer model in `reference/k053260`.

Build with `sh scripts/build-wasm.sh k053260 build/konami-wasm`. Build the CMake target `tetorica_k053260_fixture` and run `node tests/k053260_parity.mjs build/konami-wasm PATH_TO_FIXTURE` to compare Native and WASM.

## K054539

Use `tetorica::k054539` and `tetorica/k054539.h` for eight-voice stereo rendering. The constructor takes the Analyzer flags for stereo reversal, reverb-return disable and position latching. The deterministic ROM exercises 8-bit PCM, 16-bit PCM, packed DPCM, reverse addressing, loop markers, register edits and per-channel mutes. After key-off, an isolated voice has a nonzero delayed stereo return with reverb enabled and silence with the return disabled. The test crosses the delay-buffer wrap point.

Native and WASM each matched the Analyzer exactly for 8,868 stereo frames in each of five flag configurations (0, 1, 2, 4, 7). These are playback-model comparisons with synthetic data. Hardware fidelity remains unmeasured.

```sh
cmake -S . -B build/konami-native -DCMAKE_BUILD_TYPE=Release
cmake --build build/konami-native --target tetorica_k054539_fixture
sh scripts/build-wasm.sh k054539 build/konami-wasm
node tests/k054539_parity.mjs build/konami-wasm build/konami-native/native/tetorica_k054539_fixture
```

## YMZ280B

Use `tetorica::ymz280b` and `tetorica/ymz280b.h` for eight voices at clock/192. The test compares the Analyzer's interpolated ADPCM, signed 8-bit PCM and little-endian 16-bit PCM with Native and WASM using synthetic ROM blocks. A 13-byte ADPCM loop at half the output rate repeats every 52 frames. Interpolation retains the preceding sample on first entry. The test compares successive settled periods and checks the resumed waveform after muting for 17 frames. Both Native and WASM matched all 1,799 stereo frames exactly. The test also exercises indirect ROM writes, pan, gain, pitch, global enable and key-off decay.

## X1-010

Use `tetorica::x1_010` and `tetorica/x1_010.h` for 16 channels at clock/512. PCM uses the 20-bit ROM window. Wavetable mode reads waveform and stereo envelope data from chip RAM. The synthetic test exercises natural PCM end, the zero-frequency fallback, mute/unmute, both envelope modes, left-to-right volume changes, live waveform/envelope writes, and simultaneous PCM and wavetable output. Native and WASM each matched both Analyzer output channels for all 2,394 frames. Hardware fidelity remains unmeasured.

To reproduce either this comparison or the YMZ280B comparison, configure CMake with testing enabled, build `tetorica_CHIP_fixture`, run `sh scripts/build-wasm.sh CHIP build/CHIP-wasm`, then `node tests/CHIP_parity.mjs build/CHIP-wasm PATH_TO_FIXTURE`. Substitute `x1_010` or `ymz280b` for CHIP.

## Proposed order

| Order | Engine | Application source | First parity check for a Native port |
|---|---|---|---|
| 1 | MP2K software instrument | tetorica-gba-mp2k-synth/instrument.mjs and pcm-*.mjs | Start with the existing FIFO A/B reference vectors and voice-allocation cases; scope PSG, scheduling and the public host API separately. |

Each candidate still needs source and license inventory, an explicit public API, a build target and comparison against the current application renderer. Keep third-party notices with each adaptation and use original stimuli in redistributable tests.
