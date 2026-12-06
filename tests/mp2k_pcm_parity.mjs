// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {mixPcm8} from '../reference/mp2k_pcm/pcm-mixer.mjs';

const [directory, fixture] = process.argv.slice(2);
assert.ok(directory && (directory !== '-' || fixture));
let wasm;
if (directory !== '-') {
  const path = ext => resolve(directory,'mp2k_pcm_wasm.'+ext);
  const {default: load} = await import(pathToFileURL(path('js')));
  wasm = await load({wasmBinary: await readFile(path('wasm'))});
}

function check(frames, ga, gb, samples, expected) {
  const voices = ga.length;
  const input = Buffer.concat([ga,gb,samples]);
  if (fixture) {
    const actual = execFileSync(resolve(fixture),[String(voices),String(frames)],{input});
    assert.deepEqual(actual,expected);
  }
  if (wasm) {
    const p = wasm._malloc(input.length + frames*2);
    assert.ok(p);
    try {
      wasm.HEAPU8.set(input,p);
      const a = p+input.length, b = a+frames;
      assert.equal(wasm._mp2k_pcm_mix(p+2*voices,p,p+voices,voices,frames,a,b),1);
      assert.deepEqual(Buffer.from(wasm.HEAPU8.subarray(a,b+frames)),expected);
    } finally { wasm._free(p); }
  }
}
for (const voices of [1,2,3]) {
  const frames = 6528;
  const samples = Buffer.alloc(frames*voices);
  for (let i=480; i<frames; i++) samples.fill(((i-480)%256-128)&255,i*voices,(i+1)*voices);
  const captured = await Promise.all(['A','B'].map(side=>readFile(
    new URL('../reference/mp2k_pcm/fixed-'+voices+'-'+side+'.bin',import.meta.url))));
  check(frames,Buffer.alloc(voices,125),Buffer.alloc(voices,123),samples,Buffer.concat(captured));
}
// Distinct voices and asymmetric/extreme gain pairs, across the full supported slot range.
for (let voices=0; voices<=12; voices++) {
  const frames=257, ga=Buffer.alloc(voices), gb=Buffer.alloc(voices);
  for (let ch=0;ch<voices;ch++) { ga[ch]=255-ch*17; gb[ch]=ch*23; }
  const samples=Buffer.alloc(frames*voices), expected=Buffer.alloc(2*frames);
  for (let i=0;i<frames;i++) {
    const row=Int8Array.from({length:voices},(_,ch)=>i*(ch+1)+ch*37);
    samples.set(row,i*voices);
    expected[i]=mixPcm8(row,ga);
    expected[frames+i]=mixPcm8(row,gb);
  }
  check(frames,ga,gb,samples,expected);
}
console.log('MP2K dry mixer: 39168 SkyEmu FIFO bytes and 6682 independent JS comparison bytes matched');

const fixedStep = 2**23, oneShot = 0xffffffff;
const shortWave = Buffer.from([-110,77,53,-91,118,7,-73,99]);
const ramp = n => Buffer.from(Array.from({length:n},(_,i)=>(i%256)-128));
const cases = [
  ['reader-low',shortWave,2,8929*627],
  ['reader-base',shortWave,2,13379*627],
  ['reader-high',shortWave,2,20045*627],
  ['reader-oneshot-short',shortWave,oneShot,8929*627],
  ['reader-fixed-hit-60',ramp(2049),oneShot,fixedStep],
  ['fixed-1',ramp(257),0,fixedStep]
];
for (const [name,wave,loop,step] of cases) {
  const captured = await Promise.all(['A','B'].map(side=>readFile(
    new URL('../reference/mp2k_pcm/'+name+'-'+side+'.bin',import.meta.url))));
  for (const side of captured) {
    assert.equal(side.length,6528);
    assert.ok(side.subarray(0,480).every(v=>v===0));
  }
  const expected=Buffer.concat(captured.map(side=>side.subarray(480)));
  if (fixture) {
    assert.deepEqual(execFileSync(resolve(fixture),['reader',String(loop),String(step)],{input:wave}),expected,name);
  }
  if (wasm) {
    const frames=6048;
    const p=wasm._malloc(8+wave.length+frames*2);
    assert.ok(p);
    let reader;
    try {
      wasm.HEAPU8.set(wave,p+8);
      reader=wasm._mp2k_pcm_reader_create(p+8,wave.length,loop,wave.length-1,step);
      assert.ok(reader);
      new DataView(wasm.HEAPU8.buffer).setUint32(p,reader,true);
      wasm.HEAPU8.set([125,123],p+4);
      const a=p+8+wave.length,b=a+frames;
      assert.equal(wasm._mp2k_pcm_render(p,p+4,p+5,1,127,a,b),1);
      assert.equal(wasm._mp2k_pcm_render(p,p+4,p+5,1,frames-127,a+127,b+127),1);
      assert.deepEqual(Buffer.from(wasm.HEAPU8.subarray(a,b+frames)),expected,name);
    } finally {
      if (reader) wasm._mp2k_pcm_reader_destroy(reader);
      wasm._free(p);
    }
  }
}
console.log('MP2K readers: 72576 post-start FIFO bytes matched in six cases');

// Issue controls before the boundary: the old gain still applies until the tick.
for (const [name,offTick] of [['held'],['off-attack',2],['off-decay',6],['off-sustain',14],
                              ['live-gain'],['drum-pan-160'],['gain-41-9-11-73']]) {
  const live=name==='live-gain' || name==='drum-pan-160';
  const attack=live || name.startsWith('gain-') ? 37 : 64;
  const adsr=attack===37 ? [37,255,255,128] : [64,192,80,128];
  const wave=live ? ramp(257) : Buffer.alloc(257,127);
  const controls=name.startsWith('gain-') ? [41,9,73,64,11] : [127,64,127,name==='drum-pan-160'?32:64,15];
  const ops=[['C',...controls]];
  let cursor=0;
  function until(sample) {
    if (sample>cursor) ops.push(['R',sample-cursor]);
    cursor=sample;
  }
  if (offTick) { until(224*offTick-11); ops.push(['K']); }
  if (live) {
    for (const [tick,volume,pan] of [[2,75,64],[8,75,0],[9,75,127],[11,0,127],[13,98,46]]) {
      until(224*tick-19);
      ops.push(['C',volume,pan,...controls.slice(2)]);
      until(224*tick+7);
    }
  }
  until(6048);
  const files=await Promise.all(['A','B'].map(side=>readFile(new URL(
    '../reference/mp2k_pcm/control-'+name+'-'+side+'.bin',import.meta.url))));
  for (const side of files) {
    assert.equal(side.length,6528);
    assert.ok(side.subarray(0,480).every(x=>x===0));
  }
  const expected=Buffer.concat(files.map(side=>side.subarray(480)));
  if (fixture) {
    const input=Buffer.concat([wave,Buffer.from(ops.map(row=>row.join(' ')).join('\n'))]);
    assert.deepEqual(execFileSync(resolve(fixture),['channel',...adsr.map(String)],{input}),expected,name);
  }
  if (wasm) {
    const base=wasm._malloc(4+wave.length+2*6048);
    assert.ok(base);
    const a=base+4+wave.length, b=a+6048;
    let reader,ch;
    try {
      wasm.HEAPU8.set(wave,base+4);
      reader=wasm._mp2k_pcm_reader_create(base+4,wave.length,0,256,fixedStep);
      ch=wasm._mp2k_pcm_channel_create(reader,224,...adsr);
      assert.ok(reader && ch);
      new DataView(wasm.HEAPU8.buffer).setUint32(base,ch,true);
      let pos=0;
      for (const [op,...args] of ops) {
        if (op==='K') wasm._mp2k_pcm_channel_key_off(ch);
        else if (op==='C') assert.equal(wasm._mp2k_pcm_channel_controls(ch,...args),1);
        else {
          let remaining=args[0];
          while (remaining) {
            const n=Math.min(remaining,113);
            assert.equal(wasm._mp2k_pcm_channel_render(base,1,n,a+pos,b+pos),1);
            pos+=n; remaining-=n;
          }
        }
      }
      assert.deepEqual(Buffer.from(wasm.HEAPU8.subarray(a,b+6048)),expected,name);
    } finally {
      if (ch) wasm._mp2k_pcm_channel_destroy(ch);
      if (reader) wasm._mp2k_pcm_reader_destroy(reader);
      wasm._free(base);
    }
  }
}
console.log('MP2K channel: 84672 post-start FIFO bytes matched in seven ADSR and gain cases');
