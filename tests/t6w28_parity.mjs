// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtemp,readFile,rm} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join,resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {T6W28} from '../reference/t6w28/t6w28.mjs';

const [wasmDir,native] = process.argv.slice(2);
assert.ok(wasmDir && (wasmDir !== '-' || native), 'Pass a WASM directory or - and a native fixture');
let module;
if (wasmDir !== '-') {
  const file = ext => resolve(wasmDir,'t6w28_wasm.'+ext);
  const {default:factory} = await import(pathToFileURL(file('js')));
  module = await factory({wasmBinary:await readFile(file('wasm'))});
  assert.equal(module._t6w28_create(0),0);
}
const temp = await mkdtemp(join(tmpdir(),'t6w28-'));
try {
  for (const rate of [32000,44100,48000,96000]) {
    let js = new T6W28(rate);
    const chip = module?._t6w28_create(rate);
    if (module) assert.ok(chip);
    const left = module?._malloc(8192*4), right = module?._malloc(8192*4);
    const commands = [], expected = [];
    function write(port,byte) {
      commands.push(['W',port,byte]);
      js.write(port,byte);
      module?._t6w28_write(chip,port,byte);
    }
    function period(port,ch,value) {
      write(port,128 | ch<<5 | value&15);
      write(port,value>>4);
    }
    function mute(all,l,r) {
      commands.push(['M',all,l,r]);
      js.mutedVoices=all; js.sideMutes=[l,r];
      module?._t6w28_set_mutes(chip,all,l,r);
    }
    function render(n) {
      commands.push(['R',n]);
      const l=new Float32Array(n), r=new Float32Array(n);
      js.render(l,r);
      if (module) {
        module._t6w28_render(chip,left,right,n);
        assert.deepEqual(module.HEAPF32.slice(left/4,left/4+n),l);
        assert.deepEqual(module.HEAPF32.slice(right/4,right/4+n),r);
      }
      for (let i=0;i<n;i++) expected.push(l[i],r[i]);
      return [l,r];
    }
    try {
      assert.ok(render(31).every(side=>side.every(v=>v===0)));
      for (let ch=0;ch<3;ch++) period(1,ch,41+57*ch);
      write(1,0x90);
      const [l,r]=render(341);
      assert.ok(l.some(v=>v!==0) && r.every(v=>v===0));
      for (let attenuation=0;attenuation<16;attenuation++) {
        write(0,0x90|attenuation);write(1,0xb0|attenuation);write(0,0xd1);
        render(89);
      }
      mute(7,0,0);
      write(1,0xf1);write(0,0xf3);
      for (let control=0;control<8;control++) {
        period(0,2,5);
        write(0,0xe0|control);
        const first=render(8192)[0];
        assert.ok(first.some(v=>v>0) && first.some(v=>v<0));
        period(0,2,17);
        render(2049);
      }
      mute(0,8,7); render(257);
      mute(15,0,0); assert.ok(render(67).every(side=>side.every(v=>v===0)));
      mute(0,0,0); render(129);
      commands.push(['Z']); js=new T6W28(rate); module?._t6w28_reset(chip);
      assert.ok(render(19).every(side=>side.every(v=>v===0)));
      // Exercise zero and maximum periods and interleaved independent port latches.
      period(1,0,0);period(1,1,1023);
      write(0,0x9f);write(1,0xb2);write(0,0);render(999);
      if (native) {
        const output=join(temp,'stereo.raw');
        execFileSync(resolve(native),[String(rate),output],{input:commands.map(cmd=>cmd.join(' ')).join('\n')});
        const pcm=Float32Array.from(expected);
        assert.deepEqual(await readFile(output),Buffer.from(pcm.buffer));
      }
      console.log(rate+' Hz: '+expected.length/2+' stereo frames matched');
    } finally {
      module?._free(right);module?._free(left);module?._t6w28_destroy(chip);
    }
  }
} finally { await rm(temp,{recursive:true,force:true}); }
