/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth para o M-Vave SMK-37 Pro: o motor de som do AURA Synth (aura_dsp.h) tocando sozinho no teclado,
 * sem computador. © 2026 Thiago R. Galvão (Ledix Plugins). Feito sobre o Dinghy (zvenson), a plataforma do Felucca
 * (Leo Kuroshita, Hügelton Instruments) e do SLOOP (isod89), com a camada do SMK-37 de genkigenki: veja LICENSING.md.
 *
 *   teclas          tocam o AURA (monofônico, com velocidade, legato e glide como no app); saem também por USB-MIDI
 *   pads 1..16      escolhem o preset do banco (36 presets de fábrica em 3 bancos); a cor diz a família
 *   < >             banco anterior / próximo
 *   K1              volume geral
 *   K2 K3 K4        SUB, GLIDE, preset anterior/próximo
 *   K5..K8          CORTE, RESSONÂNCIA, ENVELOPE (do filtro), DRIVE
 *   faders 1..4     ATAQUE, DECAIMENTO, SUSTENTAÇÃO, SOLTURA (pegam o valor quando passam por ele)
 *   rodas           pitch bend (+2 / -12 semitons, como o app) e modulação (vibrato)
 *   pedal           sustentação
 *   OCT- OCT+       oitava do teclado
 *   PATCH           pânico: corta qualquer nota presa
 *   GLOBE           página GLOBAL: K5 canal MIDI, mostra o uso do processador e a versão
 *   USB-MIDI        notas, bend, modulação, sustain, CC 7 (volume), program change (preset), CC 74/71/5/73/75/72 */
#include <stdint.h>
#define APP_NAME "AURA SYNTH"
#define STORE_MAGIC 0x41525541u                 /* "AURA" */
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif
#include "aura_dsp.h"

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

/* ---- o preset em uso (uma cópia que os knobs mudam) */
static aura_patch_t cur;
static uint32_t pre_idx, edited, patch_dirty;
static uint32_t ui_param = 255, ui_param_t;     /* o último controle mexido (mostrado por 1,5 s) */

enum { PR_CUT, PR_RES, PR_ENV, PR_DRV, PR_SUB, PR_GLIDE, PR_A, PR_D, PR_S, PR_R, PR_N };
static const char *const PR_NAME[PR_N] = {"CORTE", "RESSONANCIA", "ENVELOPE", "DRIVE", "SUB", "GLIDE",
                                          "ATAQUE", "DECAIMENTO", "SUSTENTACAO", "SOLTURA"};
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
    pr_range(p, &lo, &hi);
    if (p == PR_A || p == PR_D || p == PR_R || p == PR_GLIDE) {   /* a curva: posição = raiz de (v - lo) / faixa */
        uint32_t n = (uint32_t)(v - lo) / (uint32_t)((hi - lo) / 1000) * 1000u, res = 0, bit = 1u << 30;   /* x 1e6 */
        while (bit > n) bit >>= 2;
        while (bit) { if (n >= res + bit) { n -= res + bit; res = (res >> 1) + bit; } else res >>= 1; bit >>= 2; }
        return res > 1000u ? 1000 : (int32_t)res;
    }
    return (int32_t)((uint32_t)(v - lo) / (uint32_t)((hi - lo) / 1000 > 0 ? (hi - lo) / 1000 : 1));
}
static void pr_set(uint32_t p, int32_t pos)
{
    int32_t lo, hi, span;
    pos = pos < 0 ? 0 : pos > 1000 ? 1000 : pos;
    pr_range(p, &lo, &hi);
    span = hi - lo;
    if (p == PR_A || p == PR_D || p == PR_R || p == PR_GLIDE)
        *pr_ptr(p) = lo + (span / 1000) * pos / 1000 * pos;          /* pos^2 */
    else
        *pr_ptr(p) = lo + (span / 1000) * pos;
    edited = 1; patch_dirty = 1;
    ui_param = p; ui_param_t = fm1_ms;
}
static void pr_turn(uint32_t p, int32_t det) { if (det) pr_set(p, pr_get(p) + det * 10); }

static void load_preset(uint32_t i)
{
    pre_idx = i % AURA_NPRESETS;
    cur = AURA_FACTORY[pre_idx];
    edited = 0; patch_dirty = 1;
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
static void midi_program(uint32_t n) { load_preset(n); }

/* ---- o que fica guardado */
#define SET_VER 1u
static struct { uint8_t ver, oct, ch, preset; } set = {SET_VER, 0, 0, 0};
static void set_load(void)
{
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) { set.ver = SET_VER; set.oct = 0; set.ch = 0; set.preset = 0; }
    if ((int8_t)set.oct < -2 || (int8_t)set.oct > 2) set.oct = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.preset >= AURA_NPRESETS) set.preset = 0;
}

/* ---- cores (âmbar do AURA, uma cor por família) */
#define C_AMBER RGB(255, 171, 46)
#define C_MUTED RGB(120, 120, 120)
#define C_TXT RGB(210, 210, 210)
static const uint8_t FAM_RGB[8][3] = {
    {255, 140, 20}, {40, 90, 255}, {255, 30, 20}, {150, 40, 255}, {20, 200, 60}, {0, 200, 200}, {255, 220, 0}, {255, 60, 160},
};
#define NBANK ((AURA_NPRESETS + 15u) / 16u)

static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}

static void draw_head(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 8, 240, &FONT_L, "AURA", C_AMBER, 1);
    draw_text_box(0, 42, 240, &FONT_S, "SYNTH   LEDIX PLUGINS", C_MUTED, 1);
}
static void draw_preset(void)
{
    char s[40], *p;
    const char *nm = AURA_NAMES[pre_idx];
    lcd_fill(0, 70, 240, 66, C_BLACK);
    if (text_w(&FONT_L, nm) <= 236) draw_text_box(0, 72, 240, &FONT_L, nm, C_WHITE, 1);
    else draw_text_box(0, 80, 240, &FONT_S, nm, C_WHITE, 1);
    p = put_u(s, pre_idx + 1u); p = put(p, "/"); p = put_u(p, AURA_NPRESETS); p = put(p, "  ");
    p = put(p, AURA_FAMILIES[AURA_FACTORY[pre_idx].fam % AURA_NFAMILIES]);
    if (edited) put(p, "  *");
    draw_text_box(0, 112, 240, &FONT_S, s, C_AMBER, 1);
}
static void draw_bank(uint32_t bank)            /* os 16 pads do banco: 2 fileiras de 8, o preset atual aceso */
{
    uint32_t k;
    char s[24], *p;
    cv_begin(240, 64, C_BLACK);
    for (k = 0; k < 16u; k++) {
        uint32_t i = bank * 16u + k, x = 8u + (k & 7u) * 28u, y = (k >> 3) * 26u;
        if (i >= AURA_NPRESETS) { cv_rect((int32_t)x, (int32_t)y, 24, 22, RGB(20, 20, 20)); continue; }
        { const uint8_t *c = FAM_RGB[AURA_FACTORY[i].fam & 7]; uint32_t on = i == pre_idx;
          cv_rect((int32_t)x, (int32_t)y, 24, 22, on ? C_WHITE : RGB(c[0] / 3u, c[1] / 3u, c[2] / 3u)); }
    }
    p = put(s, "BANCO "); p = put_u(p, bank + 1u); p = put(p, "/"); put_u(p, NBANK);
    cv_text(8, 52 - 16 + 14, &FONT_S, s, C_MUTED);
    cv_blit(0, 142);
}
static void draw_param(uint32_t p)              /* o controle mexido: nome e uma barra */
{
    int32_t pos = pr_get(p);
    cv_begin(240, 64, C_BLACK);
    cv_text(8, 4, &FONT_S, PR_NAME[p], C_AMBER);
    cv_rect(8, 30, 224, 18, RGB(40, 40, 40));
    cv_rect(8, 30, pos * 224 / 1000, 18, C_AMBER);
    cv_blit(0, 142);
}
static void draw_status(int32_t oct, uint32_t ch, uint32_t load)
{
    char s[40], *p = put(s, "OCT ");
    *p++ = oct < 0 ? '-' : '+';
    *p++ = (char)('0' + (oct < 0 ? -oct : oct));
    p = put(p, "  MIDI ");
    if (ch) { p = put(p, "CH "); p = put_u(p, ch); } else p = put(p, "OMNI");
    p = put(p, "  CPU "); p = put_u(p, load); put(p, "%");
    draw_text_box(0, 214, 240, &FONT_S, s, C_MUTED, 1);
}
static void draw_global(void)
{
    char s[40], *p;
    lcd_fill(0, 70, 240, 140, C_BLACK);
    draw_text_box(0, 72, 240, &FONT_S, "GLOBAL", C_AMBER, 1);
    p = put(s, "K5  CANAL MIDI  ");
    if (set.ch) put_u(p, set.ch); else put(p, "OMNI");
    draw_text_box(0, 100, 240, &FONT_S, s, C_TXT, 1);
    p = put(s, "PROCESSADOR  "); p = put_u(p, load_pct); put(p, "%");
    draw_text_box(0, 124, 240, &FONT_S, s, C_TXT, 1);
    draw_text_box(0, 148, 240, &FONT_S, "VERSAO " APP_VER, C_TXT, 1);
    draw_text_box(0, 180, 240, &FONT_S, "GLOBE = VOLTAR", C_MUTED, 1);
}

static void pads_light(uint32_t bank)
{
#if BOARD_SMK37
    uint32_t k;
    for (k = 0; k < 16u; k++) {
        uint32_t i = bank * 16u + k;
        if (i >= AURA_NPRESETS) { padled_set(k, 0, 0, 0); continue; }
        { const uint8_t *c = FAM_RGB[AURA_FACTORY[i].fam & 7];
          if (i == pre_idx) padled_set(k, 255, 255, 255);
          else padled_set(k, (uint8_t)(c[0] / 10u), (uint8_t)(c[1] / 10u), (uint8_t)(c[2] / 10u)); }
    }
    padled_flush();
#else
    (void)bank;
#endif
}

static void app_main(void)
{
    uint32_t prev = 0, k, t_change = 0, dirty = 0, page = 0, bank, drawn_preset = ~0u, drawn_edit = ~0u, drawn_bank = ~0u;
    uint32_t drawn_status = ~0u, drawn_page = ~0u, drawn_param = ~0u, drawn_param_pos = ~0u, lit_bank = ~0u, lit_pre = ~0u;
    uint8_t held[27] = {0};
#if BOARD_SMK37
    uint8_t ext_note[FM1_NKEY] = {0};
    smk_pw_t wheel = {0};
    int32_t fader_last[4] = {-1, -1, -1, -1}, fader_live[4] = {0, 0, 0, 0}, mod_rest = -1, mod_span = 300;
#ifndef DINGHY_HOST
    int32_t ped_rest = -1, ped_down = 0;
#endif
    smk_pad_events = 1;                         /* os pads escolhem presets, não tocam notas */
#endif
    set_load();
    midi_ch = set.ch;
    aura_init();
    load_preset(set.preset);
    bank = pre_idx / 16u;
    draw_head();

    for (;;) {
        uint32_t keys, down, up, b, rel, st;
        int32_t oct = (int8_t)set.oct, e;
        uint32_t base = (uint32_t)(48 + 5 + 12 * oct);   /* tecla 0 do meio = Fá3 (as 27 do FM-1); o Dó mais grave = Dó3 */
        platform_poll();

        /* teclas */
        keys = fm1_in.notes;
        down = keys & ~prev; up = prev & ~keys; prev = keys;
        for (k = 0; k < 27u; k++) {
#if BOARD_SMK37
            uint32_t vel = fm1_in.key_vel[SMK_KEY_F3 + k];
#else
            uint32_t vel = 100;
#endif
            if (down >> k & 1u) { held[k] = (uint8_t)(base + k); key_note(1, held[k], vel ? vel : 100u); }
            if (up >> k & 1u) key_note(0, held[k], 0);
        }
#if BOARD_SMK37
        while ((e = smk_extkey_take()) >= 0) {  /* as teclas de fora das 27: tecla << 8 | velocidade */
            uint32_t key = (uint32_t)e >> 8, vel = (uint32_t)e & 0x7Fu;
            if (key >= FM1_NKEY) continue;
            if (vel) { ext_note[key] = (uint8_t)(base + key - SMK_KEY_F3); key_note(1, ext_note[key], vel); }
            else if (ext_note[key]) { key_note(0, ext_note[key], 0); ext_note[key] = 0; }
        }
        while ((e = smk_pad_take()) >= 0) {     /* pad: escolhe o preset (só ao bater, não ao soltar) */
            uint32_t pad = ((uint32_t)e >> 8) & 15u, vel = (uint32_t)e & 0x7Fu, i = bank * 16u + pad;
            if (vel && i < AURA_NPRESETS) { load_preset(i); dirty = 1; t_change = fm1_ms; }
        }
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
        /* faders: ADSR, assumem quando passam pelo valor do preset */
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
        b = fm1_input_edges(&rel);
        if (b & (1u << BTN_OCT_DOWN) && oct > -2) { set.oct = (uint8_t)(oct - 1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && oct < 2) { set.oct = (uint8_t)(oct + 1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_HOME)) { uint32_t n; for (n = 0; n < 128u; n++) mk_note(0, n, 0); mk_panic(); all_off(); }
        if (b & (1u << BTN_GLO)) page ^= 1u;
#if BOARD_SMK37
        if (b & (1u << BTN_LEFT)) bank = (bank + NBANK - 1u) % NBANK;
        if (b & (1u << BTN_RIGHT)) bank = (bank + 1u) % NBANK;
#endif
        /* knobs */
        if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
            int32_t i = (int32_t)pre_idx + e;
            while (i < 0) i += AURA_NPRESETS;
            load_preset((uint32_t)i % AURA_NPRESETS); bank = pre_idx / 16u; dirty = 1; t_change = fm1_ms;
        }
        pr_turn(PR_SUB, fm1_enc_take(ENC_SELECT));
        pr_turn(PR_GLIDE, fm1_enc_take(ENC_ALGORITHM));
        if (page == 1u) {
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { int32_t c = (int32_t)set.ch + e; set.ch = (uint8_t)(c < 0 ? 0 : c > 16 ? 16 : c);
                midi_ch = set.ch; dirty = 1; t_change = fm1_ms; drawn_page = ~0u; }
        } else {
            pr_turn(PR_CUT, fm1_enc_take(ENC_KNOB1));
            pr_turn(PR_RES, fm1_enc_take(ENC_KNOB2));
            pr_turn(PR_ENV, fm1_enc_take(ENC_KNOB3));
            pr_turn(PR_DRV, fm1_enc_take(ENC_KNOB4));
        }
        if (set.preset != pre_idx) { set.preset = (uint8_t)pre_idx; dirty = 1; t_change = fm1_ms; }

        midi_poll(0);
        if (patch_dirty) { patch_dirty = 0; aura_prepare(&cur); }

        /* luzes */
        fm1_led_key(BTN_OCT_DOWN, oct < 0);
        fm1_led_key(BTN_OCT_UP, oct > 0);
        fm1_led_key(BTN_GLO, page == 1u);
        if (lit_bank != bank || lit_pre != pre_idx) { lit_bank = bank; lit_pre = pre_idx; pads_light(bank); }

        /* tela: só o que mudou */
        if (page != drawn_page) {
            drawn_page = page;
            if (page == 1u) draw_global();
            else { lcd_fill(0, 70, 240, 140, C_BLACK); drawn_preset = drawn_edit = drawn_bank = drawn_param = ~0u; }
        }
        if (page == 0u) {
            uint32_t showp = (ui_param < PR_N && fm1_ms - ui_param_t < 1500u) ? ui_param : 255u;
            if (pre_idx != drawn_preset || edited != drawn_edit) { drawn_preset = pre_idx; drawn_edit = edited; draw_preset(); drawn_bank = ~0u; }
            if (showp != 255u) {
                uint32_t pos = (uint32_t)pr_get(showp);
                if (showp != drawn_param || pos / 4u != drawn_param_pos) { drawn_param = showp; drawn_param_pos = pos / 4u; draw_param(showp); drawn_bank = ~0u; }
            } else if (bank != drawn_bank || drawn_param != 255u) { drawn_bank = bank; drawn_param = 255u; draw_bank(bank); }
        }
        if ((st = (uint32_t)(oct + 2) | (uint32_t)set.ch << 4 | (load_pct / 5u) << 9) != drawn_status) {
            drawn_status = st; draw_status(oct, set.ch, load_pct);
            if (page == 1u) drawn_page = ~0u;
        }

        if (dirty && !AV.gate && AV.amp == 0 && fm1_ms - t_change > 2000u) {   /* guarda 2 s depois, em silêncio */
            settings_save(&set, sizeof set);
            dirty = 0;
        }
    }
}
