#pragma once
#include "StageData.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace tanz {
// Only the nonlinear residual passes through the antialias filter.
// Unity path has twelve samples of internal delay on processed hits.
struct SoftStage {
 double history[13]{},pending[13]{};
 double step(double x,double drive){
    for(int j=12;j>0;j--)history[j]=history[j-1];
    history[0]=x;
    for(int k=0;k<4;k++){
       double a=0;
       for(int j=0;j<13;j++)a+=interp[k][j]*history[j];
       double u=a*drive;
       double d=.25*a*(1/std::sqrt(1+u*u)-1);
       for(int j=0;j<13;j++)pending[j]+=d*interp[k][12-j];
    }
    double y=history[12]+pending[0];
    for(int j=0;j<12;j++)pending[j]=pending[j+1];
    pending[12]=0;
    return y;
 }
};
struct Output {
 const Tune* t=nullptr;
 unsigned seed=33;
 SoftStage L{},R{};
 double last=0,lp=0,lopL=0,lopR=0,edge=1,body=1,air=1,burst=1,ring=1,slow=1;
 double e=0,b=0,a=0,h=0,r=0,s=0,k=0,tilt=0,side=1;
 void init(int index,double rate,unsigned state){
    *this=Output{};
    if(index<0||tuning[index].peak<=0)return;
    t=&tuning[index];seed=state|1u;
    auto coef=[rate](double ms){return std::exp(-1000/(rate*ms));};
    e=coef(.55);b=coef(5.2);a=coef(15);h=coef(.12);
    r=coef(9);s=coef(34);k=1-std::exp(-6.283185307*2600/rate);
    tilt=std::pow(10.,t->pan/40);side=t->side;
 }
 double white(){
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    return (double(seed)/2147483648.-1)*1.73205080757;
 }
 void next(double&,double&,int,double,double,double,double,double,double);
};
}
