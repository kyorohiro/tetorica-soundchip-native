// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';

const [, ,dir,exe]=process.argv;
const {default:create}=await import(pathToFileURL(resolve(dir,'k007232_wasm.js')));
const m=await create();
const c=m._malloc(m._k007232_size()),rom=m._malloc(4),l=m._malloc(532),r=m._malloc(532);
const write=(reg,value)=>m._k007232_write(c,reg,value);
try {
  assert.equal(m._k007232_init(c,3579545),1);
  assert.equal(m._k007232_rate(c),27965);
  m.HEAPU8.set([65,63,70,128],rom);
  assert.equal(m._k007232_rom(c,rom,4),1);
  for(const b of [0,6]){write(b,224);write(b+1,15);}
  write(19,100);write(13,2);write(31,5);write(11,0);
  m._k007232_render(c,l,r,129,2);
  m._k007232_render(c,l+516,r+516,4,0);
  const pairs=Array.from({length:133},(_,i)=>[l,r].map(p=>32768*m.HEAPF32[p/4+i]));
  assert.deepEqual(pairs.slice(128),[[255,0],[-255,-100],[1530,600],[0,100],[0,-100]]);
  assert.equal(m._k007232_get(c,0,0),0);
  assert.equal(m._k007232_get(c,1,0),1);
  if(exe)assert.equal(execFileSync(exe,{encoding:'utf8'}).replaceAll('\r\n','\n'),pairs.map(v=>v.join(' ')+'\n').join(''));
} finally {for(const p of [c,rom,l,r])m._free(p);}
