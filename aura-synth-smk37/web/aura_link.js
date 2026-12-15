// SPDX-License-Identifier: GPL-3.0-only
// AURA Synth para o SMK-37: a conversa do navegador com o teclado, para o instalador e o editor.
//   AuraLink: acha o SMK-37 (pelo nome da porta e pela resposta de identidade do atualizador, fm1ota.js),
//   e fala os dois protocolos do firmware AURA por SysEx: "AU" (o editor: aura_editor.h) e "AS" (o backup: kit_backup.h).
// © 2026 Thiago R. Galvão (Ledix Plugins).

const AU = [0x7D, 0x41, 0x55], AS = [0x7D, 0x41, 0x53];
const put32 = (v) => { let u = v >>> 0; const o = []; for (let i = 0; i < 5; i++) { o.push(u & 0x7F); u = Math.floor(u / 128); } return o; };
const get32 = (p, i) => (p[i] | (p[i + 1] << 7) | (p[i + 2] << 14) | (p[i + 3] << 21) | ((p[i + 4] & 15) << 28)) | 0;
const strAt = (p, i, max) => { let s = ""; for (let k = 0; k < max && i + k < p.length && p[i + k]; k++) s += String.fromCharCode(p[i + k]); return s; };
const asciiName = (s) => String(s || "").toUpperCase().replace(/[^ -_]/g, "?").slice(0, 18);
// o pack7 do backup (kit_backup.h): grupos de até 7 bytes, cada um depois de um byte com os bits altos
function bkPack7(d) { const o = []; for (let i = 0; i < d.length; i += 7) { const k = Math.min(7, d.length - i); let hi = 0; for (let j = 0; j < k; j++) hi |= (d[i + j] >> 7) << j; o.push(hi); for (let j = 0; j < k; j++) o.push(d[i + j] & 0x7F); } return o; }
function bkUnpack7(p) { const o = []; let i = 0; while (i < p.length) { const hi = p[i++], k = Math.min(7, p.length - i); for (let j = 0; j < k; j++) o.push(p[i + j] | (((hi >> j) & 1) << 7)); i += k; } return o; }
const addr3 = (a) => [a & 0x7F, (a >> 7) & 0x7F, (a >> 14) & 0x7F];
const sleepMs = (ms) => new Promise((r) => setTimeout(r, ms));

class AuraLink {
  constructor(log) { this.log = log || (() => {}); this.access = null; this.input = null; this.output = null; this.q = []; this.waiter = null; this.busy = Promise.resolve(); this.name = ""; }
  async access_() {
    if (!navigator.requestMIDIAccess) throw new Error("este navegador não tem MIDI: use o Google Chrome ou o Edge");
    try { this.access = this.access || await navigator.requestMIDIAccess({ sysex: true }); }
    catch (e) { throw new Error("o navegador não deu permissão de MIDI: clique em Permitir quando ele perguntar"); }
    return this.access;
  }
  // a identidade do pacote (o mesmo aperto de mão do atualizador): {text, model, version} ou null
  async identify() {
    const access = await this.access_();
    const dev = await new Updater(access, this.log).find();
    if (!dev) return null;
    dev.link.close();
    this.name = dev.name;
    return { id: dev.id, port: dev.name };
  }
  // abre as portas com esse nome para os pedidos AU / AS
  open(portName) {
    this.close();
    const ins = [...this.access.inputs.values()], outs = [...this.access.outputs.values()];
    this.input = ins.find((p) => p.name === portName && p.state !== "disconnected") || null;
    this.output = outs.find((p) => p.name === portName && p.state !== "disconnected") || null;
    if (!this.input || !this.output) return false;
    this.input.onmidimessage = (ev) => {
      if (ev.data[0] !== 0xF0) { if (this.onMidi) this.onMidi(ev.data); return; }
      this.q.push(Array.from(ev.data));
      if (this.waiter) { const w = this.waiter; this.waiter = null; w(); }
    };
    return true;
  }
  close() { if (this.input) this.input.onmidimessage = null; this.input = this.output = null; this.q = []; }
  get connected() { return !!(this.output && this.output.state !== "disconnected"); }
  send(bytes) { try { this.output.send(bytes); return true; } catch (e) { return false; } }
  async read(ms) {
    if (!this.q.length) { let tm; await Promise.race([new Promise((r) => { this.waiter = r; }), new Promise((r) => { tm = setTimeout(r, ms); })]); clearTimeout(tm); this.waiter = null; }
    return this.q.shift() || null;
  }
  // um pedido, a resposta com o mesmo comando (cabeçalho e cmd tirados); um de cada vez; tenta de novo se não vier
  request(hdr, cmd, body = [], ms = 700, tries = 3) {
    const run = async () => {
      for (let t = 0; t < tries; t++) {
        this.q = this.q.filter((p) => !(p[1] === hdr[0] && p[2] === hdr[1] && p[3] === hdr[2]));
        if (!this.send([0xF0, ...hdr, cmd, ...body, 0xF7])) throw new Error("o teclado foi desconectado");
        const end = Date.now() + ms;
        while (Date.now() < end) {
          const p = await this.read(end - Date.now());
          if (p && p[1] === hdr[0] && p[2] === hdr[1] && p[3] === hdr[2] && p[4] === cmd) return p.slice(5, -1);
        }
      }
      throw new Error("o teclado não respondeu (o AURA está instalado e ligado?)");
    };
    const r = this.busy.then(run, run);
    this.busy = r.catch(() => {});
    return r;
  }
  // ---- o editor (AU)
  async hello() {
    const p = await this.request(AU, 0x00, [], 500, 2);
    return { proto: p[0], nFactory: p[1], nUser: p[2], nFields: p[3], nPads: p[4], nDrums: p[5], name: strAt(p, 6, 40) };
  }
  async state() {
    const p = await this.request(AU, 0x01);
    return { preset: p[0] | (p[1] << 7), edited: !!p[2], bank: p[3], oct: p[4] - 2, ch: p[5], pad: p[6], tom: p[7], padVol: p[8], drumVol: p[9], padPlaying: p[10] - 1, cpu: p[11] };
  }
  async patch(nf) {
    const p = await this.request(AU, 0x02);
    const v = []; for (let f = 0; f < nf; f++) v.push(get32(p, 2 + f * 5));
    return { preset: p[0] | (p[1] << 7), v, name: strAt(p, 2 + nf * 5, 19) };
  }
  setField(f, val) { return this.request(AU, 0x03, [f, ...put32(val)], 400, 2); }
  setPatch(v) { return this.request(AU, 0x04, v.flatMap(put32)); }
  async load(i) { const p = await this.request(AU, 0x05, [i & 0x7F, i >> 7]); if (p[0]) throw new Error("esse preset não existe no teclado"); }
  async saveUser(slot, name) { const p = await this.request(AU, 0x06, [slot, ...[...asciiName(name)].map((c) => c.charCodeAt(0)), 0], 2500); if (p[0]) throw new Error(p[0] === 2 ? "o teclado não conseguiu gravar na memória" : "lugar inválido"); }
  async userList() {
    const p = await this.request(AU, 0x07); const out = [];
    for (let i = 0; i * 19 < p.length; i++) out.push({ used: !!p[i * 19], name: strAt(p, i * 19 + 1, 18) });
    return out;
  }
  async settings(s) { await this.request(AU, 0x08, [s.ch & 0x7F, s.padVol, s.drumVol, s.pad, s.tom]); }
  async deleteUser(slot) { const p = await this.request(AU, 0x09, [slot], 2500); if (p[0]) throw new Error("não deu para apagar"); }
  async writeUser(slot, name, v) { const p = await this.request(AU, 0x0A, [slot, ...[...asciiName(name)].map((c) => c.charCodeAt(0)), 0, ...v.flatMap(put32)], 2500); if (p[0]) throw new Error(p[0] === 2 ? "o teclado não conseguiu gravar na memória" : "arquivo inválido"); }
  note(on, n, vel = 100) { this.send(on ? [0x90, n, vel] : [0x80, n, 0]); }
  // ---- o backup (AS): as áreas de dados do AURA na memória do teclado (ajustes, presets do usuário)
  async bkHello() {
    const p = await this.request(AS, 0, [], 800, 2);
    const nreg = p[2], regs = [];
    for (let i = 0; i < nreg; i++) { const o = 3 + i * 4; regs.push({ at: p[o] | (p[o + 1] << 7) | (p[o + 2] << 14), sectors: p[o + 3] }); }
    return { board: p[1], regs, name: strAt(p, 3 + nreg * 4, 40) };
  }
  async backup(onProgress) {
    const h = await this.bkHello(), out = { formato: "aura-smk37-backup-1", firmware: h.name, data: new Date().toISOString(), regioes: [] };
    const total = h.regs.reduce((s, r) => s + r.sectors * 4096, 0); let done = 0;
    for (const r of h.regs) {
      const bytes = [];
      for (let a = r.at; a < r.at + r.sectors * 4096; a += 256) {
        const p = await this.request(AS, 1, [...addr3(a), 0, 2], 1500);   // 256 = 0, 2 em 7 bits
        if (p[3] !== 0) throw new Error("o teclado não leu a memória em " + a.toString(16));
        bytes.push(...bkUnpack7(p.slice(4)).slice(0, 256));
        done += 256; if (onProgress) onProgress(done / total);
      }
      out.regioes.push({ at: r.at, sectors: r.sectors, b64: btoa(String.fromCharCode(...bytes)) });
    }
    return out;
  }
  async restore(file, onProgress) {
    if (!file || file.formato !== "aura-smk37-backup-1" || !Array.isArray(file.regioes)) throw new Error("este não é um backup do AURA para o SMK-37");
    const h = await this.bkHello();
    for (const r of file.regioes) if (!h.regs.some((g) => g.at === r.at && g.sectors === r.sectors)) throw new Error("o backup não combina com este firmware");
    const total = file.regioes.reduce((s, r) => s + r.sectors * 4096, 0); let done = 0;
    for (const r of file.regioes) {
      const bytes = Uint8Array.from(atob(r.b64), (c) => c.charCodeAt(0));
      for (let s = 0; s < r.sectors; s++) {
        const at = r.at + s * 4096;
        let p = await this.request(AS, 2, addr3(at), 3000);
        if (p[3] !== 0) throw new Error("o teclado não apagou o setor " + at.toString(16));
        for (let a = 0; a < 4096; a += 256) {
          p = await this.request(AS, 3, [...addr3(at + a), ...bkPack7(bytes.subarray(s * 4096 + a, s * 4096 + a + 256))], 1500);
          if (p[3] !== 0) throw new Error("o teclado não gravou em " + (at + a).toString(16));
          done += 256; if (onProgress) onProgress(done / total);
        }
      }
    }
    await this.request(AS, 4, [], 1500, 1).catch(() => {});   // o teclado reinicia com os dados restaurados
  }
}
