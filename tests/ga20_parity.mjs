// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';

const [, ,dir,exe]=process.argv;
const {default:create}=await import(pathToFileURL(resolve(dir,'ga20_wasm.js')));
const m=await create();
const c=m._malloc(m._ga20_size()),rom=m._malloc(18),l=m._malloc(32),r=m._malloc(32);
const write=(reg,value)=>m._ga20_write(c,reg,value);
try {
  assert.equal(m._ga20_init(c,3579545),1);
  assert.equal(m._ga20_rate(c),894886.25);
  m.HEAPU8.set([255,64],rom+16);
  assert.equal(m._ga20_rom(c,rom,18),1);
  for(let base=0;base<32;base+=8){
    for(const [reg,value] of [[0,1],[3,2],[4,252],[5,10],[6,2]])write(base+reg,value);
  }
  m._ga20_render(c,l,r,2,8);
  write(28,255);
  write(29,30);
  write(6,0);
  m._ga20_render(c,l+8,r+8,6,0);
  const actual=Array.from({length:16},(_,i)=>m.HEAPF32[(i%2?r:l)/4+(i>>1)]);
  assert.deepEqual(actual,[762,762,889,316,-256,-256,-256,-256].flatMap(x=>[x/2048,x/2048]));
  if(exe)assert.deepEqual(actual,execFileSync(exe,{encoding:'utf8'}).trim().split(/\s+/).map(Number));
  write(30,2);
  assert.equal(m._ga20_get(c,3,4),16);
  m._ga20_reset(c);
  assert.equal(m._ga20_get(c,3,0),0);
} finally {
  for(const ptr of [c,rom,l,r])m._free(ptr);
}
