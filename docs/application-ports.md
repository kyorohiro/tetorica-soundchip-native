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

The reference files in `tests/reference/mea8000` come from hello_ymfm at `6d8dcd5ca60cf579ab56b0756646b7ed0b3cfea8`. Six cases exercise pitch, amplitude, formants, voiced/noise transitions, live frame replacement and stop/retrigger. Both Native and WASM matched the JavaScript float32 output over 7478 samples with zero measured peak error. The noise case supplies identical seeded excitation to both implementations. Hardware accuracy and the physical chip bus remain unverified.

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

Use `tetorica::k053260` and `tetorica/k053260.h` to load VGM ROM blocks and render four voices at clock/64. The comparison covers linear PCM and packed KADPCM, reverse playback, natural end, looping, independent stereo gains, mute/unmute during playback, ROM patches and the output-enable register. All 659 stereo frames matched the Analyzer exactly on Native and WASM. Test data is synthetic. The reference is the BSD-licensed Analyzer model in `tests/reference/k053260`.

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

## MP2K dry PCM mixer

Use `tetorica::mp2k_pcm` and `tetorica/mp2k_pcm.h`. Supply frame-major signed PCM samples and one resolved byte gain per voice for each FIFO. The mixer rounds each product down after division by 256, sums the contributions for each side, and writes the low eight bits. Split a render at a gain change. The API accepts 0–12 voices and allocates no memory.

The reference is the original driver in the assembled AGB-AKLE-USA Klonoa Title image, SHA-256 `3c9f37ed7a707c140ad83a69603283d47aabc80569f73411c0c19be34c1e5cd1`. Its SDK version is unidentified. The hello_ymfm harness uses SkyEmu revision `b64903f0fde8104d0796546b96859e9f682311b7` and substitutes a synthetic signed ramp and track in memory. In that configuration FIFO A is right, FIFO B is left, and the effective centre gains are 125 and 123. The first 480 bytes of each capture are startup silence.

To repeat a capture from hello_ymfm with a local reference archive, run `node tetorica-gba-mp2k-synth/reference/capture.mjs PATH_TO_ZIP '01b Title.minigsf' 12 3 fixed`. Repeat with voice counts 1 and 2. The six raw files in `tests/reference/mp2k_pcm` contain the signed byte values of the accepted W events in order for the indicated FIFO. The SDK test needs only those synthetic outputs. Each backend matched 39,168 capture bytes and 6,682 additional bytes from the Synth JS mixer across 0–12 voices.

```sh
cmake -S . -B build/mp2k-native -DCMAKE_BUILD_TYPE=Release
cmake --build build/mp2k-native --target tetorica_mp2k_pcm_fixture
sh scripts/build-wasm.sh mp2k_pcm build/mp2k-wasm
node tests/mp2k_pcm_parity.mjs build/mp2k-wasm build/mp2k-native/native/tetorica_mp2k_pcm_fixture
```

### PCM sample readers

Create a reader with `mp2k_pcm_reader_create` and pass its handle to `mp2k_pcm_render` with the same FIFO gains. The reader borrows the wave storage. Keep it alive until destroying the reader. Supply a playable end index followed by a physical lookahead byte at that index. The fixed increment is 0x00800000. For pitched playback the caller resolves the frequency and rate coefficient. Changing the step preserves the cursor. Each slot has its own cursor and interpolation phase.

For the 224-sample AKLE configuration the coefficient is 627. At keys 53, 60 and 67 the resolved frequencies are 8929, 13379 and 20045 Hz. In the synthetic loop the last playable byte is −73, its physical neighbour is 99, and the loop destination is 53. The 32-bit phase sum wraps, advances the integer cursor by its top nine bits, and retains bits 30–31 and 0–22. Gain is applied after the signed interpolation result.

Repeat the capture command above with one voice and modes `low`, `base`, `high`, `oneshot-short` and `fixed-hit-60`. A sixth case reuses the existing single-voice fixed ramp. Both backends matched 6,048 samples per FIFO per case, including loop wraps and silence after one-shot end (72,576 bytes per backend). The tests check the separate 480-byte startup prefix for silence and start the reader at the observed onset. Native and WASM render with different block splits.

### PCM channel controls and envelope

`mp2k_pcm_channel_create` borrows a reader per note. Supply the update length (224 in the AKLE comparisons) and the four unsigned ADSR coefficients. Use `mp2k_pcm_channel_controls` for track volume, pan, velocity, drum pan and master, `mp2k_pcm_channel_key_off` for release and `mp2k_pcm_channel_render` for dry FIFO output. Updates are counted from the first render of the keyed slot. A host reproducing the sequencer should start notes on the driver tick. Control edits apply at the next tick. The first sample of each tick uses the new envelope level and gains. Zero volume still advances the PCM reader. Ordinary release ends at level zero.

Seven fresh AKLE captures use the same probe and provenance as the sample-reader tests. To reproduce, select one voice and mode `held`, `off-attack`, `off-decay`, `off-sustain`, `live-gain`, `drum-pan-160` or `gain-41-9-11-73`. The ramp stimulus changes volume at FIFO index 928, pans fully left at 2272 and fully right at 2496, mutes at 2944 and resumes at 3392. Indices include 480 startup zeros. The SDK test submits the control edits 19 samples before the target tick (key-off 11 samples before) to check that cached gains persist to the boundary. This is a host API timing test against driver events on the tick. Each backend compares 84,672 post-start FIFO bytes, including the recovered waveform after mute, with different host block sizes.

### Per-note pseudo-echo

Use `mp2k_pcm_channel_create_with_echo` to set the level and duration (updates) when starting a note. The ordinary constructor uses level zero. Once release reaches the echo threshold, the channel holds the echo level. A decay reaching zero sustain can also start the tail. A nonzero level with a duration of zero still occupies one update. Calling key-off again during the tail leaves its countdown running. The exposed envelope stage distinguishes an occupied, inaudible tail from an idle slot.

Seven AKLE experiments cover level/duration pairs 32/4, 32/0, 1/1, 64/7, natural decay 40/4, and 48/24 at 224 and 352 samples per update. With 48/24, key-off occurs at update 6, the tail starts at update 7, and the slot is idle at update 31. The 1/1 tail is silent in the FIFOs but remains occupied for one update. Both output channels and the independent RAM status/level observations are recorded as sparse transitions in `tests/reference/mp2k_pcm/pseudo-echo.json`. Run the capture command above with each listed mode, 1 voice and 12 blocks (20 for 48/24). Compare RAM observations at the nearest driver update, since the probe samples RAM at FIFO writes. Ignore stale RAM level after idle. The fixture checks the first and last samples of each update and compares every post-onset FIFO byte.

### PCM voice allocation

Call `mp2k_pcm_choose_slot` before starting a note. Pass the physical channels in slot order with their track numbers and per-note priorities. The caller replaces the selected channel. A return value of -1 skips the note. The allocator checks for idle slots first and tracks key-off separately from envelope level.

The 55 single-player AKLE captures in `tests/reference/mp2k_pcm/allocation.json` cover limits from 1 to 12 slots, priority and track ordering, repeated notes, and released voices. Each note request records the zero-based slot observed in RAM, including 15 rejected requests. In the four-slot silent-release experiment, a new note takes slot 3 at update 15. Delaying that request to update 16 lets it take the newly idle slot 0. The Native and WASM fixtures also compare both FIFO streams starting at the first audible sample (928). The captures do not establish ordering between separate music players.

### Shared PCM reverb

Create one `mp2k_pcm_reverb` per mixed stereo stream using the driver's samples per update. Pass the dry FIFO A and B buffers to `mp2k_pcm_reverb_process` after mixing. Keep the same instance for successive blocks and feed silence to render the tail. A depth change takes effect on the first sample passed with that depth. Hosts applying MP2K track commands should split the block at the effective driver update.

The two delays depend on the rate mode. With 176 samples per update they are 1408 and 1584 samples. With 224 they are 1344 and 1568. Both sides receive the same delayed contribution. The implementation multiplies the sum of two history samples by depth, shifts right by nine and adds one for a negative product. Each side wraps to a signed byte. Their sum goes back into the history even at depth zero.

To reproduce the 20 AKLE comparisons, use the capture command above with 60 blocks and each mode from `tests/reference/mp2k_pcm/reverb.json`. Use three voices for `dense-echo` and one for the other modes. For each side, hash the low bytes of its FIFO write values in order with SHA-256. The fixture checks 1,916,384 bytes across 12 rate modes, asymmetric impulses, overlapping three-voice PCM and live depth changes. It repeats the comparison with 317-sample blocks and with full buffers split only at depth changes. These results cover the AKLE driver with a constant rate during each capture. Rate changes during a sounding tail and other driver revisions remain unverified.

### Square 1 and Square 2

Use `tetorica/mp2k_square.h` from the MP2K component. Supply a MIDI key, duty code, resolved peak level and ADSR codes. Advance both physical channels on the driver clock (280896 GBA clocks per update). Each tick emits ordered PSG address/value pairs and updates the mono renderer. The default Square 1 sweep register is 8. Track priority, panning and sequencing remain separate work.

The AKLE test compares 30 original-driver traces across both channels. For each channel the basic 3-key × 4-duty grid checks note-on, eight updates of sustain, key-off and pulse transitions at 48 kHz. Six further traces exercise attack, decay and nonzero release, including early key-off. Register offsets, values, write order and update numbers match exactly. Pulse edges before the final partial cycle are compared relative to the first audible sample with a two-sample tolerance; final silence is checked within one millisecond. These checks do not establish exact CPU instruction timing or analog output amplitude. To regenerate the data run `node tetorica-gba-mp2k-synth/reference/capture-native-squares.mjs PATH_TO_ZIP` from hello_ymfm after rebuilding its reference probe.

### Programmable Square 1 sweep

Set the raw instrument byte with `mp2k_square_set_sweep` before key-on. The AKLE driver writes values 0x10–0x7f directly to NR10 and substitutes 0x08 for the other tested inputs. With a nonzero time and shift, the 128 Hz sweep timer periodically adds or subtracts a shifted copy of the oscillator period register. An upward sweep can mute immediately on trigger or after a later step. A resolved pitch write during sustain updates the oscillator without restarting the sweep timer or reviving a muted voice. A new trigger restarts it.

The native and WASM fixtures replay 18 sweep settings and eight bend/LFO streams at 48 kHz, comparing ordered register writes, oscillator register transitions, output-level transitions and full wave periods in stable intervals. Timing tolerance is four host samples for frequency and level changes and two samples for wave periods. Measurement begins at the trigger. Low and high pitch bytes are emitted in order during a tick; the renderer applies the complete period. The tests supply resolved pitch edits from the Synth track controller at the observed write times. Full track command generation, instruction-level bus timing and physical hardware behavior are outside this comparison.

Regenerate the synthetic measurements with `node tetorica-gba-mp2k-synth/reference/capture-native-sweep.mjs PATH_TO_ZIP` using the same AKLE archive and reference probe as the square tests.

### Wave channel and program changes

`mp2k_wave` models one 32-step GBA Wave channel as driven by MP2K. The first note for a program selects the writable bank and loads 16 packed bytes. Changing the selected program during a held note preserves the current RAM and gate. The next key-on loads the new waveform. Repeating a note using the same program reuses RAM. Callers supply a stable program identity, a resolved peak (0–15) and the ADSR codes. The API returns ordered address/value pairs and renders signed mono samples.

The two profiles reproduce the specific Klonoa and Guilty Gear images in the reference harness. Both write NR32 using a table indexed by software envelope level. At level 9 Klonoa writes 0x00 and Guilty Gear writes 0x40. At levels 10–12 Guilty Gear writes 0x80. The mono renderer matches the pinned SkyEmu probe for those codes; this does not establish the physical DAC output for forced volume. With nonzero release, Klonoa continues stepping the envelope. The tested Guilty Gear notes hold their last volume code until the first release step, then disable the channel. SDK revision numbers for the two drivers are unknown.

Run `node tetorica-gba-mp2k-synth/reference/capture-native-wave.mjs KLONOA_ZIP GUILTY_GEAR_ZIP` from hello_ymfm to regenerate the captures. The assembled Guilty Gear image SHA-256 is `5ac50aa60a628341af739f6ffd010c69ae7a4aef98aa8116d1199c63dac33340`. For each driver, 29 cases cover program switching, repeated notes, Wave entering during a square note, all 16 sustain values, attack interruption, retrigger and release speeds 1–7. Compare every Wave RAM/register write in the test window (value, order and driver update), software levels at observed lookup times, initial sample transitions within four samples at 48 kHz and output peaks over 560 samples within each update. These captures exercise the 32-sample mode. Track arbitration, modulation and general GBA Wave bank switching remain outside the API.

### Noise channel

The CH4 key table depends on the measured driver image. For example, playback key 67 produces NR43 0x25 in Klonoa and 0 in Guilty Gear at width 15. Width 7 sets bit 3 in both. With envelope codes (1,2,5,3) and release at update 96, Klonoa writes 0x53 to NR42 on release and 0x08 at update 110. Guilty Gear retains the sustain register until update 99 and writes 0x08 there.

Regenerate `tests/reference/mp2k_pcm/noise.json` with `node tetorica-gba-mp2k-synth/reference/capture-native-noise.mjs KLONOA_ZIP GUILTY_GEAR_ZIP` in hello_ymfm. For each image the fixture checks all 128 pitch codes plus five keys × two widths × three gates (short, envelope, and retrigger one update after release). Tests compare ordered register writes per update, settled audible level transitions within 16 output samples, and the first 40 short-gate/retrigger waveform edges within five samples at 48 kHz. Transitions lasting fewer than four samples between CPU writes are excluded from the level comparison. The oscillator models the observed 48 kHz SkyEmu sampling limit. Accuracy on physical GBA hardware, other driver images, and live noise pitch edits remains unmeasured.

### Track program changes during mixed PCM and PSG playback

The `mp2k_tracks` event API accepts resolved program selections and tied notes on 16 tracks. The current integration covers fixed-rate looping PCM and all four PSG voices at full velocity and centered pan. PCM and PSG have separate render clocks. The caller supplies driver updates and manages the host output mix. Same-voice contention between PSG tracks, overlapping repeats of an identical track/key, and other program types are outside this comparison.

Regenerate `tests/reference/mp2k_pcm/tracks.json` with `node tetorica-gba-mp2k-synth/reference/capture-native-tracks.mjs KLONOA_ZIP GUILTY_GEAR_ZIP`. The instrumented SkyEmu run records CPU cycle timestamps for both FIFO streams and PSG writes together. The synthetic score holds a constant looping PCM tone on track 0. Track 1 keys Square 2 at update 0, selects Noise at 4, keys Noise at 8, releases the square key at 12, then releases the noise key at 16 alongside the PCM key.

Both drivers leave Square 2 sounding through the program change and noise key-on. Releasing its input key silences only Square 2. PCM stays at FIFO A/B levels 31/30 until its release, then falls through 15, 7, 3 and 1. Native and WASM tests compare every post-start FIFO byte and the ordered PSG writes per update. Startup FIFO lead is 480 bytes per side in Klonoa (224 bytes/update) and 224 in Guilty Gear (96 bytes/update), as in the earlier PCM program-switch capture. The first nonzero FIFO A write follows the first Square 2 duty write by 288632 and 313214 CPU cycles respectively. The standalone renderer models driver updates and exposes the PCM block immediately; reproducing DMA delivery at CPU-cycle precision remains outside the renderer.

Run the same capture command with a final `mixed-track-wave` argument for
`tests/reference/mp2k_pcm/track-wave.json`. Square 1 plays key 60 with sweep 0x4b
at update 0. Selecting Wave at update 4 and starting it at 8 leave the square
sweeping until its key is released at 12. Both drivers traverse dividers
1547, 1354, 1185, 1037, 908, 795 and 696. Wave writes 16 RAM bytes at
update 8, reuses RAM on retrigger at 18, retains the current waveform when
another program is selected at 20, and writes 16 new bytes at key-on at 24.
A constant PCM bass continues to update 16. Native and WASM compare the
two FIFO streams, ordered PSG writes on every update, audible channels,
and the held square's sampled divider halfway through each update after
advancing the PSG clock from boot. This verifies this sweep and program
sequence at 48 kHz. Simultaneous notes contending for the same PSG voice
remain uncharacterized by this test.

### PSG arbitration within one player

The Klonoa AKLE driver lets a request take a releasing PSG slot. For a held
slot, an earlier-numbered track wins even with a lower priority byte. A
later-numbered track needs a strictly higher priority. The track player
uses the resolved byte at note-on. A displaced owner's subsequent note-off
is ignored, including when both tracks played the same input key.

Run `node tetorica-gba-mp2k-synth/reference/capture-native-psg-priority.mjs KLONOA_ZIP`
in hello_ymfm to regenerate `tests/reference/mp2k_pcm/psg-priority.json`.
Each of four PSG channels was contested between tracks 0 and 1. Both orders,
late priorities 2/8/12 against initial priority 8, held/releasing gates, and
identical/different input keys give 96 captures. Opposite stereo routing
identifies the winning track independently of pitch. Native and WASM compare
the admission result, ordered trigger bytes and per-update owner, key,
priority and gate through final idle. 80 requests replaced the original
voice and 16 were rejected. Rendering retains the track API's centered pan.
This matrix covers one driver image and one player. Cross-player arbitration
and explicit same-track priority changes are outside the matrix.

### Two players sharing the PSG

In the Klonoa AKLE driver, BGM and effect songs can each use local track 0.
The reference assigned each role to each player slot in turn. The measured
tie-break follows player slot order, regardless of the BGM/effect role.
A note in slot 0 can replace a held note in slot 1 at lower priority; a
slot 1 request needs higher priority to replace a held slot 0 note.
Both can replace a releasing voice. A displaced note does not resume when
the new note ends. An explicit BGM key-on at update 32 starts a fresh note.

Regenerate `tests/reference/mp2k_pcm/psg-players.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-psg-priority.mjs KLONOA_ZIP two-players`.
The 192 cases cover each physical voice, both role assignments, both onset
orders, priorities 2/8/12 against 8, held/releasing gates and same/different
keys. In the held same-key cases the old player releases at update 10 while
the new note is still held until 12. Stereo routing identifies the owner,
and RAM records the key, gate and priority. Native and WASM compare admission,
ownership through update 47 and the ordered trigger bytes for every update.
160 later notes took ownership and 32 were rejected. This reference tests PSG
on local track 0 in both players. Cross-player PCM allocation and distinct
per-song voice group banks are outside this comparison.

### Two players sharing four PCM slots

In Klonoa AKLE (assembled SHA-256 `3c9f37ed7a707c140ad83a69603283d47aabc80569f73411c0c19be34c1e5cd1`),
BGM plays three or four fixed-rate synthetic notes at priority 8. At update 5
an effect requests the same key at priority 1, 8 or 12. Both roles use track
0 and swap player slots. With a spare slot the effect always takes slot 3.
With all four notes held, an effect in player 0 takes physical slot 3 at
priority 8 or 12. All other full-pool requests are rejected. When BGM releases
physical slot 1 at update 4, the effect takes that slot in all six cases.
BGM's note-off at update 8 leaves the effect held until its own note-off at 12.

Regenerate `tests/reference/mp2k_pcm/pcm-players.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-pcm-players.mjs KLONOA_ZIP`.
Player identity comes from the driver's owner-track pointer. Each transfer
also changes the sample from +127 to −96. After the 480-byte FIFO lead,
compare every byte on A and B and all four physical slot states after each of
24 updates (224 samples per update). This matrix uses a shared voice group.

### Separate Voice Groups for BGM and effects

Using the same Klonoa AKLE image, the two synthetic song headers point at
distinct voice tables. Both tracks explicitly select program 0. BGM uses
a constant +127 PCM loop with release 128; the effect uses −96 with release 64.
Constant samples make the sign and envelope of each voice identifiable in
the FIFO without pitch or phase ambiguity. In the spare-slot case the effect
is audible at update 5, releases at 12 and is idle at 15. Other held BGM notes
continue throughout. At update 21 a new BGM key uses its original program.

Regenerate `tests/reference/mp2k_pcm/pcm-groups.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-pcm-players.mjs KLONOA_ZIP groups`.
Swap player order, use a spare, full or releasing four-slot pool and vary effect
priority (1, 8, 12). Compare 24 updates per case against Native and WASM:
193,536 FIFO bytes and 1,728 physical slot snapshots. Admission still follows
the shared physical pool rules. These measurements cover PCM and song-start
group assignment on this driver. The two-group SDK limit and changing a group
on a live player are host API choices.

### PCM and PSG across separate Voice Groups

Both songs select program 0 and use the same key (67). Compare four PSG types
in each player order with the same Klonoa AKLE driver. Eight mixed cases hold
BGM PCM from update 0 until 20 while the effect plays PSG from 8 to 12.
The effect leaves the physical PCM slot and its FIFO contribution intact.
In 24 PSG conflicts, the two groups define distinct square duties, Wave RAM
patterns, or noise widths. BGM starts at priority 8; the effect requests the
same physical voice at priority 2, 8 or 12. Player 0 can replace player 1 in
all three cases; player 1 replaces player 0 only at priority 12. Sixteen
requests succeed. In each takeover, the BGM key-off at update 10 leaves the
effect held until its own key-off at 12. Rejected requests leave BGM in control.

Regenerate `tests/reference/mp2k_pcm/group-voices.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-group-voices.mjs KLONOA_ZIP`
after rebuilding the SkyEmu probe. Player identity comes from the RAM owner
pointer. For each of 28 updates compare PCM and PSG slot state, both PCM FIFO
streams (224 samples per side after the 480-sample startup lead), and ordered
per-device PSG writes including Wave RAM uploads. Across the matrix this gives
401,408 FIFO bytes and 658 PSG register writes. These tests cover centered
pan, the digital register interface and PCM output on this driver image;
they do not compare analog PSG audio or CPU-cycle timing.

### Playing pitched PCM from a track

A pitched program uses the signed sample reader with the key relative to the
host-supplied root key. Quantize the semitone ratio down to Q22, multiply by
the wave header rate (1/1024 Hz), then truncate to integer Hz. The low 32 bits
of Hz times the driver rate coefficient supply the reader step. Fixed programs
retain their one-byte-per-frame step. The AKLE 224-sample update uses coefficient
627; the other supported update lengths follow the Synth's rate-mode table.

Regenerate `tests/reference/mp2k_pcm/track-keys.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-track-keys.mjs KLONOA_ZIP`.
The AKLE song plays a seven-byte signed waveform with a two-byte introduction,
five-byte loop and distinct lookahead. Use root 60 at 13,379 Hz and keys
48, 60, 61, 64, 67 and 72. A second Voice Group layers a fixed percussion
wave on the same input key at update 4, releases it at 8, and the first
voice releases at 16. Repeat with the first voice fixed. Compare SHA-256 of
each 224-byte FIFO A and B block for 24 updates from the first sounding block
(480-byte lead). Each backend matches 129,024 reference bytes; fixed renders
agree across all six keys. These captures cover note-on pitch on this driver
and rate mode. Two additional captures apply BEND +32, keep it latched while widening BENDR
from 2 to 12, set BEND to -17, set the range to zero and back to 2, then
return BEND to centre. Each write is two updates apart. The same fixed
percussion enters on update 4 and releases on update 8. Across the two
captures both backends match another 21,504 FIFO bytes. The fixed-program
control matches its unbent recording throughout. The pitched reader changes
step at the update boundary while retaining its position and fractional phase.
For fractional semitones, interpolate between adjacent Q22 ratios and round
down before applying the header rate. Changes during release tails, track
LFO and one-shot track playback are outside these bend captures.

### Track PCM vibrato

The same track-keys capture script runs six additional AKLE cases. Player 0
holds C4, adds E4 at update 8, bends by -17 with range 2 at update 10, and
releases E4 and C4 at updates 14 and 16. Player 1 layers fixed percussion at
updates 4 through 7. With speed 8 and depth 8, LFODL 0 and 4 give identical
FIFOs over all 24 updates. A faster, deeper case uses speed 17, depth 32 and
LFODL 8. A fixed BGM with the same events is identical with and without LFO.

Advance the 8-bit phase once per mixer update. Fold it into a signed triangle,
multiply by depth, floor the product divided by 64, then apply that many
sixteenths of a semitone in addition to bend. Overlapping notes share phase,
including the release tail. No audible start delay was observed in the
matched delay comparison. The public controls are speed and depth.
At 224 samples/update, a live-control case freezes and resumes speed, then clears and restores depth.
The six captures match 64,512 FIFO bytes per backend;
the WASM test divides each vibrato block into 73 and 151 samples.
These comparisons cover PCM pitch modulation on AKLE at the captured tempo.

### PCM track volume, pan and note velocity

The track-keys capture also includes pitched and fixed BGM gain cases and a
muted-BGM control on AKLE. Player 0 starts C4 at velocity 33, adds E4 at
110 on update 2 and pans both right on update 4. Player 1 plays a fixed hit
at velocity 74 with volume 90 and pan 25. With BGM muted at updates 6 and
7 both FIFOs match the effect-only control. Restoring BGM at update 8
preserves the readers and envelopes. After releasing E4 at update 10 and
C4 at 16, volume and pan writes at 11 and 17 affect the release output.
All three cases compare 24 updates of 224 samples per side, 32,256 FIFO
bytes per backend. The prior 20 key, bend and vibrato captures also exercise
the existing full-velocity note API with its default gain.

### PCM one-shots from track programs

Regenerate `tests/reference/mp2k_pcm/track-shots.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-track-shots.mjs KLONOA_ZIP`.
AKLE runs with four physical slots and 224 samples per update. A looping BGM
holds slot 0. A separate player triggers the same non-looping hit on updates
1 through 4 without sending key-off. The 12 cases cover lengths 447, 448
and 449 at fixed speed and at pitched keys 48, 60 and 72 (root 60).

At fixed speed the 448-sample hit ends on the last sample of its second
update. Its slot can accept the third hit on the next update. With 449
samples the first hit still occupies its slot when the third is requested.
Pitched playback reaches the same exclusive source end at its own reader
speed. Both Native and WASM match the original driver's two FIFO streams
(64,512 bytes) and four post-update slot snapshots per update (576 total).
These snapshots verify availability at the next driver update, not CPU-cycle
timing within the update.

## Proposed order

| Order | Engine | Application source | First parity check for a Native port |
|---|---|---|---|
| 1 | MP2K software instrument | tetorica-gba-mp2k-synth/instrument.mjs and pcm-*.mjs | Fixed and pitched PCM reading and dry mixing verified. Channel gain and ordinary ADSR verified at 224 samples per update. Pseudo-echo verified. Voice allocation verified for a single player and two players sharing four slots. Shared reverb verified across 12 update lengths. Square 1/2 basic note and envelope control verified. Programmable Square 1 sweep verified. Wave RAM and envelopes verified on two driver images. Noise key mappings, envelope writes and initial noise edges verified on the same two images. Tick-based note-on/off timing across a tempo change verified on AKLE. Other sequencer commands remain open. |

Each candidate still needs source and license inventory, an explicit public API, a build target and comparison against the current application renderer. Keep third-party notices with each adaptation and use original stimuli in redistributable tests.

### PSG gain and output routing at note-on

Regenerate `tests/reference/mp2k_pcm/psg-attacks.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-psg-attacks.mjs KLONOA_ZIP`.
The AKLE test plays key 67 every two updates. Each of the four PSG types
sweeps pan from 0 to 127 at two volume/velocity combinations, then sweeps
volume over the same range at two pan/velocity combinations. For each
retrigger, compare the final NR51 route and the voice envelope register
(or the Wave volume code). All 2,048 register pairs agree on Native and WASM.
The routing picks right, left, or both. Right is selected when its scaled
gain is at least twice the left gain, including the silent zero/zero case.
Otherwise left is selected when its gain is at least twice the right gain.
Held-note gain edits, analog amplitude and CPU-cycle timing are outside this
capture. The existing mono stem renderer leaves stereo mixing to its caller.

### PSG volume and pan during a note

Run `node tetorica-gba-mp2k-synth/reference/capture-native-psg-live.mjs KLONOA_ZIP`
in the Synth workspace to regenerate `tests/reference/mp2k_pcm/psg-live-gain.json`.
The Klonoa (AKLE) driver in SkyEmu plays key 67. The test changes pan from
centre to left to right, or volume from 127 to 32 to 80, at updates 5 and 11.
Three envelope shapes place those edits in attack, decay or release.
For each of the four physical voices, the fixture compares the NR51 routing
state and the ordered level and trigger writes on every one of 140 updates.

For example, Square 1 in attack retains both outputs at update 5, routes left
at update 11, and routes right at update 43. Square and Noise rewrite their
hardware envelopes and retrigger during the edits. Wave updates its volume
code without an extra trigger. The comparison covers register behavior at
driver-update resolution on AKLE. Audible amplitudes, other driver builds and
sub-update write timing remain outside this measurement.

### PSG track pitch bend

The Klonoa AKLE driver was observed in SkyEmu using the assembled Title
image (SHA-256 `3c9f37ed7a707c140ad83a69603283d47aabc80569f73411c0c19be34c1e5cd1`).
Regenerate the public register measurements with
`node tetorica-gba-mp2k-synth/reference/capture-native-psg-bend.mjs KLONOA_ZIP`.
Each hex string in `tests/reference/mp2k_pcm/psg-bend.json` contains ordered
offset/value byte pairs for one update. Offsets 0 and 1 are the channel's low
and high pitch registers, including the trigger bit.

Native and WASM replay nine key/range combinations per voice, all 128 signed
bend values, and two changes of bend range while holding the note. All 4,860
updates match, including repeated writes with unchanged register values.
Square and Wave interpolate the observed raw endpoints in 1/64-semitone
steps. The interpolation precedes masking to the 11-bit oscillator period.
For example, key 24 at centre bend writes low 0 and high 8 before trigger.
Noise uses the integer key below the bent pitch to select NR43. Key 67 at
centre writes 0x25, and one semitone up writes 0x24. None of the held bend
commands retriggers the voice. These comparisons cover register writes on
AKLE; audible waveform accuracy and other driver profiles require separate tests.

### PSG track vibrato

Regenerate `tests/reference/mp2k_pcm/psg-lfo.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-psg-lfo.mjs KLONOA_ZIP`.
The probe, AKLE driver image and register-pair encoding are the same as for
PSG track bend. Each trace covers 64 updates, including updates with zero writes.
Key 67 is retriggered at update 12, either while held or after release at update 5.
Speed/depth pairs are 8/4, 17/32 and 64/63. Bend 23 at range 2 starts at
update 19. Depth is disabled at 27 and restored at 35. Speed is disabled at
43 and restored at 51.

Across all four voices, the Native and WASM pitch-register streams match
SkyEmu for 1,536 updates. The silent gap preserves the running track phase.
Depth zero resets modulation and phase. Speed zero holds both, so restoring
speed continues the triangle from its previous position. Noise follows the
same track modulation while quantizing pitch to its noise-register mapping.
The captures compare register writes, including repeated values and trigger
bits. Delayed vibrato onset and other driver builds are outside these cases.

### Wave vibrato and the LFO delay command

On the Klonoa AKLE Title image identified above, changing the 0xC3 (LFODL)
operand produced identical ordered NR32, NR33 and NR34 writes at delay 0, 1,
4 and 12. In one set, the track issues LFODL at update 7 while holding key 60.
In the control set the track issues it before key-on. Both sets use speed 8
or 16, depth 8, and either hold key 60 or retrigger on key 64 at update 13.
Even with pre-note delay 12, the first pitch update and the subsequent
vibrato follow the zero-delay trace. NR32 is zero at the attack, so pitch is
measured from NR33/NR34 independently of audibility.

Regenerate the 32 traces with
`node tetorica-gba-mp2k-synth/reference/capture-native-wave-delay.mjs KLONOA_ZIP`.
Each hex string in `tests/reference/mp2k_pcm/wave-delay.json` contains ordered
address/value pairs for one driver update, with the NR34 trigger bit intact.
Native and WASM replay the same Wave notes and LFO speed/depth for all delay
operands and match all 1,536 updates. The SDK therefore needs no additional
delay processing for these cases. Internal driver state, other PSG voices,
PCM and other driver builds were outside this comparison.

### Square and Noise LFODL comparison

On the same AKLE image, the Square 1, Square 2 and Noise pitch, trigger
and envelope writes matched the zero-delay trace for LFODL 1, 4 and 12.
The matrix uses the Wave timing and gate cases above. The squares use
keys 60 and 64 with depth 8. Noise uses keys 67 and 72 with depth 32,
so the vibrato crosses a discrete NR43 boundary before the second note.
For example, with speed 8, NR43 is 0x25 at update 1 and 0x24 at update 3.

Regenerate `tests/reference/mp2k_pcm/square-noise-delay.json` by passing
`square-noise` after the archive path to `capture-native-wave-delay.mjs`.
The capture checks for distinct Noise clock writes during the first held
note in each zero-delay control. Native and WASM match all 4,608 additional
updates, bringing the four-voice PSG comparison to 128 cases and 6,144
updates. This records the behavior of the tested driver and commands.

For Direct Sound, rerun `reference/check-lfo.mjs KLONOA_ZIP` in the Synth
workspace. Its 16 mid-note LFODL cases (two speeds, two gate patterns and
four delay values) match the JavaScript renderer's track phase, physical
slot frequencies and 458,752 FIFO A/B bytes. The SDK's separate PCM FIFO
coverage is described under Track PCM vibrato above.

### Live track KEYSH and TUNE

The AKLE transpose stimulus holds a note while updating (KEYSH, TUNE, BEND)
to (1,0,0), (1,16,0), (-2,-32,32), and (0,0,0), eight updates apart.
The bend range is two semitones. Key-off follows at update 32.
Native and WASM compare 40 updates from each of five SkyEmu captures,
including eight after key-off. Each 224-byte FIFO block is hashed separately
per side. The comparison covers 89,600 FIFO bytes per backend, including
the silent FIFOs during the Wave case; Wave pitch is measured independently
from the ordered NR33/NR34 writes and trigger bits.

The low and alternate-root cases exercise pitched PCM; root key 48 in the
SDK models the capture's doubled sample rate at key 60. The drum fixture
resolves input key 62 to playback key 67 and releases on input key 62.
The SDK accepts that resolved pair from the caller. The fixed PCM case
keeps the same playback speed throughout, and the Wave pitch changes without
an extra trigger. These five traces cover the indicated edits, not every
possible combination of pitch controls or every driver build.

Regenerate `tests/reference/mp2k_pcm/transpose.json` using
`node tetorica-gba-mp2k-synth/reference/capture-native-transpose.mjs KLONOA_ZIP`.

### Voice Group key splits

The AKLE test uses a single track and program. Keys 0..59 select pitched
PCM, 60..71 select Wave, and 72..127 select a second PCM waveform with
inverted samples. Native and WASM play 59/60/72 together and release them
in all six orders. A sequential run plays 59, 60, 71 and 72 across both
boundaries. A final case holds 59 and 60, releases the PCM key at update 8
with release 128, and holds Wave until update 24. All eight cases use ordinary
note-on and note-off without a program change.

The fixture compares 38 updates per case, 224 bytes per FIFO per update
(136,192 bytes per backend), plus the ordered Wave DAC enable, level and pitch
registers including trigger bits. Regenerate the recorded hashes and writes via
`node tetorica-gba-mp2k-synth/reference/capture-native-key-split.mjs KLONOA_ZIP`.
The split API is a copied, single-level SDK key map. The test compares sound
and register behavior; it does not load the driver's binary instrument table.

### Voice Group drum kit

Three SkyEmu captures use the AKLE driver image identified by the assembled
Title SHA-256 `3c9f37ed7a707c140ad83a69603283d47aabc80569f73411c0c19be34c1e5cd1`.
Keys 60 and 62 play the same looping PCM at key 67. Releasing either at
update 8 leaves the other slot held until update 12. The releasing slot's
level drops from 255 to 127. Key 63 selects a polarity-inverted sample
at key 72 in both overlapping-note runs and in a separate solo control.

Per backend, the test checks 43,008 FIFO bytes and 384 physical PCM slot
snapshots (four slots at each of 32 updates across three runs). Snapshots
include gate state, player, track, input key, priority and envelope level.
The reference outputs contain digests and slot observations. Regenerate them
with `node tetorica-gba-mp2k-synth/reference/capture-native-drum-kit.mjs KLONOA_ZIP`.
Four additional AKLE runs isolate per-key PCM pan. Both keys select the same
sample at pitch 67. Track PAN changes to 32, 96, 48 and 80 at updates 2, 6,
10 and 14. Key 60 releases at update 8, key 62 at update 12. Child pan
bytes 32/96 produce exactly the same output as 0/0 (enable bit clear).
Bytes 160/224 select positions 32/96; a fourth run swaps those positions.
The PCM mixer combines the per-note pan with track pan in each side's gain,
including after either note is released. Native and WASM match both FIFOs
and all four slots on each update (57,344 additional bytes, 512 snapshots
per backend). These captures cover pitched PCM on AKLE.

### PSG drum kits

On AKLE, play input key 60 at pitch 60, then input key 62 at pitch 67 on
the same physical PSG voice four updates later. Set track pan to 48 at
update 6 and restore center at update 10. Release the first key at update
8 and the second at update 12. Repeat with neutral child pan bytes, 160/224
(left/right at center track pan), swapped bytes and a control that omits the
first key release. The control and left/right case have identical observations
for all 32 updates on Square 1, Square 2, Wave and Noise. Releasing the
superseded key leaves the newer voice sounding. The second release enters
the release envelope. Noise uses its mapped noise period register.

Regenerate `tests/reference/mp2k_pcm/psg-kit.json` with
`node tetorica-gba-mp2k-synth/reference/capture-native-psg-kit.mjs KLONOA_ZIP`.
Per backend the test compares 512 update frames, including ordered pitch,
trigger and envelope/level register writes and NR51 routing at each update.
This checks register behavior for the captured driver and settings; analog
audio and other driver revisions are outside this comparison.

### PCM pseudo echo on overlapping track notes

On the AKLE Title image, keys 60 and 62 play the same pitched looping PCM
on one track at updates 0 and 4. Key-offs occur at 8 and 12. The probe sets
the initialized track's pseudo-echo level/duration fields before the first
note, then changes those fields once the first physical slot starts. The
driver itself initializes and renders both slots. No slot or FIFO data is
patched. This measures the sound engine independently of sequence command
encoding.

| First note (level, updates) | Second note | Slot 0 first idle update | Slot 1 first idle update |
| --- | --- | ---: | ---: |
| 0, 0 | 0, 0 | 15 | 19 |
| 0, 0 | 80, 4 | 15 | 17 |
| 48, 9 | 0, 0 | 19 | 19 |
| 48, 9 | 80, 4 | 19 | 17 |
| 48, 9 | 48, 9 | 19 | 23 |

Native and WASM each compare 71,680 FIFO bytes and 640 physical slot
snapshots across these five runs. Update zero is the first note-on, after
two lead-in ticks. The paired controls distinguish the setting latched at
note-on from later track edits. Regenerate with
`python3 tetorica-gba-mp2k-synth/reference/build.py`, followed by
`node tetorica-gba-mp2k-synth/reference/capture-native-note-echo.mjs KLONOA_ZIP`.

### Shared reverb across player slots

Two AKLE songs use distinct Voice Groups. A left-biased BGM note starts at
update 0 and a right-biased effect at 4. The effect releases at 8 and BGM at
10 with zero release coefficients. Both dry PCM slots have then stopped.
In the live cases the probe writes the shared driver depth after mixer
updates 12, 13 and 18. The FIFO blocks at 13, 14 and 19 first reflect those
changes. The SDK test applies its depth setter before rendering those blocks.

| Initial depth | Subsequent depths | First update after the last nonzero FIFO byte |
| ---: | --- | ---: |
| 0 (default) | none | 10 |
| 64 | none | 43 |
| 64 | 0, 127, 32 | 31 |
| 0 | 0, 127, 32 | 30 |

Each backend compares 114,688 FIFO bytes including the remaining silence,
64 updates per case, 224 samples per side per update. Rendering each update
in two calls of 73 and 151 samples exercises history across host buffers.
The late-enable case verifies that dry samples from both players were fed
into shared history before the first nonzero depth. These two-player tests
use one update length on the fingerprinted AKLE driver. For the underlying
delay lengths and other rate modes see the shared reverb measurements above.

Regenerate with `python3 tetorica-gba-mp2k-synth/reference/build.py` and then
`node tetorica-gba-mp2k-synth/reference/capture-native-shared-reverb.mjs KLONOA_ZIP`.

### Live shared PCM master

On AKLE, BGM begins on player 0 at update 0. Master changes from 15 to 0
for update 2. An effect starts on player 1 at 4, the BGM pan moves from 20
to 80 at 5, and the effect releases at 8. Master changes to 7 at 9 during
the effect's release, BGM releases at 12, and master returns to 15 at 18.
The probe changes the driver's shared master field after updates 1, 8 and
17; the SDK applies each change before rendering the next update.

Four captures cross a fixed master of 15 or live master changes with
reverb depths 0 or 64. In the live dry case the initial constant BGM sample
produces signed FIFO A/B values of 14/80 at update 0 and 0/4 at update 2.
With wet output the stored reverb tail continues after the dry voices end.
Per backend, all 114,688 FIFO bytes across four 64-update captures match,
including the final silent blocks. The comparisons cover an AKLE update
length of 224, with SDK renders split into 73 and 151 samples. No master
setter is called in the two control runs.

Regenerate with `python3 tetorica-gba-mp2k-synth/reference/build.py`, then
`node tetorica-gba-mp2k-synth/reference/capture-native-shared-reverb.mjs KLONOA_ZIP master`.

### MP2K tempo across a held bass note

The test starts at 150 BPM (24 ticks per quarter) and sets the tempo again at tick 4. A fixed-rate PCM bass starts at tick 0 and releases at tick 12. Square 2 plays two notes at ticks 6–10 and 14–17. The following driver update numbers are relative to the bass attack.

| Tempo after tick 4 | Bass release | First Square 2 on/off | Second Square 2 on/off |
| --- | ---: | --- | --- |
| 150 BPM | 12 | 6 / 10 | 14 / 17 |
| 90 BPM | 18 | 8 / 14 | 21 / 26 |
| 240 BPM | 9 | 6 / 8 | 11 / 13 |

SkyEmu ran the AKLE driver with synthetic instruments. The browser's `compileSong` produced the observed event times in these three cases. Native and WASM each reproduced the ordered Square 2 register writes and the hashes of both FIFO streams for 40 updates per case (224 bytes per FIFO per update). This comparison covers a single tempo change on one player. Repeated tempo changes over long songs and other sequencer commands require further verification.

Reproduce the observations with `node tetorica-gba-mp2k-synth/reference/capture-native-tempo-duet.mjs <local-AKLE-archive>` in hello_ymfm. The SDK test `tests/mp2k_pcm_parity.mjs` reads the resulting [timings, register writes and FIFO hashes](../tests/reference/mp2k_pcm/tempo-duet.json).

### Independent player clocks

A second AKLE experiment uses two song headers and separate voice groups. Program 0 is a fixed-rate PCM bass in the BGM and Square 2 in the effect. The bass holds key 48 from tick 0 to 12. Its tempo changes from 150 to 90 BPM at tick 4 and returns to 150 BPM at tick 8. The effect stays at 150 BPM. Each solo control leaves the other song empty.

| Capture | Bass attack / release update | Square 2 note gates (update) |
| --- | --- | --- |
| BGM alone | 0 / 15 | none |
| Effect alone | silent | 6–10 and 14–17 |
| Both players | 0 / 15 | 6–10 and 14–17 |

Across 40 updates, both FIFO streams in the combined capture matched the bass-only capture. The ordered Square 2 writes matched the effect-only capture within each driver update. Exact CPU cycles differed when the second player was active. The SDK regression runs the same three cases with one sequence per player on Native and WASM, checking every update including the release tail. These tracks use separate hardware voices; this experiment does not measure contention between them.

Run `reference/capture-native-player-clocks.mjs` in the Synth project with Node and the local AKLE GSF archive to reproduce the controls and [combined reference data](../tests/reference/mp2k_pcm/player-clocks.json).

### Sequenced program changes on one track

The SkyEmu AKLE experiment uses a fixed-rate ramp (program 0) and Square 2 (program 1) with a single track at 150 BPM. PCM key 48 starts at tick 0. Only the order of the two tick-4 events changes.

| Tick | VOICE then note-on | Note-on then VOICE |
| ---: | --- | --- |
| 4 | Key 72 starts on Square 2 | Key 72 starts on a second PCM slot |
| 8 | Key 48 enters PCM release | Key 48 enters PCM release |
| 10 | Square 2 retriggers with key 67 | Square 2 starts key 67 |
| 12 | Releasing key 72 leaves Square 2 key 67 sounding | PCM key 72 enters release while Square 2 key 67 continues |
| 16 | Square 2 key 67 releases | Square 2 key 67 releases |

The sequencer dispatches equal-tick events in input order. For these two scores, Native and WASM reproduced the ordered Square 2 register writes and 35,840 signed PCM FIFO bytes across 40 updates per case. This experiment measures timing by driver update. Undefined programs are an SDK policy and were outside the AKLE experiment.

Reproduce the [observed PCM release ticks, register writes and FIFO hashes](../tests/reference/mp2k_pcm/voice-order.json) with `node reference/capture-native-voice-order.mjs <local-AKLE-GSF-archive>` in the Synth project. The driver image is the fingerprinted AKLE Title reference used by the tempo experiments.

### Sequenced track volume and pan across a program change

The AKLE experiment plays a fixed-rate PCM ramp on track 0, panned left, then selects Square 2 and starts a second note on the same track at tick 4. The PCM key releases at tick 8 and Square 2 releases at tick 16. Four scores vary only the controls below.

| Case | Tick 6 | Tick 10 |
| --- | --- | --- |
| Control | Hold | Hold |
| Pan only | Pan 0 → 127 | Hold |
| Volume only | Hold | Volume 127 → 32 |
| Both | Pan 0 → 127 | Volume 127 → 32 |

The PCM FIFO output moves to the other side at tick 6 and the level changes during the release tail at tick 10. On held Square 2, each control edit causes the driver to write the envelope and trigger registers again (0x69 = 0x88 and 0x6D = 0x87). The observed Square 2 routing bits stay at 0x20 after its attack, including after the pan change. These values describe this envelope and stimulus.

Native and WASM each matched 40 driver updates per case, including both FIFO hashes per update (71,680 bytes across four cases), ordered Square 2 writes, and the final routing bits for each update. The SDK exposes routing as state. This experiment does not establish CPU-cycle timing for routing writes. Reproduce the [reference observations](../tests/reference/mp2k_pcm/sequence-mix.json) with `node reference/capture-native-sequence-mix.mjs <local-AKLE-GSF-archive>` from the Synth project.

### Sequenced pitch bend across a PCM to Square 2 program change

On the AKLE Title driver in SkyEmu, track 0 holds PCM key 48, switches to Square 2 and adds key 72 at tick 4. Both notes release at tick 18. The following 11-bit Square 2 frequency register values were observed with a looped PCM ramp. The bend updates write frequency without retriggering Square 2.

| Update | Operation | Offset in semitones | Square 2 register |
| ---: | --- | ---: | --- |
| 4 | Square 2 starts at centre | 0 | 0x705 |
| 6 | BEND 96 with range 2 | +1 | 0x713 |
| 10 | BENDR 12 while BEND remains 96 | +6 | 0x74E |
| 14 | BEND 64 | 0 | 0x705 |

Three scores (no bend, explicit initial range 2, omitted initial range) were captured for each of pitched PCM and fixed-rate PCM. Omitting the initial range produced the same FIFO output and Square 2 writes as setting it to 2. The fixed PCM output matched its unbent control throughout. For pitched PCM, the comparison follows the accumulated sample phase, including after the return to centre. Native and WASM each matched both FIFO streams for all 40 updates per case (107,520 bytes total) and all ordered Square 2 writes. This comparison covers one upward bend and range change at 224 samples per driver update.

Reproduce the [observations](../tests/reference/mp2k_pcm/sequence-bend.json) with `node reference/capture-native-sequence-bend.mjs <local-AKLE-GSF-archive>` from the Synth project.

### Sequenced vibrato across a PCM to Square 2 program change

SkyEmu ran four scores on the fingerprinted AKLE Title driver at 150 BPM. All four start pitched PCM key 48 at tick 0 with LFOS 8 and MOD 8. Two add Square 2 key 72 at tick 6 on the same track. Each arrangement is captured with LFODL 0 and 4. All scores change LFOS to 17 at tick 12, set MOD to 0 at tick 16, and release at tick 22.

The 40-update PCM FIFO traces are identical across all four cases. Adding Square 2 leaves the bass vibrato uninterrupted. Square 2 starts at frequency register 0x70B, follows the track modulation to 0x700 at tick 15, and returns to its unmodulated 0x705 at tick 16. No further frequency writes occur before release. Both LFODL operands produce identical Square 2 writes, so the SDK accepts the operand without introducing a delay in this profile.

Native and WASM each matched all ordered Square 2 writes and 71,680 bytes of FIFO A/B output. These observations cover pitch modulation, this driver image and a constant tempo at 224 samples per update. Other modulation destinations and tempo changes during vibrato are outside this comparison. Regenerate the [observations](../tests/reference/mp2k_pcm/sequence-lfo.json) with `node reference/capture-native-sequence-lfo.mjs <local-AKLE-GSF-archive>` from the Synth project.

### Sequenced KEYSH and TUNE on held notes

The AKLE Title reference in SkyEmu played PCM key 48 from tick 0 and Square 2 key 72 from tick 4 on the same track at 150 BPM. Six scores combine pitched or fixed PCM with unchanged tuning, an upward octave followed by a negative half-semitone adjustment, or the reverse. KEYSH uses a signed byte. TUNE uses a biased byte (centre 64).

| Score | Square 2 at tick 4 | After KEYSH at tick 6 | After TUNE at tick 10 |
| --- | --- | --- | --- |
| Control | 0x705 | unchanged | unchanged |
| +12 then −32/64 semitones | 0x705 | 0x782 | 0x77E |
| −12 then +32/64 semitones | 0x705 | 0x60B | 0x619 |

In each capture, releasing original key 48 at tick 14 put the PCM slot into release without an accompanying Square 2 write. Square 2 released when original key 72 was released at tick 20. Fixed-rate PCM matched its control through the release tail. Pitched PCM changed at tick 6. Native and WASM each matched all 40 updates of both FIFOs per score (107,520 bytes in total) and the ordered Square 2 writes. These comparisons cover the tested intervals and this driver build.

Regenerate the [FIFO hashes and register writes](../tests/reference/mp2k_pcm/sequence-transpose.json) with `node reference/capture-native-sequence-transpose.mjs <local-AKLE-GSF-archive>` from the Synth project. The capture checks the PCM slot's key and release update directly.

### Track priority at PCM note admission

The AKLE Title driver ran two players sharing one PCM slot in SkyEmu. BGM used base priority 4 and a positive constant sample. The effect used base priority 8 and a negative constant sample. At update 2 BGM requested key 48, at 6 the effect requested key 72, and at 28 BGM requested key 61.

| Change to BGM track priority byte | Priority at update 2 | Owner at update 6 | Priority at update 28 |
| --- | ---: | --- | ---: |
| No edit | 4 | Effect | 4 |
| Write 8 before key 48 | 12 | BGM | 12 |
| Write 8 immediately after key 48 | 4 | Effect | 12 |
| Write 4 before key 48 | 8 | Effect (tie) | 8 |
| Write 254 before key 48 | 2 | Effect | 2 |

The four writes above target byte 29 of the BGM track in emulated RAM. The owner and FIFO observations support addition modulo 256 at note admission. A held slot retains its allocation priority. In the tie, the effect used player slot 0 and BGM slot 1.

Two additional scores placed bytes `BA 08` on either side of key 48 and restored tempo with an explicit tempo event on the same tick. Both matched the control in slot state and FIFO output. The mapping of this byte sequence to a track-priority command remains unconfirmed for AKLE. The SDK's explicit PRIO event models the observed track-byte writes.

Reproduce the [seven cases](../tests/reference/mp2k_pcm/sequence-priority.json) with `node reference/capture-native-sequence-priority.mjs <local-AKLE-GSF-archive>` from the Synth project. Native and WASM each compare 40 updates per case, including owner, key, allocation priority, envelope level and both 224-byte FIFO blocks.

### Track priority when two players request Square 2

The same AKLE driver was given two Square 2 scores, BGM on the left and an effect on the right. Both requested key 67. BGM played at tick 2, the effect at tick 6, then each released its own note at ticks 10 and 14 respectively. The RAM probe changed only the BGM track's priority offset, as in the PCM comparison above.

| BGM offset edit | BGM priority at attack | Owner at tick 6 with BGM in slot 0 | Owner at tick 6 with BGM in slot 1 |
| --- | ---: | --- | --- |
| No edit | 4 | Effect | Effect |
| +8 before attack | 12 | BGM | Effect |
| +8 after attack | 4 | Effect | Effect |
| +4 before attack | 8 | BGM | Effect |

The effect requested priority 8 in both player orders. In the six takeovers, the BGM release at tick 10 left the effect held, routed right, with no Square 2 writes. Its own release at tick 14 started the envelope tail. In the two rejected requests, routing stayed left and BGM released at tick 10. On the next BGM attack (key 75, tick 26), the after-attack edit gave priority 12. The earlier PCM result with BGM in slot 1 cannot be applied to Square 2: on this driver slot 0 could take Square 2 even from the higher-priority held note.

Regenerate the [eight traces](../tests/reference/mp2k_pcm/square2-priority.json) with `node reference/capture-native-square2-priority.mjs <local-AKLE-GSF-archive>` from the Synth project. The SDK parity test compares owner, original key, priority, gate, stereo routing and ordered register writes on each of 40 updates for each score.

### Scheduling PCM pseudo echo

Two SDK scores change track 0 from (level 48, duration 9) to (80, 4) at tick 4. Key 60 is already held. The only difference is whether the edit precedes or follows the attack of key 62 at that tick. When the edit comes first, the second slot is idle at update 17; when the attack comes first, the second slot is idle at update 23. The first slot becomes idle at 19 in both cases.

Each SDK score is compared with the AKLE capture having the same track settings at its two attacks. Across the two orders, Native and WASM each matched 28,672 FIFO bytes and 256 slot snapshots. The observations measure latching by the original driver through controlled track RAM values. The same-tick event ordering is implemented and tested in the Tetorica sequencer. MP2K binary command encoding is outside this comparison.

### Scheduling shared PCM reverb

Either player's sequence can send `MP2K_REVERB`. Depth is shared across the PCM mix and its existing history. Step both scores before rendering each driver update. If both write the depth before the same sample, the last dispatched value applies.

The scheduled comparison reuses the four AKLE shared-reverb captures above. The effect score sets depth 0 at tick 13 and 32 at tick 19. The BGM score sets 127 at tick 14. Both PCM voices have already stopped by tick 10. The two constant-depth scores provide dry and wet controls. Native and WASM each matched all 114,688 FIFO bytes including the silent tail, rendering each update in blocks of 73 and 151 samples. This verifies Tetorica score dispatch against the observed AKLE mixer behavior. The capture changes shared driver memory directly.

### Scheduling the shared PCM master

The two-player SDK score starts BGM at tick 0 and sets the PCM master to 0 at tick 2. The effect starts at tick 4 and releases at 8. Its score sets the shared master to 7 at tick 9 during release, then restores 15 at tick 18. BGM changes pan at tick 5 and releases at 12. The constant-master controls omit all master events. Each score runs once dry and once at reverb depth 64.

Native and WASM each matched the four [AKLE FIFO traces](../tests/reference/mp2k_pcm/track-master.json) through update 63, including the nonzero dry output at master 0 and the wet release tail. Each comparison covers 114,688 FIFO bytes, rendered in blocks of 73 and 151 samples per update. The reference probe changes driver memory directly. These tests cover the SDK event and its timing on this mixer configuration.

### Browser pattern scores on Native and WASM

The Synth's `compileNativeScore(song)` returns little-endian event records, an initial tempo of 75, and a driver-update end time. Register the song's programs in the selected player's group and dispatch one sequence step before each mixer update. The host supplies sample memory and PSG programs.

The comparison uses an eight-tick PCM bass / Square 2 phrase three times followed by an eight-tick coda. Each Square 2 note at offset 6 lasts four ticks, spanning the return. The pattern score and an independently written linear score compile to identical records. Across 40 updates the two SDK builds match on event counts, ordered Square 2 writes, routing and 17,920 FIFO bytes. The test checks Square 2 attacks at updates 6, 14, 22 and 27 and the absence of retriggers at 8, 16 and 24. This test compares the browser compiler and SDKs; the existing tempo captures above document the separate AKLE comparisons.

Run `node tetorica-gba-mp2k-synth/reference/check-native-arrangement.mjs <native-fixture> <wasm-build-directory>` in the Synth repository after building the MP2K fixture and WASM.

### Voice Group data alongside a compiled score

The Synth's **Native score + voices…** ZIP supplies the event stream, a JSON manifest and separate signed PCM files. The arrangement comparison unpacks the ZIP and registers each program from its manifest on both hosts. Native receives the decoded fields and waveform bytes through the fixture pipe. WASM registers them from JavaScript. Sample allocations remain live until the player is destroyed.

For the fixed looping bass and Square 2, the hash of the complete 40-update trace matches the earlier host-configured result. A second pass uses a pitched one-shot and compares the changed FIFO trace between hosts. Both passes also check the ordered Square 2 writes against each other. These comparisons exercise transport of Synth data to the SDKs.
