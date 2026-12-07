// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_MP2K_PCM_H
#define TETORICA_MP2K_PCM_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mp2k_pcm_reader mp2k_pcm_reader;
#define MP2K_PCM_ONESHOT UINT32_MAX
#define MP2K_PCM_FIXED_STEP UINT32_C(0x00800000)

// Borrows the signed wave until destroy. end is exclusive and wave[end] must
// exist for interpolation. For one-shot playback use end = size - 1.
// For pitched playback step is the low 32 bits of frequency * rate coefficient.
mp2k_pcm_reader *mp2k_pcm_reader_create(const int8_t *wave, uint32_t size,
    uint32_t loop_start, uint32_t end, uint32_t step);
void mp2k_pcm_reader_destroy(mp2k_pcm_reader *reader);
void mp2k_pcm_reader_set_step(mp2k_pcm_reader *reader, uint32_t step);
// Readers retain position across calls. Each active slot needs a separate
// reader. Gain and output conventions match mp2k_pcm_mix.
int mp2k_pcm_render(mp2k_pcm_reader *const *readers, const uint8_t *gain_a,
    const uint8_t *gain_b, unsigned voices, uint32_t frames,
    int8_t *fifo_a, int8_t *fifo_b);

// One keyed PCM slot. Borrows its reader exclusively until destruction.
// The first rendered sample starts an envelope update; subsequent updates
// occur every update_frames samples, independent of render block size.
typedef struct mp2k_pcm_channel mp2k_pcm_channel;
mp2k_pcm_channel *mp2k_pcm_channel_create(mp2k_pcm_reader *reader,
    uint32_t update_frames, uint8_t attack, uint8_t decay,
    uint8_t sustain, uint8_t release);
// Same channel, with a per-note pseudo-echo level and duration in updates.
// A zero level disables the tail; a nonzero level lasts at least one update.
mp2k_pcm_channel *mp2k_pcm_channel_create_with_echo(mp2k_pcm_reader *reader,
    uint32_t update_frames, uint8_t attack, uint8_t decay, uint8_t sustain,
    uint8_t release, uint8_t echo_level, uint8_t echo_updates);
enum mp2k_pcm_stage {
    MP2K_PCM_IDLE, MP2K_PCM_ATTACK, MP2K_PCM_DECAY, MP2K_PCM_SUSTAIN,
    MP2K_PCM_RELEASE, MP2K_PCM_TAIL
};
// IDLE means the slot can be reused. A silent release or tail can still be active.
enum mp2k_pcm_stage mp2k_pcm_channel_stage(const mp2k_pcm_channel *channel);
uint8_t mp2k_pcm_channel_level(const mp2k_pcm_channel *channel);
void mp2k_pcm_channel_destroy(mp2k_pcm_channel *channel);
// Applied at the next update. Volume, pan, velocity and drum pan are 0..127;
// master is 0..15. Defaults are 127, 64, 127, 64 and 15 respectively.
void mp2k_pcm_channel_volume_offset(mp2k_pcm_channel *channel,int offset);
void mp2k_pcm_channel_pan_offset(mp2k_pcm_channel *channel,int offset);
int mp2k_pcm_channel_controls(mp2k_pcm_channel *channel, unsigned volume,
    unsigned pan, unsigned velocity, unsigned drum_pan, unsigned master);
void mp2k_pcm_channel_key_off(mp2k_pcm_channel *channel);
// Each slot and its reader must be distinct. Outputs follow mp2k_pcm_mix.
int mp2k_pcm_channel_render(mp2k_pcm_channel *const *channels, unsigned voices,
    uint32_t frames, int8_t *fifo_a, int8_t *fifo_b);

// Select a physical slot before the next driver update. NULL or idle channels
// are free. Tracks are ordered as in the driver; priorities are resolved bytes.
// Returns a zero-based slot or -1. The caller owns and replaces the selected
// channel. This query leaves all channels and metadata unchanged.
int mp2k_pcm_choose_slot(mp2k_pcm_channel *const *channels, const uint32_t *tracks,
    const uint8_t *priorities, unsigned count, uint32_t track, uint8_t priority);

// Shared post-mix reverb. update_frames selects an observed AKLE rate mode.
// Process distinct signed FIFO buffers in place, including silence after key-off.
// Pass the effective 0..127 depth at each block (split at driver updates
// when changing depth). Depth zero still advances and records history.
typedef struct mp2k_pcm_reverb mp2k_pcm_reverb;
mp2k_pcm_reverb *mp2k_pcm_reverb_create(unsigned update_frames);
void mp2k_pcm_reverb_destroy(mp2k_pcm_reverb *reverb);
int mp2k_pcm_reverb_process(mp2k_pcm_reverb *reverb, unsigned depth,
    uint32_t frames, int8_t *fifo_a, int8_t *fifo_b);

// Dry PCM stage. Each frame contains one signed sample per voice (0..12).
// Gains are resolved byte coefficients, constant for this block. In the AKLE
// reference FIFO A is right, FIFO B is left. Buffers must not overlap.
// Zero voices writes silence. Returns 0 on invalid input before writing.
int mp2k_pcm_mix(const int8_t *samples, const uint8_t *gain_a,
                 const uint8_t *gain_b, unsigned voices, uint32_t frames,
                 int8_t *fifo_a, int8_t *fifo_b);
#ifdef __cplusplus
}
#endif
#endif
