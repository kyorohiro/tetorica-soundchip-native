// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mea8000.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const unsigned f1[] = {150,162,174,188,202,217,233,250,267,286,305,325,346,368,391,415,
    440,466,494,523,554,587,622,659,698,740,784,830,880,932,988,1047};
static const unsigned f2[] = {440,466,494,523,554,587,622,659,698,740,784,830,880,932,988,1047,
    1100,1179,1254,1337,1428,1528,1639,1761,1897,2047,2214,2400,2609,2842,3105,3400};
static const unsigned f3[] = {1179,1337,1528,1761,2047,2400,2842,3400};
static const unsigned bandwidth[] = {726,309,125,50};
static const unsigned level[] = {0,8,11,16,22,31,44,62,88,125,177,250,354,500,707,1000};
static const double pi = 3.14159265358979323846;

typedef struct {
    unsigned hz[4], bw[4], length;
    int glide, noise;
    double amplitude;
} frame;

struct mea8000 {
    uint8_t *bytes;
    uint32_t count, index, random;
    unsigned position;
    int active;
    frame previous, target;
    double phase, pitch, start_pitch, z1[4], z2[4];
};

static frame decode(const uint8_t *b) {
    frame f;
    f.hz[0]=f1[b[2]>>3]; f.hz[1]=f2[b[1]&31]; f.hz[2]=f3[b[1]>>5]; f.hz[3]=3500;
    for (unsigned k=0;k<4;++k) f.bw[k]=bandwidth[(b[0]>>(6-2*k)) & 3];
    f.amplitude=level[((b[2]&7)<<1) | (b[3]>>7)] / 1000.0;
    int delta=b[3]&31;
    f.noise=delta==16;
    int duration=1<<((b[3]>>5)&3);
    f.glide=(f.noise ? 0 : delta>16 ? delta-32 : delta)*duration;
    f.length=64u*duration;
    return f;
}

mea8000 *mea8000_create(void) {
    mea8000 *v=calloc(1,sizeof *v);
    if (v) v->random=1;
    return v;
}
void mea8000_destroy(mea8000 *v) {
    if (v) { free(v->bytes); free(v); }
}
int mea8000_set_frames(mea8000 *v,const uint8_t *bytes,uint32_t count) {
    if (!v || !bytes || !count || SIZE_MAX/count<4) return 0;
    size_t size=(size_t)count*4;
    uint8_t *copy=malloc(size);
    if (!copy) return 0;
    memcpy(copy,bytes,size);
    free(v->bytes);
    v->bytes=copy; v->count=count;
    return 1;
}
static void begin_frame(mea8000 *v,int prior_glide) {
    v->target=decode(v->bytes+(size_t)v->index*4);
    v->position=0; v->start_pitch=v->pitch;
    v->pitch=fmax(0,v->pitch+v->target.glide-prior_glide);
}
void mea8000_start(mea8000 *v,uint8_t pitch) {
    if (!v || !v->count) return;
    memset(v->z1,0,sizeof v->z1); memset(v->z2,0,sizeof v->z2);
    v->index=0; v->phase=0; v->pitch=pitch*2; v->active=1;
    begin_frame(v,0);
    v->previous=v->target; v->previous.amplitude=0;
}
void mea8000_stop(mea8000 *v) { if (v) v->active=0; }
void mea8000_seed_noise(mea8000 *v,uint32_t seed) { if (v) v->random=seed ? seed : 1; }
static double lerp(double a,double b,double t) { return a+(b-a)*t; }
void mea8000_render(mea8000 *v,float *out,uint32_t samples) {
    if (!v || !out) return;
    for (uint32_t i=0;i<samples;++i) {
        if (!v->active) { out[i]=0; continue; }
        if (v->position==v->target.length) {
            int sustain=v->index>=v->count-1;
            v->previous=v->target;
            v->index=sustain ? v->count-1 : v->index+1;
            begin_frame(v,sustain ? v->previous.glide : 0);
        }
        double t=(double)++v->position/v->target.length;
        v->phase+=lerp(v->start_pitch,v->pitch,t)/8000;
        v->phase-=floor(v->phase);
        double signal=v->phase*2-1;
        if (v->target.noise) {
            uint32_t x=v->random;
            x^=x<<13; x^=x>>17; x^=x<<5; v->random=x;
            signal=x/2147483648.0-1;
        }
        signal*=lerp(v->previous.amplitude,v->target.amplitude,t)*0.12;
        for (unsigned k=0;k<4;++k) {
            double hz=lerp(v->previous.hz[k],v->target.hz[k],t);
            double bw=lerp(v->previous.bw[k],v->target.bw[k],t);
            double r=exp(-pi*bw/8000);
            signal+=2*r*cos(2*pi*hz/8000)*v->z1[k]-r*r*v->z2[k];
            v->z2[k]=v->z1[k]; v->z1[k]=signal;
        }
        out[i]=(float)fmax(-1,fmin(1,signal));
    }
}
