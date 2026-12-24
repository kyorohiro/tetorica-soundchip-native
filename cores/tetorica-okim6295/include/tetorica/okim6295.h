// SPDX-License-Identifier: BSD-3-Clause
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct okim6295 okim6295;
uint32_t okim6295_size(void);
// Bit 31 selects pin 7 high. Bit 30 (dual) is invalid for one instance.
// Init, rom and write return 1 on success and 0 on invalid input.
int okim6295_init(okim6295 *chip, uint32_t vgm_clock, uint32_t output_hz);
void okim6295_reset(okim6295 *chip); // Retains ROM and restores initial clock.
int okim6295_rom(okim6295 *chip, const uint8_t *bytes, uint32_t size); // Borrowed
uint32_t okim6295_rom_offset(const okim6295 *chip, uint32_t address);
int okim6295_write(okim6295 *chip, unsigned reg, uint8_t data);
uint8_t okim6295_status(const okim6295 *chip);
// Overwrite non-null outputs. Bit i mutes voice i without stopping its decoder.
void okim6295_render(okim6295 *chip, float *left, float *right, unsigned frames, uint32_t mute_mask);
enum okim6295_field {
    OKI6295_ACTIVE, OKI6295_SAMPLE, OKI6295_ATTENUATION, OKI6295_START,
    OKI6295_STOP, OKI6295_CURSOR, OKI6295_SIGNAL, OKI6295_STEP
};
int32_t okim6295_get(const okim6295 *chip, unsigned voice, unsigned field);
#ifdef __cplusplus
}
#endif
