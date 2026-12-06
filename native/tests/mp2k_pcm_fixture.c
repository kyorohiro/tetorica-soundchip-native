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

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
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
