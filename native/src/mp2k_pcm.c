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

enum envelope_stage { ATTACK, DECAY, SUSTAIN, RELEASE, IDLE };

struct mp2k_pcm_channel {
    mp2k_pcm_reader *reader;
    uint32_t update_frames, remaining;
    uint8_t attack, decay, sustain, release, level;
    unsigned volume, pan, velocity, drum_pan, master, gain_a, gain_b;
    enum envelope_stage stage;
};

mp2k_pcm_channel *mp2k_pcm_channel_create(mp2k_pcm_reader *reader,
    uint32_t update_frames, uint8_t attack, uint8_t decay,
    uint8_t sustain, uint8_t release) {
    if (!reader || !update_frames) return NULL;
    mp2k_pcm_channel *channel = calloc(1,sizeof(*channel));
    if (!channel) return NULL;
    channel->reader = reader;
    channel->update_frames = update_frames;
    channel->attack = attack;
    channel->decay = decay;
    channel->sustain = sustain;
    channel->release = release;
    channel->stage = ATTACK;
    mp2k_pcm_channel_controls(channel,127,64,127,64,15);
    return channel;
}

void mp2k_pcm_channel_destroy(mp2k_pcm_channel *channel) { free(channel); }

int mp2k_pcm_channel_controls(mp2k_pcm_channel *c, unsigned volume,
    unsigned pan, unsigned velocity, unsigned drum_pan, unsigned master) {
    if (!c || volume>127 || pan>127 || velocity>127 || drum_pan>127 || master>15) return 0;
    c->volume = volume;
    c->pan = pan;
    c->velocity = velocity;
    c->drum_pan = drum_pan;
    c->master = master;
    return 1;
}

void mp2k_pcm_channel_key_off(mp2k_pcm_channel *c) {
    if (c->stage != IDLE) c->stage = RELEASE;
}

static void advance_channel(mp2k_pcm_channel *c) {
    unsigned level = c->level;
    switch (c->stage) {
        case ATTACK:
            level += c->attack;
            if (level >= 255) { level = 255; c->stage = DECAY; }
            break;
        case DECAY:
            level = (level*c->decay) >> 8;
            if (level <= c->sustain) {
                level = c->sustain;
                c->stage = level ? SUSTAIN : IDLE;
            }
            break;
        case RELEASE:
            level = (level*c->release) >> 8;
            if (!level) c->stage = IDLE;
            break;
        case SUSTAIN:
        case IDLE:
            break;
    }
    c->level = (uint8_t)level;
    unsigned right = (c->volume*(2*c->pan)) >> 7;
    unsigned left = (c->volume*(255-2*c->pan)) >> 7;
    right = ((right*c->velocity*(2*c->drum_pan)) >> 14) & 255;
    left = ((left*c->velocity*(255-2*c->drum_pan)) >> 14) & 255;
    unsigned scaled = (level*(c->master+1)) >> 4;
    c->gain_a = (right*scaled) >> 8;
    c->gain_b = (left*scaled) >> 8;
    c->remaining = c->update_frames;
}

int mp2k_pcm_channel_render(mp2k_pcm_channel *const *channels, unsigned voices,
    uint32_t frames, int8_t *fifo_a, int8_t *fifo_b) {
    if (voices > 12) return 0;
    if (!frames) return 1;
    if (!fifo_a || !fifo_b || (voices && !channels)) return 0;
    for (unsigned ch = 0; ch < voices; ch++) if (!channels[ch]) return 0;
    for (uint32_t i = 0; i < frames; i++) {
        int a = 0, b = 0;
        for (unsigned ch = 0; ch < voices; ch++) {
            mp2k_pcm_channel *c = channels[ch];
            if (!c->remaining) advance_channel(c);
            int sample = next_sample(c->reader);
            a += contribution(sample,c->gain_a);
            b += contribution(sample,c->gain_b);
            c->remaining--;
        }
        fifo_a[i] = fifo_byte(a);
        fifo_b[i] = fifo_byte(b);
    }
    return 1;
}
