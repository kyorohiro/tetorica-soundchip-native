// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_tracks.h"
#include "tetorica/mp2k_square.h"
#include "tetorica/mp2k_noise.h"
#include "tetorica/mp2k_pcm.h"
#include <stdlib.h>

struct program {
    unsigned type,shape,a,d,s,r;
    const int8_t *wave;
    uint32_t length,loop;
};
struct owner { unsigned track,key,held; };
struct mp2k_tracks {
    struct program bank[128];
    unsigned selection[16], slots, frames;
    mp2k_pcm_reader *readers[12];
    mp2k_pcm_channel *channels[12];
    uint32_t track_order[12];
    struct owner pcm[12],square_owner,noise_owner;
    mp2k_square *square;
    mp2k_noise *noise;
};

mp2k_tracks *mp2k_tracks_create(unsigned profile,unsigned frames,unsigned rate,unsigned slots) {
    if (!slots || slots>12 || !frames) return NULL;
    mp2k_tracks *p=calloc(1,sizeof(*p));
    if (!p) return NULL;
    p->frames=frames; p->slots=slots;
    p->square=mp2k_square_create(2,rate);
    p->noise=mp2k_noise_create(profile,rate);
    if (!p->square || !p->noise) { mp2k_tracks_destroy(p); return NULL; }
    return p;
}
void mp2k_tracks_destroy(mp2k_tracks *p) {
    if (!p) return;
    for (unsigned i=0;i<p->slots;i++) {
        mp2k_pcm_channel_destroy(p->channels[i]);
        mp2k_pcm_reader_destroy(p->readers[i]);
    }
    mp2k_square_destroy(p->square); mp2k_noise_destroy(p->noise); free(p);
}
int mp2k_tracks_pcm_program(mp2k_tracks *p,unsigned id,const int8_t *wave,uint32_t len,uint32_t loop,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    if (!p || id>=128 || !wave || !len || len==UINT32_MAX || loop>=len || (a|d|s|r)>255) return 0;
    p->bank[id]=(struct program){1,0,a,d,s,r,wave,len,loop};
    return 1;
}
int mp2k_tracks_psg_program(mp2k_tracks *p,unsigned id,unsigned type,unsigned shape,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    if (!p || id>=128 || a>7 || d>7 || s>15 || r>7) return 0;
    if (!(type==2 && shape<=3) && !(type==4 && (shape==7 || shape==15))) return 0;
    p->bank[id]=(struct program){.type=type,.shape=shape,.a=a,.d=d,.s=s,.r=r};
    return 1;
}
int mp2k_tracks_select(mp2k_tracks *p,unsigned track,unsigned id) {
    if (!p || track>=16 || id>=128 || !p->bank[id].type) return 0;
    p->selection[track]=id; return 1;
}
int mp2k_tracks_note_on(mp2k_tracks *p,unsigned track,unsigned key) {
    if (!p || track>=16 || key>127) return 0;
    struct program v=p->bank[p->selection[track]];
    struct owner owner={track,key,1};
    if (v.type==2) {
        p->square_owner=owner;
        return mp2k_square_key_on(p->square,key,v.shape,15,v.a,v.d,v.s,v.r);
    }
    if (v.type==4) {
        p->noise_owner=owner;
        return mp2k_noise_key_on(p->noise,key,v.shape,15,v.a,v.d,v.s,v.r);
    }
    if (v.type!=1) return 0;
    const uint8_t priorities[12]={0};
    int i=mp2k_pcm_choose_slot(p->channels,p->track_order,priorities,p->slots,track,0);
    if (i<0) return 0;
    mp2k_pcm_reader *reader=mp2k_pcm_reader_create(v.wave,v.length+1,v.loop,v.length,MP2K_PCM_FIXED_STEP);
    if (!reader) return 0;
    mp2k_pcm_channel *channel=mp2k_pcm_channel_create(reader,p->frames,v.a,v.d,v.s,v.r);
    if (!channel) { mp2k_pcm_reader_destroy(reader); return 0; }
    mp2k_pcm_channel_destroy(p->channels[i]); mp2k_pcm_reader_destroy(p->readers[i]);
    p->channels[i]=channel; p->readers[i]=reader; p->track_order[i]=track; p->pcm[i]=owner;
    return 1;
}
static int release(struct owner *owner,unsigned track,unsigned key) {
    if (!owner->held || owner->track!=track || owner->key!=key) return 0;
    owner->held=0;
    return 1;
}
void mp2k_tracks_note_off(mp2k_tracks *p,unsigned track,unsigned key) {
    if (!p) return;
    for (unsigned i=0;i<p->slots;i++)
        if (release(&p->pcm[i],track,key)) mp2k_pcm_channel_key_off(p->channels[i]);
    if (release(&p->square_owner,track,key)) mp2k_square_key_off(p->square);
    if (release(&p->noise_owner,track,key)) mp2k_noise_key_off(p->noise);
}
unsigned mp2k_tracks_tick(mp2k_tracks *p,uint8_t writes[24]) {
    if (!p || !writes) return 0;
    unsigned count=mp2k_square_tick(p->square,writes);
    for (unsigned i=0;i<count;i++) writes[i*2]+=0x60;
    return count+mp2k_noise_tick(p->noise,writes+2*count);
}
int mp2k_tracks_pcm_render(mp2k_tracks *p,unsigned frames,int8_t *a,int8_t *b) {
    if (!p) return 0;
    mp2k_pcm_channel *used[12];
    unsigned count=0;
    for (unsigned i=0;i<p->slots;i++) if (p->channels[i]) used[count++]=p->channels[i];
    return mp2k_pcm_channel_render(used,count,frames,a,b);
}
void mp2k_tracks_psg_render(mp2k_tracks *p,unsigned frames,float *square,float *noise) {
    if (!p || !square || !noise) return;
    mp2k_square_render(p->square,square,frames); mp2k_noise_render(p->noise,noise,frames);
}
