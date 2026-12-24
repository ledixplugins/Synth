// AURA Synth (plugin) - Copyright (c) 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados.
#pragma once
#include "PluginProcessor.h"
#include "Ledix.h"

class AuraPanel;
class AuraEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    static constexpr int W = 1280, H = 772;      // painel desenhado nesta medida e ampliado em vetor
    explicit AuraEditor(AuraProcessor&);
    ~AuraEditor() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void setTab(int);                            // usado também pelos testes de tela
    juce::StringArray controlIds() const;        // parâmetros que têm controle na tela
private:
    void timerCallback() override;
    AuraProcessor& proc;
    ledix::Look look;
    std::unique_ptr<AuraPanel> panel;
    juce::TooltipWindow tips { this, 700 };
    int tick = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AuraEditor)
};
