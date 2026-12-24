// SPDX-License-Identifier: BSD-3-Clause
#include <tetorica/ga20.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "GA20 failed: %s\n", #expr); return 1; } } while (0)

int main(void) {
    static uint8_t rom[0x100000];
    float l[8], r[8];
    ga20 *c = malloc(ga20_size());
    CHECK(c && !ga20_init(c, 0) && !ga20_init(c, 32000001));
    CHECK(ga20_init(c, 3579545) && ga20_rate(c) == 894886.25);
    rom[16] = 255;
    rom[17] = 64;
    CHECK(ga20_rom(c, rom, 18));
    CHECK(!ga20_rom(c, NULL, 1) && !ga20_rom(c, rom, 0x100001));
    for (unsigned base = 0; base < 32; base += 8) {
        ga20_write(c, base, 1);
        ga20_write(c, base + 3, 2);
        ga20_write(c, base + 4, 252);
        ga20_write(c, base + 5, 10);
        ga20_write(c, base + 6, 2);
    }
    ga20_render(c, l, r, 2, 8);
    CHECK(l[0] == 381.0f/1024 && l[1] == l[0]);
    CHECK(ga20_get(c, 3, GA20_COUNTER) == 254 && ga20_get(c, 3, GA20_SECOND) == 8192);
    ga20_write(c, 28, 255);
    ga20_write(c, 29, 30);
    ga20_write(c, 6, 0);
    ga20_render(c, l+2, r+2, 6, 0);
    CHECK(l[2] == 889.0f/2048 && l[3] == 158.0f/1024 && l[4] == -0.125f);
    CHECK(!ga20_get(c, 3, GA20_ACTIVE) && ga20_get(c, 1, GA20_POSITION) == 18);
    for (unsigned i = 0; i < 8; ++i) {
        CHECK(l[i] == r[i]);
        printf("%.17g %.17g\n", l[i], r[i]);
    }
    ga20_write(c, 30, 2);
    CHECK(ga20_get(c, 3, GA20_POSITION) == 16);
    ga20_render(c, NULL, NULL, 3, 0);
    CHECK(!ga20_get(c, 3, GA20_ACTIVE));
    ga20_reset(c);
    CHECK(!ga20_get(c, 3, GA20_TRIGGERED));
    for (unsigned i = 0xffff0; i < sizeof rom; ++i) rom[i] = 1;
    CHECK(ga20_rom(c, rom, sizeof rom));
    ga20_write(c, 0, 255);
    ga20_write(c, 1, 255);
    ga20_write(c, 4, 255);
    ga20_write(c, 6, 2);
    ga20_render(c, NULL, NULL, 16, 0);
    CHECK(ga20_get(c, 0, GA20_POSITION) == 0 && ga20_get(c, 0, GA20_ACTIVE));
    ga20_render(c, NULL, NULL, 1, 0);
    CHECK(!ga20_get(c, 0, GA20_ACTIVE));
    free(c);
    return 0;
}
