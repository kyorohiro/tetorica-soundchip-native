# OKI MSM6295

Copy this directory, call CMake `add_subdirectory(tetorica-okim6295)`
and link `tetorica::okim6295`. See the [C API](include/tetorica/okim6295.h),
[credits](NOTICE) and [BSD-3-Clause license](LICENSE).

Allocate with `malloc(okim6295_size())`. Check the return value of
`okim6295_init(chip, vgm_clock, output_hz)`. Use 8000–384000 Hz output.
The low 30 clock bits specify Hz. Bit 31 sets pin 7 high (divide by 132,
otherwise 165). Clear bit 30 and allocate a second instance for dual chips.
Init detaches the ROM. Reset keeps it, restoring the original clock and bank.

Attach a caller-owned image with `okim6295_rom(chip, bytes, size)` (64 MiB
maximum). Keep the buffer alive until replaced or detached with NULL, 0.
For partial VGM ROM blocks, fill gaps in the image with 0xff. Out-of-range
reads return zero. Release the chip with `free`.

Write command bytes to register 0 with `okim6295_write`. For example,
0x81 followed by 0x30 starts sample 1 on idle voices 0 and 1 at full level.
0x08 stops voice 0. The low four status bits indicate busy voices.
The 128 table entries are eight bytes each. Their first two big-endian
24-bit fields contain 18-bit start and inclusive stop offsets. Start must
be less than stop. The decoder consumes the high nibble first.

| VGM register | Effect |
|---|---|
| 8–11 | Little-endian clock bytes, committed on register 11 |
| 12 | Pin 7 |
| 14 | NMK page mode, bit 7 enables split table mapping |
| 15 | Standard 256 KiB bank |
| 16–19 | NMK 64 KiB pages |

The table is read on the second command byte. Voice offsets stay latched
while bank changes affect subsequent nibble fetches. Call `okim6295_render`
with two float buffers, or NULL to skip output. Both receive the same
unclipped mono sum at unity gain. The mute mask silences individual voices
without pausing decoding. `OKI6295_CURSOR` counts consumed nibbles.
The fractional clock phase and last sample persist across render calls.
