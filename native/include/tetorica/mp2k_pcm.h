// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_MP2K_PCM_H
#define TETORICA_MP2K_PCM_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Dry PCM stage. Each frame contains one signed sample per voice (0..12).
// Gains are resolved byte coefficients, constant for this block. In the AKLE
// reference FIFO A is right, FIFO B is left. Buffers must not overlap.
// Zero voices writes silence. Returns 0 on invalid input before writing.
int mp2k_pcm_mix(const int8_t *samples, const uint8_t *gain_a,
                 const uint8_t *gain_b, unsigned voices, uint32_t frames,
                 int8_t *fifo_a, int8_t *fifo_b);
#ifdef __cplusplus
}
#endif
#endif
