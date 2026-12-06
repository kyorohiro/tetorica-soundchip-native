# Synth and Analyzer port candidates

Application paths below refer to the hello_ymfm checkout at 3cac10bf. This is a shortlist of recent application engines reviewed for Native SDK integration.

## Nuked-OPN2

Ported the timed write path from hello_ymfm commit d79e9b8a. Use the raw Native constructor `tetorica_nuked_create_timed()` or the WASM export `_ym2612_create_timed()` when replaying timestamped register writes. Each address or data write advances 24 internal clocks and contributes one stereo source frame. Generate consumes these frames first. Reset discards pending frames. The buffer holds 4096 frames; writes beyond capacity still advance the chip but their audio is discarded. Drain the buffer regularly. The existing constructors retain their original timing and allocation behavior. The optional Nuked backend retains its existing LGPL license.

The Native co-link fixture and `node tests/nuked_timed_wasm_smoke.mjs BUILD_DIRECTORY` compare held FM with 1024 writes to the disabled DAC against the same phrase without those writes. The WASM test takes an optional second build directory for sample-by-sample comparison with the application. This covers 6144 stereo frames of this stimulus.

## Proposed order

| Order | Engine | Application source | First parity check for a Native port |
|---|---|---|---|
| 1 | T6W28 | docs/synth-ngp/t6w28.js | Same two-port register trace, stereo attenuation and variable noise clock. |
| 2 | MEA8000 | docs/synth-mea8000/frames.js and voice.js | Compare voiced frame transitions at the native filter rate; establish a repeatable noise input for noise tests. |
| 3 | C140 and C219 | docs/vgm_analyzer/c140_playback.js and c219_playback.js | Compare ROM addressing, sample decoding, looping and pan separately for each variant. |
| 4 | K053260 and K054539 | docs/vgm_analyzer/k053260_playback.js and k054539_playback.js | Compare per-voice ROM decode and stereo output; exercise K054539 reverb separately. |
| 5 | YMZ280B and X1-010 | docs/vgm_analyzer/ymz280b_playback.js and x1_010_playback.js | Compare YMZ280B sample modes and X1-010 PCM and wavetable modes with original fixtures. |
| 6 | MP2K software instrument | tetorica-gba-mp2k-synth/instrument.mjs and pcm-*.mjs | Start with the existing FIFO A/B reference vectors and voice-allocation cases; scope PSG, scheduling and the public host API separately. |

Each candidate still needs source and license inventory, an explicit public API, a build target and comparison against the current application renderer. Keep third-party notices with each adaptation and use original stimuli in redistributable tests.
