// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_MP2K_NOISE_H
#define TETORICA_MP2K_NOISE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mp2k_noise mp2k_noise;
enum mp2k_noise_profile { MP2K_NOISE_KLONOA, MP2K_NOISE_GUILTY_GEAR };
mp2k_noise *mp2k_noise_create(unsigned profile, unsigned sample_rate);
void mp2k_noise_destroy(mp2k_noise *noise);
int mp2k_noise_key_on(mp2k_noise *noise, unsigned play_key, unsigned width,
    unsigned peak, unsigned attack, unsigned decay, unsigned sustain, unsigned release);
void mp2k_noise_key_off(mp2k_noise *noise);
/* One driver update. Returns the count of (GBA I/O offset, value) pairs. */
unsigned mp2k_noise_tick(mp2k_noise *noise, uint8_t writes[12]);
void mp2k_noise_render(mp2k_noise *noise, float *mono, uint32_t frames);
#ifdef __cplusplus
}
#endif
#endif
