// SPDX-License-Identifier: BSD-3-Clause
#include <tetorica/mikey.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Mikey failed: %s\n", #x); return 1; } } while (0)
int main(void) {
    mikey *m = malloc(mikey_size());
    float l[512], r[512];
    CHECK(m && !mikey_init(m, 0) && mikey_init(m, 16000000));
    CHECK(mikey_rate(m) == 1000000);
    const unsigned writes[][2] = {
        {32,77},{33,1},{36,2},{37,24},{40,51},{41,1},{44,0},{45,31},
        {48,201},{49,231},{51,123},{52,7},{55,192},{53,185},{58,220},
        {64,210},{65,56},{68,51},{80,8}
    };
    for (unsigned i=0;i<sizeof writes/sizeof writes[0];++i)
        mikey_write(m, writes[i][0], (uint8_t)writes[i][1]);
    mikey_render(m,l,r,1,0);
    CHECK(mikey_get(m,0,MIKEY_OUTPUT)==77 && !mikey_get(m,1,MIKEY_OUTPUT));
    mikey_render(m,l+1,r+1,511,0);
    CHECK(mikey_get(m,3,MIKEY_OUTPUT)==-36 && mikey_get(m,3,MIKEY_RIGHT)==0);
    for (unsigned i=0;i<512;++i) printf("%d %d\n",(int)(l[i]*32768),(int)(r[i]*32768));
    mikey_render(m,l,r,512,15);
    CHECK(!l[0] && !r[0] && mikey_get(m,0,MIKEY_COUNT)==2);
    mikey_reset(m);
    CHECK(!mikey_get(m,0,MIKEY_OUTPUT));
    free(m);
    return 0;
}
