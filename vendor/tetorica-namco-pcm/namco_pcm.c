// SPDX-License-Identifier: BSD-3-Clause
// Adapted from libvgm emu/cores/c140.c (MAME), copyright R. Belmont.
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
// 3. Neither the name of the copyright holder nor the names of its contributors
//    may be used to endorse or promote products derived from this software
//    without specific prior written permission.
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
// ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
// LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
// CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
// SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
// INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
// CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
// ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.
// Adapted from libvgm emu/cores/c219.c, copyright R. Belmont, superctr and Valley Bell.
#include "tetorica/namco_pcm.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    int playing, start, end, loop, previous, sample;
    uint32_t position, fraction;
} voice;

struct namco_pcm {
    enum namco_pcm_model model;
    uint8_t regs[512], muted[24], *rom;
    uint32_t size, mask, random;
    int decoded[256];
    voice voices[24];
};

static int signed16(unsigned value) {
    return (int)(value & 65535) - ((value & 32768) ? 65536 : 0);
}

static int word(const uint8_t *p) { return p[0] * 256 + p[1]; }

static int channel_count(const namco_pcm *c) { return c->model == NAMCO_C219 ? 16 : 24; }

// JS Math.floor and signed shifts round negative values down.
static int floor_div(int64_t n, int d) {
    return (int)(n >= 0 ? n / d : -((-n + d - 1) / d));
}

namco_pcm *namco_pcm_create(enum namco_pcm_model model) {
    if ((unsigned)model > NAMCO_C219) return NULL;
    namco_pcm *c = calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->model = model;
    c->random = 0x1234;
    if (model == NAMCO_C219) {
        int level = 0;
        for (int i = 0; i < 128; i++) {
            c->decoded[i] = level * 32;
            c->decoded[128+i] = -32 - level * 32;
            level += i < 16 ? 1 : i < 24 ? 2 : i < 48 ? 4 : i < 100 ? 8 : 16;
        }
    } else {
        for (int i = 0; i < 256; i++) {
            int shift = i & 7, magnitude = abs(i / 8 - (i >= 128 ? 32 : 0));
            int sample = ((128 << shift) & 0xff00) + (magnitude << (shift ? shift+3 : 4));
            c->decoded[i] = signed16(i >= 128 ? -sample : sample);
        }
    }
    return c;
}

void namco_pcm_destroy(namco_pcm *c) {
    if (c) free(c->rom);
    free(c);
}

double namco_pcm_sample_rate(const namco_pcm *c, uint32_t clock) {
    if (c->model == NAMCO_C219 && clock == 44100) return 25056500.0 / 288;
    if (c->model != NAMCO_C219 && clock == 21390) return 12288000.0 / 288;
    return clock < 1000000 ? clock * 2.0 : clock / 288.0;
}

void namco_pcm_reset(namco_pcm *c) {
    memset(c->regs, 0, sizeof(c->regs));
    memset(c->voices, 0, sizeof(c->voices));
    c->random = 0x1234;
}

int namco_pcm_load_rom(namco_pcm *c, const uint8_t *bytes, uint32_t count,
                       uint32_t offset, uint32_t size) {
    uint32_t capacity = c->model == NAMCO_C219 ? 0x2000000u :
                        c->model == NAMCO_C140_SYSTEM21 ? 0x200000u : 0x100000u;
    if (!bytes && count) return 0;
    if (size > capacity) size = capacity;
    if (size != c->size) {
        uint8_t *rom = size ? malloc(size) : NULL;
        if (size && !rom) return 0;
        if (size) memset(rom, 255, size);
        free(c->rom);
        c->rom = rom;
        c->size = size;
        uint32_t power = 1;
        while (power < size) power *= 2;
        c->mask = power - 1;
    }
    if (offset >= size || !count) return 1;
    if (count > size-offset) count = size-offset;
    if (c->model == NAMCO_C219) {
        for (uint32_t i = 0; i+1 < count; i += 2) {
            c->rom[offset+i] = bytes[i+1];
            c->rom[offset+i+1] = bytes[i];
        }
    } else memcpy(c->rom+offset, bytes, count);
    return 1;
}

int namco_pcm_mute(namco_pcm *c, unsigned ch, int muted) {
    if (ch >= (unsigned)channel_count(c)) return 0;
    c->muted[ch] = !!muted;
    return 1;
}

void namco_pcm_write(namco_pcm *c, uint32_t addr, uint8_t value) {
    addr &= 511;
    int c219 = c->model == NAMCO_C219;
    if (c219 && addr >= 0x1f8 && (addr & 1)) addr -= 8;
    c->regs[addr] = value;
    if ((addr & 15) != 5 || addr / 16 >= (unsigned)channel_count(c)) return;
    voice *v = &c->voices[addr / 16];
    v->playing = !!(value & 128);
    if (!v->playing) return;
    int scale = c219 ? 2 : 1;
    v->start = scale * word(c->regs+addr+1);
    v->end = scale * word(c->regs+addr+3);
    v->loop = scale * word(c->regs+addr+5);
    v->position = v->start;
    v->fraction = c219 ? 65535 : 0;
    v->previous = v->sample = 0;
}

static int read_sample(const namco_pcm *c, uint32_t addr, int compressed) {
    addr &= c->mask;
    int byte = addr < c->size ? c->rom[addr] : c->model == NAMCO_C219 ? 0 : 255;
    return compressed ? c->decoded[byte] : (byte < 128 ? byte : byte-256) * 256;
}

static int interpolate(const voice *v) {
    return v->previous + floor_div((int64_t)(v->sample-v->previous)*v->fraction, 65536);
}

static void render_c140(namco_pcm *c, float *left, float *right, uint32_t frames) {
    for (int ch = 0; ch < 24; ch++) {
        voice *v = &c->voices[ch];
        const uint8_t *r = c->regs+16*ch;
        int step = word(r+2);
        if (!v->playing || !step || !c->size) continue;
        unsigned raw = ((unsigned)r[4] << 16) | v->start;
        unsigned base = raw & 0x7ffff;
        base += c->model == NAMCO_C140_SYSTEM21 ? (raw & 0x300000) >> 1 : (raw & 0x200000) >> 2;
        // Track the signed offset separately: a loop can precede the key-on start.
        int pos = (int)v->position - v->start;
        for (uint32_t i = 0; i < frames; i++) {
            v->fraction += step;
            int advance = v->fraction >> 16;
            v->fraction &= 65535;
            pos += advance;
            if (pos >= v->end-v->start) {
                if (!(r[5] & 16)) { v->playing = 0; break; }
                pos = v->loop-v->start;
            }
            if (advance) {
                v->previous = v->sample;
                v->sample = read_sample(c, base+pos, r[5] & 8);
            }
            if (!c->muted[ch]) {
                int sample = interpolate(v);
                left[i] += floor_div(sample*r[1],512) / 32768.0f;
                right[i] += floor_div(sample*r[0],512) / 32768.0f;
            }
        }
        v->position = pos+v->start;
    }
}

static void render_c219(namco_pcm *c, float *left, float *right, uint32_t frames) {
    static const int banks[] = {0x1f7,0x1f1,0x1f3,0x1f5};
    for (uint32_t i = 0; i < frames; i++) {
        int l = 0, r = 0;
        for (int ch = 0; ch < 16; ch++) {
            voice *v = &c->voices[ch];
            if (!v->playing) continue;
            const uint8_t *reg = c->regs+16*ch;
            int mode = reg[5];
            v->fraction += word(reg+2);
            if (v->fraction >= 65536) {
                v->fraction -= 65536;
                v->previous = v->sample;
                if (mode & 4) {
                    c->random = (c->random >> 1) ^ ((c->random & 1) ? 0xfff6 : 0);
                    v->sample = signed16(c->random);
                } else {
                    uint32_t bank = c->regs[banks[ch/4]];
                    v->sample = read_sample(c, (bank << 17) | v->position, mode & 1);
                    if (++v->position == (unsigned)v->end) {
                        if (mode & 16) v->position = v->loop;
                        else { v->playing = 0; v->sample = 0; }
                    }
                }
            }
            if (c->muted[ch]) continue;
            int sample = interpolate(v);
            if (mode & 64) sample = -sample;
            l += (mode & 8 ? -sample : sample) * reg[1];
            r += sample * reg[0];
        }
        left[i] = floor_div(l,512) / 32768.0f;
        right[i] = floor_div(r,512) / 32768.0f;
    }
}

void namco_pcm_render(namco_pcm *c, float *left, float *right, uint32_t frames) {
    for (uint32_t i = 0; i < frames; i++) left[i] = right[i] = 0;
    if (c->model == NAMCO_C219) render_c219(c,left,right,frames);
    else render_c140(c,left,right,frames);
}
