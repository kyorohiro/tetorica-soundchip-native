// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';

async function render(directory) {
  const asset = ext => resolve(directory, 'nuked_opn2_wasm.' + ext);
  const {default: factory} = await import(pathToFileURL(asset('js')));
  const core = await factory({wasmBinary: await readFile(asset('wasm'))});
  const chip = core._ym2612_create_timed();
  assert.ok(chip);
  const left = core._malloc(128 * 4), right = core._malloc(128 * 4);
  function write(reg, value) {
    core._ym2612_write(chip, 0, reg);
    core._ym2612_write(chip, 1, value);
  }
  function phrase(withWrites) {
    core._ym2612_reset(chip);
    for (const [reg,value] of [[0x30,1],[0x50,31],[0xb0,7],[0xb4,0xc0],[0xa4,0x22],[0xa0,0x69],[0x28,0x10]]) write(reg,value);
    core._ym2612_generate(chip,left,right,128);
    const stereo = [];
    for (let i=0; i<1024; ++i) {
      if (withWrites) write(0x2a,i & 255);
      core._ym2612_generate(chip,left,right,6);
      for (let j=0; j<6; ++j) stereo.push(core.HEAPF32[left/4+j],core.HEAPF32[right/4+j]);
    }
    return stereo;
  }
  try {
    const expected = phrase(false);
    assert.ok(Math.max(...expected)-Math.min(...expected)>0.01);
    assert.deepEqual(phrase(true),expected);
    return expected;
  } finally {
    core._free(right); core._free(left); core._ym2612_destroy(chip);
  }
}
const actual = await render(process.argv[2]);
if (process.argv[3]) assert.deepEqual(actual,await render(process.argv[3]));
console.log('Matched 6144 stereo frames with and without 1024 disabled-DAC writes.');
