# tetorica-soundchip-native

Sound-chip cores for synthesizers, games and music players. Find a system below to open its source code, authorship record and license. Each component ships in [vendor/](vendor/), including Tetorica’s own engines.

## Systems and sound cores

Native targets use the `tetorica::` prefix. For example, link `tetorica::mp2k_pcm` for GBA. In the last column, each linked name opens its WASM build script. Single-backend entries are marked. SID 8580 requires `TETORICA_ENABLE_SID8580=ON` for Native builds.

| System or device | Sound core | Implementation and license | Native target / WASM recipe |
|---|---|---|---|
| Mega Drive / Genesis | YM2612, Sega PSG | [Aaron Giles’s ymfm](vendor/ymfm/) and [Tetorica Sega PSG](vendor/tetorica_sega_psg/), BSD-3-Clause. Alternative FM engine [Nuked-OPN2](vendor/nuked-opn2/), LGPL-2.1-or-later | [`ym2612`](scripts/build_ym2612_wasm.sh) · [`nuked_ym2612`](scripts/build_nuked_opn2_wasm.sh) · [`segapsg`](scripts/build_segapsg_wasm.sh) |
| Master System | SN76489-family PSG | [Tetorica Sega PSG](vendor/tetorica_sega_psg/), BSD-3-Clause | [`segapsg`](scripts/build_segapsg_wasm.sh) |
| Mega-CD / 32X | RF5C164 PCM, CD-DA, PWM | [MAME RF5C164 adaptation](vendor/mame-rf5c164/), [Tetorica CD-DA](vendor/tetorica-cdda/), [PWM renderer](vendor/mame-32x-pwm/pwm32x_core.h) and [David Haywood’s MAME source record](vendor/mame-32x-pwm/), BSD-3-Clause | [`rf5c164`](scripts/build_rf5c164_wasm.sh) · [`cdda`](scripts/build_cdda_wasm.sh) · [`pwm`](scripts/build_pwm32x_wasm.sh) |
| Sega Saturn | SCSP | [MAME SCSP adaptation](vendor/mame-scsp/), BSD-3-Clause. Experimental PCM instrument | [`scsp`](scripts/build_scsp_wasm.sh) |
| Game Boy | Four-channel DMG APU | [Wilbert Pol and Anthony Kruize’s MAME device, adapted for Tetorica](vendor/mame-gameboy/), BSD-3-Clause | [`gameboy`](scripts/build_gameboy_apu_wasm.sh) |
| Game Boy Advance | MP2K software sound engine | [Tetorica MP2K](vendor/tetorica-mp2k/), BSD-3-Clause. [Driver comparisons and provenance](vendor/tetorica-mp2k/UPSTREAM.md) | [`mp2k_pcm`](scripts/build_mp2k_pcm_wasm.sh) |
| NES / Famicom Disk System | NES APU, FDS expansion | [Tetorica C++ port](vendor/tetorica-nes/) with [JSNES](vendor/tetorica-nes/LICENSE-JSNES) (Apache-2.0) and [FDS](vendor/tetorica-nes/LICENSE-FDS) (MIT) | [`nes`](scripts/build_nesapu_wasm.sh) |
| Super Nintendo | S-DSP instrument, SPC700/S-DSP playback | [snes_spc](vendor/snes-spc/), LGPL-2.1-or-later | [`snes`](scripts/build_spc_wasm.sh) · [`spc`](scripts/build_spc_wasm.sh) |
| PC Engine / CD-ROM² | HuC6280 PSG, MSM5205 ADPCM, CD-DA | [MAME HuC6280](vendor/mame-huc6280/), [Tetorica MSM5205 port](vendor/tetorica-msm5205/) and [CD-DA](vendor/tetorica-cdda/), BSD-3-Clause | [`huc6280`](scripts/build_huc6280_wasm.sh) · [`msm5205`](scripts/build_msm5205_wasm.sh) · [`cdda`](scripts/build_cdda_wasm.sh) |
| Neo Geo Pocket | T6W28 stereo PSG | [Tetorica T6W28](vendor/tetorica-t6w28/), BSD-3-Clause | [`t6w28`](scripts/build_t6w28_wasm.sh) |
| WonderSwan | Four-channel sound device | [Wilbert Pol’s MAME sound device](vendor/mame-wonderswan/), BSD-3-Clause | [`wonderswan`](scripts/build_wonderswan_wasm.sh) |
| PlayStation | SPU | [MAME SPU adaptation](vendor/mame-ps1-spu/), BSD-3-Clause. CPU-free instrument | [`ps1_spu`](scripts/build_ps1_spu_wasm.sh) |
| Commodore 64 | SID 6581 / optional 8580 Preview | [6581 host](vendor/tetorica-sid/) with [chips/m6581](vendor/chips-m6581/) (zlib); [8580 host](vendor/tetorica-sid8580/) with [sidera](vendor/sidera/) (MIT). Tetorica hosts use BSD-3-Clause | [`sid`](scripts/build_sid_wasm.sh) · [`sid8580`](scripts/build_sid8580_wasm.sh) |
| Atari | POKEY | [Standalone libvgm adaptation and original authors](vendor/libvgm-pokey/), BSD-3-Clause | [`pokey`](scripts/build_pokey_wasm.sh) |
| NEC PC-98 | YM2203, YM2608 | [ymfm](vendor/ymfm/), BSD-3-Clause | [`ym2203`](scripts/build_ym2203_wasm.sh) · [`ym2608`](scripts/build_ym2608_wasm.sh) |
| Neo Geo | YM2610, YM2610B | [ymfm](vendor/ymfm/), BSD-3-Clause | [`ym2610`](scripts/build_ym2610b_wasm.sh) · [`ym2610b`](scripts/build_ym2610b_wasm.sh) |
| Sharp X68000 | YM2151 and OKIM6258 | [ymfm](vendor/ymfm/) and [MAME OKIM6258](vendor/mame-okim6258/), BSD-3-Clause | [`ym2151`](scripts/build_ym2151_wasm.sh) · [`okim6258`](scripts/build_okim6258_wasm.sh) |
| MSX / PC FM cards | AY-3-8910, K051649 SCC, YM2413, Y8950, YM3526, YM3812, YMF262 | [MAME AY](vendor/mame-ay8910/), [MAME SCC](vendor/mame-k051649/) and [ymfm](vendor/ymfm/), BSD-3-Clause | [`ay8910`](scripts/build_ay8910_wasm.sh) · [`k051649`](scripts/build_k051649_wasm.sh) (WASM only) · [`ym2413`](scripts/build_ym2413_wasm.sh) · [`y8950`](scripts/build_y8950_wasm.sh) · [`ym3526`](scripts/build_ym3526_wasm.sh) · [`ym3812`](scripts/build_ym3812_wasm.sh) · [`ymf262`](scripts/build_ymf262_wasm.sh) |
| Additional Yamaha devices | YM3438, YMF276, YMF288, YMF278B | [WASM build recipes](scripts/) using [ymfm](vendor/ymfm/), BSD-3-Clause | [`ym3438`](scripts/build_ym3438_wasm.sh) (WASM only) · [`ymf276`](scripts/build_ymf276_wasm.sh) (WASM only) · [`ymf288`](scripts/build_ymf288_wasm.sh) (WASM only) · [`ymf278b`](scripts/build_ymf278b_wasm.sh) (WASM only) |
| Arcade PCM | K053260, K054539, YMZ280B, X1-010, C140/C219, Sega PCM | [K053260](vendor/tetorica-k053260/), [K054539](vendor/tetorica-k054539/), [YMZ280B](vendor/tetorica-ymz280b/), [X1-010](vendor/tetorica-x1-010/), [Namco PCM](vendor/tetorica-namco-pcm/) and [Sega PCM](vendor/mame-segapcm/), BSD-3-Clause | [`k053260`](scripts/build_k053260_wasm.sh) · [`k054539`](scripts/build_k054539_wasm.sh) · [`ymz280b`](scripts/build_ymz280b_wasm.sh) · [`x1_010`](scripts/build_x1_010_wasm.sh) · [`namco_pcm`](scripts/build_namco_pcm_wasm.sh) · [`segapcm`](scripts/build_segapcm_wasm.sh) (WASM only) |
| Yamaha DX7 | MSFA synth / YM21290–YM21280 register renderer | [Google MSFA](vendor/msfa/), Apache-2.0. [Tetorica register core](vendor/tetorica-fm21290/), BSD-3-Clause with Apache-2.0 algorithm table | [`dx7`](scripts/build_dx7_wasm.sh) · `fm21290` (Native only) |
| Speech synthesis | Philips MEA8000 | [Tetorica C11 port and model credits](vendor/tetorica-mea8000/), BSD-3-Clause | [`mea8000`](scripts/build_mea8000_wasm.sh) |

The [OKIM6295](vendor/mame-okim6295/) and [libvgm MSM5205](vendor/libvgm-msm5205/) comparison sources carry their own BSD notices. For the runnable JavaScript versions see the [reference index](reference/README.md). The compiled MSM5205 target uses the separate Tetorica port linked above.

## Embed a core

- **One device** — copy a [standalone component](vendor/README.md#standalone-components) with its headers and license files. For example, [GBA MP2K](vendor/tetorica-mp2k/) builds on its own.
- **Native SDK** — choose a [CMake target and public header](native/README.md). The [examples](native/examples/) render audio without an audio device.
- **WebAssembly** — use the [per-device build recipes](wasm/README.md).

## License and distribution

Tetorica’s original code uses [BSD-3-Clause](LICENSE). Third-party implementations retain their own licenses. For example, the default YM2612 backend uses BSD-3-Clause ymfm, while the optional Nuked-OPN2 backend and the SNES/SPC cores use LGPL. [Component notices](LICENSES.md) identify the applicable terms and source files.

This table describes the checked-out SDK. Each [release](https://github.com/kyorohiro/tetorica-soundchip-native/releases) includes the source inventory and notices for that version. See the [build and packaging guide](docs/build.md), [verification record](docs/verification.md) and [architecture guide](docs/architecture.md).
