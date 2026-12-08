// SPDX-License-Identifier: BSD-3-Clause
// Voice timing, pan coefficients and KADPCM semantics adapted from MAME's
// src/devices/sound/k053260.cpp, copyright Ernesto Corvi and Alex W. Jackson.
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
#include "tetorica/k053260.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    int playing, position, counter, output;
} voice;

struct k053260 {
    uint8_t regs[64], muted[4], *rom;
    uint32_t size;
    voice voices[4];
};

k053260 *k053260_create(void) { return calloc(1, sizeof(k053260)); }

void k053260_destroy(k053260 *chip) {
    if (chip) free(chip->rom);
    free(chip);
}

double k053260_sample_rate(uint32_t clock) { return clock / 64.0; }

void k053260_reset(k053260 *chip) {
    memset(chip->regs, 0, sizeof(chip->regs));
    memset(chip->voices, 0, sizeof(chip->voices));
}

void k053260_write(k053260 *chip, uint32_t addr, uint8_t value) {
    addr &= 63;
    if (addr == 0x28) {
        for (int ch = 0; ch < 4; ch++) {
            voice *v = &chip->voices[ch];
            unsigned bit = 1u << ch;
            if (!(value & bit)) v->playing = 0;
            else if (!(chip->regs[addr] & bit)) {
                v->playing = 1;
                v->position = (chip->regs[0x2a] >> (4+ch)) & 1;
                v->counter = 4096-64;
                v->output = 0;
            }
        }
    }
    chip->regs[addr] = value;
}

int k053260_load_rom(k053260 *chip, const uint8_t *bytes, uint32_t count,
                     uint32_t offset, uint32_t size) {
    if (!bytes && count) return 0;
    if (size > 0x200000) size = 0x200000;
    if (size != chip->size) {
        uint8_t *rom = size ? malloc(size) : NULL;
        if (size && !rom) return 0;
        if (size) memset(rom, 255, size);
        free(chip->rom);
        chip->rom = rom;
        chip->size = size;
    }
    if (offset < size && count) {
        if (count > size-offset) count = size-offset;
        memcpy(chip->rom+offset, bytes, count);
    }
    return 1;
}

int k053260_mute(k053260 *chip, unsigned ch, int muted) {
    if (ch >= 4) return 0;
    chip->muted[ch] = !!muted;
    return 1;
}

static int scale(int n) { return n >= 0 ? n/64 : -((63-n)/64); }
static float pcm(float n) { return (n < -32768 ? -32768 : n > 32767 ? 32767 : n)/32768; }

void k053260_render(k053260 *chip, float *left, float *right, uint32_t frames) {
    static const int pan[8][2] = {{0,0},{127,0},{116,52},{104,73},{90,90},{73,104},{52,116},{0,127}};
    static const int delta[16] = {0,1,2,4,8,16,32,64,-128,-64,-32,-16,-8,-4,-2,-1};
    for (uint32_t i = 0; i < frames; i++) left[i] = right[i] = 0;
    if (!(chip->regs[0x2f] & 2)) return;
    for (int ch = 0; ch < 4; ch++) {
        voice *v = &chip->voices[ch];
        const uint8_t *r = chip->regs + 8 + 8*ch;
        int period = 4096 - (r[0] + 256*(r[1]&15));
        int length = r[2] + 256*r[3], start = r[4] + 256*r[5] + 65536*(r[6]&31);
        int packed = (chip->regs[0x2a] >> (ch+4)) & 1;
        int reverse = chip->regs[0x28] & (16 << ch);
        const int *gain = pan[(chip->regs[0x2c+ch/2] >> (3*(ch%2))) & 7];
        for (uint32_t i = 0; i < frames && v->playing; i++) {
            v->counter += 64;
            while (v->counter >= 4096) {
                v->counter -= period;
                if ((++v->position >> packed) > length) {
                    if (!(chip->regs[0x2a] & (1 << ch))) { v->playing = 0; break; }
                    v->position = v->output = 0;
                }
                int offset = v->position >> packed;
                unsigned addr = (unsigned)(start + (reverse ? -offset : offset)) & 0x1fffff;
                int byte = addr < chip->size ? chip->rom[addr] : 255;
                int value = packed ? v->output + delta[(v->position & 1) ? byte>>4 : byte&15] : byte;
                v->output = (uint8_t)value;
                if (v->output >= 128) v->output -= 256;
            }
            if (v->playing && !chip->muted[ch]) {
                int output = v->output * (r[7]&127);
                left[i] += scale(output*gain[0]);
                right[i] += scale(output*gain[1]);
            }
        }
    }
    for (uint32_t i = 0; i < frames; i++) { left[i] = pcm(left[i]); right[i] = pcm(right[i]); }
}
