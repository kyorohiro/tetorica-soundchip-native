// SPDX-License-Identifier: BSD-3-Clause
#include "tetorica/mea8000.h"
#include <stdio.h>

int main(int argc,char **argv) {
    if (argc!=2) return 1;
    FILE *file=fopen(argv[1],"wb");
    mea8000 *v=mea8000_create();
    if (!file || !v) return 1;
    char cmd;
    unsigned n;
    while (scanf(" %c %u",&cmd,&n)==2) {
        if (cmd=='F') {
            uint8_t bytes[256];
            if (n>sizeof(bytes)/4) return 1;
            for (unsigned i=0;i<n*4;i++) {
                unsigned b;
                if (scanf("%u",&b)!=1 || b>255) return 1;
                bytes[i]=(uint8_t)b;
            }
            if (!mea8000_set_frames(v,bytes,n)) return 1;
        } else if (cmd=='P') mea8000_start(v,(uint8_t)n);
        else if (cmd=='S') mea8000_stop(v);
        else if (cmd=='N') mea8000_seed_noise(v,n);
        else if (cmd=='R') {
            float pcm[37];
            while (n) {
                unsigned count=n>37 ? 37 : n;
                mea8000_render(v,pcm,count);
                if (fwrite(pcm,sizeof(float),count,file)!=count) return 1;
                n-=count;
            }
        } else return 1;
    }
    mea8000_destroy(v);
    return fclose(file)!=0;
}
