// SPDX-License-Identifier: BSD-3-Clause
#include <tetorica/ga20.h>
#include <string.h>

typedef struct {
    uint8_t reg[8], active, triggered;
    uint32_t start, second, position, gain, counter;
} ga20_voice;

struct ga20 {
    const uint8_t *rom;
    uint32_t size, clock;
    ga20_voice voice[4];
};

uint32_t ga20_size(void) { return sizeof(ga20); }

void ga20_reset(ga20 *chip) {
    memset(chip->voice, 0, sizeof chip->voice);
    for (unsigned i = 0; i < 4; ++i) chip->voice[i].counter = 256;
}

int ga20_init(ga20 *chip, uint32_t clock_hz) {
    if (!chip || !clock_hz || clock_hz > 32000000) return 0;
    chip->clock = clock_hz;
    chip->rom = NULL;
    chip->size = 0;
    ga20_reset(chip);
    return 1;
}

double ga20_rate(const ga20 *chip) { return chip->clock / 4.0; }

int ga20_rom(ga20 *chip, const uint8_t *bytes, uint32_t size) {
    if (size > 0x100000 || (!bytes && size)) return 0;
    chip->rom = bytes;
    chip->size = size;
    return 1;
}

void ga20_write(ga20 *chip, unsigned address, uint8_t value) {
    ga20_voice *v = &chip->voice[(address >> 3) & 3];
    unsigned reg = address & 7;
    v->reg[reg] = value;
    if (reg == 5) v->gain = value * 256u / (value + 10u);
    if (reg != 6) return;
    v->active = (value & 2) != 0;
    if (!v->active) return;
    v->triggered = 1;
    v->position = v->start = (v->reg[0] << 4) | (v->reg[1] << 12);
    v->second = (v->reg[2] << 4) | (v->reg[3] << 12);
    v->counter = 256;
}

void ga20_render(ga20 *chip, float *left, float *right, unsigned frames, uint32_t mute_mask) {
    float *out = left ? left : right;
    if (out) memset(out, 0, sizeof(float) * frames);
    for (unsigned ch = 0; ch < 4; ++ch) {
        ga20_voice *v = &chip->voice[ch];
        unsigned i = 0;
        while (i < frames && v->active) {
            int byte = v->position < chip->size ? chip->rom[v->position] : 0;
            if (!byte) {
                v->active = 0;
                break;
            }
            // A live rate write can move the threshold past the current counter.
            unsigned rate = v->reg[4];
            unsigned ticks = v->counter > rate ? v->counter - rate : 1;
            if (ticks > frames - i) ticks = frames - i;
            v->counter -= ticks;
            if (v->counter <= rate) {
                v->counter = 256;
                v->position = (v->position + 1) & 0xfffff;
            }
            unsigned end = i + ticks;
            if (out && !(mute_mask & (1u << ch))) {
                float sample = (byte - 128) * (int)v->gain / 131072.0f;
                while (i < end) out[i++] += sample;
            } else i = end;
        }
    }
    if (left && right && left != right) memcpy(right, left, sizeof(float) * frames);
}

uint32_t ga20_get(const ga20 *chip, unsigned ch, unsigned field) {
    if (ch >= 4) return 0;
    const ga20_voice *v = &chip->voice[ch];
    switch (field) {
    case GA20_ACTIVE: return v->active;
    case GA20_TRIGGERED: return v->triggered;
    case GA20_START: return v->start;
    case GA20_SECOND: return v->second;
    case GA20_POSITION: return v->position;
    case GA20_RATE_CODE: return v->reg[4];
    case GA20_VOLUME: return v->reg[5];
    case GA20_GAIN: return v->gain;
    case GA20_COUNTER: return v->counter;
    default: return 0;
    }
}
