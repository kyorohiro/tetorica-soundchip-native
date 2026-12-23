// SPDX-License-Identifier: BSD-3-Clause
#include <tetorica/multipcm.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
    const uint8_t data[]={0,0,12,0,1,255,252,0,240,0,15,0,64,171,128,32};
    float l[128],r[128];
    multipcm *c=calloc(1,multipcm_size());
    if(!c)return 1;
    multipcm_init(c,9878400);
    multipcm_rom(c,data,sizeof(data));
    multipcm_write(c,1,30);
    const unsigned reg[]={3,1,5,4},val[]={16,0,1,128};
    for(unsigned i=0;i<4;i++){
        multipcm_write(c,2,reg[i]);
        multipcm_write(c,0,val[i]);
    }
    multipcm_render(c,l,r,128,0);
    int ok=l[1]>.12f && r[1]==l[1] && l[2]<0 && multipcm_get(c,27,MP_POSITION)==2;
    for(int i=0;i<128;i++)printf("%.9g %.9g\n",l[i],r[i]);
    multipcm_render(c,l,r,128,1u<<27);
    ok=ok && !l[1] && !r[1];
    free(c);
    return !ok;
}
