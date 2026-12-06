// SPDX-License-Identifier: BSD-3-Clause
// Adapted from MAME src/devices/sound/ymz280b.cpp, copyright Aaron Giles.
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
#include "tetorica/ymz280b.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t addr[4], position;
    int pitch, level, pan, mode, loop, key, playing;
    int phase, previous, current, signal, step, loop_signal, loop_step;
} voice;
struct ymz280b {
    voice voices[8];
    uint8_t muted[8], *rom;
    uint32_t size, memory_addr;
    int enabled, memory_enabled;
};

void ymz280b_reset(ymz280b *c) {
    memset(c->voices,0,sizeof(c->voices));
    for (int i=0;i<8;i++) {
        c->voices[i].phase=512;
        c->voices[i].step=c->voices[i].loop_step=127;
    }
    c->enabled=c->memory_enabled=0;
    c->memory_addr=0;
}
ymz280b *ymz280b_create(void) {
    ymz280b *c=calloc(1,sizeof(*c));
    if (c) ymz280b_reset(c);
    return c;
}
void ymz280b_destroy(ymz280b *c) {
    if (c) free(c->rom);
    free(c);
}
double ymz280b_sample_rate(uint32_t clock) { return clock/192.0; }
int ymz280b_load_rom(ymz280b *c,const uint8_t *bytes,uint32_t count,uint32_t offset,uint32_t size) {
    if ((!bytes && count) || size>0x1000000 || offset>size || count>size-offset) return 0;
    if (size!=c->size) {
        uint8_t *rom=size ? calloc(size,1) : NULL;
        if (size && !rom) return 0;
        free(c->rom);
        c->rom=rom;
        c->size=size;
    }
    if (count) memcpy(c->rom+offset,bytes,count);
    return 1;
}
int ymz280b_mute(ymz280b *c,unsigned ch,int muted) {
    if (ch>=8) return 0;
    c->muted[ch]=!!muted;
    return 1;
}
static uint32_t put_byte(uint32_t word,unsigned shift,uint8_t data) {
    return (word & ~(255u<<shift)) | ((uint32_t)data<<shift);
}
void ymz280b_write(ymz280b *c,uint32_t reg,uint8_t data) {
    if (reg==0xff) {
        int enabled=!!(data&128);
        if (enabled!=c->enabled) {
            for (int i=0;i<8;i++) {
                voice *v=&c->voices[i];
                v->playing=enabled && v->key && v->loop;
            }
        }
        c->enabled=enabled;
        c->memory_enabled=!!(data&64);
    } else if (reg>=0x84 && reg<=0x86) {
        c->memory_addr=put_byte(c->memory_addr,(0x86-reg)*8,data);
    } else if (reg==0x87 && c->memory_enabled) {
        if (c->memory_addr<c->size) c->rom[c->memory_addr]=data;
        c->memory_addr=(c->memory_addr+1)&0xffffff;
    } else if (reg<128) {
        voice *v=&c->voices[(reg>>2)&7];
        unsigned field=reg&3;
        if (reg>=32) v->addr[field]=put_byte(v->addr[field],(3-(reg>>5))*8+1,data);
        else if (field==0) v->pitch=(v->pitch&256)|data;
        else if (field==2) v->level=data;
        else if (field==3) v->pan=data&15;
        else {
            int mode=(data>>5)&3, key=mode && (data&128);
            v->pitch=(v->pitch&255)|((data&1)<<8);
            v->loop=!!(data&16);
            if (mode) v->mode=mode;
            if (key && !v->key && c->enabled) {
                v->playing=1;
                v->position=v->addr[0];
                v->signal=v->loop_signal=0;
                v->step=v->loop_step=127;
                v->phase=512;
            } else if (!key) v->playing=0;
            v->key=key;
        }
    }
}
static int clamp(int n,int lo,int hi) { return n<lo ? lo : n>hi ? hi : n; }
static int next_sample(const ymz280b *c,voice *v) {
    static const int scale[8]={230,230,230,230,307,409,512,614};
    if (!v->playing) return v->current*15/16;
    uint32_t byte=v->position/2;
    int lo=byte<c->size ? c->rom[byte] : 0;
    int sample;
    if (v->mode==1) {
        int n=v->position&1 ? lo&15 : lo>>4;
        int delta=v->step*((n&7)*2+1)/8;
        v->signal=clamp(v->signal+(n&8 ? -delta : delta),-32768,32767);
        v->step=clamp((v->step*scale[n&7])/256,127,0x6000);
        sample=v->signal;
        if (++v->position==v->addr[1]) {
            v->loop_signal=v->signal;
            v->loop_step=v->step;
        }
    } else if (v->mode==2) {
        sample=(lo>=128 ? lo-256 : lo)*256;
        v->position+=2;
    } else {
        int hi=byte+1<c->size ? c->rom[byte+1] : 0;
        sample=(hi>=128 ? hi-256 : hi)*256+lo;
        v->position+=4;
    }
    if (v->loop && v->position>=v->addr[2]) {
        v->position=v->addr[1];
        v->signal=v->loop_signal;
        v->step=v->loop_step;
    }
    if (v->position>=v->addr[3]) v->playing=0;
    return sample;
}
void ymz280b_render(ymz280b *c,float *left,float *right,uint32_t frames) {
    for (uint32_t i=0;i<frames;i++) left[i]=right[i]=0;
    for (int ch=0;ch<8;ch++) {
        voice *v=&c->voices[ch];
        if (!v->playing && !v->current && !v->previous) continue;
        double gain=c->muted[ch] ? 0 : v->level/(32768.0*512);
        double l=gain*(clamp(15-v->pan,0,7)/7.0), r=gain*(clamp(v->pan-1,0,7)/7.0);
        int increment=1+(v->pitch&(v->mode==1 ? 255 : 511));
        for (uint32_t i=0;i<frames;i++) {
            if (v->phase>=512) {
                v->phase-=512;
                v->previous=v->current;
                v->current=next_sample(c,v);
            }
            double value=v->previous+(v->current-v->previous)*v->phase/512.0;
            left[i]=(float)(left[i]+value*l);
            right[i]=(float)(right[i]+value*r);
            v->phase+=increment;
        }
    }
}
