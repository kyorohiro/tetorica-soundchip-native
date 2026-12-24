// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';
import {Oki6295AudioEngine} from './reference/javascript/okim6295audioengine.js';

const [, , dir, exe] = process.argv;
const {default:create} = await import(pathToFileURL(resolve(dir,'okim6295_wasm.js')));
const m = await create();
const clock = 0x80000000 + 1000000;
const js = new Oki6295AudioEngine({clock});
const image = new Uint8Array(0x40100);
image[10] = 64;
image[13] = 255;
for (let i=64;i<256;i++) {
  image[i] = i*73;
  image[0x40000+i] = ~image[i];
}
const c=m._malloc(m._okim6295_size()), rom=m._malloc(image.length);
const l=m._malloc(4096*4), r=m._malloc(4096*4);
function write(reg,value) {
  js.writeOki6295(reg,value);
  assert.equal(m._okim6295_write(c,reg,value),1);
  assert.equal(m._okim6295_status(c),js.readStatus());
}
function render(n) {
  const {left,right}=js.processFrames(n);
  m._okim6295_render(c,l,r,n,0);
  assert.deepEqual(m.HEAPF32.slice(l/4,l/4+n),left);
  assert.deepEqual(m.HEAPF32.slice(r/4,r/4+n),right);
  assert.equal(m._okim6295_status(c),js.readStatus());
  return left;
}
try {
  assert.equal(m._okim6295_init(c,clock,44100),1);
  js.loadOki6295Rom(image);
  m.HEAPU8.set(image,rom);
  assert.equal(m._okim6295_rom(c,rom,image.length),1);
  write(0,0x81); write(0,0xa1);
  const samples=[...render(71)];
  write(12,0); write(0,0x10);
  samples.push(...render(185));
  assert.ok(samples.some(Boolean));
  if(exe)assert.deepEqual(samples,execFileSync(exe,{encoding:'utf8'}).trim().split(/\s+/).map(Number));

  // Change the mapping between ADPCM ticks, retaining the decoder state.
  write(15,1); render(89);
  write(14,128); write(16,4); render(43);
  write(16,0); render(18);
  for(const [reg,value] of [[8,0x40],[9,0x42],[10,0x1e],[11,0]]) {
    write(reg,value); render(17);
  }
  render(4096);
  assert.equal(js.readStatus(),0xf0);
  for(let att=0;att<16;att++) {
    js.reset(); m._okim6295_reset(c);
    write(0,0x81); write(0,0xf0|att);
    write(0,0x81); write(0,0xff);
    const output=render(3000);
    assert.equal(output.some(Boolean),att<9);
    assert.equal(js.readStatus(),0xf0);
  }
} finally {
  for(const p of [c,rom,l,r])m._free(p);
}
