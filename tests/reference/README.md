# Reference models and expected output

The tests compare SDK output with the models and recorded data in this directory. For MP2K, the binary files hold FIFO A/B captures and the JSON files describe test conditions. Applications can embed the core without these files.

Follow the source record for the original files, authors and the role of each comparison. For MP2K the capture harness and emulator revision identify how the reference data was measured.

| Local fixture | Comparison | Source record |
|---|---|---|
| [javascript/](javascript/) | MSM5205 and OKIM6295 | [Origin and credits](javascript/README.md) |
| [t6w28/](t6w28/) | Stereo PSG | [Origin and credits](../../cores/tetorica-t6w28/README.md) |
| [mea8000/](mea8000/) | Speech frames and voice | [Origin and credits](../../cores/tetorica-mea8000/README.md) |
| [namco_pcm/](namco_pcm/) | C140 and C219 | [Origin and credits](../../cores/tetorica-namco-pcm/README.md) |
| [k053260/](k053260/) | Konami PCM | [Origin and credits](../../cores/tetorica-k053260/README.md) |
| [k054539/](k054539/) | Konami PCM and reverb | [Origin and credits](../../cores/tetorica-k054539/README.md) |
| [ymz280b/](ymz280b/) | Yamaha PCM | [Origin and credits](../../cores/tetorica-ymz280b/README.md) |
| [x1_010/](x1_010/) | Seta PCM and wavetable | [Origin and credits](../../cores/tetorica-x1-010/README.md) |
| [mp2k_pcm/](mp2k_pcm/) | JavaScript mixer and synthetic driver captures | [Origin and credits](../../cores/tetorica-mp2k/UPSTREAM.md) |
