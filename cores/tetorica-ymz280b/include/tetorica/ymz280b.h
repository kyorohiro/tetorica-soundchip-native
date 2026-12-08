// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_YMZ280B_H
#define TETORICA_YMZ280B_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct ymz280b ymz280b;
ymz280b *ymz280b_create(void);
void ymz280b_destroy(ymz280b *chip);
double ymz280b_sample_rate(uint32_t vgm_clock);
void ymz280b_reset(ymz280b *chip);
void ymz280b_write(ymz280b *chip, uint32_t address, uint8_t value);
// Bytes are in VGM ROM-block order. A size change replaces the old ROM.
// A declared size of zero clears memory. Returns 0 on failure.
int ymz280b_load_rom(ymz280b *chip, const uint8_t *bytes, uint32_t count,
                       uint32_t offset, uint32_t declared_size);
int ymz280b_mute(ymz280b *chip, unsigned channel, int muted);
void ymz280b_render(ymz280b *chip, float *left, float *right, uint32_t frames);
#ifdef __cplusplus
}
#endif
#endif
