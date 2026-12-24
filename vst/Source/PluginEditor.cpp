// AURA Synth (plugin) - interface. Copyright (c) 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
// Só tela: todos os valores vão e voltam pelos parâmetros do processador (automação e presets seguem iguais).
#include "PluginEditor.h"
#include <complex>
using namespace juce;
using namespace ledix;
#define U8(s) String::fromUTF8(s)

namespace {
// maiúsculas com acento (toUpperCase depende do idioma do sistema)
String caps(String s) { s = s.toUpperCase(); static const char* q[][2] = { { "á", "Á" }, { "ã", "Ã" }, { "â", "Â" }, { "ç", "Ç" }, { "é", "É" }, { "ê", "Ê" }, { "í", "Í" }, { "ó", "Ó" }, { "õ", "Õ" }, { "ô", "Ô" }, { "ú", "Ú" } }; for (auto& k : q) s = s.replace(U8(k[0]), U8(k[1])); return s; }
String dec(double v, int n) { return String(v, n).replaceCharacter('.', ','); }
String sgn(double v, int n) { return (v > 0.0005 ? "+" : "") + dec(v, n); }
double ex(double p, double a, double b) { return a * std::pow(b / a, p); }

// número e unidade que cada parâmetro mostra (mesmas contas do motor)
Fmt fmtFor(const String& id) {
    auto is = [&](std::initializer_list<const char*> l) { for (auto* s : l) if (id == s) return true; return false; };
    auto hz = [](double v) { return v >= 1000 ? dec(v / 1000, 2) + " kHz" : (v < 20 ? dec(v, 2) + " Hz" : String(roundToInt(v)) + " Hz"); };
    if (id == "cut") return { [](float v) { return ex(v, 30, 18000); }, hz };
    if (is({ "glide", "pd", "fa", "fd", "fr", "a", "d", "r", "dt", "l2d" })) return { [](float v) { return v * 1000.0; }, [](double v) { return v >= 1000 ? dec(v / 1000, 2) + " s" : (v < 10 ? dec(v, 1) : String(roundToInt(v))) + " ms"; }, true };
    if (is({ "lr", "l2r" })) return { [](float v) { return (double)v; }, [](double v) { return dec(v, 2) + " Hz"; } };
    if (is({ "d2", "d3" })) return { [](float v) { return (double)v; }, [](double v) { return sgn(v, 2) + " st"; } };
    if (is({ "pa", "lp" })) return { [](float v) { return (double)v; }, [](double v) { return dec(v, 2) + " st"; } };
    if (is({ "fenv", "lf" })) return { [](float v) { return (double)v; }, [](double v) { return dec(v, 2) + " oit"; } };
    if (id == "tun") return { [](float v) { return (double)v; }, [](double v) { return sgn(v, 0) + " cent"; } };
    if (id == "ud") return { [](float v) { return v * 40.0; }, [](double v) { return U8("±") + String(roundToInt(v)) + " cent"; } };
    if (id == "arpbpm") return { [](float v) { return (double)v; }, [](double v) { return String(roundToInt(v)) + " BPM"; } };
    if (id == "fxmr") return { [](float v) { return ex(v, 0.05, 8); }, hz };
    if (id == "fxrf") return { [](float v) { return ex(v, 20, 2000); }, hz };
    if (id == "fxrh") return { [](float v) { return ex(v, 200, 8000); }, [hz](double v) { return v >= 7710 ? String("Livre") : hz(v); }, false, [](String t) { return t.containsIgnoreCase("l") ? String(8000) : t; } };
    if (id == "fxcb") return { [](float v) { return jmax(2.0, 16 - v * 13.0); }, [](double v) { return String(roundToInt(v)) + " bits"; } };
    if (id == "mx") return { [](float v) { return v * 200.0 - 100; }, [](double v) { return std::abs(v) < 1 ? String("A = B") : (v < 0 ? "A " : "B ") + String(roundToInt(std::abs(v))) + "%"; }, false, [](String t) { return t.contains("=") ? String(0) : (t.trimStart().startsWithIgnoreCase("a") ? "-" + t : t); } };
    return { [](float v) { return v * 100.0; }, [](double v) { return String(roundToInt(v)) + "%"; } };
}
}

// ---------- gráficos calculados com as contas do motor ----------
struct FilterView : Component {
    AuraProcessor& p; float live = 0, last = -1; std::atomic<float>*cut, *res, *drv, *pol, *fm, *fk;
    explicit FilterView(AuraProcessor& a) : p(a) { auto g = [&](const char* i) { return a.apvts.getRawParameterValue(i); }; cut = g("cut"); res = g("res"); drv = g("drv"); pol = g("pol"); fm = g("fm"); fk = g("fk"); setInterceptsMouseClicks(false, false); }
    void poll() { const float s = cut->load() + 7 * res->load() + 31 * drv->load() + 101 * pol->load() + 997 * fm->load() + 5003 * fk->load(), l = p.uiCut.load(); if (s != last || std::abs(l - live) > 0.5f) { last = s; live = l; repaint(); } }
    // resposta em sinal pequeno do mesmo filtro de 4 estágios com realimentação de process()
    double mag(double f, double fc) const {
        const double sr = 48000; using C = std::complex<double>; const double g = 1 - std::exp(-MathConstants<double>::twoPi * jmin(fc, sr * 0.3) / sr), k = res->load() * 4.25; const bool acid = fk->load() > 0.5f;
        const C z = std::polar(1.0, -MathConstants<double>::twoPi * f / sr), h = g / (1.0 - (1 - g) * z), h2 = h * h, h4 = h2 * h2;
        const double comp = acid ? 1 + k * 0.2 : 1 + k * 0.55; const C x = comp / (1.0 + k * (acid ? 0.85 : 1.0) * z * h4); const int po = roundToInt(pol->load()), m = roundToInt(fm->load()); const bool p12 = po <= 2; C y;
        if (acid) y = h4; else if (m == 1) y = p12 ? (h - h2) * 4.0 : (h2 - 2.0 * h2 * h + h4) * 16.0; else if (m == 2) y = p12 ? 1.0 - 2.0 * h + h2 : 1.0 - 4.0 * h + 6.0 * h2 - 4.0 * h2 * h + h4; else y = po == 1 ? h : po == 2 ? h2 : po == 3 ? h2 * h : h4;
        return Decibels::gainToDecibels(std::abs(x * y), -80.0);
    }
    void paint(Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(cWell); g.fillRoundedRectangle(r, 5); g.setColour(cEdge); g.drawRoundedRectangle(r.reduced(0.5f), 5, 1);
        auto a = r.reduced(8, 7).withTrimmedBottom(12); const double f0 = 20, f1 = 20000, d0 = -36, d1 = 24; auto X = [&](double f) { return a.getX() + a.getWidth() * (float)(std::log(f / f0) / std::log(f1 / f0)); }; auto Y = [&](double d) { return a.getBottom() - a.getHeight() * (float)((jlimit(d0, d1, d) - d0) / (d1 - d0)); };
        g.setFont(fLabel(9.5f));
        for (auto [f, s] : { std::pair<int, const char*>{ 50, "50" }, { 100, "100" }, { 500, "500" }, { 1000, "1k" }, { 5000, "5k" }, { 10000, "10k" } }) { g.setColour(cLine); g.fillRect(X(f), a.getY(), 1.0f, a.getHeight()); g.setColour(cFaint); g.drawText(s, Rectangle<float>(X(f) - 16, a.getBottom() + 1, 32, 11), Justification::centred, false); }
        g.setColour(cLine); g.fillRect(a.getX(), Y(0), a.getWidth(), 1.0f);
        const double fc = ex(cut->load(), 30, 18000); Path c; for (int i = 0; i <= (int)a.getWidth(); i += 1) { const double f = f0 * std::pow(f1 / f0, i / a.getWidth()); const float y = Y(mag(f, fc)); i ? c.lineTo(a.getX() + i, y) : c.startNewSubPath(a.getX(), y); }
        Path fill(c); fill.lineTo(a.getRight(), a.getBottom()); fill.lineTo(a.getX(), a.getBottom()); fill.closeSubPath(); g.setColour(accent().main.withAlpha(0.13f)); g.fillPath(fill); g.setColour(accent().main); g.strokePath(c, PathStrokeType(1.8f));
        if (live > f0) { const float x = X(jlimit(f0, f1, (double)live)); g.setColour(accent().display.withAlpha(0.35f)); g.fillRect(x - 0.5f, a.getY(), 1.0f, a.getHeight()); g.setColour(accent().display); g.fillEllipse(Rectangle<float>(6, 6).withCentre({ x, a.getBottom() - 1 })); }
    }
};
struct EnvView : Component {
    std::atomic<float>*A, *D, *S, *R, *L; float last = -1;
    EnvView(AuraProcessor& p, const char* a, const char* d, const char* s, const char* r) { auto g = [&](const char* i) { return p.apvts.getRawParameterValue(i); }; A = g(a); D = g(d); S = g(s); R = g(r); L = g("ec"); setInterceptsMouseClicks(false, false); }
    void poll() { const float s = A->load() + 3 * D->load() + 11 * S->load() + 37 * R->load() + 101 * L->load(); if (s != last) { last = s; repaint(); } }
    void paint(Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(cWell); g.fillRoundedRectangle(r, 5); g.setColour(cEdge); g.drawRoundedRectangle(r.reduced(0.5f), 5, 1); auto a = r.reduced(9, 8);
        auto w = [&](float t) { return 5 + (a.getWidth() * 0.29f) * std::sqrt(jlimit(0.0f, 1.0f, t / 2.0f)); };        // tempo em raiz: dá para ver 2 ms e 2 s no mesmo quadro
        const float wa = w(A->load()), wd = w(D->load()), wr = w(R->load()), ws = jmax(6.0f, a.getWidth() - wa - wd - wr), s = S->load(); const bool lin = L->load() > 0.5f; auto Y = [&](float v) { return a.getBottom() - v * a.getHeight(); };
        Path c; float x = a.getX(); c.startNewSubPath(x, Y(0)); x += wa; c.lineTo(x, Y(1)); for (int i = 1; i <= 24; i++) { const float t = i / 24.0f; c.lineTo(x + wd * t, Y(lin ? 1 + (s - 1) * t : s + (1 - s) * std::exp(-3 * t) - (1 - s) * 0.0498f * t)); } x += wd; c.lineTo(x + ws, Y(s)); const float x2 = x + ws; for (int i = 1; i <= 24; i++) { const float t = i / 24.0f; c.lineTo(x2 + wr * t, Y(lin ? s * (1 - t) : s * (std::exp(-3 * t) - 0.0498f * t))); }
        g.setColour(cLine); for (float q : { x, x2 }) g.fillRect(q, a.getY(), 1.0f, a.getHeight()); Path f(c); f.closeSubPath(); g.setColour(accent().main.withAlpha(0.13f)); g.fillPath(f); g.setColour(accent().main); g.strokePath(c, PathStrokeType(1.8f));
    }
};

// ---------- visor de presets ----------
struct PresetView : Component {
    String num, name, sub; std::function<void()> onOpen; bool edited = false;
    PresetView() { setRepaintsOnMouseActivity(true); }
    void paint(Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f); g.setColour(cWell); g.fillRoundedRectangle(r, 6); g.setColour(isMouseOver() ? cSoft : cEdge); g.drawRoundedRectangle(r, 6, 1);
        const auto d = accent().display; g.setColour(d.withAlpha(0.55f)); g.setFont(fValue(20.0f)); g.drawText(num, Rectangle<float>(16, 0, 34, r.getHeight()), Justification::centredLeft, false);
        g.setColour(d); g.setFont(fValue(20.0f)); g.setFont(fValue(20.0f).withExtraKerningFactor(0.03f)); g.drawText(name.replace(" ", "  "), Rectangle<float>(54, 0, r.getWidth() - 170, r.getHeight()), Justification::centredLeft, true);
        g.setFont(fLabel(11.0f)); g.setColour(edited ? accent().main : d.withAlpha(0.5f)); g.drawText(sub, Rectangle<float>(r.getRight() - 118, 0, 84, r.getHeight()), Justification::centredRight, false);
        Path c; const float x = r.getRight() - 17, y = r.getCentreY(); c.startNewSubPath(x - 5, y - 2.5f); c.lineTo(x, y + 2.5f); c.lineTo(x + 5, y - 2.5f); g.setColour(d.withAlpha(0.7f)); g.strokePath(c, PathStrokeType(1.8f));
    }
    void mouseDown(const MouseEvent&) override { if (onOpen) onOpen(); }
};

// ---------- aba da gaveta ----------
struct Tab : Key {
    Tab() : Key() {}
    void paint(Graphics& g) override {
        auto r = getLocalBounds().toFloat(); if (lit) { Path p; p.addRoundedRectangle(0.5f, 0.5f, r.getWidth() - 1, r.getHeight() + 6, 5, 5, true, true, false, false); g.setColour(cDeck); g.fillPath(p); g.setColour(cEdge); g.strokePath(p, PathStrokeType(1)); g.setColour(accent().main); g.fillRect(12.0f, 0.0f, r.getWidth() - 24, 2.0f); }
        g.setColour(lit ? accent().main : (isMouseOver() ? cText : cSoft)); g.setFont(fLabel(12.5f)); g.drawText(text, getLocalBounds(), Justification::centred, false);
    }
};

// ---------- painel ----------
class AuraPanel : public Component {
public:
    static constexpr int W = AuraEditor::W, H = AuraEditor::H, L = 40, R = W - 40;
    AuraProcessor& proc; std::vector<std::unique_ptr<Ctl>> ctl; std::map<String, Ctl*> by; struct Sec { String t; int x, y, w, h, tab; bool power; }; std::vector<Sec> secs; std::map<Ctl*, int> tabOf;
    FilterView fv; EnvView ef, ea; Meter meter; PresetView pv; Key kPrev, kNext, kA { "A" }, kB { "B" }, kCopy { U8("Copiar A→B") }, kUndo, kRedo, kSave { "Salvar" }, kMenu; Tab tabs[4];
    int tab = 0, cur = 0, lastProg = -2, lastN = -1; std::vector<float> slot[2]; struct Shot { std::vector<float> v; }; std::vector<std::vector<float>> und, red; uint32 lastPush = 0; Ctl* hover = nullptr; std::unique_ptr<FileChooser> chooser; Image bg, ldx; std::function<void(float)> onScale; int lastFx = -1; String shownHint;

    explicit AuraPanel(AuraProcessor& p) : proc(p), fv(p), ef(p, "fa", "fd", "fs", "fr"), ea(p, "a", "d", "s", "r") {
        setOpaque(true); ldx = ImageCache::getFromMemory(AuraAssets::ldx_png, AuraAssets::ldx_pngSize); build();
        for (auto* c : std::initializer_list<Component*>{ &fv, &ef, &ea, &meter, &pv, &kPrev, &kNext, &kA, &kB, &kCopy, &kUndo, &kRedo, &kSave, &kMenu }) addAndMakeVisible(c);
        header(); setTab(0); refreshPreset(true); syncDims();
    }

    // ----- criação dos controles
    template <class T, class... A> T* add(int tb, const char* id, Rectangle<int> r, A&&... a) {
        auto* q = proc.apvts.getParameter(id); jassert(q); auto c = std::make_unique<T>(*q, std::forward<A>(a)...); auto* o = c.get(); o->setBounds(r); addAndMakeVisible(o); by[id] = o; tabOf[o] = tb;
        o->beforeEdit = [this] { pushUndo(); }; o->onHover = [this](Ctl* h) { hover = h; hint(); }; ctl.push_back(std::move(c)); return o;
    }
    Ctl* knob(int tb, const char* id, const char* name, int cx, int y, const char* tip, float dia = 38, int w = 64) { auto* k = add<Knob>(tb, id, { cx - w / 2, y, w, (int)dia + (dia > 56 ? 62 : 48) }, U8(name), fmtFor(id), dia); k->tip = U8(tip); return k; }
    Ctl* sw(int tb, const char* id, const char* name, int x, int y, int w, const char* tip, int h = 26) { auto* k = add<Switch>(tb, id, { x, y, w, h }, U8(name)); k->tip = U8(tip); return k; }
    Ctl* seg(int tb, const char* id, const char* name, int x, int y, int w, StringArray o, const char* tip, StringArray full = {}, bool waves = false, int first = 0) { auto* k = add<Seg>(tb, id, { x, y, w, 44 }, U8(name), o, full, waves, first); k->tip = U8(tip); return k; }
    Ctl* step(int tb, const char* id, const char* name, int x, int y, int w, const char* tip, std::function<String(int)> t = {}) { if (!t) t = [](int v) { return (v > 0 ? "+" : "") + String(v); }; auto* k = add<Step>(tb, id, { x, y, w, 44 }, U8(name), t); k->tip = U8(tip); return k; }
    Ctl* pick(int tb, const char* id, const char* name, int x, int y, int w, StringArray o, const char* tip) { auto* k = add<Pick>(tb, id, { x, y, w, 44 }, U8(name), o); k->tip = U8(tip); return k; }
    void sec(int tb, const char* t, int x, int y, int w, int h, const char* power = nullptr) { secs.push_back({ caps(U8(t)), x, y, w, h, tb, power != nullptr }); if (power) { auto* k = add<Power>(tb, power, { x - 5, y - 4, 24, 24 }, U8(t)); k->tip = U8("Liga e desliga esta seção"); } }
    static StringArray sa(std::initializer_list<const char*> l) { StringArray a; for (auto* s : l) a.add(U8(s)); return a; }

    void build() {
        const auto wv = sa({ "tri", "saw", "sqr", "rsaw", "tsaw" }), wn = sa({ "Triangular", "Serra", "Quadrada", "Serra reversa", "Triangular com serra" });
        const int y1 = 84, y2 = 266, yd = 520; int x = L;
        // ===== osciladores e mixer
        sec(-1, "Oscilador 1", x, y1, 270, 160, "e1");
        seg(-1, "wave", "Onda", x, y1 + 26, 168, wv, "Forma de onda do oscilador 1", wn, true); step(-1, "oct", "Oitava", x + 180, y1 + 26, 82, "Oitava geral do instrumento");
        knob(-1, "pw1", "Largura", x + 30, y1 + 78, "Largura do pulso. Só tem efeito na onda quadrada"); seg(-1, "un", U8("Uníssono").toRawUTF8(), x + 74, y1 + 88, 118, sa({ "Off", "+1", "+2", "+3" }), "Cópias desafinadas do oscilador 1, para engrossar"); knob(-1, "ud", "Abertura", x + 230, y1 + 78, "Quanto as cópias do uníssono se afastam na afinação");
        x += 300; sec(-1, "Oscilador 2", x, y1, 290, 160, "e2");
        seg(-1, "w2", "Onda", x, y1 + 26, 168, wv, "Forma de onda do oscilador 2", wn, true); step(-1, "o2", "Oitava", x + 180, y1 + 26, 82, "Oitava do oscilador 2, em relação ao 1");
        knob(-1, "d2", "Afinação", x + 28, y1 + 78, "Desafina o oscilador 2, em semitons"); knob(-1, "pw2", "Largura", x + 90, y1 + 78, "Largura do pulso. Só tem efeito na onda quadrada"); knob(-1, "of", "No filtro", x + 152, y1 + 78, "O oscilador 2 move o filtro em alta velocidade (FM de filtro)");
        sw(-1, "sync", "Sync", x + 192, y1 + 90, 70, "Reinicia o oscilador 2 junto com o 1"); sw(-1, "rg", "Anel", x + 192, y1 + 122, 70, "Multiplica o oscilador 1 pelo 2 (modulação em anel)");
        x += 292; sec(-1, "Oscilador 3", x, y1, 270, 160, "e3");
        seg(-1, "w3", "Onda", x, y1 + 26, 168, wv, "Forma de onda do oscilador 3", wn, true); step(-1, "o3", "Oitava", x + 180, y1 + 26, 82, "Oitava do oscilador 3, em relação ao 1");
        knob(-1, "d3", "Afinação", x + 28, y1 + 78, "Desafina o oscilador 3, em semitons"); sw(-1, "k3", "Segue o teclado", x + 76, y1 + 96, 130, "Desligado, o oscilador 3 fica numa frequência fixa e serve de LFO");
        x += 292; sec(-1, "Mixer", x, y1, R - x, 160);
        { const char* id[] = { "lvl", "l2", "l3", "sub", "nz", "ovl" }; const char* n[] = { "Osc 1", "Osc 2", "Osc 3", "Sub", U8("Ruído").toRawUTF8(), "Overload" }; const String ru = U8("Ruído"); const char* t[] = { "Volume do oscilador 1", "Volume do oscilador 2", "Volume do oscilador 3", "Volume do sub, para dar corpo ao grave", "Volume do ruído", "Devolve a saída ao mixer: satura e engrossa" };
          for (int i = 0; i < 6; i++) knob(-1, id[i], i == 4 ? ru.toRawUTF8() : n[i], x + 26 + i * 53, y1 + 22, t[i], 32, 54); }
        seg(-1, "sw", "Tipo do sub", x + 74, y1 + 112, 112, sa({ "Seno", "Quadrado" }), "Seno: puro. Quadrado: uma oitava abaixo e com mais corpo"); seg(-1, "nc", "Cor do ruído", x + 200, y1 + 112, 112, sa({ "Branco", "Rosa" }), "Rosa tem menos agudo");
        // ===== filtro, envelopes, saída
        x = L; sec(-1, "Filtro", x, y2, 486, 206); fv.setBounds(x, y2 + 26, 236, 104);
        seg(-1, "fm", "Tipo", x, y2 + 138, 112, sa({ "PB", "PF", "PA" }), "Passa-baixa, passa-faixa ou passa-alta", sa({ "Passa-baixa", "Passa-faixa", "Passa-alta" })); seg(-1, "pol", "Inclinação (dB/oit)", x + 122, y2 + 138, 114, sa({ "6", "12", "18", "24" }), "Quanto o filtro corta por oitava", sa({ "6 dB/oit", "12 dB/oit", "18 dB/oit", "24 dB/oit" }), false, 1);
        knob(-1, "cut", "Cutoff", x + 296, y2 + 16, "Frequência de corte. A luz azul no gráfico mostra onde ele está enquanto você toca", 74, 104); sw(-1, "fk", U8("Ácido").toRawUTF8(), x + 260, y2 + 156, 72, "Filtro com saturação em cada estágio, estilo acid. Usa sempre 24 dB/oit passa-baixa");
        knob(-1, "res", "Ressonância", x + 384, y2 + 18, "Realça a frequência de corte", 38, 70); knob(-1, "fenv", "Envelope", x + 450, y2 + 18, "Quanto o envelope abre o filtro, em oitavas"); knob(-1, "kt", "Teclado", x + 384, y2 + 110, "Abre o filtro nas notas agudas"); knob(-1, "drv", "Drive", x + 450, y2 + 110, "Satura a entrada do filtro");
        x += 514; auto env = [&](const char* t, EnvView& v, std::initializer_list<const char*> ids) { sec(-1, t, x, y2, 236, 206); v.setBounds(x, y2 + 26, 236, 98); int i = 0; const char* n[] = { "Attack", "Decay", "Sustain", "Release" }; const char* tp[] = { "Tempo até o máximo", "Tempo do máximo até o sustain", "Nível enquanto a tecla está apertada", "Tempo para sumir depois de soltar" }; for (auto* id : ids) { knob(-1, id, n[i], x + 28 + i * 60, y2 + 127, tp[i], 32, 60); i++; } };
        env("Envelope do filtro", ef, { "fa", "fd", "fs", "fr" }); x += 264; env("Envelope de volume", ea, { "a", "d", "s", "r" }); sw(-1, "ec", "Linear", x + 174, y2 - 3, 62, "Envelopes em linha reta, no lugar da curva natural", 22);
        x += 264; sec(-1, U8("Saída").toRawUTF8(), x, y2, R - x, 206); knob(-1, "vol", "Volume", x + 46, y2 + 12, "Volume geral", 58, 92); meter.setBounds(x + 120, y2 + 26, 52, 172); meter.setTooltip(U8("Nível de saída, em dB. Clique para apagar a luz de estouro"));
        knob(-1, "glide", "Glide", x + 22, y2 + 131, "Tempo de deslizar de uma nota à outra", 28, 48); sw(-1, "leg", "Legato", x + 48, y2 + 140, 62, "Notas ligadas não reiniciam os envelopes", 24); sw(-1, "hold", "Hold", x + 48, y2 + 170, 62, "Segura as notas depois de soltar", 24);
        // ===== gaveta: modulação
        x = L; sec(0, "LFO 1", x, yd, 360, 200); seg(0, "lwv", "Onda", x, yd + 26, 84, sa({ "tri", "sqr" }), "Forma de onda do LFO", sa({ "Triangular", "Quadrada" }), true); seg(0, "lsr", "Fonte", x + 96, yd + 26, 190, sa({ "LFO", "Osc 3", U8("Aleatório").toRawUTF8() }), "O que move o som: o LFO, o oscilador 3 ou valores ao acaso", sa({ "LFO", "Oscilador 3", "Aleatório" }));
        knob(0, "lr", "Velocidade", x + 32, yd + 84, "Velocidade do LFO"); knob(0, "lp", "Afinação", x + 110, yd + 84, "Vibrato"); knob(0, "lf", "Filtro", x + 188, yd + 84, "Movimento do filtro"); knob(0, "lw", "Largura", x + 266, yd + 84, "Movimento da largura do pulso");
        x += 336; sec(0, "LFO 2", x, yd, 360, 200); seg(0, "l2w", "Onda", x, yd + 26, 150, sa({ "tri", "saw", "sqr", "rnd" }), "Forma de onda do LFO 2", sa({ "Triangular", "Serra", "Quadrada", "Aleatória" }), true); sw(0, "l2k", "Reinicia na nota", x + 162, yd + 42, 132, "O LFO 2 recomeça a cada nota", 28);
        { const char* id[] = { "l2r", "l2d", "l2f", "l2p", "l2m" }; const char* n[] = { "Velocidade", "Atraso", "Filtro", "Afinação", "Largura" }; const char* t[] = { "Velocidade do LFO 2", "Tempo até o LFO 2 entrar por inteiro", "Movimento do filtro", "Vibrato", "Movimento da largura do pulso" }; for (int i = 0; i < 5; i++) knob(0, id[i], n[i], x + 32 + i * 66, yd + 84, t[i]); }
        x += 366; sec(0, "Afinação e pulso", x, yd, 190, 200); knob(0, "pa", "Queda", x + 32, yd + 20, "Quanto a nota começa acima e cai: dá ataque ao grave"); knob(0, "pd", "Tempo", x + 110, yd + 20, "Tempo da queda de afinação"); knob(0, "pwe", "Env. pulso", x + 32, yd + 108, "O envelope do filtro abre a largura do pulso"); knob(0, "pe", "Imprecisão", x + 110, yd + 108, "Cada nota sai um pouco fora do tom, como num synth antigo");
        x += 192; sec(0, "Mod mix", x, yd, R - x, 200, "mm"); seg(0, "ma", "Fonte A", x, yd + 26, 142, sa({ "Osc 3", "Env. filtro" }), "Primeira fonte de modulação"); seg(0, "mb", "Fonte B", x + 154, yd + 26, 142, sa({ "Ruído", "LFO" }), "Segunda fonte de modulação");
        knob(0, "mx", "Mistura A/B", x + 34, yd + 84, "Equilíbrio entre as duas fontes. A roda de modulação dá a quantidade", 38, 72); sw(0, "mo", "Move osciladores", x + 90, yd + 96, 140, "Leva a modulação para a afinação"); sw(0, "mf", "Move filtro", x + 90, yd + 128, 140, "Leva a modulação para o filtro");
        // ===== gaveta: efeitos
        x = L; sec(1, "Distorção", x, yd, 300, 200); seg(1, "fxd", "Tipo", x, yd + 26, 280, sa({ "Off", "Dist", "Fuzz", "Bits" }), "Primeiro efeito da cadeia", sa({ "Desligado", "Distorção", "Fuzz", "Bitcrusher" }));
        { const char* id[] = { "fxdr", "fxdp", "fxcr", "fxcb", "fxdl" }; const char* n[] = { "Drive", "Presença", "Taxa", "Bits", "Nível" }; const char* t[] = { "Quantidade de distorção", "Agudos depois da distorção", "Reduz a taxa de amostragem", "Reduz a resolução", "Volume deste efeito" }; for (int i = 0; i < 5; i++) knob(1, id[i], n[i], x + 28 + i * 56, yd + 84, t[i], 36, 56); }
        x += 318; sec(1, "Modulação", x, yd, 340, 200); seg(1, "fxm", "Tipo", x, yd + 26, 330, sa({ "Off", "Chorus", "Flanger", "Phaser", "Anel" }), "Segundo efeito da cadeia", sa({ "Desligado", "Chorus", "Flanger", "Phaser", "Anel" }));
        { const char* id[] = { "fxmr", "fxmd", "fxmf", "fxmn", "fxrf", "fxmb" }; const char* n[] = { "Velocidade", "Profund.", "Feedback", "Manual", "Anel", "Balanço" }; const char* t[] = { "Velocidade do movimento", "Tamanho do movimento", "Realimentação ou ressonância", "Frequência de base", "Frequência do anel", "Som direto e efeito" }; for (int i = 0; i < 6; i++) knob(1, id[i], n[i], x + 28 + i * 55, yd + 84, t[i], 36, 56); }
        x += 364; sec(1, "Delay", x, yd, 190, 200); knob(1, "dt", "Tempo", x + 28, yd + 84, "Tempo entre as repetições", 36, 56); knob(1, "df", "Repetições", x + 90, yd + 84, "Quantas repetições", 36, 60); knob(1, "dm", "Mistura", x + 152, yd + 84, "Volume das repetições. Em zero, o delay fica desligado", 36, 56);
        x += 214; sec(1, "Reverb", x, yd, R - x, 200, "fxrv"); seg(1, "fxrt", "Ambiente", x, yd + 26, R - x, sa({ "Sala 1", "Sala 2", "Palco 1", "Palco 2", "Cat. 1", "Cat. 2" }), "Tamanho do ambiente", sa({ "Sala 1", "Sala 2", "Palco 1", "Palco 2", "Catedral 1", "Catedral 2" })); knob(1, "fxrm", "Tempo", x + 28, yd + 84, "Duração da cauda", 36, 56); knob(1, "fxrh", "Agudos", x + 98, yd + 84, "Corte de agudos da cauda", 36, 56); knob(1, "fxrl", "Nível", x + 168, yd + 84, "Volume do reverb", 36, 56);
        // ===== gaveta: arpejador
        x = L; sec(2, "Arpejador", x, yd, 560, 200, "arpon"); seg(2, "arppat", "Padrão", x, yd + 26, 470, sa({ "Sobe", "Desce", "Sobe e desce", "Aleatório", "Ordem tocada" }), "Ordem das notas"); seg(2, "arpdiv", "Divisão", x, yd + 84, 230, sa({ "1/4", "1/8", "1/8T", "1/16" }), "Duração de cada passo"); seg(2, "arpoct", "Oitavas", x + 246, yd + 84, 110, sa({ "1", "2", "3" }), "Quantas oitavas ele percorre", {}, false, 1); sw(2, "arplatch", "Trava", x + 372, yd + 100, 98, "Continua tocando depois de soltar as teclas", 28);
        x += 540; sec(2, "Ritmo", x, yd, 260, 200); knob(2, "arpgate", "Duração", x + 32, yd + 24, "Tamanho de cada nota dentro do passo"); knob(2, "arpsw", "Swing", x + 110, yd + 24, "Atrasa os passos pares");
        x += 240; sec(2, "Andamento", x, yd, 300, 200); sw(2, "arpsync", "Segue a DAW", x, yd + 34, 126, "Usa o andamento do projeto", 28); knob(2, "arpbpm", "BPM", x + 180, yd + 24, "Andamento próprio, quando não segue a DAW");
        // ===== gaveta: controle
        x = L; sec(3, "Toque", x, yd, 330, 200); knob(3, "velsens", "Força", x + 32, yd + 24, "Quanto a força do toque muda o som"); seg(3, "vcv", "Curva", x + 84, yd + 26, 216, sa({ "Suave", "Média", "Dura" }), "Resposta do teclado à força"); pick(3, "veldest", "Toque age em", x + 84, yd + 84, 216, sa({ "Volume e brilho", "Só volume", "Só brilho" }), "O que a força do toque muda"); pick(3, "atdest", "Pressão da tecla", x + 84, yd + 142, 216, sa({ "Desligada", "Vibrato", "Filtro", "Volume" }), "O que muda ao apertar a tecla depois de tocar (aftertouch)");
        x += 336; sec(3, "Teclado", x, yd, 270, 200); seg(3, "prio", "Prioridade de nota", x, yd + 26, 236, sa({ "Última", "Mais grave", "Mais aguda" }), "Qual nota soa quando há mais de uma tecla apertada"); step(3, "bu", "Pitch sobe", x, yd + 84, 112, "Alcance da roda de pitch para cima", [](int v) { return String(v) + " st"; }); step(3, "bd", "Pitch desce", x + 124, yd + 84, 112, "Alcance da roda de pitch para baixo", [](int v) { return String(v) + " st"; }); sw(3, "kts", "Filtro segue em passos", x, yd + 156, 236, "O filtro acompanha o teclado em degraus, em vez de contínuo", 28);
        x += 272; sec(3, "Afinação", x, yd, 220, 200); knob(3, "tun", "Ajuste fino", x + 34, yd + 24, "Afinação geral, em cents", 38, 72); pick(3, "tt", "Escala", x + 88, yd + 26, 124, sa({ "Igual", "Pitagórica", "Carlos", "Partch 43" }), "Temperamento"); sw(3, "a440", U8("Tom Lá 440").toRawUTF8(), x + 88, yd + 98, 124, "Toca um Lá de referência para afinar", 28); sw(3, "kte", "Erro de tecla", x + 88, yd + 134, 124, "Pequena desafinação por tecla, como num synth antigo", 28);
        x += 246; sec(3, "MIDI", x, yd, 130, 200); step(3, "ch", "Canal", x, yd + 26, 112, "Canal que o plugin escuta", [](int v) { return v ? String(v) : String("Todos"); }); seg(3, "xp", "Transposição", x, yd + 84, 112, sa({ "-12", "0", "+12" }), "Transpõe o que chega do teclado, em semitons");
        x += 140; sec(3, "Entrada de áudio", x, yd, R - x, 200, "xon"); knob(3, "xlvl", "Nível", x + 32, yd + 24, "Volume do áudio externo que passa pelo filtro"); knob(3, "xthr", "Limiar", x + 104, yd + 24, "Volume que dispara a nota"); seg(3, "xmode", "Disparo", x, yd + 126, R - x, sa({ "Pelas teclas", "Pelo sinal" }), "Quem abre os envelopes");
        for (auto& c : ctl) c->toFront(false);
    }

    void header() {
        const int y = 22; pv.setBounds(352, y, 426, 44); kPrev.setBounds(306, y, 40, 44); kNext.setBounds(784, y, 40, 44); int x = 846;
        auto chev = [](float d) { Path p; p.startNewSubPath(-3 * d, -6); p.lineTo(3 * d, 0); p.lineTo(-3 * d, 6); return p; }; kPrev.icon = chev(-1); kNext.icon = chev(1);
        kA.setBounds(x, y + 6, 32, 32); kB.setBounds(x + 34, y + 6, 32, 32); kCopy.setBounds(x + 70, y + 6, 88, 32); x += 172; kUndo.setBounds(x, y + 6, 34, 32); kRedo.setBounds(x + 38, y + 6, 34, 32); x += 86; kSave.setBounds(x, y + 6, 74, 32); kMenu.setBounds(x + 80, y + 6, 36, 32);
        auto arr = [](float d) { Path p; p.startNewSubPath(-6 * d, -2); p.quadraticTo(2 * d, -7, 6 * d, 5); p.startNewSubPath(-6 * d, -7); p.lineTo(-6 * d, -2); p.lineTo(-1 * d, -1.5f); return p; }; kUndo.icon = arr(1); kRedo.icon = arr(-1);
        { Path p; for (float q : { -5.0f, 0.0f, 5.0f }) { p.startNewSubPath(-7, q); p.lineTo(7, q); } kMenu.icon = p; }
        kPrev.setTooltip("Preset anterior"); kNext.setTooltip(U8("Próximo preset")); kA.setTooltip(U8("Compara dois ajustes: versão A")); kB.setTooltip(U8("Compara dois ajustes: versão B")); kCopy.setTooltip(U8("Copia o ajuste atual para o outro lado")); kUndo.setTooltip("Desfazer"); kRedo.setTooltip("Refazer"); kSave.setTooltip("Salva o som atual nos seus presets"); kMenu.setTooltip("Importar, exportar e tamanho da janela");
        kPrev.onClick = [this] { const int n = proc.getNumPrograms(); prog((proc.getCurrentProgram() + n - 1) % n); }; kNext.onClick = [this] { prog((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); };
        pv.onOpen = [this] { presetMenu(); }; kSave.onClick = [this] { saveDlg(); }; kMenu.onClick = [this] { menu(); };
        kA.lit = true; kA.onClick = [this] { side(0); }; kB.onClick = [this] { side(1); }; kCopy.onClick = [this] { slot[1 - cur] = read(); hintText(U8("Ajuste copiado para ") + (cur ? "A" : "B")); };
        kUndo.enabledIf = [this] { return !und.empty(); }; kRedo.enabledIf = [this] { return !red.empty(); };
        kUndo.onClick = [this] { red.push_back(read()); auto v = und.back(); und.pop_back(); write(v); kUndo.repaint(); kRedo.repaint(); }; kRedo.onClick = [this] { und.push_back(read()); auto v = red.back(); red.pop_back(); write(v); kUndo.repaint(); kRedo.repaint(); };
        const char* tn[] = { "Modulação", "Efeitos", "Arpejador", "Controle" }; for (int i = 0; i < 4; i++) { tabs[i].text = U8(tn[i]); tabs[i].setBounds(L + i * 124, 481, 120, 28); addAndMakeVisible(tabs[i]); tabs[i].onClick = [this, i] { setTab(i); }; }
    }
    void setTab(int t) { tab = t; for (int i = 0; i < 4; i++) { tabs[i].lit = i == t; tabs[i].repaint(); } for (auto& c : ctl) { const int q = tabOf[c.get()]; c->setVisible(q < 0 || q == t); } bg = {}; repaint(); }

    // ----- comparar, desfazer
    std::vector<float> read() const { std::vector<float> v; for (auto* q : proc.getParameters()) v.push_back(q->getValue()); return v; }
    void write(const std::vector<float>& v) { int i = 0; for (auto* q : proc.getParameters()) { if (i < (int)v.size() && std::abs(q->getValue() - v[(size_t)i]) > 1e-7f) { q->beginChangeGesture(); q->setValueNotifyingHost(v[(size_t)i]); q->endChangeGesture(); } i++; } }
    void pushUndo() { const auto now = Time::getMillisecondCounter(); if (now - lastPush < 350 && !und.empty()) { lastPush = now; return; } lastPush = now; und.push_back(read()); if (und.size() > 60) und.erase(und.begin()); red.clear(); kUndo.repaint(); kRedo.repaint(); }
    void side(int s) { if (s == cur) return; slot[cur] = read(); cur = s; if (slot[s].empty()) slot[s] = slot[1 - s]; write(slot[s]); kA.lit = !s; kB.lit = s; kA.repaint(); kB.repaint(); kCopy.text = s ? U8("Copiar B→A") : U8("Copiar A→B"); kCopy.repaint(); }

    // ----- presets
    void prog(int i) { lastPush = 0; pushUndo(); lastPush = 0; proc.setCurrentProgram(i); refreshPreset(true); }
    bool isEdited() const { const int p = proc.getCurrentProgram(); if (p < 0 || p >= aura::kNumFactory) return false; for (int i = 0; i < aura::NP; i++) { auto* q = proc.apvts.getParameter(aura::kDefs[i].id); if (std::abs(q->getValue() - q->convertTo0to1(aura::kFactory[p].v[i])) > 0.002f) return true; } return false; }
    void refreshPreset(bool force) { const int p = proc.getCurrentProgram(), n = proc.getNumPrograms(); const bool e = isEdited(); if (!force && p == lastProg && n == lastN && e == pv.edited) return; lastProg = p; lastN = n; pv.edited = e; pv.num = String(p + 1).paddedLeft('0', 2); pv.name = proc.getProgramName(p).replace(" (meu)", ""); pv.sub = e ? "Editado" : (p < aura::kNumFactory ? U8("Fábrica") : "Meu preset"); pv.repaint(); }
    void presetMenu() {
        PopupMenu m; const int nf = aura::kNumFactory, n = proc.getNumPrograms(), c = proc.getCurrentProgram(); m.addSectionHeader(U8("Fábrica")); for (int i = 0; i < nf; i++) { if (i && i % 14 == 0) m.addColumnBreak(); m.addItem(i + 1, String(i + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == c); }
        if (n > nf) { m.addColumnBreak(); m.addSectionHeader("Meus presets"); for (int i = nf; i < n; i++) m.addItem(i + 1, proc.getProgramName(i).replace(" (meu)", ""), true, i == c); }
        m.setLookAndFeel(&getLookAndFeel()); m.showMenuAsync(PopupMenu::Options().withTargetComponent(pv).withMinimumWidth(pv.getWidth()), [w = SafePointer<AuraPanel>(this)](int r) { if (w && r > 0) w->prog(r - 1); });
    }
    void saveDlg() {
        auto* w = new AlertWindow("Salvar preset", U8("Nome (até 18 letras). Um nome que já existe é substituído."), MessageBoxIconType::NoIcon, this); w->setLookAndFeel(&getLookAndFeel()); w->addTextEditor("nome", proc.getCurrentProgram() >= aura::kNumFactory ? pv.name : String(), ""); w->addButton("Salvar", 1, KeyPress(KeyPress::returnKey)); w->addButton("Cancelar", 0, KeyPress(KeyPress::escapeKey));
        w->enterModalState(true, ModalCallbackFunction::create([s = SafePointer<AuraPanel>(this), w](int r) { if (r == 1 && s && w->getTextEditorContents("nome").trim().isNotEmpty()) { s->proc.saveUserPreset(w->getTextEditorContents("nome")); s->refreshPreset(true); } w->setLookAndFeel(nullptr); delete w; }), false);
    }
    void menu() {
        PopupMenu m, s; int i = 10; for (auto* t : { "80%", "100%", "120%", "150%" }) s.addItem(i++, t); m.addItem(1, "Importar presets..."); m.addItem(2, "Exportar meus presets...", proc.userCount() > 0); m.addSeparator(); m.addSubMenu("Tamanho da janela", s); m.addSeparator(); m.addItem(3, U8("AURA Synth · © 2026 Thiago Rodrigo Galvão (Ledix Plugins)"), false);
        m.setLookAndFeel(&getLookAndFeel()); m.showMenuAsync(PopupMenu::Options().withTargetComponent(kMenu), [w = SafePointer<AuraPanel>(this)](int r) { if (!w) return; if (r == 1) w->imp(); else if (r == 2) w->exp(); else if (r >= 10 && w->onScale) w->onScale(std::array<float, 4>{ 0.8f, 1.0f, 1.2f, 1.5f }[(size_t)(r - 10)]); });
    }
    void imp() { chooser = std::make_unique<FileChooser>("Importar presets (backup .json do AURA)", File(), "*.json"); chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [s = SafePointer<AuraPanel>(this)](const FileChooser& f) { const auto q = f.getResult(); if (s && q.existsAsFile()) { const int n = s->proc.importJson(q); s->hintText(String(n) + (n == 1 ? " preset importado" : " presets importados")); s->refreshPreset(true); } }); }
    void exp() { chooser = std::make_unique<FileChooser>("Exportar meus presets", File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("aura-presets.json"), "*.json"); chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [s = SafePointer<AuraPanel>(this)](const FileChooser& f) { const auto q = f.getResult(); if (s && q != File()) s->hintText(s->proc.exportJson(q.withFileExtension("json")) ? "Presets exportados" : U8("Não consegui gravar o arquivo")); }); }

    // ----- linha de ajuda e estados
    String flash; int flashT = 0;
    void hintText(const String& s) { flash = s; flashT = 60; repaint(0, H - 40, W, 40); }
    void hint() { repaint(0, H - 40, W, 40); }
    void syncDims() {
        auto v = [this](const char* i) { return proc.apvts.getRawParameterValue(i)->load(); }; auto dm = [this](std::initializer_list<const char*> l, bool d) { for (auto* i : l) by[i]->setDim(d); };
        const bool rg = v("rg") > 0.5f; dm({ "lvl" }, v("e1") < 0.5f); dm({ "wave" }, v("e1") < 0.5f && !rg); dm({ "l2" }, v("e2") < 0.5f); dm({ "w2", "o2", "d2", "sync" }, v("e2") < 0.5f && !rg && v("of") < 0.001f); dm({ "l3" }, v("e3") < 0.5f); dm({ "w3" }, v("e3") < 0.5f && v("lsr") != 1 && !(v("mm") > 0.5f && v("ma") < 0.5f)); dm({ "pw1" }, v("wave") != 2 || (v("e1") < 0.5f && !rg)); dm({ "pw2" }, v("w2") != 2 || (v("e2") < 0.5f && !rg)); dm({ "ud" }, v("un") < 0.5f || v("e1") < 0.5f || rg); dm({ "un" }, v("e1") < 0.5f || rg);
        dm({ "fm", "pol" }, v("fk") > 0.5f); const bool mm = v("mm") > 0.5f; dm({ "ma", "mb", "mx", "mo", "mf" }, !mm); dm({ "lsr" }, mm);
        const int d = roundToInt(v("fxd")), m = roundToInt(v("fxm")); dm({ "fxdr", "fxdp" }, d != 1 && d != 2); dm({ "fxcr", "fxcb" }, d != 3); dm({ "fxdl" }, d == 0); dm({ "fxmr", "fxmd" }, m < 1 || m > 3); dm({ "fxmf", "fxmn" }, m != 2 && m != 3); dm({ "fxrf" }, m != 4); dm({ "fxmb" }, m == 0); dm({ "fxrt", "fxrm", "fxrh", "fxrl" }, v("fxrv") < 0.5f); dm({ "dt", "df" }, v("dm") < 0.005f);
        const bool ar = v("arpon") > 0.5f; dm({ "arppat", "arpdiv", "arpoct", "arplatch", "arpgate", "arpsw", "arpsync" }, !ar); dm({ "arpbpm" }, !ar || v("arpsync") > 0.5f); const bool x = v("xon") > 0.5f; dm({ "xlvl", "xmode" }, !x); dm({ "xthr" }, !x || v("xmode") < 0.5f);
    }
    void poll(int t) { fv.poll(); meter.push(proc.uiPeak[0].exchange(0), proc.uiPeak[1].exchange(0)); if (t % 3 == 0) { ef.poll(); ea.poll(); syncDims(); } if (t % 6 == 0) refreshPreset(false); if (flashT > 0 && --flashT == 0) { flash = {}; hint(); } }

    // ----- fundo (desenhado uma vez por tamanho)
    static void wood(Graphics& g, Rectangle<float> r) { g.setColour(Colour(0xff4f2e17)); g.fillRect(r); Random q(7); for (int i = 0; i < 26; i++) { const float x = r.getX() + q.nextFloat() * r.getWidth(); Path p; p.startNewSubPath(x, r.getY()); for (int k = 1; k <= 8; k++) p.lineTo(x + (q.nextFloat() - 0.5f) * 2.4f, r.getY() + r.getHeight() * k / 8); g.setColour((q.nextBool() ? Colour(0xff2f190b) : Colour(0xff70452a)).withAlpha(0.25f + q.nextFloat() * 0.35f)); g.strokePath(p.createPathWithRoundedCorners(30), PathStrokeType(0.5f + q.nextFloat() * 1.1f)); } }
    static void wordmark(Graphics& g, Point<float> o, float s) {
        const auto t = AffineTransform::scale(s).translated(o); auto st = [&](Path p, float w, Colour c, bool round) { p.applyTransform(t); g.setColour(c); g.strokePath(p, PathStrokeType(w * s, round ? PathStrokeType::curved : PathStrokeType::mitered, round ? PathStrokeType::rounded : PathStrokeType::butt)); };
        Path p; p.startNewSubPath(20, 148); p.lineTo(70, 16); p.lineTo(120, 148); p.startNewSubPath(160, 16); p.lineTo(160, 96); p.cubicTo(160, 149, 240, 149, 240, 96); p.lineTo(240, 16); p.startNewSubPath(290, 148); p.lineTo(290, 27); p.lineTo(337, 27); p.cubicTo(379, 27, 379, 91, 337, 91); p.lineTo(290, 91); p.startNewSubPath(334, 91); p.lineTo(378, 148); p.startNewSubPath(420, 148); p.lineTo(470, 16); p.lineTo(520, 148); st(p, 22, cText, false);
        Path q; q.startNewSubPath(40, 104); q.cubicTo(52, 84, 58, 84, 70, 104); q.cubicTo(82, 124, 88, 124, 100, 104); q.startNewSubPath(440, 108); q.lineTo(456, 108); q.lineTo(456, 92); q.lineTo(484, 92); q.lineTo(484, 108); q.lineTo(500, 108); st(q, 9, accent().main, true);
    }
    void paintBg(Graphics& g) {
        g.fillAll(cPanel); g.setColour(cDeck); g.fillRect(20, 508, W - 40, H - 508 - 36); g.setColour(cEdge); g.fillRect(20, 508, W - 40, 1); g.fillRect(20, H - 36, W - 40, 1);
        wood(g, { 0, 0, 20, (float)H }); wood(g, { (float)W - 20, 0, 20, (float)H }); g.setColour(Colours::black.withAlpha(0.6f)); g.fillRect(20, 0, 1, H); g.fillRect(W - 21, 0, 1, H);
        wordmark(g, { 38, 26 }, 0.245f); g.setFont(fBold(12.0f, 0.34f)); g.setColour(cSoft); g.drawText("SYNTH", 184, 46, 90, 18, Justification::centredLeft, false);
        for (auto& s : secs) { if (s.tab >= 0 && s.tab != tab) continue; g.setFont(fBold(11.5f, 0.12f)); g.setColour(cText); g.drawText(s.t, s.x + (s.power ? 21 : 0), s.y - 1, s.w, 18, Justification::centredLeft, false); }
        g.setColour(cLine); g.fillRect(L, 254, R - L, 1); auto v = [&](int x, int y, int h) { g.fillRect(x, y, 1, h); }; for (int x : { 322, 614, 906 }) v(x, 84, 158); for (int x : { 540, 804, 1068 }) v(x, 266, 200);
        static const std::vector<int> d[4] = { { 356, 724, 914 }, { 340, 702, 918 }, { 558, 798 }, { 358, 630, 874, 1014 } }; for (int x : d[tab]) v(x, 520, 200);
        if (ldx.isValid()) g.drawImage(ldx, Rectangle<float>(L, H - 29, 42, 21.6f), RectanglePlacement::centred);
    }
    void paint(Graphics& g) override {
        const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); if (!bg.isValid() || std::abs(bg.getWidth() - W * sc) > 1) { bg = Image(Image::RGB, roundToInt(W * sc), roundToInt(H * sc), false); Graphics b(bg); b.addTransform(AffineTransform::scale(bg.getWidth() / (float)W)); paintBg(b); }
        g.drawImage(bg, getLocalBounds().toFloat());
        auto r = Rectangle<int>(L + 56, H - 32, R - L - 56, 28); g.setFont(fLabel(12.0f));
        if (flash.isNotEmpty()) { g.setColour(accent().main); g.drawText(flash, r, Justification::centredLeft, false); }
        else if (hover) { const auto t = hover->label + "   " + hover->valueText(); g.setColour(cText); g.drawText(t, r, Justification::centredLeft, false); GlyphArrangement ga; ga.addLineOfText(g.getCurrentFont(), t, 0, 0); g.setColour(cSoft); g.drawText(hover->tip, r.withTrimmedLeft((int)ga.getBoundingBox(0, -1, true).getWidth() + 22), Justification::centredLeft, false); }
        else { g.setColour(cFaint); g.drawText(U8("Duplo clique: valor padrão     Shift: ajuste fino     Clique no número: digitar"), r, Justification::centredLeft, false); }
        g.setColour(cFaint); g.setFont(fLabel(11.0f)); g.drawText("Ledix Plugins", r, Justification::centredRight, false);
    }
};

// ---------- janela ----------
AuraEditor::AuraEditor(AuraProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    setLookAndFeel(&look); setOpaque(true); panel = std::make_unique<AuraPanel>(p); addAndMakeVisible(*panel); panel->setBounds(0, 0, W, H);
    panel->onScale = [this](float s) { setSize(roundToInt(W * s * 0.9f), roundToInt(H * s * 0.9f)); };
    proc.onPresetsChanged = [s = Component::SafePointer<AuraEditor>(this)] { MessageManager::callAsync([s] { if (s) s->panel->refreshPreset(true); }); };
    setResizable(true, true); getConstrainer()->setFixedAspectRatio((double)W / H); setResizeLimits(W * 65 / 100, H * 65 / 100, W * 2, H * 2);
    setSize(W * 9 / 10, H * 9 / 10); startTimerHz(30);
}
AuraEditor::~AuraEditor() { stopTimer(); proc.onPresetsChanged = nullptr; panel.reset(); setLookAndFeel(nullptr); }
void AuraEditor::setTab(int t) { panel->setTab(t); }
StringArray AuraEditor::controlIds() const { StringArray a; for (auto& k : panel->by) a.add(k.first); return a; }
void AuraEditor::timerCallback() { if (isShowing()) panel->poll(++tick); }
void AuraEditor::paint(Graphics& g) { g.fillAll(Colour(0xff0b0c0d)); }
void AuraEditor::resized() { const float s = jmin(getWidth() / (float)W, getHeight() / (float)H); panel->setTransform(AffineTransform::scale(s).translated((getWidth() - W * s) / 2, (getHeight() - H * s) / 2)); }
