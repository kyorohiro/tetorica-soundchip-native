// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_noise.h"
#include "mp2k_psg_internal.h"
#include <stdlib.h>

struct mp2k_noise {
    unsigned profile, rate, frame, on, off, pitch_dirty, next_pitch, pitch;
    unsigned envelope, clock, timer, level, bits;
    double phase, step;
    struct psg_envelope env, pending;
};

mp2k_noise *mp2k_noise_create(unsigned profile, unsigned rate) {
    if (profile>MP2K_NOISE_GUILTY_GEAR || rate<64 || rate>768000) return NULL;
    mp2k_noise *s=calloc(1,sizeof(*s));
    if (s) { s->profile=profile; s->rate=rate; }
    return s;
}
struct psg_envelope *mp2k_noise_env(mp2k_noise *s) { return s->on ? &s->pending : &s->env; }
void mp2k_noise_silence(mp2k_noise *s) {
    *s=(mp2k_noise){.profile=s->profile, .rate=s->rate};
}
int mp2k_noise_idle(const mp2k_noise *s) { return s->env.stage==IDLE; }
void mp2k_noise_destroy(mp2k_noise *s) { free(s); }

static unsigned noise_pitch(const mp2k_noise *s,unsigned key) {
    static const uint8_t klonoa[128]={
        [67]=0x25,[68]=0x24,[69]=0x17,[70]=0x16,[72]=0x14,[75]=5,[76]=4,[78]=2
    };
    return s->profile==MP2K_NOISE_KLONOA ? klonoa[key] : (key==56 ? 0x54 : 0);
}
void mp2k_noise_track_key(mp2k_noise *s,unsigned key) {
    s->next_pitch=noise_pitch(s,key) | (s->next_pitch&8);
    s->pitch_dirty=1;
}

int mp2k_noise_key_on(mp2k_noise *s, unsigned key, unsigned width, unsigned peak,
    unsigned attack, unsigned decay, unsigned sustain, unsigned release) {
    if (!s || key>127 || (width!=7 && width!=15) || peak>15 || attack>7 ||
        decay>7 || sustain>15 || release>7) return 0;
    s->next_pitch=noise_pitch(s,key) | (width==7 ? 8 : 0);
    s->pending=(struct psg_envelope){.peak=peak,.attack=attack,.decay=decay,.sustain=sustain,.release=release};
    s->on=1; s->off=0;
    return 1;
}
void mp2k_noise_key_off(mp2k_noise *s) { if (s) s->off=1; }

unsigned mp2k_noise_tick(mp2k_noise *s, uint8_t writes[12]) {
    if (!s || !writes) return 0;
    struct psg_envelope *e=&s->env;
    unsigned n=0, gate=s->on, changed=s->on;
    if (s->on) {
        s->pitch=s->next_pitch;
        emit(writes,&n,0x78,0);
        emit(writes,&n,0x7c,s->pitch&8);
    }
    if (s->on || s->pitch_dirty) {
        s->pitch=s->next_pitch;
        emit(writes,&n,0x7c,s->pitch);
        emit(writes,&n,0x7d,0);
        unsigned divisor=s->pitch&7;
        double clock=524288.0/((divisor ? 2*divisor : 1)*(1u<<(s->pitch>>4)));
        s->step=(clock>48000 ? 48000 : clock)/s->rate;
    }
    s->pitch_dirty=0;
    if (s->on) {
        *e=s->pending;
        sample_gain(e);
        if (e->attack) { e->stage=ATTACK; e->remaining=e->attack; }
        else enter_decay(e);
    }
    if (s->off && e->stage!=IDLE && e->stage!=RELEASE) {
        gate=changed=1;
        sample_gain(e);
        if (e->release && e->level) {
            e->stage=RELEASE; e->remaining=e->release;
            if (s->profile==MP2K_NOISE_GUILTY_GEAR) changed=0;
        } else { e->stage=IDLE; e->level=e->remaining=0; }
    }
    unsigned ticks=!gate+(s->frame==14);
    while (ticks--) {
        update_envelope_gain(e);
        if (s->profile==MP2K_NOISE_GUILTY_GEAR && e->stage==RELEASE && e->remaining==1) {
            e->stage=IDLE; e->remaining=e->level=0; changed=1;
        } else changed |= advance_level(e);
    }
    changed |= e->dirty; e->dirty=0;
    if (changed) {
        unsigned speed=e->stage==ATTACK ? e->attack : e->stage==DECAY ? e->decay :
            e->stage==RELEASE ? e->release : 0;
        unsigned up=e->stage==ATTACK || e->stage==SUSTAIN || e->stage==IDLE;
        s->envelope=(e->level<<4)|(up<<3)|speed;
        emit(writes,&n,0x79,s->envelope);
        emit(writes,&n,0x7d,128);
        s->phase=0; s->bits=0x7fff; s->level=e->level; s->timer=1;
    }
    s->on=s->off=0;
    s->frame=(s->frame+1)%15;
    return n;
}

void mp2k_noise_render(mp2k_noise *s, float *mono, uint32_t frames) {
    if (!s || !mono) return;
    for (uint32_t i=0;i<frames;i++) {
        s->clock+=64;
        if (s->clock>=s->rate) {
            s->clock-=s->rate;
            if ((s->envelope&7) && --s->timer==0) {
                s->timer=s->envelope&7;
                if ((s->envelope&8) && s->level<15) ++s->level;
                if (!(s->envelope&8) && s->level) --s->level;
            }
        }
        s->phase+=s->step;
        while (s->phase>=1) {
            s->phase--;
            unsigned feedback=(s->bits^(s->bits>>1))&1;
            s->bits=(s->bits>>1)|(feedback<<14);
            if (s->pitch&8) s->bits=(s->bits&~0x80u)|(feedback<<6);
        }
        mono[i]=(s->bits&1 ? 1.0f : -1.0f)*s->level/15;
    }
}
