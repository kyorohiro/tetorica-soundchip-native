# MP2K sources and measurement references

kyorohiro’s original C11 implementation uses [BSD-3-Clause](LICENSE). The
[JavaScript mixer](https://github.com/kyorohiro/hello_ymfm_wasm/blob/107e593de0f47dd66ce632c0f1d6668feb38702e/tetorica-gba-mp2k-synth/pcm-mixer.mjs) is one software reference.
The key-to-frequency conversion follows the [Tetorica Synth PCM voice model](https://github.com/kyorohiro/hello_ymfm_wasm/blob/24ad1b80c1ac3b8f8d775dca001b47c266ff8efe/tetorica-gba-mp2k-synth/pcm-voice.mjs)
and the [driver update coefficients](https://github.com/kyorohiro/hello_ymfm_wasm/blob/24ad1b80c1ac3b8f8d775dca001b47c266ff8efe/tetorica-gba-mp2k-synth/instrument.mjs).
The [capture harness](https://github.com/kyorohiro/hello_ymfm_wasm/blob/24ad1b80c1ac3b8f8d775dca001b47c266ff8efe/tetorica-gba-mp2k-synth/reference/build.py)
uses [Skyler Saleh's SkyEmu](https://github.com/skylersaleh/SkyEmu/tree/b64903f0fde8104d0796546b96859e9f682311b7)
to observe driver FIFO and register writes using synthetic stimuli. SkyEmu is
a measurement tool. Driver versions and measured behaviors are recorded in the
[SDK comparison notes](https://github.com/kyorohiro/tetorica-soundchip-native/blob/main/docs/application-ports.md).

PSG attack gain and routing use the original Tetorica [track gain model](https://github.com/kyorohiro/hello_ymfm_wasm/blob/e1478692e0e4fcbbf54033d1dd7fee4dc9e77fdc/tetorica-gba-mp2k-synth/pcm-gain.mjs)
and [PSG voice model](https://github.com/kyorohiro/hello_ymfm_wasm/blob/24ad1b80c1ac3b8f8d775dca001b47c266ff8efe/tetorica-gba-mp2k-synth/instrument.mjs).

PSG bend uses Tetorica's [measured Square divider endpoints](https://github.com/kyorohiro/hello_ymfm_wasm/blob/24ad1b80c1ac3b8f8d775dca001b47c266ff8efe/tetorica-gba-mp2k-synth/pcm-square.mjs)
and [Noise register mapping](https://github.com/kyorohiro/hello_ymfm_wasm/blob/24ad1b80c1ac3b8f8d775dca001b47c266ff8efe/tetorica-gba-mp2k-synth/pcm-noise.mjs).
