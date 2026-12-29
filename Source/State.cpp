#include "Banz.h"
namespace {
String idFor(int i){return "p"+String(i);}
int home(int preset,int i,int c){
 if(c>=SynthFirst)return synthDefault(c);
 auto n=Banz::program(preset,i);
 auto p=n<0?tanz::initial(tanz::Id(i)):tanz::bank[n].data;
 if(c==89||c==7)return std::clamp(roundToInt(127*std::log(p[tanz::Cut]/30)/std::log(200.)),0,127);
 int key=c==10?tanz::Click:c==85?tanz::Variant:-1;
 double score=1.e30;int best=0;
 for(int j=0;j<=127;j++){
 auto x=p;tanz::adjust(x,tanz::Id(i),c,j/127.);
 if(key<0)for(int k=0;k<tanz::N;k++)if(x[k]!=p[k]){key=k;break;}
 if(key<0)return 0;
 double d=std::abs(x[key]-p[key]);
 if(d<score){best=j;score=d;}
 }
 return best;
}
}
int Banz::program(int preset,int i){
 if(i==14)return -1;
 if(!preset)for(int n:tanz::recommended)if(n>=0&&tanz::bank[n].voice==i)return n;
 static const auto lists=[](){std::array<std::vector<int>,16> a;
 for(int n=0;n<int(std::size(tanz::bank));n++)a[tanz::bank[n].voice].push_back(n);return a;}();
 auto& a=lists[i];return a.empty()?-1:a[(preset*(i*2+3)+preset/6+11*i)%a.size()];
}
static const auto homes=[](){std::array<std::array<int,End>,60> a{};
 for(int n=0;n<60;n++)for(int i=0;i<16;i++)for(int c:knobs[i])if(c)a[n][c]=home(n,i,c);return a;}();
int kitHome(int n,int c){return homes[n][c];}
String Banz::title(int n){
 static const char* kitNames[]={"Original","Ash","Voltage","Copper","Shadow","Satin","Pulse","Carbon","Glass","Rust"};
 static const char* variants[]={"Studio","Dub","Breaks","Shuffle","Machine","Afterhours"};
 return String(n+1).paddedLeft('0',2)+"   "+kitNames[n/6]+" "+variants[n%6];
}
Banz::Tree::ParameterLayout Banz::layout(){
 Tree::ParameterLayout l;bool seen[End]{};
 auto put=[&](int i,String s,int a,int b,int d){if(!seen[i])l.add(std::make_unique<AudioParameterInt>(ParameterID(idFor(i),1),s,a,b,d));seen[i]=true;};
 for(int i=0;i<16;i++){
 put(90+i,String(names[i])+" Level",0,127,100);
 for(int c:knobs[i])if(c&&c<SynthFirst)put(c,String(names[i])+" "+label(c),0,127,home(0,i,c));
 }
 put(Master,"Volume",0,127,100);put(Bpm,"Tempo",30,300,120);put(Swing,"Shuffle",0,15,0);put(Scale,"Scale",0,3,2);
 put(Root,"First C",1,5,3);put(Accent,"Three accents",0,1,0);put(Split,"Channel mode",0,1,0);
 put(Quality,"HQ",0,1,1);put(Offline,"Export HQ",0,1,1);put(Ref,"A4",400,480,440);
 put(Link,"Exclusive kicks",0,1,0);put(Sync,"Clock",0,2,1);put(Send,"Send notes",0,1,0);put(Roll,"Roll division",0,3,2);put(SeqEnabled,"Sequencer",0,1,1);
 for(int c=SynthFirst;c<LongScale;c++)put(c,String(names[14+(c-SynthFirst)/7])+" "+label(c),0,127,synthDefault(c));
 put(LongScale,"Long steps (0=Scale, 1=1/8, 2=1/4)",0,2,0);
 return l;
}
Banz::Banz():AudioProcessor([]{
 BusesProperties b;for(auto s:{"Main","BD1 + BD2","SD + RS","Hats + CY","Clap","Toms","CL + CB"})b.addBus(false,s,AudioChannelSet::stereo(),b.outputLayouts.isEmpty());return b;}()){
 for(int i=0;i<End;i++)if((par[i]=state.getParameter(idFor(i))))raw[i]=state.getRawParameterValue(idFor(i));
 for(auto& a:mapping)a=-1;
 factory(0);
}
void Banz::clear(Lane& l){l.len=16;l.shift=0;l.shuffle=0;for(auto& s:l.step){s.data=0;s.locks=0;}}
void Banz::copy(Lane& a,Lane& b){b.len=a.len.load();b.shift=a.shift.load();b.shuffle=a.shuffle.load();for(int j=0;j<16;j++){b.step[j].data=a.step[j].data.load();b.step[j].locks=a.step[j].locks.load();}}
void Banz::factory(int n){
 if(n<0||n>=60)return;
 kit=n;pat=0;part=0;both=0;chainSize=0;mute=solo=0;
 bank[0].measure=16;for(auto& group:bank[0].lane)for(auto& l:group)clear(l);
 static const unsigned grid[6][8]={
 {0x1111,0,0x1010,0x4000,1,0x0404,0xaaaa,0x1000},
 {0x0901,0x4000,0x1000,0x0090,0,0x400,0x5151,0x10},
 {0x0441,0x200,0x1010,0x2004,1,0x4000,0x55d5,0x1000},
 {0x2105,0x800,0x1010,0x4002,0,0x440,0xabab,0x10},
 {0x1111,0x4040,0x1000,0x202,1,0x4444,0xaaaa,0x1010},
 {0x4101,0x80,0x1010,0x404,0,0x4004,0x9999,0x1000}};
 for(int i=0;i<16;i++){
 set(90+i,n?76+(n*13+i*7)%31:100);
 for(int c:knobs[i])if(c)set(c,home(n,i,c));
 for(int b=0;b<2;b++){
 unsigned mask=i==8?grid[n%6][7]:i==7?0:i<7?grid[n%6][i]:0;
 if(i==9+n/6%5)mask|=1u<<((n*7+2)%16);
 if(i==15&&n%3==1)mask=0x4925;
 if(b&&i==2)mask|=0xa000;
 if(b&&i==11)mask|=0x4800;
 for(int j=0;j<16;j++)if(mask&(1u<<j))bank[0].lane[b][i].step[j].data=Step::pack(j%4?59+(n+i+j*3)%38:115,36+(n+j/4*5)%13);
 }}
 set(Bpm,120+(n*7)%26-(n%6==1?32:0));set(Swing,n%6==3?9:n%5);resolution(2);set(Master,100);++reset;
}
Word Banz::signature()const{
 Word h=1469598103934665603ULL;
 auto add=[&](Word x){h=(h^x)*1099511628211ULL;};
 add(kit);add(pat);add(part);add(both);add(mute);add(solo);add(drumChannel);add(chainSize);
 for(int i=0;i<End;i++)if(raw[i]&&i!=SeqEnabled)add(get(i));
 for(int i=0;i<16;i++){add(mapping[i]);add(chain[i]);}
 auto& pattern=bank[pat];add(pattern.measure);
 for(auto& group:pattern.lane)for(auto& l:group){
  add(l.len);add(l.shift);add(l.shuffle);
  for(auto& s:l.step){add(s.data);add(s.locks);}
 }
 return h;
}
bool Banz::invalidateEdited(){
 if(activeSlot>=0&&signature()!=activeStamp){activeSlot=-1;return true;}
 return false;
}
void Banz::dice(int voiceIndex,bool pattern,Random& rng){
 MemoryBlock before,after;encode(before,false);
 if(pattern)generate(rng);
 else if(allVoices){for(int i=0;i<16;i++)voice(i,rng);}
 else voice(voiceIndex,rng);
 encode(after,false);
 {const ScopedLock lock(snapshotGuard);int i=nextWrite;
 slots[5].swapWith(before);slots[i].swapWith(after);
 filled|=(1<<i)|32;activeStamp=signature();activeSlot=i;nextWrite=(i+1)%5;}
 updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}
bool Banz::recall(int i){
 if(i<0||i>5)return false;
 MemoryBlock data;
 {const ScopedLock lock(snapshotGuard);data=slots[i];}
 if(!data.getSize()||!restore(data.getData(),int(data.getSize()),true,true))return false;
 activeStamp=signature();activeSlot=i<5?i:-1;
 updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));return true;
}
void Banz::getStateInformation(MemoryBlock& block){encode(block,true);}
void Banz::encode(MemoryBlock& block,bool withBank){
 auto v=state.copyState();v.setProperty("keyboard",int(keyboard),nullptr);v.setProperty("version",6,nullptr);MemoryOutputStream w;
 if(withBank){
   const ScopedLock lock(snapshotGuard);invalidateEdited();
   ValueTree history("History");history.setProperty("next",nextWrite.load(),nullptr);
   history.setProperty("active",activeSlot.load(),nullptr);history.setProperty("all",allVoices.load(),nullptr);
   for(int j=0;j<6;j++)if(slots[j].getSize())history.setProperty("s"+String(j),slots[j],nullptr);
   v.addChild(history,-1,nullptr);
 }
 for(int a:{kit.load(),pat.load(),part.load(),both.load(),mute.load(),solo.load(),width.load(),light.load(),chainSize.load()})w.writeInt(a);
 for(auto& a:chain)w.writeInt(a);for(auto& a:mapping)w.writeInt(a);
 w.writeInt(drumChannel);for(int j=0;j<144;j++)w.writeByte(char(bank[j].measure));
 int k=0;
 for(int p=0;p<144;p++)for(auto& group:bank[p].lane)for(auto& l:group){
 bool used=l.len!=16||l.shuffle||l.shift;
 for(auto& s:l.step)used|=bool(s.data||s.locks);
 if(used&&(withBank||k/32==pat)){w.writeInt(k);w.writeByte((char)l.len);w.writeByte((char)l.shuffle);w.writeByte((char)l.shift);
 for(auto& s:l.step){w.writeInt64(s.data);w.writeInt64(s.locks);}}
 ++k;}
 w.writeInt(-1);v.setProperty("memory",w.getMemoryBlock(),nullptr);MemoryOutputStream o(block,false);v.writeToStream(o);
}
bool Banz::restore(const void* data,int size,bool presetOnly,bool fromSlot){
 if(!data||size<=0||size>4000000)return false;
 auto v=ValueTree::readFromData(data,size);
 int version=int(v["version"]);
 if(!v.hasType("BanzTar")||(version<1||version>6))return false;
 if(version==1)for(auto child:v)if(child["id"].toString()==idFor(Sync)&&int(child["value"])==0)child.setProperty("value",1.0f,nullptr);
 auto bin=v["memory"];auto* m=bin.getBinaryData();if(!m||m->getSize()<316)return false;
 MemoryInputStream r(*m,false);
 auto read=[&](int a,int b){return std::clamp(r.readInt(),a,b);};
 auto next=std::make_unique<Pattern[]>(144);
 int meta[41];for(int& a:meta)a=r.readInt();int dc=read(3,16);
 for(int j=0;j<144;j++)next[j].measure=std::clamp(int(r.readByte()),1,16);
 while(!r.isExhausted()){
 int k=r.readInt();if(k==-1)break;if(k<0||k>=144*32||r.getNumBytesRemaining()<263)return false;
 auto& l=next[k/32].lane[k/16%2][k%16];l.len=std::clamp(int(r.readByte()),1,16);l.shuffle=r.readByte()&15;l.shift=r.readByte()&127;
 for(auto& s:l.step){s.data=r.readInt64()&0x3ffffffffULL;s.locks=r.readInt64();}
 }
 if(!fromSlot)keyboard=int(v.getProperty("keyboard",0))&1;drumChannel=dc;
 int restored=std::clamp(meta[1],0,143);
 for(int j=0;j<144;j++)if(!fromSlot||j==restored)bank[j].measure=next[j].measure.load();
 auto history=v.getChildWithName("History");if(history.isValid())v.removeChild(history,nullptr);
 // Preserve performance mode across kit changes. Old sessions used an enabled sequencer.
 for(int c=SynthFirst;c<End;c++)if(!v.getChildWithProperty("id",idFor(c)).isValid()){
   ValueTree node("PARAM");node.setProperty("id",idFor(c),nullptr);
   node.setProperty("value",float(c==LongScale?0:synthDefault(c)),nullptr);v.appendChild(node,nullptr);
 }
 auto seqNode=v.getChildWithProperty("id",idFor(SeqEnabled));
 if(!seqNode.isValid()){
   seqNode=ValueTree("PARAM");seqNode.setProperty("id",idFor(SeqEnabled),nullptr);
   seqNode.setProperty("value",1.0f,nullptr);v.appendChild(seqNode,nullptr);
 }
 if(presetOnly)seqNode.setProperty("value",float(get(SeqEnabled)),nullptr);
 v.removeProperty("memory",nullptr);
 if(fromSlot){
   for(int i=0;i<End;i++)if(raw[i]&&i!=SeqEnabled){
      auto child=v.getChildWithProperty("id",idFor(i));
      if(child.isValid()&&child.hasProperty("value")){
        float value=float(child["value"]);if(std::isfinite(value)&&value!=get(i))set(i,value);
      }
   }
 }else state.replaceState(v);
 kit=std::clamp(meta[0],0,59);pat=std::clamp(meta[1],0,143);part=meta[2]&1;both=meta[3]&1;mute=meta[4]&65535;solo=meta[5]&65535;
 if(!fromSlot){width=std::clamp(meta[6],736,2208);light=meta[7]&1;}chainSize=std::clamp(meta[8],0,16);
 for(int i=0;i<16;i++){chain[i]=std::clamp(meta[9+i],0,143);mapping[i]=std::clamp(meta[25+i],-1,127);}
 for(int p=0;p<144;p++)if(!fromSlot||p==restored)for(int b=0;b<2;b++)for(int i=0;i<16;i++)copy(next[p].lane[b][i],bank[p].lane[b][i]);
 if(!presetOnly){
   const ScopedLock lock(snapshotGuard);int mask=0;
   for(int j=0;j<6;j++){
      auto x=history.getProperty("s"+String(j));auto* item=x.getBinaryData();
      if(item&&item->getSize()>0&&item->getSize()<100000){slots[j]=*item;mask|=1<<j;}
      else slots[j].reset();
   }
   filled=mask;nextWrite=std::clamp(int(history.getProperty("next",0)),0,4);
   allVoices=int(history.getProperty("all",0))&1;
   int slot=std::clamp(int(history.getProperty("active",-1)),-1,4);
   activeStamp=signature();activeSlot=slot>=0&&(mask&(1<<slot))?slot:-1;
 }else activeSlot=-1;
 ++reset;return true;
}
void Banz::setStateInformation(const void* data,int size){restore(data,size);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Banz;}
