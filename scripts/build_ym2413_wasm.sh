#!/bin/sh

set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT_DIR"
OUT_DIR="${1:-$ROOT_DIR/dist/wasm}"

mkdir -p "$OUT_DIR"

# Keep runtime checks while optimizing the audio-thread synthesis hot path.
"${EMXX:-em++}" -std=c++14 -O2 -sASSERTIONS=1 \
  -Icores/ymfm \
  bindings/wasm/ym2413_wasm.cpp \
  cores/ymfm/ymfm_adpcm.cpp \
  cores/ymfm/ymfm_misc.cpp \
  cores/ymfm/ymfm_opl.cpp \
  cores/ymfm/ymfm_opm.cpp \
  cores/ymfm/ymfm_opn.cpp \
  cores/ymfm/ymfm_opq.cpp \
  cores/ymfm/ymfm_opz.cpp \
  cores/ymfm/ymfm_pcm.cpp \
  cores/ymfm/ymfm_ssg.cpp \
  -sMODULARIZE=1 \
  -sEXPORT_ES6=1 \
  -sINCOMING_MODULE_JS_API='["wasmBinary"]' \
  -sENVIRONMENT=web,worker,node,shell \
  -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORT_ALL=1 \
  -sEXPORTED_FUNCTIONS='["_ym2413_create","_ym2413_destroy","_ym2413_reset","_ym2413_write","_ym2413_read","_ym2413_read_status","_ym2413_get_irq","_ym2413_sample_rate","_ym2413_generate","_ym2413_set_mute_mask","_ym2413_save_state","_ym2413_load_state","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["cwrap","HEAPF32"]' \
  -o "$OUT_DIR/ym2413_wasm.js"
