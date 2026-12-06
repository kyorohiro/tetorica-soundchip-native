// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_T6W28_H
#define TETORICA_T6W28_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct t6w28 t6w28;
// Fixed 3.072 MHz clock. A zero output rate or allocation failure returns NULL.
t6w28 *t6w28_create(uint32_t output_rate);
void t6w28_destroy(t6w28 *chip);
// Power-on silent state; retains the output rate, clears audition masks.
void t6w28_reset(t6w28 *chip);
// Port 0 is the right bank, port 1 the left. Other ports are ignored.
void t6w28_write(t6w28 *chip, unsigned port, uint8_t byte);
// Host controls: bits 0..2 = tones, bit 3 = noise. Muting keeps phase running.
void t6w28_set_mutes(t6w28 *chip, unsigned voices, unsigned left, unsigned right);
void t6w28_render(t6w28 *chip, float *left, float *right, uint32_t frames);
#ifdef __cplusplus
}
#endif
#endif
