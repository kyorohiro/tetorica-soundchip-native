# Sound core sources

Open a component here for its implementation, credits and license. To choose by console or device, use the [system index](../README.md#systems-and-sound-cores). For the historical import paths and hashes see [source snapshots](../docs/source-snapshots.md).

## Component origins and credits

Each link opens the record that travels with the component. When adding a core, document the author and link its immediate source, upstream adaptations and comparison references as applicable. Record unknown historical revisions explicitly.

| Component and source history | Authors and implementation | License texts and notices |
|---|---|---|
| [chips-m6581](chips-m6581/README.md) | Andre Weissflog and Attila Grosz ([Core source](https://github.com/floooh/chips)) | [zlib](chips-m6581/LICENSE) |
| [libvgm-msm5205](libvgm-msm5205/README.md) | Aaron Giles, eito, cam900, Valley Bell and Mao ([Core source](https://github.com/ValleyBell/libvgm/blob/bad50c571db45b872304bdcd0603dd2214f0663e/emu/cores/msm5205.c)) | [BSD-3-Clause](libvgm-msm5205/LICENSE) |
| [libvgm-pokey](libvgm-pokey/README.md) | Brad Oliver, Eric Smith and Juergen Buchmueller ([Core source](https://github.com/ValleyBell/libvgm)) | [BSD-3-Clause](libvgm-pokey/LICENSE) |
| [mame-32x-pwm](mame-32x-pwm/README.md) | David Haywood ([Core source](https://github.com/mamedev/mame/blob/df862b468443b391b24405c322aea60695d1825e/src/mame/shared/mega32x.cpp)) | [BSD-3-Clause](mame-32x-pwm/LICENSE) |
| [mame-ay8910](mame-ay8910/README.md) | Couriersud ([Core source](https://github.com/mamedev/mame/blob/dd06c01bbbd7d0c1c8aefa477c095861c7f8bf31/src/devices/sound/ay8910.cpp)) | [BSD-3-Clause](mame-ay8910/LICENSE) |
| [mame-gameboy](mame-gameboy/README.md) | Wilbert Pol, Anthony Kruize ([Core source](https://github.com/mamedev/mame/blob/0e6df89e98f10a05af5fd4df32572982e1709c81/src/devices/sound/gb.cpp)) | [BSD-3-Clause](mame-gameboy/LICENSE) |
| [mame-huc6280](mame-huc6280/README.md) | Charles MacDonald ([Core source](https://github.com/mamedev/mame/blob/ad84df9d8a14c9f2bdd996b22d2832bcdb2e4f24/src/devices/sound/c6280.cpp)) | [BSD-3-Clause](mame-huc6280/LICENSE) |
| [mame-k051649](mame-k051649/README.md) | Bryan McPhail ([Core source](https://github.com/mamedev/mame/blob/20d4667cdf485066a113f1ef24bae0887cd7134c/src/devices/sound/k051649.cpp)) | [BSD-3-Clause](mame-k051649/LICENSE) |
| [mame-okim6258](mame-okim6258/README.md) | Barry Rodewald ([Core source](https://github.com/mamedev/mame/blob/70743c6fb2602a5c2666c679b618706eabfca2ad/src/devices/sound/okim6258.cpp)) | [BSD-3-Clause](mame-okim6258/LICENSE) |
| [mame-okim6295](mame-okim6295/README.md) | Mirko Buffoni, Aaron Giles, Andrew Gardner ([Core source](https://github.com/ValleyBell/libvgm/blob/bad50c571db45b872304bdcd0603dd2214f0663e/emu/cores/okim6295.c)) | [BSD-3-Clause](mame-okim6295/LICENSE) |
| [mame-ps1-spu](mame-ps1-spu/README.md) | pSXAuthor, R. Belmont ([Core source](https://github.com/mamedev/mame/tree/a64a5d6602b19f67e091a4491f0c851a9dacf79d)) | [BSD-3-Clause](mame-ps1-spu/LICENSE) |
| [mame-rf5c164](mame-rf5c164/README.md) | Olivier Galibert, Aaron Giles ([Core source](https://github.com/mamedev/mame/blob/d0f1c15a0f6df2dd51a754cb46e6175b7079c8f2/src/devices/sound/rf5c68.cpp)) | [BSD-3-Clause](mame-rf5c164/LICENSE) |
| [mame-scsp](mame-scsp/UPSTREAM.md) | ElSemi, R. Belmont ([Core source](https://github.com/mamedev/mame/blob/a64a5d6602b19f67e091a4491f0c851a9dacf79d/src/devices/sound/scsp.cpp)) | [BSD-3-Clause](mame-scsp/LICENSE) |
| [mame-segapcm](mame-segapcm/README.md) | Hiromitsu Shioya, Olivier Galibert ([Core source](https://github.com/mamedev/mame/blob/f5149345d9a293d6b742b4a9bda99dc651c3e430/src/devices/sound/segapcm.cpp)) | [BSD-3-Clause](mame-segapcm/LICENSE) |
| [mame-wonderswan](mame-wonderswan/README.md) | Wilbert Pol ([Core source](https://github.com/mamedev/mame/blob/d0f1c15a0f6df2dd51a754cb46e6175b7079c8f2/src/mame/shared/wswansound.cpp)) | [BSD-3-Clause](mame-wonderswan/LICENSE) |
| [msfa](msfa/UPSTREAM.md) | Google Inc., Music Synthesizer for Android ([Core source](https://github.com/google/music-synthesizer-for-android)) | [Apache-2.0](msfa/COPYING) · [Notices](msfa/THIRD_PARTY_NOTICES.md) |
| [nuked-opn2](nuked-opn2/README.md) | Alexey Khokholov (Nuke.YKT) ([Core source](https://github.com/nukeykt/Nuked-OPN2)) | [LGPL-2.1-or-later](nuked-opn2/LICENSE) |
| [sidera](sidera/README.md) | Sébastien Béchet ([Core source](https://codeberg.org/sbechet/sidera)) | [MIT](sidera/LICENSE) · [Rust toolchain notices](sidera/toolchain-notices/README.md) |
| [snes-spc](snes-spc/README.md) | Shay Green (blargg) ([Core source](https://github.com/blarggs-audio-libraries/snes_spc)) | [LGPL-2.1-or-later](snes-spc/LICENSE) |
| [tetorica-cdda](tetorica-cdda/UPSTREAM.md) | kyorohiro ([Core source](https://github.com/kyorohiro/hello_ymfm_wasm/tree/d216b0d63f5061fa2e61262d6298d904076f81a6/native/cdda)) | [BSD-3-Clause](tetorica-cdda/LICENSE) · [Notice](tetorica-cdda/NOTICE.md) |
| [tetorica-fm21290](tetorica-fm21290/README.md) | kyorohiro, algorithm table from Google MSFA ([Browser model](https://github.com/kyorohiro/hello_ymfm_wasm/blob/d98aa86767dbabfd15d6316ebde094a1f66fe1b5/docs/js/fm21290.js)) | [BSD-3-Clause](tetorica-fm21290/LICENSE) · [MSFA table Apache-2.0](tetorica-fm21290/LICENSE-MSFA) |
| [tetorica-okim6295](tetorica-okim6295/README.md) | kyorohiro, based on [Mirko Buffoni, Aaron Giles and Andrew Gardner](mame-okim6295/README.md) | [BSD-3-Clause](tetorica-okim6295/LICENSE) · [Notice](tetorica-okim6295/NOTICE) |
| [tetorica-mikey](tetorica-mikey/README.md) | kyorohiro · [libvgm comparison by laoo and Valley Bell](https://github.com/ValleyBell/libvgm/blob/faa326bbf6818a435eddf328ca1f9e5cc34d1a42/emu/cores/mikey.c) | [BSD-3-Clause](tetorica-mikey/LICENSE) · [Notice](tetorica-mikey/NOTICE) |
| [tetorica-upd7759](tetorica-upd7759/README.md) | kyorohiro · [libvgm decoder table and timing by Buchmueller, Balfour, Cohen, Galibert and Giles](https://github.com/ValleyBell/libvgm/blob/faa326bbf6818a435eddf328ca1f9e5cc34d1a42/emu/cores/upd7759.c) | [BSD-3-Clause](tetorica-upd7759/LICENSE) · [Notice](tetorica-upd7759/NOTICE) |
| [tetorica-k007232](tetorica-k007232/README.md) | kyorohiro · [libvgm reference by Nicola Salmoria, Hiromitsu Shioya, Mao and cam900](https://github.com/ValleyBell/libvgm/blob/faa326bbf6818a435eddf328ca1f9e5cc34d1a42/emu/cores/k007232.c) | [BSD-3-Clause](tetorica-k007232/LICENSE) · [Notice](tetorica-k007232/NOTICE) |
| [tetorica-ga20](tetorica-ga20/README.md) | kyorohiro · [MAME reference by Acho A. Tang, R. Belmont and Valley Bell](https://github.com/mamedev/mame/blob/d0f1c15a0f6df2dd51a754cb46e6175b7079c8f2/src/devices/sound/iremga20.cpp) | [BSD-3-Clause](tetorica-ga20/LICENSE) · [Notice](tetorica-ga20/NOTICE) |
| [tetorica-multipcm](tetorica-multipcm/README.md) | kyorohiro, MAME adaptation by way of [Miguel Angel Horna (ElSemi)](https://github.com/mamedev/mame/blob/e137898540b21e1670fde645c851ffd082745af0/src/devices/sound/multipcm.cpp) | [BSD-3-Clause](tetorica-multipcm/LICENSE) · [Notice](tetorica-multipcm/NOTICE) |
| [tetorica-k053260](tetorica-k053260/README.md) | kyorohiro, adaptation of MAME by Ernesto Corvi and Alex W. Jackson ([Core source](https://github.com/mamedev/mame/blob/a64a5d6602b19f67e091a4491f0c851a9dacf79d/src/devices/sound/k053260.cpp)) | [BSD-3-Clause](tetorica-k053260/LICENSE) · [Notice](tetorica-k053260/NOTICE) |
| [tetorica-k054539](tetorica-k054539/README.md) | kyorohiro, adaptation of MAME by Olivier Galibert ([Core source](https://github.com/mamedev/mame/blob/a64a5d6602b19f67e091a4491f0c851a9dacf79d/src/devices/sound/k054539.cpp)) | [BSD-3-Clause](tetorica-k054539/LICENSE) · [Notice](tetorica-k054539/NOTICE) |
| [tetorica-mea8000](tetorica-mea8000/README.md) | kyorohiro, Philips frame data and MAME by Antoine Miné used for comparison ([Browser model](https://github.com/kyorohiro/hello_ymfm_wasm/blob/6d8dcd5ca60cf579ab56b0756646b7ed0b3cfea8/docs/synth-mea8000/voice.js)) | [BSD-3-Clause](tetorica-mea8000/LICENSE) |
| [tetorica-mp2k](tetorica-mp2k/UPSTREAM.md) | kyorohiro, original engine checked against GBA driver output ([Browser model](https://github.com/kyorohiro/hello_ymfm_wasm/blob/107e593de0f47dd66ce632c0f1d6668feb38702e/tetorica-gba-mp2k-synth/pcm-mixer.mjs)) | [BSD-3-Clause](tetorica-mp2k/LICENSE) |
| [tetorica-msm5205](tetorica-msm5205/README.md) | kyorohiro, port of libvgm by Aaron Giles, eito, cam900, Valley Bell and Mao ([Core source](https://github.com/ValleyBell/libvgm/blob/bad50c571db45b872304bdcd0603dd2214f0663e/emu/cores/msm5205.c)) | [BSD-3-Clause](tetorica-msm5205/LICENSE) · [Notice](tetorica-msm5205/NOTICE.md) |
| [tetorica-namco-pcm](tetorica-namco-pcm/README.md) | kyorohiro, adaptation of libvgm / MAME by R. Belmont ([Core source](https://github.com/ValleyBell/libvgm/blob/61b62d64455e039de2a1d01498afa9e9b5f1cb88/emu/cores/c140.c)) | [BSD-3-Clause](tetorica-namco-pcm/LICENSE) · [Notice](tetorica-namco-pcm/NOTICE) |
| [tetorica-nes](tetorica-nes/README.md) | kyorohiro, port of JSNES by Ben Firshman and contributors, FDS by FIX94 ([JSNES authors](tetorica-nes/AUTHORS-JSNES.md), [JSNES source](tetorica-nes/UPSTREAM-JSNES.md), [FDS source](tetorica-nes/UPSTREAM-FDS.md)) | [JSNES Apache-2.0](tetorica-nes/LICENSE-JSNES) · [FDS MIT](tetorica-nes/LICENSE-FDS) |
| [tetorica-sid](tetorica-sid/UPSTREAM.md) | kyorohiro, host for the Andre Weissflog / Attila Grosz core ([Underlying core](https://github.com/floooh/chips/blob/9e88298ce56319953ac7a43213a1120359f7a3a6/chips/m6581.h)) | [BSD-3-Clause](tetorica-sid/LICENSE) · [m6581 zlib](chips-m6581/LICENSE) |
| [tetorica-sid8580](tetorica-sid8580/UPSTREAM.md) | Tetorica host for sidera by Sébastien Béchet ([Underlying core](https://codeberg.org/sbechet/sidera/src/commit/15041709d26c2bc36667ba27f729332c9f523696)) | [BSD-3-Clause](tetorica-sid8580/LICENSE) · [sidera MIT](sidera/LICENSE) |
| [tetorica-t6w28](tetorica-t6w28/README.md) | kyorohiro ([Browser model](https://github.com/kyorohiro/hello_ymfm_wasm/blob/2e9d6ec7394780aec1e8c6ae0b554a3a9377fad0/docs/synth-ngp/t6w28.js)) | [BSD-3-Clause](tetorica-t6w28/LICENSE) |
| [tetorica-x1-010](tetorica-x1-010/README.md) | kyorohiro, adaptation of MAME by Luca Elia and Manbow-J ([Core source](https://github.com/mamedev/mame/blob/a64a5d6602b19f67e091a4491f0c851a9dacf79d/src/devices/sound/x1_010.cpp)) | [BSD-3-Clause](tetorica-x1-010/LICENSE) · [Notice](tetorica-x1-010/NOTICE) |
| [tetorica-ymz280b](tetorica-ymz280b/README.md) | kyorohiro, adaptation of MAME by Aaron Giles ([Core source](https://github.com/mamedev/mame/blob/a64a5d6602b19f67e091a4491f0c851a9dacf79d/src/devices/sound/ymz280b.cpp)) | [BSD-3-Clause](tetorica-ymz280b/LICENSE) · [Notice](tetorica-ymz280b/NOTICE) |
| [tetorica_sega_psg](tetorica_sega_psg/README.md) | kyorohiro ([Core source](tetorica_sega_psg/segapsg.cpp)) | [BSD-3-Clause](tetorica_sega_psg/LICENSE) |
| [ymfm](ymfm/README.md) | Aaron Giles (ymfm), kyorohiro (Tetorica serialization helper) ([Core source](https://github.com/aaronsgiles/ymfm)) | [BSD-3-Clause](ymfm/LICENSE) |

<a id="copyable-c11-components"></a>

## Standalone components

Copy a whole directory from this list, including its LICENSE and any NOTICE.
Each builds independently with `cmake -S . -B build` and `cmake --build build`.
For embedding, add the directory with CMake's `add_subdirectory` and link the
listed target. Public headers are under the component's `include/tetorica/`.

| Directory | Covers | Target |
|---|---|---|
| [tetorica-fm21290](tetorica-fm21290/) | DX7 register renderer (C++) | tetorica::fm21290 |
| [tetorica-t6w28](tetorica-t6w28/) | Neo Geo Pocket stereo PSG | tetorica::t6w28 |
| [tetorica-mea8000](tetorica-mea8000/) | MEA8000 speech | tetorica::mea8000 |
| [tetorica-namco-pcm](tetorica-namco-pcm/) | C140 and C219 | tetorica::namco_pcm |
| [tetorica-okim6295](tetorica-okim6295/) | OKI MSM6295 | tetorica::okim6295 |
| [tetorica-mikey](tetorica-mikey/) | Atari Lynx Mikey | tetorica::mikey |
| [tetorica-upd7759](tetorica-upd7759/) | NEC µPD7759 | tetorica::upd7759 |
| [tetorica-k007232](tetorica-k007232/) | Konami K007232 | tetorica::k007232 |
| [tetorica-ga20](tetorica-ga20/) | Irem GA20 | tetorica::ga20 |
| [tetorica-multipcm](tetorica-multipcm/) | MultiPCM | tetorica::multipcm |
| [tetorica-k053260](tetorica-k053260/) | K053260 | tetorica::k053260 |
| [tetorica-k054539](tetorica-k054539/) | K054539 | tetorica::k054539 |
| [tetorica-ymz280b](tetorica-ymz280b/) | YMZ280B | tetorica::ymz280b |
| [tetorica-x1-010](tetorica-x1-010/) | X1-010 | tetorica::x1_010 |
| [tetorica-mp2k](tetorica-mp2k/) | GBA MP2K PCM, square, Wave and Noise channels | tetorica::mp2k_pcm |
