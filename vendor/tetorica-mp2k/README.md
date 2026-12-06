# Tetorica MP2K

Copy this entire directory, including LICENSE. From the copy, run
`cmake -S . -B build` and `cmake --build build`. In an existing CMake project
use `add_subdirectory` and link `tetorica::mp2k_pcm`. The C11 implementation
has no external runtime dependencies. Public headers are under include/tetorica.

MP2K is a software instrument. The PCM API covers sample reading, mixing,
per-note envelopes, physical slot selection and shared reverb. The square API
models the driver's Square 1/2 note and envelope updates and renders a mono
audition signal. Tick each instance once per driver update, including rests.
Use its address/value pairs to drive a separate APU, or render the voice at
the host sample rate. Call key_on before the tick that starts the note.
The caller supplies the resolved PSG peak level (0–15). For a descending sweep,
call `mp2k_square_set_sweep(square1, 0x1b)` before key-on. During a held note,
`mp2k_square_set_period` queues a resolved 11-bit pitch edit at the next tick.
Read `mp2k_square_period` and `mp2k_square_output_level` after rendering to
inspect the current hardware sweep and overflow mute state.

Original BSD-3-Clause Tetorica implementation. The parity measurements use
synthetic stimuli on the AKLE driver in SkyEmu. Game and SDK assets are not
required to build or use this directory.
