// SPDX-License-Identifier: BSD-3-Clause
#include <tetorica/k007232.h>
#include <stdio.h>
#include <stdlib.h>
int main(void) {
    k007232 *c = malloc(k007232_size());
    const uint8_t rom[] = {65,63,70,128};
    float l[133], r[133];
    if (!c || !k007232_init(c,3579545) || k007232_rate(c)!=27965 ||
        !k007232_rom(c,rom,sizeof rom)) return 1;
    for (unsigned b=0;b<=6;b+=6) {
        k007232_write(c,b,224);
        k007232_write(c,b+1,15);
    }
    k007232_write(c,19,100);
    k007232_write(c,13,2);
    k007232_write(c,31,5);
    k007232_write(c,11,0);
    k007232_render(c,l,r,129,2);
    k007232_render(c,l+129,r+129,4,0);
    if (k007232_get(c,0,K007232_ACTIVE) || !k007232_get(c,1,K007232_ACTIVE) ||
        l[128]*32768!=255 || r[128]!=0 || l[129]*32768!=-255 || r[131]*32768!=100) return 2;
    for (unsigned i=0;i<133;i++) printf("%d %d\n",(int)(32768*l[i]),(int)(32768*r[i]));
    free(c);
    return 0;
}
