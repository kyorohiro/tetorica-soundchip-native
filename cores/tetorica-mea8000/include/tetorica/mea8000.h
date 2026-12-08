// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_MEA8000_H
#define TETORICA_MEA8000_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mea8000 mea8000;
mea8000 *mea8000_create(void);
void mea8000_destroy(mea8000 *voice);
// Copies count consecutive four-byte speech frames. Returns 0 on failure,
// leaving the current sequence intact. Live edits take effect at a frame boundary.
int mea8000_set_frames(mea8000 *voice, const uint8_t *bytes, uint32_t count);
void mea8000_start(mea8000 *voice, uint8_t pitch_byte);
void mea8000_stop(mea8000 *voice);
// Reproducible noise for comparisons. Zero selects the default seed (1).
void mea8000_seed_noise(mea8000 *voice, uint32_t seed);
// Mono float PCM at the instrument rate of 8000 Hz. No allocation in render.
void mea8000_render(mea8000 *voice, float *out, uint32_t samples);
#ifdef __cplusplus
}
#endif
#endif
