// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_K053260_H
#define TETORICA_K053260_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct k053260 k053260;
k053260 *k053260_create(void);
void k053260_destroy(k053260 *chip);
double k053260_sample_rate(uint32_t vgm_clock);
void k053260_reset(k053260 *chip);
void k053260_write(k053260 *chip, uint32_t address, uint8_t value);
// Bytes are in VGM ROM-block order. A size change replaces the old ROM.
// A declared size of zero clears memory. Returns 0 on failure.
int k053260_load_rom(k053260 *chip, const uint8_t *bytes, uint32_t count,
                       uint32_t offset, uint32_t declared_size);
int k053260_mute(k053260 *chip, unsigned channel, int muted);
void k053260_render(k053260 *chip, float *left, float *right, uint32_t frames);
#ifdef __cplusplus
}
#endif
#endif
