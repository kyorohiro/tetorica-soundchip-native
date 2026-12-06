// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {createYmz280bPlayback} from '../reference/ymz280b/playback.js';
import {compare} from './konami_pcm_compare.mjs';
const clock=16934400;
await compare('ymz280b',0,clock,createYmz280bPlayback(clock),({write,load,mute,render,reset})=>{
  const data=Uint8Array.from({length:251},(_,i)=>i*73+59);
  load(800,256,data);
  write(255,192);
  function key(ch,mode,loop,pan) {
    const reg=4*ch;
    [256,260,273,324].forEach((address,i)=>{
      write(32+reg+i,address>>16); write(64+reg+i,address>>8); write(96+reg+i,address&255);
    });
    write(reg,255); write(reg+2,237); write(reg+3,pan);
    write(reg+1,128+32*mode+(loop?16:0)+1);
  }
  key(0,1,true,1);
  render(18);
  const first=render(52).left;
  assert.ok(first.some(x=>x!==0));
  assert.deepEqual(first,render(52).left);
  mute(0,true); assert.ok(render(17).left.every(x=>x===0)); mute(0,false);
  assert.deepEqual(first.slice(17),render(35).left);
  key(7,2,false,15); key(3,3,true,5); render(237);
  write(12,117); write(14,123); write(15,11); render(211);
  write(0x84,0); write(0x85,1); write(0x86,7); write(0x87,129); write(0x87,66);
  render(111); write(255,0); render(202); write(255,128); render(141);
  write(1,32); write(13,96); render(700);
  reset(); assert.ok(render(23).left.every(x=>x===0));
});
