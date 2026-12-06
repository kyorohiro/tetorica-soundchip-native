// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_pcm.h"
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

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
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
