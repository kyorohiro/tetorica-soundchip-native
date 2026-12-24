// SPDX-License-Identifier: BSD-3-Clause
// Tetorica Lynx audio model. See NOTICE for specifications and comparison sources.
#include <tetorica/mikey.h>
#include <string.h>

typedef struct {
    unsigned count, done, shift;
} timer_state;

struct mikey {
    uint32_t clock;
    unsigned time, pending;
    uint8_t regs[128];
    timer_state timers[8];
};

// Timer 1 -> 3 -> 5 -> 7 -> audio 0 -> 1 -> 2 -> 3 -> timer 1.
static unsigned base(unsigned stage) { return 4 + 8 * stage; }
static int signed_byte(unsigned value) { return value < 128 ? (int)value : (int)value - 256; }

uint32_t mikey_size(void) { return sizeof(mikey); }
int mikey_init(mikey *m, uint32_t clock) {
    if (!m || clock == 0 || clock > 32000000) return 0;
    memset(m, 0, sizeof *m);
    m->clock = clock;
    return 1;
}
void mikey_reset(mikey *m) { mikey_init(m, m->clock); }
double mikey_rate(const mikey *m) { return m->clock / 16.0; }

static void shift(mikey *m, unsigned stage) {
    uint8_t *r = &m->regs[stage * 8];
    timer_state *t = &m->timers[stage];
    unsigned mask = (r[1] & 63) | ((r[1] & 192) << 4) | (r[5] & 128);
    unsigned bit = 1;
    for (unsigned bits = t->shift & mask; bits; bits &= bits - 1) bit ^= 1;
    t->shift = ((t->shift << 1) & 4095) | bit;
    int delta = signed_byte(r[0]);
    int out = (r[5] & 32 ? signed_byte(r[2]) : 0) + (bit ? delta : -delta);
    r[2] = (uint8_t)(out < -128 ? -128 : out > 127 ? 127 : out);
}

static void pulse(mikey *m, unsigned i) {
    timer_state *t = &m->timers[i];
    if (t->count) {
        --t->count;
        return;
    }
    t->done = 1;
    if (m->regs[base(i)+1] & 16) t->count = m->regs[base(i)];
    if (i >= 4) shift(m, i);
    unsigned next = (i+1) & 7;
    if ((m->regs[base(next)+1] & 15) == 15) m->pending |= 1u << next;
}

void mikey_write(mikey *m, unsigned reg, uint8_t value) {
    if (reg >= 128) return;
    unsigned old = m->regs[reg];
    m->regs[reg] = value;
    if (reg >= 64 || (reg < 32 && !(reg & 4))) return;
    unsigned i = reg >> 3;
    timer_state *t = &m->timers[i];
    switch (reg & 7) {
    case 3: t->shift = (t->shift & 0xf00) | value; break;
    case 5:
        if (value & 64) t->done = 0;
        if ((old ^ value) & 15) m->pending &= ~(1u << i);
        break;
    case 6: t->count = value; break;
    case 7:
        if (value & 2) pulse(m, i);
        t->done = (value & 8) != 0;
        t->shift = (t->shift & 255) | ((value & 240) << 4);
        break;
    }
}

static unsigned gain(const mikey *m, unsigned ch, unsigned side) {
    unsigned mask = 1u << (ch + side);
    if (m->regs[0x50] & mask) return 0;
    return (m->regs[0x44] & mask) ? (m->regs[0x40+ch] >> side) & 15 : 15;
}

void mikey_render(mikey *m, float *left, float *right, unsigned frames, uint32_t mute_mask) {
    int gl[4], gr[4];
    for (unsigned ch = 0; ch < 4; ++ch) {
        gl[ch] = mute_mask & (1u << ch) ? 0 : (int)gain(m, ch, 4);
        gr[ch] = mute_mask & (1u << ch) ? 0 : (int)gain(m, ch, 0);
    }
    for (unsigned n = 0; n < frames; ++n) {
        int l = 0, r = 0;
        for (unsigned ch = 0; ch < 4; ++ch) {
            int out = signed_byte(m->regs[0x22+ch*8]);
            l += gl[ch]*out;
            r += gr[ch]*out;
        }
        if (left) left[n] = l / 8192.0f;
        if (right) right[n] = r / 8192.0f;
        // Service pending links in stage order before the next divider edge.
        for (unsigned i = 0; m->pending && i < 8; ++i) {
            if (!(m->pending & (1u << i))) continue;
            m->pending &= ~(1u << i);
            unsigned ctrl = m->regs[base(i)+1];
            if ((ctrl & 15) == 15 && (!m->timers[i].done || (ctrl & 0x50))) pulse(m, i);
        }
        ++m->time;
        for (unsigned i = 0; i < 8; ++i) {
            unsigned ctrl = m->regs[base(i)+1], select = ctrl & 7;
            if (!(ctrl & 8) || select == 7 || (m->timers[i].done && !(ctrl & 0x50))) continue;
            if (!(m->time & ((1u << select)-1))) pulse(m, i);
        }
    }
}

int32_t mikey_get(const mikey *m, unsigned ch, unsigned field) {
    if (ch >= 4) return 0;
    const uint8_t *r = &m->regs[32+8*ch];
    const timer_state *t = &m->timers[ch+4];
    switch (field) {
    case MIKEY_VOLUME: return signed_byte(r[0]);
    case MIKEY_OUTPUT: return signed_byte(r[2]);
    case MIKEY_SHIFT: return (int)t->shift;
    case MIKEY_COUNT: return (int)t->count;
    case MIKEY_BACKUP: return r[4];
    case MIKEY_CONTROL: return r[5];
    case MIKEY_FEEDBACK: return r[1];
    case MIKEY_DONE: return (int)t->done;
    case MIKEY_LEFT: return (int)gain(m, ch, 4);
    case MIKEY_RIGHT: return (int)gain(m, ch, 0);
    default: return 0;
    }
}
