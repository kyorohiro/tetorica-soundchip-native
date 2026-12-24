// SPDX-License-Identifier: BSD-3-Clause
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct k007232 k007232;
uint32_t k007232_size(void);
// Nonzero on success. Init detaches the ROM. Reset retains it.
int k007232_init(k007232 *chip, uint32_t clock_hz);
void k007232_reset(k007232 *chip);
double k007232_rate(const k007232 *chip);
// Borrow up to 32 MiB. Invalid arguments return zero and leave the ROM intact.
int k007232_rom(k007232 *chip, const uint8_t *bytes, uint32_t size);
void k007232_write(k007232 *chip, unsigned address, uint8_t value);
// Overwrites non-null outputs at floor(clock / 128). Muted channels still advance.
void k007232_render(k007232 *chip, float *left, float *right, unsigned frames, uint32_t mute_mask);
enum k007232_field {
    K007232_ACTIVE, K007232_TRIGGERED, K007232_START, K007232_BANK, K007232_POSITION,
    K007232_RATE_CODE, K007232_LEFT, K007232_RIGHT, K007232_COUNTER, K007232_LOOP
};
uint32_t k007232_get(const k007232 *chip, unsigned ch, unsigned field);
#ifdef __cplusplus
}
#endif
