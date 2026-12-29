// Included inside namespace tanz. The calibrations contain parameters only.
double Articulation::white(){
 seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
 return (double(seed)/2147483648.-1)*1.73205080757;
}
void Articulation::start(int n,Id id,const Patch& p,double sr,unsigned state){
 *this=Articulation{};idx=n;
 if(n<0)return;
 seed=state|1u;
 follow=1-std::exp(-1000/(sr*3.2));
 one=1-std::exp(-2*pi*1100/sr);
 lag=1-std::exp(-2*pi*290/sr);
 if(id==CP){
    // Individual palms, not a single long envelope. Keep spacing even on retrigger.
    int variant=std::clamp(int(p[Variant]),0,15);
    const auto& map=detail[n];
    bool same=int(bank[n].data[Variant])==variant;
    count=same?std::clamp(map.count,3,15):3+(variant%4);
    if(n==ref::cp_E&&same)count=13;
    double gap=11.8+(variant/4)*1.5;
    for(int j=0;j<count;j++){
       double interval=gap;
       if(same&&j>0&&j<map.count)
          interval=std::clamp(1.34*(map.a[j]-map.a[j-1]),11.5,18.2);
       if(!same)interval+=((variant>>(j%4))&1)?1.9:-.7;
       hits[j]=j==0?.08:hits[j-1]+std::clamp(interval+1.28*white(),10.,21.);
       force[j]=j==0?1.:std::clamp((same&&j<map.count?.52+.45*map.b[j]:.85)-.038*j+.054*white(),.23,.98);
    }
    dec=std::exp(-1000/(sr*2.05));fast=std::exp(-1000/(sr*.12));
    slow=std::exp(-1000/(sr*10.));
 }
 if(id==CY||id==HH||id==OH){
    // Suppress only close secondary peaks in the late resonance bank.
    for(int j=0;j<detail[n].count;j++)
       for(int k=0;k<j;k++)if(!shortMode[k]&&std::abs(detail[n].a[j]-detail[n].a[k])*p[F]/bank[n].data[F]<62.)shortMode[j]=true;
    metalFall=std::exp(-1000/(sr*(id==HH?6.:id==OH?22.:18.)));
    for(auto& m:modes){double a=white()*pi;m.x=std::cos(a);m.y=std::sin(a);}
 }
 tune(id,p,sr);
}
void Articulation::tune(Id id,const Patch& p,double sr){
 if(idx<0)return;
 auto& d=detail[idx];auto& base=bank[idx].data;
 if(id==CP){
    double center=(idx==ref::cp_D?.84:1.)*p[Cut];
    left.set(center,1.7,sr);right.set(center,1.7,sr);
    ring.set(idx==ref::cp_A?4300:idx==ref::cp_D?470:1.1*center,6,sr);
 }else if(id==CY||id==HH||id==OH){
    for(int j=0;j<d.count;j++){
       double f=d.a[j]*p[F]/base[F];
       double a=2*pi*std::min(.47,f/sr);
       auto& m=modes[j];m.c=std::cos(a);m.s=std::sin(a);
    }
 }else if(id==CB)ring.set(p[F]*p[Ratio],3.4,sr);
}
void Articulation::mix(double& l,double& r,Id id,const Patch& p,double t,double phase,double sr){
 if(idx<0)return;
 using namespace ref;
 auto& d=detail[idx];auto& base=bank[idx].data;
 auto ramp=[](double u){u=std::clamp(u,0.,1.);return u*u*(3-2*u);};
 double pk=tuning[idx].peak;
 lp+=one*(l-lp);
 double high=l-lp;
 if(id==CP){
   bool fitted=count>0;
   // A separate fast attack and exponential fall per retrigger. The diffuse
   // branch remains active between events, independently of the new impulses.
   if(fitted&&cursor<count&&t>=hits[cursor]){
      double a=force[cursor++];
      excite=a;wake=a;body+=a;
   }
   double gate=std::max(0.,excite-wake);
   excite*=dec;wake*=fast;body*=slow;
   if(t>std::max(260.,hits[std::max(0,count-1)]+100.)){excite=wake=body=0;}
   double roll=fitted?1-ramp((t-hits[count-1]-1.5)/9.):0;
   double late=idx==cp_E&&t>32?1.:0.;
   crack=gate;
   double strength=.51+.49*std::clamp(p[Click]/std::max(.1,base[Click]),0.,1.6);
   double g=(1-roll)+roll*(.075+.52*gate*strength);
   double x=white(),z=white();
   double width=std::clamp(p[Width]-(idx==CP_01?.08:0.),0.,1.);
   double xL=left.run(x,1),xR=right.run(width*x+std::sqrt(1-width*width)*z,1);
   double pulse=pk*gate*strength*(late>0?.85:1.14);
   double tone=ring.run(.5*(xL+xR),1);
   double extra=(.15+.85*gate)*(idx==cp_A?body*pk*(.33*tone+.042*sine(4.259*t)+.026*sine(4.929*t)):idx==cp_D?.28*pk*body*tone:0);
   if(idx==cp_D){extra+=.05*pk*std::exp(-t/25)*sine(.245*t);g*=1+.12*ramp(t/16);}
   double makeup=1+.1*(1-ramp((t-18)/20));
   if(idx==cp_D)makeup=.94+.32*ramp((t-16)/21);
   if(idx==cp_B)makeup=.84+.4*ramp((t-3)/28)-.13*ramp((t-90)/52);
   if(idx==cp_C)makeup=.91+.43*ramp((t-5)/22);
   if(idx==cp_A)makeup=.85+.35*ramp(t/25);
   if(idx==cp_E)makeup=1+.48*ramp(t/25);
   double L=(l*g+pulse*xL+extra)*makeup,R=(r*g+pulse*xR+extra)*makeup;
   double side=(L-R)*(idx==CP_01?.066:.012);
   l=L+side;r=R-side;
   return;
 }
 if(id==CY||id==HH||id==OH){
   power+=follow*(l*l-power);
   double late=ramp((t-24.)/70.);double z=0;
   for(int j=0;j<d.count;j++){
      auto& m=modes[j];double a=m.x;
      m.x=a*m.c-m.y*m.s;m.y=m.y*m.c+a*m.s;
      double f=d.a[j]*p[F]/base[F];
      double focus=j==0?1.48:j<4?1.18:j<8?.75:.44;
      z+=m.y*d.b[j]*focus*(shortMode[j]?1.-late:1.)*std::clamp((.48-f/sr)*22.,0.,1.);
   }
   // Separate resonant decay from the noisy strike. Normalise concentrated modes.
   metalEnergy=std::max(power,metalEnergy*metalFall);
   double rise=ramp(t/(id==HH?3.0:6.5));
   double mix=(id==CY?.84:id==OH?.82:.79)*(.57+.43*rise);
   l=l*std::sqrt(1-mix*mix)+mix*std::sqrt((.68-.5*late)*power+(.32+.5*late)*metalEnergy)*z*.87;
   if(idx==cy_A)l*=.76+.24*ramp(t/14)+.21*ramp((t-850)/750);
   if(idx==oh_A)l*=1+.36*ramp((t-1100)/1200);
   if(idx==OH_17)l*=1-.22*ramp((t-380)/370);
 }else if(idx==bs_A){
   l*=.80+.37*ramp((t-220)/245)-.35*ramp((t-650)/270);
 }else if(idx==BD1_01_A){
   l+=high*(.12+.18*std::exp(-t/6));
 }else if(idx==CB_10||idx==CB_10A||idx==cb_B){
   double low=ring.run(l,1);
   double m=ramp(t/18);
   l+=m*(.83*low-.20*l);
   l+=pk*(idx==CB_10?.037:.027)*m*std::exp(-t/(p[T]*.97))*sine(phase);
   double end=idx==CB_10?27:idx==cb_B?43:54;
   double u=t*base[T]/p[T]/end;
   l*=1+(idx==CB_10A?.08:-.08)*ramp((u-.72)/.28)-.68*ramp((u-1.1)/1.1);
 }else if(idx==CL_13||idx==CL_21||idx==cl_C){
   l+=high*(idx==cl_C?.26:.068);
   if(idx==cl_C)l+=pk*std::exp(-t/11)*(.045*sine(3*phase)+.014*sine(5*phase))*(1-std::exp(-t/.17));
 }else if(idx==RS_04||idx==RS_07||idx==rs_A){
   if(idx==rs_A)l+=.10*lp;
   else l+=high*ramp(t/4)*(idx==RS_07?.36:.19);
   if(idx==RS_07)l+=pk*.014*ramp(t/2)*std::exp(-t/9)*sine(1.45*t);
 }else if(idx==ht_B){
   l+=pk*.042*ramp(t/20)*std::exp(-t/(p[T]*3.65))*sine(phase);
   l*=1-.21*ramp((t-60)/40)*(1-ramp((t-160)/110));
 }else if(idx==TOMS_C3_A){
   l*=1-.083*ramp((t-32)/180);
 }else if(idx==TOMS_A1_A||idx==lt_A){
   double edge=std::exp(-t/.46);
   l+=pk*edge*(.032*white()+.069*sine(t*2.9));
   if(idx==lt_A)l+=pk*ramp(t/2)*std::exp(-t/135)*(.034*sine(phase*3)+.014*sine(phase*6));
 }else if(idx==mt_A||idx==TOMS_A2_NOISE||idx==TOMS_D2_A){
   level+=lag*(l-level);
   double w=ramp((t-3)/20);
   l+=w*(.36*(level-l)-.47*high);
 }
 r=l;
}
