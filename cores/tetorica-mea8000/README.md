# MEA8000 speech core

The C11 renderer `mea8000.c` ports kyorohiro's Tetorica MEA8000 Synth model.
Its direct sources are [voice.js](https://github.com/kyorohiro/hello_ymfm_wasm/blob/6d8dcd5ca60cf579ab56b0756646b7ed0b3cfea8/docs/synth-mea8000/voice.js) (excitation, filters and frame transitions)
and [frames.js](https://github.com/kyorohiro/hello_ymfm_wasm/blob/6d8dcd5ca60cf579ab56b0756646b7ed0b3cfea8/docs/synth-mea8000/frames.js) (frame decoding and quantization). The C port and the JavaScript
model use the [BSD-3-Clause license](LICENSE).

## Hardware and comparison references

- Philips, *1986 IC01 Radio, Audio and Associated Systems*, MEA8000 entry.
  The speech code input buffer and frame tables specify the four-byte input
  format. [Philips data book, PDF page 44 onward](https://bitsavers.trailing-edge.com/components/philips/_dataBooks/1986_IC01_Philips_Radio_Audio_and_Associated_Systems.pdf#page=44)
- Antoine Miné wrote MAME's MEA8000 emulator (2006, BSD-3-Clause).
  The Synth cites it for comparison of field decoding. The historical MAME
  revision consulted is unrecorded. [MAME source for comparison](https://github.com/mamedev/mame/blob/a64a5d6602b19f67e091a4491f0c851a9dacf79d/src/devices/sound/mea8000.cpp)

The Native and WASM parity tests compare output to the Tetorica JavaScript
model. The filter response and noise have not been calibrated against hardware.
[Original Synth notes](https://github.com/kyorohiro/hello_ymfm_wasm/blob/6d8dcd5ca60cf579ab56b0756646b7ed0b3cfea8/docs/synth-mea8000/README.md)
