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

struct mp2k_pcm_channel {
    mp2k_pcm_reader *reader;
    uint32_t update_frames, remaining;
    uint8_t attack, decay, sustain, release, level;
    int pan_offset,volume_offset;
    unsigned volume, pan, velocity, drum_pan, master, gain_a, gain_b;
    uint8_t echo_level, echo_remaining, key_released;
    enum mp2k_pcm_stage stage;
};

mp2k_pcm_channel *mp2k_pcm_channel_create(mp2k_pcm_reader *reader,
    uint32_t update_frames, uint8_t attack, uint8_t decay,
    uint8_t sustain, uint8_t release) {
    return mp2k_pcm_channel_create_with_echo(reader,update_frames,attack,decay,
                                              sustain,release,0,0);
}

mp2k_pcm_channel *mp2k_pcm_channel_create_with_echo(mp2k_pcm_reader *reader,
    uint32_t update_frames, uint8_t attack, uint8_t decay, uint8_t sustain,
    uint8_t release, uint8_t echo_level, uint8_t echo_updates) {
    if (!reader || !update_frames) return NULL;
    mp2k_pcm_channel *channel = calloc(1,sizeof(*channel));
    if (!channel) return NULL;
    channel->reader = reader;
    channel->update_frames = update_frames;
    channel->attack = attack;
    channel->decay = decay;
    channel->sustain = sustain;
    channel->release = release;
    channel->echo_level = echo_level;
    channel->echo_remaining = echo_updates;
    channel->stage = MP2K_PCM_ATTACK;
    mp2k_pcm_channel_controls(channel,127,64,127,64,15);
    return channel;
}

void mp2k_pcm_channel_destroy(mp2k_pcm_channel *channel) { free(channel); }

int mp2k_pcm_channel_controls(mp2k_pcm_channel *c, unsigned volume,
    unsigned pan, unsigned velocity, unsigned drum_pan, unsigned master) {
    if (!c || volume>127 || pan>127 || velocity>127 || drum_pan>127 || master>15) return 0;
    c->volume = volume;
    c->pan = pan;
    c->pan_offset = c->volume_offset = 0;
    c->velocity = velocity;
    c->drum_pan = drum_pan;
    c->master = master;
    return 1;
}

void mp2k_pcm_channel_volume_offset(mp2k_pcm_channel *c,int offset) {
    if (c && offset>=-127 && offset<=127) c->volume_offset=offset;
}

void mp2k_pcm_channel_pan_offset(mp2k_pcm_channel *c,int offset) {
    if (c && offset>=-127 && offset<=127) c->pan_offset=offset;
}

void mp2k_pcm_channel_key_off(mp2k_pcm_channel *c) {
    c->key_released = 1;
    if (c->stage != MP2K_PCM_IDLE && c->stage != MP2K_PCM_TAIL) c->stage = MP2K_PCM_RELEASE;
}

enum mp2k_pcm_stage mp2k_pcm_channel_stage(const mp2k_pcm_channel *c) { return c->stage; }
uint8_t mp2k_pcm_channel_level(const mp2k_pcm_channel *c) { return c->level; }

static unsigned enter_echo(mp2k_pcm_channel *c) {
    c->stage = c->echo_level ? MP2K_PCM_TAIL : MP2K_PCM_IDLE;
    return c->echo_level;
}

static void advance_channel(mp2k_pcm_channel *c) {
    unsigned level = c->level;
    switch (c->stage) {
        case MP2K_PCM_ATTACK:
            level += c->attack;
            if (level >= 255) { level = 255; c->stage = MP2K_PCM_DECAY; }
            break;
        case MP2K_PCM_DECAY:
            level = (level*c->decay) >> 8;
            if (level <= c->sustain) {
                level = c->sustain;
                if (level) c->stage = MP2K_PCM_SUSTAIN;
                else level = enter_echo(c);
            }
            break;
        case MP2K_PCM_RELEASE:
            level = (level*c->release) >> 8;
            if (level <= c->echo_level) level = enter_echo(c);
            break;
        case MP2K_PCM_TAIL:
            if (c->echo_remaining) c->echo_remaining--;
            if (!c->echo_remaining) { level = 0; c->stage = MP2K_PCM_IDLE; }
            break;
        case MP2K_PCM_SUSTAIN:
        case MP2K_PCM_IDLE:
            break;
    }
    c->level = (uint8_t)level;
    int pan=2*(int)c->pan+c->pan_offset;
    int volume_q1=((int)c->volume*(128+c->volume_offset))>>6;
    unsigned right=((unsigned)(volume_q1*pan)>>8)&255;
    unsigned left=((unsigned)(volume_q1*(255-pan))>>8)&255;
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
            if (c->stage == MP2K_PCM_IDLE) continue;
            if (!c->remaining) advance_channel(c);
            if (c->stage == MP2K_PCM_IDLE) continue;
            int sample = next_sample(c->reader);
            a += contribution(sample,c->gain_a);
            b += contribution(sample,c->gain_b);
            c->remaining--;
            if (c->reader->position >= c->reader->end) {
                c->stage = MP2K_PCM_IDLE;
                c->level = 0;
            }
        }
        fifo_a[i] = fifo_byte(a);
        fifo_b[i] = fifo_byte(b);
    }
    return 1;
}

int mp2k_pcm_choose_slot(mp2k_pcm_channel *const *channels, const uint32_t *tracks,
    const uint8_t *priorities, unsigned count, uint32_t track, uint8_t priority) {
    if (!channels || !tracks || !priorities || count > 12) return -1;
    int best = -1;
    unsigned release_ceiling = 255;
    for (unsigned i = 0; i < count; i++) {
        const mp2k_pcm_channel *c = channels[i];
        if (!c || c->stage == MP2K_PCM_IDLE) return (int)i;
        if (c->key_released) {
            // The first release candidate sets the ceiling for this scan.
            if (best < 0 || !channels[best]->key_released) release_ceiling = priorities[i];
            if (priorities[i] > release_ceiling) continue;
        } else if (priorities[i] > priority || tracks[i] < track) {
            continue;
        }
        if (best < 0 || (c->key_released && !channels[best]->key_released) ||
            (c->key_released == channels[best]->key_released && tracks[i] >= tracks[best]))
            best = (int)i;
    }
    return best;
}

struct mp2k_pcm_reverb {
    unsigned short_delay, long_delay, position;
    int16_t history[];
};

mp2k_pcm_reverb *mp2k_pcm_reverb_create(unsigned update_frames) {
    static const struct { unsigned frames, short_delay, long_delay; } modes[] = {
        {96,1440,1536}, {132,1452,1584}, {176,1408,1584}, {224,1344,1568},
        {264,1320,1584}, {304,1216,1520}, {352,1056,1408}, {448,896,1344},
        {528,1056,1584}, {608,608,1216}, {672,672,1344}, {704,704,1408}
    };
    for (unsigned i = 0; i < sizeof(modes)/sizeof(modes[0]); i++) {
        if (modes[i].frames != update_frames) continue;
        mp2k_pcm_reverb *r = calloc(1, sizeof(*r) + modes[i].long_delay * sizeof(int16_t));
        if (r) {
            r->short_delay = modes[i].short_delay;
            r->long_delay = modes[i].long_delay;
        }
        return r;
    }
    return NULL;
}

void mp2k_pcm_reverb_destroy(mp2k_pcm_reverb *r) {
    free(r);
}

int mp2k_pcm_reverb_process(mp2k_pcm_reverb *r, unsigned depth, uint32_t frames,
    int8_t *fifo_a, int8_t *fifo_b) {
    if (!r || depth > 127 || (frames && (!fifo_a || !fifo_b || fifo_a == fifo_b))) return 0;
    for (uint32_t i = 0; i < frames; i++) {
        unsigned recent = r->position + r->long_delay - r->short_delay;
        if (recent >= r->long_delay) recent -= r->long_delay;
        int product = (r->history[r->position] + r->history[recent]) * (int)depth;
        // Equivalent to arithmetic shift by nine plus a sign correction,
        // including negative exact multiples of 512. C division truncates to zero.
        int echo = (product + (product < 0)) / 512;
        fifo_a[i] = fifo_byte(fifo_a[i] + echo);
        fifo_b[i] = fifo_byte(fifo_b[i] + echo);
        r->history[r->position] = fifo_a[i] + fifo_b[i];
        if (++r->position == r->long_delay) r->position = 0;
    }
    return 1;
}
