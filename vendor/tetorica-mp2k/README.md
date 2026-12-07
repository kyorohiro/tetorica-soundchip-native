# Tetorica MP2K

Copy this entire directory, including LICENSE. From the copy, run
`cmake -S . -B build` and `cmake --build build`. In an existing CMake project
use `add_subdirectory` and link `tetorica::mp2k_pcm`. The C11 implementation
has no external runtime dependencies. Public headers are under include/tetorica.

MP2K is a software instrument. The PCM API covers sample reading, mixing,
per-note envelopes, physical slot selection and shared reverb. The square API
models the driver's Square 1/2 note and envelope updates and renders a mono
audition signal. Tick each instance once per driver update, including rests.
Use its address/value pairs to drive a separate APU, or render the voice at
the host sample rate. Call key_on before the tick that starts the note.
The caller supplies the resolved PSG peak level (0–15). For a descending sweep,
call `mp2k_square_set_sweep(square1, 0x1b)` before key-on. During a held note,
`mp2k_square_set_period` queues a resolved 11-bit pitch edit at the next tick.
Read `mp2k_square_period` and `mp2k_square_output_level` after rendering to
inspect the current hardware sweep and overflow mute state.

For the physical Wave channel, include `tetorica/mp2k_wave.h`. Create one
instance with the Klonoa or Guilty Gear profile. Select a program using
`mp2k_wave_select(w, id, packed)`, with 16 bytes containing 32 samples (high
nibble first). Key-on snapshots the selection. Keep the ID stable to reuse
Wave RAM on repeated notes. Call `mp2k_wave_tick` once per driver update
with a 48-byte register-write buffer, and `mp2k_wave_render` for mono output.
Wave register offsets use 0x04000000 as their base. Software sustain is a
table index: in these captures, level 8 is audible and level 15 is silent.

For Noise (CH4), include `tetorica/mp2k_noise.h`. Create one instance per
physical channel using the matching driver profile. Pass the resolved playback
key (0–127), width (7 or 15), peak (0–15), and four PSG envelope codes to
`mp2k_noise_key_on`. Tick once per driver update, including rests. Each tick
returns up to six I/O offset/value pairs (base 0x04000000) in a 12-byte buffer.
Render mono samples between updates with `mp2k_noise_render`.

For mixed tracks, include `tetorica/mp2k_tracks.h`.
Register fixed-rate or key-tracked looping PCM, Square 1 (duty and sweep), Square 2, Wave
or Noise programs. Select a program on a
zero-based track, then call note_on. Keep the PCM sample storage alive until
all voices using it have finished. Send note_off with the original track and
key even after selecting another program. Use a stable waveform identity and 16 packed bytes with `mp2k_tracks_wave_program`.
Once per driver update call `mp2k_tracks_tick_all` with a
`MP2K_TRACKS_WRITE_BYTES` buffer, render one PCM block, and call
`mp2k_tracks_psg_render_all` for the equivalent duration at the host rate.
Its four output buffers are ordered Square 1, Square 2, Wave and Noise.
Existing two-output callers can continue using `mp2k_tracks_tick` and
`mp2k_tracks_psg_render`.
Use `mp2k_tracks_note_on_priority(player, track, key, priority)` for a
resolved 0–255 note priority. A rejected note returns zero and leaves the
current voice intact. Ordinary note_on uses priority 0. After each tick,
`mp2k_tracks_psg_status` reports the physical voice's gate state, owning
track, input key and latched priority. A release belongs to its track and key.
To share hardware between music and effects, use one track renderer and call
`mp2k_tracks_player_select`, `mp2k_tracks_player_note_on` and
`mp2k_tracks_player_note_off` with an ordered player slot (0 or 1) and
local track (0–15). Both slots initially select programs from group 0. For separate song banks,
define a program with `mp2k_tracks_group_pcm_program` (or the group-specific
PSG, Square 1 or Wave setter) and bind the effect player to group 1 with
`mp2k_tracks_player_set_group(renderer, effect_slot, 1)`. Both players can
then select program 0 on track 0 and sound different instruments. Both groups
use the same physical voices. Keep borrowed sample memory valid while the
program or any sounding note uses it. The SDK provides two groups of 128
entries; existing program setters continue to populate group 0.

BGM PCM and a PSG effect can sound together. If both programs use the same
physical PSG type, the normal priority and player-order rules apply. A key-off
from the displaced player leaves the new owner's same-key note held. This
behavior was checked for Square 1, Square 2, Wave and Noise in Klonoa AKLE.
The legacy calls target slot 0. Tick and render the shared hardware once.
`mp2k_tracks_player_psg_status` returns state, slot, local track, key and
priority. Assign slots according to driver player order; either can host BGM.
After rendering PCM, `mp2k_tracks_player_pcm_status` reports each physical slot’s
gate, player, local track, input key, priority and envelope level. Idle slots return six zeros.
By default the player supplies centered, full-volume notes and leaves output mixing to
the host.

Original BSD-3-Clause Tetorica implementation. The parity measurements use
synthetic stimuli on fingerprinted driver images in SkyEmu. Game and SDK assets are not
required to build or use this directory.

For pitched PCM, register the waveform with
`mp2k_tracks_group_pitched_pcm_program(renderer, group, program, bytes, length, loop_start, rate1024, root_key, attack, decay, sustain, release)`.
For example, a sample at 13,379 Hz on middle C uses `rate1024 = 13379 * 1024`
and `root_key = 60`. Select the program and pass keys 60, 64 and 67 to
`mp2k_tracks_player_note_on` to play C, E and G. Keep the signed sample bytes
and their lookahead byte alive while in use. Existing PCM program setters
still consume one sample per output frame at every key. The pitched setter
returns zero on unsupported mixer update lengths.

Before rendering an update, call
`mp2k_tracks_player_pcm_bend(renderer, player, track, bend, range)` to
retune held and subsequent pitched PCM on that track. Supply both controls
on each call. With a range of 2 semitones, bend +32 raises the note one
semitone. Bend 0 returns to centre. Fixed-rate percussion keeps its step.

For a one-shot, pass `MP2K_PCM_ONESHOT` (JavaScript: `0xffffffff`) in
place of the loop start. Both fixed and pitched PCM program setters accept
it. Supply the playable sample length plus one readable lookahead byte.
The voice stops at the exclusive end even while the key is held, freeing
its physical PCM slot for the next allocation.

For vibrato, call `mp2k_tracks_player_pcm_lfo(renderer, player, track, speed, depth)`.
Both parameters range from 0 to 127. Speed 0 holds the current pitch offset;
depth 0 clears the modulation and resets phase. Overlapping pitched notes on
the track share the modulation, which adds to manual bend. The PCM renderer
advances the oscillator at driver update boundaries across host render calls.

For PCM, set track volume and pan with
`mp2k_tracks_player_pcm_gain(renderer, player, track, volume, pan)`.
Both are 0..127, with pan 64 at centre. Each sounding note keeps its own
velocity when gain changes, including during release. Volume zero lets the
reader and envelope keep advancing. For example, on a track with a PCM program:

```c
mp2k_tracks_player_pcm_gain(renderer, 0, 0, 97, 13);
mp2k_tracks_player_pcm_note_on(renderer, 0, 0, 60, 33, 8);  // soft C4, priority 8
mp2k_tracks_player_pcm_note_on(renderer, 0, 0, 64, 110, 8); // stronger E4
mp2k_tracks_player_pcm_gain(renderer, 0, 0, 97, 127);      // pan both right
```

Call the setters before the intended driver update. The existing
`mp2k_tracks_player_note_on` uses velocity 127. The velocity-taking PCM
entry point returns zero when the track has a PSG program selected.

For Square 1, Square 2, Wave and Noise, call
`mp2k_tracks_player_psg_note_on(renderer, player, track, key, velocity, priority, volume, pan)`.
Volume, pan and velocity are 7-bit values sampled at note-on. For example,
`mp2k_tracks_player_psg_note_on(renderer, 0, 0, 67, 73, 8, 100, 0)` plays
the selected PSG program on the left. This call retriggers the voice.

When mixing the four mono buffers from `mp2k_tracks_psg_render_all`, read
`mp2k_tracks_psg_route(renderer)`. For zero-based voice index i in hardware
order, bit i enables its right output and bit (i+4) enables its left output.
The mask reports the latest accepted assignments, including during release.
Use the existing voice status API for activity.

Call `mp2k_tracks_player_psg_gain(renderer, player, track, volume, pan)`
before an update to edit held or releasing PSG voices owned by that track.
It also sets the defaults for subsequent ordinary note-ons. Read the routing
mask after each tick. Changes can take several envelope updates to reach NR51.

Use `mp2k_tracks_player_psg_bend(renderer, player, track, bend, range)`
before a driver tick. Bend ranges from -64 to 63, and range from 0 to 127
semitones. For example, bend 32 with range 2 raises the track by one semitone.
The selected bend carries over to subsequent PSG notes on the track.

For PSG vibrato call `mp2k_tracks_player_psg_lfo(renderer, player, track, speed, depth)`
before the driver tick. For example, speed 17 and depth 32 produce a triangle
vibrato that combines with the current pitch bend. Both controls accept 0..127.
Speed zero freezes the current pitch offset. Depth zero returns to the bent
note pitch and resets the phase. PSG ticks advance modulation once per update.

Use `mp2k_tracks_player_transpose(renderer, player, track, shift, tune)`
to set KEYSH in semitones (-128..127) and TUNE in 1/64 semitones (-64..63).
Both affect current and subsequent pitched voices together with bend and
vibrato. Fixed-rate PCM keeps its playback rate. For a resolved drum mapping,
`mp2k_tracks_player_pcm_note_on_resolved(renderer, player, track, key, play_key, velocity, priority)`
preserves the input key for note-off while using the mapped key for pitch.

To split a keyboard, first define the child programs in one Voice Group.
For example, with PCM program 1 and Wave program 2 in group 0, install
program 0 as follows. Each map entry is a program number; 255 leaves a key
unassigned. A held note keeps its voice when the map changes.

```c
uint8_t map[128];
for (unsigned key=0; key<128; ++key) map[key]=key<60 ? 1 : 2;
mp2k_tracks_group_key_split(player,0,0,map);
mp2k_tracks_select(player,0,0);
mp2k_tracks_note_on(player,0,59);
mp2k_tracks_note_on(player,0,60);
/* At a later driver update, release just the PCM key. */
mp2k_tracks_note_off(player,0,59);
```

For a drum kit, use two 128-byte tables. For example, assign input keys 60
and 62 to the same pitched PCM program and playback key 67. Releasing key
60 keeps key 62 sounding. Key 63 can select another sample at playback key
72. Both child programs must already exist in the selected Voice Group.

```c
uint8_t programs[128], pitches[128] = {0};
memset(programs, 255, sizeof(programs)); /* Unassigned keys. */
programs[60] = programs[62] = 1;
pitches[60] = pitches[62] = 67;
programs[63] = 2;
pitches[63] = 72;
mp2k_tracks_group_drum_kit(player, 0, 0, programs, pitches);
mp2k_tracks_select(player, 0, 0);
```

Both arrays are copied. Ordinary note-on looks up the child and playback
key. The explicit resolved PCM note-on still accepts a caller-supplied pitch.

Use `mp2k_tracks_group_drum_kit_pcm_pan(player, group, kit, programs, pitches, pan)`
to add a copied table of 128 raw pan bytes. Initialize the table to zero.
For example, set `pan[60] = 128 + 32` and `pan[62] = 128 + 96` for two
different positions. The high bit enables the low seven bits; a clear high
bit uses center (64). Each PCM slot keeps its own pan when track gain changes,
including during release. Existing drum kits default to center.

Use `mp2k_tracks_group_drum_kit_pan` with the same map, pitch and pan arrays
when the kit includes PSG voices. For example, map keys 60 and 62 to one
Square 1 program, with playback pitches 60 and 67 and pan bytes 160 and 224.
At center track pan, the first note routes left and the second routes right.
Once key 62 has taken Square 1, releasing key 60 leaves key 62 sounding.
The PCM-only pan entry point preserves centered drum pan for PSG children.

Set `mp2k_tracks_player_pcm_pseudo_echo(player, slot, track, level, updates)`
before a PCM note-on. When release reaches the specified level the voice can
hold that level for the configured tail. Both fields accept 0..255. Level zero
disables the tail and is the initial setting. Each PCM slot takes a copy at
note-on, so changing the track settings while a note is held affects future
notes. The duration is in driver updates, typically 224 samples each in AKLE.

Call `mp2k_tracks_set_reverb(player, depth)` before rendering a depth change.
Depth 0..127 controls the stereo PCM mix from both player slots. The initial
depth is zero. The mixer retains PCM history at depth zero, so raising the
depth after a key-off can still produce a tail. Continue calling
`mp2k_tracks_pcm_render` to hear it. PSG output is separate. At update lengths
outside the 12 supported AKLE reverb modes, nonzero depth returns 0 and dry
playback remains available.

Use `mp2k_tracks_set_pcm_master(player, master)` to set the MP2K PCM master
for both player slots (0..15, default 15). Existing PCM voices sample it at
their envelope gain update, including during release. New voices and track
volume/pan edits use the same setting. Envelope scaling uses
`(level * (master + 1)) >> 4`, so the lowest setting can still produce sound.
Shared reverb history continues at its existing depth.

### Scheduling by tick

Configure instruments and track programs before starting. For example, the following score holds track 0 across a tempo change from 150 to 90 BPM (TEMPO operands 75 and 45).

```c
const mp2k_event score[] = {
    {.tick=0, .kind=MP2K_NOTE_ON, .track=0, .value=48, .velocity=100},
    {.tick=4, .kind=MP2K_TEMPO, .value=45},
    {.tick=12, .kind=MP2K_NOTE_OFF, .track=0, .value=48}
};
mp2k_sequence *sequence = mp2k_sequence_create(player, 0, 75, score, 3);
```

Check for a null return. Call `mp2k_sequence_step(sequence)` once before each normal driver update, starting with update zero. Equal-tick events execute in array order. Continue rendering after the last event to hear releases. Call `mp2k_sequence_destroy(sequence)` before destroying the player. The sequence copies the score. A bundle with a `loop` object also calls `mp2k_sequence_set_loop` before the first step. Pass its first event row, whole driver updates per pass, fractional duration numerator, common denominator, and one uint64 remainder per suffix row. Times are rounded up after adding elapsed passes. The sequence copies the remainder array; restart rewinds both the intro and the fractional phase. Compiled loop scores use tempo 75 with tempo changes already resolved into update times.

For BGM and an effect with independent tempos, create one sequence for each player slot on the same tracks instance. Step both sequences in player order before advancing the shared renderer once. Each player keeps its own tick position and tempo accumulator.

Use `{.tick=4, .kind=MP2K_VOICE, .track=0, .value=1}` to select program 1 from the player's current voice group. Place this event before a same-tick note-on to play that note with program 1. Held notes retain their original voices and release by track and key. Register the destination program before dispatch. Selecting an undefined program follows the SDK's existing program-selection behavior and leaves the previous program selected.

Schedule `MP2K_VOL` and `MP2K_PAN` on the track that owns the notes. Both take values from 0 to 127, with pan centred at 64. For example, `{.tick=10, .kind=MP2K_VOL, .track=0, .value=32}` lowers track 0's volume while preserving pan. Each event updates the track's PCM and PSG controls, including voices already allocated before a program change.

Use `MP2K_BEND` with the unsigned MP2K operand (0–127, centre 64) and `MP2K_BENDR` with the range in semitones (0–127, initial value 2). Both apply to the owning track. For example, BEND 96 gives +1 semitone at range 2. Sending BENDR 12 while holding that note changes the offset to +6 semitones. BEND 64 restores the original pitch. Fixed-rate PCM retains its playback rate. The direct bend APIs take a signed offset from centre and an explicit range.

Use `MP2K_LFOS` for vibrato speed and `MP2K_MOD` for depth (0–127). Set both on the track, then start the note. Changes apply during playback. A depth of zero restores the track pitch and clears the modulation phase. The sequencer accepts `MP2K_LFODL`; on the tested AKLE driver, values 0 and 4 yielded identical pitched PCM and Square 2 output.

Use `MP2K_KEYSH` to shift by signed whole semitones encoded in one byte (12 for +12, 244 for −12). Use `MP2K_TUNE` for a fine offset of (value − 64)/64 semitones. Each event preserves the other setting on that player and track. For example, KEYSH 12 then TUNE 32 gives +11.5 semitones on held pitched voices. Send note-off with the original note-on key.

`MP2K_PRIO` sets a sequence's track priority offset (0–255, initially zero). At note-on, the SDK adds this offset to the event's priority byte modulo 256. For example, scheduling `{2, MP2K_PRIO, 0, 8}` before `{2, MP2K_NOTE_ON, 0, 48, 127, 4}` requests priority 12. Reversing these two events leaves that note at 4. The next note uses the new offset.

Schedule PCM pseudo echo with `MP2K_PCM_ECHO`. For example, `{4, MP2K_PCM_ECHO, 0, 80, 4}` sets track 0's tail level to 80 and duration to four driver updates at tick 4. The level occupies the event's `value` field and the duration occupies `velocity`. Both accept 0–255. Put the event before a note at the same tick to give that note the new tail. Held and releasing notes keep the values they latched at attack.

Schedule shared PCM reverb with `{14, MP2K_REVERB, 0, 127}` to set depth 127 at tick 14. Depth ranges from 0 to 127. The track field is ignored. Step each player before rendering the update so changes from either score affect the same mixer and residual tail. Sequence creation rejects a nonzero depth when the mixer update length does not support reverb.

Schedule the driver's shared PCM master with `{9, MP2K_PCM_MASTER, 0, 7}` to set it to 7 at tick 9. Either player can set it. The initial value is 15 and scores accept levels 0–15. At level 0 the integer mixer can still produce nonzero samples.

Compiled scores can use MP2K_TAGGED_NOTE_ON (18) and MP2K_TAGGED_NOTE_OFF (19)
for overlapping notes of the same track and key. Both records carry a matching
nonzero little-endian 24-bit ID in bytes 9–11. A release matches the player,
track, input key and ID of a held voice. A rejected or stolen note's release
therefore leaves the surviving voice alone. The original key-based note-off
and the public note-off API still release all held matches for that track/key.

For PCM pan modulation measured with the Fire Emblem AE7J driver, call
`mp2k_tracks_player_pcm_pan_lfo(player, slot, track, speed, depth, delay)`.
The three controls are 0–127. Delay counts mixer updates after a note-on.
A new note with nonzero delay holds the previous modulation until the delay
expires. With zero delay the phase continues. The ordinary track pan sets the
centre while the note plays. The pitch LFO API selects pitch again.
Compiled scores encode these controls in MP2K_PCM_PAN_LFO (20), with speed
in value, depth in velocity, and delay in priority. Existing AKLE LFODL
events keep their original interpretation.

Sonic Advance ASOJ PCM volume modulation uses
`mp2k_tracks_player_pcm_volume_lfo(player,slot,track,speed,depth,delay)`.
All three controls are 0–127. A note with nonzero delay resets the volume
modulation amount to zero before counting down. A zero-delay note continues
the phase. Native score event MP2K_PCM_VOLUME_LFO (21) uses the same field
layout as PCM_PAN_LFO. The reference used 176 samples per mixer update.
