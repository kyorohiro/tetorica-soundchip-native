// SPDX-License-Identifier: BSD-3-Clause
// See NOTICE for comparison sources. The host owns the sample memory.
#include <tetorica/k007232.h>
#include <string.h>

typedef struct {
    uint32_t start, bank, pos;
    int period, remaining;
    uint8_t active, triggered, left, right;
} voice;

struct k007232 {
    uint32_t clock, size;
    const uint8_t *rom;
    uint8_t regs[14];
    voice channels[2];
};

uint32_t k007232_size(void) { return sizeof(k007232); }

void k007232_reset(k007232 *chip) {
    memset(chip->regs, 0, sizeof chip->regs);
    memset(chip->channels, 0, sizeof chip->channels);
    for (unsigned i = 0; i < 2; ++i) {
        voice *v = chip->channels+i;
        v->period = v->remaining = 4096;
    }
    chip->channels[0].left = chip->channels[1].right = 255;
}

int k007232_init(k007232 *chip, uint32_t clock_hz) {
    if (!chip || clock_hz < 128 || clock_hz > 32000000) return 0;
    chip->clock = clock_hz;
    chip->rom = NULL;
    chip->size = 0;
    k007232_reset(chip);
    return 1;
}
double k007232_rate(const k007232 *chip) { return chip->clock / 128; }

int k007232_rom(k007232 *chip, const uint8_t *bytes, uint32_t size) {
    if (size > 0x2000000 || (!bytes && size)) return 0;
    chip->rom = bytes;
    chip->size = size;
    return 1;
}

void k007232_write(k007232 *chip, unsigned reg, uint8_t value) {
    if (reg == 31) {
        if (value != 5 && value != 11) return;
        reg = value;
    }
    if (reg >= 20 && reg <= 21) {
        chip->channels[reg-20].bank = (uint32_t)value << 17;
    } else if (reg >= 16 && reg < 20) {
        voice *v = &chip->channels[(reg-16)/2];
        if (reg&1) v->right = value;
        else v->left = value;
    } else if (reg < 14) {
        chip->regs[reg] = value;
        if (reg >= 12) return;
        voice *v = &chip->channels[reg/6];
        const uint8_t *r = &chip->regs[6*(reg/6)];
        if (reg%6 == 5) {
            v->active = v->triggered = 1;
            v->pos = v->start;
            v->remaining = 4096;
        } else if (reg%6 >= 2) {
            v->start = r[2] + 256u*r[3] + 65536u*(r[4]&1);
        } else {
            int mode = (r[1]>>4)&3;
            v->period = mode == 1 ? 16*r[0] : mode == 2 ? 256*(r[1]&15)
                : 4096 - 256*(r[1]&15) - r[0];
            if (!v->period) v->period = 4096;
        }
    }
}

void k007232_render(k007232 *chip, float *left, float *right, unsigned frames, uint32_t mute) {
    for (unsigned i = 0; i < frames; ++i) {
        int l = 0, r = 0;
        for (unsigned ch = 0; ch < 2; ++ch) {
            voice *v = chip->channels+ch;
            if (!v->active || v->bank+v->pos >= chip->size) continue;
            if (!(mute & (1u<<ch))) {
                int sample = (chip->rom[v->bank+v->pos]&127) - 64;
                l += sample*v->left;
                r += sample*v->right;
            }
            v->remaining -= 32;
            while (v->remaining < 0 && v->active) {
                v->remaining += v->period;
                ++v->pos;
                uint32_t next = v->bank+(v->pos&0x1ffff);
                if (next >= chip->size) v->active = 0;
                else if (v->pos == 0x20000 || (chip->rom[next]&128)) {
                    if (chip->regs[13] & (1u<<ch)) v->pos = v->start;
                    else v->active = 0;
                }
            }
        }
        if (left) left[i] = l/32768.0f;
        if (right) right[i] = r/32768.0f;
    }
}

uint32_t k007232_get(const k007232 *chip, unsigned ch, unsigned field) {
    if (ch >= 2) return 0;
    const voice *v = chip->channels+ch;
    switch (field) {
    case K007232_ACTIVE: return v->active;
    case K007232_TRIGGERED: return v->triggered;
    case K007232_START: return v->bank+v->start;
    case K007232_BANK: return v->bank>>17;
    case K007232_POSITION: return v->bank+v->pos;
    case K007232_RATE_CODE: return 4096-v->period;
    case K007232_LEFT: return v->left;
    case K007232_RIGHT: return v->right;
    case K007232_COUNTER: return v->remaining;
    case K007232_LOOP: return (chip->regs[13]>>ch)&1;
    default: return 0;
    }
}
