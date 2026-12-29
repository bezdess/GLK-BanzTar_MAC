#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
#define NOMINMAX
#include <windows.h>
using namespace juce;
int main(int argc,char** argv){
 ScopedJuceInitialiser_GUI init;
 VST3PluginFormat fmt;OwnedArray<PluginDescription> found;
 auto dir=File::getCurrentWorkingDirectory();
 File bundle=dir.getChildFile(argv[1]);fmt.findAllTypesForFile(found,bundle.getFullPathName());
 if(found.isEmpty())return 1;
 auto& desc=*found[0];String error;
 std::cout<<desc.name<<" "<<desc.version<<std::endl;
 auto proc=fmt.createInstanceFromDescription(desc,48000,512,error);
 if(!proc){std::cerr<<error;return 2;}
 proc->prepareToPlay(48000,512);
 std::unique_ptr<AudioProcessorEditor> editor(proc->createEditorIfNeeded());if(!editor)return 3;
 editor->addToDesktop(ComponentPeer::windowIsTemporary);
 editor->setTopLeftPosition(-5000,-5000);editor->setVisible(true);
 MessageManager::getInstance()->runDispatchLoopUntil(350);
 auto bounds=editor->getLocalBounds();std::cout<<bounds.toString()<<std::endl;
 Image shot(Image::RGB,bounds.getWidth(),bounds.getHeight(),true);
 HWND root=(HWND)editor->getWindowHandle();
 HWND child=GetWindow(root,GW_CHILD);
 while(child&&GetWindow(child,GW_CHILD))child=GetWindow(child,GW_CHILD);
 if(!child)return 12;
 BITMAPINFO bmi{};bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bmi.bmiHeader.biWidth=shot.getWidth();
 bmi.bmiHeader.biHeight=-shot.getHeight();bmi.bmiHeader.biPlanes=1;bmi.bmiHeader.biBitCount=32;
 HDC dc=CreateCompatibleDC(nullptr);void* pixels=nullptr;
 auto bm=CreateDIBSection(dc,&bmi,DIB_RGB_COLORS,&pixels,nullptr,0);auto prev=SelectObject(dc,bm);
 PrintWindow(child,dc,PW_CLIENTONLY|2);GdiFlush();
 for(int y=0;y<shot.getHeight();++y)for(int x=0;x<shot.getWidth();++x)
    shot.setPixelAt(x,y,Colour(0xff000000u|static_cast<unsigned*>(pixels)[y*shot.getWidth()+x]));
 SelectObject(dc,prev);DeleteObject(bm);DeleteDC(dc);
 auto f=dir.getChildFile(argv[2]);if(f.exists())return 4;
 FileOutputStream out(f);if(!PNGImageFormat().writeImageToStream(shot,out))return 5;
 editor.reset();
 auto setParam=[&](String name,float value){
   for(auto* p:proc->getParameters())if(p->getName(100)==name){p->setValueNotifyingHost(value);return true;}
   std::cout<<"Missing parameter "<<name<<std::endl;return false;
 };
 if(!setParam("SD DECAY",1)||!setParam("SD S DECAY",1)||!setParam("SD TUNE",64.f/127.f))return 6;
 // Measure only statistics in memory. No audio file or audio-device output.
 constexpr double sr=48000.,tau=.6;
 double hz=75*std::pow(290./75,64./127.);
 double omega=2*juce::MathConstants<double>::pi*hz/sr;
 AudioBuffer<float> buf(std::max(2,proc->getTotalNumOutputChannels()),512);MidiBuffer midi;
 for(float wire:{0.f,.55f,1.f}){
    if(!setParam("SD SNAPPY",wire))return 7;
    double lo=1e9,hi=0,minPhase=1e9,maxPhase=-1e9,x=0,y=0;
    int latency=proc->getLatencySamples();int frames=0;
    for(int b=0;b<280;b++){
       buf.clear();midi.clear();if(b==0)midi.addEvent(MidiMessage::noteOn(3,62,(uint8)112),0);
       proc->processBlock(buf,midi);
       for(int j=0;j<512;j++){
          int n=b*512+j-latency;
          double v=buf.getSample(0,j);if(!std::isfinite(v))return 8;
          if(n<4800||n>=57600)continue;
          double w=.5-.5*std::cos(2*juce::MathConstants<double>::pi*(n%4800)/4800.);
          double u=v*std::exp(n/(sr*tau))*w;
          x+=u*std::cos(n*omega);y+=u*std::sin(n*omega);
          if(n%4800==4799){
             double level=std::hypot(x,y)/1200;
             double phase=std::atan2(x,y);
             lo=std::min(lo,level);hi=std::max(hi,level);
             minPhase=std::min(minPhase,phase);maxPhase=std::max(maxPhase,phase);
             x=y=0;++frames;
          }
       }
    }
    std::cout<<"Snappy "<<wire<<" envelopes "<<frames<<" level "<<lo<<" ripple "<<20*std::log10(hi/lo)<<" dB phase range "<<maxPhase-minPhase<<" rad"<<std::endl;
    if(frames!=11||lo<.0001||hi>lo*1.012||maxPhase-minPhase>.015)return 9;
 }
 proc->releaseResources();return 0;
}
