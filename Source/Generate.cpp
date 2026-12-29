#include "Banz.h"
int kitHome(int,int);
void Banz::voice(int i,Random& r){
 int kitIndex=r.nextInt(60);
 for(int c:knobs[i])if(c){
 int home=kitHome(kitIndex,c);
 int value=std::clamp(home+r.nextInt(37)-18,3,122);
 if(c>=SynthFirst){constexpr int floorV[]={0,22,16,56,28,12,26},spanV[]={128,86,62,55,75,46,59};int k=(c-SynthFirst)%7;value=floorV[k]+r.nextInt(spanV[k]);}
 if(c==7||c==89)value=30+r.nextInt(91);
 if(c==77||c==85||c==66)value=r.nextInt(16)*8+4;
 if(c>=78&&c<=83)value=r.nextBool()?127:0;
 if(c==6)value=std::min(78,value);
 if(c==76)value=48+r.nextInt(77);
 if(c==64||c==8||c==24||c==22||c==20)value=std::clamp(value,33,106);
 if(value==get(c))value=(c>=78&&c<=83)?127-value:(value+11)%124;
 set(c,value);
 }
}
void Banz::generate(Random& r){
 auto& pattern=bank[pat];auto& lanes=pattern.lane[part];
 int length=pattern.measure;
 auto chance=[&](int n){return r.nextInt(100)<n;};
 int style=r.nextInt(4),rotate=r.nextInt(4),density=38+r.nextInt(40);
 int pulses=std::max(1,length*(3+r.nextInt(4))/16);
 int last=-1;
 for(int i=0;i<14;i++)for(auto& s:lanes[i].step){s.data=0;s.locks=0;}
 auto hit=[&](int i,int j,int v,int flam=0){
 int offset=lanes[i].len==16?j:j%lanes[i].len;
 auto& s=lanes[i].step[offset];if(!s.vel())s.data=Step::pack(std::clamp(v+r.nextInt(11)-5,1,127),48,flam);
 };
 for(int j=0;j<length;j++){
 int sub=j%4;bool beat=sub==0,back=(j%8==4);
 int w=beat?100:sub==2?55:22;
 bool kick=j==0||(style==0?beat:style==1?j%8==6||j%16==8:style==2?j%8==3||j%16==10:j%16==9);
 if(!kick&&!back&&chance(w/4))kick=true;
 if(kick)hit(j&&sub&&chance(36)?1:0,j,beat?119:92);
 if(back){hit(style==3?8:2,j,111);if(style!=3&&chance(40))hit(8,j,87);}
 else if(!kick&&sub==3&&chance(20))hit(2,j,36);
 if(sub==2&&chance(42))hit(5,j,93);
 else if(!(j%2)||chance(density))hit(6,j,beat?87:sub==2?99:51);
 if(!j&&chance(24))hit(4,j,85);
 if(((j+rotate)*pulses)%length<pulses)hit(13,j,beat?77:61);
 if(!kick&&!back&&chance((100-w)*density/100)){
 constexpr int pool[]={3,7,9,10,11,12};
 int pick=(r.nextInt(5)+last+1)%6;last=pick;
 hit(pool[pick],j,sub==3?83:66,chance(8)?1+r.nextInt(4):0);
 }
 }
}
