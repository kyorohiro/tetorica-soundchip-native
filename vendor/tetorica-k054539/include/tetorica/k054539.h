// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_K054539_H
#define TETORICA_K054539_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct k054539 k054539;
// Flags: bit 0 swaps stereo, bit 1 disables the reverb return, bit 2 latches key-on addresses.
k054539 *k054539_create(unsigned flags);
void k054539_destroy(k054539 *chip);
double k054539_sample_rate(uint32_t vgm_clock);
void k054539_reset(k054539 *chip);
void k054539_write(k054539 *chip, uint32_t address, uint8_t value);
// Bytes are in VGM ROM-block order. A size change replaces the old ROM.
// A declared size of zero clears memory. Returns 0 on failure.
int k054539_load_rom(k054539 *chip, const uint8_t *bytes, uint32_t count,
                       uint32_t offset, uint32_t declared_size);
int k054539_mute(k054539 *chip, unsigned channel, int muted);
void k054539_render(k054539 *chip, float *left, float *right, uint32_t frames);
#ifdef __cplusplus
}
#endif
#endif
