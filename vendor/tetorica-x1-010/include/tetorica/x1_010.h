// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_X1_010_H
#define TETORICA_X1_010_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct x1_010 x1_010;
x1_010 *x1_010_create(void);
void x1_010_destroy(x1_010 *chip);
double x1_010_sample_rate(uint32_t vgm_clock);
void x1_010_reset(x1_010 *chip);
void x1_010_write(x1_010 *chip, uint32_t address, uint8_t value);
// Bytes are in VGM ROM-block order. A size change replaces the old ROM.
// A declared size of zero clears memory. Returns 0 on failure.
int x1_010_load_rom(x1_010 *chip, const uint8_t *bytes, uint32_t count,
                       uint32_t offset, uint32_t declared_size);
int x1_010_mute(x1_010 *chip, unsigned channel, int muted);
void x1_010_render(x1_010 *chip, float *left, float *right, uint32_t frames);
#ifdef __cplusplus
}
#endif
#endif
