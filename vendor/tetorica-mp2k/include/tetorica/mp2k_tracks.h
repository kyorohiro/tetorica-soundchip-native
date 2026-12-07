// SPDX-License-Identifier: BSD-3-Clause
#ifndef TETORICA_MP2K_TRACKS_H
#define TETORICA_MP2K_TRACKS_H
#include "mp2k_pcm.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mp2k_tracks mp2k_tracks;
/* A tick-based score for one player. Events at equal ticks run in array order.
   Tempo uses the MP2K TEMPO operand (1..255, 75 = nominal 150 BPM at 24 PPQ).
   KEYSH uses a signed semitone encoded in one byte; TUNE uses 0..127 (64 = centre).
   BEND uses a raw operand (64 = centre); BENDR is the range in semitones (initially 2).
   VOL and PAN set one track control (0..127, pan centre 64) for PCM and PSG.
   VOICE selects program value (0..127) on track for subsequent notes.
   An undefined program leaves the previous selection in place.
   PRIO sets a track offset (0..255, initially 0). New notes add it to priority modulo 256.
   PCM_ECHO uses value for the level and velocity for the duration in driver updates (both 0..255).
   Later PCM note-ons latch both values. Level zero disables the tail.
   REVERB sets the shared PCM mixer depth (0..127); track is ignored. Nonzero depth
   requires a supported mixer update length. Both players share the same history.
   PCM_MASTER sets the shared PCM master (0..15, initially 15); track is ignored.
   Tagged note events use reserved[0..2] as a nonzero little-endian 24-bit identity.
   Note-on uses the track's selected program and controls. */
enum mp2k_event_kind { MP2K_NOTE_ON=1, MP2K_NOTE_OFF=2, MP2K_TEMPO=3, MP2K_VOICE=4, MP2K_VOL=5, MP2K_PAN=6,
    MP2K_BEND=7, MP2K_BENDR=8, MP2K_LFOS=9, MP2K_MOD=10, MP2K_LFODL=11,
    MP2K_KEYSH=12, MP2K_TUNE=13, MP2K_PRIO=14, MP2K_PCM_ECHO=15, MP2K_REVERB=16, MP2K_PCM_MASTER=17,
    MP2K_TAGGED_NOTE_ON=18, MP2K_TAGGED_NOTE_OFF=19, MP2K_PCM_PAN_LFO=20, MP2K_PCM_VOLUME_LFO=21 };
typedef struct {
    uint32_t tick;
    uint8_t kind,track,value,velocity,priority,reserved[3];
} mp2k_event;
typedef struct mp2k_sequence mp2k_sequence;
/* Copies the ordered events. The tracks instance must outlive the sequence. */
mp2k_sequence *mp2k_sequence_create(mp2k_tracks *player,unsigned slot,unsigned initial_tempo,
    const mp2k_event *events,size_t count);
/* Preview transport: rewind this slot, silence its owned voices and restore its track controls.
   Both players retain their groups and the shared master/reverb history. Call between updates. */
void mp2k_sequence_restart(mp2k_sequence *sequence);
void mp2k_sequence_destroy(mp2k_sequence *sequence);
/* Repeat the suffix of a compiled (tempo 75) score. Fractions are the positive
   remainders of exact event ticks before ceiling. Configure before stepping. */
int mp2k_sequence_set_loop(mp2k_sequence *seq,size_t first,uint32_t whole,uint64_t remainder,
    uint64_t denominator,const uint64_t *fractions,size_t count);
/* Call once before each driver update; returns the number of events dispatched.
   The first update dispatches tick zero. After the last finite event, audio renders
   continue normally and this function returns zero. */
size_t mp2k_sequence_step(mp2k_sequence *sequence);
/* Two ordered player slots, 16 zero-based tracks per slot, 128 programs per group and 1..12 PCM slots.
   Noise profiles match mp2k_noise_profile. PCM sample memory is borrowed; packed Wave programs are copied. */
mp2k_tracks *mp2k_tracks_create(unsigned profile, unsigned update_frames, unsigned host_rate, unsigned slots);
void mp2k_tracks_destroy(mp2k_tracks *player);
/* Pass MP2K_PCM_ONESHOT as loop for fixed or pitched one-shot playback.
   Fixed-rate PCM. wave has length+1 readable signed bytes. */
int mp2k_tracks_pcm_program(mp2k_tracks *player,unsigned program,const int8_t *wave,
    uint32_t length,uint32_t loop,unsigned attack,unsigned decay,unsigned sustain,unsigned release);
int mp2k_tracks_group_pcm_program(mp2k_tracks *player,unsigned group,unsigned program,const int8_t *wave,
    uint32_t length,uint32_t loop,unsigned attack,unsigned decay,unsigned sustain,unsigned release);
/* Key-tracked PCM, rate1024 in units of 1/1024 Hz at root_key (0..127).
   Same borrowed buffer and loop bounds as fixed PCM. Requires a driver update length. */
int mp2k_tracks_group_pitched_pcm_program(mp2k_tracks *player,unsigned group,unsigned program,
    const int8_t *wave,uint32_t length,uint32_t loop,uint32_t rate1024,unsigned root_key,
    unsigned attack,unsigned decay,unsigned sustain,unsigned release);
/* Apply before rendering the target update. Signed bend -64..63, range 0..127
   semitones. Applies to held and subsequent pitched PCM notes on this track. */
int mp2k_tracks_player_pcm_bend(mp2k_tracks *p,unsigned slot,unsigned track,int bend,unsigned range);
/* Per-track PCM vibrato, speed and depth 0..127. Speed zero freezes phase; depth zero resets it. */
/* ASOJ PCM volume modulation, using the same note delay units as pan. */
int mp2k_tracks_player_pcm_volume_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth,unsigned delay);
/* AE7J PCM pan modulation; delay counts mixer updates after note-on. */
int mp2k_tracks_player_pcm_pan_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth,unsigned delay);
int mp2k_tracks_player_pcm_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth);
/* Latch the track's pseudo-echo settings on subsequent PCM note-ons.
   Level and duration in driver updates are 0..255. Level zero disables the tail. */
int mp2k_tracks_player_pcm_pseudo_echo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned level,unsigned updates);
/* PCM volume and pan (0..127, centre 64), applied at the next envelope/mixer update. */
int mp2k_tracks_player_pcm_gain(mp2k_tracks *p,unsigned slot,unsigned track,unsigned volume,unsigned pan);
/* KEYSH -128..127 semitones and TUNE -64..63 in 1/64 semitones, for PCM and PSG. */
int mp2k_tracks_player_transpose(mp2k_tracks *p,unsigned slot,unsigned track,int shift,int tune);
/* A resolved drum mapping keeps the input key for note-off and uses play_key for pitch. */
int mp2k_tracks_player_pcm_note_on_resolved(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,
    unsigned play_key,unsigned velocity,unsigned priority);
/* Velocity belongs to the note (0..127); priority determines slot allocation (0..255). */
int mp2k_tracks_player_pcm_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,unsigned velocity,unsigned priority);
/* PSG note-on/retrigger. Volume, pan and note velocity are 0..127, priority 0..255.
   The route mask for the four mono stems uses NR51 bits (0..3 right, 4..7 left). */
int mp2k_tracks_player_psg_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,
    unsigned velocity,unsigned priority,unsigned volume,unsigned pan);
/* Set track controls for owned voices and future ordinary note-ons, before tick_all. */
int mp2k_tracks_player_psg_gain(mp2k_tracks *p,unsigned slot,unsigned track,unsigned volume,unsigned pan);
/* Before the driver tick: bend -64..63, range 0..127 semitones. */
int mp2k_tracks_player_psg_bend(mp2k_tracks *p,unsigned slot,unsigned track,int bend,unsigned range);
/* Per-track PSG vibrato, advanced by the PSG tick. Speed and depth are 0..127. */
int mp2k_tracks_player_psg_lfo(mp2k_tracks *p,unsigned slot,unsigned track,unsigned speed,unsigned depth);
unsigned mp2k_tracks_psg_route(const mp2k_tracks *p);
/* type 2 = Square 2 (shape = duty 0..3), type 4 = Noise (shape = 7 or 15). */
int mp2k_tracks_psg_program(mp2k_tracks *player,unsigned program,unsigned type,unsigned shape,
    unsigned attack,unsigned decay,unsigned sustain,unsigned release);
int mp2k_tracks_group_psg_program(mp2k_tracks *player,unsigned group,unsigned program,unsigned type,unsigned shape,
    unsigned attack,unsigned decay,unsigned sustain,unsigned release);
int mp2k_tracks_square1_program(mp2k_tracks *player,unsigned program,unsigned duty,unsigned sweep,
    unsigned attack,unsigned decay,unsigned sustain,unsigned release);
int mp2k_tracks_group_square1_program(mp2k_tracks *player,unsigned group,unsigned program,unsigned duty,unsigned sweep,
    unsigned attack,unsigned decay,unsigned sustain,unsigned release);
/* identity denotes a source waveform, shared across programs referencing the same RAM image. */
int mp2k_tracks_wave_program(mp2k_tracks *player,unsigned program,uint32_t identity,const uint8_t packed[16],
    unsigned attack,unsigned decay,unsigned sustain,unsigned release);
int mp2k_tracks_group_wave_program(mp2k_tracks *player,unsigned group,unsigned program,uint32_t identity,const uint8_t packed[16],
    unsigned attack,unsigned decay,unsigned sustain,unsigned release);
/* Copy a 128-key map of ordinary program numbers in the same group. 255 leaves a key silent.
   Children must already exist. Mapping is resolved from the input key at note-on. */
int mp2k_tracks_group_key_split(mp2k_tracks *p,unsigned group,unsigned program,const uint8_t map[128]);
/* Copies both tables. 255 means unassigned in map. Note-off uses the input key. */
int mp2k_tracks_group_drum_kit(mp2k_tracks *p,unsigned group,unsigned program,const uint8_t map[128],const uint8_t pitches[128]);
/* PCM child pan bytes: 0..127 use center, 128..255 encode positions 0..127.
   The table is copied; each PCM voice keeps its pan through release. */
int mp2k_tracks_group_drum_kit_pcm_pan(mp2k_tracks *p,unsigned group,unsigned program,
    const uint8_t map[128],const uint8_t pitches[128],const uint8_t pan[128]);
/* Apply the same per-key pan byte convention to PCM and all four PSG voices. */
int mp2k_tracks_group_drum_kit_pan(mp2k_tracks *p,unsigned group,unsigned program,
    const uint8_t map[128],const uint8_t pitches[128],const uint8_t pan[128]);
/* Groups 0 and 1 share physical voices. Both players initially use group 0;
   program setters without a group write group 0. Switching groups preserves track
   program numbers and held voices. Empty entries reject new notes. */
int mp2k_tracks_player_set_group(mp2k_tracks *p,unsigned slot,unsigned group);
/* Select, note_on and note_off without a player slot address slot 0. */
int mp2k_tracks_player_select(mp2k_tracks *p,unsigned slot,unsigned track,unsigned program);
int mp2k_tracks_player_note_on(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key,unsigned priority);
void mp2k_tracks_player_note_off(mp2k_tracks *p,unsigned slot,unsigned track,unsigned key);
/* Five bytes: state, player slot, local track, key, priority. */
int mp2k_tracks_player_psg_status(const mp2k_tracks *p,unsigned type,uint8_t status[5]);
int mp2k_tracks_select(mp2k_tracks *player,unsigned track,unsigned program);
/* Full velocity. Default PCM gain is full volume, centred pan. Call before the relevant driver tick. */
/* Resolved MP2K priority byte. Returns 0 for a rejected or invalid note.
   The ordinary note_on uses priority zero. Existing voices retain their priority. */
int mp2k_tracks_note_on_priority(mp2k_tracks *player,unsigned track,unsigned key,unsigned priority);
/* After a tick, inspect physical PSG type 1..4. Four bytes: state (0 idle,
   1 held, 2 releasing), zero-based track, input key, priority. Idle clears all four. */
int mp2k_tracks_psg_status(const mp2k_tracks *player,unsigned type,uint8_t status[4]);
int mp2k_tracks_note_on(mp2k_tracks *player,unsigned track,unsigned key);
void mp2k_tracks_note_off(mp2k_tracks *player,unsigned track,unsigned key);
/* Legacy Square 2 and Noise writes only. Ordered PSG pairs, offsets from 0x04000000. Returns number of pairs. */
unsigned mp2k_tracks_tick(mp2k_tracks *player,uint8_t writes[24]);
/* Call exactly one tick function per driver update. All four voices use I/O offsets. */
#define MP2K_TRACKS_WRITE_BYTES 84
unsigned mp2k_tracks_tick_all(mp2k_tracks *player,uint8_t writes[MP2K_TRACKS_WRITE_BYTES]);
unsigned mp2k_tracks_square1_period(const mp2k_tracks *player);
void mp2k_tracks_psg_render_all(mp2k_tracks *player,unsigned frames,float *square1,float *square2,float *wave,float *noise);
// Physical PCM slot: gate (0 idle, 1 held, 2 released), player, track, key, priority, envelope level.
int mp2k_tracks_player_pcm_status(const mp2k_tracks *p,unsigned physical,uint8_t status[6]);
/* Shared PCM master nibble (0..15, default 15), applied during envelope gain updates. */
int mp2k_tracks_set_pcm_master(mp2k_tracks *player,unsigned master);
/* Shared post-mix PCM reverb, both players. Default 0; changes apply on the next
   rendered sample. A nonzero depth requires a supported reverb update length. */
int mp2k_tracks_set_reverb(mp2k_tracks *player,unsigned depth);
int mp2k_tracks_pcm_render(mp2k_tracks *player,unsigned frames,int8_t *a,int8_t *b);
void mp2k_tracks_psg_render(mp2k_tracks *player,unsigned frames,float *square,float *noise);
#ifdef __cplusplus
}
#endif
#endif
