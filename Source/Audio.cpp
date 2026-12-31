#include "Banz.h"
int kitHome(int,int);
bool Banz::isBusesLayoutSupported(const BusesLayout& b)const{
 if(!b.inputBuses.isEmpty()||b.outputBuses.isEmpty()||b.getMainOutputChannelSet()!=AudioChannelSet::stereo())return false;
 for(auto& a:b.outputBuses)if(!a.isDisabled()&&a!=AudioChannelSet::stereo())return false;return true;
}
tanz::Frame Banz::protect(const tanz::Frame& in){
 // Feed-forward stereo peak detector. Hold the strongest reduction across
 // the entire moving-average window before releasing. No sample clipping.
 double peak=std::max(std::abs(in.main.l),std::abs(in.main.r));
 constexpr double ceiling=.944060876;
 double request=peak>ceiling?1-ceiling/peak:0;
 if(request>reduction){reduction=request;hold=look*12;}
 else if(request>0&&request>=reduction*.97)hold=std::max(hold,look);
 else if(hold>0)--hold;
 else reduction=std::max(request,reduction*recovery);
 sumReduction+=reduction-attenuation[head];
 attenuation[head]=reduction;
 auto out=delayLine[head];delayLine[head]=in;
 if(++head==look)head=0;
 double gain=std::clamp(1-sumReduction/look,0.,1.);
 out.main.l*=gain;out.main.r*=gain;return out;
}
void Banz::prepareToPlay(double sr,int block){
 hostTempo100=0;
 look=std::clamp(roundToInt(.002*sr),1,768);setLatencySamples(look);
 std::fill(delayLine.begin(),delayLine.end(),tanz::Frame{});
 attenuation.fill(0);head=hold=0;sumReduction=reduction=0;recovery=std::exp(-1./(.085*sr));
 lastClock=-1;samples=0;rate=sr;e.prepare(sr);previousMode=-1;hostPaused=hostPlaying=0;current=-1;phase=0;tick=0;running=midiRun=false;expected=-1;
 for(auto& q:queue)q={};output.ensureSize(8192+size_t(block)*24);
}
namespace {
void toneParam(tanz::Patch& patch,int i,int preset,int c,int v){
 using namespace tanz;
 if(c==7||c==89){patch[Cut]=30*std::pow(200.,v/127.);return;}
 int n=Banz::program(preset,i);
 auto base=n<0?initial(Id(i)):bank[n].data;
 double offset=v-synthDefault(c);
 // Reuse otherwise idle drum fields on the two pitched voices.
 switch((c-SynthFirst)%7){
 case 0:patch[H2]=v/127.;break;
 case 1:patch[H3]=offset*.00625;break;
 case 2:patch[Q]=std::clamp(base[Q]*std::exp2(offset/28.),.30,7.);break;
 case 3:patch[Pitch]=offset/16.;break;
 case 4:patch[Click]=offset/16.;break;
 case 5:patch[Attack]=std::clamp(base[Attack]*std::exp2(offset/10.),.05,1200.);break;
 case 6:patch[T]=std::clamp(base[T]*std::exp2(offset/15.),.5,1400.);break;
 }
}
}
void Banz::change(int c,int v){
 if(c==89||c==7||c>=SynthFirst){
   int i=c==7?14:c==89?15:14+(c-SynthFirst)/7;
   toneParam(e.patch[i],i,current,c,v);
   auto& voice=e.voices[i];
   if(voice.active){auto goal=voice.goal;toneParam(goal,i,current,c,v);voice.update(goal);}
 }
 else e.control(c,v/127.);
}
void Banz::strike(int i,Word a,Word locks,int s,int span,bool seq){
 int v=int(a&127);
 if(!v||((mute>>i)&1)||(solo&&!(solo&(1<<i))))return;
 if(get(Accent))v=v<43?40:v<86?82:127;
 auto id=tanz::Id(i);auto old=e.patch[i];auto& q=queue[i];
 for(int k=0;k<8;k++){
 int c=knobs[i][k],x=int(locks>>(8*k)&255)-1;
 if(c&&x>=0){if(i>=14)toneParam(e.patch[i],i,current,c,std::min(127,x));else tanz::adjust(e.patch[i],id,c,x/127.);}
 }
 int note=std::clamp(int((a>>7)&127),36,72);
 if(i<14){
 if(get(Link)&&i<=1)e.voices[1-i].choked=true;
 if(i!=8)e.patch[i][tanz::Bend]=std::min(7,int((a>>19)&15)-7);
 e.trigger(id,v/127.);
 }else{
 if(seq&&i==15&&!(locks&255)){
   int cv=int((a>>24)&127);
   toneParam(e.patch[i],i,current,89,std::clamp(last[89]+cv-64,0,127));
 }
 e.synth(id,note,v/127.,(a>>23)&1);
 if(i==14)e.voices[i].vel=std::sqrt(v/127.);
 q.gate=seq?span+1:int(rate*.25);
 }
 e.patch[i]=old;
 flash[i]=6;
 if(seq&&get(Send)){
 if(q.off)output.addEvent(MidiMessage::noteOff(q.channel,q.key),s);
 q.channel=i<14?drumChannel.load():i-13;q.key=i<14?get(Root)*12+24+i:note;
 output.addEvent(MidiMessage::noteOn(q.channel,q.key,(uint8)v),s);
 q.off=i<14?int(rate*.018):span;
 }
}
void Banz::processBlock(AudioBuffer<float>& buf,MidiBuffer& midi){
 ScopedNoDenormals safe;buf.clear();output.clear();
 int n=buf.getNumSamples(),preset=kit;
 bool reload=reset.exchange(0)||current!=preset;
 if(reload){
 current=preset;e.patch[tanz::Lead]=tanz::initial(tanz::Lead);
 for(int i=0;i<16;i++)e.program(program(preset,i));
 for(int c=2;c<90;c++)if(raw[c])last[c]=kitHome(preset,c);
 for(int c=SynthFirst;c<LongScale;c++)last[c]=-1;
 }
 for(int c=2;c<90;c++)if(raw[c]&&last[c]!=get(c))change(c,last[c]=get(c));
 for(int c=SynthFirst;c<LongScale;c++)if(last[c]!=get(c))change(c,last[c]=get(c));
 // Nominal +15 dB on the mix. Direct pairs bypass the mix bus.
 constexpr double makeup=5.623413251903491;
 e.master=.00125*get(Master)*makeup;
 if(previousMode<0)e.masterCurrent=e.master;
 if(e.reference!=get(Ref))e.tune(get(Ref));
 int hq=get(Quality)||(isNonRealtime()&&get(Offline));
 int root=get(Root)*12+24;
 for(int i=0;i<16;i++){
 const int solos=solo.load(),bit=1<<i;
 e.level[i]=((mute.load()&bit)||(solos&&!(solos&bit)))?0.:get(90+i)*.01;e.voices[i].quality=hq?4:2;
 }
 int bus[6]{};e.disconnected=0;
 for(int b=0;b<6;b++)if(getChannelCountOfBus(false,b+1)==2){
 bus[b]=getChannelIndexInProcessBlockBuffer(false,b+1,0);e.disconnected|=1u<<b;}
 double bpm=get(Bpm),div=scaleSteps[resolution()];
 int mode=get(Sync);bool go=mode==0?bool(play):mode==2?midiRun:false;
 double start=0;bool positioned=false;
 bool hostActive=false;
 if(mode==1)if(auto* ph=getPlayHead())if(auto info=ph->getPosition()){
 hostActive=info->getIsPlaying();go=hostActive&&!hostPaused;bpm=info->getBpm().orFallback(bpm);
 // Mirror the host for the panel only. Keep the original sequencer clock and fallback.
 hostTempo100.store(info->getBpm()&&std::isfinite(bpm)&&bpm>0 ? roundToInt(std::clamp(bpm,10.,999.)*100.) : 0,std::memory_order_relaxed);
 if(auto ppq=info->getPpqPosition();ppq&&std::isfinite(*ppq)){start=*ppq*div;positioned=true;}
 }
 const bool enabled=get(SeqEnabled)!=0;
 if(!enabled){go=false;play=0;midiRun=false;hostPaused=0;}
 hostPlaying=hostActive;
 if(!hostActive)hostPaused=0;
 if(mode==2)bpm=clockBpm;
 double inc=std::clamp(bpm,10.,999.)*div/(60.*rate);
 int span=std::max(1,roundToInt(1./inc));
 bool jump=go&&(mode!=previousMode||!running||(positioned&&std::abs(expected-start)>std::max(.00001,inc*2.)));
 previousMode=mode;
 if(!go||jump){
 if(running){
   for(int j=0;j<16;j++){
     auto& q=queue[j];q.delay=-1;q.repeats=0;
     if(q.off){output.addEvent(MidiMessage::noteOff(q.channel,q.key),0);q.off=0;}
     if(q.gate){e.voices[j].gate=false;q.gate=0;}
   }
 }
 cursor=-1;
 if(jump){order=0;tick=int64_t(std::max(0.,std::ceil(start-.000001)));phase=1+start-tick;}
 }
 expected=positioned?start+inc*n:-1;
 auto posIn=midi.cbegin();
 auto live=[&](int i,int v,int note,int s){
 if(i<0||i>=16)return;
 if(v<=0){if(i>=14)e.synth(tanz::Id(i),note,0);return;}
 auto a=Step::pack(v,note);
 strike(i,a,0,s,span,false);
 if(i>=14)queue[i].gate=0;
 if(rec&&go){auto& l=lane(i);int j=int((std::max<int64_t>(0,tick-(phase<.5?1:0)))%l.len);
 l.step[j].data=a;}
 };
 for(int i=0;i<16;i++)if(int v=fire[i].exchange(0)){
 strike(i,Step::pack(v,i==14?60:48),0,0,span,false);
 if(rec&&go)lane(i).step[std::clamp(pos[i].load(),0,15)].data=Step::pack(v,i==14?60:48);
 }
 for(int s=0;s<n;s++){
 bool edge=false;
 while(posIn!=midi.cend()&&(*posIn).samplePosition<=s){
 auto item=*posIn++;if(item.numBytes>3)continue;auto m=item.getMessage();
 if(m.isNoteOnOrOff()){
 int key=m.getNoteNumber(),ch=m.getChannel(),v=m.isNoteOn()?m.getVelocity():0;
 if(v&&learn>=0){int ix=learn.exchange(-1);if(ix>=0){mapping[ix]=key;if(ch>=3)drumChannel=ch;}}
 if(get(Split)&&ch<=2&&key>=36&&key<=72){
 live(ch+13,v,key,s);
 }else if(!get(Split)||ch==drumChannel){
 int i=key-root;
 if(i>=0&&i<16&&mapping[i]>=0)i=-1;
 for(int j=0;j<16;j++)if(mapping[j]==key)i=j;
 live(i,v,i==14?60:48,s);
 }
 }else if(m.isAllNotesOff()||m.isAllSoundOff()){e.stop();for(auto& x:e.voices)x.choked=true;}
 else if(m.isController()){
 int c=m.getControllerNumber();if(c>=89&&c<=104)lane(c-89).shift=m.getControllerValue();else if(c>=2&&c<89&&raw[c]){
 int value=m.getControllerValue();change(c,value);last[c]=value;
 par[c]->setValueNotifyingHost(par[c]->convertTo0to1(float(value)));
 }}
 else if(enabled&&mode==2){
 if(m.isMidiStart()){go=midiRun=true;clockTicks=0;tick=0;}
 if(m.isMidiContinue())go=midiRun=true;
 if(m.isMidiStop()){go=midiRun=false;cursor=-1;e.stop();for(auto& q:queue)q.delay=-1;}
 if(m.isMidiClock()&&go){
 int64_t now=samples+s;if(lastClock>=0&&now>lastClock){
 double estimate=rate*2.5/(now-lastClock);
 if(estimate>=20&&estimate<=400)clockBpm=.8*clockBpm+.2*estimate;}
 lastClock=now;edge=(clockTicks++%(24/int(div)))==0;}
 }
 }
 if(go&&(mode==2?edge:phase>=1)){
 if(mode!=2)phase-=1;
 int measure=bank[pat].measure;int j=int(tick%measure);cursor=j;
 if(!j){
 if(tick&&both)part=1-part;
 int length=chainSize;
 if(length>0&&(!both||!part)){pat=chain[order%length].load();order=(order+1)%length;}
 }
 for(int i=0;i<16;i++){
 auto& l=lane(i);int len=l.len;int ix=len==16?j:int(tick%len);pos[i]=ix;
 auto& q=queue[i];auto& st=l.step[ix];Word a=st.data.load();
 if(automation&&a&&target==i){for(int k=0;k<8;k++)if(int c=knobs[i][k])st.lock(k,get(c));}
 bool roll=rolling&(1<<i);
 if(roll&&!(a&127))a=Step::pack(100);
 if(roll&&rec){a=(a&0x7fffffffULL)|(Word(1+get(Roll))<<31);st.data=a;}
 if(!(a&127))continue;
 q.hit=a;q.locks=st.locks.load();q.delay=span*l.shift/512+((j&1)?span*std::min(15,get(Swing)+l.shuffle.load())/40:0);
 int flam=(i==8||i>=14)?0:std::min(16,int(a>>14&31));
 int saved=std::min(4,int((a>>31)&7));q.repeats=roll?get(Roll)+1:saved?saved:flam?1+(flam-1)/4:0;
 int free=span-q.delay;q.spacing=(roll||saved)?free/(q.repeats+1):std::min(free/(q.repeats+1),int(rate*(.009+.007*((flam-1)%4))));
 }
 ++tick;
 }
 if(go&&mode!=2)phase+=inc;
 for(int i=0;i<16;i++){
 auto& q=queue[i];
 if(q.off&&!--q.off)output.addEvent(MidiMessage::noteOff(q.channel,q.key),s);
 if(q.gate&&!--q.gate)e.voices[i].gate=false;
 if(q.delay>=0&&q.delay--==0){
 strike(i,q.hit,q.locks,s,span,true);
 if(q.repeats>0){--q.repeats;q.delay=std::max(0,q.spacing-1);}
 }}
 auto f=protect(e.next());
 // Direct pairs share latency but bypass master gain and protection.
 buf.setSample(0,s,float(f.main.l));buf.setSample(1,s,float(f.main.r));
 for(int b=0;b<6;b++)if(bus[b]){
 buf.setSample(bus[b],s,float(f.pairs[b].l));buf.setSample(bus[b]+1,s,float(f.pairs[b].r));}
 }
 samples+=n;running=go;midi.clear();midi.addEvents(output,0,n,0);
}
