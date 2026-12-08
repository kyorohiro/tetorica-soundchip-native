// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_MP2K_WAVE_H
#define TETORICA_MP2K_WAVE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mp2k_wave mp2k_wave;
enum mp2k_wave_profile { MP2K_WAVE_KLONOA, MP2K_WAVE_GUILTY_GEAR };
mp2k_wave *mp2k_wave_create(unsigned profile, unsigned sample_rate);
void mp2k_wave_destroy(mp2k_wave *wave);
// Copies 16 packed bytes (high nibble first). Identity represents a Wave RAM
// source address. Keep a stable identity for repeated use of the same program.
// A changed selection takes effect on a subsequent key-on.
int mp2k_wave_select(mp2k_wave *wave, uint32_t identity, const uint8_t packed[16]);
int mp2k_wave_key_on(mp2k_wave *wave, unsigned key, unsigned peak,
    unsigned attack, unsigned decay, unsigned sustain, unsigned release);
void mp2k_wave_key_off(mp2k_wave *wave);
// Once per driver update. Returns count of address/value pairs in writes.
// Register addresses are byte offsets from 0x04000000.
unsigned mp2k_wave_tick(mp2k_wave *wave, uint8_t writes[48]);
unsigned mp2k_wave_level(const mp2k_wave *wave);
void mp2k_wave_render(mp2k_wave *wave, float *mono, uint32_t frames);
#ifdef __cplusplus
}
#endif
#endif
