// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {createK054539Playback} from '../reference/k054539/playback.js';
import {compare} from './konami_pcm_compare.mjs';

for (const flags of [0,1,2,4,7]) {
  const clock=flags===0?48000:18432000;
  await compare('k054539',flags,clock,createK054539Playback(clock,flags),({write,load,mute,render,reset})=>{
    const rom=new Uint8Array(159);
    for (let i=0;i<rom.length;i++) rom[i]=(31*i+7)%127;
    rom.set([0x80],16); rom.set([0,0x80],80); rom.set([0x88],115);
    load(rom.length,0,rom);
    function word(addr,value) {
      write(addr,value&255); write(addr+1,(value>>8)&255); write(addr+2,value>>16);
    }
    function key(ch,mode,start,loop,pan) {
      const base=32*ch;
      word(base,0x10000); word(base+8,loop); word(base+12,start);
      write(base+3,ch); write(base+4,0); write(base+5,pan);
      write(base+6,160); write(base+7,0);
      write(0x200+2*ch,mode); write(0x201+2*ch,1); write(0x214,1<<ch);
    }
    write(0x22f,1);
    key(0,0,0,2,0x11);
    const direct=render(8);
    assert.ok((flags&1 ? direct.left : direct.right).some(x=>x!==0));
    write(0x215,1);
    const tail=render(50);
    assert.equal(tail.left.some(x=>x!==0),!(flags&2));
    assert.deepEqual(tail.left,tail.right);
    key(0,0,0,2,0x11); key(3,4,64,66,0x8e);
    key(7,8,99,101,0x13); key(6,36,98,94,0x18);
    render(109); mute(7,true); render(57); mute(7,false); render(89);
    write(0x201,0); render(70);
    word(3*32,0x21764);
    load(rom.length,72,rom.slice(3,11)); render(177);
    write(0x22f,129); write(0x215,255); render(37); write(0x22f,1);
    write(0x22e,128); write(0x22d,7); write(0x22d,137);
    render(4096); render(4096);
    load(0,0,new Uint8Array()); render(20);
    reset(); load(rom.length,0,rom); write(0x22f,1);
    key(1,8,99,101,0x8f); render(59);
  });
}
