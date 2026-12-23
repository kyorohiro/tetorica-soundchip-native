// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';
const [, ,dir,exe]=process.argv;
const {default:create}=await import(pathToFileURL(resolve(dir,'multipcm_wasm.js')));
const m=await create();
const chip=m._malloc(m._multipcm_size()),rom=m._malloc(16),l=m._malloc(512),r=m._malloc(512);
m.HEAPU8.set([0,0,12,0,1,255,252,0,240,0,15,0,64,171,128,32],rom);
m._multipcm_init(chip,9878400);
m._multipcm_rom(chip,rom,16);
m._multipcm_write(chip,1,30);
for(const [reg,value] of [[3,16],[1,0],[5,1],[4,128]]){
  m._multipcm_write(chip,2,reg);
  m._multipcm_write(chip,0,value);
}
m._multipcm_render(chip,l,r,128,0);
assert.ok(m.HEAPF32[l/4+1]>.12);
if(exe){
  const samples=execFileSync(exe,{encoding:'utf8'}).trim().split(/\s+/).map(Number);
  assert.equal(samples.length,256);
  for(let i=0;i<256;i++)assert.ok(Math.abs(m.HEAPF32[(i%2?r:l)/4+(i>>1)]-samples[i])<1e-6);
}
for(const ptr of [chip,rom,l,r])m._free(ptr);
