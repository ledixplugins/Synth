// AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
// O volume dos presets de fábrica, medido com o motor e os efeitos do plugin (os mesmos do VST3/AU).
//   nivel            calcula o volume (e o nível da distorção) de cada preset: uma linha "nome|vol|dl"
//   nivel --conferir reprova o preset que passa do limitador (som sujo que não é do timbre) ou que foge do nível dos outros
// Regra: no toque normal (força 100) o pico fica abaixo do joelho do limitador (0,6), antes e depois dos efeitos, e no toque
// mais forte (127) não passa de 0 dB (1,0), onde o limitador só amortece; dentro disso, todos ficam perto do mesmo nível (média entre RMS e volume percebido, nos 400 ms mais fortes, com força 100).
#include "AuraEngine.h"
#include "Fx.h"
#include "Presets.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace aura;
static const double SR = 48000, JOELHO = 0.6, ALVO = -11.0, FORTE = 1.0;
static const int NOTAS[] = {36, 43, 48, 55, 60};
struct Med { double pre = 0, pos = 0, nivel = 0; };   // picos já na escala do joelho: 0,6 é o limite
static int par(const char* id) { for (int k = 0; k < NP; k++) if (!strcmp(kParamIds[k], id)) return k; return -1; }
static FxParams efeitos(const FactoryPreset& P) {
    FxParams q; const float* f = P.fx; auto g = [&](const char* id) { for (int k = 0; k < kNumFx; k++) if (!strcmp(kFxIds[k], id)) return f[k]; return 0.f; };
    if (!P.temFx) return q;
    q.d = (int)g("fxd"); q.m = (int)g("fxm"); q.rv = g("fxrv") > 0.5f; q.rt = (int)g("fxrt"); q.dr = g("fxdr"); q.dp = g("fxdp"); q.dl = g("fxdl"); q.cr = g("fxcr"); q.cb = g("fxcb");
    q.mr = g("fxmr"); q.md = g("fxmd"); q.mf = g("fxmf"); q.mn = g("fxmn"); q.mb = g("fxmb"); q.rf = g("fxrf"); q.rm = g("fxrm"); q.rh = g("fxrh"); q.rl = g("fxrl"); return q;
}
// ponderação K (BS.1770, 48 kHz)
static std::vector<double> pesoK(const std::vector<float>& x) {
    std::vector<double> y(x.size()); double a1 = 0, a2 = 0, b1 = 0, b2 = 0;
    for (size_t i = 0; i < x.size(); i++) {
        double w = x[i] + 1.69065929318241 * a1 - 0.73248077421585 * a2, u = 1.53512485958697 * w - 2.69169618940638 * a1 + 1.19839281085285 * a2; a2 = a1; a1 = w;
        double v = u + 1.99004745483398 * b1 - 0.99007225036621 * b2; y[i] = v - 2 * b1 + b2; b2 = b1; b1 = v; }
    return y;
}
template <class V> static double max400(const V& x) { const size_t J = 19200, H = 2400; double m = 1e-12; for (size_t i = 0; i + J <= x.size(); i += H) { double s = 0; for (size_t k = 0; k < J; k++) s += (double)x[i + k] * x[i + k]; m = std::max(m, s / J); } return 10 * std::log10(m); }
// (o volume do motor muda em rampa: sem 50 ms de silêncio antes, o ataque de um pluck era medido com o volume padrão. Só nos clássicos,
// da 029 em diante: os 28 do AURA Keys já foram nivelados e publicados sem isso e não mudam)
static bool aquece(const FactoryPreset& P) { return &P - kFactory >= 28; }
static Med mede(const FactoryPreset& P, float vol, float dl) {
    Med r; const int V = par("vol"); FxParams q = efeitos(P); if (q.d) q.dl = dl; double soma = 0;
    for (int forca : {127, 100}) for (int n : NOTAS) {
        const int N = 62400; Engine e; e.prepare(SR); for (int k = 0; k < NP; k++) e.p[k] = P.v[k]; e.p[V] = vol; e.reset(); if (aquece(P)) for (int i = 0; i < 2400; i++) { float o; e.process(&o, 1); } e.noteOn(n, forca);
        std::vector<float> x(N), L(N), R(N); for (int i = 0; i < N; i++) { float o; e.process(&o, 1); x[i] = (float)e.preOut; }   // (sem o limitador: ele não deve agir)
        Fx f; f.prepare(SR); f.process(q, x.data(), L.data(), R.data(), N);
        const double esc = forca == 127 ? JOELHO / FORTE : 1.0;
        for (int i = 0; i < N; i++) { r.pre = std::max(r.pre, esc * std::fabs(x[i])); r.pos = std::max(r.pos, esc * std::max(std::fabs(L[i]), std::fabs(R[i]))); }
        if (forca == 100) soma += 0.5 * (max400(L) + max400(pesoK(L)));
    }
    r.nivel = soma / 5; return r;
}
int main(int argc, char** argv) {
    const bool conferir = argc > 1 && !strcmp(argv[1], "--conferir"); int ruins = 0; const int V = par("vol");
    for (int i = 0; i < kNumFactory; i++) {
        const auto& P = kFactory[i]; const FxParams q = efeitos(P); float vol = P.v[V], dl = q.dl;
        if (conferir) {
            const Med m = mede(P, vol, dl); const bool ok = m.pre <= JOELHO * 1.03 && m.pos <= JOELHO * 1.03 && m.nivel <= ALVO + 0.6;
            printf("%s %-12s volume %3.0f%%  pico %.2f / %.2f  nivel %.1f\n", ok ? "ok    " : "FALHA ", P.name, vol * 100, m.pre, m.pos, m.nivel); if (!ok) ruins++; continue;
        }
        vol = 1; for (int t = 0; t < 4; t++) vol = (float)std::min(1.5, std::max(0.3, vol * JOELHO / mede(P, vol, 1).pre));                // o maior volume limpo, até 150 %
        if (q.d) { dl = 1; for (int t = 0; t < 4; t++) { const Med m = mede(P, vol, dl); dl *= (float)std::min(JOELHO / m.pos, std::pow(10, (ALVO - m.nivel) / 20)); dl = std::min(1.f, dl); } }
        else for (int t = 0; t < 4; t++) { const Med m = mede(P, vol, dl); vol *= (float)std::min({JOELHO / m.pre, JOELHO / m.pos, std::pow(10, (ALVO - m.nivel) / 20)}); vol = std::min(1.5f, vol); }
        printf("%s|%.3f|%.3f\n", P.name, std::floor(vol * 1000) / 1000, std::floor(dl * 1000) / 1000);
    }
    if (conferir) printf("volume dos presets: %d problema(s)\n", ruins);
    return ruins ? 1 : 0;
}
