/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: o editor no navegador (web/editor.html) fala com o teclado por SysEx, pelo USB.
 * © 2026 Thiago R. Galvão (Ledix Plugins).
 *
 *   F0 7D 41 55 cmd ... F7    (7D = uso não comercial; 41 55 = "AU"); cada pedido tem uma resposta com o mesmo cmd
 *   números de 32 bits: 5 bytes de 7 bits, o menos significativo primeiro; nomes: ASCII de 7 bits, 18 letras, 0 no fim
 *
 *   00 OLÁ                     -> 00, protocolo (1), presets de fábrica, lugares do usuário, campos, pads, peças, "AURA SYNTH 1.1", 0
 *   01 ESTADO                  -> 01, preset (2 x 7 bits; 64.. = do usuário), editado, banco, oitava+2, canal, pad, tom,
 *                                 vol. pad, vol. bateria, pad tocando+1, processador %
 *   02 SOM ATUAL               -> 02, preset (2), campos (5 bytes cada), nome, 0
 *   03 CAMPO c valor(5)        -> 03, c, 0 ok / 1 campo inválido      (muda o som atual na hora, dentro dos limites)
 *   04 SOM campos(5 cada)      -> 04, 0 / 1                            (o som inteiro de uma vez)
 *   05 CARREGAR preset(2)      -> 05, 0 / 1                            (um de fábrica, ou 64.. do usuário)
 *   06 GUARDAR lugar nome 0    -> 06, 0 / 1 / 2 (falha na memória)     (o som atual num lugar do usuário)
 *   07 LISTA                   -> 07, por lugar: usado, nome (18)
 *   08 AJUSTES canal vp vb pad tom -> 08, 0                            (canal 0 = OMNI; volumes 0..100)
 *   09 APAGAR lugar            -> 09, 0 / 1 / 2
 *   0A GRAVAR lugar nome 0 campos(5 cada) -> 0A, 0 / 1 / 2             (importa um arquivo direto num lugar)
 * Os pedidos de outros (o atualizador, o backup "AS") ficam para quem é deles. */
#pragma once

#define ED_H0 0x7Du
#define ED_H1 0x41u
#define ED_H2 0x55u
#define ED_NF (sizeof(aura_patch_t) / 4u)
static uint8_t ed_out[8 + ED_NF * 5u + 72u];

static uint32_t ed_put32(uint8_t *o, int32_t v)
{
    uint32_t u = (uint32_t)v, i;
    for (i = 0; i < 5u; i++) { o[i] = (uint8_t)(u & 0x7Fu); u >>= 7; }
    return 5;
}
static int32_t ed_get32(const uint8_t *p)
{
    return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 7 | (uint32_t)p[2] << 14 | (uint32_t)p[3] << 21 | (uint32_t)p[4] << 28);
}
static uint32_t ed_put_name(uint8_t *o, const char *s, uint32_t pad)   /* até UNAME letras, 0; pad: completa até UNAME */
{
    uint32_t i = 0;
    while (i < UNAME && s[i]) { o[i] = (uint8_t)s[i] & 0x7Fu; i++; }
    if (pad) while (i < UNAME) o[i++] = 0;
    else o[i++] = 0;
    return i;
}
static void ed_get_name(char *d, const uint8_t *p, uint32_t n)   /* do pedido, em maiúsculas, só o que a tela mostra */
{
    uint32_t i, k = 0;
    for (i = 0; i < n && p[i] && k < UNAME; i++) {
        char c = (char)p[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (c < 32 || c > 95) c = '?';
        d[k++] = c;
    }
    while (k && d[k - 1u] == ' ') k--;
    if (!k) { const char *t = "MEU SOM"; while (*t) d[k++] = *t++; }
    d[k] = 0;
}
static uint32_t ed_strlen(const uint8_t *p, uint32_t n) { uint32_t i = 0; while (i < n && p[i]) i++; return i; }

/* um pedido (os bytes entre F0 e F7) -> a resposta em ed_out; o tamanho (0: não é nosso) */
static uint32_t ed_handle(const uint8_t *p, uint32_t n)
{
    uint32_t w = 0, f, i;
    if (n < 4u || p[0] != ED_H0 || p[1] != ED_H1 || p[2] != ED_H2) return 0;
    ed_out[w++] = 0xF0; ed_out[w++] = ED_H0; ed_out[w++] = ED_H1; ed_out[w++] = ED_H2; ed_out[w++] = p[3];
    switch (p[3]) {
    case 0x00: {
        const char *v = APP_NAME " " APP_VER;
        ed_out[w++] = 1; ed_out[w++] = AURA_NPRESETS; ed_out[w++] = NUSER; ed_out[w++] = (uint8_t)ED_NF;
        ed_out[w++] = AURA_SONS ? AURA_NPADS : 0; ed_out[w++] = AURA_SONS ? AURA_NDRUMS : 0;
        for (i = 0; v[i] && i < 24u; i++) ed_out[w++] = (uint8_t)v[i] & 0x7Fu;
        ed_out[w++] = 0;
        break;
    }
    case 0x01:
        ed_out[w++] = (uint8_t)(pre_idx & 0x7Fu); ed_out[w++] = (uint8_t)(pre_idx >> 7);
        ed_out[w++] = (uint8_t)edited; ed_out[w++] = (uint8_t)bank; ed_out[w++] = (uint8_t)((int8_t)set.oct + 2);
        ed_out[w++] = set.ch; ed_out[w++] = set.pad; ed_out[w++] = set.tom; ed_out[w++] = set.padvol; ed_out[w++] = set.drumvol;
        ed_out[w++] = (uint8_t)(pad_now + 1); ed_out[w++] = (uint8_t)(load_pct > 127u ? 127u : load_pct);
        break;
    case 0x02:
        ed_out[w++] = (uint8_t)(pre_idx & 0x7Fu); ed_out[w++] = (uint8_t)(pre_idx >> 7);
        for (f = 0; f < ED_NF; f++) w += ed_put32(ed_out + w, ((const int32_t *)&cur)[f]);
        w += ed_put_name(ed_out + w, pre_name(pre_idx), 0);
        break;
    case 0x03:
        if (n != 10u) return 0;
        f = p[4];
        ed_out[w++] = (uint8_t)f;
        if (f >= ED_NF) { ed_out[w++] = 1; break; }
        ((int32_t *)&cur)[f] = ed_get32(p + 5);
        patch_clamp(&cur);
        edited = 1; patch_dirty = 1;
        ed_out[w++] = 0;
        break;
    case 0x04:
        if (n != 4u + ED_NF * 5u) { ed_out[w++] = 1; break; }
        for (f = 0; f < ED_NF; f++) ((int32_t *)&cur)[f] = ed_get32(p + 4 + f * 5u);
        patch_clamp(&cur);
        edited = 1; patch_dirty = 1;
        ed_out[w++] = 0;
        break;
    case 0x05:
        if (n != 6u) return 0;
        f = (uint32_t)p[4] | (uint32_t)p[5] << 7;
        if (!pre_ok(f)) { ed_out[w++] = 1; break; }
        load_preset(f);
        if (bank <= USERBANK) bank = pre_idx >= UBASE ? USERBANK : pre_idx / 16u;
        dirty = 1; t_change = fm1_ms;
        ed_out[w++] = 0;
        break;
    case 0x06: case 0x0A: {
        uint32_t u = n > 4u ? p[4] : 255u, ln = n > 5u ? ed_strlen(p + 5, n - 5u) : 0u;
        if (u >= NUSER || (p[3] == 0x0A && n != 5u + ln + 1u + ED_NF * 5u)) { ed_out[w++] = 1; break; }
        ed_get_name(upr.name[u], p + 5, ln);
        if (p[3] == 0x0A) {
            for (f = 0; f < ED_NF; f++) ((int32_t *)&upr.p[u])[f] = ed_get32(p + 5 + ln + 1u + f * 5u);
            patch_clamp(&upr.p[u]);
        } else upr.p[u] = cur;
        upr.used[u] = 1;
        aura_all_off();                         /* (gravar para o áudio por ~50 ms: o pedido veio de quem está editando) */
        ed_out[w++] = user_save() ? 2u : 0u;
        if (p[3] == 0x06) { pre_idx = UBASE + u; edited = 0; }
        upr_gen++;
        break;
    }
    case 0x07:
        for (i = 0; i < NUSER; i++) { ed_out[w++] = upr.used[i]; w += ed_put_name(ed_out + w, upr.used[i] ? upr.name[i] : "", 1); }
        break;
    case 0x08:
        if (n != 9u) return 0;
        set.ch = p[4] > 16u ? 0u : p[4]; midi_ch = set.ch;
        set.padvol = p[5] > 100u ? 100u : p[5];
        set.drumvol = p[6] > 100u ? 100u : p[6];
        if (p[7] < AURA_NPADS) set.pad = p[7];
        if (p[8] < 12u) { set.tom = p[8]; aura_pad_set_tom(set.tom); }
        dirty = 1; t_change = fm1_ms;
        ed_out[w++] = 0;
        break;
    case 0x09:
        if (n != 5u || p[4] >= NUSER) { ed_out[w++] = 1; break; }
        upr.used[p[4]] = 0; upr.name[p[4]][0] = 0;
        if (pre_idx == UBASE + p[4]) pre_idx = 0;   /* (o som continua; só deixa de dizer que é aquele lugar) */
        aura_all_off();
        ed_out[w++] = user_save() ? 2u : 0u;
        upr_gen++;
        break;
    default:
        return 0;
    }
    ed_out[w++] = 0xF7;
    return w;
}

#ifdef DINGHY_HOST
static void editor_poll(void) {}               /* (no computador não há USB) */
#else
static void editor_poll(void)                   /* cada volta do laço, antes do platform_poll (que leva os pedidos de outros) */
{
    const uint8_t *p;
    uint32_t n, w;
    if (!ota_frame_get(&p, &n) || n < 4u || p[0] != ED_H0 || p[1] != ED_H1 || p[2] != ED_H2) return;
    w = ed_handle(p, n);
    ota_frame_done();
    if (w && usb.config) ota_wire_send(ed_out, w);
}
#endif
