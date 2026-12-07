// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_pcm.h"
#include "tetorica/mp2k_square.h"
#include "tetorica/mp2k_wave.h"
#include "tetorica/mp2k_noise.h"
#include "tetorica/mp2k_tracks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

// Binary wave on stdin, followed by two planar FIFO channels on stdout.
static int check_reader(char **argv) {
    int8_t wave[4096], a[6048], b[6048];
    size_t size = fread(wave,1,sizeof(wave),stdin);
    mp2k_pcm_reader *reader = mp2k_pcm_reader_create(wave,(uint32_t)size,
        (uint32_t)strtoul(argv[2],NULL,10),(uint32_t)size-1,(uint32_t)strtoul(argv[3],NULL,10));
    if (!reader) return 1;
    uint8_t ga = 125, gb = 123;
    int ok = mp2k_pcm_render(&reader,&ga,&gb,1,17,a,b) &&
        mp2k_pcm_render(&reader,&ga,&gb,1,6031,a+17,b+17) &&
        fwrite(a,1,sizeof(a),stdout)==sizeof(a) && fwrite(b,1,sizeof(b),stdout)==sizeof(b);
    mp2k_pcm_reader_destroy(reader);
    return ok ? 0 : 1;
}

// Replay a sequence of control writes and render requests from the parity test.
static int check_channel(int argc, char **argv) {
    int8_t wave[257], a[18000], b[18000];
    unsigned frames = argc == 10 ? (unsigned)atoi(argv[9]) : 6048;
    if (frames > sizeof(a)) return 1;
    if (fread(wave,1,sizeof(wave),stdin)!=sizeof(wave)) return 1;
    mp2k_pcm_reader *reader = mp2k_pcm_reader_create(wave,257,0,256,MP2K_PCM_FIXED_STEP);
    mp2k_pcm_channel *ch = mp2k_pcm_channel_create_with_echo(reader,argc==10 ? atoi(argv[8]) : 224,
        atoi(argv[2]),atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),
        argc==10 ? atoi(argv[6]) : 0, argc==10 ? atoi(argv[7]) : 0);
    unsigned cursor = 0, n, v, p, vel, drum, master;
    char op;
    int ok = ch != NULL;
    while (ok && scanf(" %c",&op)==1) {
        if (op=='C') ok = scanf("%u%u%u%u%u",&v,&p,&vel,&drum,&master)==5 &&
            mp2k_pcm_channel_controls(ch,v,p,vel,drum,master);
        else if (op=='S') ok = scanf("%u%u",&v,&p)==2 && mp2k_pcm_channel_stage(ch)==v &&
            (v==MP2K_PCM_IDLE || mp2k_pcm_channel_level(ch)==p);
        else if (op=='K') mp2k_pcm_channel_key_off(ch);
        else if (op=='R') {
            ok = scanf("%u",&n)==1 && n <= frames-cursor &&
                mp2k_pcm_channel_render(&ch,1,n,a+cursor,b+cursor);
            if (ok) cursor += n;
        } else ok = 0;
    }
    ok = ok && cursor==frames && fwrite(a,1,cursor,stdout)==cursor &&
        fwrite(b,1,cursor,stdout)==cursor;
    mp2k_pcm_channel_destroy(ch);
    mp2k_pcm_reader_destroy(reader);
    return ok ? 0 : 1;
}

// The table is kept by the caller, indexed by the SDK's allocation decisions.
static int check_allocation(unsigned limit, int echo) {
    if (!limit || limit > 12) return 1;
    int8_t wave[5] = {127,127,127,127,127}, a[5600], b[5600];
    mp2k_pcm_channel *channels[12] = {0}, *active[12];
    mp2k_pcm_reader *readers[12] = {0};
    uint8_t priorities[12] = {0};
    uint32_t tracks[12] = {0};
    unsigned keys[12] = {0}, cursor = 0;
    int ok = 1;
    char op;
    while (ok && scanf(" %c",&op)==1) {
        unsigned track, key, priority, velocity, n;
        int expected;
        if (op=='N') {
            if (scanf("%u%u%u%u%d",&track,&key,&priority,&velocity,&expected)!=5) { ok=0; break; }
            int slot = mp2k_pcm_choose_slot(channels,tracks,priorities,limit,track,priority);
            if (slot!=expected) { ok=0; break; }
            if (slot<0) continue;
            mp2k_pcm_channel_destroy(channels[slot]);
            mp2k_pcm_reader_destroy(readers[slot]);
            readers[slot] = mp2k_pcm_reader_create(wave,5,0,4,MP2K_PCM_FIXED_STEP);
            channels[slot] = mp2k_pcm_channel_create_with_echo(readers[slot],224,255,255,255,128,
                echo && track==2 ? 64 : 0,12);
            ok = mp2k_pcm_channel_controls(channels[slot],127,64,velocity,64,15);
            tracks[slot]=track; priorities[slot]=priority; keys[slot]=key;
        } else if (op=='K') {
            if (scanf("%u%u",&track,&key)!=2) { ok=0; break; }
            for (unsigned i=0;i<limit;i++)
                if (channels[i] && tracks[i]==track && keys[i]==key) {
                    mp2k_pcm_channel_key_off(channels[i]); break;
                }
        } else if (op=='R') {
            unsigned used=0;
            for (unsigned i=0;i<limit;i++) if (channels[i]) active[used++]=channels[i];
            ok = scanf("%u",&n)==1 && n<=sizeof(a)-cursor &&
                mp2k_pcm_channel_render(active,used,n,a+cursor,b+cursor);
            if (ok) cursor+=n;
        } else ok=0;
    }
    for (unsigned i=0;i<limit;i++) {
        mp2k_pcm_channel_destroy(channels[i]); mp2k_pcm_reader_destroy(readers[i]);
    }
    return !(ok && cursor==sizeof(a) && fwrite(a,1,cursor,stdout)==cursor && fwrite(b,1,cursor,stdout)==cursor);
}

// Each input block starts with "frames depth" and a newline, then A and B.
static int check_reverb(unsigned update_frames) {
    mp2k_pcm_reverb *r = mp2k_pcm_reverb_create(update_frames);
    if (!r) return 1;
    unsigned frames, depth;
    int ok = 1, fields;
    while (ok && (fields = scanf("%u %u", &frames, &depth)) != EOF) {
        if (fields != 2 || getchar() != '\n' || frames > 262144) { ok = 0; break; }
        int8_t *a = malloc(frames + 1), *b = malloc(frames + 1);
        ok = a && b && fread(a,1,frames,stdin) == frames && fread(b,1,frames,stdin) == frames &&
            mp2k_pcm_reverb_process(r,depth,frames,a,b) &&
            fwrite(a,1,frames,stdout) == frames && fwrite(b,1,frames,stdout) == frames;
        free(a);
        free(b);
    }
    mp2k_pcm_reverb_destroy(r);
    return ok ? 0 : 1;
}

static int check_square(char **argv) {
    unsigned channel=atoi(argv[2]), gate=atoi(argv[9]);
    mp2k_square *s=mp2k_square_create(channel,48000);
    if (!s) return 1;
    int ok=mp2k_square_key_on(s,atoi(argv[3]),atoi(argv[4]),15,atoi(argv[5]),
        atoi(argv[6]),atoi(argv[7]),atoi(argv[8]));
    unsigned rendered=0;
    for (unsigned frame=0; ok && frame<gate+96; frame++) {
        if (frame==gate) mp2k_square_key_off(s);
        uint8_t writes[12];
        unsigned count=mp2k_square_tick(s,writes);
        unsigned end=(unsigned)(((uint64_t)(frame+1)*280896*48000+8388608)/16777216);
        float samples[805];
        mp2k_square_render(s,samples,end-rendered);
        ok=putchar(count)!=EOF && fwrite(writes,2,count,stdout)==count;
        for (unsigned i=0;ok && i<end-rendered;i++) ok=putchar(1+(samples[i]>0)-(samples[i]<0))!=EOF;
        rendered=end;
    }
    mp2k_square_destroy(s);
    return ok ? 0 : 1;
}

// Replay driver updates at the audio sample containing the recorded CPU write.
static int check_sweep(unsigned raw) {
    mp2k_square *s=mp2k_square_create(1,48000);
    unsigned pos=0, at, period, expected;
    char op;
    int ok=mp2k_square_set_sweep(s,raw);
    while (ok && scanf("%u %c %u %u",&at,&op,&period,&expected)==4) {
        if (at<pos || expected>6) { ok=0; break; }
        while (pos<at) {
            float sample;
            mp2k_square_render(s,&sample,1);
            unsigned hzreg=mp2k_square_period(s);
            uint8_t state[4]={(uint8_t)hzreg,(uint8_t)(hzreg>>8),
                (uint8_t)mp2k_square_output_level(s),(uint8_t)(1+(sample>0)-(sample<0))};
            if (fwrite(state,1,4,stdout)!=4) { ok=0; break; }
            pos++;
        }
        if (op=='N') ok=mp2k_square_key_on(s,60,2,15,0,0,15,0);
        if (op=='P') ok=mp2k_square_set_period(s,period);
        if (op=='K') mp2k_square_key_off(s);
        uint8_t writes[12];
        if (mp2k_square_tick(s,writes)!=expected) ok=0;
        for (unsigned i=0;ok && i<2*expected;i++) {
            unsigned byte;
            ok=scanf("%u",&byte)==1 && writes[i]==byte;
        }
    }
    mp2k_square_destroy(s);
    return ok ? 0 : 1;
}

static int check_wave(unsigned profile) {
    mp2k_wave *w=mp2k_wave_create(profile,48000);
    unsigned shape,key,off,a,d,s,r,frames;
    int ok=w!=NULL;
    while (ok && scanf("%u %u %u %u %u %u %u %u",&shape,&key,&off,&a,&d,&s,&r,&frames)==8) {
        if (shape) {
            uint8_t ram[16];
            for (unsigned i=0;i<16;i++)
                ram[i]=(uint8_t)(shape==1 ? i*17 : i<8 ? i*34+1 : (15-i)*34+16);
            ok=mp2k_wave_select(w,shape,ram);
        }
        if (key) ok=ok && mp2k_wave_key_on(w,key,15,a,d,s,r);
        if (off) mp2k_wave_key_off(w);
        uint8_t writes[48];
        unsigned count=mp2k_wave_tick(w,writes);
        ok=ok && putchar(count)!=EOF && fwrite(writes,2,count,stdout)==count && putchar(mp2k_wave_level(w))!=EOF;
        float mono[805];
        if (frames>805) { ok=0; break; }
        mp2k_wave_render(w,mono,frames);
        for (unsigned i=0;ok && i<frames;i++) ok=putchar((int)(8*mono[i])+8)!=EOF;
    }
    mp2k_wave_destroy(w);
    return ok ? 0 : 1;
}

static int check_noise(unsigned profile) {
    mp2k_noise *s=mp2k_noise_create(profile,48000);
    unsigned action,key,width,env,frames;
    float block[4096];
    int ok=s!=NULL;
    while (ok && scanf("%u %u %u %u %u",&action,&key,&width,&env,&frames)==5) {
        if (frames>4096) { ok=0; break; }
        if (action==1) ok=mp2k_noise_key_on(s,key,width,15,env,env?2:0,env?5:15,env?3:0);
        if (action==2) mp2k_noise_key_off(s);
        uint8_t writes[12];
        unsigned n=action==3 ? 0 : mp2k_noise_tick(s,writes);
        ok=ok && putchar(n)!=EOF && fwrite(writes,2,n,stdout)==n;
        mp2k_noise_render(s,block,frames);
        for (unsigned i=0;i<frames;i++) ok=ok && putchar((int)(block[i]*15)+15)!=EOF;
    }
    mp2k_noise_destroy(s);
    return ok?0:1;
}

static int check_tracks(unsigned profile,unsigned frames,int full) {
    mp2k_tracks *p=mp2k_tracks_create(profile,frames,48000,4);
    int8_t wave[257],a[224],b[224];
    memset(wave,64,sizeof(wave));
    int ok=frames<=224 && mp2k_tracks_pcm_program(p,0,wave,256,0,255,255,255,128) &&
        mp2k_tracks_psg_program(p,1,2,2,0,0,15,0) && mp2k_tracks_psg_program(p,2,4,7,0,0,15,0);
    if (full) {
        uint8_t ram[16];
        ok=ok && mp2k_tracks_square1_program(p,1,2,0x4b,0,0,15,0);
        for (unsigned id=2;id<=3;id++) {
            for (unsigned i=0;i<16;i++) ram[i]=(uint8_t)(id==2?17*i:255-17*i);
            ok=ok && mp2k_tracks_wave_program(p,id,id,ram,0,0,8,0);
        }
    }
    unsigned op,track,value;
    while (ok && scanf("%u %u %u",&op,&track,&value)==3) {
        if (op==4 && value<=805) {
            float square[805],noise[805];
            mp2k_tracks_psg_render(p,value,square,noise);
        } else if (op==0) ok=mp2k_tracks_select(p,track,value);
        else if (op==1) ok=mp2k_tracks_note_on(p,track,value);
        else if (op==2) mp2k_tracks_note_off(p,track,value);
        else if (op==3 && track<=805 && value<=frames) {
            uint8_t writes[MP2K_TRACKS_WRITE_BYTES];
            unsigned n=full ? mp2k_tracks_tick_all(p,writes) : mp2k_tracks_tick(p,writes);
            float square[805],noise[805];
            float square1[805],wav[805];
            unsigned period=0;
            if (full) {
                unsigned half=track/2;
                mp2k_tracks_psg_render_all(p,half,square1,square,wav,noise);
                period=mp2k_tracks_square1_period(p);
                mp2k_tracks_psg_render_all(p,track-half,square1+half,square+half,wav+half,noise+half);
            } else mp2k_tracks_psg_render(p,track,square,noise);
            unsigned active=0;
            for (unsigned i=0;i<track;i++) {
                if (square[i]!=0) active|=1;
                if (noise[i]!=0) active|=2;
                if (full && square1[i]!=0) active|=4;
                if (full && wav[i]!=0) active|=8;
            }
            ok=mp2k_tracks_pcm_render(p,value,a,b) && putchar(n)!=EOF &&
                fwrite(writes,2,n,stdout)==n && fwrite(a,1,value,stdout)==value && fwrite(b,1,value,stdout)==value && putchar(active)!=EOF;
            if (full) ok=ok && putchar(period&255)!=EOF && putchar(period>>8)!=EOF;
        } else ok=0;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int write_pcm_frame(mp2k_tracks *p) {
    int8_t a[224],b[224];
    if (!mp2k_tracks_pcm_render(p,224,a,b) || fwrite(a,1,224,stdout)!=224 || fwrite(b,1,224,stdout)!=224) return 0;
    for (unsigned i=0;i<4;i++) {
        uint8_t status[6];
        if (!mp2k_tracks_player_pcm_status(p,i,status) || fwrite(status,1,6,stdout)!=6) return 0;
    }
    return 1;
}

static int run_pcm_players(mp2k_tracks *p,int ok) {
    unsigned action,player,key,priority;
    while (ok && scanf("%u %u %u %u",&action,&player,&key,&priority)==4) {
        if (action==1) mp2k_tracks_player_note_on(p,player,0,key,priority);
        else if (action==2) mp2k_tracks_player_note_off(p,player,0,key);
        else if (action==3) ok=mp2k_tracks_player_pcm_gain(p,player,0,127,key);
        else if (action==4) ok=mp2k_tracks_player_pcm_pseudo_echo(p,player,0,key,priority);
        else if (!action) ok=write_pcm_frame(p); else ok=0;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_track_shot(int pitched,unsigned length) {
    if (length<447 || length>449) return 1;
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    int8_t bass[]={127,127,127,127,127},hit[450];
    for (unsigned i=0;i<=length;i++) hit[i]=(int)((37*i+19+128)%256)-128;
    int ok=mp2k_tracks_pcm_program(p,0,bass,4,0,255,255,255,128) &&
        mp2k_tracks_player_set_group(p,1,1);
    if (pitched) ok=ok && mp2k_tracks_group_pitched_pcm_program(p,1,0,hit,length,MP2K_PCM_ONESHOT,13379*1024,60,255,255,255,128);
    else ok=ok && mp2k_tracks_group_pcm_program(p,1,0,hit,length,MP2K_PCM_ONESHOT,255,255,255,128);
    return run_pcm_players(p,ok);
}

static int render_capture(mp2k_tracks *p,mp2k_sequence *seq,mp2k_sequence *effect,int stems) {
    int8_t a[224],b[224];
    uint8_t writes[MP2K_TRACKS_WRITE_BYTES];
    int ok=1;
    for (unsigned f=0;ok && f<40;f++) {
        unsigned events=(unsigned)mp2k_sequence_step(seq);
        events+=(unsigned)mp2k_sequence_step(effect);
        unsigned n=mp2k_tracks_tick_all(p,writes);
        ok=mp2k_tracks_pcm_render(p,224,a,b) && putchar(events)!=EOF && putchar(mp2k_tracks_psg_route(p))!=EOF && putchar(n)!=EOF &&
            fwrite(writes,2,n,stdout)==n && fwrite(a,1,224,stdout)==224 && fwrite(b,1,224,stdout)==224;
        if (stems && ok) {
            const uint64_t ticks=UINT64_C(48000)*280896;
            unsigned frames=(unsigned)(((f+1)*ticks>>24)-(f*ticks>>24));
            float audio[4][804];
            mp2k_tracks_psg_render_all(p,frames,audio[0],audio[1],audio[2],audio[3]);
            for (unsigned ch=0;ch<4 && ok;ch++) ok=fwrite(audio[ch],sizeof(float),frames,stdout)==frames;
        }
    }
    return ok;
}

static int render_sequence_capture(mp2k_tracks *p,mp2k_sequence *seq,mp2k_sequence *effect) {
    return render_capture(p,seq,effect,0);
}

static int run_track_score(const mp2k_event *score,size_t count,int pitched) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    int8_t wave[257]={0};
    for (int i=0;i<256;i++) wave[i]=i-128;
    mp2k_sequence *seq=mp2k_sequence_create(p,0,75,score,count);
    int program=pitched?mp2k_tracks_group_pitched_pcm_program(p,0,0,wave,256,0,13379*1024,60,255,255,255,128):
        mp2k_tracks_pcm_program(p,0,wave,256,0,255,255,255,128);
    int ok=seq && program &&
        mp2k_tracks_psg_program(p,1,2,2,0,0,8,0) && render_sequence_capture(p,seq,NULL);
    mp2k_sequence_destroy(seq); mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_voice_order(int before) {
    const mp2k_event voice={4,MP2K_VOICE,0,1}, note={4,MP2K_NOTE_ON,0,72,127};
    const mp2k_event score[]={
        {0,MP2K_NOTE_ON,0,48,100}, before?voice:note, before?note:voice,
        {8,MP2K_NOTE_OFF,0,48}, {10,MP2K_NOTE_ON,0,67,127},
        {12,MP2K_NOTE_OFF,0,72}, {16,MP2K_NOTE_OFF,0,67}
    };
    return run_track_score(score,7,0);
}

static int check_sequence_mix(const char *mode) {
    mp2k_event score[8]={
        {0,MP2K_PAN,0,0},{0,MP2K_NOTE_ON,0,48,100},
        {4,MP2K_VOICE,0,1},{4,MP2K_NOTE_ON,0,72,127}
    };
    unsigned count=4;
    if (!strcmp(mode,"pan") || !strcmp(mode,"both"))
        score[count++]=(mp2k_event){6,MP2K_PAN,0,127};
    score[count++]=(mp2k_event){8,MP2K_NOTE_OFF,0,48};
    if (!strcmp(mode,"volume") || !strcmp(mode,"both"))
        score[count++]=(mp2k_event){10,MP2K_VOL,0,32};
    score[count++]=(mp2k_event){16,MP2K_NOTE_OFF,0,72};
    return run_track_score(score,count,0);
}

static int check_sequence_bend(int pitched,const char *change) {
    mp2k_event score[9];
    size_t count=0;
    if (strcmp(change,"implicit")) score[count++]=(mp2k_event){0,MP2K_BENDR,0,2};
    score[count++]=(mp2k_event){0,MP2K_NOTE_ON,0,48,100};
    score[count++]=(mp2k_event){4,MP2K_VOICE,0,1};
    score[count++]=(mp2k_event){4,MP2K_NOTE_ON,0,72,127};
    if (strcmp(change,"control")) {
        score[count++]=(mp2k_event){6,MP2K_BEND,0,96};
        score[count++]=(mp2k_event){10,MP2K_BENDR,0,12};
        score[count++]=(mp2k_event){14,MP2K_BEND,0,64};
    }
    score[count++]=(mp2k_event){18,MP2K_NOTE_OFF,0,48};
    score[count++]=(mp2k_event){18,MP2K_NOTE_OFF,0,72};
    return run_track_score(score,count,pitched);
}

static int check_sequence_lfo(int duet,unsigned delay) {
    mp2k_event score[10]={{0,MP2K_LFOS,0,8},{0,MP2K_LFODL,0,delay},
        {0,MP2K_MOD,0,8},{0,MP2K_NOTE_ON,0,48,100}};
    size_t count=4;
    if (duet) {
        score[count++]=(mp2k_event){6,MP2K_VOICE,0,1};
        score[count++]=(mp2k_event){6,MP2K_NOTE_ON,0,72,127};
    }
    score[count++]=(mp2k_event){12,MP2K_LFOS,0,17};
    score[count++]=(mp2k_event){16,MP2K_MOD,0,0};
    score[count++]=(mp2k_event){22,MP2K_NOTE_OFF,0,48};
    if (duet) score[count++]=(mp2k_event){22,MP2K_NOTE_OFF,0,72};
    return run_track_score(score,count,1);
}

static int check_sequence_transpose(int pitched,const char *direction) {
    mp2k_event score[7]={{0,MP2K_NOTE_ON,0,48,100},{4,MP2K_VOICE,0,1},
        {4,MP2K_NOTE_ON,0,72,127}};
    size_t count=3;
    if (strcmp(direction,"control")) {
        int up=!strcmp(direction,"up");
        score[count++]=(mp2k_event){6,MP2K_KEYSH,0,up?12:244};
        score[count++]=(mp2k_event){10,MP2K_TUNE,0,up?32:96};
    }
    score[count++]=(mp2k_event){14,MP2K_NOTE_OFF,0,48};
    score[count++]=(mp2k_event){20,MP2K_NOTE_OFF,0,72};
    return run_track_score(score,count,pitched);
}

static mp2k_sequence *read_score(mp2k_tracks *p,unsigned slot) {
    mp2k_event events[16]={0};
    unsigned count;
    if (scanf("%u",&count)!=1 || count>16) return NULL;
    for (unsigned i=0;i<count;i++) {
        unsigned tick,kind,track,value,velocity,priority;
        if (scanf("%u %u %u %u %u %u",&tick,&kind,&track,&value,&velocity,&priority)!=6) return NULL;
        events[i]=(mp2k_event){tick,kind,track,value,velocity,priority};
    }
    return mp2k_sequence_create(p,slot,75,events,count);
}

/* The host reads JSON. This test pipe carries its numeric fields followed by
   the signed PCM bytes, then the little-endian score records. */
static mp2k_sequence *read_compiled_player(mp2k_tracks *p,unsigned slot,int paired,int8_t *waves[128],
                                        mp2k_event events[128]) {
    unsigned programs,frames,tempo;
    if (scanf("%u %u %u",&programs,&frames,&tempo)!=3 || programs>128 || frames!=224 || getchar()!='\n') return NULL;
    int ok=mp2k_tracks_player_set_group(p,slot,slot);
    for (unsigned i=0;ok && i<programs;i++) {
        unsigned kind,id,shape,len,loop,rate,root,a,d,s,r;
        ok=scanf("%u %u %u %u %u %u %u %u %u %u %u",&kind,&id,&shape,&len,&loop,&rate,&root,&a,&d,&s,&r)==11 &&
            getchar()=='\n' && id<128;
        if (!ok) break;
        if (kind==1) ok=mp2k_tracks_group_square1_program(p,slot,id,shape,rate,a,d,s,r);
        else if (kind==2 || kind==4) ok=mp2k_tracks_group_psg_program(p,slot,id,kind,shape,a,d,s,r);
        else if (kind==5 || kind==6) {
            uint8_t map[128],pitches[128],pan[128];
            ok=fread(map,1,sizeof(map),stdin)==sizeof(map);
            if (ok && kind==5) ok=mp2k_tracks_group_key_split(p,slot,id,map);
            if (ok && kind==6) ok=fread(pitches,1,sizeof(pitches),stdin)==sizeof(pitches) &&
                fread(pan,1,sizeof(pan),stdin)==sizeof(pan) &&
                mp2k_tracks_group_drum_kit_pcm_pan(p,slot,id,map,pitches,pan);
        }
        else if (kind==3) {
            uint8_t packed[16];
            ok=fread(packed,1,sizeof(packed),stdin)==sizeof(packed) &&
                mp2k_tracks_group_wave_program(p,slot,id,id+1,packed,a,d,s,r);
        }
        else if ((kind==0 || kind==8) && len && len<16777216) {
            waves[i]=malloc(len+1);
            ok=waves[i] && fread(waves[i],1,len+1,stdin)==len+1;
            if (ok && kind==0) ok=mp2k_tracks_group_pitched_pcm_program(p,slot,id,waves[i],len,loop,rate,root,a,d,s,r);
            if (ok && kind==8) ok=mp2k_tracks_group_pcm_program(p,slot,id,waves[i],len,loop,a,d,s,r);
        } else ok=0;
    }
    unsigned limit=128;
    if (paired && (scanf("%u",&limit)!=1 || limit>128 || getchar()!='\n')) return NULL;
    uint8_t bytes[12];
    size_t n,count=0;
    while (ok && (!paired || count<limit) && (n=fread(bytes,1,sizeof(bytes),stdin))!=0) {
        if (n!=sizeof(bytes) || count==128) { ok=0; break; }
        uint32_t tick=bytes[0]|((uint32_t)bytes[1]<<8)|((uint32_t)bytes[2]<<16)|((uint32_t)bytes[3]<<24);
        events[count++]=(mp2k_event){tick,bytes[4],bytes[5],bytes[6],bytes[7],bytes[8],{bytes[9],bytes[10],bytes[11]}};
    }
    if (!ok || ferror(stdin) || (paired && count!=limit)) return NULL;
    return mp2k_sequence_create(p,slot,tempo,events,count);
}

static int check_compiled_score(int stems,int paired) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    int8_t *waves[2][128]={{0}};
    mp2k_event events[2][128];
    mp2k_sequence *seq[2]={0};
    int ok=p!=NULL;
    for (unsigned slot=0;ok && slot<(paired?2u:1u);slot++) {
        seq[slot]=read_compiled_player(p,slot,paired,waves[slot],events[slot]);
        ok=seq[slot]!=NULL;
    }
    if (ok) ok=render_capture(p,seq[0],seq[1],stems);
    for (unsigned slot=0;slot<2;slot++) mp2k_sequence_destroy(seq[slot]);
    mp2k_tracks_destroy(p);
    for (unsigned slot=0;slot<2;slot++)
        for (unsigned i=0;i<128;i++) free(waves[slot][i]);
    return ok?0:1;
}

/* Accept the same two scores used by the WASM parity test. */
static int check_sequence_priority(int square,unsigned bg) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,1);
    mp2k_sequence *seq[2]={0};
    int8_t waves[2][5],a[224],b[224];
    uint8_t writes[MP2K_TRACKS_WRITE_BYTES],status[6];
    memset(waves[0],127,5);
    memset(waves[1],-96,5);
    int ok=p!=NULL;
    for (unsigned group=0;ok && group<2;group++) {
        unsigned slot=bg^group;
        ok=(square ? mp2k_tracks_group_psg_program(p,group,0,2,2,0,0,8,1) :
            mp2k_tracks_group_pcm_program(p,group,0,waves[group],4,0,255,255,255,group?64:128)) &&
            mp2k_tracks_player_set_group(p,slot,group) && mp2k_tracks_player_select(p,slot,0,0);
        if (ok) ok=(seq[slot]=read_score(p,slot))!=NULL;
    }
    for (unsigned f=0;ok && f<40;f++) {
        mp2k_sequence_step(seq[0]);
        mp2k_sequence_step(seq[1]);
        unsigned count=mp2k_tracks_tick_all(p,writes);
        if (square) {
            ok=mp2k_tracks_player_psg_status(p,2,status) && fwrite(status,1,5,stdout)==5 &&
                putchar(mp2k_tracks_psg_route(p)&0x22)!=EOF && putchar(count)!=EOF &&
                fwrite(writes,2,count,stdout)==count;
            continue;
        }
        ok=mp2k_tracks_pcm_render(p,224,a,b) && mp2k_tracks_player_pcm_status(p,0,status) &&
            fwrite(status,1,6,stdout)==6 && fwrite(a,1,224,stdout)==224 && fwrite(b,1,224,stdout)==224;
    }
    mp2k_sequence_destroy(seq[0]);
    mp2k_sequence_destroy(seq[1]);
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_tempo_duet(unsigned tempo,unsigned players) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    int8_t wave[257]={0};
    for (int i=0;i<256;i++) wave[i]=i-128;
    const mp2k_event score[]={
        {0,MP2K_NOTE_ON,0,48,100,0,{0}}, {4,MP2K_TEMPO,0,tempo,0,0,{0}},
        {6,MP2K_NOTE_ON,1,72,127,0,{0}}, {10,MP2K_NOTE_OFF,1,72,0,0,{0}},
        {12,MP2K_NOTE_OFF,0,48,0,0,{0}}, {14,MP2K_NOTE_ON,1,67,127,0,{0}},
        {17,MP2K_NOTE_OFF,1,67,0,0,{0}}
    };
    const mp2k_event bass[]={score[0],score[1],{8,MP2K_TEMPO,0,75,0,0,{0}},score[4]};
    const mp2k_event fx[]={score[2],score[3],score[5],score[6]};
    mp2k_sequence *effect=NULL, *seq=NULL;
    if (!players) seq=mp2k_sequence_create(p,0,75,score,7);
    if (players&1) seq=mp2k_sequence_create(p,0,75,bass,4);
    if (players&2) effect=mp2k_sequence_create(p,1,75,fx,4);
    int ok=(seq || players==2) && (!(players&2) || effect) && mp2k_tracks_pcm_program(p,0,wave,256,0,255,255,255,128) &&
        mp2k_tracks_group_psg_program(p,!!players,!players,2,2,0,0,8,0) &&
        mp2k_tracks_player_set_group(p,!!players,!!players) &&
        mp2k_tracks_player_select(p,!!players,1,!players) &&
        mp2k_tracks_player_pcm_gain(p,0,0,127,40) && mp2k_tracks_player_psg_gain(p,!!players,1,127,127);
    if (ok) ok=render_sequence_capture(p,seq,effect);
    mp2k_sequence_destroy(effect); mp2k_sequence_destroy(seq); mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_shared_reverb(int master_case,int sequenced) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    int8_t waves[2][5],a[224],b[224];
    memset(waves[0],127,5); memset(waves[1],-96,5);
    int ok=p!=NULL;
    for (unsigned i=0;i<2 && ok;i++) {
        ok=mp2k_tracks_group_pcm_program(p,i,0,waves[i],4,0,255,255,255,master_case && i?128:0) &&
            mp2k_tracks_player_set_group(p,i,i) &&
            mp2k_tracks_player_pcm_gain(p,i,0,i?90:100,i?109:20);
    }
    mp2k_sequence *scores[2]={0};
    for (unsigned i=0;sequenced && ok && i<2;i++) ok=(scores[i]=read_score(p,i))!=NULL;
    unsigned action,value;
    while (ok && scanf("%u %u",&action,&value)==2) {
        if (action==1) ok=mp2k_tracks_player_note_on(p,value,0,value?72:48,8);
        else if (action==2) mp2k_tracks_player_note_off(p,value,0,value?72:48);
        else if (action==3) ok=mp2k_tracks_set_reverb(p,value);
        else if (action==4) ok=mp2k_tracks_set_pcm_master(p,value);
        else if (action==5) ok=mp2k_tracks_player_pcm_gain(p,0,0,100,value);
        else if (action==6 && sequenced) {
            mp2k_sequence_step(scores[0]);
            mp2k_sequence_step(scores[1]);
        }
        else if (!action && value<=224) ok=mp2k_tracks_pcm_render(p,value,a,b) &&
            fwrite(a,1,value,stdout)==value && fwrite(b,1,value,stdout)==value;
        else ok=0;
    }
    mp2k_sequence_destroy(scores[0]);
    mp2k_sequence_destroy(scores[1]);
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_pcm_players(unsigned bg,int groups) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    int8_t waves[2][5];
    memset(waves[0],127,5); memset(waves[1],-96,5);
    int ok=p!=NULL;
    for (unsigned i=0;i<2 && ok;i++) {
        if (groups) ok=mp2k_tracks_group_pcm_program(p,i,0,waves[i],4,0,255,255,255,i?64:128) &&
            mp2k_tracks_player_set_group(p,bg^i,i) && mp2k_tracks_player_select(p,bg^i,0,0);
        else ok=mp2k_tracks_pcm_program(p,i,waves[i],4,0,255,255,255,128) && mp2k_tracks_player_select(p,bg^i,0,i);
    }
    return run_pcm_players(p,ok);
}

static int check_psg_priority(unsigned type,int dual) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,1);
    uint8_t ram[16],writes[MP2K_TRACKS_WRITE_BYTES],status[5];
    unsigned size=dual?5:4, r=dual?1:3;
    for (unsigned i=0;i<16;i++) ram[i]=17*i;
    int ok=type==1 ? mp2k_tracks_square1_program(p,0,2,0,0,0,8,r) :
        type==3 ? mp2k_tracks_wave_program(p,0,0,ram,0,0,8,r) :
        mp2k_tracks_psg_program(p,0,type,type==2?2:15,0,0,8,r);
    if (dual) ok=ok && mp2k_tracks_player_select(p,0,0,0) && mp2k_tracks_player_select(p,1,0,0);
    unsigned action,track,key,priority;
    while (ok && scanf("%u %u %u %u",&action,&track,&key,&priority)==4) {
        int accepted=0;
        if (action==1) accepted=dual ? mp2k_tracks_player_note_on(p,track,0,key,priority) : mp2k_tracks_note_on_priority(p,track,key,priority);
        if (action==2) {
            if (dual) mp2k_tracks_player_note_off(p,track,0,key);
            else mp2k_tracks_note_off(p,track,key);
        }
        unsigned n=mp2k_tracks_tick_all(p,writes);
        ok=(dual ? mp2k_tracks_player_psg_status(p,type,status) : mp2k_tracks_psg_status(p,type,status)) && putchar(accepted)!=EOF &&
            fwrite(status,1,size,stdout)==size && putchar(n)!=EOF && fwrite(writes,2,n,stdout)==n;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_group_voices(unsigned type,unsigned bg,int mixed) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,1);
    int8_t pcm[5]={127,127,127,127,127},a[224],b[224];
    uint8_t ram[16],writes[MP2K_TRACKS_WRITE_BYTES],psg[5],slot[6];
    int ok=p!=NULL;
    for (unsigned group=0;group<2 && ok;group++) {
        for (unsigned i=0;i<16;i++) ram[i]=group?255-17*i:17*i;
        if (mixed && !group) ok=mp2k_tracks_group_pcm_program(p,group,0,pcm,4,0,255,255,255,128);
        else if (type==1) ok=mp2k_tracks_group_square1_program(p,group,0,2-group,0,0,0,8,1);
        else if (type==3) ok=mp2k_tracks_group_wave_program(p,group,0,group,ram,0,0,8,1);
        else ok=mp2k_tracks_group_psg_program(p,group,0,type,type==2?2-group:(group?7:15),0,0,8,1);
        ok=ok && mp2k_tracks_player_set_group(p,bg^group,group) && mp2k_tracks_player_select(p,bg^group,0,0);
    }
    unsigned action,player,priority;
    while (ok && scanf("%u %u %u",&action,&player,&priority)==3) {
        if (action==1) mp2k_tracks_player_note_on(p,player,0,67,priority);
        if (action==2) mp2k_tracks_player_note_off(p,player,0,67);
        unsigned n=mp2k_tracks_tick_all(p,writes);
        ok=mp2k_tracks_pcm_render(p,224,a,b) && mp2k_tracks_player_pcm_status(p,0,slot) &&
            mp2k_tracks_player_psg_status(p,type,psg) && fwrite(slot,1,6,stdout)==6 &&
            fwrite(psg,1,5,stdout)==5 && putchar(n)!=EOF && fwrite(writes,2,n,stdout)==n &&
            fwrite(a,1,224,stdout)==224 && fwrite(b,1,224,stdout)==224;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int track_gain_event(mp2k_tracks *p,unsigned tick,unsigned key,int silent) {
    switch (tick) {
    case 0: return mp2k_tracks_player_pcm_gain(p,0,0,silent?0:97,13) &&
                   mp2k_tracks_player_pcm_gain(p,1,0,90,25) &&
                   mp2k_tracks_player_pcm_note_on(p,0,0,key,33,8);
    case 2: return mp2k_tracks_player_pcm_note_on(p,0,0,64,110,8);
    case 4: return mp2k_tracks_player_pcm_gain(p,0,0,silent?0:97,127) &&
                   mp2k_tracks_player_pcm_note_on(p,1,0,key,74,8);
    case 6: return mp2k_tracks_player_pcm_gain(p,0,0,0,127);
    case 8: mp2k_tracks_player_note_off(p,1,0,key);
            return mp2k_tracks_player_pcm_gain(p,0,0,silent?0:97,0);
    case 10: mp2k_tracks_player_note_off(p,0,0,64); break;
    case 11: return mp2k_tracks_player_pcm_gain(p,0,0,silent?0:41,91);
    case 16: mp2k_tracks_player_note_off(p,0,0,key); break;
    case 17: return mp2k_tracks_player_pcm_gain(p,0,0,silent?0:119,17);
    }
    return 1;
}

static int check_track_key(int pitched,unsigned key,const char *mode) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    const int8_t bass[]={-110,77,53,-91,118,7,-73,99},hit[]={-96,64,-32,16,-96};
    int ok=pitched ? mp2k_tracks_group_pitched_pcm_program(p,0,0,bass,7,2,13379*1024,60,255,255,255,128) :
        mp2k_tracks_pcm_program(p,0,bass,7,2,255,255,255,128);
    ok=ok && mp2k_tracks_group_pcm_program(p,1,0,hit,4,0,255,255,255,128) &&
        mp2k_tracks_player_set_group(p,1,1) && mp2k_tracks_player_select(p,0,0,0) && mp2k_tracks_player_select(p,1,0,0);
    int lfo=strstr(mode,"lfo")!=NULL,fast=!strcmp(mode,"lfo8");
    for (unsigned tick=0;tick<24 && ok;tick++) {
        if (lfo || !strcmp(mode,"fixedplain")) {
            if (tick==0 && lfo) ok=mp2k_tracks_player_pcm_lfo(p,0,0,fast?17:8,fast?32:8);
            if (!strcmp(mode,"lfolive") && (tick==2 || tick==5 || tick==11 || tick==13))
                ok=mp2k_tracks_player_pcm_lfo(p,0,0,tick==2?0:8,tick==11?0:8);
            if (tick==8) ok=mp2k_tracks_player_note_on(p,0,0,64,8);
            if (tick==10) ok=mp2k_tracks_player_pcm_bend(p,0,0,-17,2);
            if (tick==14) mp2k_tracks_player_note_off(p,0,0,64);
            if (!ok) break;
        }
        if (strstr(mode,"bend") && tick>=2 && tick<=12 && tick%2==0) {
            static const int values[]={32,32,-17,-17,-17,0};
            static const unsigned ranges[]={2,12,12,0,2,2};
            unsigned idx=tick/2-1;
            if (!mp2k_tracks_player_pcm_bend(p,0,0,values[idx],ranges[idx])) { ok=0; break; }
        }
        if (strstr(mode,"gain")) ok=track_gain_event(p,tick,key,!strcmp(mode,"gainfx"));
        else {
            if (tick==0 || tick==4) ok=mp2k_tracks_player_note_on(p,tick==4,0,key,8);
            if (tick==8 || tick==16) mp2k_tracks_player_note_off(p,tick==8,0,key);
        }
        int8_t a[224],b[224];
        ok=ok && mp2k_tracks_pcm_render(p,224,a,b) && fwrite(a,1,224,stdout)==224 && fwrite(b,1,224,stdout)==224;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_psg_attacks(unsigned type,int pan_axis,unsigned constant,unsigned velocity,unsigned sustain) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    uint8_t ram[16],writes[MP2K_TRACKS_WRITE_BYTES];
    for (unsigned i=0;i<16;i++) ram[i]=(uint8_t)(17*i);
    const unsigned addr[]={0x63,0x69,0x73,0x79};
    if (type<1 || type>4) { mp2k_tracks_destroy(p); return 1; }
    int ok=type==1 ? mp2k_tracks_square1_program(p,0,2,0,0,0,sustain,0) :
        type==3 ? mp2k_tracks_wave_program(p,0,1,ram,0,0,sustain,0) :
        mp2k_tracks_psg_program(p,0,type,type==4?15:2,0,0,sustain,0);
    for (unsigned value=0;value<128 && ok;value++) {
        ok=mp2k_tracks_player_psg_note_on(p,0,0,67,velocity,8,pan_axis?constant:value,pan_axis?value:constant);
        unsigned count=mp2k_tracks_tick_all(p,writes);
        int level=-1;
        for (unsigned i=0;i<count;i++) if (writes[2*i]==addr[type-1]) level=writes[2*i+1];
        ok=ok && level>=0 && putchar(mp2k_tracks_psg_route(p))!=EOF && putchar(level)!=EOF;
        mp2k_tracks_tick_all(p,writes);
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_psg_live(unsigned type,const char *stage,int pan_axis) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    uint8_t ram[16],writes[MP2K_TRACKS_WRITE_BYTES];
    for (unsigned i=0;i<16;i++) ram[i]=(uint8_t)(17*i);
    unsigned a=!strcmp(stage,"attack")?3:0,d=!strcmp(stage,"decay")?3:0,s=d?4:8;
    int ok=type==1 ? mp2k_tracks_square1_program(p,0,2,0,a,d,s,4) :
        type==3 ? mp2k_tracks_wave_program(p,0,1,ram,a,d,s,4) :
        mp2k_tracks_psg_program(p,0,type,type==4?15:2,a,d,s,4);
    ok=ok && mp2k_tracks_player_note_on(p,0,0,67,8);
    for (unsigned tick=0;tick<140 && ok;tick++) {
        if (tick==5 || tick==11)
            ok=mp2k_tracks_player_psg_gain(p,0,0,pan_axis?127:(tick==5?32:80),pan_axis?(tick==5?0:127):64);
        if (tick==(!strcmp(stage,"release")?2u:107u)) mp2k_tracks_player_note_off(p,0,0,67);
        unsigned count=mp2k_tracks_tick_all(p,writes);
        ok=ok && putchar(mp2k_tracks_psg_route(p))!=EOF && putchar(count)!=EOF && fwrite(writes,2,count,stdout)==count;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_psg_pitch(unsigned type,unsigned key,int lfo) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    uint8_t ram[16],writes[MP2K_TRACKS_WRITE_BYTES];
    for (unsigned i=0;i<16;i++) ram[i]=(uint8_t)(17*i);
    int ok=type==1 ? mp2k_tracks_square1_program(p,0,2,0,0,0,8,0) :
        type==3 ? mp2k_tracks_wave_program(p,0,1,ram,0,0,8,0) :
        mp2k_tracks_psg_program(p,0,type,type==4?15:2,0,0,8,0);
    int bend;
    unsigned range,tick=0;
    while (ok && scanf("%d %u",&bend,&range)==2) {
        if (lfo) {
            int speed,depth,gate;
            if (scanf("%d %d %d",&speed,&depth,&gate)!=3) { ok=0; break; }
            if (speed>=0) ok=mp2k_tracks_player_psg_lfo(p,0,0,speed,depth);
            if (bend>=-64) ok=ok && mp2k_tracks_player_psg_bend(p,0,0,bend,range);
            if (gate<0) mp2k_tracks_player_note_off(p,0,0,key);
            if (gate>0) ok=ok && mp2k_tracks_player_note_on(p,0,0,key,8);
        } else ok=mp2k_tracks_player_psg_bend(p,0,0,bend,range);
        if (!lfo && tick++==0) ok=ok && mp2k_tracks_player_note_on(p,0,0,key,8);
        unsigned count=mp2k_tracks_tick_all(p,writes);
        ok=ok && putchar(count)!=EOF && fwrite(writes,2,count,stdout)==count;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_psg_delay(unsigned type,unsigned speed,int overlap) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    uint8_t ram[16],writes[MP2K_TRACKS_WRITE_BYTES];
    for (unsigned i=0;i<16;i++) ram[i]=(uint8_t)(17*i);
    int ok=type==1 ? mp2k_tracks_square1_program(p,0,2,0,2,0,8,2) :
        type==3 ? mp2k_tracks_wave_program(p,0,1,ram,2,0,8,2) :
        mp2k_tracks_psg_program(p,0,type,type==4?15:2,2,0,8,2);
    ok=ok && mp2k_tracks_player_psg_lfo(p,0,0,speed,type==4?32:8);
    unsigned first=type==4?67:60,second=type==4?72:64;
    for (unsigned tick=0;tick<48 && ok;tick++) {
        if (!tick || (overlap && tick==13)) ok=mp2k_tracks_player_note_on(p,0,0,tick?second:first,8);
        unsigned count=mp2k_tracks_tick_all(p,writes);
        ok=ok && putchar(count)!=EOF && fwrite(writes,2,count,stdout)==count;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_transpose(const char *kind) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    const int8_t samples[]={-110,77,53,-91,118,7,-73,99};
    uint8_t ram[16],writes[MP2K_TRACKS_WRITE_BYTES];
    for (unsigned i=0;i<16;i++) ram[i]=(uint8_t)(17*i);
    int wave=!strcmp(kind,"wave"), drum=!strcmp(kind,"drum");
    unsigned key=wave?60:drum?62:59;
    int ok=wave ? mp2k_tracks_wave_program(p,0,1,ram,0,0,8,0) :
        !strcmp(kind,"fixed") ? mp2k_tracks_pcm_program(p,0,samples,7,2,255,255,255,0) :
        mp2k_tracks_group_pitched_pcm_program(p,0,0,samples,7,2,13379*1024,!strcmp(kind,"root")?48:60,255,255,255,drum?128:0);
    for (unsigned tick=0;ok && tick<40;tick++) {
        if (tick<32 && tick%8==0) {
            int shift,tune,bend;
            ok=scanf("%d %d %d",&shift,&tune,&bend)==3 && mp2k_tracks_player_transpose(p,0,0,shift,tune) &&
                (wave?mp2k_tracks_player_psg_bend(p,0,0,bend,2):mp2k_tracks_player_pcm_bend(p,0,0,bend,2));
        }
        if (!tick) ok=ok && (drum?mp2k_tracks_player_pcm_note_on_resolved(p,0,0,key,67,127,0):mp2k_tracks_note_on(p,0,key));
        if (tick==32) mp2k_tracks_note_off(p,0,key);
        unsigned count=mp2k_tracks_tick_all(p,writes);
        int8_t a[224],b[224];
        ok=ok && mp2k_tracks_pcm_render(p,224,a,b) && fwrite(a,1,224,stdout)==224 &&
            fwrite(b,1,224,stdout)==224 && putchar(count)!=EOF && fwrite(writes,2,count,stdout)==count;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_psg_kit(unsigned type,unsigned left,unsigned right,int hold) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    uint8_t map[128],pitch[128]={0},pan[128]={0},ram[16],writes[MP2K_TRACKS_WRITE_BYTES];
    memset(map,255,sizeof(map));
    map[60]=map[62]=1; pitch[60]=60; pitch[62]=67; pan[60]=left; pan[62]=right;
    for (int i=0;i<16;i++) ram[i]=i*17;
    int ok=type==1 ? mp2k_tracks_square1_program(p,1,2,0,0,0,8,2) :
           type==3 ? mp2k_tracks_wave_program(p,1,1,ram,0,0,8,2) :
           mp2k_tracks_psg_program(p,1,type,type==4?15:2,0,0,8,2);
    ok=ok && mp2k_tracks_group_drum_kit_pan(p,0,0,map,pitch,pan) && mp2k_tracks_select(p,0,0);
    for (unsigned tick=0;tick<32 && ok;tick++) {
        if (tick==0 || tick==4) ok=mp2k_tracks_note_on(p,0,tick?62:60);
        if (tick==6 || tick==10) ok=mp2k_tracks_player_psg_gain(p,0,0,127,tick==6?48:64);
        if (tick==8 && !hold) mp2k_tracks_note_off(p,0,60);
        if (tick==12) mp2k_tracks_note_off(p,0,62);
        unsigned n=mp2k_tracks_tick_all(p,writes);
        ok=ok && putchar(mp2k_tracks_psg_route(p))!=EOF && putchar(n)!=EOF && fwrite(writes,2,n,stdout)==n;
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_drum_kit(int left,int right,int sequenced) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    int8_t low[]={-110,77,53,-91,118,7,-73,99},high[8];
    uint8_t map[128],pitches[128]={0};
    memset(map,255,sizeof(map));
    map[60]=map[62]=1; map[63]=2;
    pitches[60]=pitches[62]=67; pitches[63]=72;
    for (unsigned i=0;i<8;i++) high[i]=-low[i];
    int ok=mp2k_tracks_group_pitched_pcm_program(p,0,1,low,7,2,13379*1024,60,255,255,255,128) &&
        mp2k_tracks_group_pitched_pcm_program(p,0,2,high,7,2,13379*1024,60,255,255,255,128) &&
        mp2k_tracks_group_drum_kit(p,0,0,map,pitches) && mp2k_tracks_select(p,0,0);
    if (ok && left>=0) {
        uint8_t pan[128]={0};
        pan[60]=(uint8_t)left; pan[62]=(uint8_t)right;
        ok=mp2k_tracks_group_drum_kit_pcm_pan(p,0,0,map,pitches,pan);
    }
    if (!sequenced) return run_pcm_players(p,ok);
    mp2k_sequence *seq=ok?read_score(p,0):NULL;
    ok=seq!=NULL;
    for (unsigned tick=0;ok && tick<32;tick++) {
        mp2k_sequence_step(seq);
        ok=write_pcm_frame(p);
    }
    mp2k_sequence_destroy(seq);
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

static int check_key_split(int tail) {
    mp2k_tracks *p=mp2k_tracks_create(0,224,48000,4);
    int8_t low[]={-110,77,53,-91,118,7,-73,99},high[8],a[224],b[224];
    uint8_t map[128],ram[16],writes[MP2K_TRACKS_WRITE_BYTES];
    for (unsigned i=0;i<8;i++) high[i]=-low[i];
    for (unsigned i=0;i<16;i++) ram[i]=17*i;
    for (unsigned i=0;i<128;i++) map[i]=i<60?1:i<72?2:3;
    int ok=mp2k_tracks_group_pitched_pcm_program(p,0,1,low,7,2,13379*1024,60,255,255,255,tail?128:0) &&
        mp2k_tracks_wave_program(p,2,1,ram,0,0,8,0) &&
        mp2k_tracks_group_pitched_pcm_program(p,0,3,high,7,2,13379*1024,60,255,255,255,0) &&
        mp2k_tracks_group_key_split(p,0,0,map) && mp2k_tracks_select(p,0,0);
    int event;
    while (ok && scanf("%d",&event)==1) {
        if (event>0) ok=mp2k_tracks_note_on(p,0,event-1);
        else if (event<0) mp2k_tracks_note_off(p,0,-event-1);
        else {
            unsigned count=mp2k_tracks_tick_all(p,writes);
            ok=mp2k_tracks_pcm_render(p,224,a,b) && fwrite(a,1,224,stdout)==224 &&
                fwrite(b,1,224,stdout)==224 && putchar(count)!=EOF && fwrite(writes,2,count,stdout)==count;
        }
    }
    mp2k_tracks_destroy(p);
    return ok?0:1;
}

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (argc==6 && !strcmp(argv[1],"psg-kit")) return check_psg_kit(atoi(argv[2]),atoi(argv[3]),atoi(argv[4]),atoi(argv[5]));
    if (argc==2 && !strcmp(argv[1],"sequence-priority")) return check_sequence_priority(0,1);
    if (argc==3 && !strcmp(argv[1],"square2-priority") && (!strcmp(argv[2],"0") || !strcmp(argv[2],"1")))
        return check_sequence_priority(1,atoi(argv[2]));
    if (argc==2 && !strcmp(argv[1],"compiled-score")) return check_compiled_score(0,0);
    if (argc==2 && !strcmp(argv[1],"compiled-score-stems")) return check_compiled_score(1,0);
    if (argc==2 && !strcmp(argv[1],"compiled-pair")) return check_compiled_score(0,1);
    if (argc==4 && !strcmp(argv[1],"sequence-transpose"))
        return check_sequence_transpose(!strcmp(argv[2],"pitched"),argv[3]);
    if (argc==4 && !strcmp(argv[1],"sequence-lfo"))
        return check_sequence_lfo(!strcmp(argv[2],"duet"),atoi(argv[3]));
    if (argc==4 && !strcmp(argv[1],"sequence-bend"))
        return check_sequence_bend(!strcmp(argv[2],"pitched"),argv[3]);
    if (argc==3 && !strcmp(argv[1],"sequence-mix")) return check_sequence_mix(argv[2]);
    if (argc==3 && !strcmp(argv[1],"voice-order")) return check_voice_order(!strcmp(argv[2],"before"));
    if (argc==3 && !strcmp(argv[1],"tempo-duet")) return check_tempo_duet(atoi(argv[2]),0);
    if (argc==3 && !strcmp(argv[1],"player-clocks")) return check_tempo_duet(45,atoi(argv[2]));
    if (argc==2 && !strcmp(argv[1],"shared-reverb")) return check_shared_reverb(0,0);
    if (argc==2 && !strcmp(argv[1],"sequence-master")) return check_shared_reverb(1,1);
    if (argc==2 && !strcmp(argv[1],"sequence-reverb")) return check_shared_reverb(0,1);
    if (argc==2 && !strcmp(argv[1],"track-master")) return check_shared_reverb(1,0);
    if (argc==2 && !strcmp(argv[1],"drum-kit")) return check_drum_kit(-1,-1,0);
    if (argc==2 && !strcmp(argv[1],"sequence-echo")) return check_drum_kit(-1,-1,1);
    if (argc==4 && !strcmp(argv[1],"drum-kit")) return check_drum_kit(atoi(argv[2]),atoi(argv[3]),0);
    if (argc==3 && !strcmp(argv[1],"key-split")) return check_key_split(atoi(argv[2]));
    if (argc==3 && !strcmp(argv[1],"transpose")) return check_transpose(argv[2]);
    if (argc==5 && !strcmp(argv[1],"psg-delay")) return check_psg_delay(atoi(argv[2]),atoi(argv[3]),!strcmp(argv[4],"overlap"));
    if (argc==4 && !strcmp(argv[1],"wave-delay")) return check_psg_delay(3,atoi(argv[2]),!strcmp(argv[3],"overlap"));
    if (argc==4 && !strcmp(argv[1],"psg-bend")) return check_psg_pitch(atoi(argv[2]),atoi(argv[3]),0);
    if (argc==4 && !strcmp(argv[1],"psg-lfo")) return check_psg_pitch(atoi(argv[2]),atoi(argv[3]),1);
    if (argc==5 && !strcmp(argv[1],"psg-live")) return check_psg_live(atoi(argv[2]),argv[3],!strcmp(argv[4],"pan"));
    if (argc==7 && !strcmp(argv[1],"psg-attacks"))
        return check_psg_attacks(atoi(argv[2]),!strcmp(argv[3],"pan"),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]));
    if ((argc==4 || argc==5) && strcmp(argv[1],"track-key")==0) return check_track_key(atoi(argv[2]),atoi(argv[3]),argc==5 ? argv[4] : "");
    if (argc==5 && strcmp(argv[1],"group-voices")==0) return check_group_voices(atoi(argv[2]),atoi(argv[3]),atoi(argv[4]));
    if (argc==4 && strcmp(argv[1],"track-shot")==0) return check_track_shot(atoi(argv[2]),atoi(argv[3]));
    if (argc == 3 && strcmp(argv[1],"pcm-players")==0) return check_pcm_players(atoi(argv[2]),0);
    if (argc == 3 && strcmp(argv[1],"pcm-groups")==0) return check_pcm_players(atoi(argv[2]),1);
    if (argc == 3 && strcmp(argv[1],"psg-priority")==0) return check_psg_priority(atoi(argv[2]),0);
    if (argc == 3 && strcmp(argv[1],"psg-players")==0) return check_psg_priority(atoi(argv[2]),1);
    if (argc == 4 && (strcmp(argv[1],"tracks")==0 || strcmp(argv[1],"track-wave")==0)) return check_tracks(atoi(argv[2]),atoi(argv[3]),strcmp(argv[1],"track-wave")==0);
    if (argc == 3 && strcmp(argv[1],"noise")==0) return check_noise(atoi(argv[2]));
    if (argc == 3 && strcmp(argv[1],"wave")==0) return check_wave(atoi(argv[2]));
    if (argc == 3 && strcmp(argv[1],"sweep")==0) return check_sweep(atoi(argv[2]));
    if (argc == 10 && strcmp(argv[1],"square")==0) return check_square(argv);
    if (argc == 3 && strcmp(argv[1],"reverb")==0) return check_reverb(atoi(argv[2]));
    if (argc == 4 && strcmp(argv[1],"allocate")==0) return check_allocation(atoi(argv[2]),atoi(argv[3]));
    if ((argc == 6 || argc == 10) && strcmp(argv[1],"channel")==0) return check_channel(argc,argv);
    if (argc == 4 && strcmp(argv[1],"reader")==0) return check_reader(argv);
    if (argc != 3) return 1;
    unsigned voices = (unsigned)atoi(argv[1]), frames = (unsigned)atoi(argv[2]);
    if (voices > 12 || frames > 65536) return 1;
    size_t count = (size_t)frames * voices;
    uint8_t ga[12], gb[12];
    int8_t *input = malloc(count+1), *a = malloc(frames+1), *b = malloc(frames+1);
    int ok = input && a && b && fread(ga,1,voices,stdin) == voices &&
        fread(gb,1,voices,stdin) == voices && fread(input,1,count,stdin) == count &&
        mp2k_pcm_mix(input,ga,gb,voices,frames,a,b) &&
        fwrite(a,1,frames,stdout) == frames && fwrite(b,1,frames,stdout) == frames;
    free(input); free(a); free(b);
    return ok ? 0 : 1;
}
