// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/ymz280b.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    ymz280b *chip = ymz280b_create();
    FILE *out = fopen(argv[2],"wb");
    if (!chip || !out) return 1;
    char cmd;
    unsigned a,b,c;
    while (scanf(" %c",&cmd) == 1) {
        if (cmd == 'W' || cmd == 'M') {
            if (scanf("%u%u",&a,&b) != 2) return 1;
            if (cmd == 'W') ymz280b_write(chip,a,b);
            else if (!ymz280b_mute(chip,a,b)) return 1;
        } else if (cmd == 'L') {
            if (scanf("%u%u%u",&a,&b,&c) != 3 || c > 1024) return 1;
            uint8_t bytes[1024];
            for (unsigned i=0;i<c;i++) {
                unsigned x;
                if (scanf("%u",&x)!=1) return 1;
                bytes[i]=x;
            }
            if (!ymz280b_load_rom(chip,bytes,c,b,a)) return 1;
        } else if (cmd == 'R') {
            float l[4096],r[4096];
            if (scanf("%u",&a)!=1 || a>4096) return 1;
            ymz280b_render(chip,l,r,a);
            if (fwrite(l,sizeof(float),a,out)!=a || fwrite(r,sizeof(float),a,out)!=a) return 1;
        } else if (cmd == 'X') ymz280b_reset(chip);
        else return 1;
    }
    ymz280b_destroy(chip);
    return fclose(out)!=0;
}
