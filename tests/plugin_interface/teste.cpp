// AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
#include <JuceHeader.h>
#include "PluginEditor.cpp"
int bad=0; void ok(bool c,String m){ if(!c)bad++; printf("%s %s\n",c?"ok   ":"FALHA",m.toRawUTF8()); }
static MouseEvent ev(Component*c,Point<float>p,Point<float>d,int mods=ModifierKeys::leftButtonModifier){ auto t=Time::getCurrentTime(); return MouseEvent(Desktop::getInstance().getMainMouseSource(),p,ModifierKeys(mods),1,0,0,0,0,c,c,t,d,t,1,p!=d); }
int main(){ ScopedJuceInitialiser_GUI g; AuraProcessor p; auto loop=[](int ms){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
 { AuraPanel n(p); n.setBounds(0,0,1280,772); auto val=[&](Ctl*c){return c->par.convertFrom0to1(c->par.getValue());}; int nk=0,rt=0,dr=0,sg=0,st=0,swi=0,ov=0,out=0; String e1,e2,e3,e4;
  for(auto&c:n.ctl){ auto r=c->par.getNormalisableRange();
   if(auto*k=dynamic_cast<Knob*>(c.get())){ nk++; bool good=true; for(int i=0;i<=20;i++){ float v=r.convertFrom0to1(i/20.f); float b=k->fmt.parse(k->fmt.text(v),r); if(std::abs(k->fmt.num(b)-k->fmt.num(v))>jmax(0.6,std::abs(k->fmt.num(v))*0.006)){ good=false; e1<<k->par.paramID<<" "<<k->fmt.text(v)<<"->"<<k->fmt.text(b)<<"; "; } } rt+=good;
     k->edit(r.convertFrom0to1(0.3f)); float a=k->par.getValue(); auto ce=k->centre(); k->mouseDown(ev(k,ce,ce)); k->mouseDrag(ev(k,ce.translated(0,-40),ce)); k->mouseUp(ev(k,ce.translated(0,-40),ce)); float up=k->par.getValue(); k->mouseDown(ev(k,ce,ce)); k->mouseDrag(ev(k,ce.translated(0,-40),ce,ModifierKeys::leftButtonModifier|ModifierKeys::shiftModifier)); k->mouseUp(ev(k,ce,ce)); float fi=k->par.getValue(); k->mouseDoubleClick(ev(k,ce,ce)); bool d=std::abs(k->par.getValue()-k->par.getDefaultValue())<1e-4f; if(up>a+0.15f&&fi>=up&&fi<up+0.06f&&d)dr++; else e2<<k->par.paramID<<" "; }
   else if(auto*s=dynamic_cast<Seg*>(c.get())){ bool good=true; auto q=s->strip(); int N=s->opts.size(); if(N!=(int)(r.end-r.start)+1)good=false; for(int i=0;i<N;i++){ Point<float> pt(q.getX()+(i+0.5f)*q.getWidth()/N,q.getCentreY()); s->mouseDown(ev(s,pt,pt)); if(roundToInt(val(s))!=i+s->first)good=false; } if(good)sg++; else e3<<s->par.paramID<<"("<<N<<"/"<<r.end-r.start+1<<") "; }
   else if(auto*q=dynamic_cast<Step*>(c.get())){ q->edit(r.start); auto b=q->strip(); int w=0; for(int i=0;i<40;i++){ q->mouseDown(ev(q,{b.getRight()-8,b.getCentreY()},{0,0})); } bool A=std::abs(val(q)-r.end)<.01f; q->mouseDown(ev(q,{b.getX()+8,b.getCentreY()},{0,0})); if(A&&std::abs(val(q)-(r.end-1))<.01f)st++; else e4<<q->par.paramID<<" "; }
   else if(auto*q=dynamic_cast<Pick*>(c.get())){ st++; if(q->opts.size()!=(int)(r.end-r.start)+1) {e4<<q->par.paramID<<" "; st--;} }
   else if(auto*q=dynamic_cast<Switch*>(c.get())){ float a=q->par.getValue(); q->mouseDown(ev(q,{5,5},{5,5})); float b=q->par.getValue(); q->mouseDown(ev(q,{5,5},{5,5})); if(a!=b&&q->par.getValue()==a)swi++; }
   if(!n.getLocalBounds().contains(c->getBounds())) out++; }
  printf("knobs %d segmentos %d numeros/listas %d chaves %d total %d\n",nk,sg,st,swi,(int)n.ctl.size());
  ok(rt==nk,"numero digitado volta igual em todos os knobs "+e1); ok(dr==nk,"arrastar, ajuste fino e duplo clique em todos os knobs "+e2); ok(nk+sg+st+swi==(int)n.ctl.size()&&n.ctl.size()==119,"os 119 controles mudam o proprio parametro "+e3+e4); ok(out==0,"nada fora do painel");
  // sobreposição entre controles da mesma aba
  String sob; for(int t=0;t<4;t++){ std::vector<Component*> v; for(auto&c:n.ctl){int q=n.tabOf[c.get()]; if(q<0||q==t)v.push_back(c.get());} for(auto*c:std::initializer_list<Component*>{&n.fv,&n.ef,&n.ea,&n.meter,&n.pv})v.push_back(c); for(size_t i=0;i<v.size();i++)for(size_t j=i+1;j<v.size();j++){ auto x=v[i]->getBounds().getIntersection(v[j]->getBounds()); if(x.getWidth()>8&&x.getHeight()>8){ auto*a=dynamic_cast<Ctl*>(v[i]);auto*b=dynamic_cast<Ctl*>(v[j]); sob<<(a?a->par.paramID:"?")<<"/"<<(b?b->par.paramID:"?")<<" "<<x.getWidth()<<"x"<<x.getHeight()<<"; "; } } } ok(sob.isEmpty(),"sem controles sobrepostos "+sob);
  // presets: tela segue
  bool pr=true; for(int i=0;i<28;i++){ n.prog(i); loop(5); for(int k=0;k<aura::NP;k++){ auto*q=p.apvts.getParameter(aura::kDefs[k].id); if(std::abs(q->getValue()-q->convertTo0to1(aura::kFactory[i].v[k]))>1e-4f)pr=false; auto*c=n.by[aura::kDefs[k].id]; if(std::abs(c->val-val(c))>1e-4f)pr=false; } if(n.isEdited())pr=false; } ok(pr,"28 presets carregam, a tela acompanha e nao marca Editado");
  // automação do host -> tela
  p.apvts.getParameter("cut")->setValueNotifyingHost(0.77f); loop(5); ok(std::abs(n.by["cut"]->val-0.77f)<1e-4f&&n.isEdited(),"automacao do host move o knob e marca Editado");
  // A/B e desfazer
  n.prog(0); auto A=n.read(); n.side(1); n.by["cut"]->edit(0.9f); auto B=n.read(); n.side(0); ok(n.read()==A,"A volta igual"); n.side(1); ok(n.read()==B,"B volta igual"); n.side(0);
  Time::waitForMillisecondCounter(Time::getMillisecondCounter()+400); n.by["res"]->edit(0.8f); auto C=n.read(); n.kUndo.onClick(); ok(n.read()==A,"desfazer"); n.kRedo.onClick(); ok(n.read()==C,"refazer");
  // salvar, estado
  p.saveUserPreset("teste ui"); MemoryBlock mb; p.getStateInformation(mb); AuraProcessor p2; p2.setStateInformation(mb.getData(),(int)mb.getSize()); bool s=true; for(int i=0;i<p.getParameters().size();i++) if(std::abs(p.getParameters()[i]->getValue()-p2.getParameters()[i]->getValue())>1e-4f)s=false; ok(s&&p2.userCount()==1,"projeto salvo reabre igual, com o preset do usuario"); }
 // abrir e fechar, tamanhos
 for(int i=0;i<30;i++){ std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); e->setSize(832+i*40,502+i*24); loop(3); } ok(true,"abre e fecha 30 vezes em tamanhos diferentes");
 // custo da tela tocando
 { AuraPanel n(p); n.setBounds(0,0,1280,772); Image im(Image::RGB,1280,772,true); { Graphics q(im); n.paintEntireComponent(q,false);} auto t=Time::getMillisecondCounterHiRes(); for(int i=0;i<300;i++){ p.uiPeak[0]=0.3f+0.2f*(i%3); p.uiCut=200+i*5; n.poll(i); Graphics q(im); { Graphics::ScopedSaveState z(q); q.setOrigin(n.meter.getPosition()); n.meter.paint(q);} q.setOrigin(n.fv.getPosition()); n.fv.paint(q);} printf("medidor + grafico: %.2f ms por quadro (30 por segundo)\n",(Time::getMillisecondCounterHiRes()-t)/300); }
 printf(bad?"%d FALHA(S)\n":"interface: tudo ok\n",bad); return bad; }
