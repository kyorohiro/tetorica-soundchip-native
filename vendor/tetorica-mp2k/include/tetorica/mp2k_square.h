// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_MP2K_SQUARE_H
#define TETORICA_MP2K_SQUARE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mp2k_square mp2k_square;
// One physical square channel. Keep ticking even during rests.
mp2k_square *mp2k_square_create(unsigned channel, unsigned sample_rate);
void mp2k_square_destroy(mp2k_square *s);
// Queue a note for the next driver update. peak is the resolved PSG volume.
// Attack, decay and release use 0..7. Sustain and peak use 0..15.
int mp2k_square_key_on(mp2k_square *s, unsigned key, unsigned duty, unsigned peak,
    unsigned attack, unsigned decay, unsigned sustain, unsigned release);
// Set the raw Square 1 instrument sweep byte for subsequent key-ons. MP2K
// writes bytes 0x10..0x7f verbatim and substitutes 0x08 for all others.
int mp2k_square_set_sweep(mp2k_square *s, unsigned raw);
// Queue a resolved 11-bit pitch write for the next tick, without retriggering
// a held note. Can also override the initial pitch after queuing key_on.
int mp2k_square_set_period(mp2k_square *s, unsigned period);
// Current oscillator divider register and audible envelope level after rendering.
unsigned mp2k_square_period(const mp2k_square *s);
unsigned mp2k_square_output_level(const mp2k_square *s);
void mp2k_square_key_off(mp2k_square *s);
// Once per driver update. Writes up to six address/value pairs to the caller's
// 12-byte buffer. Addresses are offsets from 0x04000060. Returns pair count.
unsigned mp2k_square_tick(mp2k_square *s, uint8_t writes[12]);
// Render one mono channel at the constructor rate. No device or host clock needed.
void mp2k_square_render(mp2k_square *s, float *samples, uint32_t count);
#ifdef __cplusplus
}
#endif
#endif
