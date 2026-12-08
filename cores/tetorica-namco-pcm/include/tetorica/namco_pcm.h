// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_NAMCO_PCM_H
#define TETORICA_NAMCO_PCM_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct namco_pcm namco_pcm;
enum namco_pcm_model { NAMCO_C140_SYSTEM2, NAMCO_C140_SYSTEM21, NAMCO_C219 };
namco_pcm *namco_pcm_create(enum namco_pcm_model model);
void namco_pcm_destroy(namco_pcm *chip);
double namco_pcm_sample_rate(const namco_pcm *chip, uint32_t vgm_clock);
void namco_pcm_reset(namco_pcm *chip);
void namco_pcm_write(namco_pcm *chip, uint32_t address, uint8_t value);
// Bytes are in VGM ROM-block order. A size change replaces the old ROM.
// A declared size of zero clears memory. Returns 0 on failure.
int namco_pcm_load_rom(namco_pcm *chip, const uint8_t *bytes, uint32_t count,
                       uint32_t offset, uint32_t declared_size);
int namco_pcm_mute(namco_pcm *chip, unsigned channel, int muted);
void namco_pcm_render(namco_pcm *chip, float *left, float *right, uint32_t frames);
#ifdef __cplusplus
}
#endif
#endif
