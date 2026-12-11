#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// AURA Synth para o SMK-37: gera firmware/src/aura_gen.h a partir do index.html do AURA Synth (os presets de fábrica,
// lidos e normalizados pelo mesmo código do app) e as tabelas do motor (tanh, filtro, compressor, velocidade).
// O chip não tem FPU: tudo que precisa de ponto flutuante é calculado aqui e vai para o firmware como números.
//   node smk37/tools/gen_aura.js [caminho/do/index.html]
// © 2026 Thiago R. Galvão (Ledix Plugins).
'use strict';
const fs = require('fs'), path = require('path'), vm = require('vm');
const ROOT = path.resolve(__dirname, '..');
const html = fs.readFileSync(process.argv[2] || path.resolve(ROOT, '..', 'index.html'), 'utf8');

// ---- presets: o trecho do app que vai de "const DEF" até FAMILIA_DE, rodado como está
const a = html.indexOf('  const DEF = {'), b = html.indexOf('  const FAMILIA_DE');
if (a < 0 || b < 0) throw new Error('gen_aura: não achei DEF/FAMILIA_DE no index.html');
const ctx = {};
vm.runInNewContext(html.slice(a, b) + '\nthis.FACTORY=FACTORY; this.FAMILIAS=FAMILIAS; this.DEF=DEF; this.LIM=LIM; this.LIMI=LIMI;', ctx);
const REMOVIDOS = JSON.parse(fs.readFileSync(path.join(__dirname, 'aura_removidos.json'), 'utf8'));   // presets do app que o teclado não leva
REMOVIDOS.forEach(n => { if (!ctx.FACTORY.some(p => p.name === n)) throw new Error('gen_aura: preset removido não existe no app: ' + n); });
const FACTORY = ctx.FACTORY.filter(p => !REMOVIDOS.includes(p.name)), FAMILIAS = ctx.FAMILIAS, LIM = ctx.LIM, LIMI = ctx.LIMI;
if (!Array.isArray(FACTORY) || FACTORY.length < 20) throw new Error('gen_aura: presets de fábrica não encontrados');

const WI = {triangle: 0, sawtooth: 1, square: 2, rsaw: 3, tsaw: 4};
const FXD = {d: 0, dr: 0.4, dp: 0.6, dl: 0.7, m: 0, mr: 0.3, md: 0.5, mb: 0.5};
const q16 = v => Math.round(v * 65536);
const us = s => Math.round(s * 1e6);
const fam = n => { for (let i = 0; i < FAMILIAS.length; i++) if (FAMILIAS[i][1].includes(n)) return i; return 0; };
const cname = s => s.replace(/[^ -_]/g, '?');                      // FONT_L: ASCII 32..95

// a ordem dos campos é a de aura_patch_t em aura_dsp.h
const FIELDS = [
  ['oct', p => p.oct], ['wave', p => WI[p.wave]], ['pw1', p => q16(p.pw1)], ['lvl', p => q16(p.lvl)],
  ['w2', p => WI[p.w2]], ['pw2', p => q16(p.pw2)], ['l2', p => q16(p.l2)], ['o2', p => p.o2], ['d2', p => q16(p.d2)],
  ['sync', p => p.sync], ['sub', p => q16(p.sub)], ['sw', p => p.sw], ['nz', p => q16(p.nz)],
  ['l3', p => q16(p.l3)], ['w3', p => WI[p.w3]], ['o3', p => p.o3], ['d3', p => q16(p.d3)], ['k3', p => p.k3],
  ['cut', p => q16(p.cut)], ['res', p => q16(p.res)], ['fenv', p => q16(p.fenv)], ['kt', p => q16(p.kt)],
  ['drv', p => q16(p.drv)], ['ovl', p => q16(p.ovl)], ['pol', p => p.pol], ['fm', p => p.fm],
  ['glide', p => us(p.glide)], ['leg', p => p.leg], ['pa', p => q16(p.pa)], ['pd', p => us(p.pd)],
  ['lr', p => q16(p.lr)], ['lwv', p => p.lwv === 'square' ? 1 : 0], ['lp', p => q16(p.lp)], ['lf', p => q16(p.lf)], ['lw', p => q16(p.lw)],
  ['fa', p => us(p.fa)], ['fd', p => us(p.fd)], ['fs', p => q16(p.fs)], ['fr', p => us(p.fr)],
  ['a', p => us(p.a)], ['d', p => us(p.d)], ['s', p => q16(p.s)], ['r', p => us(p.r)], ['vol', p => q16(p.vol)],
  ['xd', p => (p.efx && p.efx.d) || 0], ['xdr', p => q16(e(p, 'dr'))], ['xdp', p => q16(e(p, 'dp'))], ['xdl', p => q16(e(p, 'dl'))],
  ['xm', p => { const m = (p.efx && p.efx.m) || 0; return m === 1 ? 1 : 0; }],   // só o chorus por enquanto
  ['xmr', p => q16(e(p, 'mr'))], ['xmd', p => q16(e(p, 'md'))], ['xmb', p => q16(e(p, 'mb'))],
  ['fam', p => fam(p.name)],
];
function e(p, k) { return p.efx && k in p.efx ? p.efx[k] : FXD[k]; }

const unsupported = [];
FACTORY.forEach(p => {
  const u = [];
  if (p.un) u.push('unison'); if (p.rg) u.push('anel'); if (p.mm) u.push('mod mix'); if (p.fk) u.push('acid');
  if (p.lsr) u.push('lfo osc3/rand'); if (p.ec) u.push('env linear'); if (p.nc) u.push('ruído rosa'); if (p.pe) u.push('pe');
  if (p.l2f || p.l2p || p.l2m) u.push('lfo2'); if (p.of) u.push('of'); if (p.pwe) u.push('pwe'); if (p.dm) u.push('delay');
  if (p.efx && p.efx.m > 1) u.push('efx2 ' + p.efx.m); if (p.efx && p.efx.d === 3) u.push('bitcrusher'); if (p.efx && p.efx.rv) u.push('reverb');
  if (p.arp && p.arp.on) u.push('arpejador');
  if (u.length) unsupported.push(p.name + ': ' + u.join(', '));
});

// ---- tabelas
const SR = 44100;
const L = [];
const arr = (name, type, vals, per = 12) => {
  L.push(`static const ${type} ${name}[${vals.length}] = {`);
  for (let i = 0; i < vals.length; i += per) L.push('    ' + vals.slice(i, i + per).join(', ') + ',');
  L.push('};');
};
// tanh em Q24 sobre [-8, 8], passo 1/64 (1025 pontos): entrada Q24 -> índice (x >> 18) + 512
arr('AURA_TANH', 'int32_t', Array.from({length: 1025}, (_, i) => Math.round(Math.tanh((i - 512) / 64) * (1 << 24))));
// 2^(i/256) em Q30, i = 0..256
arr('AURA_EXP2', 'uint32_t', Array.from({length: 257}, (_, i) => Math.round(Math.pow(2, i / 256) * (1 << 30))), 8);
// log2(1 + i/256) em Q16, i = 0..256
arr('AURA_LOG2', 'uint32_t', Array.from({length: 257}, (_, i) => Math.round(Math.log2(1 + i / 256) * 65536)), 10);
// coeficiente do filtro g = 1 - exp(-2 pi fc / sr) em Q24, fc = 2^(2 + i/64) Hz, i = 0..767 (4 Hz .. ~16 kHz)
arr('AURA_GCUT', 'int32_t', Array.from({length: 768}, (_, i) => {
  const fc = Math.min(Math.pow(2, 2 + i / 64), SR * 0.3); return Math.round((1 - Math.exp(-2 * Math.PI * fc / SR)) * (1 << 24));
}), 8);
// compressor (AuraComp): ganho estático sat(e)/e * makeup, Q16, e = 2^(i/16 - 17), i = 0..319 (~7.6e-6 .. ~8)
{
  const th = -14, kn = 10, ra = 5, db = x => 20 * Math.log10(x), lt = Math.pow(10, th / 20), kt = Math.pow(10, (th + kn) / 20), sl = 1 / ra;
  const kc = (x, k) => lt + (1 - Math.exp(-k * (x - lt))) / k;
  const slopeAt = (x, k) => { if (x < lt) return 1; const x2 = x * 1.001; return (db(kc(x2, k)) - db(kc(x, k))) / (db(x2) - db(x)); };
  let lo = 0.1, hi = 10000, k = 5; for (let i = 0; i < 15; i++) { if (slopeAt(kt, k) < sl) hi = k; else lo = k; k = Math.sqrt(lo * hi); }
  const yk = db(kc(kt, k)), kdb = th + kn;
  const sat = x => x < lt ? x : (x < kt ? kc(x, k) : Math.pow(10, (yk + sl * (db(x) - kdb)) / 20));
  const mk = Math.pow(1 / sat(1), 0.6);
  arr('AURA_COMP', 'int32_t', Array.from({length: 320}, (_, i) => { const x = Math.pow(2, i / 16 - 17); return Math.round(sat(x) / x * mk * 65536); }), 10);
}
// velocidade (sensibilidade MÉDIA, curva 1.7, como o app por padrão): ganho e brilho, Q16
{
  const s = 0.75, VREF = 100 / 127, curve = x => (1 - s) + s * Math.pow(x, 1.7);
  arr('AURA_VELG', 'int32_t', Array.from({length: 128}, (_, i) => { const v = Math.max(1, i) / 127; return Math.round(0.883 * curve(v) / curve(VREF) * 65536); }), 10);
  arr('AURA_VELB', 'int32_t', Array.from({length: 128}, (_, i) => { const v = Math.max(1, i) / 127; return Math.round(Math.pow(2, s * (v - VREF) * 2.4) * 65536); }), 10);
}
// saturação de saída (o WaveShaper do app): f(a) = a < 0.6 ? a : 0.6 + 0.4 tanh((a - 0.6) / 0.4), a em [0, 3], Q24, passo 3/512
arr('AURA_CLIP', 'int32_t', Array.from({length: 513}, (_, i) => { const a = i * 3 / 512; return Math.round((a < 0.6 ? a : 0.6 + 0.4 * Math.tanh((a - 0.6) / 0.4)) * (1 << 24)); }), 8);
// distorção (EFX1) e fuzz: as curvas do app para k = 1 + dr*18 (dist) / 1 + dr*40 (fuzz), dr em 9 passos de 0..1,
// 129 pontos cada sobre x em [-1, 1]
for (const [nm, type, mul] of [['AURA_DIST', 1, 18], ['AURA_FUZZ', 2, 40]]) {
  const vals = [];
  for (let j = 0; j <= 8; j++) {
    const k = 1 + (j / 8) * mul;
    for (let i = 0; i <= 128; i++) { const x = i / 64 - 1; vals.push(Math.round((type === 1 ? Math.tanh(k * x) / Math.tanh(k) : (Math.tanh(k * x + 0.6) - Math.tanh(0.6)) * 0.6) * (1 << 24))); }
  }
  arr(nm, 'int32_t', vals, 8);
}

// biquads do WebAudio (Q em dB, como o BiquadFilter): b0 b1 b2 a1 a2 normalizados, Q28
function biquad(type, f0, qdb) {
  const w = 2 * Math.PI * f0 / SR, c = Math.cos(w), al = Math.sin(w) / (2 * Math.pow(10, qdb / 20)), a0 = 1 + al;
  const b = type === 'lp' ? [(1 - c) / 2, 1 - c, (1 - c) / 2] : [(1 + c) / 2, -(1 + c), (1 + c) / 2];
  return [...b, -2 * c, 1 - al].map(v => Math.round(v / a0 * (1 << 28)));
}
const expMap = (p, a, b) => a * Math.pow(b / a, p);
arr('AURA_DLP', 'int32_t', [].concat(...Array.from({length: 65}, (_, i) => biquad('lp', expMap(i / 64, 1500, 14000), 1))), 5);
arr('AURA_HP140', 'int32_t', biquad('hp', 140, 1), 5);

// ---- os limites de cada campo, nas unidades do firmware (os do app: LIM, LIMI), para o editor e para o firmware
const US = new Set(['glide', 'pd', 'fa', 'fd', 'fr', 'a', 'd', 'r']);
const SPECIAL = {wave: [0, 4], w2: [0, 4], w3: [0, 4], lwv: [0, 1], xd: [0, 2], xm: [0, 1], fam: [0, 7], fm: [0, 2]};
const LIMITS = FIELDS.map(([k]) => {
  const src = k.startsWith('x') && k.length === 3 && !SPECIAL[k] ? [0, 1] : null;
  if (SPECIAL[k]) return SPECIAL[k];
  if (src) return src.map(q16);
  if (LIMI[k]) return LIMI[k].slice();
  if (LIM[k]) return LIM[k].map(US.has(k) ? us : q16);
  if (k === 'cut' || k === 'res' || k === 'kt' || k === 'drv' || k === 'ovl' || k === 'fs' || k === 's' || k === 'lvl' || k === 'l2' || k === 'l3' || k === 'sub' || k === 'nz' || k === 'lw') return [0, 65536];
  throw new Error('gen_aura: sem limite para ' + k);
});
const P = [];
P.push(`static const int32_t AURA_FIELD_LO[${FIELDS.length}] = {${LIMITS.map(l => l[0]).join(', ')}};`);
P.push(`static const int32_t AURA_FIELD_HI[${FIELDS.length}] = {${LIMITS.map(l => l[1]).join(', ')}};`);
fs.writeFileSync(path.join(ROOT, 'web', 'aura_campos.json'), JSON.stringify({
  fields: FIELDS.map(([k], i) => ({k, lo: LIMITS[i][0], hi: LIMITS[i][1]})),
  presets: FACTORY.map(p => ({name: p.name, fam: fam(p.name), v: FIELDS.map(([, f]) => f(p))})),
  families: FAMILIAS.map(f => f[0]),
}) + '\n');

P.push('static const aura_patch_t AURA_FACTORY[AURA_NPRESETS] = {');
FACTORY.forEach(p => P.push('    {' + FIELDS.map(([, f]) => { const v = f(p); if (!Number.isFinite(v)) throw new Error(p.name); return v; }).join(', ') + '},   /* ' + p.name + ' */'));
P.push('};');
P.push('static const char *const AURA_NAMES[AURA_NPRESETS] = {');
FACTORY.forEach(p => P.push(`    "${cname(p.name)}",`));
P.push('};');
P.push(`static const char *const AURA_FAMILIES[${FAMILIAS.length}] = {${FAMILIAS.map(f => '"' + cname(f[0].toUpperCase()) + '"').join(', ')}};`);

const out = [
  '/* SPDX-License-Identifier: GPL-3.0-only */',
  '/* GERADO por smk37/tools/gen_aura.js a partir do index.html do AURA Synth: não edite à mão. */',
  '#pragma once',
  `#define AURA_NPRESETS ${FACTORY.length}`,
  `#define AURA_NFAMILIES ${FAMILIAS.length}`,
  `#define AURA_PATCH_FIELDS "${FIELDS.map(f => f[0]).join(',')}"`,
  ...(unsupported.length ? ['/* recursos do app que esta versão do firmware ainda não toca:', ...unsupported.map(s => ' *   ' + s), ' */'] : []),
  ...L, ...P, '',
].join('\n');
const dst = path.join(ROOT, 'firmware', 'src', 'aura_gen.h');
fs.writeFileSync(dst, out);
console.log(`gen_aura: ${FACTORY.length} presets, ${FAMILIAS.length} famílias -> ${path.relative(process.cwd(), dst)}`);
if (unsupported.length) console.log('ainda não tocados no firmware:\n  ' + unsupported.join('\n  '));
