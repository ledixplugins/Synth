/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth para o M-Vave SMK-37 Pro: o motor de som do AURA Synth (aura_dsp.h) tocando sozinho no teclado,
 * sem computador. © 2026 Thiago R. Galvão (Ledix Plugins). Feito sobre o Dinghy (zvenson), a plataforma do Felucca
 * (Leo Kuroshita, Hügelton Instruments) e do SLOOP (isod89), com a camada do SMK-37 de genkigenki: veja LICENSING.md.
 *
 *   teclas          tocam o AURA (monofônico, com velocidade, legato e glide como no app); saem também por USB-MIDI
 *   < >             banco: 1..3 presets do baixo (36), 4 PADS (AURA Pad), 5 DRUMS (Worship Kit)
 *   pads 1..16      no banco de presets, o preset (a cor diz a família); em PADS, o som do pad; em DRUMS, a bateria (1..8)
 *   PADS            os pads escolhem o som, as teclas o tom (a mesma tecla de novo para); K2 volume, K3 tom
 *   DRUMS           pads 1..8: kick, snare, hi-hat, hi-hat aberto, 3 toms, crash; K2 volume; as teclas tocam o baixo
 *   K1              volume geral
 *   K2 K3 K4        SUB, GLIDE, preset anterior/próximo
 *   K5..K8          CUTOFF, RESSONÂNCIA, ENV AMT (do filtro), DRIVE
 *   faders 1..4     ATTACK, DECAY, SUSTAIN, RELEASE (pegam o valor quando passam por ele, a cada preset)
 *   rodas           pitch bend (+2 / -12 semitons, como o app) e modulação (vibrato)
 *   pedal           sustentação (qualquer polaridade)
 *   OCT- OCT+       oitava do teclado
 *   PATCH           pânico: corta qualquer nota presa (e manda "todas desligadas" pelo USB)
 *   GLOBE           página GLOBAL: K5 canal MIDI, mostra o uso do processador e a versão
 *   USB-MIDI        notas, bend, modulação, sustain, CC 7 (volume), program change (preset), CC 74/71/5/73/75/72 */
#include <stdint.h>
#define APP_NAME "AURA SYNTH"
#define STORE_MAGIC 0x41525541u                 /* "AURA" */
static void app_idle(void);
#define LCD_IDLE app_idle                       /* enquanto a tela recebe o desenho: lê o MIDI (platform.c) */
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif
#if !defined(AURA_SEM_SONS) && !(__has_include("aura_pads.h") && __has_include("aura_drums.h"))
#define AURA_SEM_SONS 1                         /* sem os dados das gravações: a versão sem PADS e DRUMS */
#endif
#ifndef AURA_SEM_SONS
static void aura_pad_render(uint32_t n);
static void aura_drum_render(uint32_t n);
static int32_t aura_pad_buf[512];
#define AURA_PAD_RENDER(n) (aura_pad_render(n), aura_drum_render(n))   /* PADS e DRUMS somam na saída do motor (aura_dsp.h) */
#include "aura_dsp.h"
#define AURA_SONS 1
#include "aura_pads_dsp.h"
#include "aura_drums_dsp.h"
#else
#include "aura_dsp.h"
#include "aura_sem_sons.h"
#endif

/* ---- a ponte com o motor */
static volatile uint32_t load_pct;              /* uso do processador pelo áudio, % (o maior dos últimos blocos) */
static void app_audio(int32_t *out, uint32_t n)
{
    static uint32_t fall;
    uint32_t us, pct;
#ifdef DINGHY_HOST
    uint32_t t0 = 0;
    aura_render(out, n);
    us = t0;                                    /* (no computador não há o relógio do chip) */
#else
    uint32_t t0 = fm1_ticks();
    aura_render(out, n);
    us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
#endif
    pct = us * 100u / (n * 1000000u / FS);      /* do tempo que o bloco dura */
    if (pct >= load_pct) load_pct = pct;
    else if ((++fall & 63u) == 0u) load_pct--;  /* (cai devagar: a tela mostra o pico recente) */
}

static void all_off(void) { aura_all_off(); }
#define MIDI_NOTE(on, note, vel) aura_note((on) ? 1u : 0u, (note), (vel))
#define MIDI_PANIC() all_off()
static void midi_cc(uint32_t n, uint32_t v);
static void midi_program(uint32_t n);
#define MIDI_CC(n, v) midi_cc((n), (v))
#define MIDI_PROGRAM(n) midi_program(n)
#include "kit_midi.h"
#define BACKUP_TAG0 'A'                         /* o backup do instalador: "AS" (AURA, SMK-37) */
#define BACKUP_TAG1 'S'
#define BACKUP_STOP() (aura_all_off(), aura_pad_stop())
#include "kit_backup.h"

/* ---- o preset em uso (uma cópia que os knobs mudam) */
static aura_patch_t cur;
static uint32_t pre_idx, edited, patch_dirty;
static uint32_t ui_param = 255, ui_param_t;     /* o último controle mexido (mostrado por 1,5 s) */

enum { PR_CUT, PR_RES, PR_ENV, PR_DRV, PR_SUB, PR_GLIDE, PR_A, PR_D, PR_S, PR_R, PR_N };
static const char *const PR_NAME[PR_N] = {"CUTOFF", "RESSON.", "ENV AMT", "DRIVE", "SUB", "GLIDE",   /* (os nomes do app) */
                                          "ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
static int32_t *pr_ptr(uint32_t p)
{
    switch (p) {
    case PR_CUT: return &cur.cut;   case PR_RES: return &cur.res;   case PR_ENV: return &cur.fenv;
    case PR_DRV: return &cur.drv;   case PR_SUB: return &cur.sub;   case PR_GLIDE: return &cur.glide;
    case PR_A: return &cur.a;       case PR_D: return &cur.d;       case PR_S: return &cur.s;
    default: return &cur.r;
    }
}
/* faixa de cada um, nas unidades do aura_patch_t (as do app: tools/gen_aura.js) */
static void pr_range(uint32_t p, int32_t *lo, int32_t *hi)
{
    *lo = 0;
    switch (p) {
    case PR_ENV: *hi = 4 * 65536; break;                    /* oitavas */
    case PR_GLIDE: *hi = 400000; break;                     /* µs */
    case PR_A: *lo = 2000; *hi = 1000000; break;
    case PR_D: case PR_R: *lo = 20000; *hi = 2000000; break;
    default: *hi = 65536; break;                            /* 0..1 */
    }
}
/* posição 0..1000 <-> valor; os tempos andam em curva (como os sliders do app: mais passos nos curtos) */
static int32_t pr_get(uint32_t p)
{
    int32_t lo, hi, v = *pr_ptr(p);
    uint32_t span, x;
    pr_range(p, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;          /* (um valor fora da faixa nunca vira uma posição absurda) */
    span = (uint32_t)(hi - lo) / 1000u;
    x = (uint32_t)(v - lo) * 1000u / span;      /* 0..1000 (< 2^32: as faixas vão até 2e6) */
    if (p == PR_A || p == PR_D || p == PR_R || p == PR_GLIDE) {   /* a curva: posição = raiz de (v - lo) / faixa */
        uint32_t n = x * 1000u, res = 0, bit = 1u << 30;          /* x 1e6 */
        while (bit > n) bit >>= 2;
        while (bit) { if (n >= res + bit) { n -= res + bit; res = (res >> 1) + bit; } else res >>= 1; bit >>= 2; }
        if ((res + 1u) * (res + 1u) - x * 1000u < x * 1000u - res * res) res++;   /* (arredondada: girar volta ao mesmo ponto) */
        x = res;
    }
    return x > 1000u ? 1000 : (int32_t)x;
}
static void pr_set(uint32_t p, int32_t pos)
{
    int32_t lo, hi, span;
    pos = pos < 0 ? 0 : pos > 1000 ? 1000 : pos;
    pr_range(p, &lo, &hi);
    span = hi - lo;
    if (p == PR_A || p == PR_D || p == PR_R || p == PR_GLIDE)
        *pr_ptr(p) = lo + (span / 1000) * pos * pos / 1000;          /* pos^2 (< 2^31: span/1000 < 2000) */
    else
        *pr_ptr(p) = lo + (span / 1000) * pos;
    edited = 1; patch_dirty = 1;
    ui_param = p; ui_param_t = fm1_ms;
}
static void pr_turn(uint32_t p, int32_t det) { if (det) pr_set(p, pr_get(p) + det * 10); }

/* ---- os presets do usuário: 16 lugares no blob 0 (feitos no editor ou com BT + pad no banco USER) */
#define NUSER 16u
#define UBASE 64u                               /* pre_idx: 0..35 de fábrica, 64..79 do usuário */
#define UNAME 18u
static struct { uint8_t used[NUSER]; char name[NUSER][UNAME + 2u]; aura_patch_t p[NUSER]; } upr;
static void user_load(void) { if (blob_load(0, &upr, sizeof upr)) memset(&upr, 0, sizeof upr); }
static int user_save(void) { return blob_save(0, &upr, sizeof upr); }
static int pre_ok(uint32_t i) { return i < AURA_NPRESETS || (i >= UBASE && i < UBASE + NUSER && upr.used[i - UBASE]); }
static const char *pre_name(uint32_t i) { return i >= UBASE ? upr.name[i - UBASE] : AURA_NAMES[i]; }
static uint32_t pre_fam(uint32_t i) { return i >= UBASE ? (uint32_t)upr.p[i - UBASE].fam : (uint32_t)AURA_FACTORY[i].fam; }
static void patch_clamp(aura_patch_t *q)        /* um patch de fora (editor, arquivo) nunca passa dos limites do app */
{
    int32_t *v = (int32_t *)q;
    uint32_t f;
    for (f = 0; f < sizeof(aura_patch_t) / 4u; f++) v[f] = v[f] < AURA_FIELD_LO[f] ? AURA_FIELD_LO[f] : v[f] > AURA_FIELD_HI[f] ? AURA_FIELD_HI[f] : v[f];
}

static uint32_t preset_gen;                     /* conta as trocas de preset (os faders voltam a "pegar" o valor) */
static void load_preset(uint32_t i)
{
    if (!pre_ok(i)) i = 0;
    pre_idx = i;
    cur = i >= UBASE ? upr.p[i - UBASE] : AURA_FACTORY[i];
    edited = 0; patch_dirty = 1; preset_gen++;
}
static uint32_t pre_step(uint32_t i, int32_t d)  /* o próximo / anterior: os de fábrica, depois os do usuário */
{
    uint32_t n = AURA_NPRESETS + NUSER, k = i >= UBASE ? AURA_NPRESETS + (i - UBASE) : i, t;
    for (t = 0; t < n; t++) {
        k = (k + n + (uint32_t)(d > 0 ? 1 : -1)) % n;
        { uint32_t c = k < AURA_NPRESETS ? k : UBASE + (k - AURA_NPRESETS); if (pre_ok(c)) return c; }
    }
    return i;
}

/* ---- MIDI */
static void midi_cc(uint32_t n, uint32_t v)
{
    int32_t pos = (int32_t)(v * 1000u / 127u);
    switch (n) {
    case 74: pr_set(PR_CUT, pos); break;
    case 71: pr_set(PR_RES, pos); break;
    case 5:  pr_set(PR_GLIDE, pos); break;
    case 73: pr_set(PR_A, pos); break;
    case 75: pr_set(PR_D, pos); break;
    case 72: pr_set(PR_R, pos); break;
    default: break;
    }
}
static void midi_program(uint32_t n) { load_preset(n < AURA_NPRESETS ? n : n >= 100u && n < 100u + NUSER ? UBASE + n - 100u : 0u); }   /* PC 100..115: os do usuário */
static uint32_t idle_ok;                        /* só durante os desenhos do app (a plataforma também desenha) */
static void input_poll(void);
static void app_idle(void) { if (idle_ok) { input_poll(); midi_poll(1); } }

/* ---- o que fica guardado */
#define SET_VER 4u                              /* (4: a lista de presets de fábrica ficou menor) */
static struct { uint8_t ver, oct, ch, preset, pad, tom, padvol, drumvol; } set = {SET_VER, 0, 0, 0, 0, 0, 80, 90};
static void set_load(void)
{
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) { set.ver = SET_VER; set.oct = 0; set.ch = 0; set.preset = 0; set.pad = 0; set.tom = 0; set.padvol = 80; set.drumvol = 90; }
    if (set.pad >= AURA_NPADS) set.pad = 0;
    if (set.tom > 11u) set.tom = 0;
    if (set.padvol > 100u) set.padvol = 80;
    if (set.drumvol > 100u) set.drumvol = 90;
    if ((int8_t)set.oct < -2 || (int8_t)set.oct > 2) set.oct = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.preset >= AURA_NPRESETS) set.preset = 0;
}

/* ---- a cor de cada família nos pads */
static const uint8_t FAM_RGB[8][3] = {
    {255, 140, 20}, {40, 90, 255}, {255, 30, 20}, {150, 40, 255}, {20, 200, 60}, {0, 200, 200}, {255, 220, 0}, {255, 60, 160},
};
#define NSYN ((AURA_NPRESETS + 15u) / 16u)       /* os bancos de presets do baixo */
#define USERBANK NSYN                           /* depois deles, o banco USER (os 16 do usuário) */
#if AURA_SONS
#define PADBANK (NSYN + 1u)                     /* o banco PADS */
#define DRUMBANK (NSYN + 2u)                    /* e o banco DRUMS */
#define NBANK (NSYN + 3u)
#else
#define PADBANK 0xFFu                           /* (sem as gravações: não há PADS nem DRUMS) */
#define DRUMBANK 0xFEu
#define NBANK (NSYN + 1u)
#endif
static uint32_t drum_t[AURA_NDRUMS], drum_last = 255;   /* quando cada peça bateu (o pad pisca), a última batida */

#include "aura_ui.h"

static const uint8_t PADFAM_RGB[4][3] = {{255, 140, 20}, {40, 90, 255}, {120, 220, 255}, {150, 40, 255}};   /* worship analog shimmer dark */
static const uint8_t DRUM_RGB[8][3] = {   /* kick, snare, hi-hat, hi-hat aberto, toms, prato */
    {255, 30, 20}, {255, 140, 20}, {255, 220, 0}, {200, 220, 40}, {40, 90, 255}, {40, 120, 255}, {60, 150, 255}, {0, 200, 200}};
static void pads_light(uint32_t bank)
{
#if BOARD_SMK37
    uint32_t k;
    if (bank == DRUMBANK) {                     /* DRUMS: as 8 peças em cima, na cor de cada uma; piscam brancas ao bater */
        for (k = 0; k < 16u; k++) {
            if (k >= AURA_NDRUMS) { padled_set(k, 0, 0, 0); continue; }
            if (fm1_ms - drum_t[k] < 90u) padled_set(k, 255, 255, 255);
            else padled_set(k, (uint8_t)(DRUM_RGB[k][0] / 3u), (uint8_t)(DRUM_RGB[k][1] / 3u), (uint8_t)(DRUM_RGB[k][2] / 3u));
        }
        padled_flush();
        return;
    }
    if (bank == PADBANK) {                      /* PADS: a cor da família; o que toca, branco; o escolhido parado, a cor forte */
        for (k = 0; k < 16u; k++) {
            const uint8_t *c = PADFAM_RGB[AURA_PAD_FAM[k % AURA_NPADS] & 3];
            if (k >= AURA_NPADS) padled_set(k, 0, 0, 0);
            else if ((int32_t)k == pad_now) padled_set(k, 255, 255, 255);
            else if (k == set.pad) padled_set(k, c[0], c[1], c[2]);
            else padled_set(k, (uint8_t)(c[0] / 4u), (uint8_t)(c[1] / 4u), (uint8_t)(c[2] / 4u));
        }
        padled_flush();
        return;
    }
    for (k = 0; k < 16u; k++) {
        uint32_t i = bank == USERBANK ? UBASE + k : bank * 16u + k;
        if (!pre_ok(i) || (bank != USERBANK && i >= AURA_NPRESETS)) { padled_set(k, 0, 0, 0); continue; }
        { const uint8_t *c = FAM_RGB[pre_fam(i) & 7];
          if (i == pre_idx) padled_set(k, 255, 255, 255);
          else padled_set(k, (uint8_t)(c[0] / 4u), (uint8_t)(c[1] / 4u), (uint8_t)(c[2] / 4u)); }
    }
    padled_flush();
#else
    (void)bank;
#endif
}

/* banco PADS: uma tecla escolhe o tom; sem pad tocando, começa; no mesmo tom, para; em outro, cruza (o AURA Pad) */
static void pad_key(uint32_t note)
{
    uint32_t tom = note % 12u;
    if (pad_now < 0) { set.tom = (uint8_t)tom; aura_pad_set_tom((int32_t)tom); aura_pad_play(set.pad); }
    else if (tom == set.tom) aura_pad_stop();
    else { set.tom = (uint8_t)tom; aura_pad_set_tom((int32_t)tom); }
}
static void pad_button(uint32_t pad)             /* um pad: toca esse som (no tom atual); o mesmo de novo, para */
{
    if (pad >= AURA_NPADS) return;
    if ((int32_t)pad == pad_now) aura_pad_stop();
    else { set.pad = (uint8_t)pad; aura_pad_play((int32_t)pad); }
}

/* ---- as teclas e os pads: no laço e também enquanto a tela desenha (LCD_IDLE), para nada atrasar uma nota */
static uint32_t bank, dirty, t_change, in_prev, saved_t = 0x80000000u;
static int32_t pending_preset = -1;             /* um pad de preset batido durante um desenho: carrega no laço */
static int32_t pending_save = -1;               /* BT + pad no banco USER: guarda o som atual nesse lugar, no laço */
static uint8_t in_held[27];
#if BOARD_SMK37
static uint8_t in_ext[FM1_NKEY];
#endif
/* ---- ARP e CHORD: os do firmware de fábrica não rodam aqui (este firmware substitui o app inteiro), então são os do AURA.
 * ARP: as teclas seguradas tocam uma de cada vez, de baixo para cima, em semicolcheias a 120 BPM.
 * CHORD: cada tecla manda a tríade (a do campo harmônico de Dó maior) pelo USB; o baixo toca a fundamental;
 * com o ARP junto, a tríade entra no arpejo. Trocar um dos dois corta as notas que soam. */
static uint32_t arp_on, chord_on, arp_t, arp_toff, arp_vel = 100, arp_pos;
static uint8_t arp_list[12], arp_n, arp_cur = 255;
#define ARP_STEP 125u
#define ARP_GATE 95u
static const uint8_t TRIAD[12][2] = {{4, 7}, {4, 7}, {3, 7}, {4, 7}, {3, 7}, {4, 7}, {4, 7}, {4, 7}, {4, 7}, {3, 7}, {4, 7}, {3, 6}};
static void arp_add(uint32_t n)
{
    uint32_t i, j;
    if (n > 127u) return;
    for (i = 0; i < arp_n; i++) if (arp_list[i] == n) return;
    if (arp_n >= sizeof arp_list) return;
    for (i = 0; i < arp_n && arp_list[i] < n; i++) {}
    for (j = arp_n; j > i; j--) arp_list[j] = arp_list[j - 1u];
    arp_list[i] = (uint8_t)n; arp_n++;
}
static void arp_del(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < arp_n; i++) if (arp_list[i] == n) { for (; i + 1u < arp_n; i++) arp_list[i] = arp_list[i + 1u]; arp_n--; return; }
}
static void kn_on(uint32_t note, uint32_t vel)
{
    const uint8_t *t = TRIAD[note % 12u];
    if (arp_on) {
        if (!arp_n) arp_t = fm1_ms;
        arp_vel = vel; arp_add(note);
        if (chord_on) { arp_add(note + t[0]); arp_add(note + t[1]); }
        return;
    }
    key_note(1, note, vel);
    if (chord_on) { midi_send(0x90u | midi_out_ch(), (note + t[0]) & 127u, vel); midi_send(0x90u | midi_out_ch(), (note + t[1]) & 127u, vel); }
}
static void kn_off(uint32_t note)
{
    const uint8_t *t = TRIAD[note % 12u];
    if (arp_on) {
        arp_del(note);
        if (chord_on) { arp_del(note + t[0]); arp_del(note + t[1]); }
        return;
    }
    key_note(0, note, 0);
    if (chord_on) { midi_send(0x80u | midi_out_ch(), (note + t[0]) & 127u, 0); midi_send(0x80u | midi_out_ch(), (note + t[1]) & 127u, 0); }
}
static void arp_tick(void)
{
    if (!arp_on) return;
    if (arp_cur != 255u && (!arp_n || (int32_t)(fm1_ms - arp_toff) >= 0)) { key_note(0, arp_cur, 0); arp_cur = 255; }
    if (arp_n && (int32_t)(fm1_ms - arp_t) >= 0) {
        if (arp_cur != 255u) { key_note(0, arp_cur, 0); arp_cur = 255; }
        if (arp_pos >= arp_n) arp_pos = 0;
        arp_cur = arp_list[arp_pos++];
        key_note(1, arp_cur, arp_vel);
        arp_toff = fm1_ms + ARP_GATE;
        arp_t += ARP_STEP;
        if ((int32_t)(fm1_ms - arp_t) >= 0) arp_t = fm1_ms + ARP_STEP;   /* (atrasou muito: não faz rajada) */
    }
}
static void mode_cut(void)                      /* ARP/CHORD ligado ou desligado: corta o que soa */
{
    uint32_t k;
    mk_panic(); all_off();
    arp_n = 0; arp_cur = 255; arp_pos = 0;
    for (k = 0; k < 27u; k++) in_held[k] = 0;
#if BOARD_SMK37
    for (k = 0; k < FM1_NKEY; k++) in_ext[k] = 0;
#endif
    midi_send(0xB0u | midi_out_ch(), 123, 0);
}

static uint32_t btn_acc;                        /* botões apertados, ainda não tratados no laço */
static void pads_refresh(void);
static void input_poll(void)
{
    uint32_t keys = fm1_in.notes, down = keys & ~in_prev, up = in_prev & ~keys, k;
    uint32_t base = (uint32_t)(48 + 5 + 12 * (int8_t)set.oct);   /* tecla 0 do meio = Fá3; o Dó mais grave = Dó3 */
    int32_t e;
    in_prev = keys;
    for (k = 0; k < 27u; k++) {
#if BOARD_SMK37
        uint32_t vel = fm1_in.key_vel[SMK_KEY_F3 + k];
#else
        uint32_t vel = 100;
#endif
        if (down >> k & 1u) {
            if (bank == PADBANK) { in_held[k] = 0; pad_key(base + k); dirty = 1; t_change = fm1_ms; }
            else { in_held[k] = (uint8_t)(base + k); kn_on(in_held[k], vel ? vel : 100u); }
        }
        if (up >> k & 1u && in_held[k]) { kn_off(in_held[k]); in_held[k] = 0; }
    }
#if BOARD_SMK37
    while ((e = smk_extkey_take()) >= 0) {      /* as teclas de fora das 27: tecla << 8 | velocidade */
        uint32_t key = (uint32_t)e >> 8, vel = (uint32_t)e & 0x7Fu;
        if (key >= FM1_NKEY) continue;
        if (vel && bank == PADBANK) { pad_key(base + key - SMK_KEY_F3); dirty = 1; t_change = fm1_ms; }
        else if (vel) { if (in_ext[key]) kn_off(in_ext[key]); in_ext[key] = (uint8_t)(base + key - SMK_KEY_F3); kn_on(in_ext[key], vel); }
        else if (in_ext[key]) { kn_off(in_ext[key]); in_ext[key] = 0; }
    }
    {                                           /* < e >: o banco troca na hora, também durante um desenho, e os pads já mostram */
        uint32_t rl, pr = fm1_input_edges(&rl);
        btn_acc |= pr;
        if (btn_acc & (1u << BTN_LEFT)) { bank = (bank + NBANK - 1u) % NBANK; if (!idle_ok) pads_refresh(); }   /* (durante um desenho os pads esperam: */
        if (btn_acc & (1u << BTN_RIGHT)) { bank = (bank + 1u) % NBANK; if (!idle_ok) pads_refresh(); }  /* o LED divide o SPI com a tela) */
        btn_acc &= ~(1u << BTN_LEFT | 1u << BTN_RIGHT);
    }
    arp_tick();
    while ((e = smk_pad_take()) >= 0) {         /* pad: preset, ou o pad do AURA Pad, ou uma peça da bateria (ao bater) */
        uint32_t pad = ((uint32_t)e >> 8) & 15u, vel = (uint32_t)e & 0x7Fu, i = bank == USERBANK ? UBASE + pad : bank * 16u + pad;
        if (!vel) continue;
        if (bank == USERBANK && fm1_in.buttons >> BTN_SAVE & 1u) { pending_save = (int32_t)pad; continue; }   /* BT segurado + pad: guarda aqui */
        if (bank == DRUMBANK) { if (pad < AURA_NDRUMS) { aura_drum_hit(pad, vel); drum_t[pad] = fm1_ms; drum_last = pad; } }
        else if (bank == PADBANK) { pad_button(pad); dirty = 1; t_change = fm1_ms; }
        else if (bank == USERBANK ? pre_ok(i) : i < AURA_NPRESETS) pending_preset = (int32_t)i;
    }
#endif
}

/* uma impressão digital do que está na tela: muda quando qualquer parte muda (FNV-1a) */
static uint32_t hm(uint32_t h, uint32_t x) { return (h ^ x) * 16777619u; }
static uint32_t upr_gen;                        /* muda quando os presets do usuário mudam (pads e tela)*/
static uint32_t lit_bank = ~0u, lit_pre = ~0u;
static uint32_t vol_pct = 255, vol_t;           /* K1: a posição do knob em %, e quando mexeu (o visor mostra por 1,2 s) */
static void vol_watch(void)
{
#ifdef DINGHY_HOST
    uint32_t n = 2048u << 8, res = 0, bit = 1u << 20, pct;
#else
    uint32_t n = (uint32_t)master_q12 << 8, res = 0, bit = 1u << 20, pct;
#endif   /* k10 = raiz de master_q12 * 256 */
    while (bit > n) bit >>= 2;
    while (bit) { if (n >= res + bit) { n -= res + bit; res = (res >> 1) + bit; } else res >>= 1; bit >>= 2; }
    pct = res * 100u / 1023u; if (pct > 100u) pct = 100u;
    if (vol_pct == 255u) { vol_pct = pct; return; }
    if (fm1_ms > 1500u && (pct > vol_pct + 1u || pct + 1u < vol_pct)) { vol_pct = pct; vol_t = fm1_ms; }
}
static void pads_refresh(void)                  /* acende os pads só quando mudou o banco ou o que eles mostram */
{
    uint32_t lp = hm(hm(hm(hm(2166136261u, pre_idx), (uint32_t)(pad_now + 1)), set.pad), upr_gen), j;   /* (o pad tocando e o escolhido também acendem) */
    for (j = 0; j < AURA_NDRUMS; j++) if (fm1_ms - drum_t[j] < 90u) lp = hm(lp, j + 1u);   /* (e a peça que acabou de bater) */
    if (lit_bank != bank || lit_pre != lp) { lit_bank = bank; lit_pre = lp; pads_light(bank); }
}
#include "aura_editor.h"

static void app_main(void)
{
    uint32_t k, page = 0, seen_gen = ~0u;
    uint32_t drawn_page = ~0u, drawn_scr = ~0u, drawn_flt = ~0u, drawn_bot = ~0u, drawn_glob = ~0u, t_draw = 0;
#if BOARD_SMK37
    smk_pw_t wheel = {0};
    int32_t fader_last[4] = {-1, -1, -1, -1}, fader_live[4] = {0, 0, 0, 0}, mod_rest = -1, mod_span = 300;
#ifndef DINGHY_HOST
    int32_t ped_rest = -1, ped_down = 0;
#endif
    smk_pad_events = 1;                         /* os pads escolhem presets, não tocam notas */
#endif
    set_load();
    user_load();
    midi_ch = set.ch;
    aura_init();
    load_preset(set.preset);
    bank = pre_idx >= UBASE ? USERBANK : pre_idx / 16u;
    aura_pad_set_tom(set.tom);
    ui_init();
    lcd_fill(0, 0, 240, 240, UI_BG);
    ui_wood();
    ui_brand();

    for (;;) {
        uint32_t b, rel;
        int32_t oct = (int8_t)set.oct, e;
        if (backup_poll()) { platform_poll(); continue; }   /* uma restauração do instalador: nada mais roda */
        editor_poll();                          /* o editor no navegador (aura_editor.h) */
        platform_poll();

        input_poll();
        if (pending_preset >= 0) { load_preset((uint32_t)pending_preset); pending_preset = -1; dirty = 1; t_change = fm1_ms; }
        if (pending_save >= 0) {
            upr_gen++;                /* guarda o som que está tocando (com as mudanças) num lugar do usuário */
            uint32_t u = (uint32_t)pending_save, n;
            const char *nm = pre_name(pre_idx);
            pending_save = -1;
            upr.p[u] = cur; upr.used[u] = 1;
            for (n = 0; n < UNAME && nm[n]; n++) upr.name[u][n] = nm[n];
            upr.name[u][n] = 0;
            all_off();
            user_save();
            pre_idx = UBASE + u; edited = 0; dirty = 1; t_change = fm1_ms;
            ui_param = 255; saved_t = fm1_ms;
        }
#if BOARD_SMK37
        /* rodas e pedal */
        {
            int32_t w = smk_pw_bend(&wheel, fm1_in.wheel[0], fm1_ms);   /* 1/4096 semitom, +-2 */
            int32_t mb = midi_bend, oct16;
            if (w < 0) w *= 6;                  /* o app: -12 semitons para baixo */
            oct16 = w * 65536 / (12 * 4096) + (mb >= 0 ? mb * 2 * 65536 / (12 * 8192) : mb * 12 * 65536 / (12 * 8192));
            aura_bend16 = oct16;
        }
        {
            int32_t m = fm1_in.wheel[1], dm;
            if (mod_rest < 0 && fm1_ms > 300u) mod_rest = m;
            dm = mod_rest < 0 ? 0 : m - mod_rest; if (dm < 0) dm = -dm;
            if (dm > mod_span) mod_span = dm;
            dm = dm < 16 ? 0 : (dm - 16) * 127 / (mod_span - 16 > 1 ? mod_span - 16 : 1);
            aura_mod = (int32_t)(midi_mod > (uint32_t)dm ? midi_mod : (uint32_t)dm);
        }
#ifndef DINGHY_HOST
        {
            int32_t pv = fm1_in.pedal, pd;
            if (ped_rest < 0 && fm1_ms > 300u) ped_rest = pv;
            pd = ped_rest < 0 ? 0 : pv - ped_rest; if (pd < 0) pd = -pd;
            if (!ped_down && pd > 300) { ped_down = 1; mk_pedal(1); }
            else if (ped_down && pd < 150) { ped_down = 0; mk_pedal(0); }
        }
#endif
        /* faders: ADSR, assumem quando passam pelo valor do preset (de novo a cada troca de preset) */
        if (seen_gen != preset_gen) { seen_gen = preset_gen; fader_live[0] = fader_live[1] = fader_live[2] = fader_live[3] = 0; }
        for (k = 0; k < 4u; k++) {
            int32_t v = fm1_in.fader[k] * 1000 / 127, now = pr_get(PR_A + k);
            if (fader_last[k] < 0 || fm1_ms < 500u) { fader_last[k] = v; continue; }
            if (v == fader_last[k]) continue;
            if (!fader_live[k] && ((fader_last[k] <= now && v >= now) || (fader_last[k] >= now && v <= now) || (v - now < 25 && now - v < 25)))
                fader_live[k] = 1;
            fader_last[k] = v;
            if (fader_live[k]) pr_set(PR_A + k, v);
            else { ui_param = PR_A + k; ui_param_t = fm1_ms; }
        }
#endif
        aura_vol15 = midi_vol_q15();

        /* botões */
        input_poll();                           /* (os botões < e > e as teclas) */
#if !BOARD_SMK37
        btn_acc |= fm1_input_edges(&rel);
#endif
        b = btn_acc; btn_acc = 0; (void)rel;
        if (b & (1u << BTN_OCT_DOWN) && oct > -2) { set.oct = (uint8_t)(oct - 1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && oct < 2) { set.oct = (uint8_t)(oct + 1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_HOME)) {             /* pânico: o baixo para já; manda "todas as notas desligadas" pelo USB também */
            mk_panic(); all_off();
            midi_send(0xB0u | midi_out_ch(), 123, 0);
            for (k = 0; k < 27u; k++) in_held[k] = 0;
#if BOARD_SMK37
            for (k = 0; k < FM1_NKEY; k++) in_ext[k] = 0;
#endif
        }
        if (b & (1u << BTN_GLO)) page ^= 1u;
        if (b & (1u << BTN_ARP)) { arp_on ^= 1u; mode_cut(); }
        if (b & (1u << BTN_ENV)) { chord_on ^= 1u; mode_cut(); }
        /* knobs, na ordem da tela: K2 CUTOFF, K3 RESSON., K4 ENV AMT, K5 DRIVE, K6 SUB, K7 GLIDE, K8 preset (K1 é o volume) */
        {
            int32_t d_cut = fm1_enc_take(ENC_SELECT), d_res = fm1_enc_take(ENC_ALGORITHM), d_env = fm1_enc_take(ENC_PRESETS);
            int32_t d_drv = fm1_enc_take(ENC_KNOB1), d_sub = fm1_enc_take(ENC_KNOB2), d_gl = fm1_enc_take(ENC_KNOB3), d_pre = fm1_enc_take(ENC_KNOB4);
            if (page == 1u) {                   /* GLOBAL: K5 escolhe o canal MIDI */
                if (d_drv) { int32_t c = (int32_t)set.ch + d_drv; set.ch = (uint8_t)(c < 0 ? 0 : c > 16 ? 16 : c);
                    midi_ch = set.ch; dirty = 1; t_change = fm1_ms; drawn_page = ~0u; }
            } else {
                pr_turn(PR_CUT, d_cut); pr_turn(PR_RES, d_res); pr_turn(PR_ENV, d_env); pr_turn(PR_DRV, d_drv);
                if (bank == DRUMBANK) {         /* DRUMS: K6 volume da bateria */
                    if (d_sub) { int32_t v = (int32_t)set.drumvol + d_sub * 2; set.drumvol = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v); dirty = 1; t_change = fm1_ms; }
                } else if (bank == PADBANK) {   /* PADS: K6 volume do pad, K7 tom */
                    if (d_sub) { int32_t v = (int32_t)set.padvol + d_sub * 2; set.padvol = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v); dirty = 1; t_change = fm1_ms; }
                    if (d_gl) { set.tom = (uint8_t)((((int32_t)set.tom + d_gl) % 12 + 12) % 12); aura_pad_set_tom(set.tom); dirty = 1; t_change = fm1_ms; }
                } else {
                    pr_turn(PR_SUB, d_sub); pr_turn(PR_GLIDE, d_gl);
                }
            }
            if (d_pre) {
                uint32_t i = pre_idx;
                e = d_pre;
                while (e > 0) { i = pre_step(i, 1); e--; }
                while (e < 0) { i = pre_step(i, -1); e++; }
                load_preset(i); if (bank <= USERBANK) bank = pre_idx >= UBASE ? USERBANK : pre_idx / 16u; dirty = 1; t_change = fm1_ms;
            }
        }
        aura_pad_vol = (int32_t)set.padvol * 65536 / 100;
        aura_drum_vol = (int32_t)set.drumvol * 65536 / 100;
        if (set.preset != pre_idx) { set.preset = (uint8_t)pre_idx; dirty = 1; t_change = fm1_ms; }

        midi_poll(0);
        if (patch_dirty) { patch_dirty = 0; aura_prepare(&cur); }

        /* luzes */
        fm1_led_key(BTN_OCT_DOWN, oct < 0);
        fm1_led_key(BTN_OCT_UP, oct > 0);
        fm1_led_key(BTN_GLO, page == 1u);
        fm1_led_key(BTN_ARP, arp_on);
        fm1_led_key(BTN_ENV, chord_on);
        pads_refresh();
        vol_watch();

        /* tela: só o que mudou, no máximo a cada 40 ms (os knobs desenhados custam alguns ms) */
        if (fm1_ms - t_draw >= 40u) {
            uint32_t showp = (ui_param < PR_N && fm1_ms - ui_param_t < 1200u) ? ui_param : 255u, h;
            if (fm1_ms - vol_t < 1200u && vol_t && (showp == 255u || vol_t >= ui_param_t)) showp = 254u;   /* K1: VOLUME xx% */
            char fl[32];
            t_draw = fm1_ms;
            idle_ok = 1;                        /* (MIDI que chega enquanto desenha é lido no meio: LCD_IDLE) */
            if (showp == 254u) { char *p = ui_put(fl, "VOLUME "); p = ui_u(p, vol_pct); *p++ = '%'; *p = 0; }
            else if (showp != 255u) {           /* o visor mostra o controle mexido, em âmbar, como o app */
                char *p = ui_put(fl, PR_NAME[showp]), v[16];
                int32_t x = *pr_ptr(showp);
                *p++ = ' ';
                if (showp == PR_CUT) ui_hz(v, x);
                else if (showp == PR_ENV) ui_oit(v, x);
                else if (showp == PR_GLIDE || showp == PR_A || showp == PR_D || showp == PR_R) ui_ms(v, x);
                else ui_pct(v, x);
                ui_put(p, v);
            }
            h = hm(hm(hm(hm(hm(hm(hm(hm(hm(hm(2166136261u, pre_idx), edited), bank), (uint32_t)(oct + 2)), showp), showp == 254u ? vol_pct : showp != 255u ? (uint32_t)pr_get(showp) : 0u),
                   (uint32_t)(pad_now + 1)), set.tom), upr_gen), fm1_ms - saved_t < 2000u);
            if (h != drawn_scr) {
                char l2[40], *p;
                drawn_scr = h;
                if (bank == DRUMBANK) {
                    p = ui_put(l2, "DRUMS   WORSHIP KIT");
                    if (pad_now >= 0) { p = ui_put(p, "  PAD "); ui_put(p, UI_NOTE[set.tom % 12u]); }
                } else if (bank == PADBANK) {
                    p = ui_put(l2, "PADS   TOM "); p = ui_put(p, UI_NOTE[set.tom % 12u]);
                    ui_put(p, pad_now >= 0 ? "   TOCANDO" : "   PARADO");
                } else if (fm1_ms - saved_t < 2000u) {
                    ui_put(l2, "GUARDADO NO USER");
                } else {
                    p = ui_put(l2, "OCT "); *p++ = oct < 0 ? '-' : '+'; *p++ = (char)('0' + (oct < 0 ? -oct : oct));
                    if (bank == USERBANK) p = ui_put(p, "  BANCO USER");
                    else { p = ui_put(p, "  BANCO "); p = ui_u(p, bank + 1u); p = ui_put(p, "/"); p = ui_u(p, NBANK); }
                    if (pad_now >= 0) { p = ui_put(p, "  PAD "); ui_put(p, UI_NOTE[set.tom % 12u]); }
                }
                {
                    char num[4];
                    uint32_t nn = (pre_idx >= UBASE ? pre_idx - UBASE : pre_idx) + 1u;
                    if (pre_idx >= UBASE) { num[0] = 'U'; if (nn < 10u) { num[1] = (char)('0' + nn); num[2] = 0; } else { num[1] = '1'; num[2] = (char)('0' + nn - 10u); num[3] = 0; } }
                    else { num[0] = (char)('0' + nn / 10u); num[1] = (char)('0' + nn % 10u); num[2] = 0; }
                    ui_screen(num, pre_name(pre_idx), cur.wave, edited, showp != 255u ? fl : 0, l2);
                }
            }
            if (page != drawn_page) { drawn_page = page; drawn_flt = drawn_bot = drawn_glob = ~0u; }
            if (page == 0u) {
                uint32_t pc = (uint32_t)pr_get(PR_CUT), prs = (uint32_t)pr_get(PR_RES), pe = (uint32_t)pr_get(PR_ENV), pdv = (uint32_t)pr_get(PR_DRV);
                uint32_t ps = (uint32_t)pr_get(PR_SUB), pg = (uint32_t)pr_get(PR_GLIDE), pa = (uint32_t)pr_get(PR_A), pd = (uint32_t)pr_get(PR_D);
                uint32_t pss = (uint32_t)pr_get(PR_S), pr = (uint32_t)pr_get(PR_R);
                h = hm(hm(hm(hm(hm(hm(2166136261u, pc), prs), pe), pdv), (uint32_t)cur.cut), (uint32_t)cur.fenv);
                if (h != drawn_flt) { drawn_flt = h; ui_filter(&cur, (int32_t)pc, (int32_t)prs, (int32_t)pe, (int32_t)pdv); }
                if (bank == DRUMBANK) {
                    h = hm(hm(hm(2166136261u, 1u), set.drumvol), drum_last);
                    if (h != drawn_bot) { drawn_bot = h; ui_bottom_drums(set.drumvol, drum_last < AURA_NDRUMS ? AURA_DRUM_NAMES[drum_last] : "WORSHIP KIT"); }
                } else if (bank == PADBANK) {
                    h = hm(hm(hm(hm(hm(2166136261u, 2u), set.padvol), set.tom), set.pad), (uint32_t)(pad_now + 1));
                    if (h != drawn_bot) { drawn_bot = h; ui_bottom_pads(set.padvol, set.tom, AURA_PAD_NAMES[pad_now >= 0 ? (uint32_t)pad_now : set.pad], pad_now >= 0); }
                } else {
                    h = hm(hm(hm(hm(hm(hm(hm(hm(2166136261u, 3u), ps), pg), pa), pd), pss), pr), (uint32_t)cur.glide);
                    if (h != drawn_bot) { drawn_bot = h; ui_bottom(&cur, (int32_t)ps, (int32_t)pg, (int32_t)pa, (int32_t)pd, (int32_t)pss, (int32_t)pr); }
                }
            } else {
                h = hm(hm(2166136261u, set.ch), load_pct);
                if (h != drawn_glob) { drawn_glob = h; ui_global(set.ch, load_pct, APP_VER); lcd_fill(6, 220, 228, 20, UI_BG); }
            }
            idle_ok = 0;
        }

        if (dirty && !AV.gate && AV.amp == 0 && aura_pads_quiet() && aura_drums_quiet() && fm1_ms - t_change > 2000u) {   /* guarda 2 s
                                                 * depois, com tudo em silêncio: gravar para o áudio por ~50 ms */
            settings_save(&set, sizeof set);
            dirty = 0;
        }
    }
}
