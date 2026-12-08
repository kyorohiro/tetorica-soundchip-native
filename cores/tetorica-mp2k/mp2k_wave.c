// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_wave.h"
#include "mp2k_psg_internal.h"
#include <stdlib.h>
#include <string.h>

struct mp2k_wave {
    unsigned profile, rate, tick, sustain_ticks, period, next_period;
    struct psg_envelope env, next_env;
    unsigned selected, loaded, on, off, pitch_dirty, code;
    uint32_t selected_id, next_id, loaded_id;
    uint8_t selected_wave[16], next_wave[16], ram[16];
    double phase;
};

mp2k_wave *mp2k_wave_create(unsigned profile, unsigned rate) {
    if (profile > MP2K_WAVE_GUILTY_GEAR || rate < 64 || rate > 768000) return NULL;
    mp2k_wave *w=calloc(1,sizeof(*w));
    if (w) { w->rate=rate; w->profile=profile; }
    return w;
}
struct psg_envelope *mp2k_wave_env(mp2k_wave *w) { return w->on ? &w->next_env : &w->env; }
void mp2k_wave_silence(mp2k_wave *s) {
    *s=(mp2k_wave){.profile=s->profile, .rate=s->rate};
}
int mp2k_wave_idle(const mp2k_wave *s) { return s->env.stage==IDLE; }
void mp2k_wave_destroy(mp2k_wave *w) { free(w); }

int mp2k_wave_select(mp2k_wave *w, uint32_t identity, const uint8_t packed[16]) {
    if (!w || !packed) return 0;
    memcpy(w->selected_wave,packed,16);
    w->selected_id=identity;
    w->selected=1;
    return 1;
}
int mp2k_wave_key_on(mp2k_wave *w, unsigned key, unsigned peak,
    unsigned attack, unsigned decay, unsigned sustain, unsigned release) {
    if (!w || !w->selected || key>127 || peak>15 || attack>7 || decay>7 || sustain>15 || release>7) return 0;
    w->next_env=(struct psg_envelope){.peak=peak,.attack=attack,.decay=decay,.sustain=sustain,.release=release};
    memcpy(w->next_wave,w->selected_wave,16); w->next_id=w->selected_id;
    w->next_period=key_period(key);
    w->on=1; w->off=0;
    return 1;
}
void mp2k_wave_key_off(mp2k_wave *w) { if (w) w->off=1; }
unsigned mp2k_wave_level(const mp2k_wave *w) { return w?w->env.level:0; }

void mp2k_wave_track_period(mp2k_wave *w,unsigned raw) {
    w->next_period=raw;
    w->pitch_dirty=1;
}

unsigned mp2k_wave_tick(mp2k_wave *w, uint8_t writes[48]) {
    if (!w || !writes) return 0;
    unsigned n=0, changed=w->on;
    struct psg_envelope *e=&w->env;
    if (w->on) {
        if (!w->loaded || w->loaded_id!=w->next_id || memcmp(w->ram,w->next_wave,16)) {
            emit(writes,&n,0x70,64);
            memcpy(w->ram,w->next_wave,16);
            for (unsigned i=0;i<16;i++) emit(writes,&n,0x90+i,w->ram[i]);
            w->loaded=1; w->loaded_id=w->next_id;
        }
        emit(writes,&n,0x70,0); emit(writes,&n,0x72,0);
        *e=w->next_env; w->period=w->next_period; w->phase=0; w->sustain_ticks=0;
        sample_gain(e);
        if (e->attack) { e->stage=ATTACK; e->remaining=e->attack; }
        else enter_decay(e);
    }
    if (w->pitch_dirty && !w->on) {
        w->period=w->next_period;
        emit(writes,&n,0x74,w->period&255);
        emit(writes,&n,0x75,w->period>>8);
    }
    w->pitch_dirty=0;
    if (w->off && e->stage!=IDLE && e->stage!=RELEASE) {
        sample_gain(e);
        if (e->release && e->level) { e->stage=RELEASE; e->remaining=e->release; }
        else { e->stage=IDLE; e->level=0; }
        changed=1;
    }
    unsigned ticks=!changed+(w->tick==14);
    unsigned write=changed || e->dirty; e->dirty=0;
    while (ticks-- && e->stage!=IDLE) {
        update_envelope_gain(e);
        if (e->stage==SUSTAIN) {
            if (++w->sustain_ticks==7) { w->sustain_ticks=0; write=1; }
        } else {
            if (e->remaining==1) write=1;
            if (e->stage==RELEASE && e->remaining==1 && w->profile==MP2K_WAVE_GUILTY_GEAR) {
                e->stage=IDLE; e->level=0;
            } else advance_level(e);
        }
    }
    if (write && e->stage==IDLE) emit(writes,&n,0x70,0);
    else if (write) {
        unsigned high=128|(w->period>>8);
        if (w->on) { emit(writes,&n,0x74,w->period&255); emit(writes,&n,0x75,high); }
        static const uint8_t tables[2][16]={
            {0,0,96,96,96,96,64,64,64,0,0,0,0,0,0,0},
            {0,0,96,96,96,96,64,64,64,64,128,128,128,0,0,0}
        };
        if (!(w->profile==MP2K_WAVE_GUILTY_GEAR && e->stage==RELEASE)) {
            w->code=tables[w->profile][e->level];
            emit(writes,&n,0x73,w->code);
        }
        if (w->on) { emit(writes,&n,0x70,128); emit(writes,&n,0x75,high); }
    }
    w->tick=(w->tick+1)%15; w->on=w->off=0;
    return n;
}

void mp2k_wave_render(mp2k_wave *w, float *mono, uint32_t frames) {
    if (!w || !mono) return;
    double step=2097152.0/(2048-(w->period&2047))/w->rate;
    for (uint32_t i=0;i<frames;i++) {
        if (w->env.stage==IDLE) { mono[i]=0; continue; }
        unsigned pos=(unsigned)w->phase;
        unsigned sample=(w->ram[pos/2]>>(pos%2?0:4))&15;
        w->phase+=step;
        w->phase-=32*(unsigned)(w->phase/32);
        // SkyEmu's observed digital output uses NR32 bits 5 and 6.
        unsigned gain=(w->code>>5)&3;
        mono[i]=gain ? ((int)(sample>>(gain-1))-(8>>(gain-1)))/8.0f : 0;
    }
}
