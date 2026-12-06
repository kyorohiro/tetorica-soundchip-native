// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_pcm.h"
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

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

struct mp2k_pcm_reader {
    const int8_t *wave;
    uint32_t loop_start, end, step, position, phase;
};

mp2k_pcm_reader *mp2k_pcm_reader_create(const int8_t *wave, uint32_t size,
    uint32_t loop_start, uint32_t end, uint32_t step) {
    if (!wave || !end || end >= size) return NULL;
    if (loop_start == MP2K_PCM_ONESHOT ? end != size-1 : loop_start >= end) return NULL;
    mp2k_pcm_reader *reader = malloc(sizeof(*reader));
    if (reader) *reader = (mp2k_pcm_reader){wave, loop_start, end, step, 0, 0};
    return reader;
}

void mp2k_pcm_reader_destroy(mp2k_pcm_reader *reader) { free(reader); }

void mp2k_pcm_reader_set_step(mp2k_pcm_reader *reader, uint32_t step) {
    reader->step = step;
}

static int next_sample(mp2k_pcm_reader *r) {
    if (r->position >= r->end) return 0;
    int first = r->wave[r->position];
    int delta = r->wave[r->position+1] - first;
    // Interpret the upper nine bits of the wrapping product as a signed value.
    uint32_t upper = ((uint32_t)delta * r->phase) >> 23;
    int sample = first + (int)upper - (upper >= 256 ? 512 : 0);
    uint32_t advanced = r->phase + r->step;
    uint32_t jump = advanced >> 23;
    r->phase = advanced & UINT32_C(0xc07fffff);
    uint32_t remaining = r->end - r->position;
    if (jump < remaining) r->position += jump;
    else if (r->loop_start == MP2K_PCM_ONESHOT) r->position = r->end;
    else r->position = r->loop_start + (jump-remaining) % (r->end-r->loop_start);
    return sample;
}

int mp2k_pcm_render(mp2k_pcm_reader *const *readers, const uint8_t *gain_a,
    const uint8_t *gain_b, unsigned voices, uint32_t frames,
    int8_t *fifo_a, int8_t *fifo_b) {
    if (voices > 12) return 0;
    if (!frames) return 1;
    if (!fifo_a || !fifo_b || (voices && (!readers || !gain_a || !gain_b))) return 0;
    for (unsigned ch = 0; ch < voices; ch++) if (!readers[ch]) return 0;
    for (uint32_t i = 0; i < frames; i++) {
        int a = 0, b = 0;
        for (unsigned ch = 0; ch < voices; ch++) {
            int sample = next_sample(readers[ch]);
            a += contribution(sample, gain_a[ch]);
            b += contribution(sample, gain_b[ch]);
        }
        fifo_a[i] = fifo_byte(a);
        fifo_b[i] = fifo_byte(b);
    }
    return 1;
}
