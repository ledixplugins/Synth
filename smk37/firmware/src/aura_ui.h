/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: a tela no visual do app (painel grafite com laterais de madeira, o visor preto com o texto
 * ciano, os knobs prateados com o valor em âmbar). © 2026 Thiago R. Galvão (Ledix Plugins).
 * Usa só o que o gfx.c dá (cv_begin, cv_pset, cv_rect, cv_line, cv_blit, lcd_fill, as fontes) e lê o próprio canvas
 * para misturar o texto com o fundo: tests/aura_ui_test.c desenha estas mesmas funções numa imagem no computador.
 *
 *   0..37    AURA  SYNTH (a marca, como no app)
 *   40..93   o visor: a onda do OSC 1, "01 WORSHIP SYNTH BASS"; embaixo oitava e banco; ao girar um knob, o nome
 *            e o valor em âmbar (como o app faz)
 *   96..167  filtro: CUTOFF, RESSON, ENV (quantidade do envelope), DRIVE (K5..K8)
 *   170..239 SUB, GLIDE (K2, K3) e o desenho do envelope de volume (faders 1..4) */
#pragma once

#define UI_BG RGB(30, 32, 36)                   /* o grafite do painel */
#define UI_LINE RGB(58, 61, 67)
#define UI_LABEL RGB(214, 216, 220)
#define UI_SOFT RGB(140, 144, 150)
#define UI_AMBER RGB(255, 171, 46)
#define UI_OLED RGB(127, 233, 255)              /* --oled do app */
#define UI_OLED_DIM RGB(70, 140, 160)
#define UI_SCREEN RGB(4, 5, 6)

static uint16_t ui_get(int32_t x, int32_t y)
{
    if ((uint32_t)x >= cv_w || (uint32_t)y >= cv_h) return 0;
    return swap16(cv_px[(uint32_t)y * cv_w + (uint32_t)x]);
}
static uint16_t ui_mix(uint16_t a, uint16_t b, uint32_t t)   /* a -> b, t de 0 a 15 (sem divisão: desenhar é rápido) */
{
    uint32_t u = t + (t >> 3), v = 16u - u;     /* 0..15 -> 0..16 */
    uint32_t r = ((a >> 11) * v + (b >> 11) * u) >> 4;
    uint32_t g = (((a >> 5) & 63u) * v + ((b >> 5) & 63u) * u) >> 4;
    uint32_t bl = ((a & 31u) * v + (b & 31u) * u) >> 4;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
/* texto misturado com o que já está no canvas (o cv_text do gfx.c só mistura com o preto) */
static int32_t ui_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), gx, gy, w = f->bw[gi], bpr = (w + 1u) / 2u;
        const uint8_t *gd = f->data + f->off[gi];
        for (gy = 0; gy < f->h; gy++)
            for (gx = 0; gx < w; gx++) {
                uint32_t v = gd[gy * bpr + gx / 2u];
                int32_t px = x - f->pad + (int32_t)gx, py = y + (int32_t)gy;
                v = (gx & 1u) ? (v & 15u) : (v >> 4);
                if (v) cv_pset(px, py, ui_mix(ui_get(px, py), c, v));
            }
        x += f->adv[gi];
    }
    return x;
}
static void ui_text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* centrado em cx */
{
    ui_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* um disco com degradê vertical e borda suave (os knobs prateados do app) */
static void ui_disc(int32_t cx, int32_t cy, int32_t r, uint16_t top, uint16_t bot, uint16_t edge)
{
    int32_t x, y, r2 = r * r, ri2 = (r - 1) * (r - 1);
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            int32_t d = x * x + y * y;
            uint16_t c = ui_mix(top, bot, (uint32_t)((y + r) * 15 / (2 * r)));
            if (d <= ri2) cv_pset(cx + x, cy + y, c);
            else if (d <= r2) cv_pset(cx + x, cy + y, ui_mix(c, edge, 9));
            else if (d <= (r + 1) * (r + 1)) cv_pset(cx + x, cy + y, ui_mix(ui_get(cx + x, cy + y), edge, 8));
        }
}
/* um ponto do círculo de raio r no ângulo do knob: pos 0..1000 vai de -135 a +135 graus (como os knobs do app) */
static void ui_polar(int32_t cx, int32_t cy, int32_t r, int32_t pos, int32_t *x, int32_t *y)
{
    uint32_t ph = 0xA0000000u + (uint32_t)pos * 3221225u;   /* -135 graus + pos * 270/1000 graus (em voltas de 2^32) */
    *x = cx + ((sine15(ph) * r + 16384) >> 15);
    *y = cy - ((sine15(ph + 0x40000000u) * r + 16384) >> 15);
}
/* o knob parado (marcas, sombra, disco prateado) é desenhado uma vez só (ui_init) e copiado: assim girar um knob
 * redesenha a fileira em bem menos tempo (o teclado e o MIDI esperam menos pela tela) */
#define UI_KS 40
static uint16_t ui_knob_img[UI_KS * UI_KS];
static void ui_init(void)
{
    int32_t k, x0, y0, c = UI_KS / 2;
    cv_begin(UI_KS, UI_KS, UI_BG);
    for (k = 0; k <= 10; k++) {                 /* as marcas de 0 a 10 */
        ui_polar(c, c, 17, k * 100, &x0, &y0);
        cv_pset(x0, y0, UI_SOFT);
    }
    ui_disc(c, c + 1, 14, RGB(8, 8, 9), RGB(8, 8, 9), RGB(8, 8, 9));   /* a sombra */
    ui_disc(c, c, 13, RGB(246, 246, 246), RGB(128, 130, 134), RGB(20, 21, 23));
    ui_disc(c, c, 8, RGB(214, 215, 218), RGB(176, 178, 182), RGB(120, 122, 126));   /* o centro */
    for (y0 = 0; y0 < UI_KS; y0++)
        for (x0 = 0; x0 < UI_KS; x0++) ui_knob_img[y0 * UI_KS + x0] = ui_get(x0, y0);
}
static void ui_knob(int32_t cx, int32_t cy, int32_t pos, const char *label, const char *value)
{
    int32_t x0, y0, x1, y1;
    for (y0 = 0; y0 < UI_KS; y0++)
        for (x0 = 0; x0 < UI_KS; x0++) cv_pset(cx - UI_KS / 2 + x0, cy - UI_KS / 2 + y0, ui_knob_img[y0 * UI_KS + x0]);
    ui_polar(cx, cy, 3, pos, &x0, &y0);
    ui_polar(cx, cy, 12, pos, &x1, &y1);
    cv_line(x0, y0, x1, y1, RGB(36, 37, 40));   /* o traço do knob */
    cv_line(x0 + 1, y0, x1 + 1, y1, RGB(36, 37, 40));
    ui_polar(cx, cy, 18, pos, &x0, &y0);        /* o ponto âmbar na posição */
    cv_rect(x0 - 1, y0 - 1, 3, 3, UI_AMBER);
    ui_text_c(cx, cy + 20, &FONT_S, label, UI_LABEL);
    ui_text_c(cx, cy + 36, &FONT_S, value, UI_AMBER);
}

/* ---- textos dos valores, nas unidades do app */
static char *ui_put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *ui_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static void ui_pct(char *s, int32_t q16) { ui_put(ui_u(s, (uint32_t)((q16 * 100 + 32768) >> 16)), "%"); }
static void ui_hz(char *s, int32_t cut)          /* 30 * 600^cut */
{
    uint32_t hz = exp2_q16(log2_q16(30) + m16(log2_q16(600), cut) - (4 << 16)) << 4;
    hz = (hz + 32768u) >> 16;
    if (hz < 1000u) ui_put(ui_u(s, hz), " Hz");
    else { char *p = ui_u(s, hz / 1000u); *p++ = '.'; ui_put(ui_u(p, hz % 1000u / 100u), " kHz"); }
}
static void ui_oit(char *s, int32_t q16)         /* 1.04 oit */
{
    uint32_t c = (uint32_t)((q16 * 100 + 32768) >> 16);
    char *p = ui_u(s, c / 100u);
    *p++ = '.'; *p++ = (char)('0' + c / 10u % 10u); *p++ = (char)('0' + c % 10u);
    ui_put(p, " oit");
}
static void ui_ms(char *s, int32_t us) { ui_put(ui_u(s, (uint32_t)(us + 500) / 1000u), " ms"); }

/* ---- as partes da tela */
static void ui_wood(void)                       /* as laterais de madeira */
{
    static const uint8_t W[6][3] = {{58, 34, 18}, {96, 58, 30}, {122, 76, 40}, {110, 68, 36}, {84, 50, 26}, {44, 26, 14}};
    uint32_t i;
    for (i = 0; i < 6u; i++) {
        lcd_fill(i, 0, 1, 240, RGB(W[i][0], W[i][1], W[i][2]));
        lcd_fill(239u - i, 0, 1, 240, RGB(W[i][0], W[i][1], W[i][2]));
    }
}
static void ui_brand(void)
{
    cv_begin(228, 38, UI_BG);
    ui_text(10, 3, &FONT_L, "AURA", RGB(240, 240, 240));
    cv_line(13, 31, 20, 27, UI_AMBER); cv_line(20, 27, 27, 31, UI_AMBER);   /* o traço âmbar da marca */
    cv_line(13, 32, 20, 28, UI_AMBER); cv_line(20, 28, 27, 32, UI_AMBER);
    ui_text(84, 13, &FONT_S, "S Y N T H", UI_SOFT);
    cv_rect(214, 4, 5, 5, RGB(80, 82, 88));      /* um parafuso, como no painel */
    cv_blit(6, 0);
}
static void ui_wave_icon(int32_t x, int32_t y, int32_t w, uint16_t c)   /* a forma do OSC 1, 22 x 14 */
{
    int32_t i, prev = 0;
    for (i = 0; i < 22; i++) {
        int32_t t = i % 11, v;
        switch (w) {
        case 0: v = t < 6 ? 13 - t * 13 / 5 : (t - 5) * 13 / 5; break;      /* triângulo */
        case 2: v = t < 6 ? 1 : 12; break;                                  /* quadrada */
        case 3: v = t * 12 / 10; break;                                     /* rampa invertida */
        default: v = 12 - t * 12 / 10; break;                               /* serra */
        }
        if (i) cv_line(x + i - 1, y + prev, x + i, y + v, c);
        prev = v;
    }
}
/* o visor: linha 1 = preset (ou o controle mexido, em âmbar), linha 2 = oitava, banco e o pad (montada pelo aura.c) */
static void ui_screen(uint32_t idx, int32_t wave, uint32_t edited, const char *flash, const char *line2)
{
    char s[48], *p;
    cv_begin(228, 54, UI_BG);
    cv_rect(2, 0, 224, 54, RGB(0, 0, 0));
    cv_rect(3, 1, 222, 52, UI_LINE);
    cv_rect(4, 2, 220, 50, UI_SCREEN);
    ui_wave_icon(12, 11, wave, flash ? UI_AMBER : UI_OLED);
    if (flash) ui_text(44, 9, &FONT_S, flash, UI_AMBER);
    else {
        p = s;
        *p++ = (char)('0' + (idx + 1u) / 10u); *p++ = (char)('0' + (idx + 1u) % 10u); *p++ = ' ';
        p = ui_put(p, AURA_NAMES[idx]);
        if (edited) ui_put(p, " *");
        ui_text(44, 9, &FONT_S, s, UI_OLED);
    }
    ui_text(12, 31, &FONT_S, line2, UI_OLED_DIM);
    cv_blit(6, 40);
}
static void ui_filter(const aura_patch_t *c, int32_t pcut, int32_t pres, int32_t penv, int32_t pdrv)
{
    char v[16];
    cv_begin(228, 72, UI_BG);
    cv_rect(6, 0, 216, 1, UI_LINE);
    ui_hz(v, c->cut);  ui_knob(28, 22, pcut, "CUTOFF", v);
    ui_pct(v, c->res); ui_knob(85, 22, pres, "RESSON", v);
    ui_oit(v, c->fenv); ui_knob(142, 22, penv, "ENV", v);
    ui_pct(v, c->drv); ui_knob(199, 22, pdrv, "DRIVE", v);
    cv_blit(6, 96);
}
/* SUB, GLIDE e o envelope de volume desenhado (A, D, S, R dos faders) */
static void ui_bottom(const aura_patch_t *c, int32_t psub, int32_t pgl, int32_t pa, int32_t pd, int32_t ps, int32_t pr)
{
    char v[16];
    int32_t x0 = 120, y0 = 8, w = 100, h = 40, xa, xd, xs, xr, ys;
    cv_begin(228, 72, UI_BG);
    cv_rect(6, 0, 216, 1, UI_LINE);
    ui_pct(v, c->sub); ui_knob(28, 22, psub, "SUB", v);
    ui_ms(v, c->glide); ui_knob(85, 22, pgl, "GLIDE", v);
    cv_rect(x0 - 2, y0 - 2, w + 4, h + 4, UI_LINE);
    cv_rect(x0, y0, w, h, UI_SCREEN);
    xa = x0 + 2 + pa * 22 / 1000; xd = xa + 2 + pd * 22 / 1000; xs = x0 + w - 4 - pr * 22 / 1000;
    xr = x0 + w - 3; ys = y0 + h - 3 - ps * (h - 6) / 1000;
    if (xs < xd + 4) xs = xd + 4;
    cv_line(x0 + 2, y0 + h - 3, xa, y0 + 3, UI_OLED);
    cv_line(xa, y0 + 3, xd, ys, UI_OLED);
    cv_line(xd, ys, xs, ys, UI_OLED);
    cv_line(xs, ys, xr, y0 + h - 3, UI_OLED);
    ui_text_c(x0 + w / 2, 54, &FONT_S, "ENVELOPE", UI_LABEL);
    cv_blit(6, 168);
}
static const char *const UI_NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
/* banco PADS: VOL PAD e TOM nos knobs K2 e K3, e o nome do pad num visor pequeno */
static void ui_bottom_pads(int32_t volpct, uint32_t tom, const char *name, uint32_t playing)
{
    char v[16], a[24], *b;
    int32_t x0 = 120, y0 = 8, w = 100, h = 40, n;
    cv_begin(228, 72, UI_BG);
    cv_rect(6, 0, 216, 1, UI_LINE);
    ui_put(ui_u(v, (uint32_t)volpct), "%"); ui_knob(28, 22, volpct * 10, "VOL PAD", v);
    ui_knob(85, 22, (int32_t)tom * 1000 / 11, "TOM", UI_NOTE[tom % 12u]);
    cv_rect(x0 - 2, y0 - 2, w + 4, h + 4, UI_LINE);
    cv_rect(x0, y0, w, h, UI_SCREEN);
    for (n = 0; name[n] && n < 23; n++) a[n] = name[n];
    a[n] = 0;
    b = 0;                                      /* quebra o nome em duas linhas de até 12 letras, num espaço */
    if (n > 12) { int32_t k; for (k = 12; k > 0; k--) if (a[k] == ' ') { a[k] = 0; b = a + k + 1; break; } if (!b) { b = a + 12; } }
    if (b && b == a + 12) { char t[24]; int32_t k; for (k = 0; a[12 + k]; k++) t[k] = a[12 + k]; t[k] = 0; a[12] = 0;
        ui_text_c(x0 + w / 2, y0 + 3, &FONT_S, a, playing ? UI_OLED : UI_OLED_DIM); ui_text_c(x0 + w / 2, y0 + 21, &FONT_S, t, playing ? UI_OLED : UI_OLED_DIM); }
    else if (b) { ui_text_c(x0 + w / 2, y0 + 3, &FONT_S, a, playing ? UI_OLED : UI_OLED_DIM); ui_text_c(x0 + w / 2, y0 + 21, &FONT_S, b, playing ? UI_OLED : UI_OLED_DIM); }
    else ui_text_c(x0 + w / 2, y0 + 12, &FONT_S, a, playing ? UI_OLED : UI_OLED_DIM);
    ui_text_c(x0 + w / 2, 54, &FONT_S, playing ? "TOCANDO" : "PARADO", playing ? UI_AMBER : UI_LABEL);
    cv_blit(6, 168);
}
/* banco DRUMS: VOL DRUM no K2 e a última peça batida num visor pequeno */
static void ui_bottom_drums(int32_t volpct, const char *last)
{
    char v[16];
    int32_t x0 = 120, y0 = 8, w = 100, h = 40;
    cv_begin(228, 72, UI_BG);
    cv_rect(6, 0, 216, 1, UI_LINE);
    ui_put(ui_u(v, (uint32_t)volpct), "%"); ui_knob(28, 22, volpct * 10, "VOLUME", v);
    ui_text_c(85, 18, &FONT_S, "PADS", UI_SOFT);
    ui_text_c(85, 34, &FONT_S, "1 A 8", UI_SOFT);
    cv_rect(x0 - 2, y0 - 2, w + 4, h + 4, UI_LINE);
    cv_rect(x0, y0, w, h, UI_SCREEN);
    ui_text_c(x0 + w / 2, y0 + 12, &FONT_S, last, UI_OLED);
    ui_text_c(x0 + w / 2, 54, &FONT_S, "WORSHIP KIT", UI_LABEL);
    cv_blit(6, 168);
}
static void ui_global(uint32_t ch, uint32_t load, const char *ver)
{
    char s[40], *p;
    cv_begin(228, 124, UI_BG);
    cv_rect(6, 0, 216, 1, UI_LINE);
    ui_text_c(114, 6, &FONT_S, "G L O B A L", UI_LABEL);
    cv_rect(10, 26, 208, 78, UI_LINE); cv_rect(11, 27, 206, 76, UI_SCREEN);
    p = ui_put(s, "CANAL MIDI (K5)  ");
    if (ch) ui_u(p, ch); else ui_put(p, "OMNI");
    ui_text(20, 33, &FONT_S, s, UI_OLED);
    p = ui_put(s, "PROCESSADOR      "); ui_put(ui_u(p, load), "%");
    ui_text(20, 55, &FONT_S, s, UI_OLED);
    p = ui_put(s, "VERSAO           "); ui_put(p, ver);
    ui_text(20, 77, &FONT_S, s, UI_OLED);
    ui_text_c(114, 106, &FONT_S, "GLOBE = VOLTAR", UI_SOFT);
    cv_blit(6, 96);
}
