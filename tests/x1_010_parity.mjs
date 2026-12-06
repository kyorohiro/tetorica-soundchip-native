// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {createX1010Playback} from '../reference/x1_010/playback.js';
import {compare} from './konami_pcm_compare.mjs';
const clock=16000000;
const player=createX1010Playback(clock);
await compare('x1_010',0,clock,{...player,x1_010Target:player.x1010Target},({write,load,mute,render,reset})=>{
  const samples=Uint8Array.from({length:1024},(_,i)=>i*113+53);
  for (let i=0;i<4;i++) load(8192,4096+1024*i,samples);
  function key(ch,status,settings) {
    write(ch*8,0);
    settings.forEach((v,i)=>write(ch*8+i+1,v));
    write(ch*8,status);
  }
  key(15,1,[0xf2,255,0,1,254]);
  assert.ok(render(200).left.some(x=>x!==0));
  assert.ok(render(65).right.slice(-7).every(x=>x===0));
  key(15,129,[0x3e,0,0,1,254]); render(91);
  mute(15,true); assert.ok(render(17).left.every(x=>x===0));
  mute(15,false); render(27); write(120,0);
  for (let i=0;i<128;i++) {
    write(4096+128+i,i*33&255);
    write(128+i,i<64 ? 0xe0 : 0x0b);
  }
  key(0,7,[1,10,12,255,1]); // One-shot envelope, hard left then hard right.
  let audio=render(200);
  assert.ok(audio.left.some(x=>x!==0) && audio.right.every(x=>x===0));
  audio=render(320);
  assert.ok(audio.right.some(x=>x!==0) && audio.right.slice(-5).every(x=>x===0));
  key(0,131,[1,10,12,255,1]); render(899);
  for (let i=0;i<128;i++) { write(4096+128+i,88); write(128+i,0x73); }
  audio=render(241);
  assert.ok(audio.left.every(x=>x===audio.left[0] && x>0));
  key(15,1,[0x4d,127,0,1,254]); render(259);
  reset(); assert.ok(render(75).right.every(x=>x===0));
});
