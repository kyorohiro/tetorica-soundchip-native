// SPDX-License-Identifier: BSD-3-Clause
// Port of Tetorica's MAME / libvgm adaptation. See NOTICE and LICENSE.
// Copyright (c) Mirko Buffoni, Aaron Giles, Andrew Gardner
// Copyright (c) 2026, kyorohiro
#include <tetorica/okim6295.h>
#include <stddef.h>

typedef struct {
    uint32_t start, stop, cursor;
    int signal, step, held;
    uint8_t playing, sample, attenuation;
} oki_voice;

struct okim6295 {
    const uint8_t *rom;
    uint32_t size, initial_clock, output_hz;
    uint32_t clock, latch;
    uint8_t pin7, bank, mode, pages[4];
    double phase;
    int pending;
    oki_voice voices[4];
};

uint32_t okim6295_size(void) { return sizeof(okim6295); }

void okim6295_reset(okim6295 *c) {
    const uint32_t hz = c->initial_clock & 0x3fffffff;
    const okim6295 fresh = {
        .rom = c->rom, .size = c->size, .initial_clock = c->initial_clock,
        .output_hz = c->output_hz, .clock = hz, .latch = hz,
        .pin7 = c->initial_clock >> 31, .pending = -1
    };
    *c = fresh;
}

int okim6295_init(okim6295 *c, uint32_t clock, uint32_t output_hz) {
    if (!c || !(clock & 0x3fffffff) || (clock & 0x40000000) ||
        output_hz < 8000 || output_hz > 384000) return 0;
    c->initial_clock = clock;
    c->output_hz = output_hz;
    c->rom = NULL;
    c->size = 0;
    okim6295_reset(c);
    return 1;
}

int okim6295_rom(okim6295 *c, const uint8_t *bytes, uint32_t size) {
    if (size > 0x4000000 || (!bytes && size)) return 0;
    c->rom = bytes;
    c->size = size;
    return 1;
}

uint32_t okim6295_rom_offset(const okim6295 *c, uint32_t address) {
    address &= 0x3ffff;
    if (!c->mode) return ((uint32_t)c->bank << 18) | address;
    const int table = address < 0x400 && (c->mode & 0x80);
    unsigned page = table ? address >> 8 : address >> 16;
    return ((uint32_t)c->pages[page] << 16) | (address & (table ? 0x3ff : 0xffff));
}

static unsigned read_byte(const okim6295 *c, uint32_t address) {
    uint32_t pos = okim6295_rom_offset(c, address);
    return pos < c->size ? c->rom[pos] : 0;
}

static uint32_t address_at(const okim6295 *c, unsigned pos) {
    return ((read_byte(c, pos) & 3u) << 16) | (read_byte(c, pos + 1) << 8) |
           read_byte(c, pos + 2);
}

static void command(okim6295 *c, uint8_t value) {
    if (c->pending >= 0) {
        unsigned sample = (unsigned)c->pending;
        c->pending = -1;
        uint32_t start = address_at(c, sample * 8);
        uint32_t stop = address_at(c, sample * 8 + 3);
        if (start >= stop) return;
        for (unsigned i = 0; i < 4; ++i) {
            if (!(value & (0x10u << i)) || c->voices[i].playing) continue;
            const oki_voice voice = {
                .start = start, .stop = stop, .sample = (uint8_t)sample,
                .attenuation = value & 15, .playing = 1
            };
            c->voices[i] = voice;
        }
    } else if (value & 0x80) {
        c->pending = value & 127;
    } else {
        for (unsigned i = 0; i < 4; ++i) {
            if (!(value & (8u << i))) continue;
            c->voices[i].playing = 0;
            c->voices[i].held = 0;
        }
    }
}

int okim6295_write(okim6295 *c, unsigned reg, uint8_t value) {
    if (!reg) command(c, value);
    else if (reg >= 8 && reg <= 11) {
        unsigned shift = (reg - 8) * 8;
        uint32_t next = (c->latch & ~(255u << shift)) | ((uint32_t)value << shift);
        if (reg == 11) {
            if (!next || next > 0x3fffffff) return 0;
            c->clock = next;
        }
        c->latch = next;
    } else if (reg == 12) c->pin7 = value != 0;
    else if (reg == 14) c->mode = value;
    else if (reg == 15) c->bank = value;
    else if (reg >= 16 && reg <= 19) c->pages[reg - 16] = value;
    else return 0;
    return 1;
}

uint8_t okim6295_status(const okim6295 *c) {
    unsigned status = 0xf0;
    for (unsigned i = 0; i < 4; ++i) status |= c->voices[i].playing << i;
    return (uint8_t)status;
}

static void tick(const okim6295 *c, oki_voice *v) {
    static const int steps[] = {
        16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,
        107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,
        494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552
    };
    static const int adjust[] = {-1,-1,-1,-1,2,4,6,8};
    static const int volume[16] = {32,22,16,11,8,6,4,3,2};
    if (!v->playing) {
        v->held = 0;
        return;
    }
    // Keep the logical address latched, but resolve the current bank every tick.
    unsigned byte = read_byte(c, v->start + v->cursor / 2);
    unsigned nibble = (v->cursor & 1) ? byte & 15 : byte >> 4;
    int step = steps[v->step];
    int diff = step >> 3;
    if (nibble & 1) diff += step >> 2;
    if (nibble & 2) diff += step >> 1;
    if (nibble & 4) diff += step;
    v->signal += (nibble & 8) ? -diff : diff;
    if (v->signal > 2047) v->signal = 2047;
    if (v->signal < -2048) v->signal = -2048;
    v->step += adjust[nibble & 7];
    if (v->step > 48) v->step = 48;
    if (v->step < 0) v->step = 0;
    v->held = v->signal * volume[v->attenuation];
    if (++v->cursor == 2 * (v->stop - v->start + 1)) v->playing = 0;
}

void okim6295_render(okim6295 *c, float *left, float *right, unsigned frames, uint32_t mute_mask) {
    double increment = (double)c->clock / (c->pin7 ? 132 : 165) / c->output_hz;
    for (unsigned n = 0; n < frames; ++n) {
        c->phase += increment;
        while (c->phase >= 1) {
            for (unsigned i = 0; i < 4; ++i) tick(c, &c->voices[i]);
            c->phase -= 1;
        }
        int sum = 0;
        for (unsigned i = 0; i < 4; ++i)
            if (!(mute_mask & (1u << i))) sum += c->voices[i].held;
        float sample = sum / 65536.0f;
        if (left) left[n] = sample;
        if (right) right[n] = sample;
    }
}

int32_t okim6295_get(const okim6295 *c, unsigned voice, unsigned field) {
    if (voice >= 4) return 0;
    const oki_voice *v = &c->voices[voice];
    switch (field) {
    case OKI6295_ACTIVE: return v->playing;
    case OKI6295_SAMPLE: return v->sample;
    case OKI6295_ATTENUATION: return v->attenuation;
    case OKI6295_START: return (int32_t)v->start;
    case OKI6295_STOP: return (int32_t)v->stop;
    case OKI6295_CURSOR: return (int32_t)v->cursor;
    case OKI6295_SIGNAL: return v->signal;
    case OKI6295_STEP: return v->step;
    default: return 0;
    }
}
