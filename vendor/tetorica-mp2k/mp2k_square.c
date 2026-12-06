// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_square.h"
#include <stdlib.h>

enum stage { IDLE, ATTACK, DECAY, SUSTAIN, RELEASE };
struct mp2k_square {
    unsigned channel, rate, frame, duty, period, peak;
    unsigned attack, decay, sustain, release, level, remaining;
    enum stage stage;
    unsigned next_duty, next_period, pending_on, pending_off, hardware_level, envelope, timer, clock;
    double phase;
};

mp2k_square *mp2k_square_create(unsigned channel, unsigned sample_rate) {
    if ((channel != 1 && channel != 2) || sample_rate < 64 || sample_rate > 768000) return NULL;
    mp2k_square *s = calloc(1,sizeof(*s));
    if (s) { s->channel = channel; s->rate = sample_rate; }
    return s;
}
void mp2k_square_destroy(mp2k_square *s) { free(s); }

static unsigned key_period(unsigned key) {
    static const unsigned divisors[] = {2004,1891,1785,1685,1591,1501,1417,1337,1262,1192,1125,1062};
    if (key < 2) return 2016;
    if (key < 5) return 1922;
    if (key < 12 || key == 89 || key >= 94) return 44;
    if (key >= 24 && key < 28) return 0;
    unsigned steps = key < 24 ? key-12 : key < 36 ? key-16 : key-36;
    unsigned divisor = 1u << (steps/12);
    return 2048 - (divisors[steps%12] + divisor-1)/divisor;
}

int mp2k_square_key_on(mp2k_square *s, unsigned key, unsigned duty, unsigned peak,
    unsigned attack, unsigned decay, unsigned sustain, unsigned release) {
    if (!s || key > 127 || duty > 3 || peak > 15 || attack > 7 || decay > 7 ||
        sustain > 15 || release > 7) return 0;
    s->next_period=key_period(key); s->next_duty=duty; s->peak=peak;
    s->attack=attack; s->decay=decay; s->sustain=sustain; s->release=release;
    s->pending_on=1; s->pending_off=0;
    return 1;
}
void mp2k_square_key_off(mp2k_square *s) { if (s) s->pending_off=1; }

static unsigned sustain_level(const mp2k_square *s) { return (s->peak*s->sustain+15)/16; }
static void enter_sustain(mp2k_square *s) {
    s->stage=s->sustain ? SUSTAIN : IDLE;
    s->level=sustain_level(s); s->remaining=0;
}
static void enter_decay(mp2k_square *s) {
    s->stage=DECAY; s->level=s->peak; s->remaining=s->decay;
    if (!s->decay) enter_sustain(s);
}
static unsigned advance_level(mp2k_square *s) {
    if (!s->remaining || --s->remaining) return 0;
    if (s->stage==ATTACK) {
        s->remaining=s->attack;
        if (++s->level < s->peak) return 0;
        enter_decay(s);
    } else if (s->stage==DECAY) {
        s->remaining=s->decay;
        if (s->level > sustain_level(s)+1) { --s->level; return 0; }
        enter_sustain(s);
    } else {
        s->remaining=s->release;
        if (--s->level) return 0;
        s->stage=IDLE; s->remaining=0;
    }
    return 1;
}

static void emit(uint8_t *buffer, unsigned *n, unsigned addr, unsigned byte) {
    buffer[2*(*n)] = (uint8_t)addr;
    buffer[2*(*n)+1] = (uint8_t)byte;
    ++*n;
}

unsigned mp2k_square_tick(mp2k_square *s, uint8_t writes[12]) {
    if (!s || !writes) return 0;
    unsigned n=0, changed=s->pending_on;
    unsigned duty=s->channel==1 ? 2 : 8, lo=s->channel==1 ? 4 : 12;
    if (s->pending_on) {
        s->duty=s->next_duty; s->period=s->next_period;
        if (s->channel==1) emit(writes,&n,0,8);
        emit(writes,&n,duty,s->duty<<6);
        emit(writes,&n,lo,s->period&255);
        emit(writes,&n,lo+1,s->period>>8);
        if (s->attack) { s->stage=ATTACK; s->level=0; s->remaining=s->attack; }
        else enter_decay(s);
    }
    if (s->pending_off && s->stage!=IDLE && s->stage!=RELEASE) {
        if (s->release && s->level) { s->stage=RELEASE; s->remaining=s->release; }
        else { s->stage=IDLE; s->level=0; s->remaining=0; }
        changed=1;
    }
    unsigned ticks = !changed + (s->frame==14);
    while (ticks--) changed |= advance_level(s);
    if (changed) {
        unsigned speed=s->stage==ATTACK ? s->attack : s->stage==DECAY ? s->decay :
            s->stage==RELEASE ? s->release : 0;
        unsigned up=s->stage==ATTACK || s->stage==SUSTAIN || s->stage==IDLE;
        s->envelope=(s->level<<4)|(up<<3)|speed;
        emit(writes,&n,duty+1,s->envelope);
        emit(writes,&n,lo+1,128|(s->stage==IDLE ? 0 : s->period>>8));
        s->phase=0; s->hardware_level=s->level; s->timer=1;
    }
    s->pending_off=s->pending_on=0;
    s->frame=(s->frame+1)%15;
    return n;
}

void mp2k_square_render(mp2k_square *s, float *samples, uint32_t count) {
    if (!s || !samples) return;
    static const double widths[]={0.125,0.25,0.5,0.75};
    double width=widths[s->duty], step=131072.0/(2048-s->period)/s->rate;
    for (uint32_t i=0;i<count;i++) {
        s->clock+=64;
        if (s->clock>=s->rate) {
            s->clock-=s->rate;
            if ((s->envelope&7) && --s->timer==0) {
                s->timer=s->envelope&7;
                if ((s->envelope&8) && s->hardware_level<15) ++s->hardware_level;
                if (!(s->envelope&8) && s->hardware_level) --s->hardware_level;
            }
        }
        double end=s->phase+step;
        unsigned cycles=(unsigned)end;
        double fraction=end-cycles;
        double low=cycles*width+(fraction<width ? fraction : width)-(s->phase<width ? s->phase : width);
        samples[i]=(float)((1-2*low/step)*s->hardware_level/15);
        s->phase=fraction;
    }
}
