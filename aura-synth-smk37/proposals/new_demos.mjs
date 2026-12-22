// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão
// The audio demos of the site's sounds page: each of the 28 factory presets plays a short original line on the real firmware
// (the SMK-37 emulator's felucca.wasm); ffmpeg levels the take (one linear gain, no compressor) and writes NNN.mp3.
//   node tools/site_demos.mjs <felucca.wasm> <out dir>      (needs ffmpeg)
import fs from "fs"; import { spawnSync } from "child_process";
const [, , WASM, OUT] = process.argv, FS = 44100;
const n = (beat, dur, semi, vel = 100) => ({ beat, dur, semi, vel });
const seq = (step, dur, list) => list.map((s, i) => s === null ? null : n(i * step, dur, s, i % 4 ? 96 : 112)).filter(Boolean);
// original lines, in semitones from the root (a minor key); bpm, the root's sounding MIDI note, the notes
const LINES = {
  sustain: { bpm: 72, notes: [n(0, 3.8, 0), n(4, 1.9, -4), n(6, 1.9, 3), n(8, 1.4, -2), n(9.5, .45, -4)] , tail: 1.6 },
  glide: { bpm: 76, notes: [n(0, 2.1, 0), n(2, 1.1, 7), n(3, 1.05, 5), n(4, 2.1, 3), n(6, 1.1, -2), n(7, 1, 0), n(8, 2.4, 0)], tail: 1.4 },
  pop: { bpm: 100, notes: [n(0, .7, 0), n(.75, .2, 0), n(1.5, .4, 3), n(2, .7, 5), n(3, .4, 3), n(3.5, .4, -2), n(4, .7, -4), n(4.75, .2, -4), n(5.5, .4, 0), n(6, .7, -2), n(7, .3, -2), n(7.5, .3, -1), n(8, .7, 0), n(8.75, .2, 0), n(9.5, .4, 7), n(10, .4, 5), n(10.5, .4, 3), n(11, .4, -2), n(11.5, 1.6, 0)] },
  funk: { bpm: 104, notes: [n(0, .4, 0, 115), n(.75, .15, 0, 90), n(1, .15, 12, 110), n(1.5, .2, 10), n(1.75, .15, 7), n(2.25, .2, 5), n(2.5, .2, 6), n(2.75, .2, 7), n(3.5, .2, 3), n(3.75, .15, -2), n(4, .4, 0, 115), n(4.75, .15, 0, 90), n(5, .15, 12, 110), n(5.75, .2, 10), n(6, .3, 5), n(6.5, .2, 3), n(6.75, .15, 5), n(7, .2, 3), n(7.5, .3, -2), n(8, .4, 0, 115), n(8.75, .15, 0), n(9, .15, 12), n(9.5, .2, 10), n(9.75, .15, 7), n(10.25, .2, 5), n(10.5, .2, 3), n(11, .3, -2), n(11.5, .3, -1), n(12, 1.6, 0)] },
  disco: { bpm: 116, notes: [...[0, -4, 3, -2].flatMap((r, k) => seq(.5, .38, [r, r + 12, r, r + 12, r, r + 12, r + 7, r + 12].slice(0, 8)).map(x => ({ ...x, beat: x.beat + k * 4 }))), n(16, 1.6, 0)] },
  dark: { bpm: 84, notes: [n(0, 3.6, 0), n(4, 1.7, 1), n(6, 1.7, -2), n(8, 1.8, 0), n(10, .4, 7), n(10.5, 1.8, 5)] },
  arp: { bpm: 120, notes: [n(0, 3.8, 0), n(4, 3.8, -4), n(8, 3.8, 3), n(12, 3.8, -2)], chord: [0, 7, 12] },
  boom: { bpm: 120, notes: [n(0, 3.6, 0), n(4, 3.6, 3), n(8, 3.6, -2), n(12, 3.6, 0)] },
  // DROP SUB: the pitch starts an octave low and rises for a second, so short notes sound low and in tune with each other, and only the last is held
  drop: { bpm: 92, notes: [n(0, .5, 0, 115), n(1.5, .3, 0), n(2, .5, 3, 110), n(3, .5, -2), n(4, .5, 0, 115), n(5.5, .3, 0), n(6, .5, 5, 110), n(7, .5, 3), n(8, 5, 0, 120)], tail: 1.2 },
  lead: { bpm: 88, notes: [n(0, .9, 0), n(1, .45, 3), n(1.5, .45, 5), n(2, 1.7, 7), n(4, .45, 10), n(4.5, .45, 7), n(5, .9, 5), n(6, .45, 3), n(6.5, 1.4, 5), n(8, .45, 7), n(8.5, .45, 12), n(9, .9, 10), n(10, .45, 7), n(10.5, 2.2, 12)], tail: 1.4 },
  pad: { bpm: 66, notes: [n(0, 3.9, 0), n(4, 3.9, -4), n(8, 2.6, 3)], tail: 2.4 },
};
// preset -> its line, and the root as it is heard (MIDI note)
const PLAN_OLD = { 0: ["glide", 33], 1: ["sustain", 33], 2: ["sustain", 36], 3: ["glide", 33], 4: ["pop", 33], 5: ["drop", 33], 6: ["pop", 33], 7: ["lead", 57],
  8: ["pop", 35], 9: ["funk", 33], 10: ["funk", 33], 11: ["funk", 35], 12: ["pop", 33], 13: ["arp", 33], 14: ["disco", 33], 15: ["funk", 33],
  16: ["pop", 36], 17: ["pop", 33], 18: ["sustain", 33], 19: ["disco", 33], 20: ["funk", 33], 21: ["arp", 33], 22: ["pad", 45], 23: ["disco", 33],
  24: ["dark", 33], 25: ["dark", 33], 26: ["arp", 33], 27: ["boom", 33] };


const ch=(beat,dur,list,vel=92)=>list.map((x,i)=>n(beat+i*.015,dur,x,vel));
Object.assign(LINES,{
 padc:{bpm:68,notes:[...ch(0,3.9,[0,7,12,16]),...ch(4,3.9,[-3,4,12,16]),...ch(8,3.6,[5,9,12,17]),...ch(12,3.4,[-5,7,11,14])],tail:3},
 ep:{bpm:76,notes:[...ch(0,1.4,[0,7,12,16,19]),n(1.5,.4,24),n(2,1.8,19),...ch(4,1.4,[-3,4,12,16]),n(5.5,.4,21),n(6,1.8,19),...ch(8,1.4,[5,12,17,21]),n(9.5,.4,24),n(10,1.8,21),...ch(12,3,[-5,7,14,19])],tail:1.6},
 org:{bpm:74,notes:[...ch(0,1.9,[0,12,16,19]),...ch(2,1.9,[5,12,17,21]),...ch(4,1.9,[-5,11,14,19]),...ch(6,3.4,[0,12,16,24])],tail:1.4},
 plk:{bpm:92,notes:[0,7,12,16,19,16,12,7,-3,4,12,16,21,16,12,4,5,12,17,21,24,21,17,12,-5,7,14,19,23,19,14,7].map((x,i)=>n(i*.5,.4,x,i%4?88:106)),tail:2},
 sky:{bpm:108,notes:[...ch(0,3.8,[0,7,16]),...ch(4,3.8,[-3,4,12]),...ch(8,3.8,[5,12,21]),...ch(12,3.8,[-5,2,11])],tail:2},
});
const PLAN={0:["padc",48],1:["padc",48],2:["padc",48],3:["ep",48],4:["org",48],5:["plk",48],6:["lead",60],7:["sky",48]};
async function boot() {
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(WASM), {}), ex = instance.exports;
  ex._initialize(); ex.web_nor_erase(); ex.web_boot(); for (let i = 0; i < 4; i++) ex.web_smk_fader(i, 0);
  const d = { ex, out: null };
  d.run = secs => { for (let k = 0, m = Math.round(secs * FS); k < m; k += 32) { ex.web_render(32); if (d.out) { const l = new Float32Array(ex.memory.buffer, ex.web_out_l(), 32), r = new Float32Array(ex.memory.buffer, ex.web_out_r(), 32); for (let i = 0; i < 32; i++) d.out.push(l[i], r[i]); } } };
  d.run(4); return d;
}
// the pitch a key sounds at (the oscillators' ranges and the octave decide it): autocorrelation of a held key 60
async function heard(k) {
  const d = await boot(); d.ex.web_midi(0xC0, k, 0); d.run(.6); d.out = []; d.ex.web_midi(0x90, 60, 100); d.run(.9);
  const x = []; for (let i = Math.round(.3 * FS); i < .8 * FS; i++) x.push(d.out[2 * i]);
  let best = 0, r0 = 0, L = 0; const N = 12000; const c = [];
  for (let l = 0; l < 2800; l++) { let s = 0; for (let i = 0; i < N; i += 2) s += x[i] * x[i + l]; c.push(s); } r0 = c[0];
  let l = 1; while (l < 2800 && c[l] > 0) l++; for (; l < 2800; l++) if (c[l] > best) best = c[l];
  for (l = 60; l < 2799; l++) if (c[l] > .9 * best && c[l] >= c[l - 1] && c[l] >= c[l + 1]) { L = l; break; }
  return L ? Math.round(12 * Math.log2(FS / L / 440) + 69) - 60 : -12;
}
fs.mkdirSync(OUT, { recursive: true });
for (let k = 0; k < 8; k++) {
  const [name, root] = PLAN[k], L = LINES[name], off = 0, s = 60 / L.bpm, ev = [];
  let base = root - off; while (base < 40) base += 12;
  for (const x of L.notes) for (const c of L.chord || [0]) { ev.push([x.beat * s, 1, base + x.semi + c, x.vel]); ev.push([(x.beat + x.dur) * s, 0, base + x.semi + c, 0]); }
  ev.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
  const d = await boot(); d.ex.web_midi(0xC0, k, 0); d.run(1); d.out = []; d.run(.08); let t = 0;
  for (const [at, on, key, vel] of ev) { if (at > t) { d.run(at - t); t = at; } d.ex.web_midi(on ? 0x90 : 0x80, key, vel); }
  d.run(L.tail || 1);
  const f = `${OUT}/${String(k).padStart(3, "0")}`, pcm = Buffer.from(new Float32Array(d.out).buffer), secs = d.out.length / 2 / FS;
  const io = ["-hide_banner", "-y", "-f", "f32le", "-ar", String(FS), "-ac", "2", "-i", "-"], opt = { input: pcm, maxBuffer: 1 << 28 };
  const m = spawnSync("ffmpeg", [...io, "-af", "ebur128=peak=true", "-f", "null", "-"], opt).stderr.toString();
  const I = +m.match(/I:\s+(-?[\d.]+) LUFS\s+Threshold/)[1], P = +m.match(/Peak:\s+(-?[\d.]+) dBFS/)[1], g = Math.min(-17 - I, -1.5 - P);
  const r = spawnSync("ffmpeg", [...io, "-af", `volume=${g.toFixed(2)}dB,afade=t=out:st=${(secs - .5).toFixed(2)}:d=0.5`, "-codec:a", "libmp3lame", "-b:a", "128k", "-map_metadata", "-1", f + ".mp3"], opt);
  if (r.status) throw new Error(r.stderr.toString());
  console.log(k, name, "heard", off, "key", base, secs.toFixed(1) + "s", "I", I, "peak", P, "gain", g.toFixed(1), fs.statSync(f + ".mp3").size);
}
