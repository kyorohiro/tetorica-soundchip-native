// SPDX-License-Identifier: BSD-3-Clause
#include <tetorica/upd7759.h>
#include <stdlib.h>
#include <stdio.h>

int main(void) {
    const uint8_t rom[]={0,0,0,0,0,0,4,0,0,0x89,3,0x77,0xae,0};
    const uint8_t fifo[]={255,0,0,0,0,0x89,3,0x77,0xae,0,0};
    upd7759 *c=malloc(upd7759_size());
    for (unsigned mode=0;mode<2;mode++) {
        if (!upd7759_init(c,640000u|(mode<<31)) || upd7759_rate(c)!=160000) return 1;
        if (!mode && !upd7759_rom(c,rom,sizeof rom)) return 2;
        upd7759_write(c,1,0);
        upd7759_write(c,1,1);
        if (mode) for (unsigned i=0;i<sizeof fifo;i++) upd7759_write(c,2,fifo[i]);
        float left[150],right[150];
        upd7759_render(c,left,right,150,0);
        if (upd7759_get(c,UPD7759_BUSY) || left[90]!=0 || left[91]*256!=10 ||
            left[101]*256!=29 || left[111]*256!=24 || left[121]*256!=2 || left[131]!=0) return 3;
        for (unsigned i=0;i<150;i++) {
            if (left[i]!=right[i]) return 4;
            printf("%d\n",(int)(left[i]*256));
        }
    }
    free(c);
    return 0;
}
