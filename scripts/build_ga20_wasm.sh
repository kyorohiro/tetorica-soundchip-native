#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
out=${1:-"$root/dist/wasm"}
mkdir -p "$out"
"${EMCC:-emcc}" -std=c11 -O2 -ffp-contract=off -I"$root/cores/tetorica-ga20/include" "$root/cores/tetorica-ga20/ga20.c" \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_FUNCTIONS='["_ga20_size","_ga20_init","_ga20_rom","_ga20_write","_ga20_reset","_ga20_render","_ga20_get","_ga20_rate","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["HEAPF32","HEAPU8"]' -o "$out/ga20_wasm.js"
