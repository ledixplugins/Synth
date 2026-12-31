#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Thiago Rodrigo Galvão (Ledix Plugins)
"""AURA Keys -> AURA Synth: os presets de fábrica do AURA Synth são os do AURA Keys (decisão do Thiago, 16/12/2026).

A fonte é a biblioteca do firmware, source/tools/synth_library.json em ledixplugins/aura-smk37 (o AURA Keys mora lá desde
24/12/2026); aqui fica uma cópia dela, com a versão, em tools/aura-keys/. Cada preset é traduzido para o motor do
AURA Synth: osciladores, oitavas, mixer, filtro, contornos, glide, LFO, arpejador e efeitos pela correspondência direta;
depois o corte, a ênfase e o contorno do filtro e o volume são ajustados ouvindo os dois motores (o firmware renderizado
por tests/hostsim.c, o AURA Synth por tools/synth_render.js) até o som ficar o mais próximo possível. Os motores são
diferentes: o resultado é parecido, não idêntico.

Os clássicos (029 a 064 na lista) fazem o caminho contrário: nasceram no AURA Synth, voltaram em 30/12/2026 e foram
recriados no AURA Keys. Aqui eles tocam com os ajustes originais (tools/classicos.json), sem tradução; só o volume é
nivelado com os outros.

  python3 tools/keys_para_synth.py --trazer    # copia a biblioteca e a versão do AURA Keys (clone de aura-smk37 ao lado, ou AURA_KEYS=<pasta source>)
  python3 tools/keys_para_synth.py --comparar  # CI: a cópia é a biblioteca e a versão atuais do AURA Keys
  python3 tools/keys_para_synth.py --ajustar   # traduz e ajusta (gcc + node), grava tools/keys_presets.json e o index.html
  python3 tools/keys_para_synth.py --volume    # só refaz o volume de cada preset (g++ + node): limpo e nivelado, tools/nivel.cpp
  python3 tools/keys_para_synth.py --ordem     # a biblioteca só mudou de ordem: reordena, sem ajustar de novo
  python3 tools/keys_para_synth.py             # só reescreve o bloco FACTORY do index.html a partir de tools/keys_presets.json
  python3 tools/keys_para_synth.py --conferir  # CI: o index.html e o keys_presets.json estão em dia com a biblioteca do Keys

Os presets do plugin (vst/Source/Presets.h) acompanham o index.html.
"""
import hashlib, json, math, os, pathlib, subprocess, sys, tempfile, wave

ROOT = pathlib.Path(__file__).resolve().parent.parent
KEYS = pathlib.Path(os.environ.get("AURA_KEYS") or ROOT.parent / "aura-smk37" / "source")   # só para --trazer, --comparar e --ajustar
LIB = ROOT / "tools" / "aura-keys" / "synth_library.json"
VER = ROOT / "tools" / "aura-keys" / "VERSION"
OUT = ROOT / "tools" / "keys_presets.json"
HTML = ROOT / "index.html"
CLASSICOS = {x["stamp"]: x["p"] for x in json.loads((ROOT / "tools" / "classicos.json").read_text())}   # pelo "stamp" do Keys
sys.path.insert(0, str(KEYS / "tools"))
try:
    import synth_filter as FF  # noqa: E402
except ImportError:                                # sem o AURA Keys ao lado dá para conferir, não para ajustar
    FF = None

INI, FIM = "  const FACTORY = [\n", "\n  ];\n"
OCT_R = [-4, -2, -1, 0, 1, 2]                      # LO 32' 16' 8' 4' 2' (eng_fmini.c fmini_range16), em oitavas
ONDA = ["triangle", "tsaw", "sawtooth", "square", "square", "square", "triangle"]   # TRI SHARK SAW SQR PLS-W PLS-N SIN
PW = [0.5, 0.5, 0.5, 0.5, 0.33, 0.11, 0.5]
FAMILIA = {"B": "BASS", "L": "LEAD", "P": "PAD", "U": "PLUCK", "K": "KEYS", "F": "FX"}


def ms(v):                                         # um tempo do firmware (0..127) em ms (gen_tables.py: 12000 ** (v / 127))
    return 12000 ** (v / 127.0)


def cl(v, a, b):
    return max(a, min(b, v))


def nivel(v):                                      # mixer do firmware: curva quadrada (127 = 0,98)
    return round(cl((v / 128.0) ** 2, 0, 1), 3)


def fonte(x):
    """o que do preset do Keys entra na tradução (muda isto, muda a assinatura e o CI pede um novo ajuste); o nome não
    entra no som: renomear um preset só troca o nome (keys_presets.json e index.html), sem novo ajuste"""
    if x["stamp"] in CLASSICOS:                    # um clássico: o que vale é o ajuste original daqui, não o do Keys
        return "classico-" + hashlib.sha256(json.dumps(CLASSICOS[x["stamp"]], sort_keys=True).encode()).hexdigest()[:16]
    y = {k: v for k, v in x.items() if k not in ("name", "stamp", "slot", "level")}   # (slot: a ordem, --ordem; level: o
    #                                                volume do firmware, que não entra: o do AURA Synth é nivelado por tools/nivel.cpp)
    y["ps"] = [v for i, v in enumerate(x["ps"]) if i != 1]                   # (ps[1], a roda MOD guardada, não é traduzida)
    return hashlib.sha256(json.dumps(y, sort_keys=True).encode()).hexdigest()[:16]


def classico(x):
    """o preset original do AURA Synth, com o nome que ele tem no Keys"""
    return dict(json.loads(json.dumps(CLASSICOS[x["stamp"]])), name=x["name"])


def traduz(x):
    """a correspondência direta, parâmetro a parâmetro"""
    g, e, a, ps = x["g"], x["e"], x["amp"], x["ps"]
    sw1 = g[12]
    on = [bool(sw1 & 1), bool(sw1 & 2), bool(sw1 & 4)]
    o = [OCT_R[g[i] % 6] for i in range(3)]
    det = []
    for lo in (18, 20):                            # DET 2 / 3 em cents (byte baixo, alto com o sinal no bit 3)
        c = g[lo] | (g[lo + 1] & 7) << 7
        det.append(-c if g[lo + 1] & 8 else c)
    oct1 = o[0] + x["oct"]
    p = {"name": x["name"], "oct": cl(oct1, -3, 1),
         "wave": ONDA[g[3]], "pw1": PW[g[3]], "lvl": nivel(g[8]) if on[0] else 0,
         "w2": ONDA[g[4]], "pw2": PW[g[4]], "l2": nivel(g[9]) if on[1] else 0, "o2": cl(o[1] - o[0], -2, 3), "d2": round(det[0] / 100.0, 2),
         "w3": ONDA[g[5]], "l3": nivel(g[10]) if on[2] else 0, "o3": cl(o[2] - o[0], -3, 3), "d3": round(det[1] / 100.0, 2), "k3": 1,
         "nz": nivel(g[11]) if sw1 & 8 else 0, "sub": 0, "pol": 4, "leg": 1}   # (o AURA Synth toca uma nota por vez: um preset de acordes do Keys fica ligado)
    # o 1.º oscilador fora da faixa do AURA (oct -3..1): a oitava que sobra vai para os outros
    falta = oct1 - p["oct"]
    p["o2"] = cl(p["o2"] + falta, -2, 3)
    p["o3"] = cl(p["o3"] + falta, -3, 3)
    # filtro: o corte do firmware é a quina -3 dB com o teclado no Fá (MIDI 41); no AURA, no Dó 24 da oitava tocada
    kt = g[16] / 127.0
    hz = FF.corner_hz(e[0] / 127.0) * 2 ** (kt * (12 * x["oct"] - 41 - 12 * p["oct"] + 24) / 12.0)
    p["kt"] = round(kt, 3)
    p["cut"] = round(cl(math.log(max(hz, 30) / 30.0) / math.log(600.0), 0, 1), 3)
    p["res"] = round(cl(FF.emph_k(e[1]) / FF.KC * 0.94, 0, 1), 3)
    p["fenv"] = round(cl(FF.cntr_share(e[2]) * FF.CNTR_OCT, 0, 4), 3)
    p["fa"] = round(cl(ms(e[3]) / 1000, 0.002, 1), 4)
    p["fd"] = round(cl(ms(e[4]) * 1.07 / 1000, 0.02, 2), 3)
    p["fs"] = round(e[5] / 127.0, 3)
    p["fr"] = round(cl(ms(ps[2]) * 1.07 / 1000, 0.02, 2), 3)
    p["a"] = round(cl(ms(a[0]) / 1000, 0.002, 1), 4)
    p["d"] = round(cl(ms(a[1]) * 1.07 / 1000, 0.02, 2), 3)
    p["s"] = round(a[2] / 127.0, 3)
    p["r"] = round(cl(ms(ps[3]) * 1.07 / 1000, 0.02, 2), 3)
    p["glide"] = round(cl(ms(g[17]) / 1000 if g[13] & 1 and g[17] else 0, 0, 0.4), 3)
    # LFO e modulação: o MOD do painel (E6) no tom (MOD OSC) e no filtro (MOD FLT), e o LFO>PITCH / CONTOUR>PITCH
    lr = 0.05 * 800 ** (x["lfo"][0] / 127.0)
    p["lr"] = round(cl(lr, 0.1, 30), 2)
    p["lwv"] = "square" if (g[13] & 2 or x["lfo"][1] == 3) else "triangle"
    lp = abs(x["mod"][0]) * 0.1875 + (2.0 * e[6] / 127.0 if sw1 & 32 else 0)
    p["lp"] = round(cl(lp, 0, 12), 2)
    p["lf"] = round(cl(3.0 * e[6] / 127.0 if sw1 & 64 else 0, 0, 3), 2)
    if x["mod"][2] > 0:                            # CONTOUR > PITCH: um salto de tom que cai com o contorno (o AURA só sobe: negativo fica de fora)
        p["pa"] = round(cl(abs(x["mod"][2]) * 0.1875, 0, 48), 2)
        p["pd"] = round(cl(p["fd"], 0.01, 1.5), 3)
    # efeitos: as mandadas DIST CHORUS DELAY REVERB e os ajustes globais (fxg) do preset
    s, f = x["fx"], x["fxg"]
    efx = {"d": 0, "m": 0, "rv": 0}
    if s[0]:
        efx.update(d=1, dr=round(cl(s[0] / 127.0, 0, 1), 2), dp=round(f[10] / 127.0, 2), dl=round(cl(0.55 + 0.45 * f[11] / 127.0, 0, 1), 2))
    if s[1]:
        efx.update(m=1, mb=round(s[1] / 127.0, 2), md=round(f[7] / 127.0, 2), mr=round(cl(math.log(0.05 * 800 ** (f[8] / 127.0) / 0.05) / math.log(160), 0, 1), 2))
    if s[3]:
        efx.update(rv=1, rm=round(cl(s[3] / 127.0, 0, 1), 2), rt=round(cl(0.3 + 3.7 * f[1] / 127.0, 0.3, 4), 2))
    p["efx"] = efx
    if s[2]:                                       # o delay do AURA vive no preset
        t = (10 + f[4] * f[4] * 1390 / 16129.0) / 1000
        p.update(dt=round(cl(t, 0.02, 1), 3), df=round(cl(f[5] / 127.0, 0, 0.9), 2), dm=round(cl(s[2] / 127.0, 0, 1), 2))
    arp = x["arp"]
    if arp[0]:
        bpm = g[22] | g[23] << 7
        div = {0: 0, 1: 1, 2: 3, 3: 3, 4: 2, 5: 3, 6: 0, 7: 0}[arp[2]]
        p["arp"] = {"on": 1, "pat": {1: 0, 2: 1, 3: 2, 4: 3, 5: 4}.get(arp[1], 0), "div": div, "oct": cl(arp[3], 1, 3),
                    "bpm": cl(bpm or 120, 40, 240), "gate": round(arp[4] / 127.0, 2), "sw": round(arp[5] / 100.0, 2)}
    return p


# ---- ouvir os dois motores
SR = 44100
NOTAS = (36, 48)                                    # Dó 1 e Dó 2: a região dos baixos


def le(p):
    w = wave.open(str(p))
    import numpy as np
    d = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(float).reshape(-1, w.getnchannels()).mean(1)
    return d


def keys_wav(hs, slot, nota, out, oit=0, dist=False):
    """o firmware tocando a nota (com a oitava do próprio preset, como o teclado faz ao escolher o preset): sem chorus,
    delay e reverb; a distorção só quando dist (o filtro é ajustado sem ela, a força dela depois)"""
    env = dict(os.environ, NOTE="7", OCT=str((nota - 60) // 12 + oit), SECS="2", PRESET="1", SENDS="0,0,0")
    if not dist:
        env["DIST"] = "0"
    subprocess.check_call([str(hs), "14", str(slot), "1", str(out)], env=env, stderr=subprocess.DEVNULL)
    return le(out)


def synth_wavs(presets, tmp, dist=True):
    jobs = []
    for p in presets:
        q = dict(p); e = q.pop("efx", {}); q.pop("arp", None); q["dm"] = 0
        fx = {k: e[k] for k in ("d", "dr", "dp", "dl") if k in e} if e.get("d") and dist else {"d": 0}
        fx.update(m=0, rv=0)
        for n in NOTAS:
            jobs.append({"p": q, "efx": fx, "seq": [[0.05, 1, n, 100], [1.5, 0, n, 0]], "secs": 2})
    jf = pathlib.Path(tmp) / "jobs.json"
    jf.write_text(json.dumps(jobs))
    d = pathlib.Path(tmp) / "s"
    subprocess.check_call(["node", str(ROOT / "tools" / "synth_render.js"), str(jf), str(d)])
    return [le(d / ("%d.wav" % i)) for i in range(len(jobs))]


JAN = ((0.06, 0.05), (0.12, 0.10), (0.25, 0.20), (0.50, 0.40), (1.0, 0.45))   # (a soltura fica de fora: o hostsim não usa o RELEASE do preset)


def tracos(x):
    """espectro em terços de oitava (40 Hz a 10 kHz) em janelas ao longo da nota, em dB, e o nível de cada janela"""
    import numpy as np
    bandas = 40 * 2 ** (np.arange(0, 24) / 3)
    out = []
    for t0, w in JAN:
        seg = x[int(t0 * SR):int((t0 + w) * SR)]
        sp = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), 1 << 16)) ** 2
        fr = np.fft.rfftfreq(1 << 16, 1 / SR)
        b = [10 * np.log10(sp[(fr >= c / 2 ** (1 / 6)) & (fr < c * 2 ** (1 / 6))].sum() + 1e-3) for c in bandas]
        out.append((np.array(b), 10 * np.log10(np.mean(seg ** 2) + 1e-3)))
    return out


def distancia(a, b):
    """quanto o AURA (b) soa diferente do Keys (a): a cor do som em cada janela (o nível geral à parte) e a forma do volume"""
    import numpy as np
    ref = max(l for _, l in a)
    cor = forma = 0.0
    lvl_off = np.mean([la - lb for (_, la), (_, lb) in zip(a, b)])
    for (sa, la), (sb, lb) in zip(a, b):
        peso = 1.0 if la > ref - 40 else 0.3
        fa, fb = np.maximum(sa - sa.max(), -50), np.maximum(sb - sb.max(), -50)
        cor += peso * np.sqrt(np.mean((fa - fb) ** 2))
        forma += abs((la - lb) - lvl_off)
    return cor / len(a) + 0.5 * forma / len(a)


def ajusta(todos):
    """os presets do AURA Synth na ordem da biblioteca: os do Keys traduzidos e ajustados, os clássicos como são"""
    feitos = {p["name"]: p for p in ajusta_keys([x for x in todos if x["stamp"] not in CLASSICOS])}
    return [classico(x) if x["stamp"] in CLASSICOS else feitos[x["name"]] for x in todos if x["stamp"] in CLASSICOS or x["name"] in feitos]


def ajusta_keys(lib):
    import numpy as np
    tmp = tempfile.mkdtemp(prefix="k2s")
    hs = pathlib.Path(tmp) / "hs"
    subprocess.check_call(["gcc", "-O2", "-w", "-I" + str(KEYS / "build/gen"), "-I" + str(KEYS / "firmware/src"), "-o", str(hs),
                           str(KEYS / "tests/hostsim.c"), "-lm"])
    alvo, alvod = {}, {}
    for i in range(len(lib)):
        oi = lib[i]["oct"]
        alvo[i] = [tracos(keys_wav(hs, lib[i]["slot"], n, pathlib.Path(tmp) / ("k%d_%d.wav" % (i, n)), oi)) for n in NOTAS]
        com = [keys_wav(hs, lib[i]["slot"], n, pathlib.Path(tmp) / "kv.wav", oi, dist=True) for n in NOTAS]
        alvod[i] = [tracos(x) for x in com]
    base = [traduz(x) for x in lib]
    if os.environ.get("K2S_SO"):                   # (teste: só estes presets)
        base = [base[int(k)] for k in os.environ["K2S_SO"].split(",")]

    def nota(cands, i, dist=False):
        ws = synth_wavs(cands, tmp, dist)
        a = alvod[i] if dist else alvo[i]
        return [sum(distancia(a[k], tracos(ws[2 * c + k])) for k in range(len(NOTAS))) for c in range(len(cands))]

    PASSOS = [("cut", [-0.12, -0.06, -0.03, 0.03, 0.06, 0.12], 0, 1), ("fenv", [-1.0, -0.5, -0.25, 0.25, 0.5, 1.0], 0, 4),
              ("res", [-0.2, -0.1, 0.1, 0.2], 0, 1), ("cut", [-0.03, -0.015, 0.015, 0.03], 0, 1),
              ("fenv", [-0.25, -0.12, 0.12, 0.25], 0, 4), ("drv", [0.1, 0.2, 0.35], 0, 1)]
    feito = []
    nomes = [x["name"] for x in lib]
    for p in base:
        i = nomes.index(p["name"])
        atual = dict(p)
        atual.setdefault("vol", 1.5)
        melhor = nota([atual], i)[0]
        inicio = melhor
        for _ in range(2):
            for k, deltas, lo, hi in PASSOS:
                cs = []
                for dlt in deltas:
                    c = dict(atual)
                    c[k] = round(cl(c.get(k, 0) + dlt, lo, hi), 3)
                    if c[k] != atual.get(k, 0):
                        cs.append(c)
                if not cs:
                    continue
                ds = nota(cs, i)
                j = int(np.argmin(ds))
                if ds[j] < melhor - 0.05:
                    melhor, atual = ds[j], cs[j]
        if atual["efx"].get("d"):                  # a distorção: só a força e o volume de entrada, com o filtro já ajustado
            sem = dict(atual, efx=dict(atual["efx"], d=0))
            cs = [sem]
            for dr in (0.02, 0.05, 0.1, 0.18, 0.3, 0.5):
                for vf in (0.5, 1.0, 1.6):
                    cs.append(dict(atual, vol=round(cl(atual["vol"] * vf, 0.3, 3), 3), efx=dict(atual["efx"], dr=dr)))
            ds = nota(cs, i, True)
            j = int(np.argmin(ds))
            atual = cs[j]
            print("   distorção: %s (%.2f; sem ela %.2f)" % ("dr %.2f vol %.2f" % (atual["efx"]["dr"], atual["vol"]) if j else "fica de fora", ds[j], ds[0]))
        feito.append(atual)
        print("%02d %-12s distância %.2f -> %.2f  cut %.3f res %.2f fenv %.2f drv %.2f" % (
            i, p["name"], inicio, melhor, atual["cut"], atual["res"], atual["fenv"], atual.get("drv", 0)), flush=True)
    return feito


def so_volume(dados, lib):
    """o volume de cada preset (e o nível da distorção), medido com o motor e os efeitos do plugin por tools/nivel.cpp: limpo no
    toque normal e todos perto do mesmo nível. Roda depois de --ajustar e sozinho com --volume, sem mexer no resto do ajuste"""
    escreve_html(dados, lib)
    subprocess.check_call(["node", str(ROOT / "vst/gerar-presets.js")])
    exe = pathlib.Path(tempfile.mkdtemp(prefix="k2s")) / "nivel"
    subprocess.check_call(["g++", "-O3", "-std=c++17", "-I" + str(ROOT / "vst/Source"), str(ROOT / "tools/nivel.cpp"), "-o", str(exe)])
    novo = {n: (float(v), float(d)) for n, v, d in (x.split("|") for x in subprocess.check_output([str(exe)], text=True).split("\n") if x)}
    for p in dados["presets"]:
        p["vol"] = novo[p["name"]][0]
        if (p.get("efx") or {}).get("d"):
            p["efx"]["dl"] = novo[p["name"]][1]
    OUT.write_text(json.dumps(dados, ensure_ascii=False, indent=1) + "\n")


# ---- o index.html
def js(p):
    def v(x):
        if isinstance(x, str):
            return "'" + x + "'"
        if isinstance(x, dict):
            return "{" + ", ".join("%s:%s" % (k, v(y)) for k, y in x.items()) + "}"
        if isinstance(x, float):
            return ("%.4f" % x).rstrip("0").rstrip(".") if x != int(x) else str(int(x))
        return str(x)
    return "    F({" + ", ".join("%s:%s" % (k, v(y)) for k, y in p.items()) + "}),"


def bloco(dados):
    linhas = ["    // Os presets do AURA Keys (firmware do SMK-37 Pro), traduzidos para este motor por tools/keys_para_synth.py, e os",
              "    // clássicos do AURA Synth, com os ajustes originais (tools/classicos.json). Não edite à mão: rode a ferramenta."]
    for i, p in enumerate(dados["presets"]):
        linhas.append("    // %03d" % i)
        linhas.append(js(p))
    return "\n".join(linhas)


def familias(lib):
    """a ordem do teclado (000, 001, ...), a lista do AURA Synth é a do AURA Keys: primeiro os dele, depois os clássicos"""
    g = [["AURA KEYS", [x["name"] for x in lib if x["stamp"] not in CLASSICOS]], ["CLÁSSICOS", [x["name"] for x in lib if x["stamp"] in CLASSICOS]]]
    return "  const FAMILIAS = " + json.dumps([x for x in g if x[1]], ensure_ascii=False) + ";"


def escreve_html(dados, lib, so_conferir=False):
    h = HTML.read_text()
    i = h.index(INI) + len(INI)
    j = h.index(FIM, i)
    novo = h[:i] + bloco(dados) + h[j:]
    a = novo.index("  const FAMILIAS = ")
    b = novo.index("\n", a)
    linha = novo[a:b]
    cmt = linha[linha.index(";") + 1:] if ";" in linha else ""
    novo = novo[:a] + familias(lib) + cmt + novo[b:]
    if so_conferir:
        return novo == h
    HTML.write_text(novo)
    return True


def do_keys():
    """a biblioteca e a versão atuais do AURA Keys"""
    core = (KEYS / "firmware/src/core.h").read_text()
    ver = core.split('#define FMINI_VERSION "v')[1].split('"')[0]
    return (KEYS / "tools/synth_library.json").read_bytes(), ver + "\n"


def main():
    if "--trazer" in sys.argv:
        b, v = do_keys()
        LIB.write_bytes(b)
        VER.write_text(v)
        print("cópia do AURA Keys", v.strip(), "em tools/aura-keys/")
        return
    if "--comparar" in sys.argv:
        b, v = do_keys()
        ok = b == LIB.read_bytes() and v == VER.read_text()
        print("AURA Keys", v.strip(), "igual à cópia daqui" if ok else "DIFERENTE da cópia daqui: rode --trazer e depois --ajustar (ou --ordem)")
        sys.exit(0 if ok else 1)
    if "--ajustar" in sys.argv and FF is None:
        sys.exit("--ajustar precisa do AURA Keys: clone ledixplugins/aura-smk37 ao lado deste repositório, ou use AURA_KEYS")
    if not LIB.exists():                           # (o branch main só tem o synth web)
        print("sem a biblioteca do AURA Keys neste branch: nada a conferir")
        return
    lib = json.loads(LIB.read_text())
    assin = [fonte(x) for x in lib]
    if "--ajustar" in sys.argv:
        dados = {"fonte": assin, "presets": ajusta(lib)}
        OUT.write_text(json.dumps(dados, ensure_ascii=False, indent=1) + "\n")
    if "--ordem" in sys.argv:                      # os mesmos presets em outra ordem: nada é ajustado de novo
        dados = json.loads(OUT.read_text())
        por = {p["name"]: (f, p) for f, p in zip(dados["fonte"], dados["presets"])}
        dados = {"fonte": [por[x["name"]][0] for x in lib], "presets": [por[x["name"]][1] for x in lib]}
        OUT.write_text(json.dumps(dados, ensure_ascii=False, indent=1) + "\n")
    if "--volume" in sys.argv or "--ajustar" in sys.argv:
        so_volume(json.loads(OUT.read_text()), lib)
    dados = json.loads(OUT.read_text())
    if "--conferir" in sys.argv:
        ok = dados["fonte"] == assin
        if not ok:
            print("keys_presets.json está velho: a biblioteca do AURA Keys mudou. Rode python3 tools/keys_para_synth.py --ajustar")
        for x, p in zip(lib, dados["presets"]):    # um clássico só difere do original no volume e no nível da distorção
            if x["stamp"] in CLASSICOS:
                a, b = classico(x), json.loads(json.dumps(p))
                for q in (a, b):
                    q.pop("vol", None)
                    (q.get("efx") or {}).pop("dl", None)
                if a != b:
                    ok = False
                    print("%s: não é o ajuste original de tools/classicos.json" % x["name"])
        ok2 = escreve_html(dados, lib, so_conferir=True)
        if not ok2:
            print("index.html: o bloco FACTORY não é o de tools/keys_presets.json. Rode python3 tools/keys_para_synth.py")
        print("AURA Synth = presets do AURA Keys:", "em dia" if ok and ok2 else "DESATUALIZADO")
        sys.exit(0 if ok and ok2 else 1)
    escreve_html(dados, lib)
    subprocess.check_call(["node", str(ROOT / "vst/gerar-presets.js")])
    print("index.html: %d presets, %d deles clássicos" % (len(dados["presets"]), sum(x["stamp"] in CLASSICOS for x in lib)))


if __name__ == "__main__":
    main()
