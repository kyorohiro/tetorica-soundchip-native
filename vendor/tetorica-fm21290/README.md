# YM21290 / YM21280 register renderer

The FM21290 C++ register renderer follows kyorohiro’s [Tetorica browser model](https://github.com/kyorohiro/hello_ymfm_wasm/blob/d98aa86767dbabfd15d6316ebde094a1f66fe1b5/docs/js/fm21290.js). Its 32 algorithm routes in
[`fm21290_algorithms.inc`](fm21290_algorithms.inc) retain Google Inc.’s
2012 Apache-2.0 attribution. See the [browser routing table](https://github.com/kyorohiro/hello_ymfm_wasm/blob/d98aa86767dbabfd15d6316ebde094a1f66fe1b5/docs/js/fm21290_algorithms.js), [original MSFA table](https://github.com/google/music-synthesizer-for-android/blob/f67d41d313b7dc85f6fb99e79e515cc9d208cfff/app/src/main/jni/fm_core.cc)
and [license](LICENSE-MSFA). The Synth’s [register notes](https://github.com/kyorohiro/hello_ymfm_wasm/blob/d98aa86767dbabfd15d6316ebde094a1f66fe1b5/docs/synth-fm21290/registers.md) cite the DX7 ROM analysis separately.

Copy this directory with both licenses. Build with `cmake -S . -B build` and `cmake --build build`, or use `add_subdirectory` and link `tetorica::fm21290`. The [public C interface](include/tetorica/fm21290.h) exposes register writes and mono rendering. The renderer is [BSD-3-Clause](LICENSE).
