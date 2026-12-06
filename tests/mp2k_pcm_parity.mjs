// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {mixPcm8} from '../reference/mp2k_pcm/pcm-mixer.mjs';

const [directory, fixture] = process.argv.slice(2);
assert.ok(directory && (directory !== '-' || fixture));
let wasm;
if (directory !== '-') {
  const path = ext => resolve(directory,'mp2k_pcm_wasm.'+ext);
  const {default: load} = await import(pathToFileURL(path('js')));
  wasm = await load({wasmBinary: await readFile(path('wasm'))});
}

function check(frames, ga, gb, samples, expected) {
  const voices = ga.length;
  const input = Buffer.concat([ga,gb,samples]);
  if (fixture) {
    const actual = execFileSync(resolve(fixture),[String(voices),String(frames)],{input});
    assert.deepEqual(actual,expected);
  }
  if (wasm) {
    const p = wasm._malloc(input.length + frames*2);
    assert.ok(p);
    try {
      wasm.HEAPU8.set(input,p);
      const a = p+input.length, b = a+frames;
      assert.equal(wasm._mp2k_pcm_mix(p+2*voices,p,p+voices,voices,frames,a,b),1);
      assert.deepEqual(Buffer.from(wasm.HEAPU8.subarray(a,b+frames)),expected);
    } finally { wasm._free(p); }
  }
}
for (const voices of [1,2,3]) {
  const frames = 6528;
  const samples = Buffer.alloc(frames*voices);
  for (let i=480; i<frames; i++) samples.fill(((i-480)%256-128)&255,i*voices,(i+1)*voices);
  const captured = await Promise.all(['A','B'].map(side=>readFile(
    new URL('../reference/mp2k_pcm/fixed-'+voices+'-'+side+'.bin',import.meta.url))));
  check(frames,Buffer.alloc(voices,125),Buffer.alloc(voices,123),samples,Buffer.concat(captured));
}
// Distinct voices and asymmetric/extreme gain pairs, across the full supported slot range.
for (let voices=0; voices<=12; voices++) {
  const frames=257, ga=Buffer.alloc(voices), gb=Buffer.alloc(voices);
  for (let ch=0;ch<voices;ch++) { ga[ch]=255-ch*17; gb[ch]=ch*23; }
  const samples=Buffer.alloc(frames*voices), expected=Buffer.alloc(2*frames);
  for (let i=0;i<frames;i++) {
    const row=Int8Array.from({length:voices},(_,ch)=>i*(ch+1)+ch*37);
    samples.set(row,i*voices);
    expected[i]=mixPcm8(row,ga);
    expected[frames+i]=mixPcm8(row,gb);
  }
  check(frames,ga,gb,samples,expected);
}
console.log('MP2K dry mixer: 39168 SkyEmu FIFO bytes and 6682 independent JS comparison bytes matched');
