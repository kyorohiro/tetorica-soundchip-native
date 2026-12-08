// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/k054539.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    k054539 *chip = k054539_create(atoi(argv[1]));
    FILE *out = fopen(argv[2],"wb");
    if (!chip || !out) return 1;
    char cmd;
    unsigned a,b,c;
    while (scanf(" %c",&cmd) == 1) {
        if (cmd == 'W' || cmd == 'M') {
            if (scanf("%u%u",&a,&b) != 2) return 1;
            if (cmd == 'W') k054539_write(chip,a,b);
            else if (!k054539_mute(chip,a,b)) return 1;
        } else if (cmd == 'L') {
            if (scanf("%u%u%u",&a,&b,&c) != 3 || c > 1024) return 1;
            uint8_t bytes[1024];
            for (unsigned i=0;i<c;i++) {
                unsigned x;
                if (scanf("%u",&x)!=1) return 1;
                bytes[i]=x;
            }
            if (!k054539_load_rom(chip,bytes,c,b,a)) return 1;
        } else if (cmd == 'R') {
            float l[4096],r[4096];
            if (scanf("%u",&a)!=1 || a>4096) return 1;
            k054539_render(chip,l,r,a);
            if (fwrite(l,sizeof(float),a,out)!=a || fwrite(r,sizeof(float),a,out)!=a) return 1;
        } else if (cmd == 'X') k054539_reset(chip);
        else return 1;
    }
    k054539_destroy(chip);
    return fclose(out)!=0;
}
