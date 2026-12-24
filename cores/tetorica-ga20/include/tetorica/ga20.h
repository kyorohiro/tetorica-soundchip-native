// SPDX-License-Identifier: BSD-3-Clause
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct ga20 ga20;
uint32_t ga20_size(void);
// Nonzero on success. Init detaches the ROM. Reset retains it.
int ga20_init(ga20 *chip, uint32_t clock_hz);
void ga20_reset(ga20 *chip);
double ga20_rate(const ga20 *chip);
// Borrow up to 1 MiB. Invalid arguments return zero and leave the ROM intact.
int ga20_rom(ga20 *chip, const uint8_t *bytes, uint32_t size);
void ga20_write(ga20 *chip, unsigned address, uint8_t value);
// Overwrites non-null outputs at clock / 4. Muted channels still advance.
void ga20_render(ga20 *chip, float *left, float *right, unsigned frames, uint32_t mute_mask);
enum ga20_field {
    GA20_ACTIVE, GA20_TRIGGERED, GA20_START, GA20_SECOND, GA20_POSITION,
    GA20_RATE_CODE, GA20_VOLUME, GA20_GAIN, GA20_COUNTER
};
uint32_t ga20_get(const ga20 *chip, unsigned ch, unsigned field);
#ifdef __cplusplus
}
#endif
