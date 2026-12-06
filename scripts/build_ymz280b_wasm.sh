#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
out=${1:-"$root/dist/wasm"}
mkdir -p "$out"
"${EMCC:-emcc}" -std=c11 -O2 -ffp-contract=off -I"$root/vendor/tetorica-ymz280b/include" "$root/vendor/tetorica-ymz280b/ymz280b.c" \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_FUNCTIONS='["_ymz280b_create","_ymz280b_destroy","_ymz280b_sample_rate","_ymz280b_reset","_ymz280b_write","_ymz280b_load_rom","_ymz280b_mute","_ymz280b_render","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["HEAPF32","HEAPU8"]' -o "$out/ymz280b_wasm.js"
