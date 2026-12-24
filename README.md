# tetorica-soundchip-native

Sound-chip cores for synthesizers, games and music players. Find a system below to open its source code, authorship record and license. Each component ships in [cores/](cores/), including Tetorica’s own engines.

| Find | Directory |
|---|---|
| Sound algorithms, source credits and licenses | [cores/](cores/) |
| C and C++ SDK interfaces | [bindings/native/](bindings/native/) |
| Browser and WebAssembly interfaces | [bindings/wasm/](bindings/wasm/) |
| Programs that play or render audio | [examples/](examples/) |

Find original authors, source records and the license texts for all components in the [core credits and license table](cores/README.md#component-origins-and-credits). For existing projects see the [source path migration table](docs/build.md#source-path-migration).

## Systems and sound cores

Native targets use the `tetorica::` prefix. For example, link `tetorica::mp2k_pcm` for GBA. In the last column, each linked name opens its WASM build script. Single-backend entries are marked. SID 8580 requires `TETORICA_ENABLE_SID8580=ON` for Native builds.

| System or device | Sound core | Implementation and license | Native target / WASM recipe |
|---|---|---|---|
| Mega Drive / Genesis | YM2612, Sega PSG | [Aaron Giles’s ymfm](cores/ymfm/) and [Tetorica Sega PSG](cores/tetorica_sega_psg/), BSD-3-Clause. Alternative FM engine [Nuked-OPN2](cores/nuked-opn2/), LGPL-2.1-or-later | [`ym2612`](scripts/build_ym2612_wasm.sh) · [`nuked_ym2612`](scripts/build_nuked_opn2_wasm.sh) · [`segapsg`](scripts/build_segapsg_wasm.sh) |
| Master System | SN76489-family PSG | [Tetorica Sega PSG](cores/tetorica_sega_psg/), BSD-3-Clause | [`segapsg`](scripts/build_segapsg_wasm.sh) |
| Mega-CD / 32X | RF5C164 PCM, CD-DA, PWM | [MAME RF5C164 adaptation](cores/mame-rf5c164/), [Tetorica CD-DA](cores/tetorica-cdda/), [PWM renderer](cores/mame-32x-pwm/pwm32x_core.h) and [David Haywood’s MAME source record](cores/mame-32x-pwm/), BSD-3-Clause | [`rf5c164`](scripts/build_rf5c164_wasm.sh) · [`cdda`](scripts/build_cdda_wasm.sh) · [`pwm`](scripts/build_pwm32x_wasm.sh) |
| Sega Saturn | SCSP | [MAME SCSP adaptation](cores/mame-scsp/), BSD-3-Clause. Experimental PCM instrument | [`scsp`](scripts/build_scsp_wasm.sh) |
| Game Boy | Four-channel DMG APU | [Wilbert Pol and Anthony Kruize’s MAME device, adapted for Tetorica](cores/mame-gameboy/), BSD-3-Clause | [`gameboy`](scripts/build_gameboy_apu_wasm.sh) |
| Game Boy Advance | MP2K software sound engine | [Tetorica MP2K](cores/tetorica-mp2k/), BSD-3-Clause. [Driver comparisons and provenance](cores/tetorica-mp2k/UPSTREAM.md) | [`mp2k_pcm`](scripts/build_mp2k_pcm_wasm.sh) |
| NES / Famicom Disk System | NES APU, FDS expansion | [Tetorica C++ port](cores/tetorica-nes/) with [JSNES](cores/tetorica-nes/LICENSE-JSNES) (Apache-2.0) and [FDS](cores/tetorica-nes/LICENSE-FDS) (MIT) | [`nes`](scripts/build_nesapu_wasm.sh) |
| Super Nintendo | S-DSP instrument, SPC700/S-DSP playback | [snes_spc](cores/snes-spc/), LGPL-2.1-or-later | [`snes`](scripts/build_spc_wasm.sh) · [`spc`](scripts/build_spc_wasm.sh) |
| PC Engine / CD-ROM² | HuC6280 PSG, MSM5205 ADPCM, CD-DA | [MAME HuC6280](cores/mame-huc6280/), [Tetorica MSM5205 port](cores/tetorica-msm5205/) and [CD-DA](cores/tetorica-cdda/), BSD-3-Clause | [`huc6280`](scripts/build_huc6280_wasm.sh) · [`msm5205`](scripts/build_msm5205_wasm.sh) · [`cdda`](scripts/build_cdda_wasm.sh) |
| Neo Geo Pocket | T6W28 stereo PSG | [Tetorica T6W28](cores/tetorica-t6w28/), BSD-3-Clause | [`t6w28`](scripts/build_t6w28_wasm.sh) |
| WonderSwan | Four-channel sound device | [Wilbert Pol’s MAME sound device](cores/mame-wonderswan/), BSD-3-Clause | [`wonderswan`](scripts/build_wonderswan_wasm.sh) |
| PlayStation | SPU | [MAME SPU adaptation](cores/mame-ps1-spu/), BSD-3-Clause. CPU-free instrument | [`ps1_spu`](scripts/build_ps1_spu_wasm.sh) |
| Commodore 64 | SID 6581 / optional 8580 Preview | [6581 host](cores/tetorica-sid/) with [chips/m6581](cores/chips-m6581/) (zlib); [8580 host](cores/tetorica-sid8580/) with [sidera](cores/sidera/) (MIT). Tetorica hosts use BSD-3-Clause | [`sid`](scripts/build_sid_wasm.sh) · [`sid8580`](scripts/build_sid8580_wasm.sh) |
| Atari Lynx | Mikey | [Tetorica Mikey](cores/tetorica-mikey/), BSD-3-Clause | [`mikey`](scripts/build_mikey_wasm.sh) |
| Atari | POKEY | [Standalone libvgm adaptation and original authors](cores/libvgm-pokey/), BSD-3-Clause | [`pokey`](scripts/build_pokey_wasm.sh) |
| NEC PC-98 | YM2203, YM2608 | [ymfm](cores/ymfm/), BSD-3-Clause | [`ym2203`](scripts/build_ym2203_wasm.sh) · [`ym2608`](scripts/build_ym2608_wasm.sh) |
| Neo Geo | YM2610, YM2610B | [ymfm](cores/ymfm/), BSD-3-Clause | [`ym2610`](scripts/build_ym2610b_wasm.sh) · [`ym2610b`](scripts/build_ym2610b_wasm.sh) |
| Sharp X68000 | YM2151 and OKIM6258 | [ymfm](cores/ymfm/) and [MAME OKIM6258](cores/mame-okim6258/), BSD-3-Clause | [`ym2151`](scripts/build_ym2151_wasm.sh) · [`okim6258`](scripts/build_okim6258_wasm.sh) |
| MSX / PC FM cards | AY-3-8910, K051649 SCC, YM2413, Y8950, YM3526, YM3812, YMF262 | [MAME AY](cores/mame-ay8910/), [MAME SCC](cores/mame-k051649/) and [ymfm](cores/ymfm/), BSD-3-Clause | [`ay8910`](scripts/build_ay8910_wasm.sh) · [`k051649`](scripts/build_k051649_wasm.sh) (WASM only) · [`ym2413`](scripts/build_ym2413_wasm.sh) · [`y8950`](scripts/build_y8950_wasm.sh) · [`ym3526`](scripts/build_ym3526_wasm.sh) · [`ym3812`](scripts/build_ym3812_wasm.sh) · [`ymf262`](scripts/build_ymf262_wasm.sh) |
| Additional Yamaha devices | YM3438, YMF276, YMF288, YMF278B | [WASM build recipes](scripts/) using [ymfm](cores/ymfm/), BSD-3-Clause | [`ym3438`](scripts/build_ym3438_wasm.sh) (WASM only) · [`ymf276`](scripts/build_ymf276_wasm.sh) (WASM only) · [`ymf288`](scripts/build_ymf288_wasm.sh) (WASM only) · [`ymf278b`](scripts/build_ymf278b_wasm.sh) (WASM only) |
| CPS-1 | YM2151 and OKI MSM6295 | [ymfm](cores/ymfm/) and [Tetorica MSM6295](cores/tetorica-okim6295/), BSD-3-Clause | [`ym2151`](scripts/build_ym2151_wasm.sh) · [`okim6295`](scripts/build_okim6295_wasm.sh) |
| Arcade PCM | NEC µPD7759, Konami K007232, Irem GA20, MultiPCM, K053260, K054539, YMZ280B, X1-010, C140/C219, Sega PCM | [µPD7759](cores/tetorica-upd7759/), [K007232](cores/tetorica-k007232/), [Irem GA20](cores/tetorica-ga20/), [MultiPCM](cores/tetorica-multipcm/), [K053260](cores/tetorica-k053260/), [K054539](cores/tetorica-k054539/), [YMZ280B](cores/tetorica-ymz280b/), [X1-010](cores/tetorica-x1-010/), [Namco PCM](cores/tetorica-namco-pcm/) and [Sega PCM](cores/mame-segapcm/), BSD-3-Clause | [`upd7759`](scripts/build_upd7759_wasm.sh) · [`k007232`](scripts/build_k007232_wasm.sh) · [`k053260`](scripts/build_k053260_wasm.sh) · [`k054539`](scripts/build_k054539_wasm.sh) · [`ymz280b`](scripts/build_ymz280b_wasm.sh) · [`x1_010`](scripts/build_x1_010_wasm.sh) · [`namco_pcm`](scripts/build_namco_pcm_wasm.sh) · [`segapcm`](scripts/build_segapcm_wasm.sh) (WASM only) |
| Yamaha DX7 | MSFA synth / YM21290–YM21280 register renderer | [Google MSFA](cores/msfa/), Apache-2.0. [Tetorica register core](cores/tetorica-fm21290/), BSD-3-Clause with Apache-2.0 algorithm table | [`dx7`](scripts/build_dx7_wasm.sh) · `fm21290` (Native only) |
| Speech synthesis | Philips MEA8000 | [Tetorica C11 port and model credits](cores/tetorica-mea8000/), BSD-3-Clause | [`mea8000`](scripts/build_mea8000_wasm.sh) |

The [OKIM6295](cores/mame-okim6295/) and [libvgm MSM5205](cores/libvgm-msm5205/) comparison sources carry their own BSD notices. For the runnable JavaScript versions see the [reference index](tests/reference/README.md). The compiled MSM5205 target uses the separate Tetorica port linked above.

## Embed a core

- **One device** — copy a [standalone component](cores/README.md#standalone-components) with its headers and license files. For example, [GBA MP2K](cores/tetorica-mp2k/) builds on its own.
- **Native SDK** — choose a [CMake target and public header](bindings/native/README.md). The [examples](examples/) render audio without an audio device.
- **WebAssembly** — use the [per-device build recipes](bindings/wasm/README.md).

## License and distribution

Tetorica’s original code uses [BSD-3-Clause](LICENSE). Third-party implementations retain their own licenses. For example, the default YM2612 backend uses BSD-3-Clause ymfm, while the optional Nuked-OPN2 backend and the SNES/SPC cores use LGPL. [Component notices](LICENSES.md) identify the applicable terms and source files.

This table describes the checked-out SDK. Each [release](https://github.com/kyorohiro/tetorica-soundchip-native/releases) includes the source inventory and notices for that version. See the [build and packaging guide](docs/build.md), [verification record](docs/verification.md) and [architecture guide](docs/architecture.md).
