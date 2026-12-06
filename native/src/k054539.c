// SPDX-License-Identifier: BSD-3-Clause
// PCM decoder and reverb model adapted from MAME's
// src/devices/sound/k054539.cpp, copyright Olivier Galibert.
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
#include "tetorica/k054539.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { ADDRESS_MASK = 0xffffff, REVERB_MASK = 8191 };
typedef struct { int position, fraction, value; } voice;
struct k054539 {
    uint8_t regs[0x230], latch[256], ram[0x8000], muted[8], *rom;
    uint32_t size, mask, cursor, pointer, flags;
    double attenuation[256], pan[15];
    voice voices[8];
};

k054539 *k054539_create(unsigned flags) {
    k054539 *c = calloc(1,sizeof(*c));
    if (!c) return NULL;
    c->flags = flags;
    for (int i = 0; i < 256; i++) c->attenuation[i] = pow(10,-36.0*i/1280)/4;
    for (int i = 0; i < 15; i++) c->pan[i] = sqrt(i/14.0);
    return c;
}

void k054539_destroy(k054539 *c) {
    if (c) free(c->rom);
    free(c);
}

double k054539_sample_rate(uint32_t clock) { return clock == 48000 ? 48000 : clock/384.0; }

void k054539_reset(k054539 *c) {
    memset(c->regs,0,sizeof(c->regs));
    memset(c->latch,0,sizeof(c->latch));
    memset(c->ram,0,sizeof(c->ram));
    memset(c->voices,0,sizeof(c->voices));
    c->cursor = c->pointer = 0;
}

int k054539_load_rom(k054539 *c, const uint8_t *bytes, uint32_t count,
                     uint32_t offset, uint32_t size) {
    if ((!bytes && count) || size > ADDRESS_MASK+1 || offset > size || count > size-offset) return 0;
    if (size != c->size) {
        uint8_t *rom = size ? malloc(size) : NULL;
        if (size && !rom) return 0;
        if (size) memset(rom,255,size);
        free(c->rom);
        c->rom = rom;
        c->size = size;
        uint32_t n = 1;
        while (n < size) n *= 2;
        c->mask = n-1;
    }
    if (count) memcpy(c->rom+offset,bytes,count);
    return 1;
}

int k054539_mute(k054539 *c, unsigned ch, int muted) {
    if (ch >= 8) return 0;
    c->muted[ch] = !!muted;
    return 1;
}

void k054539_write(k054539 *c, uint32_t addr, uint8_t value) {
    if (addr >= sizeof(c->regs)) return;
    int latched = (c->flags & 4) && (c->regs[0x22f] & 1);
    if (latched && addr < 256 && addr%32 >= 12 && addr%32 <= 14) {
        c->latch[addr] = value;
        return;
    }
    if (addr == 0x214) {
        if (latched) {
            for (int ch = 0; ch < 8; ch++) {
                unsigned start = 32*ch+12;
                if (value & (1 << ch)) memcpy(c->regs+start,c->latch+start,3);
            }
        }
        if (!(c->regs[0x22f] & 128)) c->regs[0x22c] |= value;
    } else if (addr == 0x215) {
        if (!(c->regs[0x22f] & 128)) c->regs[0x22c] &= ~value;
    } else if (addr == 0x22d) {
        if (c->regs[0x22e] == 128) c->ram[(c->pointer & 0x3fff) | ((c->pointer & 0x10000)>>2)] = value;
        c->pointer = (c->pointer+1) & 0x1ffff;
    } else if (addr == 0x22e) c->pointer = 0;
    c->regs[addr] = value;
}

static int word24(const uint8_t *r) { return r[0] + 256*r[1] + 65536*r[2]; }
static int signed_word(int n) { return n >= 32768 ? n-65536 : n; }
static int half_floor(int x) { return x >= 0 ? x/2 : -((1-x)/2); }
static int rom_byte(const k054539 *c, int pos) {
    uint32_t addr = (uint32_t)pos & c->mask;
    return addr < c->size ? c->rom[addr] : 255;
}
static int read_sample(const k054539 *c, int pos, int format) {
    if (format == 8) return rom_byte(c,half_floor(pos));
    int lo = rom_byte(c,pos);
    if (format == 4) return signed_word(lo + 256*rom_byte(c,pos+1));
    return (lo >= 128 ? lo-256 : lo)*256;
}

static void advance(k054539 *c, int ch) {
    static const int delta[16] = {0,1,2,4,8,16,32,64,0,-64,-32,-16,-8,-4,-2,-1};
    voice *v = &c->voices[ch];
    uint8_t *r = c->regs+32*ch;
    int mode = c->regs[0x200+2*ch], format = mode & 12;
    int pos = word24(r+12);
    if (pos != v->position) v->fraction = v->value = 0;
    int fraction = v->fraction;
    if (format == 8) {
        pos = pos*2 + (fraction>>15);
        fraction = (fraction*2) & 65535;
    }
    int direction = mode & 32 ? -1 : 1;
    int step = direction*(format == 4 ? 2 : 1);
    fraction += direction*word24(r);
    while (fraction < 0 || fraction >= 65536) {
        fraction -= direction*65536;
        pos += step;
        int sample = read_sample(c,pos,format);
        int marker = format == 8 ? 0x88 : -32768;
        if (sample == marker && (c->regs[0x201+2*ch] & 1)) {
            pos = word24(r+8)*(format == 8 ? 2 : 1);
            sample = read_sample(c,pos,format);
        }
        if (sample == marker) {
            if (!(c->regs[0x22f] & 128)) c->regs[0x22c] &= ~(1 << ch);
            v->value = 0;
            fraction = (uint32_t)fraction & 65535;
            break;
        }
        if (format == 8) {
            int value = v->value + 256*delta[(pos & 1) ? sample>>4 : sample&15];
            v->value = value < -32768 ? -32768 : value > 32767 ? 32767 : value;
        } else v->value = sample;
    }
    v->fraction = format == 8 ? (fraction>>1) | ((pos & 1)<<15) : fraction;
    v->position = (uint32_t)(format == 8 ? half_floor(pos) : pos) & ADDRESS_MASK;
    if (!(c->regs[0x22f] & 128)) {
        r[12] = (uint8_t)v->position;
        r[13] = (uint8_t)(v->position>>8);
        r[14] = (uint8_t)(v->position>>16);
    }
}

static int delay_read(const uint8_t *p) { return signed_word(p[0]+256*p[1]); }
void k054539_render(k054539 *c, float *left, float *right, uint32_t frames) {
    for (uint32_t i = 0; i < frames; i++) {
        if (!c->size || !(c->regs[0x22f] & 1)) { left[i] = right[i] = 0; continue; }
        uint8_t *tap = c->ram+2*c->cursor;
        double l = c->flags & 2 ? 0 : delay_read(tap), r = l;
        tap[0] = tap[1] = 0;
        for (int ch = 0; ch < 8; ch++) {
            if (!(c->regs[0x22c] & (1 << ch))) continue;
            if ((c->regs[0x200+2*ch] & 12) == 12) {
                c->regs[0x22c] &= ~(1 << ch);
                continue;
            }
            advance(c,ch);
            if (c->muted[ch]) continue;
            const uint8_t *reg = c->regs+32*ch;
            int p = reg[5];
            int pan = p >= 0x81 && p <= 0x8f ? p-0x81 : p >= 0x11 && p <= 0x1f ? p-0x11 : 7;
            int value = c->voices[ch].value;
            double dry = value*c->attenuation[reg[3]];
            l += dry*c->pan[pan];
            r += dry*c->pan[14-pan];
            int level = reg[3]+reg[4];
            int delay = (reg[6]+256*reg[7])/8;
            uint8_t *dest = c->ram + 2*((2*c->cursor+delay) & REVERB_MASK);
            uint16_t sum = (uint16_t)(delay_read(dest)+(int)(value*c->attenuation[level > 255 ? 255 : level]/2));
            dest[0] = (uint8_t)sum; dest[1] = (uint8_t)(sum>>8);
        }
        left[i] = (float)((c->flags & 1 ? r : l)/32768);
        right[i] = (float)((c->flags & 1 ? l : r)/32768);
        c->cursor = (c->cursor+1) & REVERB_MASK;
    }
}
