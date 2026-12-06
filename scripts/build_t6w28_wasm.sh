#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
out=${1:-"$root/dist/wasm"}
mkdir -p "$out"
"${EMCC:-emcc}" -std=c11 -O2 -ffp-contract=off -I"$root/vendor/tetorica-t6w28/include" "$root/vendor/tetorica-t6w28/t6w28.c" \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_FUNCTIONS='["_t6w28_create","_t6w28_destroy","_t6w28_reset","_t6w28_write","_t6w28_set_mutes","_t6w28_render","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["HEAPF32"]' -o "$out/t6w28_wasm.js"
