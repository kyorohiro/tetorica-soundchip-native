#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
out=${1:-"$root/dist/wasm"}
mkdir -p "$out"
"${EMCC:-emcc}" -std=c11 -O2 -ffp-contract=off -I"$root/cores/tetorica-mikey/include" "$root/cores/tetorica-mikey/mikey.c" \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_FUNCTIONS='["_mikey_size","_mikey_init","_mikey_write","_mikey_reset","_mikey_render","_mikey_get","_mikey_rate","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["HEAPF32","HEAPU8"]' -o "$out/mikey_wasm.js"
