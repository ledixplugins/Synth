// Ledix Plugins - sistema visual da família AURA (JUCE). Copyright (c) 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
// Cores, fontes e controles usados pelos plugins. Só desenho e interação: não conhece o motor de som.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AuraAssets.h"

namespace ledix {
using namespace juce;

// ---------- cores ----------
const Colour cPanel(0xff191b1e), cDeck(0xff141618), cWell(0xff0b0c0d), cEdge(0xff33363b), cLine(0xff2b2e33), cKey(0xff26292d), cKeyHi(0xff3b3f45),
             cText(0xffe9ebed), cSoft(0xffaab0b7), cFaint(0xff747b84), cDotOff(0xff43484f), cSignal(0xff4fd08a), cHot(0xffff5a40);
struct Accent { Colour main { 0xffffab2e }, display { 0xff8fe6f7 }; };          // cada produto troca só isto
inline Accent& accent() { static Accent a; return a; }

// ---------- fontes ----------
inline Typeface::Ptr face(int k) {
    static Typeface::Ptr f[3] = { Typeface::createSystemTypefaceFor(AuraAssets::LedixLabel_ttf, AuraAssets::LedixLabel_ttfSize),
        Typeface::createSystemTypefaceFor(AuraAssets::LedixBold_ttf, AuraAssets::LedixBold_ttfSize), Typeface::createSystemTypefaceFor(AuraAssets::LedixValue_ttf, AuraAssets::LedixValue_ttfSize) };
    return f[k];
}
inline Font fLabel(float h) { return Font(FontOptions(face(0)).withPointHeight(h)); }
inline Font fBold(float h, float track = 0) { return Font(FontOptions(face(1)).withPointHeight(h)).withExtraKerningFactor(track); }
inline Font fValue(float h) { return Font(FontOptions(face(2)).withPointHeight(h)); }

// ---------- texto de um parâmetro (número certo, unidade certa) ----------
struct Fmt {
    std::function<double(float)> num;      // valor do parâmetro -> número mostrado
    std::function<String(double)> txt;     // número mostrado -> texto
    bool secs = false;                     // aceita "1.2 s" na digitação
    std::function<String(String)> pre;     // textos especiais ("A 50%", "Livre") -> número
    String text(float v) const { return txt(num(v)); }
    // o que o usuário digitou -> valor do parâmetro (busca no próprio mapa, então nunca diverge do que é mostrado)
    float parse(String s, const NormalisableRange<float>& r) const {
        if (pre) s = pre(s);
        double t = s.replaceCharacter(',', '.').retainCharacters("0123456789.-").getDoubleValue();
        if (secs && s.containsIgnoreCase("s") && !s.containsIgnoreCase("ms")) t *= 1000;
        if (s.containsIgnoreCase("k")) t *= 1000;
        float lo = 0, hi = 1; const bool up = num(r.convertFrom0to1(1)) >= num(r.convertFrom0to1(0));
        for (int i = 0; i < 40; i++) { const float m = (lo + hi) / 2; if ((num(r.convertFrom0to1(m)) < t) == up) lo = m; else hi = m; }
        const float a = r.convertFrom0to1(lo), b = r.convertFrom0to1(hi); return std::abs(num(a) - t) < std::abs(num(b) - t) ? a : b;
    }
};

// ---------- base ----------
struct Ctl : Component {
    RangedAudioParameter& par; String label, tip; bool dim = false;
    std::unique_ptr<ParameterAttachment> att; float val = 0;
    std::function<void()> beforeEdit; std::function<void(Ctl*)> onHover;
    Ctl(RangedAudioParameter& p, const String& l) : par(p), label(l) { }
    void attach() { att = std::make_unique<ParameterAttachment>(par, [this](float v) { val = v; changed(); repaint(); }); att->sendInitialUpdate(); }
    virtual void changed() {}
    virtual String valueText() const { return par.getCurrentValueAsText(); }
    void setDim(bool d) { if (d != dim) { dim = d; repaint(); } }
    float k() const { return dim ? 0.38f : 1.0f; }
    void edit(float v) { if (beforeEdit) beforeEdit(); att->setValueAsCompleteGesture(v); }
    void mouseEnter(const MouseEvent&) override { if (onHover) onHover(this); repaint(); }
    void mouseExit(const MouseEvent&) override { if (onHover) onHover(nullptr); repaint(); }
};

// ---------- knob: anel de pontos (a assinatura da família) + botão de alumínio ----------
struct Knob : Ctl {
    Fmt fmt; float dia; bool big, bipolar; std::unique_ptr<TextEditor> ed; bool drag = false; float startN = 0; Point<float> lastP; float acc = 0;
    static constexpr int kDots = 25; static constexpr float A0 = -2.356194f, A1 = 2.356194f;
    Knob(RangedAudioParameter& p, const String& l, Fmt f, float d) : Ctl(p, l), fmt(std::move(f)), dia(d), big(d > 56) { auto r = p.getNormalisableRange(); bipolar = r.start < 0 && r.end > 0; attach(); setRepaintsOnMouseActivity(false); }
    String valueText() const override { return fmt.text(val); }
    Point<float> centre() const { return { getWidth() / 2.0f, dia / 2 + (big ? 14.0f : 10.0f) }; }
    void paint(Graphics& g) override {
        const auto c = centre(); const float R = dia / 2, n = par.convertTo0to1(val), zero = bipolar ? par.convertTo0to1(0) : 0.0f, a = A0 + n * (A1 - A0); const auto acc_ = accent().main;
        const bool hot = drag || isMouseOverOrDragging();
        for (int i = 0; i < kDots; i++) {
            const float t = i / (float)(kDots - 1), an = A0 + t * (A1 - A0); const bool on = t >= jmin(n, zero) - 0.012f && t <= jmax(n, zero) + 0.012f && (std::abs(n - zero) > 0.004f || (bipolar && std::abs(t - zero) < 0.02f));
            const float rr = R + (big ? 9.0f : 6.6f), ds = (on ? 1.55f : 1.15f) * (big ? 1.35f : 1.0f);
            g.setColour((on ? acc_ : cDotOff).withMultipliedAlpha(k())); g.fillEllipse(Rectangle<float>(ds * 2, ds * 2).withCentre(c.getPointOnCircumference(rr, an)));
        }
        g.setColour(Colours::black.withAlpha(0.45f)); g.fillEllipse(Rectangle<float>(R * 2, R * 2).withCentre(c.translated(0, 2.2f)));
        g.setColour(Colour(0xff0e0f11)); g.fillEllipse(Rectangle<float>(R * 2, R * 2).withCentre(c));                                   // saia
        g.setColour(cKeyHi); g.drawEllipse(Rectangle<float>(R * 2 - 1, R * 2 - 1).withCentre(c), 1.0f);
        const float r2 = R * 0.77f; g.setColour(Colour(0xffc3c7cc).withMultipliedBrightness(dim ? 0.42f : (hot ? 1.1f : 1.0f))); g.fillEllipse(Rectangle<float>(r2 * 2, r2 * 2).withCentre(c));   // tampa de alumínio, cor chapada
        g.setColour(Colours::white.withAlpha(dim ? 0.12f : 0.5f)); Path hi; hi.addCentredArc(c.x, c.y, r2 - 0.7f, r2 - 0.7f, 0, -1.1f, 1.1f, true); g.strokePath(hi, PathStrokeType(1.2f));
        Path ind; ind.addRoundedRectangle(-1.6f * (big ? 1.4f : 1.0f), -r2 + 1.5f, 3.2f * (big ? 1.4f : 1.0f), r2 * 0.62f, 1.4f); g.setColour(Colour(0xff121315)); g.fillPath(ind, AffineTransform::rotation(a).translated(c.x, c.y));
        const float y = c.y + R + (big ? 14.0f : 8.5f);
        g.setFont(fLabel(big ? 12.5f : 11.0f)); g.setColour(cText.withMultipliedAlpha(k())); g.drawFittedText(label, Rectangle<float>(0, y, (float)getWidth(), 14).toNearestInt(), Justification::centred, 1, 0.8f);
        if (!ed) { g.setFont(fValue(big ? 14.0f : 11.5f)); g.setColour((hot ? Colours::white : acc_).withMultipliedAlpha(k())); g.drawText(valueText(), valueBox(), Justification::centred, false); }
    }
    Rectangle<int> valueBox() const { return { 0, roundToInt(centre().y + dia / 2 + (big ? 28.0f : 22.0f)), getWidth(), big ? 18 : 15 }; }
    void mouseDown(const MouseEvent& e) override {
        if (valueBox().contains(e.getPosition())) return;
        if (e.mods.isPopupMenu() || e.mods.isAltDown()) { edit(par.convertFrom0to1(par.getDefaultValue())); return; }
        if (beforeEdit) beforeEdit(); drag = true; acc = par.convertTo0to1(val); lastP = e.position; att->beginGesture(); e.source.enableUnboundedMouseMovement(true); repaint();
    }
    void mouseDrag(const MouseEvent& e) override {
        if (!drag) return; const auto d = e.position - lastP; lastP = e.position;
        acc = jlimit(0.0f, 1.0f, acc + (d.x - d.y) * (e.mods.isShiftDown() || e.mods.isCommandDown() ? 0.0006f : 0.0050f)); att->setValueAsPartOfGesture(par.convertFrom0to1(acc)); if (onHover) onHover(this);
    }
    void mouseUp(const MouseEvent& e) override {
        if (drag) { drag = false; att->endGesture(); e.source.enableUnboundedMouseMovement(false); repaint(); }
        else if (valueBox().contains(e.getPosition()) && e.mouseWasClicked()) openEditor();
    }
    void mouseDoubleClick(const MouseEvent& e) override { if (!valueBox().contains(e.getPosition())) edit(par.convertFrom0to1(par.getDefaultValue())); }
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) override { const float s = (w.isReversed ? -w.deltaY : w.deltaY) * (e.mods.isShiftDown() ? 0.02f : 0.12f); if (s != 0) { edit(par.convertFrom0to1(jlimit(0.0f, 1.0f, par.convertTo0to1(val) + s))); if (onHover) onHover(this); } }
    void openEditor() {
        ed = std::make_unique<TextEditor>(); addAndMakeVisible(*ed); ed->setBounds(valueBox().expanded(0, 3)); ed->setFont(fValue(12.0f)); ed->setJustification(Justification::centred); ed->setText(valueText()); ed->selectAll(); ed->grabKeyboardFocus();
        auto done = [this](bool ok) { if (!ed) return; const auto t = ed->getText(); auto old = std::move(ed); old->setVisible(false); if (ok && t != valueText() && (fmt.pre || t.containsAnyOf("0123456789"))) edit(fmt.parse(t, par.getNormalisableRange()));
            MessageManager::callAsync([o = std::shared_ptr<TextEditor>(std::move(old))] {}); repaint(); };
        ed->onReturnKey = [done] { done(true); }; ed->onEscapeKey = [done] { done(false); }; ed->onFocusLost = [done] { done(true); }; repaint();
    }
};

// ---------- chave liga/desliga: tecla com luz ----------
struct Switch : Ctl {
    Switch(RangedAudioParameter& p, const String& l) : Ctl(p, l) { attach(); }
    bool on() const { return val > 0.5f; }
    String valueText() const override { return String::fromUTF8(on() ? "Ligado" : "Desligado"); }
    void paint(Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f); const auto a = accent().main;
        g.setColour(on() ? a.withAlpha(0.16f * k()).overlaidWith(Colours::transparentBlack) : cKey.withMultipliedAlpha(k())); g.fillRoundedRectangle(r, 4);
        g.setColour((on() ? a : (isMouseOver() ? cSoft : cEdge)).withMultipliedAlpha(k())); g.drawRoundedRectangle(r, 4, 1);
        auto led = Rectangle<float>(6, 6).withCentre({ r.getX() + 11, r.getCentreY() }); g.setColour((on() ? a : cDotOff).withMultipliedAlpha(k())); g.fillEllipse(led);
        g.setColour((on() ? cText : cSoft).withMultipliedAlpha(k())); g.setFont(fLabel(11.0f)); g.drawFittedText(label, getLocalBounds().withTrimmedLeft(19).withTrimmedRight(5), Justification::centredLeft, 1, 0.8f);
    }
    void mouseDown(const MouseEvent&) override { edit(on() ? 0.0f : 1.0f); if (onHover) onHover(this); }
};
// ligar/desligar uma seção, no título
struct Power : Switch {
    using Switch::Switch;
    void paint(Graphics& g) override {
        auto c = getLocalBounds().toFloat().withSizeKeepingCentre(15, 15); const auto a = accent().main; g.setColour(on() ? a : (isMouseOver() ? cSoft : cFaint));
        Path p; p.addCentredArc(c.getCentreX(), c.getCentreY(), 5.6f, 5.6f, 0, 0.62f, MathConstants<float>::twoPi - 0.62f, true); p.startNewSubPath(c.getCentreX(), c.getY() + 0.5f); p.lineTo(c.getCentreX(), c.getCentreY() - 1); g.strokePath(p, PathStrokeType(1.8f, PathStrokeType::curved, PathStrokeType::rounded));
    }
};

// ---------- seleção com todas as opções à vista (texto ou desenho de onda) ----------
struct Seg : Ctl {
    StringArray opts, names; bool waves; int first; bool title;
    Seg(RangedAudioParameter& p, const String& l, StringArray o, StringArray n = {}, bool w = false, int firstVal = 0, bool showTitle = true) : Ctl(p, l), opts(std::move(o)), names(std::move(n)), waves(w), first(firstVal), title(showTitle) { attach(); }
    int idx() const { return jlimit(0, opts.size() - 1, roundToInt(val) - first); }
    String valueText() const override { return names.size() ? names[idx()] : opts[idx()]; }
    Rectangle<float> strip() const { return getLocalBounds().toFloat().withTrimmedTop(title ? 16.0f : 0.0f).reduced(0.5f); }
    static Path wave(const String& w, Rectangle<float> r) {
        Path p; const float x = r.getX(), y = r.getY(), W = r.getWidth(), H = r.getHeight(), b = y + H, m = y + H / 2;
        if (w == "tri") { p.startNewSubPath(x, b); p.lineTo(x + W / 2, y); p.lineTo(x + W, b); }
        else if (w == "saw") { p.startNewSubPath(x, b); p.lineTo(x + W * 0.9f, y); p.lineTo(x + W * 0.9f, b); }
        else if (w == "sqr") { p.startNewSubPath(x, b); p.lineTo(x, y); p.lineTo(x + W / 2, y); p.lineTo(x + W / 2, b); p.lineTo(x + W, b); p.lineTo(x + W, y); }
        else if (w == "rsaw") { p.startNewSubPath(x + W * 0.1f, b); p.lineTo(x + W * 0.1f, y); p.lineTo(x + W, b); }
        else if (w == "tsaw") { p.startNewSubPath(x, b); p.lineTo(x + W * 0.45f, y); p.lineTo(x + W * 0.7f, m); p.lineTo(x + W * 0.7f, b); p.lineTo(x + W, b - H * 0.3f); }
        else if (w == "rnd") { p.startNewSubPath(x, m); const float h[] = { 0.2f, 0.9f, 0.45f, 0.0f, 0.7f }; for (int i = 0; i < 5; i++) { p.lineTo(x + W * i / 5, y + H * h[i]); p.lineTo(x + W * (i + 1) / 5, y + H * h[i]); } }
        return p;
    }
    void paint(Graphics& g) override {
        if (title) { g.setFont(fLabel(11.0f)); g.setColour(cText.withMultipliedAlpha(k())); g.drawText(label, getLocalBounds().removeFromTop(14), Justification::centredLeft, false); }
        auto r = strip(); g.setColour(cWell); g.fillRoundedRectangle(r, 4); g.setColour(cEdge.withMultipliedAlpha(k())); g.drawRoundedRectangle(r, 4, 1);
        const float w = r.getWidth() / opts.size(); const auto a = accent().main;
        for (int i = 0; i < opts.size(); i++) {
            auto c = Rectangle<float>(r.getX() + i * w, r.getY(), w, r.getHeight()); const bool on = i == idx();
            if (on) { g.setColour(Colour(0xff3a3e44).withMultipliedAlpha(k())); g.fillRoundedRectangle(c.reduced(2), 3); g.setColour(a.withMultipliedAlpha(k())); g.fillRect(c.getX() + 7, c.getBottom() - 4.2f, w - 14, 1.8f); }
            else if (i > 0 && i - 1 != idx()) { g.setColour(cLine); g.fillRect(c.getX() - 0.5f, c.getY() + 6, 1.0f, c.getHeight() - 12); }
            g.setColour((on ? cText.interpolatedWith(a, 0.25f) : cSoft.withMultipliedAlpha(0.85f)).withMultipliedAlpha(k()));
            if (waves) g.strokePath(wave(opts[i], c.withSizeKeepingCentre(jmin(16.0f, w * 0.52f), 9)), PathStrokeType(1.6f, PathStrokeType::mitered, PathStrokeType::rounded));
            else { g.setFont(fLabel(11.0f)); g.drawFittedText(opts[i], c.reduced(2, 0).toNearestInt(), Justification::centred, 1, 0.75f); }
        }
    }
    void mouseDown(const MouseEvent& e) override { auto r = strip(); if (!r.contains(e.position)) return; edit((float)(first + jlimit(0, opts.size() - 1, (int)((e.position.x - r.getX()) / (r.getWidth() / opts.size()))))); if (onHover) onHover(this); }
};

// ---------- número inteiro com − e + ----------
struct Step : Ctl {
    std::function<String(int)> txt;
    Step(RangedAudioParameter& p, const String& l, std::function<String(int)> t) : Ctl(p, l), txt(std::move(t)) { attach(); }
    String valueText() const override { return txt(roundToInt(val)); }
    Rectangle<float> strip() const { return getLocalBounds().toFloat().withTrimmedTop(16).reduced(0.5f); }
    void paint(Graphics& g) override {
        g.setFont(fLabel(11.0f)); g.setColour(cText.withMultipliedAlpha(k())); g.drawText(label, getLocalBounds().removeFromTop(14), Justification::centredLeft, false);
        auto r = strip(); g.setColour(cWell); g.fillRoundedRectangle(r, 4); g.setColour(cEdge.withMultipliedAlpha(k())); g.drawRoundedRectangle(r, 4, 1);
        const float b = 22, y = r.getCentreY(); g.setColour(cSoft.withMultipliedAlpha(k())); g.fillRect(r.getX() + b / 2 - 4, y - 0.8f, 8.0f, 1.6f); g.fillRect(r.getRight() - b / 2 - 4, y - 0.8f, 8.0f, 1.6f); g.fillRect(r.getRight() - b / 2 - 0.8f, y - 4, 1.6f, 8.0f);
        g.setColour(accent().display.withMultipliedAlpha(k())); g.setFont(fValue(13.0f)); g.drawFittedText(valueText(), r.reduced(b, 0).toNearestInt(), Justification::centred, 1, 0.8f);
    }
    void mouseDown(const MouseEvent& e) override { auto r = strip(); if (!r.contains(e.position)) return; const auto g = par.getNormalisableRange(); edit(jlimit(g.start, g.end, val + (e.position.x < r.getCentreX() ? -1.0f : 1.0f))); if (onHover) onHover(this); }
};

// ---------- lista ----------
struct Pick : Ctl {
    StringArray opts;
    Pick(RangedAudioParameter& p, const String& l, StringArray o) : Ctl(p, l), opts(std::move(o)) { attach(); }
    String valueText() const override { return opts[roundToInt(val)]; }
    Rectangle<float> strip() const { return getLocalBounds().toFloat().withTrimmedTop(16).reduced(0.5f); }
    void paint(Graphics& g) override {
        g.setFont(fLabel(11.0f)); g.setColour(cText.withMultipliedAlpha(k())); g.drawText(label, getLocalBounds().removeFromTop(14), Justification::centredLeft, false);
        auto r = strip(); g.setColour(cWell); g.fillRoundedRectangle(r, 4); g.setColour((isMouseOver() ? cSoft : cEdge).withMultipliedAlpha(k())); g.drawRoundedRectangle(r, 4, 1);
        g.setColour(accent().display.withMultipliedAlpha(k())); g.setFont(fValue(12.0f)); g.drawFittedText(valueText(), r.withTrimmedLeft(9).withTrimmedRight(20).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        Path c; const float x = r.getRight() - 12, y = r.getCentreY(); c.startNewSubPath(x - 4, y - 2); c.lineTo(x, y + 2); c.lineTo(x + 4, y - 2); g.setColour(cSoft.withMultipliedAlpha(k())); g.strokePath(c, PathStrokeType(1.5f));
    }
    void mouseDown(const MouseEvent&) override {
        PopupMenu m; for (int i = 0; i < opts.size(); i++) m.addItem(i + 1, opts[i], true, i == roundToInt(val));
        m.setLookAndFeel(&getLookAndFeel()); m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth()), [w = Component::SafePointer<Pick>(this)](int r) { if (w && r > 0) w->edit((float)(r - 1)); });
    }
};

// ---------- botão comum ----------
struct Key : Component, SettableTooltipClient {
    String text; bool lit = false; Path icon; std::function<void()> onClick; std::function<bool()> enabledIf;
    explicit Key(const String& t = {}) : text(t) { setRepaintsOnMouseActivity(true); }
    void paint(Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f); const bool en = !enabledIf || enabledIf(); const float al = en ? 1.0f : 0.35f;
        g.setColour(lit ? accent().main : (isMouseButtonDown() && en ? cWell : cKey)); g.fillRoundedRectangle(r, 4); g.setColour((isMouseOver() && en ? cSoft : cEdge).withMultipliedAlpha(al)); g.drawRoundedRectangle(r, 4, 1);
        g.setColour((lit ? Colour(0xff17120a) : cText).withMultipliedAlpha(al));
        if (!icon.isEmpty()) g.strokePath(icon, PathStrokeType(1.7f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(getWidth() / 2.0f, getHeight() / 2.0f));
        else { g.setFont(fLabel(12.0f)); g.drawText(text, getLocalBounds(), Justification::centred, false); }
    }
    void mouseUp(const MouseEvent& e) override { if (e.mouseWasClicked() && onClick && (!enabledIf || enabledIf())) onClick(); }
};

// ---------- medidor de saída (dB de pico, escala real, luz de estouro que fica até clicar) ----------
struct Meter : Component, SettableTooltipClient {
    float db[2] = { -90, -90 }, hold[2] = { -90, -90 }; int hc[2] = {}; bool clip = false;
    static float pos(float d) { return d <= -60 ? 0.0f : (d >= 3 ? 1.0f : (d < -20 ? jmap(d, -60.0f, -20.0f, 0.0f, 0.42f) : jmap(d, -20.0f, 3.0f, 0.42f, 1.0f))); }
    void push(float l, float r) {
        const float in[2] = { l, r }; bool ch = false;
        for (int c = 0; c < 2; c++) { const float d = Decibels::gainToDecibels(in[c], -90.0f), n = jmax(d, db[c] - 1.3f); if (std::abs(n - db[c]) > 0.05f) ch = true; db[c] = jmax(-90.0f, n);
            if (d >= hold[c]) { hold[c] = d; hc[c] = 40; } else if (hc[c] > 0) hc[c]--; else if (hold[c] > -90) { hold[c] -= 1.0f; ch = true; } if (in[c] >= 0.999f && !clip) { clip = true; ch = true; } }
        if (ch) repaint();
    }
    void mouseDown(const MouseEvent&) override { clip = false; repaint(); }
    void paint(Graphics& g) override {
        const float W = 9, top = 14, H = getHeight() - top - 2; const float x[2] = { 0, W + 3 };
        g.setColour(clip ? cHot : cDotOff); g.fillRoundedRectangle(0, 0, 2 * W + 3, 7, 2);
        const int n = 30; const float sh = H / n;
        for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) { const float t = (i + 0.5f) / n; const bool on = t <= pos(db[c]), pk = hold[c] > -60 && std::abs(t - pos(hold[c])) < 0.5f / n; const Colour q = t > pos(-1) ? cHot : (t > pos(-9) ? accent().main : cSignal);
            g.setColour(on || pk ? q : q.withAlpha(0.10f)); g.fillRect(x[c], top + H - (i + 1) * sh + 1, W, sh - 1.4f); }
        g.setFont(fLabel(10.0f)); g.setColour(cSoft); for (int d : { 0, -6, -12, -20, -40 }) g.drawText(String(d).replaceCharacter('-', '-'), Rectangle<float>(2 * W + 8, top + H * (1 - pos((float)d)) - 6, 26, 12), Justification::centredLeft, false);
    }
};

// ---------- menus e caixas do JUCE com a mesma cara ----------
struct Look : LookAndFeel_V4 {
    Look() { setColour(PopupMenu::backgroundColourId, Colour(0xff141618)); setColour(PopupMenu::textColourId, cText); setColour(PopupMenu::highlightedBackgroundColourId, accent().main); setColour(PopupMenu::highlightedTextColourId, Colour(0xff17120a));
        setColour(TextEditor::backgroundColourId, cWell); setColour(TextEditor::textColourId, Colours::white); setColour(TextEditor::outlineColourId, cEdge); setColour(TextEditor::focusedOutlineColourId, accent().main); setColour(TextEditor::highlightColourId, accent().main.withAlpha(0.4f)); setColour(CaretComponent::caretColourId, accent().main);
        setColour(AlertWindow::backgroundColourId, cPanel); setColour(AlertWindow::textColourId, cText); setColour(AlertWindow::outlineColourId, cEdge); setColour(TextButton::buttonColourId, cKey); setColour(TextButton::textColourOffId, cText); setColour(ComboBox::outlineColourId, cEdge);
        setColour(TooltipWindow::backgroundColourId, Colour(0xff0b0c0d)); setColour(TooltipWindow::textColourId, cText); setColour(TooltipWindow::outlineColourId, cEdge); }
    Font getPopupMenuFont() override { return fLabel(13.0f); }
    Font getTextButtonFont(TextButton&, int) override { return fLabel(13.0f); }
    Font getAlertWindowTitleFont() override { return fBold(15.0f); }
    Font getAlertWindowMessageFont() override { return fLabel(13.0f); }
};
} // namespace ledix
