#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/Programs.h"
using namespace juce;
using AT=std::atomic<int>;
using Word=uint64_t;
inline constexpr const char* names[]={"BD1","BD2","SD","RS","CY","OH","HH","CL","CP","LTC","MTC","HTC","CB","MA","LEAD","BASS"};
inline constexpr int knobs[16][8]={{2,64,65,3,4,5,6,66},{8,9,10},{11,12,13,67,14,68,69},{88},{70,15,71},{72,73},{74,73},{16,17},{75,18,76,77},{23,24,82,83,84},{21,22,80,81,84},{19,20,78,79,84},{85,86},{87},{7,121,122,123,124,125,126,127},{89,128,129,130,131,132,133,134}};
inline const char* label(int c){
 if(c>=121){static const char* titles[]={"WAVE","WIDTH","RES","ENV","DECAY","ATTACK","RELEASE"};return titles[(c-121)%7];}
 switch(c){
 case 2:case 76:return "ATTACK";case 3:case 9:case 11:case 16:case 19:case 21:case 23:case 71:case 73:case 88:return "TUNE";
 case 4:case 84:return "NOISE";case 7:case 5:case 18:case 89:return "FILTER";case 6:return "DRIVE";
 case 10:case 14:case 15:return "TONE";case 12:return "D-TUNE";case 13:return "SNAPPY";case 65:case 69:return "PITCH";
 case 66:case 78:case 80:case 82:return "CLICK";case 67:return "S DECAY";case 77:case 85:return "SOUND";
 case 79:case 81:case 83:return "CONGA";default:return "DECAY";}
}
enum {Master=106,Bpm,Swing,Scale,Root,Accent,Split,Quality,Offline,Ref,Link,Sync,Send,Roll,SeqEnabled,SynthFirst,LongScale=SynthFirst+14,End};
inline constexpr const char* scaleNames[]={"1/32","1/16 T","1/16","1/8 T","1/8","1/4"};
inline constexpr int scaleSteps[]={8,6,4,3,2,1};
inline int synthDefault(int c){constexpr int defaults[]={0,64,32,64,64,32,48};return defaults[(c-SynthFirst)%7];}
struct Step{
 std::atomic<Word> data{0},locks{0};
 static Word pack(int velocity,int note=48,int flam=0,int bend=0,int tie=0,int cutoff=64){
 return Word(velocity)|(Word(note)<<7)|(Word(flam)<<14)|(Word(bend+7)<<19)|(Word(tie)<<23)|(Word(cutoff)<<24);}
 int vel()const{return int(data&127);}
 void field(int shift,int mask,int value){auto a=data.load();data=(a&~(Word(mask)<<shift))|(Word(value&mask)<<shift);}
 void lock(int k,int value){auto a=locks.load();locks=(a&~(Word(255)<<(8*k)))|(Word(value+1)<<(8*k));}
 int value(int k)const{return int((locks>>(8*k))&255)-1;}
};
struct Lane{AT len{16},shuffle{0},shift{0};Step step[16];};
struct Pattern{AT measure{16};Lane lane[2][16];};
class Banz:public AudioProcessor{
public:
 using Tree=AudioProcessorValueTreeState;
 static Tree::ParameterLayout layout();
 Banz();
 Tree state{*this,nullptr,"BanzTar",layout()};
 RangedAudioParameter* par[End]{};
 std::atomic<float>* raw[End]{};
 int get(int i)const{return juce::roundToInt(raw[i]->load());}
 // Keep the original Scale automation range (0..3) intact.
 int resolution()const{int slow=get(LongScale);return slow?slow+3:get(Scale);}
 void resolution(int n){if(n<4)set(Scale,n);set(LongScale,n<4?0:n-3);}
 void set(int i,float x){auto* a=par[i];a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(x));a->endChangeGesture();}
 std::unique_ptr<Pattern[]> bank{new Pattern[144]};
 AT kit{0},pat{0},part{0},both{0},mute{0},solo{0},width{1104},keyboard{0},light{0},chainSize{0},chain[16]{},mapping[16]{},learn{-1};
 AT hostPaused{0},hostPlaying{0};
 AT hostTempo100{0};
 AT play{0},rec{0},automation{0},cursor{-1},fire[16]{},rolling{0},flash[16]{},pos[16]{},reset{0},drumChannel{3},target{0};
 Lane& lane(int i){return bank[pat].lane[part][i];}
 static String title(int);
 static int program(int,int);
 void factory(int);
 void generate(Random&);void voice(int,Random&);
 void clear(Lane&);
 void copy(Lane&,Lane&);
 void prepareToPlay(double,int)override;
 void releaseResources()override{}
 bool isBusesLayoutSupported(const BusesLayout&)const override;
 void processBlock(AudioBuffer<float>&,MidiBuffer&)override;
 AudioProcessorEditor* createEditor()override;
 bool hasEditor()const override{return true;}
 const String getName()const override{return "GLK-BanzTar";}
 bool acceptsMidi()const override{return true;}
 bool producesMidi()const override{return true;}
 double getTailLengthSeconds()const override{return 8;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return {};}
 void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock&)override;
 void setStateInformation(const void*,int)override;
 bool restore(const void*,int,bool presetOnly=false,bool fromSlot=false);
 void encode(MemoryBlock&,bool);
 void dice(int,bool,Random&);
 bool recall(int);
 Word signature() const;
 bool invalidateEdited();
 CriticalSection snapshotGuard;
 MemoryBlock slots[6]; // 0..4 circular bank, 5 previous state
 AT allVoices{0},nextWrite{0},activeSlot{-1},filled{0};
 std::atomic<Word> activeStamp{0};
 tanz::Engine e;
private:
 MidiBuffer output;
 // The same delay on every output keeps the direct pairs aligned with the mix.
 std::array<tanz::Frame,768> delayLine{};
 std::array<double,768> attenuation{};
 int look=1,head=0,hold=0;
 double reduction=0,sumReduction=0,recovery=0;
 tanz::Frame protect(const tanz::Frame&);
 int current=-1,last[End]{},order=0,clockTicks=0;int64_t lastClock=-1,samples=0;double clockBpm=120;
 double rate=44100,phase=0,expected=-1;
 int64_t tick=0;
 bool running=false,midiRun=false;
 int previousMode=-1;
 struct Pending{int delay=-1,repeats=0,spacing=0,off=0,key=0,channel=0,gate=0;Word hit=0,locks=0;};
 Pending queue[16];
 void strike(int,Word,Word,int,int,bool);
 void change(int,int);
};
