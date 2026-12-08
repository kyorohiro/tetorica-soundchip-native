# WebAssembly adapters

Find a chip, its implementation and its license in the [sound core index](../../README.md#systems-and-sound-cores). This directory supplies entry points for WebAssembly consumers. For example, [the 32X adapter](pwm32x_wasm.cpp) exposes FIFO writes and audio rendering from the [same core used by Native](../../cores/mame-32x-pwm/pwm32x_core.h).

Use the [build instructions](../../docs/build.md#build-webassembly) and the [recipe links in the system table](../../README.md#systems-and-sound-cores) to produce the JavaScript loader and WASM module. The [catalog](../../catalog/source_inventory.json) records source inputs and license files for each recipe.
