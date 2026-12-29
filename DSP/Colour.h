#pragma once
#include <array>
#include <cmath>
#include <algorithm>

namespace tanz {
// Parameters only. No waveform or convolution impulse response.
constexpr int bands=14, knots=18, modes=16;
constexpr double freq[bands]={80,125,190,310,490,790,1240,1980,3150,4900,7000,9300,12300,16500};
constexpr double ms[knots]={0,.35,1,2,3.5,5,7,10,14,19,26,35,48,68,100,165,300,650};
struct Shape {
 double eq[bands]{},gain[knots]{},kick=0,fall=20,weight=0;
 double ratio[modes]{},level[modes]{};
};
struct Bell {
 double b0=1,b1=0,b2=0,a2=0,z1=0,z2=0;
 void init(double f,double db,double sr){
   double w=6.283185307179586*std::min(f/sr,.45);
   double A=std::pow(10.,db/40),alpha=std::sin(w)/2.65;
   double a=1/(1+alpha/A);
   b0=a*(1+alpha*A);b1=-2*std::cos(w)*a;b2=a*(1-alpha*A);a2=a*(1-alpha/A);
   z1=z2=0;
 }
 double run(double x){
   double y=b0*x+z1;
   z1=b1*(x-y)+z2;z2=b2*x-a2*y;
   return y;
 }
};
struct Shaper {
 Shape data{};
 std::array<Bell,bands> L{},R{};
 double gains[knots]{},px[modes]{},py[modes]{},cx[modes]{},cy[modes]{};
 double hp=0,release=0,trigger=0,low=0,attack=0,gain=1,step=0,baseF=1;
 int count=0,segment=0;
 void tune(double scale,double sr){
  for(int i=0;i<modes;i++){
    double f=scale*data.ratio[i];
    double w=6.283185307179586*std::min(f/sr,.48);
    cx[i]=std::cos(w);cy[i]=std::sin(w);
  }
 }
 void init(const Shape& p,double sr,double scale,bool stereo){
   data=p;count=segment=0;baseF=scale;
   for(int k=0;k<bands;k++)if(std::abs(data.eq[k])>.05){
     L[count].init(freq[k],data.eq[k],sr);
     if(stereo)R[count]=L[count];
     count++;
   }
   for(int k=0;k<knots;k++)gains[k]=std::pow(10.,data.gain[k]/20);
   gain=gains[0];step=(gains[1]-gain)*1000/(sr*ms[1]);
   release=std::exp(-1000/(sr*data.fall));hp=std::exp(-1000/(sr*49));
   trigger=attack=1;attackRate=std::exp(-1000/(sr*.15));low=0;
   if(data.weight>0){
     tune(scale,sr);
     for(int k=0;k<modes;k++){
       px[k]=std::cos(2.4*k);py[k]=std::sin(2.4*k);
     }
   }
 }
 double partials(double f,double sr){
   double y=0;
   for(int k=0;k<modes;k++){
     double x=px[k];
     px[k]=cx[k]*x-cy[k]*py[k];py[k]=cy[k]*x+cx[k]*py[k];
     double taper=std::clamp((.475-f*data.ratio[k]/sr)*20.,0.,1.);
     y+=data.level[k]*py[k]*taper;
   }
   return y;
 }
 double recovery(){
   double y=data.kick*(trigger-attack);
   trigger*=release;attack*=attackRate;
   low=hp*low+(1-hp)*y;
   return y-low;
 }
 double attackRate=1;
 void apply(double& l,double& r,double t,double dt,bool stereo){
   if(segment+1<knots&&t>=ms[segment+1]){
      ++segment;gain=gains[segment];
      step=segment+1<knots?(gains[segment+1]-gain)*dt/(ms[segment+1]-ms[segment]):0;
   }
   for(int k=0;k<count;k++){
     l=L[k].run(l);
     if(stereo)r=R[k].run(r);
   }
   l*=gain;
   if(stereo)r*=gain;
   gain+=step;
   if(data.kick!=0){
      const double z=recovery();l+=z;if(stereo)r+=z;
   }
 }
};
}
