# Native C and C++ integration

Find the [device implementation and its license](../README.md#systems-and-sound-cores), then choose its [CMake target and public header](api.md). This directory connects those cores to the Native SDK.

For example, a Game Boy application links `tetorica::gameboy`. See the [APU implementation](../vendor/mame-gameboy/), [Native API](api.md#embed-game-boy-dmg-audio) and [WAV example](examples/gameboy_wav.cpp).

## Build from the repository root

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release
ctest --test-dir build/native -C Release --output-on-failure
```

## Source layout

| Directory | Contents |
|---|---|
| [include/tetorica/](include/tetorica/) | Headers to include from application code |
| [examples/](examples/) | Runnable hosts and WAV rendering examples |
| [src/](src/) | SDK provider translation units and compatibility paths |
| [reference/](reference/) | Imported Native adapters, overrides and source records |
| [tests/](tests/) | Native fixtures |

[Per-device API reference](api.md) · [Build options and examples](../docs/build.md) · [Standalone components](../vendor/README.md#standalone-components)
