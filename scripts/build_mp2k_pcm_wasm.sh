#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
out=${1:-"$root/dist/wasm"}
mkdir -p "$out"
"${EMCC:-emcc}" -std=c11 -O2 -ffp-contract=off -I"$root/vendor/tetorica-mp2k/include" "$root/vendor/tetorica-mp2k/mp2k_pcm.c" "$root/vendor/tetorica-mp2k/mp2k_square.c" "$root/vendor/tetorica-mp2k/mp2k_wave.c" "$root/vendor/tetorica-mp2k/mp2k_noise.c" "$root/vendor/tetorica-mp2k/mp2k_tracks.c" \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_FUNCTIONS='["_mp2k_pcm_mix","_mp2k_pcm_reader_create","_mp2k_pcm_reader_destroy","_mp2k_pcm_reader_set_step","_mp2k_pcm_render","_mp2k_pcm_channel_create","_mp2k_pcm_channel_create_with_echo","_mp2k_pcm_channel_stage","_mp2k_pcm_channel_level","_mp2k_pcm_channel_destroy","_mp2k_pcm_channel_controls","_mp2k_pcm_channel_key_off","_mp2k_pcm_channel_render","_mp2k_pcm_choose_slot","_mp2k_pcm_reverb_create","_mp2k_pcm_reverb_destroy","_mp2k_pcm_reverb_process","_mp2k_square_create","_mp2k_square_destroy","_mp2k_square_key_on","_mp2k_square_key_off","_mp2k_square_set_sweep","_mp2k_square_set_period","_mp2k_square_period","_mp2k_square_output_level","_mp2k_square_tick","_mp2k_square_render","_mp2k_tracks_create","_mp2k_tracks_destroy","_mp2k_tracks_pcm_program","_mp2k_tracks_psg_program","_mp2k_tracks_select","_mp2k_tracks_note_on","_mp2k_tracks_note_off","_mp2k_tracks_tick","_mp2k_tracks_pcm_render","_mp2k_tracks_psg_render","_mp2k_noise_create","_mp2k_noise_destroy","_mp2k_noise_key_on","_mp2k_noise_key_off","_mp2k_noise_tick","_mp2k_noise_render","_mp2k_wave_create","_mp2k_wave_destroy","_mp2k_wave_select","_mp2k_wave_key_on","_mp2k_wave_key_off","_mp2k_wave_tick","_mp2k_wave_level","_mp2k_wave_render","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["HEAPF32","HEAPU8"]' -o "$out/mp2k_pcm_wasm.js"
