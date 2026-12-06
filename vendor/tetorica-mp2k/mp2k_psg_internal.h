// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_MP2K_PSG_INTERNAL_H
#define TETORICA_MP2K_PSG_INTERNAL_H
#include <stdint.h>
struct mp2k_square;
int mp2k_square_idle(const struct mp2k_square *voice);
struct mp2k_wave;
int mp2k_wave_idle(const struct mp2k_wave *voice);
struct mp2k_noise;
int mp2k_noise_idle(const struct mp2k_noise *voice);

enum stage { IDLE, ATTACK, DECAY, SUSTAIN, RELEASE };
struct psg_envelope {
    enum stage stage;
    unsigned peak, attack, decay, sustain, release, level, remaining;
};
static inline unsigned key_period(unsigned key) {
    static const unsigned divisors[] = {2004,1891,1785,1685,1591,1501,1417,1337,1262,1192,1125,1062};
    if (key < 2) return 2016;
    if (key < 5) return 1922;
    if (key < 12 || key == 89 || key >= 94) return 44;
    if (key >= 24 && key < 28) return 0;
    unsigned steps = key < 24 ? key-12 : key < 36 ? key-16 : key-36;
    unsigned divisor = 1u << (steps/12);
    return 2048 - (divisors[steps%12] + divisor-1)/divisor;
}

static inline unsigned sustain_level(const struct psg_envelope *s) { return (s->peak*s->sustain+15)/16; }
static inline void enter_sustain(struct psg_envelope *s) {
    s->stage=s->sustain ? SUSTAIN : IDLE;
    s->level=sustain_level(s); s->remaining=0;
}
static inline void enter_decay(struct psg_envelope *s) {
    s->stage=DECAY; s->level=s->peak; s->remaining=s->decay;
    if (!s->decay) enter_sustain(s);
}
static inline unsigned advance_level(struct psg_envelope *s) {
    if (!s->remaining || --s->remaining) return 0;
    if (s->stage==ATTACK) {
        s->remaining=s->attack;
        if (++s->level < s->peak) return 0;
        enter_decay(s);
    } else if (s->stage==DECAY) {
        s->remaining=s->decay;
        if (s->level > sustain_level(s)+1) { --s->level; return 0; }
        enter_sustain(s);
    } else {
        s->remaining=s->release;
        if (--s->level) return 0;
        s->stage=IDLE; s->remaining=0;
    }
    return 1;
}

static inline void emit(uint8_t *buffer, unsigned *n, unsigned addr, unsigned byte) {
    buffer[2*(*n)] = (uint8_t)addr;
    buffer[2*(*n)+1] = (uint8_t)byte;
    ++*n;
}

#endif
