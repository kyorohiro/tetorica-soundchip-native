// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtemp, readFile, rm} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join,resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {Voice} from '../reference/mea8000/voice.js';
import {pack} from '../reference/mea8000/frames.js';

const [wasmDir,native]=process.argv.slice(2);
assert.ok(wasmDir && (wasmDir!=='-' || native));
const base={f1:18,f2:7,f3:3,amp:7,duration:1,delta:0,noise:false,bw:[1,1,2,2]};
const frame=changes=>pack({...base,...changes});
const frames=(...rows)=>['F',rows.length,...rows.flat()];
const run=n=>['R',n], start=pitch=>['P',pitch];
const cases=[
  ['pitch', [frames(frame({delta:3}),frame({delta:-12})),start(64),run(1500)]],
  ['amplitude',[frames(frame({amp:0}),frame({amp:9}),frame({amp:0})),start(62),run(1200)]],
  ['formants',[frames(frame({}),frame({f1:3,f2:28,f3:7,bw:[3,2,1,0]})),start(75),run(800)]],
  ['noise transitions',[['N',12345],frames(frame({noise:true,duration:0}),frame({duration:2}),frame({noise:true,duration:3})),start(80),run(1700)]],
  ['live frame replacement',[frames(frame({delta:5})),start(55),run(97),frames(frame({delta:-2})),run(700),
    frames(frame({duration:0}),frame({duration:0}),frame({delta:1})),run(410),frames(frame({})),run(350)]],
  ['cut and retrigger',[run(20),frames(frame({})),start(32),run(299),['S',0],run(103),start(100),run(299)]]
];

let wasm;
if (wasmDir!=='-') {
  const path=ext=>resolve(wasmDir,'mea8000_wasm.'+ext);
  const {default:factory}=await import(pathToFileURL(path('js')));
  wasm=await factory({wasmBinary:await readFile(path('wasm'))});
}
const temp=await mkdtemp(join(tmpdir(),'mea8000-'));
function compare(name,actual,expected) {
  assert.equal(actual.length,expected.length);
  let max=0;
  for (let i=0;i<actual.length;i++) {
    const error=Math.abs(actual[i]-expected[i]);
    assert.ok(error<=1e-6,name+' sample '+i+' error '+error);
    max=Math.max(max,error);
  }
  return max;
}
try {
  for (const [name,commands] of cases) {
    const voice=new Voice(), expected=[], rendered=[];
    let random=1;
    const handle=wasm?._mea8000_create(), buffer=wasm?._malloc(8192);
    if (wasm) assert.ok(handle && buffer);
    const originalRandom=Math.random;
    try {
      Math.random=()=>{random^=random<<13;random^=random>>>17;random^=random<<5;return (random>>>0)/4294967296;};
      for (const [cmd,n,...bytes] of commands) {
        if (cmd==='F') {
          voice.setFrames(Array.from({length:n},(_,i)=>bytes.slice(i*4,i*4+4)));
          if (wasm) {wasm.HEAPU8.set(bytes,buffer);assert.equal(wasm._mea8000_set_frames(handle,buffer,n),1);}
        } else if (cmd==='P') {voice.start(n);wasm?._mea8000_start(handle,n);}
        else if (cmd==='S') {voice.active=false;wasm?._mea8000_stop(handle);}
        else if (cmd==='N') {random=n;wasm?._mea8000_seed_noise(handle,n);}
        else {
          for (let i=0;i<n;i++) expected.push(Math.fround(voice.sample()));
          if (wasm) {
            wasm._mea8000_render(handle,buffer,n);
            rendered.push(...wasm.HEAPF32.subarray(buffer/4,buffer/4+n));
          }
        }
      }
    } finally {
      Math.random=originalRandom;
      wasm?._free(buffer);wasm?._mea8000_destroy(handle);
    }
    assert.ok(expected.some(v=>Math.abs(v)>0.001));
    const errors=[];
    if (wasm) errors.push('WASM '+compare(name,rendered,expected));
    if (native) {
      const path=join(temp,'voice.raw');
      execFileSync(resolve(native),[path],{input:commands.map(row=>row.join(' ')).join('\n')});
      const bytes=await readFile(path);
      errors.push('Native '+compare(name,new Float32Array(bytes.buffer,bytes.byteOffset,bytes.length/4),expected));
    }
    console.log(name+', '+expected.length+' samples, peak error: '+errors.join(', '));
  }
} finally {await rm(temp,{recursive:true,force:true});}
