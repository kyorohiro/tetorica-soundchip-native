# Konami K007232

Copy this directory, use CMake add_subdirectory and link tetorica::k007232.
Include <tetorica/k007232.h>. Allocate k007232_size() bytes with malloc,
initialize with k007232_init and attach borrowed ROM with k007232_rom.
Keep it alive until detached or replaced. Reset retains the ROM.

Pass one chip's register offsets and values to k007232_write. Registers 5
and 11 trigger playback. VGM extension 0x1F requests a register read.
Offsets 0x10–0x13 set the two stereo gain pairs and 0x14–0x15 select
128 KiB banks. Board-specific wiring of port 0x0C is up to the host.
Use k007232_render at k007232_rate(), passing mute bits 0 and 1.
Register mode 0 was compared against libvgm. Alternate pitch modes are
experimental. See [NOTICE](NOTICE) and [license](LICENSE).

## Verification

The Native and WASM fixtures exercise read and write triggers, independent
gains, muted advancement, looping and termination. A separate local replay
of 12 archives (182 files, 16 dual-chip) matched the Analyzer JS core and
the libvgm reference in NOTICE across 152,009,078 stereo frames before
resampling. The check used the first pass with no repeats at floor(clock / 128).
No hardware comparison or board-specific port emulation is implied.
