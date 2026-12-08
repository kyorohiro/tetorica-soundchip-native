// SPDX-License-Identifier: BSD-3-Clause
// Replay the parity test's text commands; write interleaved host-endian float32.
#include "tetorica/t6w28.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    t6w28 *chip = t6w28_create((uint32_t)strtoul(argv[1], NULL, 10));
    FILE *out = fopen(argv[2], "wb");
    if (!out || !chip) return 1;
    char op;
    unsigned a, b, c;
    while (scanf(" %c", &op) == 1) {
        if (op == 'W' && scanf("%u %u", &a, &b) == 2) t6w28_write(chip, a, (uint8_t)b);
        else if (op == 'M' && scanf("%u %u %u", &a, &b, &c) == 3) t6w28_set_mutes(chip, a, b, c);
        else if (op == 'Z') t6w28_reset(chip);
        else if (op == 'R' && scanf("%u", &a) == 1) {
            float left[64], right[64];
            while (a) {
                unsigned n = a < 64 ? a : 64;
                t6w28_render(chip, left, right, n);
                for (unsigned i = 0; i < n; ++i) {
                    float pair[] = {left[i], right[i]};
                    if (fwrite(pair, sizeof(float), 2, out) != 2) return 1;
                }
                a -= n;
            }
        } else return 1;
    }
    t6w28_destroy(chip);
    return fclose(out) != 0;
}
