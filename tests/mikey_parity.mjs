// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';

const [, ,dir,exe]=process.argv;
const {default:create}=await import(pathToFileURL(resolve(dir,'mikey_wasm.js')));
const m=await create();
const c=m._malloc(m._mikey_size()),l=m._malloc(2048),r=m._malloc(2048);
try {
  assert.equal(m._mikey_init(c,16000000),1);
  assert.equal(m._mikey_rate(c),1000000);
  for(const [reg,value] of [
    [32,77],[33,1],[36,2],[37,24],[40,51],[41,1],[44,0],[45,31],
    [48,201],[49,231],[51,123],[52,7],[55,192],[53,185],[58,220],
    [64,210],[65,56],[68,51],[80,8]
  ])m._mikey_write(c,reg,value);
  m._mikey_render(c,l,r,512,0);
  let result='';
  for(let i=0;i<512;i++)
    result+=m.HEAPF32[l/4+i]*32768+' '+m.HEAPF32[r/4+i]*32768+'\n';
  // Signed stereo pairs from the pinned libvgm comparison in NOTICE.
  assert.equal(createHash('sha256').update(result).digest('hex'),
    '7670bfbc2938793870d3ebcba481e3b872c65e2470b5b16d524f8765d9c0fc2b');
  if(exe)assert.equal(result,execFileSync(exe,{encoding:'utf8'}).replaceAll('\r\n','\n'));
  m._mikey_reset(c);
  assert.equal(m._mikey_get(c,0,1),0);
} finally {
  for(const p of [c,l,r])m._free(p);
}
