#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// Compara o som do firmware (tests/aura_dsp_test.c) com o do app (tests/aura_ref.js), preset a preset: o volume
// em janelas de 186 ms (dB) e o brilho (centróide do espectro), onde o app soa acima de -45 dBFS.
//   node smk37/tests/aura_compare.js DIR_C DIR_JS [limite_dB=2.5] [limite_brilho=0.2]
// © 2026 Thiago R. Galvão (Ledix Plugins).
'use strict';
const fs = require('fs'), path = require('path');
const [dc, dj] = [process.argv[2] || 'build/aura_c', process.argv[3] || 'build/aura_js'];
const LIM_DB = +(process.argv[4] || 1.5), LIM_BR = +(process.argv[5] || 3);
const html = fs.readFileSync(path.resolve(__dirname, '..', '..', 'index.html'), 'utf8');
const names = [...html.slice(html.indexOf('const FACTORY = ['), html.indexOf('const FAMILIAS')).matchAll(/F\(\{name:'([^']+)'/g)].map(m => m[1])
  .filter(n => !JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'tools', 'aura_removidos.json'), 'utf8')).includes(n));
const read = f => { const b = fs.readFileSync(f); const n = (b.length - 44) >> 1, x = new Float64Array(n); for (let i = 0; i < n; i++) x[i] = b.readInt16LE(44 + i * 2) / 32768; return x; };
function fftMag(x) {                                   // radix 2, x.length potência de 2
  const n = x.length, re = Float64Array.from(x), im = new Float64Array(n);
  for (let i = 1, j = 0; i < n; i++) { let bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; } }
  for (let len = 2; len <= n; len <<= 1) { const a = -2 * Math.PI / len;
    for (let i = 0; i < n; i += len) for (let k = 0; k < len / 2; k++) { const c = Math.cos(a * k), s = Math.sin(a * k), u = i + k, v = u + len / 2;
      const tr = re[v] * c - im[v] * s, ti = re[v] * s + im[v] * c; re[v] = re[u] - tr; im[v] = im[u] - ti; re[u] += tr; im[u] += ti; } }
  return Array.from({length: n / 2}, (_, i) => Math.hypot(re[i], im[i]));
}
const W = 8192, hann = Float64Array.from({length: W}, (_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * i / W));
const EDGES = Array.from({length: 28}, (_, i) => 20 * Math.pow(2, i / 3));   // terços de oitava, 20 Hz .. ~10 kHz
function frames(x) {                                   // por janela: volume (dB) e o espectro em terços de oitava (dB)
  const out = [];
  for (let s = 0; s + W <= x.length; s += W / 2) {
    let e = 0; const w = new Float64Array(W);
    for (let i = 0; i < W; i++) { e += x[s + i] * x[s + i]; w[i] = x[s + i] * hann[i]; }
    const m = fftMag(w), bands = [];
    for (let k = 0; k + 1 < EDGES.length; k++) { let p = 0; for (let i = Math.ceil(EDGES[k] * W / 44100); i < EDGES[k + 1] * W / 44100; i++) p += m[i] * m[i]; bands.push(10 * Math.log10(p + 1e-12)); }
    out.push({db: 10 * Math.log10(e / W + 1e-12), bands});
  }
  return out;
}
function bandDiff(a, b) {                              // média da diferença nas faixas que importam (até 30 dB abaixo da maior)
  const top = Math.max(...b.bands); let n = 0, s = 0;
  b.bands.forEach((v, k) => { if (v > top - 30) { n++; s += Math.abs(a.bands[k] - v); } });
  return n ? s / n : 0;
}
let bad = 0;
const files = fs.readdirSync(dj).filter(f => f.endsWith('.wav')).sort();
console.log('preset                 dif. volume (média / pior)   dif. espectro (média, dB)');
files.forEach((f, i) => {
  const a = frames(read(path.join(dc, f))), b = frames(read(path.join(dj, f)));
  let n = 0, sd = 0, wd = 0, sb = 0;
  b.forEach((r, k) => { if (r.db < -45 || !a[k]) return; const d = a[k].db - r.db; n++; sd += Math.abs(d); wd = Math.max(wd, Math.abs(d)); sb += bandDiff(a[k], r); });
  const md = n ? sd / n : 0, mb = n ? sb / n : 0, ok = md <= LIM_DB && mb <= LIM_BR;
  if (!ok) bad++;
  console.log(`${(names[i] || f).padEnd(22)} ${md.toFixed(2).padStart(6)} dB / ${wd.toFixed(1).padStart(5)} dB      ${mb.toFixed(1).padStart(5)} dB  ${ok ? '' : '<- diferente'}`);
});
console.log(bad ? `${bad} preset(s) fora do limite` : 'todos dentro do limite');
process.exit(bad ? 1 : 0);
