# MP2K bundle player

Open a folder extracted from the GBA MP2K Synth's **Export → Native score + voices…** ZIP. BGM starts immediately. With a two-player ZIP, press **Enter** in the player window to trigger the effect or restart it mid-note. Press **Esc** or close the window to quit. A finite BGM plays once. A BGM with loop metadata plays its intro once and repeats the marked section until exit. Triggering an effect leaves its loop phase intact. The window stays open so the effect can still be triggered.

To use this example in an empty directory, copy these two folders from the SDK with the layout shown. Keep the core’s headers, license and source files together.

```text
cores/tetorica-mp2k/
examples/mp2k_player/
```

Run the commands below from their common root. Install CMake, C and C++17 compilers, pkg-config, and the SDL2 and JsonCpp development packages. SDL2 and JsonCpp are linked by the example only.

```sh
cmake -S examples/mp2k_player -B build/mp2k-player
cmake --build build/mp2k-player
build/mp2k-player/mp2k-player "/path/to/extracted-song"
```

Select the directory containing either `voice-group.json` (single song) or `players.json` (BGM and effect). Both slots use the same MP2K instance with 12 physical PCM voices and four PSG voices. Retrigger rewinds the effect sequence, resets its track controls and cuts its owned voices, including release tails. Shared reverb history, master settings, and the other slot's sequencer and voices continue. Normal priority rules still apply when voices compete.

The preview sends stereo float audio to SDL at 48 kHz. FIFO B is left and A is right. Each driver update's FIFO samples are held across the corresponding output interval. PSG stems are added according to their routing bits. This host mix is for listening. To compare the driver's signed 8-bit output directly, use the offline mode below. Each update writes FIFO A followed by FIFO B, both of length `updateFrames`.

```sh
build/mp2k-player/mp2k-player "/path/to/extracted-song" --fifo 40 5 9 > replay.ab
```

This captures 40 updates and triggers the effect at zero-based updates 5 and 9. A single-song bundle uses the same command without trigger positions.

The player reads the shared `reverbDepth` (0–127) from the root manifest before the first update. For a single song this is `voice-group.json`; for two players it is `players.json`. Older exports without this field start at depth 0. Triggering the effect preserves the shared reverb history.

The root manifest sets the shared PCM voice count with `pcmVoices` (1–12). Older bundles omit this field and retain 12 voices. Both players allocate from the same pool.

The root manifest also stores the MP2K driver's 4-bit PCM master as `pcmMaster`. The player applies it before playback and defaults to 15 when the field is absent. The driver scales the PCM envelope by `(pcmMaster + 1) / 16` with integer truncation, so 0 selects the lowest gain.

For offline PSG comparison, use `mp2k-player FOLDER --psg UPDATES [TRIGGER_UPDATE ...]`. Each update on stdout contains the routing byte followed by the unmixed Square 1, Square 2, Wave and Noise buffers in that order (native-endian 32-bit floats). At 48 kHz the cumulative sample count per voice after update count N is floor(N × 48000 × 280896 / 16777216). Bit ch enables the right output and bit (4 + ch) the left, for zero-based ch.

Use `mp2k-player FOLDER --stereo UPDATES [TRIGGER_UPDATE ...]` to capture the same interleaved 48 kHz left/right float32 samples queued to SDL, including the final clamp. The player carries fractional clock timing between updates. Until the first FIFO read of a new update, device output holds the previous PCM values and continues rendering the previous PSG state. The separate `--psg` diagnostic remains aligned to driver ticks.
