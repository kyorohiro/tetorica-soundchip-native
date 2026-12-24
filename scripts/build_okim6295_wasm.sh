#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
out=${1:-"$root/dist/wasm"}
mkdir -p "$out"
"${EMCC:-emcc}" -std=c11 -O2 -ffp-contract=off -I"$root/cores/tetorica-okim6295/include" "$root/cores/tetorica-okim6295/okim6295.c" \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_FUNCTIONS='["_okim6295_size","_okim6295_init","_okim6295_rom","_okim6295_write","_okim6295_reset","_okim6295_render","_okim6295_get","_okim6295_status","_okim6295_rom_offset","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["HEAPF32","HEAPU8"]' -o "$out/okim6295_wasm.js"
