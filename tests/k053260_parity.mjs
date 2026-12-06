// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {createK053260Playback} from '../reference/k053260/playback.js';
import {compare} from './konami_pcm_compare.mjs';

const clock=3579545;
await compare('k053260',0,clock,createK053260Playback(clock),({write,load,mute,reset,render})=>{
  const data=Uint8Array.from({length:256},(_,i)=>i*97+41);
  load(0x200000,0x1fff00,data);
  write(0x2f,2);
  for (let ch=0;ch<4;ch++) {
    [224+ch,15,47,0,128,255,31,127].forEach((v,i)=>write(8+8*ch+i,v));
  }
  write(0x2c,1+7*8); write(0x2d,4+3*8);
  write(0x2a,0xa0); write(0x28,0xcf);
  assert.ok(render(15).left.some(x=>x!==0));
  assert.ok(render(160).right.slice(-16).every(x=>x===0));
  write(0x28,0); write(0x2a,0xaf); write(0x28,0xcf);
  for (let ch=0;ch<4;ch++) {mute(ch,true); render(37); mute(ch,false); render(13);}
  write(0x2f,0); assert.ok(render(39).left.every(x=>x===0));
  write(0x2f,2); render(123);
  load(0x200000,0x1fff78,data.slice(56,117)); render(99);
  reset(); assert.ok(render(23).right.every(x=>x===0));
});
