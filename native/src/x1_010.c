// SPDX-License-Identifier: BSD-3-Clause
// Adapted from MAME src/devices/sound/x1_010.cpp, copyright Luca Elia (rewrite by Manbow-J).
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
#include "tetorica/x1_010.h"
#include <stdlib.h>
#include <string.h>

struct x1_010 {
    uint8_t ram[8192], muted[16], *rom;
    uint32_t phase[16], envelope[16], size;
};

x1_010 *x1_010_create(void) { return calloc(1,sizeof(x1_010)); }
void x1_010_destroy(x1_010 *c) {
    if (c) free(c->rom);
    free(c);
}
double x1_010_sample_rate(uint32_t clock) { return clock/512.0; }
void x1_010_reset(x1_010 *c) {
    memset(c->ram,0,sizeof(c->ram));
    memset(c->phase,0,sizeof(c->phase));
    memset(c->envelope,0,sizeof(c->envelope));
}
int x1_010_load_rom(x1_010 *c,const uint8_t *data,uint32_t count,uint32_t offset,uint32_t size) {
    if (!data && count) return 0;
    if (size>0x100000) size=0x100000;
    if (c->size!=size) {
        uint8_t *rom=size ? calloc(size,1) : NULL;
        if (size && !rom) return 0;
        free(c->rom);
        c->rom=rom;
        c->size=size;
    }
    if (offset<size && count) {
        if (count>size-offset) count=size-offset;
        memcpy(c->rom+offset,data,count);
    }
    return 1;
}
int x1_010_mute(x1_010 *c,unsigned ch,int muted) {
    if (ch>=16) return 0;
    c->muted[ch]=!!muted;
    return 1;
}
void x1_010_write(x1_010 *c,uint32_t addr,uint8_t value) {
    if (addr>=sizeof(c->ram)) return;
    if (addr<128 && !(addr&7) && !(c->ram[addr]&1) && (value&1)) {
        c->phase[addr/8]=0;
        c->envelope[addr/8]=0;
    }
    c->ram[addr]=value;
}
static int signed_byte(int v) { return v>=128 ? v-256 : v; }
static int ram_byte(const x1_010 *c,unsigned addr) {
    return addr<sizeof(c->ram) ? c->ram[addr] : 0;
}
void x1_010_render(x1_010 *c,float *left,float *right,uint32_t frames) {
    const double scale=546.0/(32768*256);
    for (uint32_t i=0;i<frames;i++) left[i]=right[i]=0;
    for (int ch=0;ch<16;ch++) {
        uint8_t *r=c->ram+8*ch;
        unsigned status=r[0];
        if (!(status&1)) continue;
        int wave=status&2;
        unsigned divide=status>>7;
        unsigned step=(wave ? (unsigned)r[2]+256u*r[3] : r[2])>>divide;
        if (!wave && !step) step=4;
        unsigned start=r[4]*4096u, end=(256u-r[5])*4096;
        unsigned wave_base=4096+128u*r[1], env_base=128u*r[5];
        for (uint32_t i=0;i<frames;i++) {
            int value, volume;
            if (wave) {
                unsigned env=c->envelope[ch]>>10;
                if ((status&4) && env>=128) { r[0]&=0xfe; break; }
                value=signed_byte(ram_byte(c,wave_base+((c->phase[ch]>>10)&127)));
                volume=ram_byte(c,env_base+(env&127));
                c->envelope[ch]+=r[4];
            } else {
                unsigned addr=start+(c->phase[ch]>>4);
                if (addr>=end) { r[0]&=0xfe; break; }
                value=addr<c->size ? signed_byte(c->rom[addr]) : 0;
                volume=r[1];
            }
            c->phase[ch]+=step;
            if (!c->muted[ch]) {
                left[i]=(float)(left[i]+value*(volume>>4)*scale);
                right[i]=(float)(right[i]+value*(volume&15)*scale);
            }
        }
    }
}
