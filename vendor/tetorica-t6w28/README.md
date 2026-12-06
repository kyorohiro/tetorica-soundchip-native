# T6W28 stereo PSG

The C11 implementation ports kyorohiro's BSD-3-Clause NGP Synth model and is
compared sample-for-sample with [t6w28.js](https://github.com/kyorohiro/hello_ymfm_wasm/blob/2e9d6ec7394780aec1e8c6ae0b554a3a9377fad0/docs/synth-ngp/t6w28.js).
Keep the component [license](LICENSE) with the code.

The Synth records clock and routing references in its [design notes](https://github.com/kyorohiro/hello_ymfm_wasm/blob/2e9d6ec7394780aec1e8c6ae0b554a3a9377fad0/docs/synth-ngp/README.md).
These include Wilbert Pol's [MAME T6W28 device](https://github.com/mamedev/mame/blob/a64a5d6602b19f67e091a4491f0c851a9dacf79d/src/devices/sound/t6w28.cpp),
the [MAME handheld driver](https://github.com/mamedev/mame/blob/a64a5d6602b19f67e091a4491f0c851a9dacf79d/src/mame/snk/ngp.cpp) and the
[Furnace system documentation](https://github.com/tildearrow/furnace/blob/master/doc/7-systems/t6w28.md).
The original comparison revisions were not recorded.
