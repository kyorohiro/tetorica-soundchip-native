# Sound cores by system

Choose a device below to open its implementation or component record. Each linked component record identifies its sources and credits. The license column applies to that implementation. [Component notices](../LICENSES.md) give the file-level terms, including third-party tables and optional engines.

| System or device | Sound core | Implementation and license |
|---|---|---|
| Mega Drive / Genesis | YM2612, Sega PSG | [Aaron Giles’s ymfm](../vendor/ymfm/) and [Tetorica Sega PSG](../vendor/tetorica_sega_psg/), BSD-3-Clause. Alternative FM engine [Nuked-OPN2](../vendor/nuked-opn2/), LGPL-2.1-or-later |
| Master System | SN76489-family PSG | [Tetorica Sega PSG](../vendor/tetorica_sega_psg/), BSD-3-Clause |
| Mega-CD / 32X | RF5C164 PCM, CD-DA, PWM | [MAME RF5C164 adaptation](../vendor/mame-rf5c164/), [Tetorica CD-DA](../vendor/tetorica-cdda/), [PWM renderer](../vendor/mame-32x-pwm/pwm32x_core.h) and [David Haywood’s MAME source record](../vendor/mame-32x-pwm/), BSD-3-Clause |
| Sega Saturn | SCSP | [MAME SCSP adaptation](../vendor/mame-scsp/), BSD-3-Clause. Experimental PCM instrument |
| Game Boy | Four-channel DMG APU | [Wilbert Pol and Anthony Kruize’s MAME device, adapted for Tetorica](../vendor/mame-gameboy/), BSD-3-Clause |
| Game Boy Advance | MP2K software sound engine | [Tetorica MP2K](../vendor/tetorica-mp2k/), BSD-3-Clause. [Driver comparisons and provenance](../vendor/tetorica-mp2k/UPSTREAM.md) |
| NES / Famicom Disk System | NES APU, FDS expansion | [Tetorica C++ port](../vendor/tetorica-nes/) with [JSNES](../vendor/tetorica-nes/LICENSE-JSNES) (Apache-2.0) and [FDS](../vendor/tetorica-nes/LICENSE-FDS) (MIT) |
| Super Nintendo | S-DSP instrument, SPC700/S-DSP playback | [snes_spc](../vendor/snes-spc/), LGPL-2.1-or-later |
| PC Engine / CD-ROM² | HuC6280 PSG, MSM5205 ADPCM, CD-DA | [MAME HuC6280](../vendor/mame-huc6280/), [Tetorica MSM5205 port](../vendor/tetorica-msm5205/) and [CD-DA](../vendor/tetorica-cdda/), BSD-3-Clause |
| Neo Geo Pocket / WonderSwan | T6W28 / WonderSwan APU | [Tetorica stereo PSG](../vendor/tetorica-t6w28/) / [Wilbert Pol’s MAME sound device](../vendor/mame-wonderswan/), BSD-3-Clause |
| PlayStation | SPU | [MAME SPU adaptation](../vendor/mame-ps1-spu/), BSD-3-Clause. CPU-free instrument |
| Commodore 64 | SID 6581 / optional 8580 Preview | [6581 host](../vendor/tetorica-sid/) with [chips/m6581](../vendor/chips-m6581/) (zlib); [8580 host](../vendor/tetorica-sid8580/) with [sidera](../vendor/sidera/) (MIT). Tetorica hosts use BSD-3-Clause |
| Atari | POKEY | [Standalone libvgm adaptation and original authors](../vendor/libvgm-pokey/), BSD-3-Clause |
| PC-98 / Neo Geo / X68000 | YM2203, YM2608 / YM2610(B) / YM2151 and OKIM6258 | [ymfm](../vendor/ymfm/) and [MAME OKIM6258](../vendor/mame-okim6258/), BSD-3-Clause |
| MSX / PC FM cards | AY-3-8910, K051649 SCC, YM2413, Y8950, YM3526, YM3812, YMF262 | [MAME AY](../vendor/mame-ay8910/), [MAME SCC](../vendor/mame-k051649/) and [ymfm](../vendor/ymfm/), BSD-3-Clause |
| Additional Yamaha devices | YM3438, YMF276, YMF288, YMF278B | [WASM build recipes](../scripts/) using [ymfm](../vendor/ymfm/), BSD-3-Clause |
| Arcade PCM | K053260, K054539, YMZ280B, X1-010, C140/C219, Sega PCM | [K053260](../vendor/tetorica-k053260/), [K054539](../vendor/tetorica-k054539/), [YMZ280B](../vendor/tetorica-ymz280b/), [X1-010](../vendor/tetorica-x1-010/), [Namco PCM](../vendor/tetorica-namco-pcm/) and [Sega PCM](../vendor/mame-segapcm/), BSD-3-Clause |
| Yamaha DX7 | MSFA synth / YM21290–YM21280 register renderer | [Google MSFA](../vendor/msfa/), Apache-2.0. [Tetorica register core](tetorica-fm21290/), BSD-3-Clause with Apache-2.0 algorithm table |
| Speech synthesis | Philips MEA8000 | [Tetorica C11 port and model credits](../vendor/tetorica-mea8000/), BSD-3-Clause |

The [OKIM6295](../vendor/mame-okim6295/) and [libvgm MSM5205](../vendor/libvgm-msm5205/) comparison sources carry their own BSD notices. For the runnable JavaScript versions see the [reference index](../reference/README.md). The compiled MSM5205 target uses the separate Tetorica port linked above.

## Use one core

The [eight standalone C11 components](../vendor/README.md#copyable-c11-components) and the [C++ FM21290 renderer](tetorica-fm21290/) each build from their own directory. Copy the complete directory to keep its headers and notices together. Several Yamaha models share the same ymfm sources. For SDK-managed dependencies use the [Native target](../native/README.md) or [WASM recipe](../README.md#build-webassembly) for your device.

## Where code belongs

| Directory | Role |
|---|---|
| `cores/`, `vendor/<component>/` | Device algorithms, state and rendering. Existing component directories keep their copyable paths and source notices. |
| [native/](../native/) | SDK-facing C/C++ interfaces, target assembly and [runnable examples](../native/examples/). |
| [wasm/](../wasm/) | WebAssembly entry points and host adapters. |
| [reference/](../reference/), [tests/](../tests/) | Comparison data and executable checks. Component-specific upstream originals travel with their notices. |
| [catalog/](../catalog/), [docs/](../docs/) | Machine-readable inventories, design and verification records. |
| [scripts/](../scripts/), `build/`, `dist/` | Build and packaging tools, local build products and distribution artifacts. |
