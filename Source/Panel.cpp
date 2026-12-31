#include "Banz.h"
using Box=Rectangle<int>;
using Act=std::function<void()>;
class Panel:public Component,private Timer{
public:
 Banz& p;
 struct Hit{Box area;Act click;};
 std::vector<Hit> hits;
 Colour ink,dim,plate,well,red,line,amber;
 Graphics* gg=nullptr;
 int track=0,sel=0,page=0,mode=0,dialog=0,list=0,which=0,held=-1,mark=0,focus=2,bankNum=0,action=0;
 bool user=false,shift=false,roll=false;
 File chosen;Array<File> files;
 String notice;
 TextEditor entry;
 std::function<void(String)> commit;
 std::function<void(int)> drag;
 std::function<void()> finish;
 int start=0,low=0,high=0,lastParam=-1;
 Point<int> down;
 ModifierKeys mods;
 Panel(Banz& a):p(a){
 setSize(1104,p.keyboard?890:812);setWantsKeyboardFocus(true);startTimerHz(20);hits.reserve(300);
 addChildComponent(entry);entry.setPopupMenuEnabled(false);entry.setJustification(Justification::centred);
 entry.onEscapeKey=[this]{cancel();};
 entry.onFocusLost=[this]{cancel();};
 entry.onReturnKey=[this]{auto f=commit;auto s=entry.getText().trim();cancel();if(f)f(s);repaint();};
 }
 void cancel(){commit={};entry.setVisible(false);}
 void field(Box r,String s,std::function<void(String)> f){
 commit=f;entry.setBounds(r);entry.setColour(TextEditor::backgroundColourId,well);entry.setColour(TextEditor::textColourId,ink);
 entry.setColour(TextEditor::highlightColourId,red);entry.setColour(TextEditor::outlineColourId,amber);entry.setColour(TextEditor::focusedOutlineColourId,amber);
 entry.setFont(FontOptions(14));entry.setText(s,false);entry.setVisible(true);entry.grabKeyboardFocus();entry.selectAll();
 }
 Box pressed;
 double pressedAt=-1000;
 bool scaleOpen=false;int scaleHover=-1;
 static Box scaleRow(int row){return {639,413+row*30,122,28};}
 void feedback(Box r,bool on){
 if(pressed!=r)return;
 float t=float(Time::getMillisecondCounterHiRes()-pressedAt);
 float mix=std::clamp((250.f-t)/160.f,0.f,1.f);
 if(mix>0)fill(r,(on||p.light?Colours::black:Colours::white).withAlpha(mix*(on?.29f:p.light?.12f:.16f)),7);
 }
 void buttonHit(Box r,Act fn){
 hit(r,[this,r,fn]{pressed=r;pressedAt=Time::getMillisecondCounterHiRes();fn();});
 }
 void focusLost(FocusChangeType)override{if(scaleOpen){scaleOpen=false;repaint();}}
 void drawScale(){
 hits.clear();
 hit(getLocalBounds(),[this]{scaleOpen=false;});
 Box outer{633,407,134,190};
 fill(outer,line,9);fill(outer.reduced(1),plate,8);
 for(int row=0;row<6;++row){
   int index=5-row;Box r=scaleRow(row);
   bool selected=index==p.resolution();
   if(selected||scaleHover==row)fill(r,selected?red:well,5);
   txt(r,scaleNames[index],14,selected?Colours::white:ink);
   hit(r,[this,index]{p.resolution(index);scaleOpen=false;});
 }
 }
 int shownTempo=0;
 void timerCallback()override{
 if(!pressed.isEmpty()){repaint(pressed);if(Time::getMillisecondCounterHiRes()-pressedAt>=250.)pressed={};}
 if(scaleOpen&&!Process::isForegroundProcess()){scaleOpen=false;repaint();}
 if(entry.isVisible()&&(!entry.hasKeyboardFocus(true)||!Process::isForegroundProcess()))cancel();
 bool dirty=p.cursor>=0||p.cursor!=mark||p.learn>=0;mark=p.cursor;
 const int tempo=p.hostTempo100.load(std::memory_order_relaxed);
 if(tempo!=shownTempo){shownTempo=tempo;if(p.get(Sync)==1)dirty=true;}
 for(auto& a:p.flash)if(a>0){--a;dirty=true;}
 for(int i=0;i<End;i++)if(p.raw[i]&&cache[i]!=p.get(i)){cache[i]=p.get(i);dirty=true;}
 if(p.invalidateEdited())dirty=true;
 if(resizePanel&&(getHeight()!=(p.keyboard?890:812)))resizePanel();if(dirty&&!dialog)repaint();
 }
 Act resizePanel;Random rng;
 int hoverSlot=-1;
 void mouseMove(const MouseEvent& e)override{
  if(scaleOpen){int row=-1;for(int k=0;k<6;k++)if(scaleRow(k).contains(e.getPosition()))row=k;
    if(scaleHover!=row){scaleHover=row;repaint();}return;}
  int i=(e.x-256)/33;
  if(dialog||e.y<765||e.y>=793||e.x<256||i>=5||(e.x-256)%33>=28)i=-1;
  if(i!=hoverSlot){hoverSlot=i;repaint();}
 }
 void mouseExit(const MouseEvent&)override{hoverSlot=-1;repaint();}
 int cache[End]{};
 void mouseDown(const MouseEvent& e)override{
 if(entry.isVisible()){cancel();return;}
 grabKeyboardFocus();down=e.getPosition();mods=e.mods;clicks=e.getNumberOfClicks();
 for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->area.contains(down)){auto f=it->click;f();break;}
 repaint();
 }
 struct StepControl {
 int shift,mask,min,max;
 bool enabled;
 };
 StepControl control(int m)const{
 constexpr int sh[]={0,14,19,7,23,24},mask[]={127,31,15,127,1,127},maxs[]={127,16,14,72,1,127};
 return {sh[m],mask[m],m==3?36:m==0?1:0,maxs[m],
 m==0||(m==1&&track<14&&track!=8)||(m==2&&(track<=2||(track>=9&&track<=11)))||(m>=3&&track>=14&&(m!=5||track==15))};
 }
 static Box stepBox(int j){return {28+roundToInt(66.125f*j),692,56,46};}
 bool stepGesture=false,stepMoved=false;
 float fraction=0;
 int wheelStep=-1,wheelTrack=-1,wheelMode=-1;
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel)override{
 if(scaleOpen||dialog||entry.isVisible()||stepGesture||wheel.isInertial||!wheel.deltaY)return;
 int m=page==1?mode:0;
 auto [a,b,mn,mx,enabled]=control(m);
 if(!enabled)return;
 for(int j=0;j<16;j++)if(stepBox(j).contains(e.getPosition())){
   auto& s=p.lane(track).step[j];if(!s.vel())return;
   if(wheelStep!=j||wheelTrack!=track||wheelMode!=m||fraction*wheel.deltaY<0)fraction=0;
   wheelStep=j;wheelTrack=track;wheelMode=m;
   fraction+=wheel.isSmooth?wheel.deltaY*8.f:(wheel.deltaY>0?1.f:-1.f);
   int delta=int(fraction);fraction-=delta;if(!delta)return;
   sel=j;int val=int((s.data>>a)&b);
   s.field(a,b,std::clamp(val+delta,mn,mx));repaint();return;
 }
 }
 int clicks=1;
 void mouseDrag(const MouseEvent& e)override{if(stepGesture&&drag){
 if(!stepMoved&&std::abs(down.y-e.y)<3)return;
 stepMoved=true;drag(std::clamp(start+roundToInt((down.y-e.y)*(mods.isShiftDown()?.15:std::max(.15,(high-low)*.008))),low,high));repaint();return;}
 if(drag){drag(std::clamp(start+roundToInt((down.y-e.y+e.x-down.x)*(mods.isShiftDown()?.15:std::max(.12,(high-low)*.008))),low,high));repaint();}}
 void mouseUp(const MouseEvent&)override{p.target=track;if(finish)finish();stepGesture=stepMoved=false;finish={};drag={};if(held>=0){p.rolling=0;held=-1;}repaint();}
 bool keyPressed(const KeyPress& k)override{
 if(k==KeyPress::escapeKey){scaleOpen=false;dialog=0;cancel();repaint();return true;}
 if(scaleOpen){
 if(k==KeyPress::upKey||k==KeyPress::downKey){scaleHover=std::clamp((scaleHover<0?5-p.resolution():scaleHover)+(k==KeyPress::upKey?-1:1),0,5);repaint();return true;}
 if(k==KeyPress::returnKey){if(scaleHover>=0)p.resolution(5-scaleHover);scaleOpen=false;repaint();return true;}
 return false;}
 if(lastParam>=0&&(k==KeyPress::upKey||k==KeyPress::downKey)){p.set(lastParam,p.get(lastParam)+(k==KeyPress::upKey?1:-1));repaint();return true;}
 return false;
 }
 void hit(Box b,Act f){hits.push_back({b,f});}
 void fill(Box b,Colour c,float r=0){gg->setColour(c);if(r)gg->fillRoundedRectangle(b.toFloat(),r);else gg->fillRect(b);}
 void txt(Box b,String s,float size,Colour c,bool bold=true){
 gg->setFont(FontOptions(size>=24?"Arial":"Inter",size*(size>=24?1.f:1.06f),size>=24?Font::bold:Font::plain));gg->setColour(c);gg->drawFittedText(s,b,Justification::centred,1,.66f);}
 void btn(Box r,String s,bool on,Act fn){
 bool tab=r.getY()==462||r.getY()==528||r.getY()==527;
 bool mode=r.getY()==528;
 if(on||!tab)fill(r,on?(mode?(p.light?ink:Colour(0xffacaeb5)):red):well,7);
 feedback(r,on);txt(r,s,12.4f,on?(mode?plate:Colours::white):ink);buttonHit(r,fn);}
 void number(Box box,int x,int a,int b,std::function<void(int)> fn){
 field(box,String(x),[=](String s){
 s=s.replaceCharacter(',','.');auto q=s.startsWithChar('-')?s.substring(1):s;
 if(!q.containsOnly("0123456789.")||!q.containsAnyOf("0123456789")||q.indexOfChar('.')!=q.lastIndexOfChar('.'))return;
 double val=s.getDoubleValue();if(std::isfinite(val)&&val>=a&&val<=b)fn(roundToInt(val));});
 }

 void dot(float x,float y,float rad,Colour col){gg->setColour(col);gg->fillEllipse(x-rad,y-rad,rad*2,rad*2);}
 void stroke(float x,float y,float u,float v,Colour col,float w=1){gg->setColour(col);gg->drawLine(x,y,u,v,w);}
 void titleAt(int x,int y,String s,int w=80,float size=12.5f){txt({x-w/2,y-9,w,18},s,size,ink);}
 void knob(int x,int y,int c,String title,int radius=21){
 int val=p.get(c);auto* param=p.par[c];auto range=param->getNormalisableRange();
 bool mini=radius<20;int r=mini?17:radius;int w=mini?70:76;
 Box v{x-12,y+r-10,24,13};
 if(c>=90&&c<=Master){
 r=16;w=52;
 auto levelArc=[&](float angle,Colour col){
   Path arc;arc.addCentredArc(x,y,r,r,0,-2.356195f,angle,true);
   gg->setColour(col);gg->strokePath(arc,PathStrokeType(1.7f,PathStrokeType::curved,PathStrokeType::rounded));
 };
 levelArc(2.356195f,line);
 if(val)levelArc((param->convertTo0to1(float(val))-.5f)*4.71239f,ink);
 titleAt(x,y-28,title,54,12.f);
 v={x-12,y-8,24,16};txt(v,String(val),12.4f,ink);
 }else if(c==Bpm){
 int host=p.hostTempo100.load(std::memory_order_relaxed);
 if(p.get(Sync)==1&&host>0){
   String tempo=host%100==0?String(host/100):String(host*.01,host%10?2:1);
   txt({x-43,y-22,86,30},tempo,tempo.length()>5?25.f:31.f,ink);
   titleAt(x,y+14,"BPM",65,11.5f);return;
 }
 v={x-30,y-21,60,27};txt(v,String(val),31,ink);titleAt(x,y+14,"BPM",65,11.5f);r=28;
 }else{
 float a=(param->convertTo0to1(float(val))-.5f)*4.71239f;
 auto arc=[&](float end,Colour colour){Path path;path.addCentredArc(x,y,r,r,0,-2.356195f,end,true);gg->setColour(colour);gg->strokePath(path,PathStrokeType(mini?1.6f:2.1f,PathStrokeType::curved,PathStrokeType::rounded));};
 arc(2.356195f,line);arc(a,ink);
 v={x-17,y-10,34,20};
 txt(v,String(val),mini?14.f:17.f,ink);
 txt({x-w/2,(mini?y-30:y+r+7)-9,w,18},title,12.1f,ink);
 }
 hit({x-w/2,y-r,w,2*r+(c<90?16:0)},[=,this]{
 lastParam=c;if(c<90)focus=c;
 if(clicks>1){param->beginChangeGesture();param->setValueNotifyingHost(param->getDefaultValue());param->endChangeGesture();return;}
 param->beginChangeGesture();finish=[param]{param->endChangeGesture();};
 start=val;low=int(range.start);high=int(range.end);drag=[param](int z){param->setValueNotifyingHost(param->convertTo0to1(float(z)));};
 });
 hit(v,[=,this]{lastParam=c;if(clicks>1)number(v.expanded(10,5),val,int(range.start),int(range.end),[this,c](int z){p.set(c,z);});else {start=val;low=int(range.start);high=int(range.end);drag=[this,c](int a){p.set(c,a);};}});
 }
 File dir(){return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Glinki Audio/GLK-BanzTar");}
 void browse(bool users){user=users;dialog=1;list=user?0:p.kit/20;notice={};
 files=dir().findChildFiles(File::findFiles,false,"*.banz");files.sort();}
 void save(){
 field({350,25,250,26},"My kit",[this](String name){
 auto f=dir().getChildFile(File::createLegalFileName(name).substring(0,64)+".banz");
 if(name.isEmpty()||f.exists()||dir().createDirectory().failed()){notice="Invalid name or file exists";return;}
 MemoryBlock b;p.getStateInformation(b);if(f.appendData(b.getData(),b.getSize())){chosen=f;notice={};}else notice="Save failed";
 });}
 void choose(int n){p.factory((n+60)%60);chosen=File();notice={};dialog=0;}
 void open(File f){MemoryBlock b;if(f.getSize()<4000000&&f.loadFileAsData(b)&&p.restore(b.getData(),int(b.getSize()),true)){chosen=f;dialog=0;notice={};}else notice="Read failed";}
 void overlay(){
 hits.clear();fill({-108,-45,1104,getHeight()},Colours::black.withAlpha(.63f));hit({-108,-45,1104,getHeight()},[this]{dialog=0;});
 Box box{149,137,590,386};fill(box,line,9);fill(box.reduced(2),plate,8);hit(box,[]{});
 btn({687,153,32,24},"X",false,[this]{dialog=0;});
 if(dialog==1){
 btn({168,153,100,24},"FACTORY",!user,[this]{browse(false);});btn({274,153,100,24},"USER",user,[this]{browse(true);});
 int count=user?files.size():60;
 btn({527,153,32,24},"<",false,[this]{list=std::max(0,list-1);});
 txt({561,153,78,24},String(list+1)+" / "+String(std::max(1,(count+19)/20)),13,ink);
 btn({641,153,32,24},">",false,[=,this]{if((list+1)*20<count)list++;});
 if(!count)txt({170,274,548,80},"SAVE creates a user preset",16,dim);
 for(int j=0;j<20;j++){int n=list*20+j;if(n>=count)break;
 Box r{168+(j/10)*280,190+j%10*31,272,27};
 btn(r,user?files[n].getFileNameWithoutExtension():Banz::title(n),user?chosen==files[n]:p.kit==n,[=,this]{if(user)open(files[n]);else choose(n);});}
 }else{
 txt({170,260,548,50},dialog==2?"Delete "+chosen.getFileNameWithoutExtension()+" ?":"Clear this pattern, both parts?",19,ink);
 btn({310,335,120,30},"CANCEL",false,[this]{dialog=0;});
 btn({458,335,120,30},dialog==2?"DELETE":"CLEAR",true,[this]{
 if(dialog==2){if(chosen.getParentDirectory()==dir()&&chosen.moveToTrash())chosen=File();else notice="Delete failed";}
 else for(auto& part:p.bank[p.pat].lane)for(auto& l:part)p.clear(l);dialog=0;});
 }}

 void paint(Graphics& g)override{
 gg=&g;hits.clear();bool light=p.light;
 ink=Colour(light?0xff202027:0xfff9f9fa);dim=Colour(light?0xff46464c:0xffc3c3cb);amber=ink;
 plate=Colour(light?0xffe8e5dc:0xff15151a);well=Colour(light?0xffdad7d0:0xff242327);red=Colour(0xffc23340);line=Colour(light?0xffb6b3aa:0xff413e43);
 g.fillAll(Colour(light?0xffeeeae1:0xff111114));
 ColourGradient bg(Colour(light?0xfff3ddd3:0xff422129),940,-210,Colour(light?0xffeeeae1:0xff111114),520,475,true);
 if(!light){
 bg=ColourGradient(Colour(0xff101013),0,445,Colour(0xff14151a),1104,0,false);
 bg.addColour(.22,Colour(0xff141316));
 bg.addColour(.43,Colour(0xff21181d));
 bg.addColour(.55,Colour(0xff2b1b20));
 bg.addColour(.65,Colour(0xff281a20));
 bg.addColour(.84,Colour(0xff1a181e));
 }
 g.setGradientFill(bg);g.fillAll();
 if(!light){
 ColourGradient shade(Colour(0x00101013),0,84,Colour(0xb0101013),0,450,false);
 g.setGradientFill(shade);g.fillAll();
 }
 if(light)fill({0,444,1104,368},Colour(0xffe5e1d9));
 else{
 ColourGradient lowerBg(Colour(0xff0e0e11),0,750,Colour(0xff131419),1104,506,false);
 lowerBg.addColour(.22,Colour(0xff151317));lowerBg.addColour(.46,Colour(0xff291b21));
 lowerBg.addColour(.60,Colour(0xff261a20));lowerBg.addColour(.84,Colour(0xff18171c));
 g.setGradientFill(lowerBg);g.fillRect(0,444,1104,446);
 ColourGradient shadow(Colour(0x000a0a0d),0,510,Colour(0xaa0a0a0d),0,788,false);
 g.setGradientFill(shadow);g.fillRect(0,444,1104,446);
 }
 fill({0,450,1104,56},Colour(light?0xffdad7d0:0x0dffffff));
 for(int j=0;j<4;j++)stroke(29+6*j,44-j%2*4,35+6*j,25+j%2*4,red,4);
 titleAt(141,32,"GLK-BanzTar",166,28);titleAt(137,52,"G L I N K I   A U D I O",166,10.6f);
 txt({225,23,80,28},"v" JucePlugin_VersionString,12,dim);
 Box preset{332,22,285,31};fill(preset,well,8);
 txt(preset.reduced(40,0),notice.isNotEmpty()?notice:chosen==File()?Banz::title(p.kit):chosen.getFileNameWithoutExtension(),13.6f,ink);
 hit(preset,[this]{browse(false);});
 for(int d:{-1,1}){int x=d<0?348:601;stroke(x-2*d,33,x+2*d,37,ink,1.5);stroke(x+2*d,37,x-2*d,41,ink,1.5);
 hit({x-15,22,30,31},[this,d]{choose(p.kit+d);});}
 stroke(562,36,565,39,ink);stroke(565,39,568,36,ink);
 btn({625,22,51,31},"SAVE",false,[this]{save();});btn({683,22,43,31},"DEL",false,[this]{if(chosen!=File())dialog=2;else browse(true);});
 btn({896,22,42,31},p.get(Quality)?"HQ":"ECO",false,[this]{flip(Quality);});btn({945,22,80,31},"   AUTO HQ",false,[this]{flip(Offline);});dot(956,37,2.5,p.get(Offline)?red:line);
 btn({1036,22,40,31},"",false,[this]{p.light=!p.light;});dot(1056,37,7,ink);if(!light)dot(1059,35,6,well);else for(int j=0;j<8;j++){float a=j*.785398f;stroke(1056+9*std::cos(a),37+9*std::sin(a),1056+11*std::cos(a),37+11*std::sin(a),ink,1.3f);}
 titleAt(811,37,String(names[track])+(action?"   /   SELECT":"   /   TRIGGER"),148,12);
 
 for(int j=0;j<=16;j++)knob(56+j*62,108,90+j,j==16?"MAIN":names[j]);
 if(track>=14){
 const auto& ids=knobs[track];
 titleAt(552,165,String(names[track])+"   /   SYNTH",230,16);
 btn({846,150,113,30},"DRUM PANEL",false,[this]{track=0;});
 btn({145,150,113,30},p.get(Split)?(track==14?"MIDI CH 1":"MIDI CH 2"):"OMNI",p.get(Split),[this]{flip(Split);});
 constexpr int order[]={1,2,0,3,4,5,6,7};
 constexpr const char* groups[]={"OSCILLATOR","LOW PASS","FILTER ENV","AMPLIFIER"};
 for(int j=0;j<4;j++){
    int x=246+j*204;
    titleAt(x,209,groups[j],180,13);
    if(j)fill({x-102,202,1,215},line);
    fill({x-87,230,174,72},well,5);
    stroke(x-77,266,x+77,266,line,1);
    Path path;
    for(int k=0;k<=154;k++){
       double t=k/154.,y=0;
       if(j==0){
         double a=std::fmod(t*2.,1.),w=.5+(p.get(ids[2])-64)*.00625,m=p.get(ids[1])/127.;
         y=((a<w?2.:0.)-2*w)*(1-m)+(2*a-1)*m;
         y*=.53;
       }else if(j==1){
         double r=std::exp2((t-p.get(ids[0])/127.)*7.),q=.5*std::exp2(p.get(ids[3])/36.);
         y=std::clamp(.55*std::log2(1./std::hypot(1-r*r,r/q))+.23,-.85,.9);
       }else if(j==2)y=(p.get(ids[4])-64)/70.*std::exp(-t*std::exp2(2.-(p.get(ids[5])-64)/24.));
       else {
         double peak=.035+.42*p.get(ids[6])/127.;
         y=1.6*(t<peak?t/peak:t<.54?1.:std::exp(-(t-.54)/(.015+.23*p.get(ids[7])/127.)))-.8;
       }
       if(!k)path.startNewSubPath(x-77,266-30*y);else path.lineTo(x-77+k,266-30*y);
    }
    gg->setColour(ink);gg->strokePath(path,PathStrokeType(1.6f));
    for(int k=0;k<2;k++){int c=ids[order[j*2+k]];knob(x-46+k*92,355,c,label(c),27);}
 }
 }else{
 constexpr int grid[]={2,64,8,11,12,70,72,75,19,20,65,3,9,13,67,15,74,18,21,22,4,5,10,14,68,16,17,76,23,24};
 for(int j=0;j<30;j++)knob(183+j%10*82,191+j/10*100,grid[j],label(grid[j]));
 for(int j:{0,2,3,5,7,8,10})fill({142+j*82,149,1,282},line.withAlpha(.45f));
 fill({634,149,1,182},line.withAlpha(.45f));
 const int xs[]={224,347,470,593,675,757,880,675,634,880,880};
 const char* sections[]={"BD1","BD2","SD","CY","OH","CP","HTC","HH","CL","MTC","LTC"};
 for(int j=0;j<11;j++)txt({xs[j]-36,j<7?143:j==7||j==9?243:343,72,16},sections[j],11.6f,dim);
 }
 btn({28,151,85,34},"   REC",p.rec,[this]{p.rec=!p.rec;});dot(48,168,3.5,p.rec?ink:red);
 btn({28,200,85,34},"ACC / BND",page==1,[this]{page=1;mode=mode==0?2:0;});
 btn({28,249,85,34},"SOUND",page==2,[this]{page=2;});
 btn({28,298,85,34},"ROLL",roll,[this]{roll=!roll;page=1;mode=1;});
 btn({28,347,85,34},"CHAIN",p.chainSize>0,[this]{page=3;bankNum=p.pat/16;});
 btn({28,396,85,34},"PATTERN",page==3,[this]{page=3;bankNum=p.pat/16;});
 knob(1033,180,Bpm,"BPM");
 const bool enabled=p.get(SeqEnabled)!=0;
 btn({991,219,85,34},enabled?"SEQ ON":"SEQ OFF",enabled,[this]{p.hostPaused=0;flip(SeqEnabled);});
 const bool stopping=enabled&&p.cursor>=0;
 const Box transport{991,263,85,34};
 btn(transport,"",enabled,[this]{if(!p.get(SeqEnabled))return;if(p.get(Sync)==1){if(p.hostPlaying)p.hostPaused=!p.hostPaused;}else if(p.get(Sync)==0)p.play=!p.play;});
 auto fg=enabled?Colours::white:dim;
 if(stopping)fill({1009,276,8,8},fg,1);
 else{Path arrow;arrow.addTriangle(1009,275,1018,280,1009,285);g.setColour(fg);g.fillPath(arrow);}
 txt({1022,263,38,34},stopping?"STOP":"PLAY",12.4f,fg);
 btn({991,307,85,34},"SHUFFLE",p.get(Swing)>0,[this]{page=0;focus=Swing;});
 btn({991,351,85,34},"SELECT",action==1,[this]{action=action==1?0:1;});
 btn({991,396,85,34},"SHIFT",shift,[this]{shift=!shift;});
 for(int i=0;i<16;i++){
 int x=28+roundToInt(i*66.125f),j=(i+2)%16;
 const char* alt[]={"LENGTH","SCALE","A+B","STORE","CLEAR","SET A","SET B","SET C","COPY","ROLL","KNOB","MEAS","SYNC","GATE","MAN","SETUP"};
 btn({x,462,56,32},shift?alt[j]:names[i],track==i||p.flash[i],[=,this]{
 if(shift){shortcut(j);shift=false;return;}
 if(mods.isRightButtonDown()){toggleChannel(i,mods.isShiftDown());return;}
 track=i;if(action!=1)p.fire[i]=std::clamp(36+(down.y-462)*3,1,127);
 if(roll&&action==0){held=i;p.rolling=1<<i;}
 });
 if((p.mute|p.solo)&(1<<i))titleAt(x+28,503,p.mute&(1<<i)?"MUTE":"SOLO",54,11);
 else if(p.solo)fill({x+1,463,54,30},plate.withAlpha(.58f),3);
 }
 lower();keys();if(scaleOpen)drawScale();else if(dialog){Graphics::ScopedSaveState saved(g);g.setOrigin(108,45);overlay();for(auto& h:hits)h.area.translate(108,45);}
 }
 void toggleChannel(int i,bool solo){
    const int bit=1<<i;
    if(solo){if((p.solo.fetch_xor(bit)&bit)==0)p.mute.fetch_and(~bit);}
    else if((p.mute.fetch_xor(bit)&bit)==0)p.solo.fetch_and(~bit);
    p.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
 }
 void flip(int c){p.set(c,!p.get(c));}
 void shortcut(int j){
 switch(j){case 0:case 11:page=0;break;case 1:page=0;scaleHover=-1;scaleOpen=true;break;case 2:p.both=!p.both;break;
 case 3:save();break;case 4:dialog=3;break;case 5:case 6:case 7:bankNum=(j-5)*3;page=3;break;
 case 8:copyPart();break;case 9:roll=!roll;p.rec=roll;break;case 10:p.automation=!p.automation;break;
 case 12:p.hostPaused=0;p.play=0;p.set(Sync,(p.get(Sync)+1)%3);break;case 13:page=1;mode=4;break;case 14:action=0;break;case 15:page=4;break;}}
 void copyPart(){for(int i=0;i<16;i++)p.copy(p.lane(i),p.bank[p.pat].lane[1-p.part][i]);}

 void dial(Box r,String title,int v,int a,int b,std::function<void(int)> f){
 fill(r,well,7);txt(r.withTrimmedRight(36),title,12.4f,ink);Box num=r.removeFromRight(36);txt(num,String(v),13,amber);
 hit(r,[=,this]{start=v;low=a;high=b;drag=f;if(mods.isRightButtonDown())f(v>=b?a:v+1);});
 hit(num,[=,this]{if(clicks>1)number(num,v,a,b,f);else{start=v;low=a;high=b;drag=f;}});
 }
 void lockIcon(int x,int y,bool locked){
 Graphics::ScopedSaveState state(*gg);
 gg->setOrigin(x,y);
 auto col=locked?Colour(p.light?0xffbd2536:0xffee4855):ink.withAlpha(.76f);
 gg->setColour(col);
 Path shackle;
 shackle.startNewSubPath(-3.5f,-1.f);
 shackle.lineTo(-3.5f,-4.f);
 shackle.cubicTo(-3.5f,-8.8f,3.5f,-8.8f,3.5f,-4.f);
 if(locked)shackle.lineTo(3.5f,-1.f);
 gg->strokePath(shackle,PathStrokeType(1.65f,PathStrokeType::curved,PathStrokeType::rounded));
 if(locked)gg->fillRoundedRectangle(-6.5f,-1.8f,13.f,9.6f,2.3f);
 else gg->drawRoundedRectangle(-5.75f,-1.f,11.5f,8.f,1.8f,1.5f);
 dot(0,3,1.12f,locked?Colours::white:col);
 }
 void lower(){
 auto& l=p.lane(track);auto& st=l.step[sel];
 const char* pages[]={"GROOVE","STEPS","SOUND","PATTERN","SETUP"};

 for(int j=0;j<5;j++){int x=59+j*75;titleAt(x,542,pages[j],78,12.5f);if(j==page)fill({x-30,556,60,3},red,1);hit({x-35,525,70,34},[this,j]{page=j;bankNum=p.pat/16;});}
 for(int j=0;j<2;j++)btn({412+37*j,528,30,28},j?"B":"A",p.part==j,[=,this]{p.part=j;});
 btn({486,528,42,28},"A+B",p.both,[this]{p.both=!p.both;});
 const int ax[]={553,604,649,700};
 const char* acts[]={"TRIG","SEL","MUTE","SOLO"};
 for(int j=0;j<4;j++){
   bool lit=j<2?action==j:((j==2?p.mute.load():p.solo.load())&(1<<track))!=0;
   btn({ax[j],528,j==1?38:44,28},acts[j],lit,[this,j]{
     if(j==0){action=0;p.fire[track]=110;}
     else if(j==1)action=1;
     else if(mods.isShiftDown()){if(j==2)p.mute=0;else p.solo=0;}
     else toggleChannel(track,j==3);
   });
 }

 btn({751,527,45,30},"ALL",p.allVoices,[this]{p.allVoices=!p.allVoices;p.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));});
 for(int j=0;j<2;j++){int x=j?936:801,w=j?140:122;
 Box r{x,527,w,30};fill(r,well,7);feedback(r,false);
 txt(r,j?"RANDOM PATTERN":"RANDOM VOICE",12.3f,ink);
 buttonHit(r,[this,j]{p.dice(track,j!=0,rng);});
 }
 if(page==0){

 dial({28,602,112,30},"LENGTH",l.len,1,16,[&l](int n){l.len=n;});
 dial({154,602,124,30},"MEASURE",p.bank[p.pat].measure,1,16,[this](int v){p.bank[p.pat].measure=v;});
 dial({292,602,104,30},"SHIFT",l.shift,0,127,[&l](int n){l.shift=n;});
 dial({410,602,116,30},"SHUFFLE",l.shuffle,0,15,[&l](int n){l.shuffle=n;});
 dial({540,602,110,30},"GLOBAL",p.get(Swing),0,15,[this](int n){p.set(Swing,n);});
 btn({664,602,72,30},"",false,[this]{shortcut(1);});
 txt({667,602,50,30},scaleNames[p.resolution()],12.4f,ink);
 int dir=scaleOpen?2:-2;
 stroke(717,617-dir,721,617+dir,ink,1.4f);stroke(721,617+dir,725,617-dir,ink,1.4f);
 btn({750,602,114,30},"KNOB REC",p.automation,[this]{p.automation=!p.automation;});
 btn({878,602,78,30},p.part?"B > A":"A > B",false,[this]{copyPart();});
 btn({970,602,106,30},"CLR TRK",false,[this,&l]{if(clicks>1)p.clear(l);});
 }else if(page==1){
 const char* types[]={"VELOCITY","FLAM","BEND","NOTE","TIE","CV 3"};
 for(int m=0;m<6;m++)btn({140+m*86,586,81,22},types[m],mode==m,[this,m]{mode=m;});
 btn({664,586,89,22},"ROLL x"+String(p.get(Roll)+2),roll,[this]{p.set(Roll,(p.get(Roll)+1)%4);});
 txt({768,586,196,22},String(names[track])+"    /    STEP "+String(sel+1),14,amber);
 dial({140,615,136,25},"VELOCITY",st.vel(),0,127,[&st](int n){if(!st.data)st.data=Step::pack(n);else st.field(0,127,n);});
 for(int j=0;j<3;j++)btn({283+j*56,615,50,25},String(40+j*42+(j==2?3:0)),false,[&st,j]{int n=j==2?127:40+j*42;if(!st.data)st.data=Step::pack(n);else st.field(0,127,n);});
 lockIcon(487,627,false);titleAt(518,627,"ALL",32,11.7f);hit({458,615,89,25},[&st]{st.locks=0;});
 txt({555,615,409,25},track==14?"NOTE / TIE":track==15?"NOTE / TIE    -    CV 3 controls bass filter":track==8?"CP has its own pulse train":"Drag step vertically to edit   /   Right click to select",12,dim);
 }else if(page==2){
 titleAt(90,579,names[track],108,14);titleAt(90,609,"STEP  "+String(sel+1).paddedLeft('0',2),110,12.4f);fill({151,572,1,85},line);
 lockIcon(73,646,false);titleAt(104,646,"ALL",32,11.7f);hit({44,635,92,22},[&st]{st.locks=0;});
 int count=0;for(int n:knobs[track])if(n)++count;
 for(int j=0;j<8;j++)if(int c=knobs[track][j]){
 int x=606+(2*j-count+1)*57;knob(x,609,c,label(c),11);
 int v=st.value(j);lockIcon(x,646,v>=0);hit({x-40,635,80,22},[this,&st,c,j]{st.lock(j,st.value(j)<0?p.get(c):-1);});}
 
 }else if(page==3){
 dial({140,586,100,24},"BANK",bankNum+1,1,9,[this](int n){bankNum=n-1;});
 btn({248,586,92,24},"CHAIN +",false,[this]{int k=p.chainSize;if(k<16){p.chain[k]=p.pat.load();p.chainSize=k+1;}});
 btn({346,586,84,24},"RESET",false,[this]{p.chainSize=0;});
 btn({436,586,88,24},"CLEAR",false,[this]{dialog=3;});
 btn({530,586,94,24},"COPY TO",which,[this]{which=!which;});
 String chain;for(int j=0;j<p.chainSize;j++)chain+=String(p.chain[j]+1)+" ";
 txt({629,586,335,24},chain.isEmpty()?"Select 1 of 16 patterns":chain,12,amber);
 for(int j=0;j<16;j++){
 int n=j+bankNum*16;
 btn({140+j*52,616,44,26},String(n+1),n==p.pat,[this,n]{if(which){p.bank[n].measure=p.bank[p.pat].measure.load();for(int b=0;b<2;b++)for(int i=0;i<16;i++)p.copy(p.bank[p.pat].lane[b][i],p.bank[n].lane[b][i]);which=0;}p.pat=n;});}
 }else{
 btn({140,586,130,26},p.get(Accent)?"3 ACCENTS":"VELOCITY",p.get(Accent),[this]{flip(Accent);});
 btn({276,586,118,26},p.get(Split)?"CH 1 / 2 / "+String(p.drumChannel.load()):"OMNI",false,[this]{flip(Split);});
 btn({400,586,110,26},"MIDI OUT",p.get(Send),[this]{flip(Send);});
 btn({516,586,108,26},"BD CHOKE",p.get(Link),[this]{flip(Link);});
 dial({630,586,94,26},"A4 Hz",p.get(Ref),400,480,[this](int n){p.set(Ref,n);});
 btn({730,586,125,26},"LEARN  "+String(names[track]),p.learn==track,[this]{p.learn=p.learn==track?-1:track;});
 btn({861,586,103,26},"RESET MAP",false,[this]{for(auto& a:p.mapping)a=-1;p.learn=-1;});
 txt({140,618,824,24},"CH 1   Lead      /      CH 2   Bass      /      CH "+String(p.drumChannel.load())+"   Drums      +      Right click a pad to mute      +      Double click a value to edit",12,dim);
 }
 for(int j=0;j<16;j++){
 auto& s=l.step[j];int v=s.vel();Box r=stepBox(j);int x=r.getX();
 int m=page==1?mode:0;
 auto ctl=control(m);
 int a=ctl.shift,b=ctl.mask,mn=ctl.min,mx=ctl.max;
 int val=int((s.data>>a)&b);bool enabled=ctl.enabled;

 bool live=p.cursor>=0&&p.pos[track]==j;
 if(live||(page!=0&&sel==j))fill(r,ink,8);fill(r.reduced(live||(page!=0&&sel==j)?2:0),v?red:well,7);
 txt({x,668,56,19},String(j+1).paddedLeft('0',2),12.5f,j>=l.len?line:ink);
 txt(r,!enabled?"-":v?String(val-(m==2?7:0)):s.locks?"L":"-",14.5f,v?Colours::white:dim);
 if(s.locks)fill({x+46,727,4,4},ink);if(live)fill({x+6,695,44,3},ink,1);
 
 hit(r,[=,this,&s]{
 sel=j;if(mods.isRightButtonDown()||!enabled)return;
 const bool on=s.vel()!=0;
 auto init=[&s,note=track==14?60:48]{
   if(!s.vel()){if(s.data<=127)s.data=Step::pack(110,note);else s.field(0,127,110);}
 };
 start=on?int((s.data>>a)&b):m==0?110:m==2?7:m==3?(track==14?60:48):m==5?64:0;
 low=mn;high=mx;stepGesture=true;stepMoved=false;
 drag=[&s,a,b,init](int z){init();s.field(a,b,z);};
 finish=[this,&s,on,m,a,b,init]{
   if(stepMoved)return;
   if(!on)init();
   else if(page!=1)s.field(0,127,0);
   else if(m==4)s.field(a,b,!((s.data>>a)&b));
 };
 if(page==1&&clicks>1&&m!=4){
    stepGesture=false;finish={};drag={};
    number({x,705,56,20},start-(m==2?7:0),mn-(m==2?7:0),mx-(m==2?7:0),[&s,a,b,m,init](int z){init();s.field(a,b,z+(m==2?7:0));});
 }
 });}
 }

 void keys(){
 fill({0,750,1104,60},p.light?Colour(0xffdedbd1):Colour(0x08ffffff));
 
 for(int i=0;i<5;i++){
   int x=256+33*i;bool selected=p.activeSlot==i,used=p.filled&(1<<i);
   Box r{x,765,28,28};fill(r,selected?red:used?dim:line,5);
   fill(r.reduced(selected?2:1),selected?well.interpolatedWith(red,.22f):well,4);
   txt(r,String(i+1).paddedLeft('0',2),12.7f,used?ink:dim.withAlpha(.54f));
   if(i==p.nextWrite)fill({x+8,797,12,2},red,1);
   hit(r,[this,i]{if(p.recall(i)){chosen=File();notice={};}});
 }
 btn({650,765,112,28},"BEFORE RANDOM",false,[this]{if(p.recall(5)){chosen=File();notice={};}});
 if(!(p.filled&32))fill({650,765,112,28},well.withAlpha(.56f),4);
 if(hoverSlot>=0){
   String hint=String(p.filled&(1<<hoverSlot)?"RECALL SNAPSHOT ":"EMPTY SNAPSHOT ")+String(hoverSlot+1).paddedLeft('0',2);
   if(p.nextWrite==hoverSlot)hint+="    /    NEXT RANDOM WRITES HERE";
   Box bubble{148,718,380,26};fill(bubble,line,5);fill(bubble.reduced(1),well,4);txt(bubble,hint,12,ink);
 }
 const char* full[]={"BASS DRUM 1","BASS DRUM 2","SNARE DRUM","RIM SHOT","CYMBAL","OPEN HAT","HI HAT","CLAVES","CLAP","LOW TOM","MID TOM","HIGH TOM","COWBELL","MARACAS","LEAD SYNTH","BASS SYNTH"};
 gg->setColour(ink);gg->setFont(FontOptions("Arial",12.5f,Font::bold));gg->drawText(String(names[track])+"    /    "+full[track],28,769,218,20,Justification::centredLeft);
 titleAt(552,779,"PATTERN    "+String(p.pat+1).paddedLeft('0',2)+(p.part?" B":" A"),180);
 dot(899,779,2.6f,red);titleAt(942,779,p.get(Sync)==0?"INTERNAL":p.get(Sync)==1?"HOST":"MIDI CLK",80);
 hit({890,763,100,32},[this]{p.set(Sync,(p.get(Sync)+1)%3);p.play=0;p.hostPaused=0;});
 btn({1010,767,66,24},"",p.keyboard,[this]{p.keyboard=!p.keyboard;resizePanel();});
 auto midiInk=p.keyboard?Colours::white:ink;
 txt({1019,767,32,24},"MIDI",12.4f,midiInk);
 int d=p.keyboard?-2:2;stroke(1055,779-d,1059,779+d,midiInk,1.5f);stroke(1059,779+d,1063,779-d,midiInk,1.5f);
 if(!p.keyboard)return;
 fill({28,810,1048,1},line);int root=p.get(Root);titleAt(43,847,"MIDI");
 for(int j=0;j<5;j++)btn({72+39*j,834,30,26},"C"+String(j+1),root==j+1,[this,j]{p.set(Root,j+1);});
 titleAt(294,847,String(24+12*root));
 for(int pass=0;pass<2;pass++){int idx=0;for(int j=0;j<16;j++){
 bool black=String("010100101010")[j%12]=='1';int x=322+idx*81;if(!black)idx++;if(pass!=black)continue;
 Box r=black?Box(x-24,821,46,29):Box(x,822,j==14?106:79,50);
 fill(r,p.flash[j]?red:Colour(black?0xff101116:0xffdadce0),2);
 txt({r.getX(),black?826:851,black?46:79,20},names[j],13,black||p.flash[j]?Colours::white:Colours::black);
 hit(r,[=,this]{track=j;p.fire[j]=std::clamp(1+127*(down.y-r.getY())/(r.getHeight()-1),1,127);});
 }}
 }
};
class Editor:public AudioProcessorEditor{
public:
 Panel panel;
 Editor(Banz& a):AudioProcessorEditor(a),panel(a){
 int w=a.width;addAndMakeVisible(panel);setResizable(true,false);
 panel.resizePanel=[this]{resizeTo(panel.p.width);};resizeTo(w);}
 void resizeTo(int w){int h=panel.p.keyboard?890:812;
 panel.setSize(1104,h);getConstrainer()->setFixedAspectRatio(1104./h);
 setResizeLimits(736,h*2/3,2208,h*2);setSize(w,roundToInt(w*h/1104.));resized();}
 void resized()override{panel.setTransform(AffineTransform::scale(getWidth()/1104.f));panel.p.width=getWidth();}
};
AudioProcessorEditor* Banz::createEditor(){return new Editor(*this);}
