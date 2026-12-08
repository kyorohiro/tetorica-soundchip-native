# Sound core sources

Open a component here for its implementation, credits and license. To choose by console or device, use the [system index](../README.md#systems-and-sound-cores). For the historical import paths and hashes see [source snapshots](../docs/source-snapshots.md).

## Component origins and credits

Each link opens the record that travels with the component. When adding a core, document the author and link its immediate source, upstream adaptations and comparison references as applicable. Record unknown historical revisions explicitly.

- [chips-m6581](chips-m6581/README.md)
- [libvgm-msm5205](libvgm-msm5205/README.md)
- [libvgm-pokey](libvgm-pokey/README.md)
- [mame-32x-pwm](mame-32x-pwm/README.md)
- [mame-ay8910](mame-ay8910/README.md)
- [mame-gameboy](mame-gameboy/README.md)
- [mame-huc6280](mame-huc6280/README.md)
- [mame-k051649](mame-k051649/README.md)
- [mame-okim6258](mame-okim6258/README.md)
- [mame-okim6295](mame-okim6295/README.md)
- [mame-ps1-spu](mame-ps1-spu/README.md)
- [mame-rf5c164](mame-rf5c164/README.md)
- [mame-scsp](mame-scsp/UPSTREAM.md)
- [mame-segapcm](mame-segapcm/README.md)
- [mame-wonderswan](mame-wonderswan/README.md)
- [msfa](msfa/UPSTREAM.md)
- [nuked-opn2](nuked-opn2/README.md)
- [sidera](sidera/README.md)
- [snes-spc](snes-spc/README.md)
- [tetorica-cdda](tetorica-cdda/UPSTREAM.md)
- [tetorica-fm21290](tetorica-fm21290/README.md)
- [tetorica-k053260](tetorica-k053260/README.md)
- [tetorica-k054539](tetorica-k054539/README.md)
- [tetorica-mea8000](tetorica-mea8000/README.md)
- [tetorica-mp2k](tetorica-mp2k/UPSTREAM.md)
- [tetorica-msm5205](tetorica-msm5205/README.md)
- [tetorica-namco-pcm](tetorica-namco-pcm/README.md)
- [tetorica-nes](tetorica-nes/README.md)
- [tetorica-sid](tetorica-sid/UPSTREAM.md)
- [tetorica-sid8580](tetorica-sid8580/UPSTREAM.md)
- [tetorica-t6w28](tetorica-t6w28/README.md)
- [tetorica-x1-010](tetorica-x1-010/README.md)
- [tetorica-ymz280b](tetorica-ymz280b/README.md)
- [tetorica_sega_psg](tetorica_sega_psg/README.md)
- [ymfm](ymfm/README.md)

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
| [tetorica-k053260](tetorica-k053260/) | K053260 | tetorica::k053260 |
| [tetorica-k054539](tetorica-k054539/) | K054539 | tetorica::k054539 |
| [tetorica-ymz280b](tetorica-ymz280b/) | YMZ280B | tetorica::ymz280b |
| [tetorica-x1-010](tetorica-x1-010/) | X1-010 | tetorica::x1_010 |
| [tetorica-mp2k](tetorica-mp2k/) | GBA MP2K PCM, square, Wave and Noise channels | tetorica::mp2k_pcm |
