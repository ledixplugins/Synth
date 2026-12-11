#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// Referência: toca a mesma sequência de tests/aura_dsp_test.c com o motor do próprio app (o AudioWorklet "aura-voice"
// e o compressor "aura-comp" tirados do index.html, rodando aqui como estão) e as mesmas automações que o app agenda
// (envelopes de amplitude e de filtro, pitch env, glide, legato), a velocidade, o volume, a distorção/fuzz, o chorus
// e a saturação de saída. Grava um WAV por preset em DIR.
//   node smk37/tests/aura_ref.js DIR
// © 2026 Thiago R. Galvão (Ledix Plugins).
'use strict';
const fs = require('fs'), path = require('path'), vm = require('vm');
const ROOT = path.resolve(__dirname, '..');
const html = fs.readFileSync(path.resolve(ROOT, '..', 'index.html'), 'utf8');
const SR = 44100, TOTAL = 2.2, DIR = process.argv[2] || 'build/aura_js';
const SEQ = [[0.05, 1, 48, 100], [0.65, 0, 48, 0], [1.05, 1, 55, 64], [1.25, 1, 60, 90], [1.45, 0, 60, 0], [1.55, 0, 55, 0]];

// ---- o código do app
const ctx = {};
vm.runInNewContext(html.slice(html.indexOf('  const DEF = {'), html.indexOf('  const FAMILIA_DE')) + '\nthis.FACTORY=FACTORY;', ctx);
const wsrc = html.slice(html.indexOf('const WORKLET = `') + 17, html.indexOf('`;', html.indexOf('const WORKLET = `')));
const procs = {};
vm.runInNewContext(wsrc, {
  sampleRate: SR, Math,
  AudioWorkletProcessor: class { constructor() { this.port = {onmessage: null, postMessage() {}}; } },
  registerProcessor: (n, c) => { procs[n] = c; },
});
const WI = {triangle: 0, sawtooth: 1, square: 2, rsaw: 3, tsaw: 4};
const FXD = {d: 0, dr: 0.4, dp: 0.6, dl: 0.7, m: 0, mr: 0.3, md: 0.5, mb: 0.5};
const cutHz = v => 30 * Math.pow(18000 / 30, v);
const expMap = (p, a, b) => a * Math.pow(b / a, p);

// automação no estilo do WebAudio, só com o que o app usa aqui
class Param {
  constructor(v) { this.ev = []; this.v0 = v; }
  value(t) {
    let v = this.v0, tp = 0, g = null;
    const cur = tt => g ? g.v + (g.base - g.v) * Math.exp(-(tt - g.t) / g.tc) : v;
    for (const e of this.ev) {
      if (e.k === 'lin') {
        if (e.t > t) { const vs = cur(tp); return vs + (e.v - vs) * (t - tp) / (e.t - tp); }
        v = e.v; g = null; tp = e.t;
      } else if (e.t > t) return cur(t);
      else if (e.k === 'set') { v = e.v; g = null; tp = e.t; }
      else { g = {v: e.v, base: cur(e.t), t: e.t, tc: e.tc}; tp = e.t; }
    }
    return cur(t);
  }
  hold(t) { const v = this.value(t); this.v0 = v; this.ev = [{k: 'set', t, v}]; }
  set(t, v) { this.ev.push({k: 'set', t, v}); }
  lin(t, v) { this.ev.push({k: 'lin', t, v}); }
  tgt(t, v, tc) { this.ev.push({k: 'tgt', t, v, tc}); }
}

function render(P, efx) {
  const V = new procs['aura-voice'](), C = new procs['aura-comp']();
  V.port.onmessage({data: {w1: WI[P.wave], w2: WI[P.w2], pw1: P.pw1, pw2: P.pw2, ratio: Math.pow(2, P.o2 + P.d2 / 12), sync: P.sync ? 1 : 0,
    l1: P.lvl * P.e1, l2: P.l2 * P.e2, ls: P.sub, sm: P.sw ? 1 : 0, nz: P.nz, res: P.res, drv: P.drv, pol: P.pol,
    w3: WI[P.w3], r3: Math.pow(2, P.o3 + P.d3 / 12), fx3: P.lr * Math.pow(2, P.d3 / 12), k3: P.k3, l3: P.l3 * P.e3, nc: 0, ovl: P.ovl,
    lsr: 0, lp: P.lp, lf: P.lf, lw: P.lw, lr: P.lr, mm: 0, ma: P.ma, mb: P.mb, mx: P.mx, mo: P.mo, mf: P.mf, md: 0, xl: 0, xm: 0, xthr: 0.15,
    rg: 0, un: 0, ud: P.ud, fm: P.fm, fk: 0, l2r: P.l2r, l2w: P.l2w, l2d: P.l2d, l2k: P.l2k, l2f: 0, l2p: 0, l2m: 0, of: 0, pwe: 0}});
  const amp = new Param(0), cut = new Param(cutHz(P.cut)), pitch = new Param(0), freq = new Param(55), velG = new Param(0.883);
  const VREF = 100 / 127, s = 0.75, curve = x => (1 - s) + s * Math.pow(x, 1.7);
  let gate = false, stack = [], lastNote = 36, vb = 1;
  const noteFreq = n => 440 * Math.pow(2, (n - 69) / 12) * Math.pow(2, P.oct);
  const baseCut = () => Math.min(cutHz(P.cut) * Math.pow(2, P.kt * ((lastNote + P.oct * 12) - 24) / 12), 20000);
  const velApply = (t, vel) => { const v = Math.max(1, Math.min(127, vel)) / 127; vb = Math.pow(2, s * (v - VREF) * 2.4); velG.hold(t); velG.tgt(t, 0.883 * curve(v) / curve(VREF), 0.004); };
  const setPitch = (t, n, imm) => { freq.hold(t); if (imm || P.glide < 0.002) freq.set(t, noteFreq(n)); else freq.tgt(t, noteFreq(n), P.glide / 3); };
  const trigger = (t, vel) => {
    velApply(t, vel);
    const att = Math.max(P.a, 0.002), fa = Math.max(P.fa, 0.002);
    amp.hold(t); amp.lin(t + att, 1); amp.tgt(t + att, P.s, P.d / 3);
    const base = baseCut(), top = Math.min(base * vb * Math.pow(2, P.fenv), 20000), susF = Math.min(base * vb * Math.pow(2, P.fenv * P.fs), 20000);
    cut.hold(t); cut.set(t, Math.min(base * vb, 20000)); cut.lin(t + fa, top); cut.tgt(t + fa, susF, P.fd / 3);
    pitch.hold(t); if (P.pa > 0.05) { pitch.set(t, P.pa * 100); pitch.tgt(t, 0, Math.max(P.pd, 0.01) / 3); } else pitch.set(t, 0);
    gate = true;
  };
  const release = t => { amp.hold(t); amp.tgt(t, 0, P.r / 3); cut.hold(t); cut.tgt(t, baseCut(), P.fr / 3); gate = false; };
  const track = t => { const susF = Math.min(baseCut() * vb * Math.pow(2, P.fenv * P.fs), 20000); cut.hold(t); cut.tgt(t, susF, 0.03); };
  const on = (t, n, vel) => {
    stack = stack.filter(x => x !== n); stack.push(n); lastNote = n;
    if (!gate) { setPitch(t, n, true); trigger(t, vel); }
    else if (!P.leg) { setPitch(t, n, false); trigger(t, vel); }
    else { setPitch(t, n, false); velApply(t, vel); track(t); }
  };
  const off = (t, n) => { stack = stack.filter(x => x !== n); if (!stack.length) release(t); else { const k = stack[stack.length - 1]; if (k !== lastNote) { lastNote = k; setPitch(t, k, false); track(t); } } };

  // efeitos
  const E = Object.assign({}, FXD, efx || {});
  const d = E.d | 0, k = 1 + E.dr * (d === 1 ? 18 : 40), pre = 1 + E.dr * 3, lv = (d === 1 || d === 2) ? E.dl * (d === 2 ? 0.7 : 0.9) : 0;
  const shp = x => { x = Math.max(-1, Math.min(1, x)); return d === 1 ? Math.tanh(k * x) / Math.tanh(k) : (Math.tanh(k * x + 0.6) - Math.tanh(0.6)) * 0.6; };
  const bq = (type, f0, qdb) => { const w = 2 * Math.PI * f0 / SR, c = Math.cos(w), al = Math.sin(w) / (2 * Math.pow(10, qdb / 20)), a0 = 1 + al;
    const b = type === 'lp' ? [(1 - c) / 2, 1 - c, (1 - c) / 2] : [(1 + c) / 2, -(1 + c), (1 + c) / 2]; return [...b, -2 * c, 1 - al].map(v => v / a0); };
  const runBq = (q, st, x) => { const y = q[0] * x + q[1] * st[0] + q[2] * st[1] - q[3] * st[2] - q[4] * st[3]; st[1] = st[0]; st[0] = x; st[3] = st[2]; st[2] = y; return y; };
  const lpq = bq('lp', expMap(E.dp, 1500, 14000), 1), hpq = bq('hp', 140, 1), lst = [0, 0, 0, 0], hst = [0, 0, 0, 0];
  const ch = (E.m | 0) === 1, wet = E.mb * 0.8, crate = expMap(E.mr, 0.05, 8), dbuf = new Float64Array(2048); let dw = 0, cph = 0;
  const clip = x => { const a = Math.min(Math.abs(x), 3); return Math.sign(x) * (a < 0.6 ? a : 0.6 + 0.4 * Math.tanh((a - 0.6) / 0.4)); };

  const N = Math.round(TOTAL * SR), out = new Int16Array(N), B = 128;
  let e = 0;
  const pr = {freq: new Float32Array(B), detune: new Float32Array(1), pitch: new Float32Array(B), cutoff: new Float32Array(B), cutmod: new Float32Array(1),
    pwmod: new Float32Array(1), fe: new Float32Array(1), lfoin: new Float32Array(1)};
  const vo = new Float32Array(B), co = new Float32Array(B);
  for (let i0 = 0; i0 < N; i0 += B) {
    for (let i = 0; i < B; i++) {
      const t = (i0 + i) / SR;
      while (e < SEQ.length && SEQ[e][0] <= t) { const [te, o, n, v] = SEQ[e]; if (o) on(te, n, v); else off(te, n); e++; }
      pr.freq[i] = freq.value(t); pr.pitch[i] = pitch.value(t); pr.cutoff[i] = Math.max(5, Math.min(22000, cut.value(t)));
    }
    V.process([[]], [[vo]], pr);
    for (let i = 0; i < B; i++) vo[i] *= amp.value((i0 + i) / SR);
    C.process([[vo]], [[co]]);
    for (let i = 0; i < B && i0 + i < N; i++) {
      const t = (i0 + i) / SR;
      let y = co[i] * velG.value(t) * P.vol;
      if (d === 1 || d === 2) y = runBq(lpq, lst, shp(y * pre)) * lv;
      if (ch) { const h = runBq(hpq, hst, y); dbuf[dw & 2047] = h; cph += crate / SR; const dl = (0.014 + Math.sin(2 * Math.PI * cph) * E.md * 0.006) * SR;
        const di = Math.floor(dl), df = dl - di, r0 = dbuf[(dw - di) & 2047], r1 = dbuf[(dw - di - 1) & 2047]; y += (r0 + (r1 - r0) * df) * wet; dw++; }
      out[i0 + i] = Math.round(Math.max(-1, Math.min(1, clip(y))) * 32767);
    }
  }
  return out;
}

function wav(file, x) {
  const b = Buffer.alloc(44 + x.length * 2);
  b.write('RIFF', 0); b.writeUInt32LE(36 + x.length * 2, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
  b.writeUInt32LE(SR, 24); b.writeUInt32LE(SR * 2, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(x.length * 2, 40);
  for (let i = 0; i < x.length; i++) b.writeInt16LE(x[i], 44 + i * 2);
  fs.writeFileSync(file, b);
}
fs.mkdirSync(DIR, {recursive: true});
const REM = JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'tools', 'aura_removidos.json'), 'utf8'));
ctx.FACTORY = ctx.FACTORY.filter(p => !REM.includes(p.name));   // os mesmos presets do firmware
ctx.FACTORY.forEach((p, i) => wav(path.join(DIR, String(i).padStart(2, '0') + '.wav'), render(p, p.efx)));
console.log(`aura_ref: ${ctx.FACTORY.length} presets -> ${DIR}`);
