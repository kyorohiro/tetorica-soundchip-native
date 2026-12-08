# SDK examples

Build the SDK from the repository root with the [Native build instructions](../bindings/native/README.md#build-from-the-repository-root). The [WAV rendering guide](../docs/build.md#render-sound-chip-wav-examples) lists the example executables and output paths.

- [Game Boy](gameboy_wav.cpp) drives one APU and writes its output to a WAV file.
- [Genesis](genesis_wav.cpp) uses the YM2612 and Sega PSG together.
- [GBA MP2K player](mp2k_player/) is a separately buildable SDL2 example that opens exported scores and voice groups.
