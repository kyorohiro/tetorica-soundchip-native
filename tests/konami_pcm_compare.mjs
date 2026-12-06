// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtemp,readFile,rm} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join,resolve} from 'node:path';
import {pathToFileURL} from 'node:url';

export async function compare(chip, flags, clock, player, stimulus) {
  const [directory,fixture]=process.argv.slice(2);
  assert.ok(directory && (directory!=='-' || fixture));
  const target=player[chip+'Target'], commands=[], expected=[];
  const tmp=await mkdtemp(join(tmpdir(),chip+'-'));
  let wasm, handle, buffer;
  const call=(name,...args)=>wasm?.['_'+chip+'_'+name](...args);
  try {
    if (directory!=='-') {
      const path=ext=>resolve(directory,chip+'_wasm.'+ext);
      const {default:load}=await import(pathToFileURL(path('js')));
      wasm=await load({wasmBinary:await readFile(path('wasm'))});
      handle=call('create',flags);
      buffer=wasm._malloc(32768);
      assert.ok(handle && buffer);
      assert.equal(call('sample_rate',clock),player.sampleRate());
    }
    const ops={
      write(a,b) {
        commands.push(['W',a,b]); target.writeRegister(a,b); call('write',handle,a,b);
      },
      load(size,offset,bytes) {
        assert.ok(bytes.length<=1024);
        commands.push(['L',size,offset,bytes.length,...bytes]);
        target.loadSampleMemory(bytes,offset,size);
        if (wasm) {
          wasm.HEAPU8.set(bytes,buffer);
          assert.equal(call('load_rom',handle,buffer,bytes.length,offset,size),1);
        }
      },
      mute(ch,on) {
        commands.push(['M',ch,+on]); player.setChannelMuted(ch,on);
        if (wasm) assert.equal(call('mute',handle,ch,+on),1);
      },
      reset() { commands.push(['X']); player.reset(); call('reset',handle); },
      render(n) {
        assert.ok(n<=4096);
        const {left,right}=player.processFrames(n);
        commands.push(['R',n]); expected.push(...left,...right);
        if (wasm) {
          call('render',handle,buffer,buffer+16384,n);
          for (const [i,side] of [left,right].entries()) {
            const start=buffer/4+4096*i;
            assert.deepEqual(wasm.HEAPF32.slice(start,start+n),side);
          }
        }
        return {left,right};
      }
    };
    stimulus(ops);
    assert.ok(expected.some(x=>x!==0));
    if (fixture) {
      const path=join(tmp,'stereo.raw');
      execFileSync(resolve(fixture),[String(flags),path],{input:commands.map(row=>row.join(' ')).join('\n')});
      const bytes=await readFile(path);
      assert.deepEqual(new Float32Array(bytes.buffer,bytes.byteOffset,bytes.length/4),Float32Array.from(expected));
    }
    console.log(chip+' flags '+flags+': '+expected.length/2+' stereo frames matched');
  } finally {
    if (buffer) wasm._free(buffer);
    if (handle) call('destroy',handle);
    await rm(tmp,{recursive:true,force:true});
  }
}
