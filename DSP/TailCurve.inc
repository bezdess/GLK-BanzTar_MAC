static_assert(std::size(decayMap)==std::size(bank));
static_assert(std::size(damping)==std::size(bank));
static_assert(std::size(tweaks)==std::size(bank));
double TailCurve::noise(){
 state^=state<<13;state^=state>>17;state^=state<<5;
 return (double(state)/2147483648.-1)*1.73205080757;
}
void TailCurve::start(int n,Id id,double sr,unsigned seed){
 *this=TailCurve{};
 if(n<0||id==Lead)return;
 index=n;state=seed|1u;
 const auto& m=decayMap[n];
 const auto& d=damping[n];
 for(int j=0;j<d.n;j++){
   eqL[j].init(d.eq[j][0],d.eq[j][1],sr);
   eqR[j]=eqL[j];
 }
 if(n==ref::bs_A||n==ref::bs_B){
    for(int j=0;j<2;j++){
       eqL[j].init(bank[n].data[F]*(3+2*j),-7.-j,sr);
       eqR[j]=eqL[j];
    }
 }
 int end=nRel-1;
 while(end>1&&m.gain[end-1]==0)--end;
 stop=releaseKnots[end];
 if(m.center>0){
    l.set(m.center,id==CP?1.5:2.1,sr);r=l;
    norm=std::sqrt(1/(l.g*l.k*l.h));
 }
}
void TailCurve::tune(Id id,const Patch& p){
 if(index<0)return;
 const auto& base=bank[index].data;
 double ratio=p[T]/base[T];
 if(id==SD)ratio=std::max(p[T],p[Tn])/std::max(base[T],base[Tn]);
 step=1/std::max(.02,ratio);
 // Never impose a preset cutoff on infinite decay or substantially different settings.
 weight=std::clamp(1.5-std::abs(std::log2(std::max(1.e-6,ratio))),0.,1.);
 if((id==CP||id==CB||id==BD1)&&p[Variant]!=base[Variant])weight=0;
}
void TailCurve::apply(double& y,double& right,Id id,double dt,bool gate){
 if(index<0)return;
 const auto& m=decayMap[index];
 const auto& base=bank[index].data;
 if(id==Bass&&!gate&&!released){
   released=true;clock=base[Tn];segment=0;
 }
 while(segment<nRel-2&&clock>=releaseKnots[segment+1])++segment;
 int i=segment;
 double u=std::clamp((clock-releaseKnots[i])/(releaseKnots[i+1]-releaseKnots[i]),0.,1.);
 double g=m.gain[i]+u*(m.gain[i+1]-m.gain[i]);
 if(id==Bass){
   auto& curve=bassCurves[tweaks[index].bass-1];
   double x=released?75+(clock-base[Tn])*.2:75*clock/base[Tn];
   x=std::clamp(x,0.,175.);
   int j=std::min(174,int(x));
   g=curve[j]+(x-j)*(curve[j+1]-curve[j]);
   if(index==ref::bs_A||index==ref::bs_B){
      double a=eqL[1].run(eqL[0].run(y));
      double b=eqR[1].run(eqR[0].run(right));
      double k=std::clamp((clock-base[Tn])/38.,0.,1.);
      k=k*k*(3-2*k);
      y+=k*(a-y);right+=k*(b-right);
   }
   if(!released)blend=g;
   else{
      double a=std::min(1.,(clock-base[Tn])/6.);
      g=blend+(g-blend)*a;
   }
 }
 const auto& adj=tweaks[index].v;
 if(adj[0]>0)g*=adj[i]+u*(adj[i+1]-adj[i]);
 const auto& d=damping[index];
 if(d.n>0){
    double t=std::min(1.,clock/d.rise);
    double w=t*t*(3-2*t)*weight;
    double a=y,b=right;
    for(int j=0;j<d.n;j++){
      a=eqL[j].run(a);b=eqR[j].run(b);
    }
    y+=w*(a-y);
    right+=w*(b-right);
 }
 if(norm>0){
    double h=weight*norm*(m.extra[i]+u*(m.extra[i+1]-m.extra[i]));
    if(h>0){
       double a=noise(),b=l.run(a,1);
       y+=h*b;
       if(id==CP){
         double c=base[Width];right+=h*r.run(c*a+std::sqrt(1-c*c)*noise(),1);
       }else right+=h*b;
    }
 }
 double gain=1+weight*(g-1);
 y*=gain;right*=gain;
 if(id==Bass&&gate)clock=std::min(base[Tn],clock+dt);
 else clock+=dt*(id==CP&&clock<30?1.:step);
}
