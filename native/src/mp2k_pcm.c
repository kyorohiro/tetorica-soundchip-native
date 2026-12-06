// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_pcm.h"
#include <stdint.h>
#include <stddef.h>

static int contribution(int sample, unsigned gain) {
    int product = sample * (int)gain;
    return product >= 0 ? product / 256 : -((255 - product) / 256);
}

static int8_t fifo_byte(int total) {
    unsigned low = (unsigned)total & 255u;
    return (int8_t)((int)low - (low >= 128 ? 256 : 0));
}

int mp2k_pcm_mix(const int8_t *samples, const uint8_t *gain_a,
                 const uint8_t *gain_b, unsigned voices, uint32_t frames,
                 int8_t *fifo_a, int8_t *fifo_b) {
    if (voices > 12 || (voices && frames > SIZE_MAX / voices)) return 0;
    if (frames && (!fifo_a || !fifo_b || (voices && (!samples || !gain_a || !gain_b)))) return 0;
    for (uint32_t i = 0; i < frames; i++) {
        int a = 0, b = 0;
        for (unsigned ch = 0; ch < voices; ch++) {
            int sample = *samples++;
            a += contribution(sample, gain_a[ch]);
            b += contribution(sample, gain_b[ch]);
        }
        fifo_a[i] = fifo_byte(a);
        fifo_b[i] = fifo_byte(b);
    }
    return 1;
}
