#include "Source/Banz.h"
#include <iostream>
struct TestClock:AudioPlayHead{
 PositionInfo pos;
 Optional<PositionInfo> getPosition()const override{return pos;}
};
int transport(){
 TestClock clock;std::unique_ptr<Banz> a(static_cast<Banz*>(createPluginFilter()));a->setPlayHead(&clock);
 if(a->get(Sync)!=1)return 41;
 MemoryBlock old;a->set(Sync,0);a->getStateInformation(old);
 auto tree=ValueTree::readFromData(old.getData(),old.getSize());tree.setProperty("version",1,nullptr);
 tree.removeChild(tree.getChildWithProperty("id","p"+String(SeqEnabled)),nullptr);
 a->set(SeqEnabled,0);
 MemoryOutputStream legacy;tree.writeToStream(legacy);
 if(!a->restore(legacy.getData(),int(legacy.getDataSize()))||a->get(Sync)!=1)return 42;
 a->prepareToPlay(48000,512);a->set(Send,1);clock.pos.setBpm(120.);
 AudioBuffer<float> block(2,512);MidiBuffer events;
 auto run=[&](bool playing,double ppq){
 events.clear();clock.pos.setIsPlaying(playing);clock.pos.setPpqPosition(ppq);a->processBlock(block,events);
 };
 run(false,0);if(a->cursor!=-1||!events.isEmpty())return 43;
 const int internalTempo=a->get(Bpm);
 clock.pos.setBpm(123.45);run(false,0);
 if(a->hostTempo100!=12345||a->get(Bpm)!=internalTempo)return 141;
 clock.pos.setBpm(120.);
 run(true,-.25);if(a->cursor!=-1||!events.isEmpty())return 56;
 run(true,0);if(a->cursor!=0||events.isEmpty())return 44;
 if(a->hostTempo100!=12000||a->get(Bpm)!=internalTempo)return 142;
 if(a->getLatencySamples()!=96||!a->get(SeqEnabled))return 57;
 double gain=20*std::log10(a->e.masterCurrent/.125);
 if(std::abs(gain-15.)>.0001)return 45;
 run(false,.02);if(a->cursor!=-1)return 46;
 for(auto m:events)if(m.getMessage().isNoteOn())return 47;
 run(true,2.);if(a->cursor!=8)return 48;
 run(true,.5);if(a->cursor!=2)return 49;
 a->hostPaused=1;run(true,1.);if(a->cursor!=-1)return 50;
 run(false,0);run(true,0);if(a->cursor!=0)return 51;
 std::cout<<"HOST, legacy state, play, stop, seek, loop, restart passed. Gain +"<<gain<<" dB.\n";
 a->set(SeqEnabled,0);run(true,0.02);
 if(a->cursor!=-1)return 71;
 for(auto m:events)if(m.getMessage().isNoteOn())return 72;
 run(false,0);run(true,0);if(a->cursor!=-1||!events.isEmpty())return 73;
 MemoryBlock disabled;a->getStateInformation(disabled);a->set(SeqEnabled,1);
 a->setStateInformation(disabled.getData(),int(disabled.getSize()));
 if(a->get(SeqEnabled))return 74;
 a->factory(1);if(a->get(SeqEnabled))return 75;
 if(!a->restore(legacy.getData(),int(legacy.getDataSize()),true)||a->get(SeqEnabled))return 76;
 a->set(Sync,1);a->set(Send,1);a->prepareToPlay(48000,512);
 run(true,0);if(block.getMagnitude(0,512)>0||!events.isEmpty())return 77;
 events.addEvent(MidiMessage::noteOn(1,60,(uint8)114),17);a->processBlock(block,events);
 if(!events.isEmpty()||a->cursor!=-1||block.getMagnitude(0,512)<.0001f)return 78;
 a->set(Sync,0);a->play=1;run(true,0);if(a->cursor!=-1||a->play)return 79;
 a->set(Sync,2);events.addEvent(MidiMessage::midiStart(),0);events.addEvent(MidiMessage::midiClock(),3);a->processBlock(block,events);
 if(a->cursor!=-1||!events.isEmpty())return 80;
 a->set(Sync,1);a->set(SeqEnabled,1);run(true,2.);if(a->cursor!=8)return 81;
 std::cout<<"SEQ OFF: HOST, restart, INTERNAL, MIDI clock blocked. Live MIDI, state, preset and resume passed."<<std::endl;
 float peak=0;
 for(int k=0;k<60;k++){
 a->factory(k);a->prepareToPlay(48000,512);run(true,0.);
 for(int j=0;j<6;j++){
 if(j)run(true,j*512./24000.);
 for(int c=0;c<2;c++)for(int s=0;s<512;s++){
 float v=std::abs(block.getSample(c,s));if(!std::isfinite(v))return 52;
 peak=std::max(peak,v);
 }}
 }
 std::cout<<"Peak in 60 first attacks "<<20*std::log10(peak)<<" dBFS"<<std::endl;
 if(peak>.9441f||peak<.9f)return 58;
 for(int sr:{44100,48000,96000,192000}){
 a->prepareToPlay(sr,512);run(true,0.);
 if(a->cursor!=0||a->getLatencySamples()!=roundToInt(.002*sr))return 59;
 run(false,0.);if(a->cursor!=-1)return 60;
 }
 a->prepareToPlay(48000,512);
 int checks=0;
 for(int k=0;k<int(std::size(tanz::bank));k++)if(tanz::bank[k].voice==tanz::SD){
 a->e.program(k);a->e.control(68,1);a->e.trigger(tanz::SD);
 auto& tx=a->e.voices[tanz::SD].texture;if(!tx.data)continue;
 ++checks;int kept=0;
 for(int i=0;i<14;i++)if(!tx.transient[i]){
 ++kept;for(int j=0;j<i;j++)if(!tx.transient[j]&&std::abs(tx.body[i].hz-tx.body[j].hz)<45.999)return 53;
 }
 if(!kept)return 54;
 }
 std::cout<<checks<<" SD modal sets checked at max decay"<<std::endl;
 int tested=0;
 // Seek into sustained voices and verify the long-release code path without files.
 for(int v=0;v<16;v++){
 a->e.prepare(48000);auto id=tanz::Id(v);
 for(int c:knobs[v])if(c&&String(label(c)).contains("DECAY"))a->e.control(c,1.);
 a->e.trigger(id);auto& voice=a->e.voices[id];
 for(int j=0;j<48000;++j){
 auto f=a->e.next().main;
 if(!std::isfinite(f.l)||!std::isfinite(f.r))return 61;
 }
 ++tested;}
 std::cout<<tested<<" voices, long decay finite. 44.1/48/96/192 kHz clock and delay OK"<<std::endl;
 return checks?0:55;
}
int sustainedSD(){
 auto engine=std::make_unique<tanz::Engine>();int checks=0;double worst=0;
 for(int rate:{44100,48000,96000}){
 engine->prepare(rate);
 for(int k=0;k<int(std::size(tanz::bank));k++)if(tanz::bank[k].voice==tanz::SD){
 engine->program(k);engine->control(68,1);engine->control(13,0);
 auto& voice=engine->voices[tanz::SD];engine->trigger(tanz::SD);
 double x1=0,x2=0,peak=0;
 double r=std::exp(-1000./(rate*voice.p[tanz::T]));
 double coeff=2*r*std::cos(juce::MathConstants<double>::twoPi*voice.p[tanz::F]/rate);
 for(int j=0;j<rate*1.2;j++){
   double x=voice.next().l;if(!std::isfinite(x))return 91;
   if(j>rate*.075){
    worst=std::max(worst,std::abs(x-coeff*x1+r*r*x2));peak=std::max(peak,std::abs(x));
   }
   x2=x1;x1=x;
 }
 if(peak<.001)return 92;
 checks++;
 }}
 std::cout<<"SD fixed-frequency exponential recurrence: "<<checks<<" cases, max residual "<<worst<<std::endl;
 return worst>1.e-9?93:0;
}
int checkGrid(){
 for(int index=0;index<6;index++)for(int mode=0;mode<3;mode++){
 TestClock clock;clock.pos.setIsPlaying(true);clock.pos.setBpm(120.);
 auto a=std::make_unique<Banz>();a->setPlayHead(&clock);a->prepareToPlay(48000,500);
 a->set(Sync,mode);a->resolution(index);a->play=1;
 int lengths[]={3000,4000,6000,8000,12000,24000};int span=lengths[index];
 AudioBuffer<float> block(2,500);MidiBuffer ev;
 for(int offset=0;offset<=span*2;offset+=500){
   clock.pos.setPpqPosition(offset/24000.);
   ev.clear();if(mode==2){if(!offset)ev.addEvent(MidiMessage::midiStart(),0);
   if(offset%1000==0)ev.addEvent(MidiMessage::midiClock(),0);}
   a->processBlock(block,ev);
   if(a->cursor!=offset/span){std::cout<<"grid error "<<index<<" "<<mode<<" "<<offset<<" "<<a->cursor.load()<<std::endl;return 140;}
 }
 MemoryBlock buf;a->getStateInformation(buf);a->resolution((index+1)%6);a->setStateInformation(buf.getData(),int(buf.getSize()));if(a->resolution()!=index)return 141;
 }
 std::cout<<"6 divisions x 3 clocks + state OK"<<std::endl;return 0;
}
int synthTest(){
 for(int i:{14,15}){
  auto run=[&](int which){
   auto a=std::make_unique<Banz>();a->prepareToPlay(48000,512);a->set(Split,1);
   a->set(knobs[i][4],94);
   if(which>=0)a->set(knobs[i][which],which==0?72:110);
   AudioBuffer<float> b(2,512);MidiBuffer m;std::vector<float> v;
   for(int j=0;j<32;j++){
    m.clear();if(!j)m.addEvent(MidiMessage::noteOn(i-13,48,(uint8)105),0);
    if(j==18)m.addEvent(MidiMessage::noteOff(i-13,48),0);
    a->processBlock(b,m);v.insert(v.end(),b.getReadPointer(0),b.getReadPointer(0)+512);
   }
   return v;
  };
  auto ref=run(-1);
  for(int j=0;j<8;j++){
   auto b=run(j);double err=0;for(size_t k=0;k<b.size();k++)err+=std::abs(ref[k]-b[k]);
   std::cout<<names[i]<<" "<<label(knobs[i][j])<<" delta "<<err<<std::endl;
   if(!std::isfinite(err)||err<.001)return 100+j;
  }
 }
 return 0;
}
int main(int argc,char** argv){
 ScopedJuceInitialiser_GUI ui;if(int g=checkGrid())return g;if(int code=synthTest())return code;if(int result=sustainedSD())return result;if(int res=transport()){std::cout<<"Failed "<<res;return res;}
 auto a=std::make_unique<Banz>();
 std::unique_ptr<AudioProcessorEditor> ed(a->createEditor());
 if(ed->getWidth()!=1104||ed->getHeight()!=812)return 1;
 auto snap=[&](String s){
 auto img=ed->createComponentSnapshot(ed->getLocalBounds());
 File f=File::getCurrentWorkingDirectory().getChildFile(String(argv[1])+s+".png");
 if(f.exists())return false;FileOutputStream stream(f);return PNGImageFormat().writeImageToStream(img,stream);};
 if(!snap("Dark"))return 2;
 auto tap=[&](int x,int y,int count=1){auto* panel=ed->getChildComponent(0);for(int k=0;k<ed->getNumChildComponents();k++)if(ed->getChildComponent(k)->getWidth()==1104)panel=ed->getChildComponent(k);
 Point<float> at{float(x),float(y)};auto t=Time::getCurrentTime();MouseEvent ev(Desktop::getInstance().getMainMouseSource(),at,ModifierKeys::leftButtonModifier,1.f,0.f,0.f,0.f,0.f,panel,panel,t,at,t,count,false);panel->mouseDown(ev);panel->mouseUp(ev);};
 auto* face=ed->getChildComponent(0);
 for(int k=0;k<ed->getNumChildComponents();++k)if(ed->getChildComponent(k)->getWidth()==1104)face=ed->getChildComponent(k);
 auto mouse=[&](float y){Point<float> at(56,y);auto t=Time::getCurrentTime();return MouseEvent(Desktop::getInstance().getMainMouseSource(),at,ModifierKeys::leftButtonModifier,1.f,0.f,0.f,0.f,0.f,face,face,t,{56,714},t,1,y!=714);};
 auto wheel=[&](float dy){MouseWheelDetails w{};w.deltaY=dy;face->mouseWheelMove(mouse(714),w);};
 auto& test=a->lane(0).step[0];auto originalStep=test.data.load();
 for(int j=0;j<5;j++){
   tap(59+j*75,542);if(!snap("Vel"+String(j)))return 120;
   test.data=Step::pack(60);wheel(.1f);if(test.vel()!=61)return 121;
   face->mouseDown(mouse(714));face->mouseDrag(mouse(694));face->mouseUp(mouse(694));if(test.vel()!=81)return 122;
   test.field(0,127,1);wheel(-.1f);if(test.vel()!=1)return 123;
   test.data=0;wheel(.1f);if(test.vel())return 124;
 }
 test.data=originalStep;
 a->prepareToPlay(48000,512);AudioBuffer<float> signal(2,512);MidiBuffer notes;
 auto peak=[&](int blocks){while(blocks--){a->processBlock(signal,notes);notes.clear();}return signal.getMagnitude(0,512);};
 tap(620,542);tap(982,478);if(a->target!=14||peak(2)>1e-7)return 125;
 tap(573,542);float trig=peak(2);if(trig<1e-4)return 126;
 tap(665,542);float muted=peak(9);if(muted>1e-6||a->mute!=(1<<14))return 127;
 tap(665,542);if(peak(2)<1e-4)return 128;
 tap(620,542);tap(55,478);tap(722,542);float isolated=peak(8);
 if(isolated>1e-6||a->solo!=1)return 129;
 tap(573,542);if(peak(2)<1e-4)return 130;
 tap(722,542);if(a->solo||a->mute)return 131;
 std::cout<<"TRIG "<<trig<<" MUTE "<<muted<<" SOLO suppressed "<<isolated<<" SEL silent. Wheel + drag on 5 tabs OK"<<std::endl;
 tap(55,542);if(!snap("ClosedGrid"))return 142;
 for(int k=0;k<6;k++){
 tap(700,617);if(!snap("Menu"+String(k)))return 143;
 tap(700,427+30*k);if(a->resolution()!=5-k||!snap("Chosen"+String(k)))return 144;
 }
 tap(1056,37);tap(700,617);if(!snap("MenuLight"))return 145;
 tap(700,517);if(a->resolution()!=2||!snap("Grid16"))return 146;
 tap(1056,37);tap(210,542);if(!snap("BD1"))return 110;
 tap(207,646);if(a->lane(0).step[0].value(0)!=a->get(2))return 111;
 if(!snap("LockOn"))return 132;
 tap(207,646);if(a->lane(0).step[0].locks)return 133;
 if(!snap("LockOff"))return 134;
 tap(207,646);tap(321,646);if(a->lane(0).step[0].value(1)!=a->get(64))return 135;
 tap(90,646);if(a->lane(0).step[0].locks)return 112;
 tap(386,477);if(!snap("OH"))return 113;
 tap(663,646);if(a->lane(5).step[0].value(1)!=a->get(73))return 114;
 tap(90,646);tap(56,714);if(!a->lane(5).step[0].vel())return 115;
 tap(56,714);if(a->lane(5).step[0].vel())return 116;
 ed->setSize(736,541);if(!snap("Small"))return 117;ed->setSize(1104,812);
 tap(45,542);if(!snap("Groove"))return 118;
 tap(1047,477);if(!snap("Bass"))return 91;
 tap(215,542);if(!snap("BassLocks"))return 92;
 tap(982,477);if(!snap("Lead"))return 93;
 tap(1056,37);if(!snap("LeadLight"))return 94;
 tap(1056,37);tap(56,477);tap(45,542);if(!snap("Drums"))return 95;
 tap(1033,236);if(a->get(SeqEnabled)||!snap("MidiOnly"))return 82;
 tap(1033,280);if(a->get(SeqEnabled)||a->play)return 83;
 tap(1033,236);if(!a->get(SeqEnabled))return 84;
 for(int j=1;j<5;j++){tap(59+j*80,542);if(!snap("Page"+String(j)))return 10;}
 tap(450,30);if(!snap("Browser"))return 11;tap(808,210);if(!snap("ClosedBrowser"))return 19;tap(45,542);if(!snap("Base"))return 12;
 tap(183,191,2);if(!snap("Number"))return 13;tap(32,42);tap(1035,770);if(ed->getHeight()!=890||!snap("Open"))return 14;
 tap(1056,37);if(!snap("LightOpen"))return 15;tap(1033,236);if(!snap("LightMidiOnly"))return 85;tap(1033,236);
 for(int j=1;j<5;j++){tap(59+j*80,542);if(!snap("LightPage"+String(j)))return 20;}
 tap(450,30);if(!snap("LightBrowser"))return 21;tap(808,210);if(!snap("Back"))return 22;tap(59,542);
 tap(1035,770);if(ed->getHeight()!=812||!snap("LightClosed"))return 16;
 tap(1035,770);ed->setSize(1380,1113);if(!snap("Light"))return 3;
 auto saved=a->get(2);auto hit=a->lane(0).step[0].data.load();tap(850,542);if(a->get(2)==saved||hit!=a->lane(0).step[0].data)return 17;
 saved=a->get(2);a->lane(15).step[0].data=Step::pack(92);tap(995,542);if(a->get(2)!=saved||a->lane(15).step[0].vel()!=92||!a->lane(0).step[0].vel())return 18;
 if(a->nextWrite!=2||a->activeSlot!=1)return 94;
 tap(774,542);if(!a->allVoices)return 95;
 Word original=a->signature();int values[16];for(int i=0;i<16;i++)values[i]=a->get(knobs[i][0]);
 tap(850,542);if(a->nextWrite!=3||a->activeSlot!=2)return 96;
 for(int i=0;i<16;i++)if(a->get(knobs[i][0])==values[i])return 97;
 tap(700,777);if(a->signature()!=original||a->nextWrite!=3)return 98;
 Word seq[5]{};
 for(int j=3;j<7;j++){tap(j%2?850:995,542);seq[j%5]=a->signature();}
 if(a->nextWrite!=2||a->activeSlot!=1||a->filled!=63||!snap("SlotsLight"))return 99;
 tap(1056,37);ed->setSize(1104,890);if(!snap("SlotsDark"))return 100;
 tap(270,779);if(a->signature()!=seq[0]||a->nextWrite!=2||a->activeSlot!=0||a->light)return 101;
 MemoryBlock history;a->getStateInformation(history);auto restored=std::make_unique<Banz>();
 if(!restored->restore(history.getData(),int(history.getSize()))||restored->activeSlot!=0||!restored->allVoices||restored->nextWrite!=2)return 102;
 for(int i:{1,3,4,0})if(!restored->recall(i)||restored->signature()!=seq[i]||restored->nextWrite!=2)return 103;
 restored->set(2,restored->get(2)==10?11:10);if(!restored->invalidateEdited()||restored->activeSlot!=-1)return 104;
 std::cout<<"Snapshot ring, ALL, before, recall, session restore, edited marker passed"<<std::endl;
 ed->setSize(1380,1113);
 ed.reset();a->prepareToPlay(48000,512);
 std::set<String> titles;std::set<std::vector<int>> unique;
 for(int i=0;i<60;i++){a->factory(i);titles.insert(a->title(i));std::vector<int> kit;for(int j=0;j<16;j++)kit.push_back(a->program(i,j));unique.insert(kit);}
 if(titles.size()!=60||unique.size()!=60)return 4;
 a->pat=143;a->part=1;a->lane(4).step[13].data=Step::pack(94);a->lane(4).step[13].lock(1,127);
 a->set(122,110);a->set(134,99);MemoryBlock b;a->getStateInformation(b);auto t=std::make_unique<Banz>();if(!t->restore(b.getData(),int(b.getSize()))||t->kit!=59||t->pat!=143||t->part!=1||t->lane(4).step[13].vel()!=94||t->lane(4).step[13].value(1)!=127||t->width!=1380||!t->keyboard)return 5;
 for(int i=0;i<End;i++)if(t->raw[i]&&a->get(i)!=t->get(i))return 6;
 int count=0;double low=100,high=0;
 std::set<double> jitter;for(int i=0;i<32;i++){a->e.trigger(tanz::CP);jitter.insert(a->e.voices[tanz::CP].art.hits[1]);}
 if(jitter.size()<28)return 9;
 for(int i=0;i<int(std::size(tanz::bank));i++)if(tanz::bank[i].voice==tanz::CP){
 a->e.program(i);for(int j=0;j<16;j++){a->e.control(77,(j+.5)/16);a->e.trigger(tanz::CP);
 auto& d=a->e.voices[tanz::CP].art;if(d.count<3)return 7;
 for(int k=1;k<d.count;k++){double v=d.hits[k]-d.hits[k-1];low=std::min(low,v);high=std::max(high,v);}
 count++;}}
 std::cout<<"60 unique kits. State OK. Clap schedules "<<count<<" gaps "<<low<<" .. "<<high<<" ms\n";
 return low<9.999||high>21.001?8:0;
}
