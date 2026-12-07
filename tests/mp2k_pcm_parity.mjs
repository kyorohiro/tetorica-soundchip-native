// SPDX-License-Identifier: BSD-3-Clause
import {createHash} from 'node:crypto';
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

// Sparse original-driver FIFO values and independent RAM status/level observations.
const echoCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/pseudo-echo.json',import.meta.url)));
let echoBytes=0;
for (const {mode,tick,start,length,state,A,B} of echoCases) {
  const frames=length-start;
  const [,level,updates]=mode.match(/tail-(\d+)-(\d+)/).map(Number);
  const natural=mode.endsWith('-natural');
  const adsr=natural ? [255,128,0,128] : [64,192,80,128];
  const expected=Buffer.concat([A,B].map(changes=>{
    const side=Buffer.alloc(length);
    for (const [i,value] of changes) side.fill(value,i);
    return side.subarray(start);
  }));
  const ops=[];
  let index=0;
  for (let frame=0;frame*tick<frames;frame++) {
    if (!natural && frame===6) ops.push(['K']);
    const n=Math.min(tick,frames-frame*tick);
    while (index+1<state.length && Math.round((state[index+1][0]-state[0][0])/280896)<=frame) index++;
    const [,status,amplitude]=state[index];
    const stage=!status ? 0 : status&4 ? 5 : status&64 ? 4 : [0,3,2,1][status&3];
    ops.push(['R',1],['S',stage,amplitude]);
    if (stage===5) ops.push(['K']); // A repeated key-off must not restart the tail.
    if (n>1) ops.push(['R',n-1],['S',stage,amplitude]);
  }
  const wave=Buffer.alloc(257,127);
  if (fixture) {
    const input=Buffer.concat([wave,Buffer.from(ops.map(row=>row.join(' ')).join('\n'))]);
    const args=['channel',...adsr,level,updates,tick,frames].map(String);
    assert.deepEqual(execFileSync(resolve(fixture),args,{input}),expected,mode);
  }
  if (wasm) {
    const base=wasm._malloc(4+wave.length+frames*2);
    assert.ok(base);
    const a=base+4+wave.length,b=a+frames;
    let reader,ch,pos=0;
    try {
      wasm.HEAPU8.set(wave,base+4);
      reader=wasm._mp2k_pcm_reader_create(base+4,257,0,256,fixedStep);
      ch=wasm._mp2k_pcm_channel_create_with_echo(reader,tick,...adsr,level,updates);
      assert.ok(reader && ch);
      new DataView(wasm.HEAPU8.buffer).setUint32(base,ch,true);
      for (const [op,n,value] of ops) {
        if (op==='K') wasm._mp2k_pcm_channel_key_off(ch);
        else if (op==='S') {
          assert.equal(wasm._mp2k_pcm_channel_stage(ch),n,mode);
          if (n) assert.equal(wasm._mp2k_pcm_channel_level(ch),value,mode);
        } else {
          assert.equal(wasm._mp2k_pcm_channel_render(base,1,n,a+pos,b+pos),1);
          pos+=n;
        }
      }
      assert.deepEqual(Buffer.from(wasm.HEAPU8.subarray(a,b+frames)),expected,mode);
    } finally {
      if (ch) wasm._mp2k_pcm_channel_destroy(ch);
      if (reader) wasm._mp2k_pcm_reader_destroy(reader);
      wasm._free(base);
    }
  }
  echoBytes+=expected.length;
}
console.log('MP2K pseudo-echo: '+echoBytes+' FIFO bytes and seven RAM stage/level traces matched');

const allocations=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/allocation.json',import.meta.url)));
let rejected=0;
for (const {name,limit,requests,A,B} of allocations) {
  const frames=5600, ops=[];
  let cursor=0;
  for (const [tick,op,...args] of requests) {
    if (tick*224>cursor) ops.push(['R',tick*224-cursor]);
    cursor=tick*224;
    ops.push([op,...args]);
    if (op==='N' && args.at(-1)===-1) rejected++;
  }
  ops.push(['R',frames-cursor]);
  const expected=Buffer.concat([A,B].map(changes=>{
    const side=Buffer.alloc(6528);
    for (const [offset,value] of changes) side.fill(value,offset);
    assert.ok(side.subarray(0,928).every(x=>x===0));
    return side.subarray(928);
  }));
  const label='allocation '+name+' / '+limit+' slots';
  if (fixture) {
    const input=ops.map(row=>row.join(' ')).join('\n');
    assert.deepEqual(execFileSync(resolve(fixture),['allocate',String(limit),name==='tail'?'1':'0'],{input}),expected,label);
  }
  if (wasm) {
    const base=wasm._malloc(24*limit+8+2*frames);
    assert.ok(base);
    const table=base, tracks=table+4*limit, prios=tracks+4*limit, active=prios+4*limit;
    const wave=active+4*limit, a=wave+8,b=a+frames;
    const slots=Array(limit).fill(null);
    const word=(p,v)=>new DataView(wasm.HEAPU8.buffer).setUint32(p,v,true);
    const dispose=s=>{
      if (s) {wasm._mp2k_pcm_channel_destroy(s.channel);wasm._mp2k_pcm_reader_destroy(s.reader);}
    };
    let pos=0;
    try {
      wasm.HEAPU8.fill(0,base,wave);
      wasm.HEAPU8.fill(127,wave,wave+5);
      for (const [op,...args] of ops) {
        if (op==='R') {
          const sounding=slots.filter(Boolean);
          sounding.forEach((s,i)=>word(active+4*i,s.channel));
          const n=args[0];
          assert.equal(wasm._mp2k_pcm_channel_render(active,sounding.length,n,a+pos,b+pos),1);
          pos+=n;
        } else if (op==='K') {
          const s=slots.find(s=>s && s.track===args[0] && s.key===args[1]);
          assert.ok(s); wasm._mp2k_pcm_channel_key_off(s.channel);
        } else {
          const [track,key,priority,velocity,observed]=args;
          const i=wasm._mp2k_pcm_choose_slot(table,tracks,prios,limit,track,priority);
          assert.equal(i,observed,label);
          if (i<0) continue;
          dispose(slots[i]);
          const reader=wasm._mp2k_pcm_reader_create(wave,5,0,4,fixedStep);
          const channel=wasm._mp2k_pcm_channel_create_with_echo(reader,224,255,255,255,128,
            name==='tail' && track===2 ? 64 : 0,12);
          slots[i]={track,key,reader,channel};
          assert.ok(reader && channel);
          assert.equal(wasm._mp2k_pcm_channel_controls(channel,127,64,velocity,64,15),1);
          word(table+4*i,channel); word(tracks+4*i,track); wasm.HEAPU8[prios+i]=priority;
        }
      }
      assert.deepEqual(Buffer.from(wasm.HEAPU8.subarray(a,b+frames)),expected,label);
    } finally { slots.forEach(dispose);wasm._free(base); }
  }
}
assert.equal(allocations.length,55);
assert.equal(rejected,15);
console.log('MP2K allocation: 55 RAM assignment traces, 15 rejected notes and 616000 post-start FIFO bytes matched');

const reverbCases = JSON.parse(await readFile(new URL('../reference/mp2k_pcm/reverb.json',import.meta.url)));
for (const {mode, update, onset, depth, amplitude, gains, frames, sha256} of reverbCases) {
  const dry = gains.map(gain => {
    const side = Buffer.alloc(frames);
    if (mode === 'dense-echo') {
      for (let i = 0; i < 2304; i++) side[onset+i] = 3 * (((i%256-128)*gain) >> 8);
    } else side[onset] = (amplitude*gain) >> 8;
    return side;
  });
  const changes = [[0,depth]];
  if (mode === 'live-reverb') {
    for (const [tick,value] of [[7,0],[8,127],[13,32]]) changes.push([onset+tick*update,value]);
  }
  for (const blockSize of [frames,317]) {
    const blocks = [];
    for (let change = 0; change < changes.length; change++) {
      const [start,value] = changes[change];
      const end = changes[change+1]?.[0] ?? frames;
      for (let i = start; i < end; i += blockSize) blocks.push([i,Math.min(end-i,blockSize),value]);
    }
    const verify = sides => {
      assert.deepEqual(sides.map(s => createHash('sha256').update(s).digest('hex')),sha256,mode);
    };
    if (fixture) {
      const input = Buffer.concat(blocks.flatMap(([i,n,value]) =>
        [Buffer.from(n+' '+value+'\n'), ...dry.map(s => s.subarray(i,i+n))]));
      const result = execFileSync(resolve(fixture),['reverb',String(update)],{input});
      const sides = [Buffer.alloc(frames),Buffer.alloc(frames)];
      let offset = 0;
      for (const [i,n] of blocks) for (const side of sides) {
        result.copy(side,i,offset,offset+n);
        offset += n;
      }
      assert.equal(result.length,offset);
      verify(sides);
    }
    if (wasm) {
      const r = wasm._mp2k_pcm_reverb_create(update);
      const p = wasm._malloc(2*frames);
      assert.ok(r && p);
      try {
        wasm.HEAPU8.set(dry[0],p);
        wasm.HEAPU8.set(dry[1],p+frames);
        for (const [i,n,value] of blocks)
          assert.equal(wasm._mp2k_pcm_reverb_process(r,value,n,p+i,p+frames+i),1);
        verify([0,1].map(s => wasm.HEAPU8.subarray(p+s*frames,p+(s+1)*frames)));
      } finally {
        wasm._free(p);
        wasm._mp2k_pcm_reverb_destroy(r);
      }
    }
  }
}
console.log('MP2K shared reverb: '+reverbCases.length+' AKLE captures match in full and 317-sample blocks');

const squares = JSON.parse(await readFile(new URL('../reference/mp2k_pcm/squares.json',import.meta.url)));
for (const c of squares) {
  const args = [c.square,c.key,c.duty,...c.adsr,c.gate];
  const native = fixture && execFileSync(resolve(fixture),['square',...args.map(String)]);
  const handle = wasm && wasm._mp2k_square_create(c.square,48000);
  const scratch = wasm && wasm._malloc(12+805*4);
  const writes = [], edges = [];
  let cursor=0, sample=0, previous=0;
  try {
    if (wasm) {
      assert.ok(handle && scratch);
      assert.equal(wasm._mp2k_square_key_on(handle,c.key,c.duty,15,...c.adsr),1);
    }
    for (let tick=0;tick<c.gate+96;tick++) {
      const end=Math.round((tick+1)*280896*48000/16777216);
      const count=end-sample;
      let pairs, signs;
      if (native) {
        const bytes=2*native[cursor++];
        pairs=native.subarray(cursor,cursor+bytes); cursor+=bytes;
        signs=native.subarray(cursor,cursor+count); cursor+=count;
      }
      if (wasm) {
        if (tick===c.gate) wasm._mp2k_square_key_off(handle);
        const n=wasm._mp2k_square_tick(handle,scratch);
        const data=Buffer.from(wasm.HEAPU8.subarray(scratch,scratch+2*n));
        wasm._mp2k_square_render(handle,scratch+12,count);
        const wave=Buffer.from(Array.from(wasm.HEAPF32.subarray((scratch+12)/4,(scratch+12)/4+count),v=>1+Math.sign(v)));
        if (native) { assert.deepEqual(data,pairs); assert.deepEqual(wave,signs); }
        pairs=data; signs=wave;
      }
      for (let i=0;i<pairs.length;i+=2) writes.push([tick,pairs[i],pairs[i+1]]);
      for (let i=0;i<count;i++) {
        const sign=signs[i]-1;
        if (sign!==previous) edges.push([sample+i,sign]);
        previous=sign;
      }
      sample=end;
    }
    if (native) assert.equal(cursor,native.length);
    assert.deepEqual(writes,c.writes,'square registers '+args);
    if (c.edges.length) {
      // CPU time before key-off can move the final partial cycle.
      const stop=Math.min(edges.at(-1)[0],c.edges.at(-1)[0])-64;
      const got=edges.filter(([i])=>i<stop), expected=c.edges.slice(0,got.length);
      assert.ok(got.length>=c.edges.length-5);
      got.forEach(([i,s],j)=>{assert.equal(s,expected[j][1]);assert.ok(Math.abs(i-expected[j][0])<=2);});
      assert.equal(edges.at(-1)[1],0);
      assert.ok(Math.abs(edges.at(-1)[0]-c.edges.at(-1)[0])<48);
    }
  } finally { if (wasm) { wasm._free(scratch); wasm._mp2k_square_destroy(handle); } }
}
console.log('MP2K square 1/2: '+squares.length+' AKLE register traces, pulse edges at 48 kHz');

const sweeps=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/sweep.json',import.meta.url)));
for (const {raw,control,commands,freq,level,edges} of sweeps) {
  const label='Square 1 sweep '+raw+' '+control;
  const codes={on:'N',off:'K',pitch:'P',tick:'T'};
  const first=commands[0].at, end=commands.at(-1).at;
  const script=commands.map(c=>[c.at,codes[c.op],c.period,c.writes.length/2,...c.writes].join(' ')).join('\n');
  const states=fixture ? execFileSync(resolve(fixture),['sweep',String(raw)],{input:script}) : Buffer.alloc(end*4);
  assert.equal(states.length,end*4);
  if (wasm) {
    const s=wasm._mp2k_square_create(1,48000), p=wasm._malloc(16);
    assert.ok(s && p);
    let pos=0;
    try {
      assert.equal(wasm._mp2k_square_set_sweep(s,raw),1);
      for (const c of commands) {
        while (pos<c.at) {
          wasm._mp2k_square_render(s,p,1);
          const period=wasm._mp2k_square_period(s);
          const data=[period&255,period>>8,wasm._mp2k_square_output_level(s),1+Math.sign(wasm.HEAPF32[p/4])];
          if (fixture) {
            for (let j=0;j<4;j++) assert.equal(states[4*pos+j],data[j],label);
          } else states.set(data,4*pos);
          pos++;
        }
        if (c.op==='on') assert.equal(wasm._mp2k_square_key_on(s,60,2,15,0,0,15,0),1);
        if (c.op==='off') wasm._mp2k_square_key_off(s);
        if (c.op==='pitch') assert.equal(wasm._mp2k_square_set_period(s,c.period),1);
        const n=wasm._mp2k_square_tick(s,p);
        assert.deepEqual(Array.from(wasm.HEAPU8.subarray(p,p+2*n)),c.writes,label);
      }
    } finally { wasm._mp2k_square_destroy(s); wasm._free(p); }
  }
  const freqChanges=[],levelChanges=[],waveEdges=[];
  let lastSign=0;
  for (let i=first;i<end-5;i++) {
    const reg=states.readUInt16LE(i*4), vol=states[i*4+2], sign=states[i*4+3]-1;
    if (freqChanges.at(-1)?.[1]!==reg) freqChanges.push([i,reg]);
    if ((levelChanges.at(-1)?.[1] ?? 0)!==vol) levelChanges.push([i,vol]);
    if (sign!==lastSign) waveEdges.push(i);
    lastSign=sign;
  }
  for (const [actual,reference] of [[freqChanges,freq],[levelChanges,level]]) {
    assert.deepEqual(actual.map(x=>x[1]),reference.map(x=>x[1]),label);
    actual.forEach(([at],i)=>assert.ok(Math.abs(at-reference[i][0])<=4,label+' transition '+at));
  }
  const refEdges=edges.map(e=>e[0]);
  for (let j=0;j<freq.length;j++) {
    const start=freq[j][0]+5, stop=(freq[j+1]?.[0] ?? end)-5;
    // Allow for different oscillator phase at a pitch write. Two periods
    // leave a full cycle inside the interval regardless of starting phase.
    if (stop-start<2*(2048-freq[j][1])*48000/131072+4) continue;
    const k=refEdges.findIndex(i=>i>=start), l=waveEdges.findIndex(i=>i>=start);
    if (k<0 || !(refEdges[k+2]<stop)) continue;
    assert.ok(l>=0 && waveEdges[l+2]<stop+4,label+' missing wave cycle');
    assert.ok(Math.abs((refEdges[k+2]-refEdges[k])-(waveEdges[l+2]-waveEdges[l]))<=2,label+' wave period');
  }
}
console.log('MP2K Square 1 sweep: 18 settings and 8 resolved bend/LFO streams match AKLE');

const waveCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/wave.json',import.meta.url)));
for (const {driver,mode,writes,levels,edges,peaks} of waveCases) {
  const profile=Number(driver==='guilty'), name=driver+' '+mode;
  const duet=mode==='wave-duet', env=mode.startsWith('wave-env');
  const [attack,decay,sustain,release]=env?mode.split('-').slice(2,6).map(Number):[0,0,15,0];
  const gate=env&&!mode.endsWith('short')?96:8;
  const duration=mode.endsWith('again')?160:env?gate+96:20;
  const first=duet?4:0, blocks=[];
  for (let tick=0;tick<duration;tick++) {
    const shape=tick===0?(duet?2:1):tick===4&&mode==='wave-switch'?2:0;
    const retrigger=(!duet && !env && tick===10) || (tick===99 && mode.endsWith('again'));
    const key=tick===first ? (duet?48:60) : retrigger?60:0;
    const off=Number(tick===(duet?12:gate)||(!env&&!duet&&tick===18));
    const boundary=t=>Math.round(t*280896*48000/16777216);
    blocks.push([shape,key,off,attack,decay,sustain,release,boundary(tick+1)-boundary(tick)]);
  }
  const native=fixture && execFileSync(resolve(fixture),['wave',String(profile)],{input:blocks.map(b=>b.join(' ')).join('\n')});
  const w=wasm && wasm._mp2k_wave_create(profile,48000), p=wasm && wasm._malloc(805*4);
  let cursor=0;
  try {
    for (const [tick,[shape,key,off,a,d,s,r,frames]] of blocks.entries()) {
      let pairs,level,mono;
      if (native) {
        const bytes=2*native[cursor++];
        pairs=Array.from(native.subarray(cursor,cursor+bytes)); cursor+=bytes;
        level=native[cursor++]; mono=native.subarray(cursor,cursor+frames); cursor+=frames;
      }
      if (wasm) {
        assert.ok(w && p);
        if (shape) {
          const ram=Uint8Array.from({length:16},(_,i)=>shape===1?i*17:i<8?i*34+1:(15-i)*34+16);
          wasm.HEAPU8.set(ram,p);
          assert.equal(wasm._mp2k_wave_select(w,shape,p),1);
        }
        if (key) assert.equal(wasm._mp2k_wave_key_on(w,key,15,a,d,s,r),1);
        if (off) wasm._mp2k_wave_key_off(w);
        const n=wasm._mp2k_wave_tick(w,p);
        const got=Array.from(wasm.HEAPU8.subarray(p,p+2*n)), vol=wasm._mp2k_wave_level(w);
        wasm._mp2k_wave_render(w,p,frames);
        const quantized=Buffer.from(Array.from(wasm.HEAPF32.subarray(p/4,p/4+frames),v=>8+8*v));
        if (native) { assert.deepEqual(got,pairs); assert.equal(vol,level); assert.deepEqual(quantized,mono); }
        pairs=got; level=vol; mono=quantized;
      }
      assert.deepEqual(pairs,writes.filter(x=>x[0]===tick).flatMap(x=>x.slice(1)),name+' writes tick '+tick);
      for (const lookup of levels.filter(x=>x[0]===tick)) assert.equal(level,lookup[1],name+' software level');
      let peak=0;
      for (const byte of mono.subarray(120,680)) peak=Math.max(peak,Math.abs(byte-8));
      assert.equal(peak,peaks[tick],name+' output peak at tick '+tick);
      if (tick===first && edges.length) {
        const transitions=[];
        for (let i=0;i<500;i++) if (!i || mono[i]!==mono[i-1]) transitions.push([i,mono[i]-8]);
        const visible=edges.filter(e=>e[0]<496), got=transitions.filter(e=>e[0]<496);
        for (let i=0;i<Math.min(visible.length,got.length);i++) {
          assert.equal(got[i][1],visible[i][1],name);
          assert.ok(Math.abs(got[i][0]-visible[i][0])<=4,name+' wave step');
        }
        assert.ok(Math.abs(visible.length-got.length)<=1 && Math.abs(visible.at(-1)[0]-got.at(-1)[0])<=4,name+' final step');
      }
    }
    if (native) assert.equal(cursor,native.length);
  } finally { if (wasm) { wasm._free(p); wasm._mp2k_wave_destroy(w); } }
}
console.log('MP2K Wave: '+waveCases.length+' two-driver comparisons of Wave RAM, gate, ADSR and waveform');

const noiseProfiles=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/noise.json',import.meta.url)));
for (const [profile,{pitches,cases}] of noiseProfiles.entries()) {
  function compareNoise(blocks,inspect) {
    const native=fixture && execFileSync(resolve(fixture),['noise',String(profile)],{input:blocks.map(b=>b.join(' ')).join('\n')});
    const s=wasm && wasm._mp2k_noise_create(profile,48000), p=wasm && wasm._malloc(4096*4);
    let cursor=0;
    try {
      for (const [i,[action,key,width,env,frames]] of blocks.entries()) {
        let writes,pcm;
        if (native) {
          const size=native[cursor++]*2;
          writes=Array.from(native.subarray(cursor,cursor+size)); cursor+=size;
          pcm=Array.from(native.subarray(cursor,cursor+frames),v=>v-15); cursor+=frames;
        }
        if (wasm) {
          assert.ok(s && p);
          if (action===1) assert.equal(wasm._mp2k_noise_key_on(s,key,width,15,env,env?2:0,env?5:15,env?3:0),1);
          if (action===2) wasm._mp2k_noise_key_off(s);
          const n=action===3?0:wasm._mp2k_noise_tick(s,p);
          const pairs=Array.from(wasm.HEAPU8.subarray(p,p+n*2));
          wasm._mp2k_noise_render(s,p,frames);
          const samples=Array.from(wasm.HEAPF32.subarray(p/4,p/4+frames),v=>Math.round(v*15)+0);
          if (native) { assert.deepEqual(pairs,writes); assert.deepEqual(samples,pcm); }
          writes=pairs; pcm=samples;
        }
        inspect(i,writes,pcm);
      }
    } finally { if (wasm) { wasm._free(p); wasm._mp2k_noise_destroy(s); } }
  }
  compareNoise(pitches.map((_,k)=>[1,k,15,0,0]),(k,pairs)=>assert.equal(pairs[5],pitches[k]));
  for (const {gate,key,width,origin,writes,levels,edges} of cases) {
    const env=Number(gate==='env'), blocks=[[3,key,width,env,origin]];
    const boundary=t=>Math.round(t*280896*48000/16777216);
    for (let t=0;t<(env?120:20);t++) {
      const on=t===0 || (gate==='again' && t===9);
      const off=t===(env?96:8) || (gate==='again' && t===17);
      blocks.push([on?1:off?2:0,key,width,env,boundary(t+1)-boundary(t)]);
    }
    const label=[profile,gate,key,width].join('/'), actual=[], transitions=[], signs=[];
    let time=0, level=0, sign=0;
    compareNoise(blocks,(i,pairs,pcm)=>{
      if (!i) return;
      for (let j=0;j<pairs.length;j+=2) actual.push([i-1,pairs[j],pairs[j+1]]);
      for (const v of pcm) {
        if (level!==Math.abs(v)) { level=Math.abs(v); transitions.push([time,level]); }
        if (sign!==Math.sign(v)) { sign=Math.sign(v); signs.push([time,sign]); }
        time++;
      }
    });
    assert.deepEqual(actual,writes,label+' registers');
    // Compare settled levels; individual CPU writes can straddle one output sample.
    const stable=levels.filter(([t],j)=>!levels[j+1] || levels[j+1][0]-t>=4);
    assert.deepEqual(transitions.map(v=>v[1]),stable.map(v=>v[1]),label+' levels');
    stable.forEach(([at],i)=>assert.ok(Math.abs(at-transitions[i][0])<=16,label+' envelope timing '+[at,transitions[i][0]]));
    // Oscillator phase at first audible attack depends on the sub-frame trigger time.
    if (!env) edges.forEach(([at,value],i)=>{
      assert.equal(signs[i][1],value,label+' polarity');
      assert.ok(Math.abs(at-signs[i][0])<=5,label+' noise timing '+i);
    });
  }
}
console.log('MP2K Noise: 256 key mappings and 60 envelope, width and retrigger captures');

for (const file of ['tracks','track-wave']) {
  const full=file==='track-wave';
  const mixedTracks=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/'+file+'.json',import.meta.url)));
  for (const [profile,{frames,lead,writes,fifo,track,sweep,origin}] of mixedTracks.entries()) {
    const commands=[], duration=fifo.A.length-lead;
    if (full) {
      // Advance the free-running PSG clock to the captured note before key-on.
      let rest=Math.round(origin*48000/16777216);
      while (rest>0) { const n=Math.min(rest,805); commands.push([4,0,n]); rest-=n; }
    }
    assert.equal(fifo.A.length,fifo.B.length);
    for (let t=0;t*frames<duration;t++) {
      if (t===0) commands.push([0,0,0],[1,0,48],[0,1,1],[1,1,60]);
      if (t===4) commands.push([0,1,2]);
      if (t===8) commands.push([1,1,67]);
      if (t===12) commands.push([2,1,60]);
      if (t===16) commands.push([2,0,48],[2,1,67]);
      if (full && t===18) commands.push([1,1,67]);
      if (full && t===20) commands.push([0,1,3]);
      if (full && t===22) commands.push([2,1,67]);
      if (full && t===24) commands.push([1,1,67]);
      if (full && t===28) commands.push([2,1,67]);
      const boundary=tick=>Math.round(Math.min(tick,duration/frames)*280896*48000/16777216);
      commands.push([3,boundary(t+1)-boundary(t),Math.min(frames,duration-t*frames)]);
    }
    const native=fixture && execFileSync(resolve(fixture),[file,String(profile),String(frames)],
      {input:commands.map(c=>c.join(' ')).join('\n')});
    const p=wasm && wasm._mp2k_tracks_create(profile,frames,48000,4);
    const buf=wasm && wasm._malloc(276+84+2*frames+4*805*4);
    let cursor=0, tick=0, sample=lead;
    try {
      if (wasm) {
        assert.ok(p && buf);
        wasm.HEAPU8.fill(64,buf,buf+257);
        assert.equal(wasm._mp2k_tracks_pcm_program(p,0,buf,256,0,255,255,255,128),1);
        if (full) {
          assert.equal(wasm._mp2k_tracks_square1_program(p,1,2,0x4b,0,0,15,0),1);
          for (const id of [2,3]) {
            wasm.HEAPU8.set(Uint8Array.from({length:16},(_,i)=>id===2?17*i:255-17*i),buf+260);
            assert.equal(wasm._mp2k_tracks_wave_program(p,id,id,buf+260,0,0,8,0),1);
          }
        } else {
          assert.equal(wasm._mp2k_tracks_psg_program(p,1,2,2,0,0,15,0),1);
          assert.equal(wasm._mp2k_tracks_psg_program(p,2,4,7,0,0,15,0),1);
        }
      }
      for (const [op,ch,value] of commands) {
        if (op!==3) {
          if (wasm && op===4) wasm._mp2k_tracks_psg_render(p,value,buf+276,buf+276+805*4);
          if (wasm && op===0) assert.equal(wasm._mp2k_tracks_select(p,ch,value),1);
          if (wasm && op===1) assert.equal(wasm._mp2k_tracks_note_on(p,ch,value),1);
          if (wasm && op===2) wasm._mp2k_tracks_note_off(p,ch,value);
          continue;
        }
        const pairs=writes.filter(([clock])=>Math.round(clock/280896)===tick).flatMap(([,addr,v])=>[addr,v]);
        const packed=[pairs.length/2,...pairs];
        for (const side of ['A','B']) {
          for (let i=0;i<value;i++) {
            const change=fifo[side].changes.findLast(([index])=>index<=sample+i);
            packed.push(change[2]&255);
          }
        }
        const waveOn=(tick>=8 && tick<16) || (tick>=18 && tick<22) || (tick>=24 && tick<28);
        packed.push(full ? (tick<12?4:0)|(waveOn?8:0) : (tick<12?1:0)|(tick>=8 && tick<16?2:0));
        const middle=(origin+(tick+0.5)*280896)*48000/16777216;
        const referencePeriod=full && tick<12 ? sweep.findLast(([time])=>time<=middle)[1] : 0;
        if (full && tick<12) packed.push(referencePeriod&255,referencePeriod>>8);
        if (native) {
          assert.deepEqual(Array.from(native.subarray(cursor,cursor+packed.length)),packed,track+' native tick '+tick);
          cursor+=packed.length+(full && tick>=12?2:0);
        }
        if (wasm) {
          const out=buf+276, a=out+84, b=a+frames;
          const square=b+frames, noise=square+805*4;
          const n=full ? wasm._mp2k_tracks_tick_all(p,out) : wasm._mp2k_tracks_tick(p,out);
          assert.equal(wasm._mp2k_tracks_pcm_render(p,value,a,b),1);
          const square1=noise+805*4, wave=square1+805*4;
          let period=0;
          if (full) {
            const half=Math.floor(ch/2), offset=half*4;
            wasm._mp2k_tracks_psg_render_all(p,half,square1,square,wave,noise);
            period=wasm._mp2k_tracks_square1_period(p);
            wasm._mp2k_tracks_psg_render_all(p,ch-half,square1+offset,square+offset,wave+offset,noise+offset);
          } else wasm._mp2k_tracks_psg_render(p,ch,square,noise);
          const audible=ptr=>wasm.HEAPF32.subarray(ptr/4,ptr/4+ch).some(v=>v!==0);
          const mask=Number(audible(square)) | (Number(audible(noise))<<1) |
            (full && audible(square1)?4:0) | (full && audible(wave)?8:0);
          assert.deepEqual([n,...wasm.HEAPU8.subarray(out,out+n*2),...wasm.HEAPU8.subarray(a,a+value),
            ...wasm.HEAPU8.subarray(b,b+value),mask,...(full && tick<12?[period&255,period>>8]:[])],packed,track+' wasm tick '+tick);
        }
        sample+=value; tick++;
      }
      if (native) assert.equal(cursor,native.length);
    } finally { if (wasm) { wasm._mp2k_tracks_destroy(p); wasm._free(buf); } }
  }
}
console.log('MP2K mixed tracks: PCM FIFO, four PSG voices, sweep and Wave RAM reuse on two drivers');

for (const dual of [false,true]) {
  const file=dual?'psg-players':'psg-priority';
  const priorityCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/'+file+'.json',import.meta.url)));
  let replacements=0;
  for (const {type,first,priority,release,same,bg,events} of priorityCases) {
    const earlyKey=dual && !same && first!==bg?72:67;
    const lateKey=same?67:earlyKey===67?72:67;
    const preTicks=dual?0:2, size=dual?5:4, r=dual?1:3;
    const label=[file,type,first,priority,release,same,bg].join('/');
    const commands=Array.from({length:48+preTicks},(_,i)=>{
      if (dual && i===32) return [1,bg,75,bg===first?8:priority];
      if (dual && i===36) return [2,bg,75,0];
      switch (i-preTicks) {
        case 0: return [1,first,earlyKey,8];
        case 8: return [1,1-first,lateKey,priority];
        case (release?4:dual?(same?10:24):12): return [2,first,earlyKey,0];
        case (dual?12:16): return [2,1-first,lateKey,0];
        default: return [0,0,0,0];
      }
    });
    const native=fixture && execFileSync(resolve(fixture),[file,String(type)],
      {input:commands.map(c=>c.join(' ')).join('\n')});
    const p=wasm && wasm._mp2k_tracks_create(0,224,48000,1), buf=wasm && wasm._malloc(100);
    let cursor=0, owner=0, state=0, key=0, storedPriority=0;
    try {
      if (wasm) {
        assert.ok(p && buf);
        wasm.HEAPU8.set(Uint8Array.from({length:16},(_,i)=>17*i),buf);
        const ok=type===1 ? wasm._mp2k_tracks_square1_program(p,0,2,0,0,0,8,r) :
          type===3 ? wasm._mp2k_tracks_wave_program(p,0,0,buf,0,0,8,r) :
          wasm._mp2k_tracks_psg_program(p,0,type,type===2?2:15,0,0,8,r);
        assert.equal(ok,1);
        if (dual) for (const slot of [0,1]) assert.equal(wasm._mp2k_tracks_player_select(p,slot,0,0),1);
      }
      for (const [i,[action,track,input,pr]] of commands.entries()) {
        const tick=i-preTicks, triggers=[];
        for (const [t,event,a,b,c] of events) {
          if (t!==tick) continue;
          if (event==='trigger') triggers.push(a);
          if (event==='owner') owner=a;
          if (event==='state') { state=a; key=b; storedPriority=c; }
        }
        const accepted=Number(action===1 && owner===track);
        if (tick===8) replacements+=accepted;
        const status=state ? [state&64?2:1,owner,...(dual?[0]:[]),key,storedPriority] : Array(size).fill(0);
        function check(result,observed,pairs) {
          assert.equal(result,accepted,label+' acceptance '+tick);
          assert.deepEqual(observed,status,label+' slot '+tick);
          const got=[];
          for (let j=0;j<pairs.length;j+=2) {
            if (pairs[j]===[0,0x65,0x6d,0x75,0x7d][type] && pairs[j+1]&128) got.push(pairs[j+1]);
          }
          assert.deepEqual(got,triggers,label+' triggers '+tick);
        }
        if (native) {
          const result=native[cursor++], observed=Array.from(native.subarray(cursor,cursor+size)); cursor+=size;
          const n=native[cursor++]*2; check(result,observed,native.subarray(cursor,cursor+n)); cursor+=n;
        }
        if (wasm) {
          let result=0;
          if (action===1) result=dual ? wasm._mp2k_tracks_player_note_on(p,track,0,input,pr) :
            wasm._mp2k_tracks_note_on_priority(p,track,input,pr);
          if (action===2) {
            if (dual) wasm._mp2k_tracks_player_note_off(p,track,0,input);
            else wasm._mp2k_tracks_note_off(p,track,input);
          }
          const n=wasm._mp2k_tracks_tick_all(p,buf);
          assert.equal((dual?wasm._mp2k_tracks_player_psg_status:wasm._mp2k_tracks_psg_status)(p,type,buf+84),1);
          check(result,Array.from(wasm.HEAPU8.subarray(buf+84,buf+84+size)),wasm.HEAPU8.subarray(buf,buf+2*n));
        }
      }
      if (native) assert.equal(cursor,native.length);
    } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
  }
  console.log(file+': '+priorityCases.length+' AKLE captures, '+replacements+' replacements');
}

for (const file of ['pcm-players','pcm-groups']) {
  const groups=file==='pcm-groups';
  const pcmPlayers=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/'+file+'.json',import.meta.url)));
  assert.equal(pcmPlayers.length,18);
  for (const {bg,pool,priority,states,fifo} of pcmPlayers) {
    const label=file+' bg='+bg+' '+pool+' priority='+priority;
    const frames=224,ticks=24;
    const fx=1-bg, notes=pool==='spare'?3:4, key=pool==='release'?49:47+notes;
    const expectedSides=['A','B'].map(side=>{
      const bytes=Buffer.alloc(frames*ticks);
      for (const [offset,value] of fifo[side]) bytes.fill(value,offset);
      return bytes;
    });
    const slots=Array.from({length:4},()=>Buffer.alloc(6));
    const expected=[],commands=[],wasmBlocks=[];
    const p=wasm?wasm._mp2k_tracks_create(0,frames,48000,4):0;
    const buf=wasm?wasm._malloc(10+2*frames+24):0;
    try {
      if (wasm) {
        assert.ok(p && buf);
        for (const id of [0,1]) {
          wasm.HEAPU8.fill(id?160:127,buf+5*id,buf+5*id+5);
          if (groups) {
            assert.equal(wasm._mp2k_tracks_group_pcm_program(p,id,0,buf+5*id,4,0,255,255,255,id?64:128),1);
            assert.equal(wasm._mp2k_tracks_player_set_group(p,bg^id,id),1);
          } else assert.equal(wasm._mp2k_tracks_pcm_program(p,id,buf+5*id,4,0,255,255,255,128),1);
          assert.equal(wasm._mp2k_tracks_player_select(p,bg^id,0,groups?0:id),1);
        }
      }
      function event(action,player,note,pr=0) {
        commands.push([action,player,note,pr].join(' '));
        if (wasm && action===1) wasm._mp2k_tracks_player_note_on(p,player,0,note,pr);
        if (wasm && action===2) wasm._mp2k_tracks_player_note_off(p,player,0,note);
      }
      for (let tick=0;tick<ticks;tick++) {
        if (tick<notes) event(1,bg,48+tick,8);
        if (tick===4 && pool==='release') event(2,bg,key);
        if (tick===5) event(1,fx,key,priority);
        if (tick===8) event(2,bg,key);
        if (tick===12) event(2,fx,key);
        if (groups && tick===21) event(1,bg,55,8);
        event(0,0,0);
        for (const [at,i,...state] of states) if (at===tick) slots[i]=Buffer.from(state);
        expected.push(Buffer.concat([...expectedSides.map(bytes=>bytes.subarray(tick*frames,(tick+1)*frames)),...slots]));
        if (wasm) {
          const a=buf+10,status=a+2*frames;
          assert.equal(wasm._mp2k_tracks_pcm_render(p,frames,a,a+frames),1);
          for (let i=0;i<4;i++) assert.equal(wasm._mp2k_tracks_player_pcm_status(p,i,status+6*i),1);
          wasmBlocks.push(Buffer.from(wasm.HEAPU8.subarray(a,status+24)));
        }
      }
      function compare(bytes) {
        const reference=Buffer.concat(expected);
        assert.equal(bytes.length,reference.length);
        const diff=bytes.findIndex((value,i)=>value!==reference[i]);
        assert.equal(diff,-1,label+' byte '+diff+' observed '+bytes[diff]+' expected '+reference[diff]);
      }
      if (fixture) compare(execFileSync(resolve(fixture),[file,String(bg)],{input:commands.join('\n')+'\n'}));
      if (wasm) compare(Buffer.concat(wasmBlocks));
    } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
  }
  console.log(file+': 18 AKLE captures, 193536 FIFO bytes and 1728 physical slot snapshots matched');
}

const groupVoices=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/group-voices.json',import.meta.url)));
assert.equal(groupVoices.length,32);
for (const {type,bg,kind,priority,states,writes,fifo} of groupVoices) {
  const mixed=kind==='mixed',frames=224;
  const commands=Array.from({length:28},(_,tick)=>{
    if (tick===0) return [1,bg,8];
    if (tick===8) return [1,1-bg,priority];
    if (tick===12) return [2,1-bg,0];
    if (tick===(mixed?20:10)) return [2,bg,0];
    return [0,0,0];
  });
  const native=fixture && execFileSync(resolve(fixture),['group-voices',String(type),String(bg),mixed?'1':'0'],
    {input:commands.map(c=>c.join(' ')).join('\n')});
  let pos=0;
  const p=wasm && wasm._mp2k_tracks_create(0,frames,48000,1);
  const buf=wasm && wasm._malloc(16+84+11+2*frames);
  const out=buf+16,status=out+84,a=status+11,b=a+frames;
  const ram={H:[0,0,0,0,0],U:[0,0,0,0,0,0]};
  const sides=['A','B'].map(side=>{
    const data=Buffer.alloc(frames*commands.length);
    for (const [offset,value] of fifo[side]) data.fill(value,offset);
    return data;
  });
  try {
    if (wasm) {
      assert.ok(p && buf);
      for (const group of [0,1]) {
        let ok;
        if (mixed && !group) {
          wasm.HEAPU8.fill(127,buf,buf+5);
          ok=wasm._mp2k_tracks_group_pcm_program(p,group,0,buf,4,0,255,255,255,128);
        } else if (type===1) ok=wasm._mp2k_tracks_group_square1_program(p,group,0,2-group,0,0,0,8,1);
        else if (type===3) {
          wasm.HEAPU8.set(Uint8Array.from({length:16},(_,i)=>group?255-17*i:17*i),out);
          ok=wasm._mp2k_tracks_group_wave_program(p,group,0,group,out,0,0,8,1);
        } else ok=wasm._mp2k_tracks_group_psg_program(p,group,0,type,type===2?2-group:(group?7:15),0,0,8,1);
        assert.equal(ok,1);
        assert.equal(wasm._mp2k_tracks_player_set_group(p,bg^group,group),1);
        assert.equal(wasm._mp2k_tracks_player_select(p,bg^group,0,0),1);
      }
    }
    for (const [tick,[action,player,pr]] of commands.entries()) {
      const label=[type,bg,kind,priority,tick].join('/');
      for (const [at,event,...state] of states) if (at===tick) ram[event]=state;
      const pairs=writes.filter(w=>w[0]===tick).flatMap(w=>w.slice(1));
      const expected=Buffer.concat(sides.map(data=>data.subarray(tick*frames,(tick+1)*frames)));
      if (native) {
        assert.deepEqual([...native.subarray(pos,pos+11)],[...ram.U,...ram.H],label+' Native RAM'); pos+=11;
        const bytes=2*native[pos++];
        assert.deepEqual([...native.subarray(pos,pos+bytes)],pairs,label+' Native writes'); pos+=bytes;
        assert.deepEqual(native.subarray(pos,pos+2*frames),expected,label+' Native FIFO'); pos+=2*frames;
      }
      if (wasm) {
        if (action===1) wasm._mp2k_tracks_player_note_on(p,player,0,67,pr);
        if (action===2) wasm._mp2k_tracks_player_note_off(p,player,0,67);
        const n=wasm._mp2k_tracks_tick_all(p,out);
        assert.deepEqual([...wasm.HEAPU8.subarray(out,out+2*n)],pairs,label+' WASM writes');
        assert.equal(wasm._mp2k_tracks_pcm_render(p,frames,a,b),1);
        assert.equal(wasm._mp2k_tracks_player_pcm_status(p,0,status),1);
        assert.equal(wasm._mp2k_tracks_player_psg_status(p,type,status+6),1);
        assert.deepEqual([...wasm.HEAPU8.subarray(status,status+11)],[...ram.U,...ram.H],label+' WASM RAM');
        assert.deepEqual(Buffer.from(wasm.HEAPU8.subarray(a,b+frames)),expected,label+' WASM FIFO');
      }
    }
    if (native) assert.equal(pos,native.length);
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Voice Groups: 32 AKLE mixed PCM/PSG and PSG conflict captures matched');

const trackKeys=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/track-keys.json',import.meta.url)));
assert.equal(trackKeys.length,23);
for (const {mode,key,fifo} of trackKeys) {
  const pitched=!mode.startsWith('fixed'),bend=mode.endsWith('bend'),frames=224;
  const lfo=mode.includes('lfo'),fast=mode==='lfo8';
  const native=fixture && execFileSync(resolve(fixture),['track-key',pitched?'1':'0',String(key),mode]);
  const p=wasm && wasm._mp2k_tracks_create(0,frames,48000,4);
  const buf=wasm && wasm._malloc(13+2*frames),a=buf+13,b=a+frames;
  try {
    if (wasm) {
      assert.ok(buf && p);
      wasm.HEAPU8.set([-110,77,53,-91,118,7,-73,99],buf);
      wasm.HEAPU8.set([-96,64,-32,16,-96],buf+8);
      const ok=pitched ? wasm._mp2k_tracks_group_pitched_pcm_program(p,0,0,buf,7,2,13379*1024,60,255,255,255,128) :
        wasm._mp2k_tracks_pcm_program(p,0,buf,7,2,255,255,255,128);
      assert.equal(ok,1);
      assert.equal(wasm._mp2k_tracks_group_pcm_program(p,1,0,buf+8,4,0,255,255,255,128),1);
      assert.equal(wasm._mp2k_tracks_player_set_group(p,1,1),1);
      for (const slot of [0,1]) assert.equal(wasm._mp2k_tracks_player_select(p,slot,0,0),1);
    }
    if (native) assert.equal(native.length,24*frames*2);
    for (let tick=0;tick<24;tick++) {
      if (wasm) {
        if (lfo || mode==='fixedplain') {
          if (tick===0 && lfo) assert.equal(wasm._mp2k_tracks_player_pcm_lfo(p,0,0,fast?17:8,fast?32:8),1);
          if (mode==='lfolive' && [2,5,11,13].includes(tick))
            assert.equal(wasm._mp2k_tracks_player_pcm_lfo(p,0,0,tick===2?0:8,tick===11?0:8),1);
          if (tick===8) assert.equal(wasm._mp2k_tracks_player_note_on(p,0,0,64,8),1);
          if (tick===10) assert.equal(wasm._mp2k_tracks_player_pcm_bend(p,0,0,-17,2),1);
          if (tick===14) wasm._mp2k_tracks_player_note_off(p,0,0,64);
        }
        if (bend && tick>=2 && tick<=12 && tick%2===0) {
          const [value,range]=[[32,2],[32,12],[-17,12],[-17,0],[-17,2],[0,2]][tick/2-1];
          assert.equal(wasm._mp2k_tracks_player_pcm_bend(p,0,0,value,range),1);
        }
        if (mode.includes('gain')) {
          const gain=(volume,pan)=>assert.equal(wasm._mp2k_tracks_player_pcm_gain(p,0,0,mode==='gainfx'?0:volume,pan),1);
          const note=(slot,note,velocity)=>assert.equal(wasm._mp2k_tracks_player_pcm_note_on(p,slot,0,note,velocity,8),1);
          if (tick===0) { gain(97,13); assert.equal(wasm._mp2k_tracks_player_pcm_gain(p,1,0,90,25),1); note(0,key,33); }
          if (tick===2) note(0,64,110);
          if (tick===4) { gain(97,127); note(1,key,74); }
          if (tick===6) gain(0,127);
          if (tick===8) { gain(97,0); wasm._mp2k_tracks_player_note_off(p,1,0,key); }
          if (tick===10) wasm._mp2k_tracks_player_note_off(p,0,0,64);
          if (tick===11) gain(41,91);
          if (tick===16) wasm._mp2k_tracks_player_note_off(p,0,0,key);
          if (tick===17) gain(119,17);
        } else {
          if (tick===0 || tick===4) assert.equal(wasm._mp2k_tracks_player_note_on(p,Number(tick===4),0,key,8),1);
          if (tick===8 || tick===16) wasm._mp2k_tracks_player_note_off(p,Number(tick===8),0,key);
        }
        const first=lfo ? 73 : frames;
        assert.equal(wasm._mp2k_tracks_pcm_render(p,first,a,b),1);
        if (first<frames) assert.equal(wasm._mp2k_tracks_pcm_render(p,frames-first,a+first,b+first),1);
      }
      for (const [side,name] of ['A','B'].entries()) {
        function check(data) {
          assert.equal(createHash('sha256').update(data).digest('hex'),fifo[name][tick],[mode,key,tick,name].join('/'));
        }
        const offset=(2*tick+side)*frames;
        if (native) check(native.subarray(offset,offset+frames));
        if (wasm) check(wasm.HEAPU8.subarray(a+side*frames,a+(side+1)*frames));
      }
    }
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Track PCM pitch: fixed and pitched programs, six keys, live bends, vibrato and live gain, 247296 AKLE FIFO bytes matched');

const shots=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/track-shots.json',import.meta.url)));
assert.equal(shots.length,12);
for (const {kind,length,key,blocks} of shots) {
  const pitched=kind==='pitched';
  const commands=[], frames=224, stride=frames*2+4*6;
  const p=wasm && wasm._mp2k_tracks_create(0,frames,48000,4);
  const buf=wasm && wasm._malloc(length+6+stride);
  const hit=buf+5, out=hit+length+1;
  function check(data,tick) {
    const label=[kind,length,key,tick].join('/');
    for (const side of [0,1]) {
      assert.equal(createHash('sha256').update(data.subarray(side*frames,(side+1)*frames)).digest('hex'),blocks[tick].fifo[side],label);
    }
    assert.deepEqual(Array.from(data.subarray(2*frames)),blocks[tick].slots,label);
  }
  try {
    if (wasm) {
      assert.ok(p && buf);
      wasm.HEAPU8.fill(127,buf,hit);
      for (let i=0;i<=length;i++) wasm.HEAPU8[hit+i]=37*i+19;
      assert.equal(wasm._mp2k_tracks_pcm_program(p,0,buf,4,0,255,255,255,128),1);
      assert.equal(wasm._mp2k_tracks_player_set_group(p,1,1),1);
      const ok=pitched ? wasm._mp2k_tracks_group_pitched_pcm_program(p,1,0,hit,length,oneShot,13379*1024,60,255,255,255,128)
        : wasm._mp2k_tracks_group_pcm_program(p,1,0,hit,length,oneShot,255,255,255,128);
      assert.equal(ok,1);
    }
    assert.equal(blocks.length,12);
    for (let tick=0;tick<blocks.length;tick++) {
      if (tick<=4) {
        const player=Number(tick>0),note=tick?key:60;
        commands.push([1,player,note,8].join(' '));
        if (wasm) wasm._mp2k_tracks_player_note_on(p,player,0,note,8);
      }
      commands.push('0 0 0 0');
      if (wasm) {
        assert.equal(wasm._mp2k_tracks_pcm_render(p,frames,out,out+frames),1);
        for (let i=0;i<4;i++) assert.equal(wasm._mp2k_tracks_player_pcm_status(p,i,out+2*frames+i*6),1);
        check(wasm.HEAPU8.subarray(out,out+stride),tick);
      }
    }
    if (fixture) {
      const data=execFileSync(resolve(fixture),['track-shot',pitched?'1':'0',String(length)],{input:commands.join('\n')+'\n'});
      assert.equal(data.length,stride*blocks.length);
      blocks.forEach((_,tick)=>check(data.subarray(tick*stride,(tick+1)*stride),tick));
    }
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Track one-shots: 12 AKLE cases, 64512 FIFO bytes and 576 physical slot snapshots matched');

const attacks=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/psg-attacks.json',import.meta.url)));
assert.equal(attacks.length,16);
for (const {type,axis,constant,velocity,sustain,result} of attacks) {
  const label=[type,axis,constant,velocity,sustain].map(String);
  assert.equal(result.length,128);
  if (fixture) assert.deepEqual(execFileSync(resolve(fixture),['psg-attacks',...label]),Buffer.from(result.flat()),label.join('/'));
  if (!wasm) continue;
  const p=wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm._malloc(100);
  try {
    wasm.HEAPU8.set(Array.from({length:16},(_,i)=>17*i),buf);
    const ok=type===1 ? wasm._mp2k_tracks_square1_program(p,0,2,0,0,0,sustain,0) :
      type===3 ? wasm._mp2k_tracks_wave_program(p,0,1,buf,0,0,sustain,0) :
      wasm._mp2k_tracks_psg_program(p,0,type,type===4?15:2,0,0,sustain,0);
    assert.equal(ok,1);
    for (const [value,expected] of result.entries()) {
      assert.equal(wasm._mp2k_tracks_player_psg_note_on(p,0,0,67,velocity,8,axis==='pan'?constant:value,axis==='pan'?value:constant),1);
      const count=wasm._mp2k_tracks_tick_all(p,buf);
      let level=-1;
      for (let i=0;i<count;i++) if (wasm.HEAPU8[buf+2*i]===[0x63,0x69,0x73,0x79][type-1]) level=wasm.HEAPU8[buf+2*i+1];
      assert.deepEqual([wasm._mp2k_tracks_psg_route(p),level],expected,label.join('/')+' value '+value);
      wasm._mp2k_tracks_tick_all(p,buf);
    }
  } finally { wasm._mp2k_tracks_destroy(p); wasm._free(buf); }
}
console.log('PSG note-on gain: 2048 routing and level register pairs matched');

const liveGain=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/psg-live-gain.json',import.meta.url)));
assert.equal(new Set(liveGain.map(c=>[c.type,c.stage,c.axis].join('/'))).size,24);
for (const {type,stage,axis,events} of liveGain) {
  const args=[String(type),stage,axis];
  const native=fixture && execFileSync(resolve(fixture),['psg-live',...args]);
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm && wasm._malloc(84);
  let offset=0,route=0;
  const volume=[99,105,115,121][type-1],trigger=[101,109,117,125][type-1];
  try {
    if (wasm) {
      const a=stage==='attack'?3:0,d=stage==='decay'?3:0,s=d?4:8;
      wasm.HEAPU8.set(Array.from({length:16},(_,i)=>17*i),buf);
      const ok=type===1 ? wasm._mp2k_tracks_square1_program(p,0,2,0,a,d,s,4) :
        type===3 ? wasm._mp2k_tracks_wave_program(p,0,1,buf,a,d,s,4) :
        wasm._mp2k_tracks_psg_program(p,0,type,type===4?15:2,a,d,s,4);
      assert.equal(ok,1);
      assert.equal(wasm._mp2k_tracks_player_note_on(p,0,0,67,8),1);
    }
    for (let tick=0;tick<140;tick++) {
      const expected=[];
      for (const [time,addr,value] of events) if (time===tick) {
        if (addr===129) route=value;
        else expected.push(addr,value);
      }
      function check(actualRoute,raw) {
        const actual=[];
        for (let i=0;i<raw.length;i+=2) if (raw[i]===volume || (raw[i]===trigger && (raw[i+1]&128))) actual.push(raw[i],raw[i+1]);
        assert.deepEqual([actualRoute,...actual],[route,...expected],args.join('/')+' tick '+tick);
      }
      if (native) {
        const count=native[offset+1];
        check(native[offset],native.subarray(offset+2,offset+2+2*count));
        offset+=2+2*count;
      }
      if (wasm) {
        if (tick===5 || tick===11) assert.equal(wasm._mp2k_tracks_player_psg_gain(p,0,0,
          axis==='pan'?127:tick===5?32:80,axis==='pan'?(tick===5?0:127):64),1);
        if (tick===(stage==='release'?2:107)) wasm._mp2k_tracks_player_note_off(p,0,0,67);
        const count=wasm._mp2k_tracks_tick_all(p,buf);
        check(wasm._mp2k_tracks_psg_route(p),wasm.HEAPU8.subarray(buf,buf+2*count));
      }
    }
    if (native) assert.equal(offset,native.length);
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('PSG live gain: 24 AKLE cases, 140 updates each matched');

const psgBends=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/psg-bend.json',import.meta.url)));
const bendSequence=[0,32,-17,...Array.from({length:128},(_,i)=>i-64),0,32,32,32];
assert.equal(psgBends.length,36);
const vibratos=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/psg-lfo.json',import.meta.url)));
assert.equal(vibratos.length,24);
for (const {type,key=67,range,frames,speed,depth,gate} of [...psgBends,...vibratos]) {
  const controls=gate ? Array.from({length:64},(_,tick)=>{
    const edit=[0,27,35,43,51].includes(tick);
    return [tick===19?23:-65,2,edit?(tick===43?0:speed):-1,tick===27?0:depth,
      tick===0 || tick===12 ? 1 : tick===5 && gate==='gap' ? -1 : 0];
  }) : bendSequence.map((bend,tick)=>[bend,tick===133?12:tick===134?0:range]);
  const native=fixture && execFileSync(resolve(fixture),[gate?'psg-lfo':'psg-bend',String(type),String(key)],
    {input:controls.map(pair=>pair.join(' ')).join('\n')+'\n'});
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm && wasm._malloc(84);
  const low=[0x64,0x6c,0x74,0x7c][type-1];
  let offset=0;
  try {
    if (wasm) {
      wasm.HEAPU8.set(Array.from({length:16},(_,i)=>17*i),buf);
      const ok=type===1 ? wasm._mp2k_tracks_square1_program(p,0,2,0,0,0,8,0) :
        type===3 ? wasm._mp2k_tracks_wave_program(p,0,1,buf,0,0,8,0) :
        wasm._mp2k_tracks_psg_program(p,0,type,type===4?15:2,0,0,8,0);
      assert.equal(ok,1);
    }
    assert.equal(frames.length,controls.length);
    for (const [tick,[bend,width,rate,amount,note]] of controls.entries()) {
      function check(raw) {
        const pitch=[];
        for (let i=0;i<raw.length;i+=2) if (raw[i]===low || raw[i]===low+1) pitch.push(raw[i]-low,raw[i+1]);
        assert.equal(Buffer.from(pitch).toString('hex'),frames[tick],[type,key,range,gate,speed,tick].join('/'));
      }
      if (native) {
        const count=native[offset++];
        check(native.subarray(offset,offset+2*count));
        offset+=2*count;
      }
      if (wasm) {
        if (rate>=0) assert.equal(wasm._mp2k_tracks_player_psg_lfo(p,0,0,rate,amount),1);
        if (note<0) wasm._mp2k_tracks_player_note_off(p,0,0,key);
        if (bend>=-64) assert.equal(wasm._mp2k_tracks_player_psg_bend(p,0,0,bend,width),1);
        if (!tick || note>0) assert.equal(wasm._mp2k_tracks_player_note_on(p,0,0,key,8),1);
        const count=wasm._mp2k_tracks_tick_all(p,buf);
        check(wasm.HEAPU8.subarray(buf,buf+2*count));
      }
    }
    if (native) assert.equal(offset,native.length);
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('PSG track bend: 4860 AKLE updates matched, including repeated writes and trigger bits');
console.log('PSG vibrato: 1536 AKLE updates matched');

const waveDelay=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/wave-delay.json',import.meta.url)));
const squareNoiseDelay=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/square-noise-delay.json',import.meta.url)));
const delayCases=new Set();
for (const {type=3,timing,speed,delay,gate,frames} of [...waveDelay,...squareNoiseDelay]) {
  const label=[type,timing,speed,delay,gate].join('/');
  delayCases.add(label);
  assert.equal(frames.length,48);
  const native=fixture && execFileSync(resolve(fixture),['psg-delay',String(type),String(speed),gate]);
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm && wasm._malloc(84);
  const level=[0x63,0x69,0x73,0x79][type-1],low=[0x64,0x6c,0x74,0x7c][type-1];
  const first=type===4?67:60,second=type===4?72:64;
  let offset=0;
  try {
    if (wasm) {
      wasm.HEAPU8.set(Array.from({length:16},(_,i)=>17*i),buf);
      const ok=type===1 ? wasm._mp2k_tracks_square1_program(p,0,2,0,2,0,8,2) :
        type===3 ? wasm._mp2k_tracks_wave_program(p,0,1,buf,2,0,8,2) :
        wasm._mp2k_tracks_psg_program(p,0,type,type===4?15:2,2,0,8,2);
      assert.equal(ok,1);
      assert.equal(wasm._mp2k_tracks_player_psg_lfo(p,0,0,speed,type===4?32:8),1);
    }
    for (const [tick,expected] of frames.entries()) {
      function check(raw) {
        const writes=[];
        for (let i=0;i<raw.length;i+=2)
          if (raw[i]===level || raw[i]===low || raw[i]===low+1) writes.push(raw[i],raw[i+1]);
        assert.equal(Buffer.from(writes).toString('hex'),expected,label+' tick '+tick);
      }
      if (native) {
        const count=native[offset++];
        check(native.subarray(offset,offset+2*count));
        offset+=2*count;
      }
      if (wasm) {
        if (!tick || (tick===13 && gate==='overlap'))
          assert.equal(wasm._mp2k_tracks_player_note_on(p,0,0,tick?second:first,8),1);
        const count=wasm._mp2k_tracks_tick_all(p,buf);
        check(wasm.HEAPU8.subarray(buf,buf+2*count));
      }
    }
    if (native) assert.equal(offset,native.length);
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
assert.equal(delayCases.size,128);
console.log('PSG LFO delay: 6144 AKLE updates matched for mid-note and pre-note commands');

const tuningCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/transpose.json',import.meta.url)));
const edits=[[1,0,0],[1,16,0],[-2,-32,32],[0,0,0]];
assert.deepEqual(tuningCases.map(c=>c.kind),['low','drum','fixed','root','wave']);
for (const {kind,frames,pitch} of tuningCases) {
  const native=fixture && execFileSync(resolve(fixture),['transpose',kind],{input:edits.map(e=>e.join(' ')).join('\n')+'\n'});
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm && wasm._malloc(16+448+84);
  const out=buf+16,writes=out+448,wave=kind==='wave',drum=kind==='drum',key=wave?60:drum?62:59;
  let pos=0;
  try {
    if (wasm) {
      wasm.HEAPU8.set(wave?Array.from({length:16},(_,i)=>17*i):[-110,77,53,-91,118,7,-73,99],buf);
      const ok=wave?wasm._mp2k_tracks_wave_program(p,0,1,buf,0,0,8,0):
        kind==='fixed'?wasm._mp2k_tracks_pcm_program(p,0,buf,7,2,255,255,255,0):
        wasm._mp2k_tracks_group_pitched_pcm_program(p,0,0,buf,7,2,13379*1024,kind==='root'?48:60,255,255,255,drum?128:0);
      assert.equal(ok,1);
    }
    assert.equal(frames.length,40);
    for (let tick=0;tick<frames.length;tick++) {
      function check(fifo,raw) {
        for (const side of [0,1]) assert.equal(createHash('sha256').update(fifo.subarray(side*224,(side+1)*224)).digest('hex'),
          frames[tick][side],kind+' FIFO '+side+' tick '+tick);
        if (wave) {
          const observed=[];
          for (let i=0;i<raw.length;i+=2) if (raw[i]===0x74 || raw[i]===0x75) observed.push(raw[i],raw[i+1]);
          assert.deepEqual(observed,pitch[tick],kind+' tick '+tick);
        }
      }
      if (native) {
        const count=native[pos+448],end=pos+449+2*count;
        check(native.subarray(pos,pos+448),native.subarray(pos+449,end));
        pos=end;
      }
      if (wasm) {
        if (tick<32 && tick%8===0) {
          const [shift,tune,bend]=edits[tick/8];
          assert.equal(wasm._mp2k_tracks_player_transpose(p,0,0,shift,tune),1);
          assert.equal((wave?wasm._mp2k_tracks_player_psg_bend:wasm._mp2k_tracks_player_pcm_bend)(p,0,0,bend,2),1);
        }
        if (!tick) assert.equal(drum?wasm._mp2k_tracks_player_pcm_note_on_resolved(p,0,0,key,67,127,0):
          wasm._mp2k_tracks_note_on(p,0,key),1);
        if (tick===32) wasm._mp2k_tracks_note_off(p,0,key);
        const count=wasm._mp2k_tracks_tick_all(p,writes);
        assert.equal(wasm._mp2k_tracks_pcm_render(p,224,out,out+224),1);
        check(wasm.HEAPU8.subarray(out,writes),wasm.HEAPU8.subarray(writes,writes+count*2));
      }
    }
    if (native) assert.equal(pos,native.length);
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Track KEYSH/TUNE: five AKLE cases, 89600 FIFO bytes and ordered Wave pitch writes matched');

const splits=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/key-split.json',import.meta.url)));
const orders={'low-first':[59,60,72],'wave-first':[60,72,59],'high-first':[72,59,60],
  'low-reverse':[59,72,60],'wave-reverse':[60,59,72],'high-reverse':[72,60,59]};
assert.deepEqual(splits.map(c=>c.name),[...Object.keys(orders),'boundary-run','pcm-tail']);
for (const {name,frames,writes} of splits) {
  const tail=name==='pcm-tail', keys=[59,60,71,72];
  const events=Array.from({length:38},()=>[]);
  const on=(tick,key)=>events[tick].push(key+1),off=(tick,key)=>events[tick].push(-(key+1));
  if (tail) { on(0,59); on(0,60); off(8,59); off(24,60); }
  else if (name==='boundary-run') keys.forEach((key,i)=>{on(8*i,key);off(8*i+8,key);});
  else {
    for (const key of [59,60,72]) on(0,key);
    orders[name].forEach((key,i)=>off(8*i+8,key));
  }
  const native=fixture && execFileSync(resolve(fixture),['key-split',String(Number(tail))],
    {input:events.flatMap(row=>[...row,0]).join(' ')});
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm && wasm._malloc(160+448+84);
  const out=buf+160,regs=out+448;
  let pos=0;
  try {
    if (wasm) {
      const low=[-110,77,53,-91,118,7,-73,99];
      wasm.HEAPU8.set(low,buf); wasm.HEAPU8.set(low.map(x=>-x),buf+8);
      wasm.HEAPU8.set(Array.from({length:16},(_,i)=>17*i),buf+16);
      wasm.HEAPU8.set(Array.from({length:128},(_,i)=>i<60?1:i<72?2:3),buf+32);
      assert.equal(wasm._mp2k_tracks_group_pitched_pcm_program(p,0,1,buf,7,2,13379*1024,60,255,255,255,tail?128:0),1);
      assert.equal(wasm._mp2k_tracks_wave_program(p,2,1,buf+16,0,0,8,0),1);
      assert.equal(wasm._mp2k_tracks_group_pitched_pcm_program(p,0,3,buf+8,7,2,13379*1024,60,255,255,255,0),1);
      assert.equal(wasm._mp2k_tracks_group_key_split(p,0,0,buf+32),1);
      wasm.HEAPU8[buf+32]=0; // Self-reference must reject the replacement atomically.
      assert.equal(wasm._mp2k_tracks_group_key_split(p,0,0,buf+32),0);
      wasm.HEAPU8.fill(255,buf+32,buf+160);
      assert.equal(wasm._mp2k_tracks_group_key_split(p,1,0,buf+32),1);
      assert.equal(wasm._mp2k_tracks_player_set_group(p,1,1),1);
      assert.equal(wasm._mp2k_tracks_player_note_on(p,1,0,60,0),0);
      assert.equal(wasm._mp2k_tracks_select(p,0,0),1);
    }
    for (const [tick,row] of events.entries()) {
      function check(fifo,raw) {
        for (const side of [0,1]) assert.equal(createHash('sha256').update(fifo.subarray(side*224,(side+1)*224)).digest('hex'),
          frames[tick][side],name+' FIFO '+side+' tick '+tick);
        const observed=[];
        for (let i=0;i<raw.length;i+=2) if ([112,115,116,117].includes(raw[i])) observed.push(raw[i],raw[i+1]);
        assert.deepEqual(observed,writes[tick],name+' Wave tick '+tick);
      }
      if (native) {
        const end=pos+449+native[pos+448]*2;
        check(native.subarray(pos,pos+448),native.subarray(pos+449,end)); pos=end;
      }
      if (wasm) {
        for (const event of row) {
          if (event>0) assert.equal(wasm._mp2k_tracks_note_on(p,0,event-1),1);
          else wasm._mp2k_tracks_note_off(p,0,-event-1);
        }
        const count=wasm._mp2k_tracks_tick_all(p,regs);
        assert.equal(wasm._mp2k_tracks_pcm_render(p,224,out,out+224),1);
        check(wasm.HEAPU8.subarray(out,regs),wasm.HEAPU8.subarray(regs,regs+count*2));
      }
    }
    if (native) assert.equal(pos,native.length);
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Key split: eight AKLE cases, 136192 FIFO bytes and Wave registers matched');

const kits=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/drum-kit.json',import.meta.url)));
assert.deepEqual(kits.map(c=>c.name),['older','newer','neighbor','pan-default','pan-disabled','pan-stereo','pan-reverse']);
const kitTrackPanUpdates=new Map([[2,32],[6,96],[10,48],[14,80]]);
const noteEcho=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/note-echo.json',import.meta.url)));
assert.deepEqual(noteEcho.map(c=>c.settings),[[0,0,0,0],[0,0,80,4],[48,9,0,0],[48,9,80,4],[48,9,48,9]]);
// Identical score except for the order of the edit and the second attack at tick 4.
const echoScores=['before','after'].map(order=>{
  const edit=[4,15,0,80,4,0],attack=[4,1,0,62,127,0];
  const score=[[0,15,0,48,9,0],[0,1,0,60,127,0],...(order==='before'?[edit,attack]:[attack,edit]),
    [8,2,0,60,0,0],[12,2,0,62,0,0]];
  return {score,name:'sequenced echo '+order,blocks:noteEcho.find(c=>c.settings[0]===48 && c.settings[2]===(order==='before'?80:48)).blocks};
});
for (const {name,blocks,settings,score} of kits.concat(noteEcho.map(c=>({...c,name:'echo-'+c.settings.join('-')})),echoScores)) {
  const pans={'pan-default':[0,0],'pan-disabled':[32,96],'pan-stereo':[160,224],'pan-reverse':[224,160]}[name];
  const first=name==='older'?60:62;
  const events=(pans || settings)?[60,62,-60,-62]:name==='neighbor'?[63,-63]:[60,62,-first,first===60?-62:-60,63,-63];
  const commands=[], stride=448+4*6;
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4);
  const buf=wasm && wasm._malloc(400+stride),out=buf+400;
  function check(data,tick) {
    for (const side of [0,1]) assert.equal(createHash('sha256').update(data.subarray(224*side,224*(side+1))).digest('hex'),
      blocks[tick].fifo[side],name+' FIFO '+side+' tick '+tick);
    assert.deepEqual(Array.from(data.subarray(448)),blocks[tick].slots,name+' slots tick '+tick);
  }
  try {
    if (wasm) {
      const wave=[-110,77,53,-91,118,7,-73,99],map=buf+16,pitch=map+128;
      wasm.HEAPU8.set(wave,buf); wasm.HEAPU8.set(wave.map(x=>-x),buf+8);
      for (const child of [1,2]) assert.equal(wasm._mp2k_tracks_group_pitched_pcm_program(p,0,child,buf+8*(child-1),7,2,13379*1024,60,255,255,255,128),1);
      wasm.HEAPU8.fill(255,map,pitch); wasm.HEAPU8.fill(0,pitch,out);
      for (const key of [60,62,63]) {
        wasm.HEAPU8[map+key]=key===63?2:1; wasm.HEAPU8[pitch+key]=key===63?72:67;
      }
      assert.equal(wasm._mp2k_tracks_group_drum_kit(p,0,0,map,pitch),1);
      if (pans) {
        const pan=pitch+128;
        wasm.HEAPU8[pan+60]=pans[0]; wasm.HEAPU8[pan+62]=pans[1];
        assert.equal(wasm._mp2k_tracks_group_drum_kit_pcm_pan(p,0,0,map,pitch,pan),1);
        wasm.HEAPU8.fill(0,pan,out); // The SDK owns a copy.
      }
      wasm.HEAPU8[pitch+60]=128;
      assert.equal(wasm._mp2k_tracks_group_drum_kit(p,0,0,map,pitch),0);
      assert.equal(wasm._mp2k_tracks_select(p,0,0),1);
      assert.equal(wasm._mp2k_tracks_note_on(p,0,61),0);
    }
    if (score) {
      if (wasm) {
        score.forEach(([tick,...args],i)=>wasm.HEAPU8.set([tick,0,0,0,...args,0,0,0],out+i*12));
        const seq=wasm._mp2k_sequence_create(p,0,75,out,score.length);
        assert.ok(seq);
        try {
          for (let tick=0;tick<blocks.length;tick++) {
            wasm._mp2k_sequence_step(seq);
            assert.equal(wasm._mp2k_tracks_pcm_render(p,224,out,out+224),1);
            for (let i=0;i<4;i++) assert.equal(wasm._mp2k_tracks_player_pcm_status(p,i,out+448+i*6),1);
            check(wasm.HEAPU8.subarray(out,out+stride),tick);
          }
        } finally { wasm._mp2k_sequence_destroy(seq); }
      }
      if (fixture) {
        const input=[score.length,...score.map(e=>e.join(' '))].join('\n');
        const data=execFileSync(resolve(fixture),['sequence-echo'],{input});
        assert.equal(data.length,stride*blocks.length);
        blocks.forEach((_,tick)=>check(data.subarray(stride*tick,stride*(tick+1)),tick));
      }
      continue;
    }
    assert.equal(blocks.length,32);
    for (let tick=0;tick<blocks.length;tick++) {
      if (settings && (tick===0 || tick===1)) {
        const level=settings[tick*2],updates=settings[tick*2+1];
        commands.push([4,0,level,updates]);
        if (wasm) {
          assert.equal(wasm._mp2k_tracks_player_pcm_pseudo_echo(p,0,0,level,updates),1);
          assert.equal(wasm._mp2k_tracks_player_pcm_pseudo_echo(p,0,0,256,1),0);
          assert.equal(wasm._mp2k_tracks_player_pcm_pseudo_echo(p,1,0,255,255),1);
          assert.equal(wasm._mp2k_tracks_player_pcm_pseudo_echo(p,0,1,255,255),1);
        }
      }
      const event=tick%4===0 && events[tick/4];
      if (event) {
        commands.push([event>0?1:2,0,Math.abs(event),0]);
        if (wasm && event>0) assert.equal(wasm._mp2k_tracks_note_on(p,0,event),1);
        if (wasm && event<0) wasm._mp2k_tracks_note_off(p,0,-event);
      }
      if (pans && kitTrackPanUpdates.has(tick)) {
        const trackPan=kitTrackPanUpdates.get(tick);
        commands.push([3,0,trackPan,0]);
        if (wasm) assert.equal(wasm._mp2k_tracks_player_pcm_gain(p,0,0,127,trackPan),1);
      }
      commands.push([0,0,0,0]);
      if (wasm) {
        assert.equal(wasm._mp2k_tracks_pcm_render(p,224,out,out+224),1);
        for (let i=0;i<4;i++) assert.equal(wasm._mp2k_tracks_player_pcm_status(p,i,out+448+i*6),1);
        check(wasm.HEAPU8.subarray(out,out+stride),tick);
      }
    }
    if (fixture) {
      const data=execFileSync(resolve(fixture),['drum-kit',...(pans || []).map(String)],{input:commands.map(row=>row.join(' ')).join('\n')});
      assert.equal(data.length,stride*blocks.length);
      blocks.forEach((_,tick)=>check(data.subarray(stride*tick,stride*(tick+1)),tick));
    }
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Drum kit: seven AKLE cases, 100352 FIFO bytes and 896 PCM slot snapshots matched');

console.log('Per-note PCM pseudo echo: five AKLE cases and two same-tick sequencer orderings matched');

const psgKits=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/psg-kit.json',import.meta.url)));
assert.equal(new Set(psgKits.map(c=>[c.type,c.variant].join('/'))).size,16);
for (const {type,variant,frames} of psgKits) {
  const pans={neutral:[0,0],stereo:[160,224],reverse:[224,160],hold:[160,224]}[variant];
  const native=fixture && execFileSync(resolve(fixture),['psg-kit',type,...pans,Number(variant==='hold')].map(String));
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm && wasm._malloc(400+84);
  const map=buf+16,pitch=map+128,pan=pitch+128,out=pan+128;
  const low=[100,108,116,124][type-1],level=[99,105,115,121][type-1];
  let offset=0;
  try {
    if (wasm) {
      wasm.HEAPU8.set(Array.from({length:16},(_,i)=>i*17),buf);
      const ok=type===1?wasm._mp2k_tracks_square1_program(p,1,2,0,0,0,8,2):
        type===3?wasm._mp2k_tracks_wave_program(p,1,1,buf,0,0,8,2):
        wasm._mp2k_tracks_psg_program(p,1,type,type===4?15:2,0,0,8,2);
      assert.equal(ok,1);
      wasm.HEAPU8.fill(255,map,pitch); wasm.HEAPU8.fill(0,pitch,out);
      for (const [i,key] of [60,62].entries()) {
        wasm.HEAPU8[map+key]=1; wasm.HEAPU8[pitch+key]=i?67:60; wasm.HEAPU8[pan+key]=pans[i];
      }
      assert.equal(wasm._mp2k_tracks_group_drum_kit_pan(p,0,0,map,pitch,pan),1);
      assert.equal(wasm._mp2k_tracks_select(p,0,0),1);
    }
    assert.equal(frames.length,32);
    for (const [tick,expected] of frames.entries()) {
      function check(route,raw) {
        const writes=[];
        for (let i=0;i<raw.length;i+=2) if ([low,low+1,level].includes(raw[i])) writes.push(raw[i],raw[i+1]);
        assert.deepEqual({route,writes},expected,[type,variant,tick].join('/'));
      }
      if (native) {
        const end=offset+2+native[offset+1]*2;
        check(native[offset],native.subarray(offset+2,end)); offset=end;
      }
      if (wasm) {
        if (tick===0 || tick===4) assert.equal(wasm._mp2k_tracks_note_on(p,0,tick?62:60),1);
        if (tick===6 || tick===10) assert.equal(wasm._mp2k_tracks_player_psg_gain(p,0,0,127,tick===6?48:64),1);
        if (tick===8 && variant!=='hold') wasm._mp2k_tracks_note_off(p,0,60);
        if (tick===12) wasm._mp2k_tracks_note_off(p,0,62);
        const n=wasm._mp2k_tracks_tick_all(p,out);
        check(wasm._mp2k_tracks_psg_route(p),wasm.HEAPU8.subarray(out,out+2*n));
      }
    }
    if (native) assert.equal(offset,native.length);
  } finally { if (wasm) { wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('PSG drum kits: 512 AKLE updates matched for pitch, trigger, level and routing');

const sharedReverb=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/shared-reverb.json',import.meta.url)));
assert.deepEqual(sharedReverb.map(c=>c.mode),['dry','wet','live','late']);
const masters=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/track-master.json',import.meta.url)));
assert.deepEqual(masters.map(c=>c.mode),['control-dry','control-wet','live-dry','live-wet']);
if (wasm) {
  const event=wasm._malloc(12);
  try {
    for (const [kind,frames,value,accepted] of [[16,224,128,false],[16,1,1,false],[16,1,0,true],
      [17,224,16,false],[17,224,15,true],[17,1,0,true]]) {
      const player=wasm._mp2k_tracks_create(0,frames,48000,1);
      assert.ok(player);
      wasm.HEAPU8.set([0,0,0,0,kind,255,value,0,0,0,0,0],event);
      const sequence=wasm._mp2k_sequence_create(player,0,75,event,1);
      assert.equal(Boolean(sequence),accepted);
      wasm._mp2k_sequence_destroy(sequence);
      wasm._mp2k_tracks_destroy(player);
    }
  } finally { wasm._free(event); }
}
const sequencedMix=[...sharedReverb,...masters].map(c=>({...c,sequenced:true}));
for (const {mode,blocks,sequenced} of [...sharedReverb,...masters,...sequencedMix]) {
  const masterCase=mode.includes('-');
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm && wasm._malloc(458);
  const out=buf+10, commands=[],sizes=[];
  const fifo=[Buffer.alloc(64*224),Buffer.alloc(64*224)];
  let pos=0;
  const handles=[];
  function command(action,value) {
    commands.push(action+' '+value);
    if (action===0) {
      sizes.push(value);
      if (wasm) {
        assert.equal(wasm._mp2k_tracks_pcm_render(p,value,out,out+224),1);
        for (const side of [0,1]) fifo[side].set(wasm.HEAPU8.subarray(out+side*224,out+side*224+value),pos);
      }
      pos+=value;
    } else if (wasm) {
      if (action===6) for (const h of handles) wasm._mp2k_sequence_step(h);
      if (action===1) assert.equal(wasm._mp2k_tracks_player_note_on(p,value,0,value?72:48,8),1);
      if (action===2) wasm._mp2k_tracks_player_note_off(p,value,0,value?72:48);
      if (action===4) assert.equal(wasm._mp2k_tracks_set_pcm_master(p,value),1);
      if (action===5) assert.equal(wasm._mp2k_tracks_player_pcm_gain(p,0,0,100,value),1);
      if (action===3) assert.equal(wasm._mp2k_tracks_set_reverb(p,value),1);
    }
  }
  function check() {
    assert.equal(blocks.length,64);
    for (const [tick,expected] of blocks.entries()) for (const side of [0,1])
      assert.equal(createHash('sha256').update(fifo[side].subarray(tick*224,(tick+1)*224)).digest('hex'),
        expected[side],[mode,tick,side].join('/'));
  }
  try {
    if (wasm) {
      wasm.HEAPU8.fill(127,buf,buf+5); wasm.HEAPU8.fill(160,buf+5,out);
      for (const i of [0,1]) {
        assert.equal(wasm._mp2k_tracks_group_pcm_program(p,i,0,buf+i*5,4,0,255,255,255,masterCase && i?128:0),1);
        assert.equal(wasm._mp2k_tracks_player_set_group(p,i,i),1);
        assert.equal(wasm._mp2k_tracks_player_pcm_gain(p,i,0,i?90:100,i?109:20),1);
      }
    }
    if (sequenced) {
      const bass=[[0,1,0,48,127,8]];
      const effect=[[4,1,0,72,127,8],[8,2,0,72,0,0]];
      if (masterCase) {
        if (mode.startsWith('live')) {
          bass.push([2,17,0,0,0,0]);
          effect.push([9,17,0,7,0,0],[18,17,0,15,0,0]);
        }
        bass.push([5,6,0,80,0,0]);
      }
      bass.push([masterCase?12:10,2,0,48,0,0]);
      if (mode==='wet' || mode==='live' || mode.endsWith('-wet')) bass.unshift([0,16,0,64,0,0]);
      if (mode==='live' || mode==='late') {
        effect.push([13,16,0,0,0,0],[19,16,0,32,0,0]);
        bass.push([14,16,0,127,0,0]);
      }
      for (const [slot,score] of [bass,effect].entries()) {
        commands.push(String(score.length),...score.map(e=>e.join(' ')));
        if (wasm) {
          const ptr=buf+16;
          score.forEach(([tick,...args],i)=>wasm.HEAPU8.set([tick,0,0,0,...args,0,0,0],ptr+12*i));
          handles[slot]=wasm._mp2k_sequence_create(p,slot,75,ptr,score.length);
          assert.ok(handles[slot]);
        }
      }
    } else if (mode==='wet' || mode==='live' || mode.endsWith('-wet')) command(3,64);
    // The probe edits during updates 12, 13 and 18; AKLE mixes the next block at the new depth.
    if (wasm) assert.equal(wasm._mp2k_tracks_set_reverb(p,128),0);
    const changes=new Map([[13,0],[14,127],[19,32]]);
    for (let tick=0;tick<64;tick++) {
      if (sequenced) {
        command(6,0);
        command(0,73); command(0,151);
        continue;
      }
      if (masterCase) {
        if (mode.startsWith('live')) {
          if (tick===2) command(4,0);
          if (tick===9) command(4,7);
          if (tick===18) command(4,15);
        }
        if (wasm && tick===3) assert.equal(wasm._mp2k_tracks_set_pcm_master(p,16),0);
        if (tick===5) command(5,80);
      }
      if (tick===0 || tick===4) command(1,Number(tick===4));
      if (tick===8 || tick===(masterCase?12:10)) command(2,Number(tick===8));
      if (changes.has(tick) && (mode==='live' || mode==='late')) {
        command(3,changes.get(tick));
      }
      command(0,73); command(0,151);
    }
    if (wasm) check();
    if (fixture) {
      const fixtureMode=masterCase?(sequenced?'sequence-master':'track-master'):(sequenced?'sequence-reverb':'shared-reverb');
      const bytes=execFileSync(resolve(fixture),[fixtureMode],{input:commands.join('\n')});
      let offset=0,sample=0;
      for (const n of sizes) {
        for (const side of [0,1]) { fifo[side].set(bytes.subarray(offset,offset+n),sample); offset+=n; }
        sample+=n;
      }
      assert.equal(offset,bytes.length);
      check();
    }
  } finally { if (wasm) { for (const h of handles) wasm._mp2k_sequence_destroy(h); wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Shared reverb: direct and sequenced control each matched 114688 AKLE FIFO bytes');
console.log('PCM master: direct and sequenced control each matched 114688 AKLE FIFO bytes');

const duets=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/tempo-duet.json',import.meta.url)));
assert.deepEqual(duets.map(d=>d.bpm),[150,90,240]);
const independent=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/player-clocks.json',import.meta.url)));
const silentBlock=createHash('sha256').update(Buffer.alloc(224)).digest('hex');
for (const players of [1,2,3]) {
  const bass=Boolean(players&1), fx=Boolean(players&2);
  duets.push({name:['','bg','fx','both'][players],bpm:90,players,
    registers:independent.registers.map(r=>fx?r:[]),
    fifo:independent.fifo.map(pair=>bass?pair:[silentBlock,silentBlock]),
    observed:[...(bass?[0,independent.bassRelease,4,11]:[]),
      ...(fx?independent.registers.flatMap((r,i)=>r.length?[i]:[]):[])]});
}
const voiceCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/voice-order.json',import.meta.url)));
assert.deepEqual(voiceCases.map(c=>c.order),['before','after']);
for (const c of voiceCases) {
  const voice=[4,4,0,1,0],note=[4,1,0,72,127];
  const notes=[[0,1,0,48,100],...(c.order==='before'?[voice,note]:[note,voice]),
    [8,2,0,48,0],[10,1,0,67,127],[12,2,0,72,0],[16,2,0,67,0]];
  duets.push({...c,name:'VOICE '+c.order,notes,observed:notes.map(n=>n[0]),bpm:150});
}
const mixCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/sequence-mix.json',import.meta.url)));
assert.deepEqual(mixCases.map(c=>c.mix),['control','pan','volume','both']);
for (const c of mixCases) {
  const notes=[[0,6,0,0,0],[0,1,0,48,100],[4,4,0,1,0],[4,1,0,72,127]];
  if (['pan','both'].includes(c.mix)) notes.push([6,6,0,127,0]);
  notes.push([8,2,0,48,0]);
  if (['volume','both'].includes(c.mix)) notes.push([10,5,0,32,0]);
  notes.push([16,2,0,72,0]);
  duets.push({...c,name:'track mix '+c.mix,notes,observed:notes.map(n=>n[0]),bpm:150});
}
const bendCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/sequence-bend.json',import.meta.url)));
assert.equal(bendCases.length,6);
for (const c of bendCases) {
  const notes=c.change==='implicit'?[]:[[0,8,0,2,0]];
  notes.push([0,1,0,48,100],[4,4,0,1,0],[4,1,0,72,127]);
  if (c.change!=='control') notes.push([6,7,0,96,0],[10,8,0,12,0],[14,7,0,64,0]);
  notes.push([18,2,0,48,0],[18,2,0,72,0]);
  duets.push({...c,name:'bend '+c.source+' '+c.change,notes,observed:notes.map(n=>n[0]),bpm:150});
}
const lfoCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/sequence-lfo.json',import.meta.url)));
assert.deepEqual(lfoCases.map(c=>[c.group,c.delay]),[['solo',0],['solo',4],['duet',0],['duet',4]]);
for (const c of lfoCases) {
  const notes=[[0,9,0,8,0],[0,11,0,c.delay,0],[0,10,0,8,0],[0,1,0,48,100]];
  if (c.group==='duet') notes.push([6,4,0,1,0],[6,1,0,72,127]);
  notes.push([12,9,0,17,0],[16,10,0,0,0],[22,2,0,48,0]);
  if (c.group==='duet') notes.push([22,2,0,72,0]);
  duets.push({...c,name:'vibrato '+c.group+' delay '+c.delay,source:'pitched',notes,
    fixtureArgs:['sequence-lfo',c.group,String(c.delay)],observed:notes.map(n=>n[0]),bpm:150});
}
const transposeCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/sequence-transpose.json',import.meta.url)));
assert.deepEqual(transposeCases.map(c=>[c.source,c.direction]),
  ['pitched','fixed'].flatMap(source=>['control','up','down'].map(direction=>[source,direction])));
for (const c of transposeCases) {
  const notes=[[0,1,0,48,100],[4,4,0,1,0],[4,1,0,72,127]];
  if (c.direction!=='control') {
    const up=c.direction==='up';
    notes.push([6,12,0,up?12:244,0],[10,13,0,up?32:96,0]);
  }
  notes.push([14,2,0,48,0],[20,2,0,72,0]);
  duets.push({...c,name:'transpose '+c.source+' '+c.direction,notes,
    fixtureArgs:['sequence-transpose',c.source,c.direction],observed:notes.map(n=>n[0]),bpm:150});
}
for (const {name,bpm,observed,browser,registers,fifo,players=0,notes,order,mix,routes,source,change,fixtureArgs} of duets) {
  const tempo=bpm/2;
  if (browser) assert.deepEqual(browser,observed);
  const schedule=browser?[...observed,4]:observed; // Six note events and the tempo event at tick 4.
  const native=fixture && execFileSync(resolve(fixture),fixtureArgs ?? (change?['sequence-bend',source,change]:mix?['sequence-mix',mix]:order?['voice-order',order]:players?['player-clocks',String(players)]:['tempo-duet',String(tempo)]));
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,4),buf=wasm && wasm._malloc(1024);
  const events=buf+260,regs=events+12*(notes?.length ?? 7),out=regs+84;
  let seq=0,effect=0,pos=0;
  try {
    if (wasm) {
      wasm.HEAPU8.set(Array.from({length:257},(_,i)=>i===256?0:i-128),buf);
      if (source==='pitched')
        assert.equal(wasm._mp2k_tracks_group_pitched_pcm_program(p,0,0,buf,256,0,13379*1024,60,255,255,255,128),1);
      else assert.equal(wasm._mp2k_tracks_pcm_program(p,0,buf,256,0,255,255,255,128),1);
      const slot=players?1:0, program=players?0:1;
      assert.equal(wasm._mp2k_tracks_group_psg_program(p,slot,program,2,2,0,0,8,0),1);
      assert.equal(wasm._mp2k_tracks_player_set_group(p,slot,slot),1);
      assert.equal(wasm._mp2k_tracks_player_select(p,slot,1,program),1);
      if (!notes) {
        assert.equal(wasm._mp2k_tracks_player_pcm_gain(p,0,0,127,40),1);
        assert.equal(wasm._mp2k_tracks_player_psg_gain(p,slot,1,127,127),1);
      }
      const score=[[0,1,0,48,100],[4,3,0,tempo,0],[6,1,1,72,127],[10,2,1,72,0],
        [12,2,0,48,0],[14,1,1,67,127],[17,2,1,67,0]];
      function sequence(slot,notes) {
        notes.forEach(([tick,...data],i)=>wasm.HEAPU8.set([tick,0,0,0,...data,0,0,0,0],events+i*12));
        const handle=wasm._mp2k_sequence_create(p,slot,75,events,notes.length);
        assert.ok(handle);
        return handle;
      }
      if (!players) seq=sequence(0,notes ?? score);
      if (players&1) seq=sequence(0,[score[0],score[1],[8,3,0,75,0],score[4]]);
      if (players&2) effect=sequence(1,[score[2],score[3],score[5],score[6]]);
      wasm.HEAPU8.fill(0,events,regs);
    }
    for (let f=0;f<40;f++) {
      const check=(count,route,raw,pcm)=>{
        if (routes) assert.equal(route&0x22,routes[f],name+' routing '+f);
        assert.equal(count,schedule.filter(n=>n===f).length,name+' events '+f);
        assert.deepEqual(Array.from(raw),registers[f],name+' Square 2 '+f);
        for (const side of [0,1]) assert.equal(createHash('sha256').update(pcm.subarray(side*224,(side+1)*224)).digest('hex'),
          fifo[f][side],name+' FIFO '+side+' update '+f);
      };
      if (native) {
        const start=pos+3,end=start+2*native[pos+2];
        check(native[pos],native[pos+1],native.subarray(start,end),native.subarray(end,end+448)); pos=end+448;
      }
      if (wasm) {
        const count=wasm._mp2k_sequence_step(seq)+wasm._mp2k_sequence_step(effect),n=wasm._mp2k_tracks_tick_all(p,regs);
        assert.equal(wasm._mp2k_tracks_pcm_render(p,224,out,out+224),1);
        check(count,wasm._mp2k_tracks_psg_route(p),wasm.HEAPU8.subarray(regs,regs+2*n),wasm.HEAPU8.subarray(out,out+448));
      }
    }
    if (native) assert.equal(pos,native.length);
  } finally { if (wasm) { wasm._mp2k_sequence_destroy(seq); wasm._mp2k_sequence_destroy(effect); wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Sequencer tempo: three AKLE duets, note timing, Square 2 writes and 53760 FIFO bytes matched');
console.log('Player clocks: bass alone, Square 2 alone and both matched AKLE across 40 updates each');
console.log('Sequenced VOICE before/after note-on: Square 2 writes and 35840 FIFO bytes matched AKLE');
console.log('Sequenced VOL/PAN: four AKLE controls, PSG routing and writes, 71680 FIFO bytes matched');
console.log('Sequenced BEND/BENDR: six AKLE cases, Square 2 registers and 107520 FIFO bytes matched');
console.log('Sequenced LFOS/MOD/LFODL: four AKLE captures, Square 2 writes and 71680 FIFO bytes matched');
console.log('Sequenced KEYSH/TUNE: six AKLE captures, Square 2 writes and 107520 FIFO bytes matched');

const priorityCases=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/sequence-priority.json',import.meta.url)));
assert.deepEqual(priorityCases.map(c=>c.mode),['control','before','after','ram-before','ram-after','ram-tie','ram-high']);
for (const {mode,states,fifo} of priorityCases) {
  const bg=[[2,1,0,48,127,4],[10,1,0,55,127,4],[18,2,0,55,0,0],[28,1,0,61,127,4],[30,2,0,61,0,0]];
  const fx=[[6,1,0,72,127,8],[14,2,0,72,0,0]];
  // Only the RAM interventions have an observed track-priority change.
  if (mode.startsWith('ram-')) bg.splice(mode==='ram-after'?1:0,0,[2,14,0,mode==='ram-high'?254:mode==='ram-tie'?4:8,0,0]);
  const input=[bg,fx].map(score=>[score.length,...score.map(e=>e.join(' '))].join('\n')).join('\n');
  const native=fixture && execFileSync(resolve(fixture),['sequence-priority'],{input});
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,1), buf=wasm && wasm._malloc(1024), seq=[];
  try {
    if (wasm) for (const [group,score] of [bg,fx].entries()) {
      const wave=buf+5*group, events=buf+16, slot=1-group;
      wasm.HEAPU8.fill(group?160:127,wave,wave+5);
      assert.equal(wasm._mp2k_tracks_group_pcm_program(p,group,0,wave,4,0,255,255,255,group?64:128),1);
      assert.equal(wasm._mp2k_tracks_player_set_group(p,slot,group),1);
      assert.equal(wasm._mp2k_tracks_player_select(p,slot,0,0),1);
      score.forEach(([tick,...args],i)=>wasm.HEAPU8.set([tick,0,0,0,...args,0,0,0],events+i*12));
      seq[slot]=wasm._mp2k_sequence_create(p,slot,75,events,score.length);
      assert.ok(seq[slot]);
    }
    if (native) assert.equal(native.length,40*454);
    for (let f=0;f<40;f++) {
      function check(bytes) {
        assert.deepEqual(Array.from(bytes.subarray(0,6)),states[f],mode+' slot at '+f);
        for (const side of [0,1]) assert.equal(createHash('sha256').update(bytes.subarray(6+224*side,230+224*side)).digest('hex'),
          fifo[f][side],mode+' FIFO '+side+' at '+f);
      }
      if (native) check(native.subarray(454*f,454*(f+1)));
      if (wasm) {
        wasm._mp2k_sequence_step(seq[0]); wasm._mp2k_sequence_step(seq[1]);
        wasm._mp2k_tracks_tick_all(p,buf+128);
        assert.equal(wasm._mp2k_tracks_pcm_render(p,224,buf+262,buf+486),1);
        assert.equal(wasm._mp2k_tracks_player_pcm_status(p,0,buf+256),1);
        check(wasm.HEAPU8.subarray(buf+256,buf+710));
      }
    }
  } finally { if (wasm) { for (const handle of seq) wasm._mp2k_sequence_destroy(handle); wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Sequence priority: seven AKLE captures, single-slot ownership and 125440 FIFO bytes matched');

const squarePriority=JSON.parse(await readFile(new URL('../reference/mp2k_pcm/square2-priority.json',import.meta.url)));
assert.deepEqual(squarePriority.map(c=>[c.bg,c.mode]),[0,1].flatMap(bg=>['control','before','after','tie'].map(mode=>[bg,mode])));
for (const {bg,mode,frames} of squarePriority) {
  const bass=[[0,6,0,0,0,0],[2,1,0,67,127,4],[10,2,0,67,0,0],[26,1,0,75,127,4],[30,2,0,75,0,0]];
  if (mode!=='control') bass.splice(mode==='after'?2:1,0,[2,14,0,mode==='tie'?4:8,0,0]);
  const effect=[[0,6,0,127,0,0],[6,1,0,67,127,8],[14,2,0,67,0,0]];
  const scores=[bass,effect],input=scores.map(s=>[s.length,...s.map(e=>e.join(' '))].join('\n')).join('\n');
  const native=fixture && execFileSync(resolve(fixture),['square2-priority',String(bg)],{input});
  const p=wasm && wasm._mp2k_tracks_create(0,224,48000,1), buf=wasm && wasm._malloc(256),seq=[];
  let pos=0;
  try {
    if (wasm) for (const [group,score] of scores.entries()) {
      const slot=bg^group;
      assert.equal(wasm._mp2k_tracks_group_psg_program(p,group,0,2,2,0,0,8,1),1);
      assert.equal(wasm._mp2k_tracks_player_set_group(p,slot,group),1);
      assert.equal(wasm._mp2k_tracks_player_select(p,slot,0,0),1);
      score.forEach(([tick,...args],i)=>wasm.HEAPU8.set([tick,0,0,0,...args,0,0,0],buf+i*12));
      seq[slot]=wasm._mp2k_sequence_create(p,slot,75,buf,score.length);
      assert.ok(seq[slot]);
    }
    assert.equal(frames.length,40);
    for (const [tick,{state,route,writes}] of frames.entries()) {
      const expected=[...state,route,writes.length/2,...writes],label=[bg,mode,tick].join('/');
      if (native) {
        const end=pos+7+2*native[pos+6];
        assert.deepEqual([...native.subarray(pos,end)],expected,'native '+label);
        pos=end;
      }
      if (wasm) {
        wasm._mp2k_sequence_step(seq[0]); wasm._mp2k_sequence_step(seq[1]);
        const n=wasm._mp2k_tracks_tick_all(p,buf);
        assert.equal(wasm._mp2k_tracks_player_psg_status(p,2,buf+128),1);
        assert.deepEqual([...wasm.HEAPU8.subarray(buf+128,buf+133),wasm._mp2k_tracks_psg_route(p)&0x22,n,
          ...wasm.HEAPU8.subarray(buf,buf+2*n)],expected,'wasm '+label);
      }
    }
    if (native) assert.equal(pos,native.length);
  } finally { if (wasm) { for (const handle of seq) wasm._mp2k_sequence_destroy(handle); wasm._free(buf); wasm._mp2k_tracks_destroy(p); } }
}
console.log('Sequenced Square 2 priority: eight AKLE captures, ownership, routing and ordered writes matched');

if (wasm) {
  const w=wasm, p=w._mp2k_tracks_create(0,224,48000,2), buf=w._malloc(32);
  const data=new DataView(w.HEAPU8.buffer,buf,32);
  // Intro at zero; first loop event at 1/4 update, every 2 + 1/2 updates.
  for (let i=0;i<2;i++) {
    data.setUint32(12*i,i,true);
    w.HEAPU8.set([17,0,15,0,0,0,0,0],buf+12*i+4);
  }
  data.setBigUint64(24,1n,true);
  const seq=w._mp2k_sequence_create(p,0,75,buf,2);
  try {
    assert.ok(seq);
    assert.equal(w._mp2k_sequence_set_loop(seq,1,0,0n,4n,buf+24,1),0);
    assert.equal(w._mp2k_sequence_set_loop(seq,1,2,2n,4n,buf+24,1),1);
    for (let pass=0;pass<2;pass++) {
      const due=[];
      for(let i=0;i<12;i++) if(w._mp2k_sequence_step(seq)) due.push(i);
      assert.deepEqual(due,[0,1,3,6,8,11]);
      w._mp2k_sequence_restart(seq);
    }
  } finally {w._mp2k_sequence_destroy(seq);w._free(buf);w._mp2k_tracks_destroy(p);}
}
