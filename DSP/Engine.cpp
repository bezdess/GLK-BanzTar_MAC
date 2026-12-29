#include "Engine.h"
#include "Programs.h"
#include "Calibrated.h"
#include "Profiles.h"
#include "Trim.h"
#include "Resonators.h"
#include "Finish.h"
#include "Selection.h"
#include "Decay.h"
#include "Ids.h"
#include "Map.h"
#include "Envelope.h"
#include "Spectral.h"
#include "Polish.h"
#include <new>
namespace tanz {
constexpr double pi=3.141592653589793;
static double wrap(double a){return a-std::floor(a);}
static double sine(double x){return std::sin(2*pi*x);}
#include "Articulation.inc"
void Output::next(double& l,double& right,int id,double ms,double hz,double phase,double duration,double noise,double ratio){
 if(!t)return;
 double n=white(),sh=(n-last)*.707107;
 last=n;lp+=k*(l-lp);
 double top=l-lp;
 double pk=t->peak;
 double env=std::max(0.,1.-burst);
 switch(id){
 case SD:{
   // Exciter, wire edge and shell are separate. No extra wire noise at CC13=0.
   double wire=std::clamp(noise/.055,0.,1.);
   l*=1+(.26+.048*t->edge)*edge+.09*body;
   l+=top*(.145*edge+.085*body)+sh*edge*wire*std::min(.046*pk,.56*t->hf+.003*pk);
   break;
 }
 case CP:{
   double m=.5*(l+right),d=.5*(l-right)*side;
   double g=(1+.20*body+.075*air+.035*t->edge*edge);
   l=(m+d)*g;right=(m-d)*g;
   break;
 }
 case CL:{
   double sustain=std::clamp(duration/2.5,.28,1.);
   l+=pk*env*((.019*ring+.063*body)*sustain*sine(phase+.017*hz*ms*.001)+.025*body*sine(2.03*hz*ms*.001));
   l+=.8*t->hf*sh*edge;
   break;
 }
 case RS:{
   double breath=env*(.0048*air+.0016*slow);
   l+=pk*(.034*ring*env*sine(1.09*hz*ms*.001)+breath*sh)+t->hf*sh*edge;
   break;
 }
 case CB:{
   double decay=std::clamp(duration/22.,.09,1.);
   l+=pk*decay*(.061*air*sine(ms*.001*hz*ratio)+.024*body*sine(ms*.001*hz*(ratio+1)));
   l+=.054*top*body;
   l*=1+.15*body-.40*std::clamp((ms-42)/55.,0.,1.)*decay;
   break;
 }
 case LTC:case MTC:case HTC:{
   double hold=std::clamp(duration/40.,.1,1.);
   double contour=hold*std::exp(-ms/std::max(2.,.56*duration));
   l+=pk*contour*(.041*sine(2*phase+.07)+.024*sine(3*phase)+.012*sine(4*phase));
   l+=edge*((id==HTC?.67:1.12)*t->hf*sh+.027*pk*sine(1.51*ms));
   l*=1+.10*body+.075*hold*(1-air);
   break;
 }
 case Bass:{
   double punch=.5*body+.5*air;
   // Even and odd harmonics under the fundamental, and a small switching transient.
   l+=pk*(1-edge)*((.015+.024*punch)*sine(2*phase+.12)+.009*sine(3*phase+.39)
       +.004*punch*sine(5*phase)+.00040*sh*(1-air));
   l*=1+.14*punch+.16*body;
   break;
 }
 case CY:case OH:case HH:{
   l+=.053*top*body;
   l*=1+.062*body+.035*air;
   break;
 }
 case MA:{
   l*=1+.16*(1-air)-.21*body;
   l+=.004*pk*sh*(slow-air);
   break;
 }
 default:break;
 }
 if(t->drive>.00001){
   l=L.step(l,t->drive)*t->gain;
   if(id==CP)right=R.step(right,t->drive)*t->gain;
 }
 if(id==CP){
    // Keep the clustered impacts forward without lifting the diffuse decay.
    double k=std::clamp((ms-12.)/22.,0.,1.);
    double g=1.04-.20*k*k*(3-2*k);
    lopL+=this->k*(l-lopL);lopR+=this->k*(right-lopR);
    l=(.83*l+.17*lopL)*g;right=(.83*right+.17*lopR)*g;
 }
 if(id!=CP)right=l;
 if(id==MA){
    double diff=.013*white()*std::abs(l);
    l+=diff;right-=diff;
 }
 l/=tilt;right*=tilt;
 auto decay=[](double& x,double c){x=x<1e-24?0:x*c;};
 decay(edge,e);decay(body,b);decay(air,a);decay(burst,h);decay(ring,r);decay(slow,s);
}
static double blep(double p,double d){
 if(p<d){p/=d;return 2*p-p*p-1;}
 if(p>1-d){p=(p-1)/d;return p*p+2*p+1;}
 return 0;
}
static double pulse(double p,double d,double w=.5){
 return (p<w?2.:0.)-2*w+blep(p,d)-blep(wrap(p-w),d);
}
double metalSource(std::array<double,6>& a,double step){
 double y=0;
 for(int j=0;j<6;j++){
    const double d=step/(8+j);
    a[j]=wrap(a[j]+d);
    y+=pulse(a[j],d,.032);
 }
 return y*.75;
}
void Filter::set(double f,double q,double sr){
 g=std::tan(pi*std::clamp(f/sr,.00001,.45));k=1/std::clamp(q,.3,24.);h=1/(1+g*(g+k));
}
double Filter::run(double x,int mode){
 double v=h*(a+g*(x-b)),l=b+g*v;
 a=2*v-a;b=2*l-b;
 return mode==0?l:mode==1?k*v:x-k*v-l;
}
static constexpr double bells[][2]={{257.8,386.7},{280.5,421.1},{304.7,457.8},{328.9,493.7},{353.8,531.7},{383.8,575},{410.2,614.5},{435.1,653.3},{464.4,696.5},{491.5,737.5},{522.2,783.7},{550,824.7},{580.8,870.8},{605.7,908.9},{633.5,950},{653.3,980}};
Patch initial(Id i){
 Patch p={60,140,.35,0,30,0,0,0,0,5500,.8,20,.5,2,0,0,0,.4};
 switch(i){
 case BD1:p[F]=52;p[Pitch]=20;p[H3]=.03;p[Click]=.06;p[Attack]=1;break;
 case BD2:p[H2]=.06;p[H3]=.01;p[Click]=.02;p[Pitch]=.5;p[Tp]=180;p[Attack]=.08;break;
 case SD:p[F]=150;p[T]=90;p[Noise]=.36;p[Tn]=120;p[Pitch]=5;p[Ratio]=1.48;p[Cut]=2700;break;
 case RS:p[F]=416;p[T]=3.7;p[Mix]=1.85;p[Ratio]=2.2;p[Attack]=.1;break;
 case CY:case OH:case HH:p[F]=4985;p[T]=i==CY?135:i==OH?230:18;p[Cut]=i==CY?7800:7450;p[Q]=2;p[Attack]=.1;break;
 case CL:p[F]=1300;p[T]=13;p[H3]=.08;p[Attack]=.09;break;
 case CP:p[Tp]=2;p[Cut]=1650;p[Q]=1.1;p[T]=60;p[Click]=.7;p[Noise]=.4;break;
 case LTC:case MTC:case HTC:p[F]=i==LTC?86:i==MTC?166:320;p[T]=70;p[Pitch]=-.35;p[Tp]=45;p[H2]=.09;p[H3]=.035;break;
 case CB:p[F]=464.4;p[Ratio]=696.5/464.4;p[Variant]=8;p[T]=30;p[Cut]=7600;p[Q]=.71;p[Attack]=.1;break;
 case MA:p[Cut]=14000;p[Q]=.9;p[T]=45;p[Attack]=2;break;
 case Lead:case Bass:p[F]=i==Lead?659.2:55;p[Cut]=i==Lead?2680:83;p[Q]=i==Lead?.559:.65;p[Tp]=95;p[Attack]=i==Lead?.7:1.5;p[T]=i==Lead?5:32;break;
 default:break;
 }
 return p;
}
void adjust(Patch& p,Id id,int c,double x){
 x=std::clamp(x,0.,1.);
 auto g=[x](double a,double b){return a*std::pow(b/a,x);};
 int j=std::min(15,int(16*x));
 switch(c){
 case 2:p[Click]=.65*x*x;break;
 case 3:p[F]=g(33,120);break;
 case 4:p[Noise]=.35*x*x;break;
 case 5:p[Cut]=g(250,14000);break;
 case 6:p[Drive]=5*x*x;break;
 case 64:p[T]=g(12,1500);break;
 case 65:p[Pitch]=30*std::pow(x,1.4);p[Tp]=g(6,65);break;
 case 66:case 77:p[Variant]=j;break;
 case 8:case 20:case 22:case 24:
    p[T]=x>=1?1e12:6*std::pow(2200./6,std::min(1.,x*127/126));break;
 case 9:p[F]=g(35,100);break;
 case 10:
    // CLICK pairs differ most in the first 0.25 ms. Keep the body decay independent.
    p[Attack]=g(.39,.082);p[Click]=.115*x*x;break;
 case 11:p[F]=g(75,290);break;
 case 12:p[Ratio]=g(1.02,2.1);break;
 case 13:p[Noise]=1.2*x*x;break;
 case 14:case 15:p[Mix]=x;break;
 case 67:p[Tn]=g(3,500);break;
 case 68:p[T]=g(5,600);break;
 case 69:p[Pitch]=16*x*x;break;
 case 70:p[T]=g(15,1000);break;
 case 71:case 73:p[F]=g(3100,9400);break;
 case 72:p[T]=g(10,1700);break;
 case 74:p[T]=g(3,190);break;
 case 16: // Approximate 7, 9 and 12 o'clock observations.
    p[F]=1110+764*x-100*x*x*x-440*std::max(0.,x-.5)*std::max(0.,x-.5);break;
 case 17:p[T]=g(.6,85);break;
 case 18:p[Cut]=g(600,4300);break;
 case 75:p[T]=g(5,350);break;
 case 76:p[Click]=x*x;break;
 case 19:p[F]=g(215,480);break;
 case 21:p[F]=g(105,250);break;
 case 23:p[F]=g(52,132);break;
 case 78:case 80:case 82:p[Click]=x>=.5;break;
 case 79:case 81:case 83:p[Variant]=x>=.5;p[Ratio]=x>=.5?1.58+.045*(id-LTC):2;p[H2]=x>=.5?.32:.09;p[H3]=x>=.5?.12:.035;break;
 case 84:p[Noise]=.25*x*x;break;
 case 85:p[F]=bells[j][0];p[Ratio]=bells[j][1]/p[F];p[Variant]=j;break;
 case 86:p[T]=g(2,480);break;
 case 87:p[T]=g(6,140);break;
 case 88:p[F]=g(300,850);break;
 }
}
void Voice::prepare(Id i,double rate,uint32_t s){
 *this=Voice{};id=i;sr=rate;dt=1000/sr;seed=s?s:1;
 for(auto& x:metal)x=.5+.49*random();
 smooth=std::exp(-dt/2);coef=std::exp(-dt/.28);relCoef=std::exp(-dt/8);
}
double Voice::random(){
 seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
 return (double(seed)/2147483648.-1)*1.73205080757;
}
double Texture::white(){
 state^=state<<13;state^=state>>17;state^=state<<5;
 return (double(state)/2147483648.-1)*1.73205080757;
}
double Texture::shell(double dt,double attack,double bend){
 // Short fitted components shape the attack only. Fade them once, independently
 // of the decay control. Never restart their phase during automation.
 double u=std::clamp((age-25.)/70.,0.,1.);
 double early=1-u*u*(3-2*u);age+=dt;
 double y=0;
 for(int j=0;j<14;j++){
    auto& s=body[j];
    if(s.env<1e-6)continue;
    auto& m=shells[index][j];
    y+=(transient[j]?early:1.)*s.gain*s.env*(m.re*std::cos(s.phase)+m.im*std::sin(s.phase));
    s.phase+=2*pi*.001*dt*(s.hz+s.glide*s.sweep)*bend;
    if(s.phase>2*pi)s.phase-=2*pi;
    s.env*=s.dec;s.sweep*=s.fall;
 }
 return y*(1-attack);
}
void Texture::finish(double& l,double& r,double time,bool stereo){
 auto& levels=correction[index].level;
 while(stepIndex+1<nt&&time>=anchor[stepIndex+1])stepIndex++;
 int i=stepIndex;
 double g=levels[i];
 if(i+1<nt)g+=(levels[i+1]-g)*(time-anchor[i])/(anchor[i+1]-anchor[i]);
 for(int j=0;j<sections;j++){
   l=post[0][j].run(l);
   if(stereo)r=post[1][j].run(r);
 }
 l*=g;r*=g;
}
void Texture::setup(Id id,const Patch& p,double sr){
 if(!data)return;
 static_assert(nb==15);
 double shift=id==CP?p[Cut]/base[Cut]:(id==CY||id==OH||id==HH)?p[F]/base[F]:1;
 if(index==ref::MA_04)shift*=.952;
 if(index==ref::MA_08||index==ref::ma_A)shift*=1.036;
 if(index==ref::HH_25)shift*=1.022;
 if(index==ref::cp_D)shift*=.941;
 int k=id==SD?Tn:T;
 speed=id==BD1?1:std::clamp(base[k]/std::max(.01,p[k]),.06,32.);
 volume=id==SD?std::min(3.,p[Noise]/std::max(.06,base[Noise])):1;
 side=std::sqrt(std::max(0.,1-p[Width]*p[Width]));
 if(id==SD){
   sustain=0;
   for(int j=0;j<14;j++){
     auto& m=shells[index][j];auto& s=body[j];
     bool upper=m.hz>base[F]*1.43;
     double tune=m.hz<70?1:p[F]/base[F]*(upper?p[Ratio]/base[Ratio]:1.);
     double length=m.decay*(m.hz<70?1:std::clamp(p[T]/base[T],.05,6.));
     sustain=std::max(sustain,length*11500.);
     if(m.hz>70){
        tune*=std::exp2(detail[index].cents/1200.);
        length*=std::clamp(detail[index].stretch,1.012,1.042);
     }
     s.hz=m.hz*tune;
     s.glide=m.drop*tune*std::exp2((p[Pitch]-base[Pitch])/12);
     s.gain=m.hz<70?1:std::clamp(1+(upper?1:-1)*(p[Mix]-base[Mix]),0.,2.);
     s.dec=std::exp(-1/(sr*std::max(.00001,length)));s.fall=std::exp(-1/(sr*std::max(.00001,m.tau)));
   }
   if(!classified){
     classified=true;
     // Estimate modal power after the attack, not at the initial impact.
     // A single sustained pole per neighbourhood prevents slow difference beats.
     double scores[14]{};
     for(int j=0;j<14;j++){
       auto& m=shells[index][j];auto& s=body[j];
       scores[j]=(m.re*m.re+m.im*m.im)*std::pow(s.dec,.24*sr);
       transient[j]=true;
     }
     for(int k=0;k<14;k++){
       int a=int(std::max_element(scores,scores+14)-scores);
       if(!(scores[a]>0))break;
       scores[a]=0;
       auto& mode=body[a];if(mode.hz<65||mode.hz>sr*.45)continue;
       transient[a]=false;
       for(int j=0;j<14;j++)if(std::abs(body[j].hz-mode.hz)<std::max(46.,.19*mode.hz))scores[j]=0;
     }
   }
 }
 for(int i=0;i<nb;i++){
    double f=centres[i]*shift;
    Filter& a=filters[0][i][0];
    a.set(f,resonance[i],sr);
    // Unit variance correction for two cascaded TPT bandpasses.
    double b=a.g*a.k*a.h;
    norm[i]=std::clamp((.49-f/sr)*20.,0.,1.)*std::sqrt(2/(b*(1+b)));
    if(id!=BD1)norm[i]*=trim[index].band[i];
    for(auto& channel:filters)for(auto& s:channel[i]){
       s.g=a.g;s.k=a.k;s.h=a.h;
    }
 }
}
void Texture::add(double& l,double& r,Id id,const Patch& p,double dt){
 if(clock>=limit)return;
 while(segment+1<nt&&clock>=anchor[segment+1])++segment;
 if(segment+1>=nt)return;
 double mix=(clock-anchor[segment])/(anchor[segment+1]-anchor[segment]);
 double gain=volume;
 if(id!=BD1){
    auto& a=trim[index].level;
    gain*=a[segment]+mix*(a[segment+1]-a[segment]);
 }
 if(id==CP)gain*=1+(std::min(2.5,p[Click]/std::max(.05,base[Click]))-1)*std::clamp((42-clock)/12.,0.,1.);
 for(int b=0;b<nb;b++){
    double a=data->gains[segment][b],z=data->gains[segment+1][b];
    double g=(a+(z-a)*mix)*norm[b]*gain;
    double x=white();
    auto run=[&](int ch,double u){auto& s=filters[ch][b];return s[1].run(s[0].run(u,1),1);};
    l+=g*run(0,x);
    if(id==CP)r+=g*run(1,p[Width]*x+side*white());
 }
 clock+=dt*(id==CP&&clock<30?1:speed);
}
#include "TailCurve.inc"
void Voice::coeffs(){
 curve.tune(id,p);
 texture.setup(id,p,sr);
 art.tune(id,p,sr);
 auto e=[this](double t){return std::exp(-dt/std::max(.005,t));};
 double rateScale=art.idx==ref::BASS_A?1.76:art.idx==ref::BASS_Csharp?1.15:
    art.idx==ref::CB_10A?1.13:art.idx==ref::cb_B?1.08:art.idx==ref::CB_10?1.05:1.;
 dec=e(p[T]*rateScale);atk=e(p[Attack]);drop=e(p[Tp]);ndec=e(p[Tn]);
 sweep2=e(3*p[Tp]);damp=e(6);
 filters[0].set(p[Cut],p[Q],sr);
 filters[1].set(id==MA?9500:id==SD?700:id==CB?360:id==CP?p[Cut]:id==CY?7200:5200,id==CP?p[Q]:.72,sr);
 filters[2].set(id==SD?11000:id==CP?1.75*p[Cut]:id==CY?16000:12500,.7,sr);
 filters[3].set(1.75*p[Cut],.7,sr);
 filters[4].set(1700,.9,sr);
}
Stereo Voice::steadySnare(double early,double bend){
 auto& r=snare;
 const double t=time-dt;
 // Body amplitude and phase are independent of the stochastic wire signal.
 const double tone=r.level*amp*sine(r.cycle+r.offset);
 r.cycle=wrap(r.cycle+std::min(.44,p[F]*std::exp2(bend/12.)/sr));
 // Fourth-order high pass keeps even long, loud wires out of the body band.
 const double textureNoise=r.lp.run(r.hp2.run(r.hp1.run(random(),2),2));
 const double wires=.185*p[Noise]*fast*textureNoise;
 double u=std::clamp((t-12.)/20.,0.,1.);
 double mix=u*u*(3-2*u);
 // At extreme snappy settings the sharp excitation alone could pull down
 // the whole mix for 100+ ms. Keep that energy local to the attack.
 const double extra=std::max(0.,p[Noise]-.42);
 const double headroom=1./(1.+.94*extra);
 double mono=(1-mix)*early*headroom+mix*(tone+wires);
 return {mono,mono};
}
void Voice::start(Patch a,double v,const Shape& shape){
 snare={};
 if(id==SD){
    snare.hp1.set(1850,.5411961,sr);snare.hp2.set(1850,1.306563,sr);
    snare.lp.set(11300,.70710678,sr);
    // Calibrate once from the deterministic shell coefficients. The noisy
    // attack must never set the sustain gain or phase of the next strike.
    double best=0.;
    if(texture.data)for(auto& m:shells[texture.index]){
       if(m.hz<.77*texture.base[F]||m.hz>1.3*texture.base[F])continue;
       const double mag=std::hypot(m.re,m.im)*std::exp(-.05/std::max(.001,m.decay));
       if(mag<=best)continue;
       best=mag;
       snare.offset=std::atan2(m.re,m.im)/(2*pi)+.032*(m.hz-texture.base[F])+m.drop*m.tau*(1.-std::exp(-.032/std::max(.001,m.tau)));
    }
    snare.level=std::clamp(.13+.46*best,.145,.38)*(1.18-.36*a[Mix]);
 }
 colour.init(shape,sr,a[F],id==CP);
 blend=a[Mix];
 if(!active)dc=0;
 old=active?previous:Stereo{};fade=active?1:0;
 p=goal=a;vel=v;active=gate=true;choked=moving=false;
 pos=tick=0;time=burst=tail=0;release=amp=attack=fast=slow=sweep=1;
 if(id!=Lead&&id!=Bass)phase=phi=aux=aux2=0;
 if(id==BD2||id==CL)phase=.25;
 coeffs();
}
void Voice::update(Patch a){
 goal=a;goal[Variant]=p[Variant];moving=true;
}
Stereo Voice::next(double sharedHat){
 if(!active)return {};
 if(moving&&((tick++&7)==0)){
    moving=false;
    for(int k=0;k<N;k++){
        double delta=goal[k]-p[k];
        if(std::abs(delta)>1.e-6){
           const double ms=k==F?.6:k==T||k==Tn?3.:2.;
           double rate=1-std::exp(-8*dt/ms);
           if((k==T||k==Tn||k==Tp)&&goal[k]>0&&p[k]>0)
              p[k]=1/((1-rate)/p[k]+rate/goal[k]);
           else if((k==Cut||k==F)&&goal[k]>0&&p[k]>0)
              p[k]*=std::pow(goal[k]/p[k],rate);
           else p[k]+=delta*rate;
           moving=true;
        }
        else p[k]=goal[k];
    }
    if(colour.data.weight>0)colour.tune(p[F],sr);
    coeffs();
 }
 double u=std::clamp((time-80)/950.,0.,1.);
 double bend=p[Bend]*u*u*(3-2*u);
 double f=p[F],y=0,right=0;
 double env=amp*(1-attack);
 // Ratio of the short component to the slower resonant tail.
 const double shape=p[Contour];
 double a2=amp*amp,a6=a2*a2*a2;
 if(id!=SD&&id!=MA&&id!=CP)
    env*= (1+shape*a6)/(1+std::max(0.,shape)*.45);
 if(id<=SD||(id>=LTC&&id<=HTC)){
   f*=std::exp2((p[Pitch]*(id==BD1?.7*sweep+.3*slow:sweep)+bend)/12);
 }
 if(art.idx==ref::BD2_A)f*=.991+.021*std::clamp(time/440.,0.,1.);
 if(art.idx==ref::rs_A)f*=.966;
 if(art.idx==ref::ht_B)f*=1+.033*std::clamp((time-60.)/160.,0.,1.);
 double d=std::min(.42,f/sr);
 double x=sine(phase);
 const int j=std::clamp(int(p[Variant]),0,15);
 switch(id){
 case BD1:{
    double body=x+p[H2]*sine(2*phase)+p[H3]*sine(3*phase);
    double click=0;
    if(time<65&&p[Click]>0){
       constexpr double fs[]={180,420,950,2100},ts[]={.6,1.4,3.5,8};
       double a=time*.001*fs[j/4],t=time/ts[j%4];
       click=p[Click]*(sine(a)*std::exp(-t)+.4*sine(1.89*a)*std::exp(-t/.65)+.18*sine(3.17*a)*std::exp(-t/.4));
    }
    y=body*env+click;
    if(p[Noise]>0)y+=filters[0].run(random())*fast*p[Noise];
    if(p[Drive]>0){
       double sum=0;
       for(int k=1;k<=quality;k++){
          double a=lastHit+(y-lastHit)*k/quality,b=a*p[Drive];
          sum+=a/std::sqrt(1+b*b);
       }
       lastHit=y;y=sum/quality;
    }else lastHit=y;
    break;
 }
 case BD2:{
    double a=0;
    if(time<15)a=std::exp(-time/.6)-std::exp(-time/.08);
    y=env*(x+p[H2]*sine(2*phase)+p[H3]*sine(3*phase))+p[Click]*filters[4].run(a,1);break;
 }
 case SD:{
    if(time>=32)break;
    if(texture.data){y=texture.shell(dt,attack,std::exp2(bend/12));break;}
    double n=filters[1].run(random(),2);
    y=env*((1-p[Mix])*x+p[Mix]*sine(phi)*(1.-std::clamp((46.-std::abs(f*(p[Ratio]-1)))/15.,0.,1.)*std::clamp((time-25.)/70.,0.,1.)))+texture.dry*fast*p[Noise]*(.7*filters[0].run(n,1)+.3*filters[2].run(n));break;
 }
 case RS:aux=wrap(aux+1.65*d);aux2=wrap(aux2+4.2*d);y=.5*env*(x+p[Mix]*sine(phi+.25)*std::exp(-time/15)+.59*sine(aux)*std::exp(-time/5)+.22*sine(aux2));break;
 case CY:case OH:case HH:{
    double src=id==CY?metalSource(metal,d):sharedHat;
    double a=filters[1].run(src,2);
    double b=filters[0].run(id==CY?src:a,1),c=filters[2].run(a);
    y=env*((1-p[Mix])*b*(id==CY?std::sqrt(amp):1)+p[Mix]*c);
    if(colour.data.weight>0){
       double w=colour.data.weight*std::clamp(1.-std::abs(p[Mix]-blend),0.,1.);
       // Keep the fitted attack. Articulation carries the sustained resonances.
       double xfade=std::clamp((time-20.)/65.,0.,1.);
       if(xfade<1)y+=w*env*colour.partials(p[F],sr)*(1-xfade*xfade*(3-2*xfade));
    }
    break;
 }
 case CL:y=env*(x+p[H3]*amp*sine(3*phase));break;
 case LTC:case MTC:case HTC:{
    double n=filters[0].run(random(),1);
    aux=wrap(aux+2.16*d);
    y=env*(x+p[H2]*amp*sine(phi)+p[H3]*amp*amp*amp*sine(j?aux:3*phase))+fast*p[Noise]*p[Click]*n;break;
 }
 case CP:{
    // Drive both the original bandpass path and the spatial layer from one event train.
    int count=art.count?art.count:4;
    if(pos<count&&time>=(art.count?art.hits[pos]:pos*14.)){
       burst=art.count?art.force[pos]:std::pow(.88,pos);
       if(++pos==count)tail=1;
    }
    double a=random(),b=random(),c=random();
    double l=p[Click]*burst*a+p[Noise]*tail*b;
    double rr=p[Width]*l+std::sqrt(std::max(0.,1-p[Width]*p[Width]))*(p[Click]*burst*random()+p[Noise]*tail*c);
    y=filters[2].run(filters[0].run(l,1));
    right=filters[3].run(filters[1].run(rr,1));
    burst*=drop;tail*=dec;break;
 }
 case CB:{
    double a=.8*pulse(phase,d)+pulse(phi,d*p[Ratio]);
    double edge=a-lastHit;lastHit=a;
    y=(1-attack)*(.55*slow+.45*amp)*(filters[0].run(edge)+.07*p[Mix]*a);break;
 }
 case MA:{
    if(shape>0){
       const double rise=p[T]*shape;
       env=time<rise?time/rise:std::exp(-(time-rise)/p[T]);
    }
    y=env*filters[0].run(filters[1].run(random(),2),1);break;
 }
 case Lead:case Bass:
    {
    const double square=pulse(phase,d,.5+p[H3]);
    const double saw=2*phase-1-blep(phase,d);
    const double osc=square+(saw-square)*p[H2];
    const double contour=p[Pitch]*std::exp(-time/(150.*std::exp2(p[Click])));
    if(art.idx==ref::bs_A){
       // Sweep harmonics with a continuous cutoff, compensating fundamental gain.
       double u=std::clamp((time-186.)/675.,0.,1.);
       double cut=p[Cut]*std::exp2(3.26*u+contour);
       filters[0].set(cut,p[Q],sr);
       auto denom=[&](double hz){
          double w=f/hz;
          return (1-w*w)*(1-w*w)+w*w/(p[Q]*p[Q]);
       };
       y=filters[0].run(osc)*std::sqrt(denom(cut)/denom(p[Cut]))*(1-attack)*(.75+.25*sweep);
    }else {
       if(p[Pitch]!=0)filters[0].set(p[Cut]*std::exp2(contour),p[Q],sr);
       y=filters[0].run(osc)*(1-attack)*(id==Bass?.75+.25*sweep:1);
    }
    }
    if(id==Bass)y*=(1+shape*sweep)/(1+std::max(0.,shape)*.45);
    break;
 default:break;
 }
 phase=wrap(phase+d);phi=wrap(phi+d*p[Ratio]);time+=dt;
 amp*=dec;fast*=ndec;attack*=atk;sweep*=drop;slow*=id==CB?damp:sweep2;
 if(!gate){
   release*=id>=Lead?dec:relCoef;
   if(art.idx==ref::BASS_A&&release<.001)release*=dec;
 }
 if(choked)release*=std::exp(-dt/1.4);
 const double sampleGain=release*vel;
 if(id!=SD||time-dt<32.){
 if(texture.data&&id!=SD){y*=texture.dry;right*=texture.dry;}
 if(id!=SD||!texture.data)colour.apply(y,right,time-dt,dt,id==CP);
 if(texture.data)texture.add(y,right,id,p,dt);
 if(texture.data&&texture.sections)texture.finish(y,right,time-dt,id==CP);
 if(texture.data&&(id==SD||id==CP)){
    const auto& fit=tailFit[texture.index];
    if(fit.ms>0){
       const double k=std::clamp(((time-dt)/fit.ms-.52)/.48,0.,1.);
       const double g=1+fit.amount*k*k*(3-2*k);
       y*=g;right*=g;
    }
 }
 if(id!=CP)right=y;
 art.mix(y,right,id,p,time-dt,id==CB?phi:phase,sr);
 output.next(y,right,id,time-dt,p[F],phase,p[T],p[Noise],p[Ratio]);

 if(id==SD&&texture.data){
    dc+=.0062831853*dt*(y-dc);
    y-=dc;right=y;
 }
 curve.apply(y,right,id,dt,gate);
 }
 if(id==SD){
   auto tailSample=steadySnare(y,bend);
   y=tailSample.l;right=tailSample.r;
 }
 previous={y*sampleGain+old.l*fade,right*sampleGain+old.r*fade};
 fade*=coef;
 if(id==SD){
   if(release<1e-6||(time>70&&amp<1e-6&&fast<1e-6))active=false;
 }else if(release<1e-6||(id<Lead&&curve.index>=0&&curve.clock>=curve.stop&&curve.weight>=.9999)
   ||(id<Lead&&(curve.norm==0||curve.weight==0||curve.clock>=curve.stop)&&time>=texture.sustain&&texture.clock>=texture.limit&&time>90&&(id!=CP||time>art.hits[std::max(0,art.count-1)]+100)&&amp<1e-6&&fast<1e-6&&tail<1e-6&&burst<1e-6&&std::abs(colour.low)<1.e-7))active=false;
 return previous;
}

void Engine::prepare(double rate,uint32_t seed){
 // Reset in place without a second large temporary on the host stack.
 this->~Engine();
 ::new(static_cast<void*>(this)) Engine{};
 sr=std::clamp(rate,32000.,384000.);lag=std::exp(-1000/(5*sr));
 for(int i=0;i<Count;i++){
    voices[i].prepare(Id(i),sr,seed+i*719);
    patch[i]=initial(Id(i));gain[i]=level[i]=1;
 }
 for(int n:recommended)program(n);
 hatPhase=voices[OH].metal;hatHz=patch[OH][F];
}
void Engine::program(int index){
 if(index<0||index>=int(sizeof(bank)/sizeof(*bank)))return;
 const auto& program=bank[index];auto i=program.voice;
 patch[i]=program.data;
 shapesByVoice[i]=shapes[index];
 profileIndex[i]=index+1;
 if(i==SD&&profiles[index].dry>0)patch[i][Noise]=std::max(.06,patch[i][Noise]);
 if(i==OH||i==HH){
    patch[OH][F]=patch[HH][F]=patch[i][F];
    if(!voices[OH].active&&!voices[HH].active)hatHz=patch[i][F];
 }
 if(i>=LTC&&i<=HTC){
    if(patch[i][Click])tomNoise=patch[i][Noise];
    for(int j=LTC;j<=HTC;j++)patch[j][Noise]=tomNoise;
 }
}
void Engine::cc(int c,int value){
 control(c,std::clamp(value,0,127)/127.);
}
void Engine::control(int c,double x){
 if(c<1||c>88||!std::isfinite(x))return;
 x=std::clamp(x,0.,1.);
 if(c==84)tomNoise=.25*x*x;
 auto set=[&](Id i){
    adjust(patch[i],i,c,x);
    if(voices[i].active&&c!=10&&c!=66&&c!=77&&c!=85&&!(c>=78&&c<=83)){
       auto current=voices[i].goal;
       adjust(current,i,c,x);
       voices[i].update(current);
    }
 };
 if(c==73){set(OH);set(HH);}
 else if(c==84){set(LTC);set(MTC);set(HTC);}
 else if((c>=2&&c<=6)||(c>=64&&c<=66))set(BD1);
 else if(c>=8&&c<=10)set(BD2);
 else if((c>=11&&c<=14)||(c>=67&&c<=69))set(SD);
 else if(c==15||c==70||c==71)set(CY);
 else if(c==72)set(OH);else if(c==74)set(HH);
 else if(c==16||c==17)set(CL);
 else if(c==18||(c>=75&&c<=77))set(CP);
 else if(c>=19&&c<=24)set(Id(HTC-(c-19)/2));
 else if(c>=78&&c<=83)set(Id(HTC-(c-78)/2));
 else if(c==85||c==86)set(CB);else if(c==87)set(MA);else if(c==88)set(RS);
}
void Engine::trigger(Id i,double v){
 if(i<0||i>=Count||!std::isfinite(v)||v<=0)return;
 if(i==HH)voices[OH].choked=true;
 if(i==OH&&voices[HH].active&&voices[HH].time<=voices[HH].dt*.5)return;
 auto& voice=voices[i];
 auto& t=voice.texture;
 auto state=t.state;
 t=Texture{};
 int n=profileIndex[i]-1;
 if(n>=0&&choice[n]&&profiles[n].dry>0&&(!(i==CP||i==BD1)||bank[n].data[Variant]==patch[i][Variant])){
    t.index=n;t.base=bank[n].data;t.data=&profiles[n];t.dry=t.data->dry;
    if(choice[n]==2){
       for(int j=0;j<17;j++){
         double db=correction[n].db[j];
         if(std::abs(db)<.05)continue;
         t.post[0][t.sections].init(centerHz[j],db,sr);
         t.post[1][t.sections]=t.post[0][t.sections];
         ++t.sections;
       }
    }
    t.state=(state^voice.seed^0x915eaf13u)|1u;
    for(int k=nt-2;k>=0&&!t.limit;k--)for(double a:t.data->gains[k])if(a>0)t.limit=anchor[k+1];
 }
 voice.output.init(n,sr,voice.seed^voice.output.seed^0x9815ebf1u);
 voice.art.start(n,i,patch[i],sr,voice.output.seed^0x971c765u^(++voice.stroke*0x9e3779b9u));
 voice.curve.start(n,i,sr,voice.art.seed^0x51979bb1u);
 // The 0.6 clap correction described the old dense cluster.
 if(i==CP){voice.curve.index=-1;voice.curve.norm=0;}
 voice.start(patch[i],std::sqrt(std::min(1.,v)),shapesByVoice[i]);
}
void Engine::synth(Id i,int n,double v,bool tie){
 if(i!=Lead&&i!=Bass)return;
 if(v<=0){if(held[i-Lead]==n){voices[i].gate=false;held[i-Lead]=-1;}return;}
 held[i-Lead]=n;
 patch[i][F]=reference*std::exp2((std::clamp(n,0,127)-69)/12.);
 if(tie&&voices[i].active&&voices[i].gate)voices[i].update(patch[i]);
 else trigger(i,i==Lead?1:v);
}
void Engine::note(int ch,int n,int v){
 if(ch==3&&n>=36&&n<=49)trigger(Id(n-36),v/127.);
 if((ch==1||ch==2)&&n>=36&&n<=72){
   auto& keys=stack[ch-1];auto& len=depth[ch-1];Id i=ch==1?Lead:Bass;
   for(int k=0;k<len;k++)if(keys[k]==n){
     for(int j=k+1;j<len;j++)keys[j-1]=keys[j];
     --len;break;
   }
   if(v>0){keys[len++]=n;synth(i,n,v/127.);}
   else if(held[ch-1]==n){
     if(len)synth(i,keys[len-1],1,true);else synth(i,n,0);
   }
 }
}
void Engine::tune(double a4){
 if(!std::isfinite(a4))return;
 reference=std::clamp(a4,400.,480.);
 for(Id id:{Lead,Bass})if(held[id-Lead]>=0)synth(id,held[id-Lead],1,true);
}
void Engine::stop(){for(auto& v:voices)v.gate=false;held.fill(-1);depth.fill(0);}
Frame Engine::next(){
 Frame out{};
 hatHz+=(patch[OH][F]-hatHz)*(1-lag);
 double source=0;
 if(voices[HH].active||voices[OH].active)source=metalSource(hatPhase,hatHz/sr);
 else for(int j=0;j<6;j++)hatPhase[j]=wrap(hatPhase[j]+hatHz/sr/(8+j));
 for(int b=0;b<6;b++)direct[b]+=(((disconnected>>b)&1)-direct[b])*(1-lag);
 for(int i=0;i<Count;i++){
    gain[i]+=(level[i]-gain[i])*(1-lag);
    if(!voices[i].active)continue;
    auto s=voices[i].next(source);
    double l=s.l*gain[i],r=s.r*gain[i];
    constexpr int bus[]={0,0,1,1,2,2,2,5,3,4,4,4,5,-1,-1,-1};
    int b=bus[i];
    if(i>=LTC&&i<=HTC){
       l*=i==LTC?.83147:i==HTC?.55557:.707107;
       r*=i==LTC?.55557:i==HTC?.83147:.707107;
    }
    if(b>=0){
       auto& pair=out.pairs[b];
       if(b==3||b==4){pair.l+=l;pair.r+=r;}
       else if(i==BD2||i==RS||i==CY||i==CB)pair.r+=r;else pair.l+=l;
       l*=1-direct[b];r*=1-direct[b];
    }
    double pan=b==3||b==4?1:.707107;
    out.main.l+=l*pan;out.main.r+=r*pan;
 }
 masterCurrent+=(master-masterCurrent)*(1-lag);
 out.main.l*=masterCurrent;out.main.r*=masterCurrent;
 return out;
}
}
