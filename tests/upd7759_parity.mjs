// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';

const [, ,dir,exe]=process.argv;
const {default:create}=await import(pathToFileURL(resolve(dir,'upd7759_wasm.js')));
const m=await create();
const c=m._malloc(m._upd7759_size()),rom=m._malloc(14),l=m._malloc(600),r=m._malloc(600);
const write=(reg,value)=>m._upd7759_write(c,reg,value);
const values=[];
try {
  for(const mode of [0,1]){
    assert.equal(m._upd7759_init(c,640000+mode*0x80000000),1);
    assert.equal(m._upd7759_rate(c),160000);
    m.HEAPU8.set([0,0,0,0,0,0,4,0,0,0x89,3,0x77,0xae,0],rom);
    assert.equal(m._upd7759_rom(c,rom,14),1-mode);
    write(1,0);write(1,1);
    if(mode)for(const byte of [255,0,0,0,0,0x89,3,0x77,0xae,0,0])write(2,byte);
    m._upd7759_render(c,l,r,150,0);
    const pcm=Array.from(m.HEAPF32.subarray(l/4,l/4+150),x=>256*x);
    assert.deepEqual(pcm,Array.from(m.HEAPF32.subarray(r/4,r/4+150),x=>256*x));
    assert.deepEqual([90,91,101,111,121,131].map(i=>pcm[i]),[0,10,29,24,2,0]);
    assert.equal(m._upd7759_get(c,0),0);
    values.push(...pcm);
  }
  if(exe)assert.equal(execFileSync(exe,{encoding:'utf8'}).replaceAll('\r\n','\n'),values.join('\n')+'\n');
} finally {for(const p of [c,rom,l,r])m._free(p);}
