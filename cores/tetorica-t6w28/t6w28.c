// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/t6w28.h"
#include <stdlib.h>

struct t6w28 {
    double ticks_per_sample, phase[4];
    uint16_t reg[2][8], shift;
    unsigned latch[2], mute_left, mute_right;
};

// Values of the reference model's 0.2 * 10 ** (-attenuation / 10).
static const double gain[16] = {
    0.2, 0.1588656469448563, 0.12619146889603866, 0.10023744672545445,
    0.07962143411069944, 0.0632455532033676, 0.0502377286301916, 0.0399052462993776,
    0.03169786384922227, 0.025178508235883346, 0.020000000000000004, 0.015886564694485628,
    0.012619146889603867, 0.010023744672545444, 0.007962143411069947, 0
};

void t6w28_reset(t6w28 *chip) {
    if (!chip) return;
    const double ticks = chip->ticks_per_sample;
    const t6w28 initial = {0};
    *chip = initial;
    chip->ticks_per_sample = ticks;
    chip->shift = 0x8000;
    for (unsigned port = 0; port < 2; ++port)
        for (unsigned reg = 1; reg < 8; reg += 2) chip->reg[port][reg] = 15;
}

t6w28 *t6w28_create(uint32_t rate) {
    if (!rate) return NULL;
    t6w28 *chip = malloc(sizeof *chip);
    if (chip) {
        chip->ticks_per_sample = 3072000.0 / (16.0 * rate);
        t6w28_reset(chip);
    }
    return chip;
}

void t6w28_destroy(t6w28 *chip) { free(chip); }

void t6w28_write(t6w28 *chip, unsigned port, uint8_t byte) {
    if (!chip || port > 1) return;
    if (byte & 128) chip->latch[port] = (byte >> 4) & 7;
    unsigned reg = chip->latch[port];
    uint16_t *value = &chip->reg[port][reg];
    if (reg == 6 || (reg & 1)) *value = byte & 15;
    else if (byte & 128) *value = (*value & 1008) | (byte & 15);
    else *value = (*value & 15) | ((byte & 63) << 4);
    if (port == 0 && reg == 6) chip->shift = 0x8000;
}

void t6w28_set_mutes(t6w28 *chip, unsigned voices, unsigned left, unsigned right) {
    if (!chip) return;
    chip->mute_left = voices | left;
    chip->mute_right = voices | right;
}

static double triangle(double phase) { return phase < 0.5 ? phase : 1.0 - phase; }

void t6w28_render(t6w28 *chip, float *left, float *right, uint32_t frames) {
    if (!chip || !left || !right) return;
    const uint16_t *r = chip->reg[0], *l = chip->reg[1];
    const unsigned mode = r[6] & 3;
    const unsigned noise_period = mode == 3 ? 2 * (r[4] ? r[4] : 1) : 32u << mode;
    for (uint32_t i = 0; i < frames; ++i) {
        double a = 0, b = 0;
        for (unsigned ch = 0; ch < 3; ++ch) {
            unsigned reg = 2 * ch;
            double step = chip->ticks_per_sample / (2 * (l[reg] ? l[reg] : 1));
            double from = chip->phase[ch], to = from + step, end = to - (uint32_t)to;
            double wave = (triangle(end) - triangle(from)) / step;
            chip->phase[ch] = end;
            if (!(chip->mute_left & (1u << ch))) a += gain[l[reg+1]] * wave;
            if (!(chip->mute_right & (1u << ch))) b += gain[r[reg+1]] * wave;
        }
        chip->phase[3] += chip->ticks_per_sample / noise_period;
        while (chip->phase[3] >= 1) {
            --chip->phase[3];
            unsigned shift = chip->shift;
            unsigned bit = (r[6] & 4 ? (shift >> 1) ^ (shift >> 2) : shift) & 1;
            chip->shift = (shift >> 1) | (bit << 15);
        }
        double noise = (chip->shift & 1) ? 1 : -1;
        left[i] = (float)(a + ((chip->mute_left & 8) ? 0 : gain[l[7]] * noise));
        right[i] = (float)(b + ((chip->mute_right & 8) ? 0 : gain[r[7]] * noise));
    }
}
