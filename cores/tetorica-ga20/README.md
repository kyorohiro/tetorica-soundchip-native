# Irem GA20

Copy this directory, call CMake `add_subdirectory(tetorica-ga20)` and link
`tetorica::ga20`. See the [C API](include/tetorica/ga20.h), [credits](NOTICE)
and [BSD-3-Clause license](LICENSE).

Allocate `malloc(ga20_size())` and check `ga20_init(chip, clock_hz)` with
the chip clock (1–32,000,000 Hz, VGM flags removed). Attach caller-owned
bytes with `ga20_rom(chip, bytes, size)`. Keep them alive until replaced
or detached with `ga20_rom(chip, NULL, 0)`. Free the chip with `free`.

For each channel 0–3, write to channel × 8 + register with `ga20_write`.
Registers 0/1 and 2/3 latch little-endian addresses in 16-byte units on
trigger. Register 4 sets the sample interval to 256 minus the code in
output frames. Register 5 sets gain. Write 2 to register 6 to start or
retrigger and 0 to stop. Zero bytes and missing ROM stop playback.
The second address is exposed for inspection. Its hardware role is unverified.

Render at `ga20_rate(chip)` (clock / 4, including the fractional part).
The mono sum goes to both float outputs. Mask bit 0 mutes channel 0.
Pass two NULL outputs to advance without mixing. Use a separate instance
per chip. Native/WASM agreement does not establish hardware accuracy.
