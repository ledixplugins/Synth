/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: o motor de som do AURA Synth (o AudioWorklet "aura-voice" do index.html, os envelopes,
 * o compressor, a distorção/fuzz, o chorus e a saturação de saída) reescrito em inteiros para o AC791N (sem FPU).
 * © 2026 Thiago R. Galvão (Ledix Plugins).
 *
 * Não depende do platform.c: o firmware e o teste no computador (tests/aura_dsp_test.c) usam este mesmo arquivo.
 *
 *   aura_prepare(&patch, mod)  no laço principal: converte um preset (aura_patch_t) e publica para o áudio
 *   aura_note(on, note, vel)   no laço principal: entra numa fila que o áudio lê (sem travar nada)
 *   aura_render(out, n)        na interrupção de áudio: soma n quadros estéreo (Q15) em out
 *
 * Formatos: sinais em Q24 (1.0 = 2^24), níveis 0..1 em Q16, tempos em microssegundos, alturas em Q16 de oitava.
 * Monofônico como o app: pilha de notas com prioridade para a última, legato, glide.
 * Regras do chip (docs/RULES.md): sem float, sem divisão de 64 bits, nenhum endereço da ROM como constante. */
#pragma once
#include <stdint.h>

typedef struct {                                /* a ordem é a de FIELDS em tools/gen_aura.js */
    int32_t oct, wave, pw1, lvl, w2, pw2, l2, o2, d2, sync, sub, sw, nz, l3, w3, o3, d3, k3;
    int32_t cut, res, fenv, kt, drv, ovl, pol, fm, glide, leg, pa, pd, lr, lwv, lp, lf, lw;
    int32_t fa, fd, fs, fr, a, d, s, r, vol;
    int32_t xd, xdr, xdp, xdl, xm, xmr, xmd, xmb, fam;
} aura_patch_t;

#include "aura_gen.h"

#define AURA_SR 44100
#define AURA_AB 16                              /* quadros por bloco de controle (envelopes, filtro, LFO) */
#define ONE24 16777216
#define ONE16 65536

/* ---------------------------------------------------------------- aritmética */
static inline int32_t m16(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 16); }
static inline int32_t m24(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 24); }
static inline int32_t m30(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 30); }
static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static uint32_t aura_clz(uint32_t x)            /* (sem __builtin_clz: pode virar chamada de biblioteca no chip) */
{
    uint32_t n = 0;
    if (!x) return 32;
    if (!(x & 0xFFFF0000u)) { n += 16; x <<= 16; }
    if (!(x & 0xFF000000u)) { n += 8; x <<= 8; }
    if (!(x & 0xF0000000u)) { n += 4; x <<= 4; }
    if (!(x & 0xC0000000u)) { n += 2; x <<= 2; }
    if (!(x & 0x80000000u)) n += 1;
    return n;
}
/* 2^(f/65536) para f em 0..65535: Q30 (1..2) */
static uint32_t exp2_frac(uint32_t f)
{
    uint32_t i = f >> 8, r = f & 255u;
    return AURA_EXP2[i] + (((AURA_EXP2[i + 1u] - AURA_EXP2[i]) * r) >> 8);
}
/* 2^(x/65536) em Q16, x de -16 a +14 oitavas (satura) */
static uint32_t exp2_q16(int32_t x)
{
    int32_t o = x >> 16;                        /* (deslocamento aritmético: arredonda para baixo) */
    uint32_t m = exp2_frac((uint32_t)x & 0xFFFFu);   /* Q30 */
    if (o > 14) o = 14;
    if (o < -16) return 0;
    return o >= 14 ? m << 0 : (m >> (14 - o));  /* Q30 >> 14 = Q16, vezes 2^o */
}
/* log2(x) em Q16 para x > 0 inteiro */
static int32_t log2_q16(uint32_t x)
{
    uint32_t n, m, i, r;
    if (!x) return -(32 << 16);
    n = 31u - aura_clz(x);
    m = x << (31u - n);                         /* bit 31 ligado */
    i = (m >> 23) & 255u; r = (m >> 15) & 255u;
    return (int32_t)(n << 16) + (int32_t)(AURA_LOG2[i] + (((AURA_LOG2[i + 1u] - AURA_LOG2[i]) * r) >> 8));
}
/* coeficiente de aproximação exponencial por bloco: exp(-AB / (tc * SR)), tc em µs; Q30 */
static int32_t tc_coef(int32_t tc_us)
{
    uint32_t e;                                 /* expoente em Q16 de 2^-e: AB / (tc * SR * ln2) */
    if (tc_us < 10) return 0;
    e = 34304000u / (uint32_t)tc_us;            /* 16 * 65536 * 1e6 / (44100 * 0.693147) / tc_us */
    if (e >= (30u << 16)) return 0;
    return (int32_t)(exp2_frac((65536u - (e & 0xFFFFu)) & 0xFFFFu) >> ((e >> 16) + ((e & 0xFFFFu) ? 1u : 0u)));
}
static int32_t us_blocks(int32_t us) { int32_t b = (us + 181) / 363; return b < 1 ? 1 : b; }   /* µs -> blocos de 16 */

static int32_t tanh24(int32_t x)                /* tanh em Q24, tabela de 1/64 com interpolação */
{
    int32_t i, f;
    if (x >= (8 << 24) - 1) return AURA_TANH[1024];
    if (x <= -(8 << 24)) return AURA_TANH[0];
    i = (x >> 18) + 512; f = (x & 0x3FFFF) >> 8;   /* 10 bits */
    return AURA_TANH[i] + (((AURA_TANH[i + 1] - AURA_TANH[i]) * f) >> 10);
}
static int32_t clip24(int32_t x)                /* a saturação de saída do app, Q24 */
{
    int32_t a = x < 0 ? -x : x, i, f, y;
    if (a >= 3 * ONE24) y = AURA_CLIP[512];
    else { int32_t p = m16(a, 43691); i = p >> 16; f = (p & 0xFFFF) >> 6;   /* a * 512/3 */
        y = AURA_CLIP[i] + (((AURA_CLIP[i + 1] - AURA_CLIP[i]) * f) >> 10); }
    return x < 0 ? -y : y;
}
static int32_t sine15(uint32_t ph)              /* seno de -32767..32767 (parábola refinada, ~0,1 %) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15;
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}

/* ---------------------------------------------------------------- o preset já convertido para o áudio */
typedef struct {
    int32_t oct16, ratio2, ratio3, fx3inc, k3, sync, w1, w2, w3, pw1, pw2;   /* alturas em Q16 de oitava, pw Q32>>? */
    int32_t l1, l2, ls, sm, nz, l3;             /* níveis já vezes 0,6 do misturador, Q15 */
    int32_t res, drv, ovl, pol, fm;             /* Q16 */
    int32_t cut_l2;                             /* log2(cutHz) em Q16 */
    int32_t kt, fenv, fs;                       /* Q16 */
    int32_t g_coef, leg, pa16, pd_coef;          /* glide (Q30 por bloco, 0 = sem glide), pitch env */
    int32_t lr_inc, lwv, lp16, lf16, lw;        /* LFO: passo por bloco, profundidades */
    int32_t fa_n, fd_coef, fr_coef, a_n, d_coef, r_coef, s24;
    int32_t vol;                                /* Q16 */
    int32_t xd, xpre, xj, xjf, xlp, xlv;        /* EFX1 */
    int32_t xm, xm_inc, xm_dep, xm_wet;         /* chorus */
} aura_d_t;

static aura_d_t aura_dd[2];
static volatile uint32_t aura_cur;              /* o que o áudio usa; o laço principal escreve no outro */
static volatile int32_t aura_mod;               /* roda de modulação 0..127 */
static volatile int32_t aura_bend16;            /* curva já em Q16 de oitava */
static volatile int32_t aura_vol15 = 32767;     /* CC 7 */
static volatile uint32_t aura_load;             /* (o firmware mede o tempo do render e guarda aqui) */

static int32_t wavei(int32_t w) { return w < 0 || w > 4 ? 1 : w; }
static int32_t lvl15(int32_t q16) { return (int32_t)(((int64_t)q16 * 19661) >> 16); }   /* Q16 * 0,6 -> Q15 */
static int32_t lerp_q16(int32_t p, int32_t a, int32_t b) { return a + m16(b - a, p); }
/* expMap(p, a, b) = a (b/a)^p, em Q16 de oitava no log2: a, b em Hz inteiros */
static int32_t expmap_l2(int32_t p, uint32_t a, uint32_t b) { int32_t la = log2_q16(a), lb = log2_q16(b); return la + m16(lb - la, p); }
static uint32_t hz_l2_to_inc(int32_t l2) /* log2(Hz) Q16 -> passo de fase de 32 bits por quadro */
{   /* inc = Hz * 2^32 / 44100 = 2^(l2 + 32 - log2 44100); log2(44100) = 15.428 */
    int32_t e = l2 + (32 << 16) - 1011122;      /* 15.4286 * 65536 */
    uint32_t m;
    if (e >= (31 << 16)) return 0x7FFFFFFFu;
    if (e < 0) return 1;
    m = exp2_frac((uint32_t)e & 0xFFFFu);       /* Q30 */
    return (e >> 16) >= 30 ? m << ((e >> 16) - 30) : m >> (30 - (e >> 16));
}

static void aura_prepare(const aura_patch_t *p)
{
    aura_d_t *d = &aura_dd[aura_cur ^ 1u];
    int32_t j;
    d->oct16 = p->oct << 16;
    d->ratio2 = (p->o2 << 16) + p->d2 / 12;     /* Q16 de oitava */
    d->ratio3 = (p->o3 << 16) + p->d3 / 12;
    d->k3 = p->k3;
    d->fx3inc = (int32_t)hz_l2_to_inc(log2_q16((uint32_t)(p->lr > 0 ? p->lr : 1)) - (16 << 16) + p->d3 / 12);
    d->sync = p->sync; d->w1 = wavei(p->wave); d->w2 = wavei(p->w2); d->w3 = wavei(p->w3);
    d->pw1 = clampi(p->pw1, 3277, 32768); d->pw2 = clampi(p->pw2, 3277, 32768);   /* Q16: 0,05..0,5 */
    d->l1 = lvl15(p->lvl); d->l2 = lvl15(p->l2); d->ls = lvl15(p->sub); d->sm = p->sw;
    d->nz = lvl15(m16(p->nz, 39322)); d->l3 = lvl15(p->l3);
    d->res = p->res; d->drv = p->drv; d->ovl = p->ovl; d->pol = clampi(p->pol, 1, 4); d->fm = p->fm;
    d->cut_l2 = log2_q16(30) + m16(log2_q16(600) , p->cut);   /* 30 * (18000/30)^cut */
    d->kt = p->kt; d->fenv = p->fenv; d->fs = p->fs;
    d->g_coef = p->glide >= 2000 ? tc_coef(p->glide / 3) : 0;
    d->leg = p->leg;
    d->pa16 = p->pa > 3277 ? p->pa / 12 : 0;    /* (o app: só acima de 0,05 semitom) */
    d->pd_coef = tc_coef((p->pd < 10000 ? 10000 : p->pd) / 3);
    d->lr_inc = (int32_t)(hz_l2_to_inc(log2_q16((uint32_t)(p->lr > 0 ? p->lr : 1)) - (16 << 16)) * AURA_AB);
    d->lwv = p->lwv; d->lp16 = m16(p->lp, 5461); d->lf16 = p->lf; d->lw = m16(p->lw, 26214);
    d->fa_n = us_blocks(p->fa < 2000 ? 2000 : p->fa);
    d->fd_coef = tc_coef(p->fd / 3); d->fr_coef = tc_coef(p->fr / 3);
    d->a_n = us_blocks(p->a < 2000 ? 2000 : p->a);
    d->d_coef = tc_coef(p->d / 3); d->r_coef = tc_coef(p->r / 3);
    d->s24 = p->s << 8;
    d->vol = p->vol;
    /* EFX1: 1 distorção, 2 fuzz */
    d->xd = (p->xd == 1 || p->xd == 2) ? p->xd : 0;
    d->xpre = ONE16 + 3 * p->xdr;               /* 1 + dr*3, Q16 */
    j = p->xdr * 8;                             /* dr em 8 passos, Q16 */
    d->xj = clampi(j >> 16, 0, 7); d->xjf = j >= (8 << 16) ? 65535 : (j & 0xFFFF);
    if (j >= (8 << 16)) d->xj = 7;
    d->xlp = clampi((p->xdp * 64 + 32768) >> 16, 0, 64);
    d->xlv = d->xd == 2 ? m16(p->xdl, 45875) : m16(p->xdl, 58982);   /* 0,7 / 0,9 */
    /* EFX2: chorus */
    d->xm = p->xm;
    d->xm_inc = (int32_t)hz_l2_to_inc(expmap_l2(p->xmr, 5, 800) - log2_q16(100));   /* 0,05..8 Hz, por quadro */
    d->xm_dep = m16(p->xmd, 67738);   /* amostras em Q8 */
    d->xm_wet = m16(p->xmb, 52429);             /* bal * 0,8 */
    aura_cur ^= 1u;                             /* (o áudio passa a ler este no próximo bloco) */
}

/* ---------------------------------------------------------------- fila de notas (laço principal -> áudio) */
#define AQ 64u
static volatile uint32_t aq[AQ], aq_w, aq_r;
static void aura_note(uint32_t on, uint32_t note, uint32_t vel)
{
    uint32_t w = aq_w;
    if (w - aq_r >= AQ) return;                 /* cheia: (64 eventos num bloco de 5,8 ms: não acontece tocando) */
    aq[w % AQ] = (on ? 1u << 16 : 0u) | (note & 127u) << 8 | (vel & 127u);
    aq_w = w + 1u;
}
static volatile uint32_t aq_panic;             /* tudo desligado: um sinal à parte, que a fila cheia não perde */
static void aura_all_off(void) { aq_panic = 1; }

/* ---------------------------------------------------------------- estado do áudio */
static struct {
    uint32_t p1, p2, ps, p3, sb;                /* fases (sb: meia volta do sub quadrado) */
    int32_t y1, y2, y3, y4, hx, hy;             /* filtro, retorno do overload */
    int32_t l1, l2, ls, nz, l3, res, drv, ovl;  /* suavizados */
    uint32_t rnd;
    int32_t pitch, tgt;                         /* Q16 de oitava (nota já com a oitava do preset) */
    int32_t penv;                               /* pitch env, Q16 de oitava */
    int32_t amp, amp0, a_step, a_left, astage;  /* amp env, Q24 (0 ataque, 1 decaimento, 2 soltura) */
    int32_t fmul, fmul0, f_step, f_left, fstage, ftgt;   /* multiplicador do filtro, Q20 */
    int32_t gate, note, vel, vb;                /* vb: brilho da velocidade, Q16 */
    int32_t g_prev;                             /* coeficiente do filtro no bloco anterior, Q24 */
    uint32_t lfo;
    int32_t ce, cg, cgt; uint32_t cn;           /* compressor */
    int32_t gain, gtgt;                         /* velocidade * volume do preset, Q16 */
    int32_t dx1, dx2, dy1, dy2;                 /* EFX1: passa-baixas */
    int32_t hx1, hx2, hy1, hy2;                 /* chorus: passa-altas */
    uint32_t cph; int32_t cw;                   /* chorus: LFO, posição de escrita */
    int32_t clev;                               /* nível da cauda do chorus/fx (para dormir) */
    uint8_t stack[16]; uint32_t ns;
} AV;
static int32_t chorus_buf[1024];

static int32_t note_pitch(const aura_d_t *d, int32_t n) { return (int32_t)(((uint32_t)n << 16) / 12u) + d->oct16; }

static void env_attack(const aura_d_t *d, int32_t vel)
{
    int32_t top, sus;
    AV.vel = vel; AV.vb = AURA_VELB[vel & 127];
    AV.gtgt = m16(AURA_VELG[vel & 127], d->vol);
    AV.astage = 0; AV.a_left = d->a_n; AV.a_step = (ONE24 - AV.amp) / d->a_n;
    /* filtro: salta para a base (x brilho), sobe em linha reta até 2^fenv, decai até 2^(fenv*fs) */
    top = (int32_t)exp2_q16(d->fenv);           /* Q16 */
    sus = (int32_t)exp2_q16(m16(d->fenv, d->fs));
    AV.fmul = 1 << 20; AV.fstage = 0; AV.f_left = d->fa_n;
    AV.f_step = ((top - ONE16) << 4) / d->fa_n; AV.ftgt = sus << 4;
    AV.penv = d->pa16;
}
static void env_release(void)                  /* o filtro volta à base sem o brilho da velocidade: mult. -> 1/vb */
{ AV.astage = 2; AV.fstage = 2; AV.ftgt = (int32_t)((((uint32_t)1 << 31) / (uint32_t)(AV.vb > 4096 ? AV.vb : 4096)) << 5); }

static void aura_events(const aura_d_t *d)
{
    if (aq_panic) { aq_panic = 0; aq_r = aq_w; AV.ns = 0; if (AV.gate) { AV.gate = 0; env_release(); } }
    while (aq_r != aq_w) {
        uint32_t e = aq[aq_r % AQ], on = e >> 16 & 1u, n = e >> 8 & 255u, v = e & 127u, i, k;
        aq_r++;
        for (i = k = 0; i < AV.ns; i++) if (AV.stack[i] != n) AV.stack[k++] = AV.stack[i];   /* tira a nota da pilha */
        AV.ns = k;
        if (on) {
            if (AV.ns < 16u) AV.stack[AV.ns++] = (uint8_t)n;
            AV.note = (int32_t)n; AV.tgt = note_pitch(d, (int32_t)n);
            if (!AV.gate) { AV.pitch = AV.tgt; AV.gate = 1; env_attack(d, (int32_t)(v ? v : 100)); }
            else if (!d->leg) { if (!d->g_coef) AV.pitch = AV.tgt; env_attack(d, (int32_t)(v ? v : 100)); }
            else {                              /* legato: só a altura, a força e o filtro acompanham */
                if (!d->g_coef) AV.pitch = AV.tgt;
                AV.vb = AURA_VELB[v & 127u]; AV.gtgt = m16(AURA_VELG[v & 127u], d->vol);
                AV.fstage = 3; AV.ftgt = (int32_t)exp2_q16(m16(d->fenv, d->fs)) << 4;
            }
        } else if (AV.gate) {
            if (!AV.ns) { AV.gate = 0; env_release(); }
            else if ((int32_t)AV.stack[AV.ns - 1u] != AV.note) {   /* volta para a nota que ainda está segura */
                AV.note = AV.stack[AV.ns - 1u]; AV.tgt = note_pitch(d, AV.note);
                if (!d->g_coef) AV.pitch = AV.tgt;
                AV.fstage = 3; AV.ftgt = (int32_t)exp2_q16(m16(d->fenv, d->fs)) << 4;
            }
        }
    }
}

/* um bloco de controle: envelopes, glide, LFO, alturas, corte */
static void env_block(const aura_d_t *d)
{
    /* amplitude */
    if (AV.astage == 0) {
        AV.amp += AV.a_step;
        if (--AV.a_left <= 0) { AV.amp = ONE24; AV.astage = 1; }
    } else {
        int32_t t = AV.astage == 1 ? d->s24 : 0, c = AV.astage == 1 ? d->d_coef : d->r_coef;
        AV.amp = t + m30(AV.amp - t, c);
        if (AV.astage == 2 && AV.amp < 64) AV.amp = 0;
    }
    /* multiplicador do filtro (Q20) */
    if (AV.fstage == 0) {
        AV.fmul += AV.f_step;
        if (--AV.f_left <= 0) AV.fstage = 1;
    } else {
        int32_t c = AV.fstage == 1 ? d->fd_coef : AV.fstage == 2 ? d->fr_coef : 1060834490;   /* 3: 30 ms */
        AV.fmul = AV.ftgt + m30(AV.fmul - AV.ftgt, c);
    }
    /* glide e pitch env */
    if (d->g_coef && AV.pitch != AV.tgt) { AV.pitch = AV.tgt + m30(AV.pitch - AV.tgt, d->g_coef); if (AV.pitch - AV.tgt < 4 && AV.tgt - AV.pitch < 4) AV.pitch = AV.tgt; }
    if (AV.penv) AV.penv = m30(AV.penv, d->pd_coef);
    AV.lfo += (uint32_t)d->lr_inc;
}

static int32_t blep15(uint32_t t, uint32_t dt)  /* PolyBLEP, Q15 */
{
    uint32_t q = dt >> 15;
    int32_t x;
    if (!q) return 0;
    if (t < dt) { x = (int32_t)(t / q); if (x > 32767) x = 32767; return x + x - ((x * x) >> 15) - 32768; }
    if (t > ~dt) { x = (int32_t)((uint32_t)(0u - t) / q); if (x > 32767) x = 32767; x = -x; return ((x * x) >> 15) + x + x + 32768; }
    return 0;
}
static int32_t osc15(int32_t w, uint32_t p, uint32_t dt, uint32_t pw)   /* pw: fração de 32 bits */
{
    int32_t u = (int32_t)(p >> 16);
    switch (w) {
    case 0: { int32_t a = u - 32768; return 32767 - 2 * (a < 0 ? -a : a); }
    case 1: return (u - 32768) - blep15(p, dt);
    case 3: return (32767 - u) + blep15(p, dt);
    case 4: { int32_t a = u - 32768, tri = 32767 - 2 * (a < 0 ? -a : a), saw = (u - 32768) - blep15(p, dt);
              return ((tri + saw) * 5) >> 3; }
    default: { uint32_t q = p - pw;             /* p + 1 - pw, com volta */
               int32_t s = (p < pw ? 32767 : -32767) + blep15(p, dt) - blep15(q, dt);
               return s + (32767 - (int32_t)(pw >> 16));   /* + (1 - 2 pw) */
    }
    }
}

static void aura_init(void)
{
    AV.cg = AURA_COMP[0]; AV.cgt = AURA_COMP[0]; AV.vb = ONE16; AV.note = 36; AV.rnd = 22222u;
    AV.astage = 2; AV.fstage = 2; AV.fmul = 1 << 20; AV.ftgt = 1 << 20;
    aura_prepare(&AURA_FACTORY[0]);
}

static void aura_render(int32_t *out, uint32_t n)
{
    const aura_d_t *d = &aura_dd[aura_cur];
    uint32_t i0;
    aura_events(d);
#ifdef AURA_PAD_RENDER
    AURA_PAD_RENDER(n);                         /* o banco PADS (aura_pads_dsp.h), somado antes da saturação de saída */
#endif
    for (i0 = 0; i0 < n; i0 += AURA_AB) {
        uint32_t nb = n - i0 < AURA_AB ? n - i0 : AURA_AB, i;
        int32_t *o = out + 2u * i0;
        int32_t amp0 = AV.amp, fm0, lfo, pitch, cents_mod, cm, l2c, g1, gstep, dg_a7, c14, k, og, ovg, rsm, mod;
        uint32_t inc1, inc2, inc3, pw1, pw2, sync_r = 0;
        int sleeping;
        env_block(d);
        /* suavização por bloco (o app: 0,004 por quadro; 0,35 por bloco de 128 para res/drv/ovl) */
        AV.l1 += (d->l1 - AV.l1) >> 4; AV.l2 += (d->l2 - AV.l2) >> 4; AV.ls += (d->ls - AV.ls) >> 4;
        AV.nz += (d->nz - AV.nz) >> 4; AV.l3 += (d->l3 - AV.l3) >> 4;
        AV.res += (d->res - AV.res) >> 3; AV.drv += (d->drv - AV.drv) >> 3; AV.ovl += (d->ovl - AV.ovl) >> 3;
        AV.gain += (AV.gtgt - AV.gain) >> 3;
        sleeping = !AV.gate && !AV.amp && !amp0;
        /* LFO: triângulo ou quadrada, -1..1 em Q16 */
        { int32_t u = (int32_t)(AV.lfo >> 16), a = u - 32768;
          lfo = d->lwv ? (AV.lfo < 0x80000000u ? ONE16 : -ONE16) : (ONE16 - 4 * (a < 0 ? -a : a)); }
        mod = aura_mod;
        /* altura: nota + curva + LFO (lp semitons + roda 60 cents) + pitch env */
        cents_mod = d->lp16 + (mod * 3277) / 127;             /* 60 cents = 0,05 oitava = 3277 */
        pitch = AV.pitch + AV.penv + aura_bend16 + m16(lfo, cents_mod);
        { int32_t l2 = pitch + 198663;                         /* + log2(8,1758 Hz) em Q16 */
          inc1 = hz_l2_to_inc(l2); if (inc1 > 1932735283u) inc1 = 1932735283u;
          inc2 = hz_l2_to_inc(l2 + d->ratio2); if (inc2 > 1932735283u) inc2 = 1932735283u;
          inc3 = d->k3 ? hz_l2_to_inc(l2 + d->ratio3) : (uint32_t)d->fx3inc; if (inc3 > 1932735283u) inc3 = 1932735283u; }
        if (d->sync && (inc1 >> 16)) sync_r = inc2 / (inc1 >> 16);   /* dt2/dt1 em Q16 (divisão de 32 bits) */
        { int32_t pm = m16(lfo, d->lw);                          /* PWM pelo LFO */
          pw1 = (uint32_t)clampi(d->pw1 + pm, 3277, 62259) << 16; pw2 = (uint32_t)clampi(d->pw2 + pm, 3277, 62259) << 16; }
        /* corte: base (30..18000 Hz, acompanhamento de teclado) x brilho x envelope x LFO, em log2 */
        cm = m16(lfo, d->lf16);
        fm0 = AV.fmul;
        l2c = d->cut_l2 + m16(d->kt, ((AV.note + (d->oct16 >> 16) * 12) - 24) * 65536 / 12)   /* kt * (nota - Dó1)/12 */
            + log2_q16((uint32_t)AV.vb) - (16 << 16) + log2_q16((uint32_t)(fm0 > 0 ? fm0 : 1)) - (20 << 16) + cm;
        { int32_t gi = (l2c - (2 << 16)) >> 10, gf;
          if (gi < 0) { gi = 0; gf = 0; } else if (gi >= 767) { gi = 766; gf = 1023; } else gf = (l2c - (2 << 16)) & 1023;
          g1 = AURA_GCUT[gi] + (((AURA_GCUT[gi + 1] - AURA_GCUT[gi]) * gf) >> 10); }
        if (!AV.g_prev) AV.g_prev = g1;
        gstep = (g1 - AV.g_prev) / (int32_t)nb;
        /* filtro: k = res*4,25; dg = 1 + drv*7; comp = 1 + k*0,55; og = 1/(1 + 1,5 drv) */
        rsm = AV.res;
        k = m16(rsm, 278528);                                    /* Q16 */
        dg_a7 = m16(ONE16 + 7 * AV.drv, 45875);                   /* 0,7 dg */
        c14 = m16(93623, ONE16 + m16(k, 36045));                 /* 1,4286 * comp */
        og = (int32_t)(0xFFFFFFFFu / (uint32_t)(ONE16 + m16(AV.drv, 98304)));   /* 1/(1 + 1,5 drv), Q16 */
        ovg = m16(AV.ovl, 39322);
        if (!sleeping) {
            int32_t g = AV.g_prev, amp = amp0, astep = (AV.amp - amp0) / (int32_t)nb;
            for (i = 0; i < nb; i++) {
                int32_t s = 0, x, fo, ov, o2s = 0, s3 = 0;
                uint32_t pp1 = AV.p1;
                AV.p1 += inc1;
                if (AV.p1 < pp1) AV.sb ^= 1u;
                AV.p2 += inc2;
                if (d->sync && AV.p1 < pp1) AV.p2 = (uint32_t)(((uint64_t)AV.p1 * sync_r) >> 16);
                if (AV.l3 > 8) { AV.p3 += inc3; s3 = osc15(d->w3, AV.p3, inc3, 0x80000000u); }
                if (AV.l2 > 8) o2s = osc15(d->w2, AV.p2, inc2, pw2);
                if (AV.l1 > 8) s += (AV.l1 * osc15(d->w1, AV.p1, inc1, pw1)) >> 6;
                s += (AV.l2 * o2s) >> 6;
                if (AV.ls > 8) {
                    if (d->sm) { uint32_t q; AV.ps = (AV.p1 >> 1) | (AV.sb ? 0x80000000u : 0u); q = AV.ps + 0x80000000u;   /* oitava abaixo, presa ao OSC 1 */
                        s += ((AV.ls * 24576 >> 15) * ((AV.ps < 0x80000000u ? 32767 : -32767) + blep15(AV.ps, inc1 >> 1) - blep15(q, inc1 >> 1))) >> 6; }
                    else s += (AV.ls * sine15(AV.p1)) >> 6;   /* (o app: seno na altura do OSC 1, na mesma fase) */
                }
                s += (AV.l3 * s3) >> 6;
                if (AV.nz > 8) { AV.rnd = AV.rnd * 1664525u + 1013904223u; s += (AV.nz * ((int32_t)AV.rnd >> 16)) >> 6; }
                /* (Q15 x Q15 >> 6 = Q24; o 0,6 do misturador já está nos níveis) */
                if (ovg > 64) s += m16(AV.hy, ovg);
                g += gstep;
                x = m16(tanh24(m16(s, dg_a7)), c14) - m16(tanh24(AV.y4), k);
                AV.y1 += m24(g, x - AV.y1); AV.y2 += m24(g, AV.y1 - AV.y2); AV.y3 += m24(g, AV.y2 - AV.y3); AV.y4 += m24(g, AV.y3 - AV.y4);
                if (d->fm == 1) fo = d->pol <= 2 ? (AV.y1 - AV.y2) * 4 : (AV.y2 - 2 * AV.y3 + AV.y4) * 16;
                else if (d->fm == 2) fo = d->pol <= 2 ? (x - 2 * AV.y1 + AV.y2) : (x - 4 * AV.y1 + 6 * AV.y2 - 4 * AV.y3 + AV.y4);
                else fo = d->pol == 1 ? AV.y1 : d->pol == 2 ? AV.y2 : d->pol == 3 ? AV.y3 : AV.y4;
                ov = m16(fo, og);
                AV.hy = m30(AV.hy + ov - AV.hx, 1069924070); AV.hx = ov;   /* exp(-2 pi 25 / 44100), Q30 */
                amp += astep;
                o[2u * i] = m24(ov, amp);                        /* (guardado aqui; os efeitos vêm depois) */
            }
        } else for (i = 0; i < nb; i++) o[2u * i] = 0;
        AV.g_prev = g1;
        /* compressor (AuraComp), ganho de velocidade x volume, efeitos, saturação de saída */
        for (i = 0; i < nb; i++) {
            int32_t x = o[2u * i], a = x < 0 ? -x : x, y;
            AV.ce = a > AV.ce ? a : m30(AV.ce, 1072930534);         /* exp(-1/(0,03 * 44100)) */
            if ((AV.cn++ & 3u) == 0u) {
                int32_t lq = AV.ce > 128 ? log2_q16((uint32_t)AV.ce) - (24 << 16) + (17 << 16) : -1, li = lq >> 12;   /* 1/16 oitava */
                AV.cgt = lq < 0 ? AURA_COMP[0] : li >= 319 ? AURA_COMP[319]
                      : AURA_COMP[li] + (((AURA_COMP[li + 1] - AURA_COMP[li]) * ((lq & 4095) >> 2)) >> 10);
            }
            AV.cg += m30(AV.cgt - AV.cg, AV.cgt < AV.cg ? 728198507 : 1946065);   /* ataque ~0,08 ms, soltura 50 ms */
            y = m16(m16(x, AV.cg), AV.gain);
            if (d->xd) {                                         /* EFX1 */
                int32_t u = clampi(m16(y, d->xpre), -ONE24, ONE24), ti = (u + ONE24) >> 18, tf = ((u + ONE24) >> 2) & 0xFFFF;
                const int32_t *T = d->xd == 1 ? AURA_DIST : AURA_FUZZ;
                int32_t a0, a1, z, f;
                if (ti >= 128) { ti = 127; tf = 65535; }
                a0 = T[d->xj * 129 + ti] + m16(T[d->xj * 129 + ti + 1] - T[d->xj * 129 + ti], tf);
                a1 = T[(d->xj + 1) * 129 + ti] + m16(T[(d->xj + 1) * 129 + ti + 1] - T[(d->xj + 1) * 129 + ti], tf);
                z = a0 + m16(a1 - a0, d->xjf);
                { const int32_t *b = &AURA_DLP[d->xlp * 5];
                  f = (int32_t)(((int64_t)b[0] * z + (int64_t)b[1] * AV.dx1 + (int64_t)b[2] * AV.dx2 - (int64_t)b[3] * AV.dy1 - (int64_t)b[4] * AV.dy2) >> 28);
                  AV.dx2 = AV.dx1; AV.dx1 = z; AV.dy2 = AV.dy1; AV.dy1 = f; }
                y = m16(f, d->xlv);
            }
            if (d->xm) {                                         /* EFX2: chorus */
                const int32_t *b = AURA_HP140;
                int32_t h = (int32_t)(((int64_t)b[0] * y + (int64_t)b[1] * AV.hx1 + (int64_t)b[2] * AV.hx2 - (int64_t)b[3] * AV.hy1 - (int64_t)b[4] * AV.hy2) >> 28);
                int32_t dl, di, df, r0, r1;
                uint32_t rp;
                AV.hx2 = AV.hx1; AV.hx1 = y; AV.hy2 = AV.hy1; AV.hy1 = h;
                chorus_buf[AV.cw & 1023] = h;
                AV.cph += (uint32_t)d->xm_inc;
                dl = 158054 + m16(sine15(AV.cph) << 1, d->xm_dep);   /* Q8 amostras */
                di = dl >> 8; df = dl & 255;
                rp = (uint32_t)(AV.cw - di);
                r0 = chorus_buf[rp & 1023]; r1 = chorus_buf[(rp - 1u) & 1023];
                y += m16(r0 + (((r1 - r0) >> 8) * df), d->xm_wet);
                AV.cw++;
            }
#ifdef AURA_PAD_RENDER
            y += aura_pad_buf[i0 + i];
#endif
            y = m16(clip24(y), aura_vol15 << 1);
            y >>= 9;                                             /* Q24 -> Q15 */
            o[2u * i] = y; o[2u * i + 1u] = y;
        }
    }
}
