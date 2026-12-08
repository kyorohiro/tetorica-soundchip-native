# SDK bindings

Choose [Native](native/) to link a CMake target and include its C or C++ header. Choose [WebAssembly](wasm/) to build a module callable from JavaScript. Both use the [device implementations](../cores/).

For example, the [Game Boy host](../examples/gameboy_wav.cpp) uses the Native SDK, and the [Game Boy WASM adapter](wasm/gameboy_apu_wasm.cpp) exposes the same [DMG APU](../cores/mame-gameboy/).
