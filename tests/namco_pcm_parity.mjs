// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtemp,readFile,rm} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join,resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {createC140Playback} from '../reference/namco_pcm/c140_playback.js';
import {createC219Playback} from '../reference/namco_pcm/c219_playback.js';

const [directory,fixture]=process.argv.slice(2);
assert.ok(directory && (directory!=='-' || fixture));
let wasm;
if (directory!=='-') {
  const path=ext=>resolve(directory,'namco_pcm_wasm.'+ext);
  const {default:load}=await import(pathToFileURL(path('js')));
  wasm=await load({wasmBinary:await readFile(path('wasm'))});
}
const temp=await mkdtemp(join(tmpdir(),'namco-pcm-'));
try {
  for (const model of [0,1,2]) {
    const c219=model===2;
    const clock=c219?44100:21390;
    const player=c219?createC219Playback(clock):createC140Playback(clock,model);
    const target=player.c140Target;
    const handle=wasm?._namco_pcm_create(model);
    const buffer=wasm?._malloc(32768);
    const args=[], expected=[];
    const write=(a,b)=>{
      args.push(['W',a,b]); target.writeRegister(a,b); wasm?._namco_pcm_write(handle,a,b);
    };
    const mute=(ch,on)=>{
      args.push(['M',ch,+on]); player.setChannelMuted(ch,on);
      if (wasm) assert.equal(wasm._namco_pcm_mute(handle,ch,+on),1);
    };
    const load=(size,offset,bytes)=>{
      args.push(['L',size,offset,bytes.length,...bytes]);
      target.loadSampleMemory(bytes,offset,size);
      if (wasm) {
        wasm.HEAPU8.set(bytes,buffer);
        assert.equal(wasm._namco_pcm_load_rom(handle,buffer,bytes.length,offset,size),1);
      }
    };
    const render=n=>{
      const {left,right}=player.processFrames(n);
      args.push(['R',n]); expected.push(...left,...right);
      if (wasm) {
        wasm._namco_pcm_render(handle,buffer,buffer+16384,n);
        for (const [i,channel] of [left,right].entries()) {
          const pos=buffer/4+i*4096;
          assert.deepEqual(wasm.HEAPF32.slice(pos,pos+n),channel,'WASM model '+model);
        }
      }
      return left;
    };
    const bank=c219?3:model?0x30:0x20;
    const offset=c219?bank*131072:model?0x180000:0x80000;
    const size=offset+521;
    const bytes=Uint8Array.from({length:521},(_,i)=>(i*73+27)&255);
    load(size,offset,bytes);
    function key(ch,mode) {
      const reg=ch*16;
      if (c219) write([0x1ff,0x1f9,0x1fb,0x1fd][ch>>2],bank);
      const values=[209,75,0xf3,0x81,bank,0,0,3,0,211,0,9];
      values.forEach((v,i)=>write(reg+i,v));
      write(reg+5,128|mode);
    }
    try {
      if (wasm) assert.equal(wasm._namco_pcm_sample_rate(handle,clock),player.sampleRate());
      const last=c219?15:23;
      key(last,0);
      assert.ok(render(600).some(x=>x!==0));
      assert.ok(render(11).every(x=>x===0));
      key(0,c219?17:24);
      key(last,c219?89:16);
      assert.ok(render(879).some(x=>x!==0));
      mute(0,true); render(37); mute(0,false);
      write(1,0); write(0,255); render(377);
      if (c219) {key(4,4); key(8,76); render(135); mute(4,true); render(421);}
      load(size,offset+29,bytes.slice(31,74)); render(333);
      load(0,0,new Uint8Array()); render(23);
      load(size,offset,bytes); render(57);
      args.push(['X']); player.reset(); wasm?._namco_pcm_reset(handle);
      assert.ok(render(14).every(x=>x===0));
      key(0,c219?4:16); render(301);
      if (fixture) {
        const file=join(temp,'stereo.raw');
        execFileSync(resolve(fixture),[String(model),file],{input:args.map(v=>v.join(' ')).join('\n')});
        const bytes=await readFile(file);
        assert.deepEqual(new Float32Array(bytes.buffer,bytes.byteOffset,bytes.length/4),Float32Array.from(expected));
      }
      console.log(['C140 System 2','C140 System 21','C219'][model]+': '+expected.length/2+' stereo frames matched');
    } finally {wasm?._free(buffer); wasm?._namco_pcm_destroy(handle);}
  }
} finally {await rm(temp,{recursive:true,force:true});}
