#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
out=${1:-"$root/dist/wasm"}
mkdir -p "$out"
"${EMCC:-emcc}" -std=c11 -O2 -ffp-contract=off -I"$root/vendor/tetorica-namco-pcm/include" "$root/vendor/tetorica-namco-pcm/namco_pcm.c" \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_FUNCTIONS='["_namco_pcm_create","_namco_pcm_destroy","_namco_pcm_sample_rate","_namco_pcm_reset","_namco_pcm_write","_namco_pcm_load_rom","_namco_pcm_mute","_namco_pcm_render","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["HEAPF32","HEAPU8"]' -o "$out/namco_pcm_wasm.js"
