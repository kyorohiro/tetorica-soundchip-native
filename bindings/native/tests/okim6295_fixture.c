// SPDX-License-Identifier: BSD-3-Clause
#include <tetorica/okim6295.h>
#include <stdlib.h>
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "MSM6295 failed: %s\n", #x); return 1; } } while (0)
int main(void) {
    static uint8_t rom[0x40000 + 256];
    float l[256], r[256];
    okim6295 *c = malloc(okim6295_size());
    CHECK(c && !okim6295_init(c, 0, 44100) && !okim6295_init(c, 0x40000001, 44100));
    CHECK(okim6295_init(c, 1320000, 8000));
    rom[10] = 64; rom[13] = 65;
    rom[64] = 0x17; rom[65] = 0xf0; rom[0x40040] = 0x1f;
    CHECK(okim6295_rom(c, rom, sizeof rom));
    CHECK(!okim6295_rom(c, NULL, 1) && !okim6295_rom(c, rom, 0x4000001));
    CHECK(!okim6295_write(c, 13, 0) && !okim6295_write(c, 11, 0x40));
    okim6295_write(c, 0, 0x81);
    CHECK(okim6295_status(c) == 0xf0);
    okim6295_write(c, 0, 0xf0);
    CHECK(okim6295_status(c) == 0xff);
    okim6295_render(c, l, r, 1, 8);
    CHECK(l[0] == 18.0f/2048 && r[0] == l[0] && okim6295_get(c, 3, OKI6295_CURSOR) == 1);
    okim6295_write(c, 0, 0x81);
    okim6295_write(c, 0, 0x13);
    CHECK(okim6295_get(c, 0, OKI6295_ATTENUATION) == 0);
    okim6295_write(c, 0, 0x38);
    CHECK(okim6295_status(c) == 0xf8);
    okim6295_write(c, 15, 1);
    okim6295_render(c, l, NULL, 1, 0);
    CHECK(l[0] == -24.0f/2048);
    okim6295_render(c, NULL, NULL, 2, 0);
    CHECK(okim6295_status(c) == 0xf0);
    okim6295_write(c, 14, 128);
    okim6295_write(c, 17, 3);
    CHECK(okim6295_rom_offset(c, 0x102) == 0x30102);
    CHECK(okim6295_rom_offset(c, 0x10002) == 0x30002);
    okim6295_reset(c);
    CHECK(okim6295_rom_offset(c, 0x102) == 0x102);
    okim6295_write(c, 0, 0x81);
    okim6295_write(c, 0, 0x10);
    CHECK(okim6295_status(c) == 0xf1);

    CHECK(okim6295_init(c, 0x80000000u | 1000000u, 44100));
    rom[13] = 255;
    for (unsigned i = 64; i < 256; ++i) rom[i] = (uint8_t)(i * 73);
    CHECK(okim6295_rom(c, rom, sizeof rom));
    okim6295_write(c, 0, 0x81);
    okim6295_write(c, 0, 0xa1);
    okim6295_render(c, l, r, 71, 0);
    okim6295_write(c, 12, 0);
    okim6295_write(c, 0, 0x10);
    okim6295_render(c, l+71, r+71, 185, 0);
    for (unsigned i = 0; i < 256; ++i) {
        CHECK(l[i] == r[i]);
        printf("%.17g\n", l[i]);
    }
    free(c);
    return 0;
}
