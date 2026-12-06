# Namco C140 and C219 PCM cores

Tetorica’s C11 port follows the VGM Analyzer playback model. The linked JavaScript
files are the versions used for Native and WASM comparison.

- C140: [c140_playback.js](https://github.com/kyorohiro/hello_ymfm_wasm/blob/6cec62b5fd352b8ad0314c52e358fa9539ae6696/docs/vgm_analyzer/c140_playback.js), adapted from the [upstream device source](https://github.com/ValleyBell/libvgm/blob/61b62d64455e039de2a1d01498afa9e9b5f1cb88/emu/cores/c140.c) credited to R. Belmont.
- C219: [c219_playback.js](https://github.com/kyorohiro/hello_ymfm_wasm/blob/6cec62b5fd352b8ad0314c52e358fa9539ae6696/docs/vgm_analyzer/c219_playback.js), adapted from the [upstream device source](https://github.com/ValleyBell/libvgm/blob/61b62d64455e039de2a1d01498afa9e9b5f1cb88/emu/cores/c219.c) credited to R. Belmont, superctr and Valley Bell.

The upstream links identify readable revisions of the credited implementations.
The historical upstream revision used for each adaptation was not recorded here.
Retain the [upstream attribution](NOTICE) and [BSD-3-Clause license](LICENSE).
