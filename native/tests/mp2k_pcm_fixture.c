// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mp2k_pcm.h"
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    unsigned voices = (unsigned)atoi(argv[1]), frames = (unsigned)atoi(argv[2]);
    if (voices > 12 || frames > 65536) return 1;
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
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
