// AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
#include <JuceHeader.h>
#include "PluginProcessor.h"
#ifdef NOVO
#include "PluginEditor.h"
#endif
using namespace juce;
// uso: shot png largura altura programa | shot som
static uint64_t fnv(uint64_t h,const void*d,size_t n){auto*p=(const uint8_t*)d;while(n--){h^=*p++;h*=1099511628211ull;}return h;}
int main(int c,char**v){ ScopedJuceInitialiser_GUI g;
 if(String(v[1])=="som"){ // render determinístico dos presets + lista de parâmetros + estado
  { AuraProcessor p; uint64_t h=14695981039346656037ull; int n=0; for(auto*q:p.getParameters()){ auto*r=dynamic_cast<RangedAudioParameter*>(q); String s=r->paramID+"|"+r->getName(99)+"|"+String(r->getDefaultValue(),6)+"|"+String(r->getNumSteps()); for(int k=0;k<=20;k++) s<<"|"<<String(r->convertFrom0to1(k/20.f),6)<<r->getText(k/20.f,64); h=fnv(h,s.toRawUTF8(),s.getNumBytesAsUTF8()); n++; } printf("parametros %d %016llx\n",n,(unsigned long long)h); }
  for(int pr=0;pr<28;pr++){ AuraProcessor p; std::unique_ptr<AudioProcessorEditor> ed; if(c>2) ed.reset(p.createEditor()); p.setCurrentProgram(pr); p.prepareToPlay(48000,256); AudioBuffer<float> b(2,256); uint64_t h=14695981039346656037ull; for(int i=0;i<300;i++){ b.clear(); MidiBuffer m; if(i==2) m.addEvent(MidiMessage::noteOn(1,40,(uint8)100),10); if(i==90) m.addEvent(MidiMessage::noteOn(1,47,(uint8)70),3); if(i==200){m.addEvent(MidiMessage::noteOff(1,40),0);m.addEvent(MidiMessage::noteOff(1,47),0);} p.processBlock(b,m); h=fnv(h,b.getReadPointer(0),1024); h=fnv(h,b.getReadPointer(1),1024);} MemoryBlock mb; p.getStateInformation(mb); h=fnv(h,mb.getData(),mb.getSize()); printf("%02d %016llx pico %.3f\n",pr,(unsigned long long)h,b.getMagnitude(0,256)); }
  return 0; }
 AuraProcessor p; p.setCurrentProgram(atoi(v[4])); p.prepareToPlay(48000,256);
 std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); int w=atoi(v[2]),hh=atoi(v[3]); if(w) e->setSize(w,hh); 
#ifdef NOVO
 auto* ae=dynamic_cast<AuraEditor*>(e.get()); if(c>6) ae->setTab(atoi(v[6])); { auto ids=ae->controlIds(); int f=0; for(auto*q:p.getParameters()){ auto id=dynamic_cast<RangedAudioParameter*>(q)->paramID; if(!ids.contains(id)){ printf("SEM CONTROLE: %s\n",id.toRawUTF8()); f++; } } printf("controles %d, faltando %d\n",ids.size(),f); }
#endif
 printf("tamanho %d x %d\n",e->getWidth(),e->getHeight());
 { AudioBuffer<float> b(2,256); for(int i=0;i<60;i++){ b.clear(); MidiBuffer m; if(i==1) m.addEvent(MidiMessage::noteOn(1,40,(uint8)110),0); p.processBlock(b,m);} }
 MessageManager::getInstance()->runDispatchLoopUntil(c>5?atoi(v[5]):400);
 auto t0=Time::getMillisecondCounterHiRes(); auto im=e->createComponentSnapshot(e->getLocalBounds(),true,1.0f); printf("desenho %.1f ms\n",Time::getMillisecondCounterHiRes()-t0);
 File f(File::getCurrentWorkingDirectory().getChildFile(v[1])); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(im,o); return 0; }
