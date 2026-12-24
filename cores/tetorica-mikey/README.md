# Atari Lynx Mikey audio

Copy this directory, call CMake `add_subdirectory(tetorica-mikey)` and link
`tetorica::mikey`. See the [C API](include/tetorica/mikey.h),
[references and credits](NOTICE) and [BSD-3-Clause license](LICENSE).

Allocate with `malloc(mikey_size())` and check `mikey_init(chip, 16000000)`
for a 16 MHz input clock. Clear any VGM chip flags before calling init.
Each instance renders four signed voices. Supply the low seven address
bits to `mikey_write`. Audio channels start at 0x20 with eight registers
per channel. Attenuation is at 0x40–43, MPAN at 0x44 and MSTEREO at 0x50.
Read channel state with `mikey_get` using zero-based indices.

Render two float buffers at `mikey_rate(chip)` (clock / 16). Bit 0 of
the mute mask silences channel 0 while counters and links keep running.
NULL outputs advance time. Reset preserves the clock. Release with `free`.

The model includes odd timers 1, 3, 5 and 7 as audio clock sources,
12-bit shift registers, saturation and Lynx II stereo controls. It omits
interrupts, CPU bus timing, analog filtering and non-audio peripherals.
Sub-tick register races and physical hardware fidelity remain unverified.
