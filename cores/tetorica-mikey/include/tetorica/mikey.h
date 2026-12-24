// SPDX-License-Identifier: BSD-3-Clause
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mikey mikey;
uint32_t mikey_size(void);
int mikey_init(mikey *chip, uint32_t clock_hz);
void mikey_reset(mikey *chip);
double mikey_rate(const mikey *chip);
void mikey_write(mikey *chip, unsigned reg, uint8_t value);
// One frame per clock / 16 tick. Null buffers discard output.
void mikey_render(mikey *chip, float *left, float *right, unsigned frames, uint32_t mute_mask);
enum mikey_field {
    MIKEY_VOLUME, MIKEY_OUTPUT, MIKEY_SHIFT, MIKEY_COUNT, MIKEY_BACKUP,
    MIKEY_CONTROL, MIKEY_FEEDBACK, MIKEY_DONE, MIKEY_LEFT, MIKEY_RIGHT
};
int32_t mikey_get(const mikey *chip, unsigned channel, unsigned field);
#ifdef __cplusplus
}
#endif
