// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_tracks.h"
#include "tetorica/mp2k_square.h"
#include "tetorica/mp2k_noise.h"
#include "tetorica/mp2k_pcm.h"
#include "tetorica/mp2k_wave.h"
#include "mp2k_psg_internal.h"
#include <stdlib.h>
#include <string.h>

enum { KEY_SPLIT=0x40, DRUM_KIT=0x80 };
struct program {
    unsigned type,shape,a,d,s,r;
    const int8_t *wave;
    uint32_t length,loop,identity;
    unsigned sweep;
    uint32_t rate1024;
    unsigned root_key;
    union { uint8_t ram[16]; struct { uint8_t programs[128], pitches[128], pan[128], apply_psg_pan; } map; };
};
enum gate_state { GATE_IDLE, GATE_HELD, GATE_RELEASE };
struct pitch_source { uint32_t rate1024; unsigned root_key,play_key; };
struct bend_control { int bend; unsigned range; };
struct pitch_lfo { unsigned speed,depth,phase,running; int offset; };
struct note_echo { uint8_t level,updates; };
struct track_gain { uint8_t volume,pan; };
struct owner { unsigned track,key,state,priority,tag; };
struct mp2k_tracks {
    struct program bank[2][128];
    unsigned group[2];
    unsigned psg_route,psg_velocity[4],psg_play_key[4],psg_pan[4];
    struct track_gain psg_gain[2][16];
    struct pitch_lfo lfo[2][16],psg_lfo[2][16];
    struct { unsigned target,delay,remaining; } modulation[2][16];
    unsigned frames_left,reverb_depth,pcm_master;
    mp2k_pcm_reverb *reverb;
    struct { int shift,tune; } transpose[2][16];
    struct bend_control psg_bend[2][16];
    struct bend_control bend[2][16];
    struct pitch_source source[12];
    struct track_gain gain[2][16];
    struct note_echo echo[2][16];
    uint8_t velocity[12],pcm_pan[12];
    unsigned selection[2][16], slots, frames;
    mp2k_pcm_reader *readers[12];
    mp2k_pcm_channel *channels[12];
    uint32_t track_order[12];
    uint8_t pcm_priorities[12];
    struct owner pcm[12],psg[4];
    mp2k_square *square,*square1;
    mp2k_wave *wave;
    mp2k_noise *noise;
};

mp2k_tracks *mp2k_tracks_create(unsigned profile,unsigned frames,unsigned rate,unsigned slots) {
    if (!slots || slots>12 || !frames) return NULL;
    mp2k_tracks *p=calloc(1,sizeof(*p));
    if (!p) return NULL;
    for (unsigned slot=0;slot<2;slot++) for (unsigned track=0;track<16;track++) {
        p->psg_bend[slot][track].range=p->bend[slot][track].range=2;
        p->psg_gain[slot][track]=p->gain[slot][track]=(struct track_gain){127,64};
    }
    p->frames=frames; p->slots=slots; p->pcm_master=15;
    p->reverb=mp2k_pcm_reverb_create(frames);
    p->square=mp2k_square_create(2,rate);
    p->square1=mp2k_square_create(1,rate);
    p->wave=mp2k_wave_create(profile,rate);
    p->noise=mp2k_noise_create(profile,rate);
    if (!p->square || !p->square1 || !p->wave || !p->noise) { mp2k_tracks_destroy(p); return NULL; }
    return p;
}
void mp2k_tracks_destroy(mp2k_tracks *p) {
    if (!p) return;
    for (unsigned i=0;i<p->slots;i++) {
        mp2k_pcm_channel_destroy(p->channels[i]);
        mp2k_pcm_reader_destroy(p->readers[i]);
    }
    mp2k_pcm_reverb_destroy(p->reverb);
    mp2k_square_destroy(p->square1); mp2k_wave_destroy(p->wave);
    mp2k_square_destroy(p->square); mp2k_noise_destroy(p->noise); free(p);
}
int mp2k_tracks_pcm_program(mp2k_tracks *p,unsigned id,const int8_t *wave,uint32_t len,uint32_t loop,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    return mp2k_tracks_group_pcm_program(p,0,id,wave,len,loop,a,d,s,r);
}
int mp2k_tracks_group_pcm_program(mp2k_tracks *p,unsigned group,unsigned id,const int8_t *wave,uint32_t len,uint32_t loop,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    if (!p || group>=2 || id>=128 || !wave || !len || len==UINT32_MAX || (loop!=MP2K_PCM_ONESHOT && loop>=len) || (a|d|s|r)>255) return 0;
    p->bank[group][id]=(struct program){.type=8,.a=a,.d=d,.s=s,.r=r,.wave=wave,.length=len,.loop=loop};
    return 1;
}
// Coefficients observed for the driver's mixer update lengths.
static unsigned rate_coefficient(unsigned frames) {
    static const unsigned modes[][2]={
        {96,1463},{132,1064},{176,798},{224,627},{264,532},{304,462},
        {352,399},{448,313},{528,266},{608,231},{672,209},{704,200}
    };
    for (unsigned i=0;i<sizeof(modes)/sizeof(modes[0]);i++)
        if (modes[i][0]==frames) return modes[i][1];
    return 0;
}
int mp2k_tracks_group_pitched_pcm_program(mp2k_tracks *p,unsigned group,unsigned id,
    const int8_t *wave,uint32_t len,uint32_t loop,uint32_t rate1024,unsigned root_key,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    if (!p || !rate1024 || root_key>127 || !rate_coefficient(p->frames)) return 0;
    if (!mp2k_tracks_group_pcm_program(p,group,id,wave,len,loop,a,d,s,r)) return 0;
    p->bank[group][id].rate1024=rate1024;
    p->bank[group][id].root_key=root_key;
    return 1;
}
static uint64_t semitone_ratio(int semitone) {
    // floor(2^(n/12) * 2^36), n=0..11. Shift to the Q22 ratio for this octave.
    static const uint64_t semitones[12]={
        UINT64_C(68719476736),UINT64_C(72805749465),UINT64_C(77135004615),
        UINT64_C(81721690673),UINT64_C(86581115277),UINT64_C(91729496304),
        UINT64_C(97184015999),UINT64_C(102962878312),UINT64_C(109085369661),
        UINT64_C(115571923290),UINT64_C(122444187470),UINT64_C(129725097744)
    };
    // Offset by 40 octaves to keep the remainder nonnegative.
    unsigned biased=(unsigned)(semitone+480);
    int shift=14-((int)(biased/12)-40);
    uint64_t value=semitones[biased%12];
    return shift>=0 ? value>>shift : value<<(-shift);
}
static uint32_t pcm_step(struct pitch_source source,struct bend_control control,int modulation,unsigned frames) {
    if (!source.rate1024) return MP2K_PCM_FIXED_STEP;
    int offset=((int)source.play_key-(int)source.root_key)*64 + control.bend*(int)control.range + modulation;
    int lower=offset>=0 ? offset/64 : -((63-offset)/64);
    unsigned fraction=(unsigned)(offset-lower*64);
    uint64_t ratio=semitone_ratio(lower);
    if (fraction) ratio+=(semitone_ratio(lower+1)-ratio)*fraction/64;
    // Header units are 1/1024 Hz. Split the product to avoid overflowing 64 bits.
    uint64_t hz=(ratio>>32)*source.rate1024+(((uint64_t)(uint32_t)ratio*source.rate1024)>>32);
    return (uint32_t)hz*rate_coefficient(frames);
}
static int track_transpose(const mp2k_tracks *p,unsigned slot,unsigned track) {
    return 64*p->transpose[slot][track].shift+p->transpose[slot][track].tune;
}
static void update_track_pitch(mp2k_tracks *p,unsigned slot,unsigned track) {
    for (unsigned i=0;i<p->slots;i++) {
        const struct owner *owner=&p->pcm[i];
        if (owner->track!=slot*16+track || !p->source[i].rate1024 ||
            mp2k_pcm_channel_stage(p->channels[i])==MP2K_PCM_IDLE) continue;
        uint32_t step=pcm_step(p->source[i],p->bend[slot][track],track_transpose(p,slot,track)+(p->modulation[slot][track].target?0:p->lfo[slot][track].offset),p->frames);
        mp2k_pcm_reader_set_step(p->readers[i],step);
    }
}
int mp2k_tracks_player_pcm_bend(mp2k_tracks *p,unsigned slot,unsigned track,int bend,unsigned range) {
    if (!p || slot>=2 || track>=16 || bend < -64 || bend>63 || range>127) return 0;
    struct bend_control control={bend,range};
    p->bend[slot][track]=control;
    update_track_pitch(p,slot,track);
    return 1;
}
static void apply_pcm_gain(mp2k_tracks *p,unsigned i);
static void update_pcm_modulation(mp2k_tracks *p,unsigned slot,unsigned track) {
    update_track_pitch(p,slot,track);
    for (unsigned i=0;i<p->slots;i++)
        if (p->channels[i] && p->pcm[i].track==slot*16+track) apply_pcm_gain(p,i);
}
static int configure_pcm_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth,unsigned target,unsigned delay);
enum { LFO_PITCH, LFO_VOLUME, LFO_PAN };
int mp2k_tracks_player_pcm_volume_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth,unsigned delay) {
    return configure_pcm_lfo(p,slot,track,speed,depth,LFO_VOLUME,delay);
}
int mp2k_tracks_player_pcm_pan_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth,unsigned delay) {
    return configure_pcm_lfo(p,slot,track,speed,depth,LFO_PAN,delay);
}
int mp2k_tracks_player_pcm_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth) {
    return configure_pcm_lfo(p,slot,track,speed,depth,LFO_PITCH,0);
}
static int configure_pcm_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth,unsigned target,unsigned delay) {
    if (!p || slot>=2 || track>=16 || (speed|depth|delay)>127) return 0;
    int changed=p->modulation[slot][track].target!=target;
    p->modulation[slot][track].target=target;
    p->modulation[slot][track].delay=delay;
    struct pitch_lfo *lfo=&p->lfo[slot][track];
    lfo->speed=speed; lfo->depth=depth;
    if (target && !lfo->running) {
        for (unsigned i=0;i<p->slots;i++)
            if (p->pcm[i].track==slot*16+track && p->channels[i] &&
                mp2k_pcm_channel_stage(p->channels[i])!=MP2K_PCM_IDLE) lfo->running=1;
    }
    if (!depth || changed) {
        lfo->phase=0; lfo->offset=0;
        p->modulation[slot][track].remaining=0;
        update_pcm_modulation(p,slot,track);
    }
    return 1;
}
static int step_lfo(struct pitch_lfo *lfo) {
    if (!lfo->running || !lfo->speed || !lfo->depth) return 0;
    lfo->phase=(lfo->phase+lfo->speed)&255;
    int phase=(int)lfo->phase;
    int triangle=phase<64 ? phase : phase<192 ? 128-phase : phase-256;
    int product=triangle*(int)lfo->depth;
    int offset=4*(product>=0 ? product/64 : -((63-product)/64));
    if (offset==lfo->offset) return 0;
    lfo->offset=offset;
    return 1;
}
static void advance_lfos(mp2k_tracks *p) {
    for (unsigned slot=0;slot<2;slot++) for (unsigned track=0;track<16;track++) {
        struct pitch_lfo *lfo=&p->lfo[slot][track];
        if (p->modulation[slot][track].remaining) {
            --p->modulation[slot][track].remaining;
            continue;
        }
        if (step_lfo(lfo)) {
            if (p->modulation[slot][track].target) {
                for (unsigned i=0;i<p->slots;i++)
                    if (p->channels[i] && p->pcm[i].track==slot*16+track) apply_pcm_gain(p,i);
            } else update_track_pitch(p,slot,track);
        }
    }
}
int mp2k_tracks_psg_program(mp2k_tracks *p,unsigned id,unsigned type,unsigned shape,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    return mp2k_tracks_group_psg_program(p,0,id,type,shape,a,d,s,r);
}
int mp2k_tracks_group_psg_program(mp2k_tracks *p,unsigned group,unsigned id,unsigned type,unsigned shape,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    if (!p || group>=2 || id>=128 || a>7 || d>7 || s>15 || r>7) return 0;
    if (!(type==2 && shape<=3) && !(type==4 && (shape==7 || shape==15))) return 0;
    p->bank[group][id]=(struct program){.type=type,.shape=shape,.a=a,.d=d,.s=s,.r=r};
    return 1;
}
int mp2k_tracks_square1_program(mp2k_tracks *p,unsigned id,unsigned duty,unsigned sweep,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    return mp2k_tracks_group_square1_program(p,0,id,duty,sweep,a,d,s,r);
}
int mp2k_tracks_group_square1_program(mp2k_tracks *p,unsigned group,unsigned id,unsigned duty,unsigned sweep,
    unsigned a,unsigned d,unsigned s,unsigned r) {
    if (!p || group>=2 || id>=128 || duty>3 || sweep>255 || a>7 || d>7 || s>15 || r>7) return 0;
    p->bank[group][id]=(struct program){.type=1,.shape=duty,.sweep=sweep,.a=a,.d=d,.s=s,.r=r};
    return 1;
}
int mp2k_tracks_wave_program(mp2k_tracks *p,unsigned id,uint32_t identity,const uint8_t packed[16],
    unsigned a,unsigned d,unsigned s,unsigned r) {
    return mp2k_tracks_group_wave_program(p,0,id,identity,packed,a,d,s,r);
}
int mp2k_tracks_group_wave_program(mp2k_tracks *p,unsigned group,unsigned id,uint32_t identity,const uint8_t packed[16],
    unsigned a,unsigned d,unsigned s,unsigned r) {
    if (!p || group>=2 || id>=128 || !packed || a>7 || d>7 || s>15 || r>7) return 0;
    p->bank[group][id]=(struct program){.type=3,.identity=identity,.a=a,.d=d,.s=s,.r=r};
    memcpy(p->bank[group][id].ram,packed,16);
    return 1;
}
static int set_mapping(mp2k_tracks *p,unsigned group,unsigned id,const uint8_t map[128],const uint8_t *pitches,const uint8_t *pcm_pan) {
    if (!p || group>=2 || id>=128 || !map) return 0;
    for (unsigned i=0;i<128;i++) {
        unsigned child=map[i];
        if (child==255) continue;
        if (child>=128 || child==id || !p->bank[group][child].type || p->bank[group][child].type>=KEY_SPLIT || (pitches && pitches[i]>127)) return 0;
    }
    struct program *split=&p->bank[group][id];
    split->type=pitches ? DRUM_KIT : KEY_SPLIT;
    if (pitches) memcpy(split->map.pitches,pitches,128);
    split->map.apply_psg_pan=0;
    if (pcm_pan) memcpy(split->map.pan,pcm_pan,128);
    else memset(split->map.pan,0,128);
    memcpy(split->map.programs,map,128);
    return 1;
}

int mp2k_tracks_group_key_split(mp2k_tracks *p,unsigned group,unsigned id,const uint8_t map[128]) {
    return set_mapping(p,group,id,map,NULL,NULL);
}
int mp2k_tracks_group_drum_kit(mp2k_tracks *p,unsigned group,unsigned id,const uint8_t map[128],const uint8_t pitches[128]) {
    return pitches && set_mapping(p,group,id,map,pitches,NULL);
}

int mp2k_tracks_group_drum_kit_pcm_pan(mp2k_tracks *p,unsigned group,unsigned id,
    const uint8_t map[128],const uint8_t pitches[128],const uint8_t pan[128]) {
    return pitches && pan && set_mapping(p,group,id,map,pitches,pan);
}

int mp2k_tracks_group_drum_kit_pan(mp2k_tracks *p,unsigned group,unsigned id,
    const uint8_t map[128],const uint8_t pitches[128],const uint8_t pan[128]) {
    if (!mp2k_tracks_group_drum_kit_pcm_pan(p,group,id,map,pitches,pan)) return 0;
    p->bank[group][id].map.apply_psg_pan=1;
    return 1;
}

static unsigned drum_pan(const mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,int psg) {
    const struct program *v=&p->bank[p->group[slot]][p->selection[slot][track]];
    if (v->type!=DRUM_KIT || (psg && !v->map.apply_psg_pan)) return 64;
    unsigned raw=v->map.pan[key];
    return raw & 128 ? raw & 127 : 64;
}

static const struct program *key_program(const mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,unsigned *pitch) {
    if (pitch) *pitch=key;
    const struct program *bank=p->bank[p->group[slot]];
    const struct program *program=&bank[p->selection[slot][track]];
    if (program->type==DRUM_KIT && pitch) *pitch=program->map.pitches[key];
    if (program->type<KEY_SPLIT) return program;
    unsigned child=program->map.programs[key];
    return child<128 ? &bank[child] : NULL;
}
int mp2k_tracks_player_set_group(mp2k_tracks *p,unsigned slot,unsigned group) {
    if (!p || slot>=2 || group>=2) return 0;
    p->group[slot]=group;
    return 1;
}
int mp2k_tracks_select(mp2k_tracks *p,unsigned track,unsigned id) {
    return mp2k_tracks_player_select(p,0,track,id);
}
int mp2k_tracks_player_select(mp2k_tracks *p,unsigned slot,unsigned track,unsigned id) {
    if (!p || slot>=2 || track>=16 || id>=128 || !p->bank[p->group[slot]][id].type) return 0;
    p->selection[slot][track]=id; return 1;
}
int mp2k_tracks_note_on(mp2k_tracks *p,unsigned track,unsigned key) {
    return mp2k_tracks_note_on_priority(p,track,key,0);
}
int mp2k_tracks_note_on_priority(mp2k_tracks *p,unsigned track,unsigned key,unsigned priority) {
    return mp2k_tracks_player_note_on(p,0,track,key,priority);
}
static int psg_note_on(mp2k_tracks *,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
static int pcm_note_on(mp2k_tracks *,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);

static int track_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,unsigned velocity,unsigned priority,unsigned tag) {
    if (!p || slot>=2 || track>=16 || key>127 || priority>255) return 0;
    unsigned play_key;
    const struct program *program=key_program(p,slot,track,key,&play_key);
    if (!program) return 0;
    if (program->type==8)
        return pcm_note_on(p,slot,track,key,play_key,velocity,priority,tag);
    struct track_gain gain=p->psg_gain[slot][track];
    return psg_note_on(p,slot,track,key,velocity,priority,gain.volume,gain.pan,tag);
}
int mp2k_tracks_player_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,unsigned priority) {
    return track_note_on(p,slot,track,key,127,priority,0);
}
unsigned mp2k_tracks_psg_route(const mp2k_tracks *p) { return p ? p->psg_route : 0; }

static struct psg_envelope *voice_env(mp2k_tracks *p,unsigned index) {
    if (index==0) return mp2k_square_env(p->square1);
    if (index==1) return mp2k_square_env(p->square);
    if (index==2) return mp2k_wave_env(p->wave);
    return mp2k_noise_env(p->noise);
}
static void set_target_gain(struct psg_envelope *target,unsigned velocity,unsigned volume,unsigned pan,unsigned note_pan) {
    // Track scaling truncates before velocity is applied, as in the PCM gain calculation.
    unsigned right=(((volume*(2*pan))>>7)*velocity*(2*note_pan))>>14 & 255;
    unsigned left=(((volume*(255-2*pan))>>7)*velocity*(255-2*note_pan))>>14 & 255;
    target->target_peak=(right+left)>>4;
    target->target_route=right>=2*left ? 1 : left>=2*right ? 16 : 17;
    target->managed=1;
}
int mp2k_tracks_player_psg_gain(mp2k_tracks *p,unsigned slot,unsigned track,unsigned volume,unsigned pan) {
    if (!p || slot>=2 || track>=16 || volume>127 || pan>127) return 0;
    p->psg_gain[slot][track]=(struct track_gain){(uint8_t)volume,(uint8_t)pan};
    for (unsigned i=0;i<4;i++) {
        if (p->psg[i].state==GATE_IDLE || p->psg[i].track!=slot*16+track) continue;
        struct psg_envelope *e=voice_env(p,i);
        set_target_gain(e,p->psg_velocity[i],volume,pan,p->psg_pan[i]);
        e->dirty=1;
    }
    return 1;
}
static void apply_psg_bend(mp2k_tracks *p,unsigned voice,unsigned key,struct bend_control control,int modulation) {
    int pitch=(int)key*64+control.bend*(int)control.range+modulation;
    if (pitch<0) pitch=0;
    if (pitch>127*64) pitch=127*64;
    unsigned lower=(unsigned)pitch/64,frac=(unsigned)pitch%64;
    if (voice==3) {
        mp2k_noise_track_key(p->noise,lower);
        return;
    }
    // AKLE interpolates raw divider endpoints before the APU masks its period.
    unsigned start=pitch_endpoint(lower),end=pitch_endpoint(lower==35?56:lower+1);
    unsigned period=(start*(64-frac)+end*frac)/64;
    if (voice==2) mp2k_wave_track_period(p->wave,period);
    else mp2k_square_track_period(voice==0?p->square1:p->square,period);
}

static void update_psg_pitch(mp2k_tracks *p,unsigned slot,unsigned track,int modulation) {
    for (unsigned i=0;i<4;i++) {
        const struct owner *owner=&p->psg[i];
        if (owner->state==GATE_IDLE || owner->track!=slot*16+track) continue;
        if (modulation && owner->state==GATE_RELEASE && !voice_env(p,i)->release) continue;
        apply_psg_bend(p,i,p->psg_play_key[i],p->psg_bend[slot][track],track_transpose(p,slot,track)+p->psg_lfo[slot][track].offset);
    }
}

int mp2k_tracks_player_transpose(mp2k_tracks *p,unsigned slot,unsigned track,int shift,int tune) {
    if (!p || slot>=2 || track>=16 || shift< -128 || shift>127 || tune< -64 || tune>63) return 0;
    p->transpose[slot][track].shift=shift;
    p->transpose[slot][track].tune=tune;
    update_track_pitch(p,slot,track);
    update_psg_pitch(p,slot,track,0);
    return 1;
}

int mp2k_tracks_player_psg_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth) {
    if (!p || slot>=2 || track>=16 || (speed|depth)>127) return 0;
    struct pitch_lfo *lfo=&p->psg_lfo[slot][track];
    lfo->speed=speed; lfo->depth=depth;
    if (!depth) {
        lfo->phase=0; lfo->offset=0;
        update_psg_pitch(p,slot,track,1);
    }
    return 1;
}
int mp2k_tracks_player_psg_bend(mp2k_tracks *p,unsigned slot,unsigned track,int bend,unsigned range) {
    if (!p || slot>=2 || track>=16 || bend< -64 || bend>63 || range>127) return 0;
    struct bend_control control={bend,range};
    p->psg_bend[slot][track]=control;
    update_psg_pitch(p,slot,track,0);
    return 1;
}
int mp2k_tracks_player_psg_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,
    unsigned velocity,unsigned priority,unsigned volume,unsigned pan) {
    return psg_note_on(p,slot,track,key,velocity,priority,volume,pan,0);
}
static int psg_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,
    unsigned velocity,unsigned priority,unsigned volume,unsigned pan,unsigned tag) {
    if (!p || slot>=2 || track>=16 || key>127 || velocity>127 || priority>255 || volume>127 || pan>127) return 0;
    unsigned play_key;
    const struct program *v=key_program(p,slot,track,key,&play_key);
    if (!v || v->type<1 || v->type>4) return 0;
    unsigned order=slot*16+track;
    struct owner owner={order,key,GATE_HELD,priority,tag};
    struct owner *held=&p->psg[v->type-1];
    if (held->state==GATE_HELD && order>=held->track &&
        (priority<held->priority || (priority==held->priority && order>held->track))) return 0;
    *held=owner;
    struct psg_envelope gain={0};
    unsigned note_pan=drum_pan(p,slot,track,key,1);
    set_target_gain(&gain,velocity,volume,pan,note_pan);
    unsigned peak=gain.target_peak,shift=v->type-1;
    p->psg_velocity[shift]=velocity;
    p->psg_pan[shift]=note_pan;
    p->psg_route=(p->psg_route & ~(17u<<shift)) | (gain.target_route<<shift);
    int ok;
    if (v->type==1) {
        mp2k_square_set_sweep(p->square1,v->sweep);
        ok=mp2k_square_key_on(p->square1,play_key,v->shape,peak,v->a,v->d,v->s,v->r);
    } else if (v->type==3) {
        mp2k_wave_select(p->wave,v->identity,v->ram);
        ok=mp2k_wave_key_on(p->wave,play_key,peak,v->a,v->d,v->s,v->r);
    } else if (v->type==2) {
        ok=mp2k_square_key_on(p->square,play_key,v->shape,peak,v->a,v->d,v->s,v->r);
    } else ok=mp2k_noise_key_on(p->noise,play_key,v->shape,peak,v->a,v->d,v->s,v->r);
    if (ok) {
        p->psg_lfo[slot][track].running=1;
        p->psg_play_key[shift]=play_key;
        apply_psg_bend(p,shift,play_key,p->psg_bend[slot][track],track_transpose(p,slot,track)+p->psg_lfo[slot][track].offset);
        set_target_gain(voice_env(p,shift),velocity,volume,pan,note_pan);
    }
    return ok;
}
int mp2k_tracks_player_pcm_pseudo_echo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned level,unsigned updates) {
    if (!p || slot>=2 || track>=16 || level>255 || updates>255) return 0;
    p->echo[slot][track]=(struct note_echo){(uint8_t)level,(uint8_t)updates};
    return 1;
}
static void apply_pcm_gain(mp2k_tracks *p,unsigned i) {
    unsigned owner=p->pcm[i].track;
    struct track_gain gain=p->gain[owner/16][owner%16];
    mp2k_pcm_channel_controls(p->channels[i],gain.volume,gain.pan,p->velocity[i],p->pcm_pan[i],p->pcm_master);
    int offset=p->lfo[owner/16][owner%16].offset/4;
    if (p->modulation[owner/16][owner%16].target==LFO_VOLUME)
        mp2k_pcm_channel_volume_offset(p->channels[i],offset);
    else if (p->modulation[owner/16][owner%16].target==LFO_PAN)
        mp2k_pcm_channel_pan_offset(p->channels[i],offset);
}
int mp2k_tracks_set_pcm_master(mp2k_tracks *p,unsigned master) {
    if (!p || master>15) return 0;
    p->pcm_master=master;
    for (unsigned i=0;i<p->slots;i++)
        if (p->channels[i]) apply_pcm_gain(p,i);
    return 1;
}
int mp2k_tracks_player_pcm_gain(mp2k_tracks *p,unsigned slot,unsigned track,unsigned volume,unsigned pan) {
    if (!p || slot>=2 || track>=16 || volume>127 || pan>127) return 0;
    p->gain[slot][track]=(struct track_gain){(uint8_t)volume,(uint8_t)pan};
    for (unsigned i=0;i<p->slots;i++) {
        if (p->channels[i] && p->pcm[i].track==slot*16+track)
            apply_pcm_gain(p,i);
    }
    return 1;
}
int mp2k_tracks_player_pcm_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,unsigned velocity,unsigned priority) {
    if (!p || slot>=2 || track>=16 || key>127) return 0;
    unsigned play_key;
    key_program(p,slot,track,key,&play_key);
    return mp2k_tracks_player_pcm_note_on_resolved(p,slot,track,key,play_key,velocity,priority);
}
int mp2k_tracks_player_pcm_note_on_resolved(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,
    unsigned play_key,unsigned velocity,unsigned priority) {
    return pcm_note_on(p,slot,track,key,play_key,velocity,priority,0);
}
static int pcm_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,
    unsigned play_key,unsigned velocity,unsigned priority,unsigned tag) {
    if (!p || slot>=2 || track>=16 || key>127 || play_key>127 || velocity>127 || priority>255) return 0;
    const struct program *v=key_program(p,slot,track,key,NULL);
    if (!v || v->type!=8) return 0;
    unsigned order=slot*16+track;
    int i=mp2k_pcm_choose_slot(p->channels,p->track_order,p->pcm_priorities,p->slots,order,priority);
    if (i<0) return 0;
    struct pitch_source source={v->rate1024,v->root_key,play_key};
    mp2k_pcm_reader *reader=mp2k_pcm_reader_create(v->wave,v->length+1,v->loop,v->length,pcm_step(source,p->bend[slot][track],track_transpose(p,slot,track)+(p->modulation[slot][track].target?0:p->lfo[slot][track].offset),p->frames));
    if (!reader) return 0;
    struct note_echo echo=p->echo[slot][track];
    mp2k_pcm_channel *channel=mp2k_pcm_channel_create_with_echo(reader,p->frames,v->a,v->d,v->s,v->r,echo.level,echo.updates);
    if (!channel) { mp2k_pcm_reader_destroy(reader); return 0; }
    mp2k_pcm_channel_destroy(p->channels[i]); mp2k_pcm_reader_destroy(p->readers[i]);
    p->channels[i]=channel; p->readers[i]=reader; p->track_order[i]=order; p->pcm[i]=(struct owner){order,key,GATE_HELD,priority,tag};
    p->velocity[i]=(uint8_t)velocity;
    p->pcm_pan[i]=drum_pan(p,slot,track,key,0);
    apply_pcm_gain(p,i);
    p->source[i]=source;
    if (p->modulation[slot][track].target) {
        unsigned delay=p->modulation[slot][track].delay;
        p->modulation[slot][track].remaining=delay;
        if (delay) {
            p->lfo[slot][track].phase=0;
            if (p->modulation[slot][track].target==LFO_VOLUME) {
                p->lfo[slot][track].offset=0;
                update_pcm_modulation(p,slot,track);
            }
        }
    }
    if (source.rate1024 || p->modulation[slot][track].target) p->lfo[slot][track].running=1;
    p->pcm_priorities[i]=(uint8_t)priority;
    return 1;
}
static int release(struct owner *owner,unsigned track,unsigned key,unsigned tag) {
    if (owner->state!=GATE_HELD || owner->track!=track || owner->key!=key || (tag && owner->tag!=tag)) return 0;
    owner->state=GATE_RELEASE;
    return 1;
}
void mp2k_tracks_note_off(mp2k_tracks *p,unsigned track,unsigned key) {
    mp2k_tracks_player_note_off(p,0,track,key);
}
static void release_key(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,unsigned tag) {
    if (!p || slot>=2 || track>=16 || key>127) return;
    unsigned order=slot*16+track;
    for (unsigned i=0;i<p->slots;i++)
        if (release(&p->pcm[i],order,key,tag)) mp2k_pcm_channel_key_off(p->channels[i]);
    if (release(&p->psg[0],order,key,tag)) mp2k_square_key_off(p->square1);
    if (release(&p->psg[2],order,key,tag)) mp2k_wave_key_off(p->wave);
    if (release(&p->psg[1],order,key,tag)) mp2k_square_key_off(p->square);
    if (release(&p->psg[3],order,key,tag)) mp2k_noise_key_off(p->noise);
}
void mp2k_tracks_player_note_off(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key) {
    release_key(p,slot,track,key,0);
}
unsigned mp2k_tracks_tick_all(mp2k_tracks *p,uint8_t writes[MP2K_TRACKS_WRITE_BYTES]) {
    if (!p || !writes) return 0;
    for (unsigned slot=0;slot<2;slot++) for (unsigned track=0;track<16;track++)
        if (step_lfo(&p->psg_lfo[slot][track])) update_psg_pitch(p,slot,track,1);
    unsigned count=mp2k_square_tick(p->square1,writes);
    count+=mp2k_square_tick(p->square,writes+count*2);
    for (unsigned i=0;i<count;i++) writes[i*2]+=0x60;
    count+=mp2k_wave_tick(p->wave,writes+2*count);
    count+=mp2k_noise_tick(p->noise,writes+2*count);
    if (mp2k_square_idle(p->square1)) p->psg[0].state=GATE_IDLE;
    if (mp2k_square_idle(p->square)) p->psg[1].state=GATE_IDLE;
    if (mp2k_wave_idle(p->wave)) p->psg[2].state=GATE_IDLE;
    if (mp2k_noise_idle(p->noise)) p->psg[3].state=GATE_IDLE;
    // Routing is latched when the driver writes the envelope/volume register.
    for (unsigned n=0;n<count;n++) {
        unsigned addr=writes[2*n];
        if (addr!=0x63 && addr!=0x69 && addr!=0x73 && addr!=0x79) continue;
        unsigned i=(addr-0x60)/8;
        if (p->psg[i].state==GATE_IDLE) continue;
        p->psg_route=(p->psg_route & ~(17u<<i)) | (voice_env(p,i)->sampled_route<<i);
    }
    return count;
}
int mp2k_tracks_psg_status(const mp2k_tracks *p,unsigned type,uint8_t status[4]) {
    if (!p || !status || type<1 || type>4) return 0;
    const struct owner *o=&p->psg[type-1];
    memset(status,0,4);
    if (o->state!=GATE_IDLE) {
        status[0]=o->state; status[1]=o->track%16; status[2]=o->key; status[3]=o->priority;
    }
    return 1;
}
int mp2k_tracks_player_psg_status(const mp2k_tracks *p,unsigned type,uint8_t status[5]) {
    uint8_t local[4];
    if (!status || !mp2k_tracks_psg_status(p,type,local)) return 0;
    status[0]=local[0];
    status[1]=local[0] ? p->psg[type-1].track/16 : 0;
    memcpy(status+2,local+1,3);
    return 1;
}
int mp2k_tracks_player_pcm_status(const mp2k_tracks *p,unsigned physical,uint8_t status[6]) {
    if (!p || !status || physical>=p->slots) return 0;
    memset(status,0,6);
    const mp2k_pcm_channel *ch=p->channels[physical];
    if (ch && mp2k_pcm_channel_stage(ch)!=MP2K_PCM_IDLE) {
        const struct owner *o=&p->pcm[physical];
        status[0]=o->state; status[1]=o->track/16; status[2]=o->track%16;
        status[3]=o->key; status[4]=o->priority; status[5]=mp2k_pcm_channel_level(ch);
    }
    return 1;
}
unsigned mp2k_tracks_tick(mp2k_tracks *p,uint8_t writes[24]) {
    if (!p || !writes) return 0;
    uint8_t all[MP2K_TRACKS_WRITE_BYTES];
    unsigned n=mp2k_tracks_tick_all(p,all), count=0;
    for (unsigned i=0;i<n;i++) {
        unsigned addr=all[2*i];
        if ((addr>=0x68 && addr<=0x6d) || (addr>=0x78 && addr<=0x7d)) {
            memcpy(writes+2*count,all+2*i,2); count++;
        }
    }
    return count;
}
unsigned mp2k_tracks_square1_period(const mp2k_tracks *p) {
    return p ? mp2k_square_period(p->square1) : 0;
}
int mp2k_tracks_set_reverb(mp2k_tracks *p,unsigned depth) {
    if (!p || depth>127 || (depth && !p->reverb)) return 0;
    p->reverb_depth=depth;
    return 1;
}
int mp2k_tracks_pcm_render(mp2k_tracks *p,unsigned frames,int8_t *a,int8_t *b) {
    if (!p) return 0;
    mp2k_pcm_channel *used[12];
    unsigned count=0;
    for (unsigned i=0;i<p->slots;i++) if (p->channels[i]) used[count++]=p->channels[i];
    if (frames && (!a || !b)) return 0;
    while (frames) {
        if (!p->frames_left) {
            advance_lfos(p);
            p->frames_left=p->frames;
        }
        unsigned n=frames<p->frames_left ? frames : p->frames_left;
        // Preserve the legacy same-buffer result (FIFO B) and retain both sides in history.
        int8_t scratch[128];
        int8_t *left=a;
        if (a==b && p->reverb) {
            left=scratch;
            if (n>sizeof(scratch)) n=sizeof(scratch);
        }
        if (!mp2k_pcm_channel_render(used,count,n,left,b)) return 0;
        if (p->reverb && !mp2k_pcm_reverb_process(p->reverb,p->reverb_depth,n,left,b)) return 0;
        frames-=n; p->frames_left-=n; a+=n; b+=n;
    }
    return 1;
}
void mp2k_tracks_psg_render(mp2k_tracks *p,unsigned frames,float *square,float *noise) {
    if (!p || !square || !noise) return;
    float discard[128];
    while (frames) {
        unsigned n=frames<128 ? frames : 128;
        mp2k_tracks_psg_render_all(p,n,discard,square,discard,noise);
        frames-=n; square+=n; noise+=n;
    }
}
void mp2k_tracks_psg_render_all(mp2k_tracks *p,unsigned frames,float *square1,float *square2,float *wave,float *noise) {
    if (!p || !square1 || !square2 || !wave || !noise) return;
    mp2k_square_render(p->square1,square1,frames);
    mp2k_square_render(p->square,square2,frames);
    mp2k_wave_render(p->wave,wave,frames);
    mp2k_noise_render(p->noise,noise,frames);
}

struct mp2k_sequence {
    mp2k_tracks *player;
    unsigned slot,tempo,initial_tempo,phase;
    uint64_t tick;
    size_t next,count,loop_first;
    uint64_t denominator,loop_remainder,shift_ticks,shift_remainder;
    uint32_t loop_ticks;
    uint64_t *fractions;
    uint8_t track_priority[16];
    mp2k_event events[];
};

static unsigned event_tag(const mp2k_event *e) {
    return e->reserved[0] | ((unsigned)e->reserved[1]<<8) | ((unsigned)e->reserved[2]<<16);
}

mp2k_sequence *mp2k_sequence_create(mp2k_tracks *p,unsigned slot,unsigned initial_tempo,
    const mp2k_event *events,size_t count) {
    if (!p || slot>=2 || !initial_tempo || initial_tempo>255 || (count && !events) ||
        count>(SIZE_MAX-sizeof(mp2k_sequence))/sizeof(mp2k_event)) return NULL;
    for (size_t i=0;i<count;i++) {
        const mp2k_event *e=&events[i];
        if (i && e->tick<events[i-1].tick) return NULL;
        if (e->kind==MP2K_TEMPO) {
            if (!e->value) return NULL;
        } else if (e->kind==MP2K_PCM_MASTER) {
            if (e->value>15) return NULL;
        } else if (e->kind==MP2K_REVERB) {
            if (e->value>127 || (e->value && !p->reverb)) return NULL;
        } else if (e->kind<MP2K_NOTE_ON || e->kind>MP2K_PCM_VOLUME_LFO ||
            e->track>=16 || (e->kind!=MP2K_KEYSH && e->kind!=MP2K_PRIO && e->kind!=MP2K_PCM_ECHO && e->value>127) || ((e->kind==MP2K_NOTE_ON || e->kind==MP2K_TAGGED_NOTE_ON) && e->velocity>127) ||
            ((e->kind==MP2K_TAGGED_NOTE_ON || e->kind==MP2K_TAGGED_NOTE_OFF) && !event_tag(e)) ||
            (e->kind>=MP2K_PCM_PAN_LFO && (e->velocity|e->priority)>127)) return NULL;
    }
    mp2k_sequence *seq=calloc(1,sizeof(*seq)+count*sizeof(*events));
    if (!seq) return NULL;
    seq->player=p; seq->slot=slot; seq->initial_tempo=seq->tempo=initial_tempo; seq->count=count;
    if (count) memcpy(seq->events,events,count*sizeof(*events));
    return seq;
}

int mp2k_sequence_set_loop(mp2k_sequence *seq,size_t first,uint32_t whole,uint64_t remainder,
        uint64_t denominator,const uint64_t *fractions,size_t count) {
    if (!seq || seq->tick || first>=seq->count || count!=seq->count-first || !whole ||
        !fractions || !denominator || denominator>UINT64_MAX/2 || remainder>=denominator ||
        seq->initial_tempo!=75 || count>SIZE_MAX/sizeof(*fractions)) return 0;
    for (size_t i=0;i<seq->count;i++) if (seq->events[i].kind==MP2K_TEMPO) return 0;
    uint64_t last_whole=0,last_fraction=0;
    for (size_t i=0;i<count;i++) {
        uint64_t tick=seq->events[first+i].tick,f=fractions[i];
        if (f>=denominator || (f && !tick)) return 0;
        tick-=f!=0;
        if (tick<last_whole || (tick==last_whole && f<last_fraction)) return 0;
        last_whole=tick;last_fraction=f;
    }
    uint64_t f=fractions[0]+remainder;
    uint64_t next_whole=(uint64_t)seq->events[first].tick-(fractions[0]!=0)+whole+f/denominator;
    if (next_whole<last_whole || (next_whole==last_whole && f%denominator<last_fraction)) return 0;
    uint64_t *copy=malloc(count*sizeof(*copy));
    if (!copy) return 0;
    memcpy(copy,fractions,count*sizeof(*copy));
    free(seq->fractions);seq->fractions=copy;
    seq->loop_first=first;seq->loop_ticks=whole;seq->loop_remainder=remainder;seq->denominator=denominator;
    return 1;
}

static uint64_t event_tick(const mp2k_sequence *seq) {
    uint64_t tick=seq->events[seq->next].tick+seq->shift_ticks;
    if (!seq->shift_remainder) return tick;
    uint64_t f=seq->fractions[seq->next-seq->loop_first];
    return tick+(!f || f+seq->shift_remainder>seq->denominator);
}

void mp2k_sequence_destroy(mp2k_sequence *seq) {
    if (seq) free(seq->fractions);
    free(seq);
}

void mp2k_sequence_restart(mp2k_sequence *seq) {
    if (!seq) return;
    mp2k_tracks *p=seq->player;
    unsigned slot=seq->slot;
    for (unsigned i=0;i<p->slots;i++) {
        if (!p->channels[i] || p->pcm[i].track/16!=slot) continue;
        mp2k_pcm_channel_destroy(p->channels[i]); p->channels[i]=NULL;
        mp2k_pcm_reader_destroy(p->readers[i]); p->readers[i]=NULL;
        p->pcm[i]=(struct owner){0};
    }
    for (unsigned i=0;i<4;i++) {
        if (p->psg[i].track/16!=slot || p->psg[i].state==GATE_IDLE) continue;
        if (i==0) mp2k_square_silence(p->square1);
        if (i==1) mp2k_square_silence(p->square);
        if (i==2) mp2k_wave_silence(p->wave);
        if (i==3) mp2k_noise_silence(p->noise);
        p->psg[i]=(struct owner){0};
        p->psg_route &= ~(17u<<i);
    }
    for (unsigned t=0;t<16;t++) {
        p->selection[slot][t]=0;
        p->gain[slot][t]=p->psg_gain[slot][t]=(struct track_gain){127,64};
        p->bend[slot][t]=p->psg_bend[slot][t]=(struct bend_control){0,2};
        memset(&p->modulation[slot][t],0,sizeof(p->modulation[slot][t]));
        p->lfo[slot][t]=p->psg_lfo[slot][t]=(struct pitch_lfo){0};
        p->transpose[slot][t].shift=p->transpose[slot][t].tune=0;
        p->echo[slot][t]=(struct note_echo){0};
    }
    seq->tempo=seq->initial_tempo;
    seq->shift_ticks=seq->shift_remainder=0;
    seq->tick=seq->phase=seq->next=0;
    memset(seq->track_priority,0,sizeof(seq->track_priority));
}

size_t mp2k_sequence_step(mp2k_sequence *seq) {
    if (!seq || seq->next==seq->count) return 0;
    size_t dispatched=0;
    seq->phase+=seq->tick ? 2*seq->tempo : 150;
    while (seq->phase>=150 && seq->next<seq->count) {
        seq->phase-=150;
        while (seq->next<seq->count && event_tick(seq)==seq->tick) {
            const mp2k_event *e=&seq->events[seq->next++];
            dispatched++;
            if (seq->next==seq->count && seq->fractions) {
                seq->next=seq->loop_first;
                seq->shift_remainder+=seq->loop_remainder;
                seq->shift_ticks+=seq->loop_ticks+seq->shift_remainder/seq->denominator;
                seq->shift_remainder%=seq->denominator;
            }
            if (e->kind==MP2K_TEMPO) seq->tempo=e->value;
            else if (e->kind==MP2K_PCM_MASTER) mp2k_tracks_set_pcm_master(seq->player,e->value);
            else if (e->kind==MP2K_REVERB) mp2k_tracks_set_reverb(seq->player,e->value);
            else if (e->kind==MP2K_KEYSH || e->kind==MP2K_TUNE) {
                int shift=seq->player->transpose[seq->slot][e->track].shift;
                int tune=seq->player->transpose[seq->slot][e->track].tune;
                if (e->kind==MP2K_KEYSH) shift=e->value<128?e->value:(int)e->value-256;
                else tune=(int)e->value-64;
                mp2k_tracks_player_transpose(seq->player,seq->slot,e->track,shift,tune);
            }
            else if (e->kind==MP2K_LFOS || e->kind==MP2K_MOD) {
                struct pitch_lfo *pcm=&seq->player->lfo[seq->slot][e->track];
                struct pitch_lfo *psg=&seq->player->psg_lfo[seq->slot][e->track];
                int speed=e->kind==MP2K_LFOS;
                mp2k_tracks_player_pcm_lfo(seq->player,seq->slot,e->track,
                    speed?e->value:pcm->speed,speed?pcm->depth:e->value);
                mp2k_tracks_player_psg_lfo(seq->player,seq->slot,e->track,
                    speed?e->value:psg->speed,speed?psg->depth:e->value);
            }
            else if (e->kind==MP2K_PCM_PAN_LFO || e->kind==MP2K_PCM_VOLUME_LFO) {
                configure_pcm_lfo(seq->player,seq->slot,e->track,e->value,e->velocity,
                    e->kind==MP2K_PCM_PAN_LFO?LFO_PAN:LFO_VOLUME,e->priority);
                mp2k_tracks_player_psg_lfo(seq->player,seq->slot,e->track,0,0);
            }
            else if (e->kind==MP2K_LFODL) {
                /* AKLE's captured pitch and FIFO traces are unchanged by this operand. */
            }
            else if (e->kind==MP2K_BEND || e->kind==MP2K_BENDR) {
                struct bend_control pcm=seq->player->bend[seq->slot][e->track];
                struct bend_control psg=seq->player->psg_bend[seq->slot][e->track];
                if (e->kind==MP2K_BEND) pcm.bend=psg.bend=(int)e->value-64;
                else pcm.range=psg.range=e->value;
                mp2k_tracks_player_pcm_bend(seq->player,seq->slot,e->track,pcm.bend,pcm.range);
                mp2k_tracks_player_psg_bend(seq->player,seq->slot,e->track,psg.bend,psg.range);
            }
            else if (e->kind==MP2K_VOL || e->kind==MP2K_PAN) {
                struct track_gain pcm=seq->player->gain[seq->slot][e->track];
                struct track_gain psg=seq->player->psg_gain[seq->slot][e->track];
                if (e->kind==MP2K_VOL) pcm.volume=psg.volume=e->value;
                else pcm.pan=psg.pan=e->value;
                mp2k_tracks_player_pcm_gain(seq->player,seq->slot,e->track,pcm.volume,pcm.pan);
                mp2k_tracks_player_psg_gain(seq->player,seq->slot,e->track,psg.volume,psg.pan);
            }
            else if (e->kind==MP2K_VOICE)
                mp2k_tracks_player_select(seq->player,seq->slot,e->track,e->value);
            else if (e->kind==MP2K_PCM_ECHO)
                mp2k_tracks_player_pcm_pseudo_echo(seq->player,seq->slot,e->track,e->value,e->velocity);
            else if (e->kind==MP2K_PRIO)
                seq->track_priority[e->track]=e->value;
            else if (e->kind==MP2K_NOTE_OFF || e->kind==MP2K_TAGGED_NOTE_OFF)
                release_key(seq->player,seq->slot,e->track,e->value,e->kind==MP2K_TAGGED_NOTE_OFF?event_tag(e):0);
            else {
                /* Both output paths follow the playing track, even before its first PSG note. */
                seq->player->lfo[seq->slot][e->track].running=1;
                seq->player->psg_lfo[seq->slot][e->track].running=1;
                track_note_on(seq->player,seq->slot,e->track,e->value,e->velocity,
                    (uint8_t)(e->priority+seq->track_priority[e->track]),e->kind==MP2K_TAGGED_NOTE_ON?event_tag(e):0);
            }
        }
        seq->tick++;
    }
    return dispatched;
}
