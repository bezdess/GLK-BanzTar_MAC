#pragma once
#include <array>
#include "Colour.h"
#include "Output.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tanz {
enum Id { BD1,BD2,SD,RS,CY,OH,HH,CL,CP,LTC,MTC,HTC,CB,MA,Lead,Bass,Count };
enum Param { F,T,Attack,Pitch,Tp,H2,H3,Click,Noise,Cut,Q,Tn,Mix,Ratio,Variant,Drive,Bend,Width,Contour,N };
using Patch=std::array<double,N>;
Patch initial(Id);
void adjust(Patch&,Id,int cc,double normalized);
struct Stereo {double l=0,r=0;};
struct Filter {
    double a=0,b=0,g=0,k=0,h=0;
    void set(double f,double q,double sr);
    double run(double x,int mode=0);
};
struct Profile;
struct Texture {
 const Profile* data=nullptr;
 int index=-1;
 struct State{double phase=0,env=1,sweep=1,dec=1,fall=1,hz=0,glide=0,gain=1;};
 State body[14]{};
 bool transient[14]{},classified=false;
 double age=0;
 double shell(double,double,double);
 double sustain=0;
 Bell post[2][17]{};
 int sections=0,stepIndex=0;
 void finish(double&,double&,double,bool);
 Patch base{};
 Filter filters[2][15][2]{};
 double norm[15]{},clock=0,speed=1,dry=1,volume=1,side=0,limit=0;
 int segment=0;
 uint32_t state=1;
 double white();
 void setup(Id,const Patch&,double);
 void add(double&,double&,Id,const Patch&,double);
};
struct Articulation {
 double hits[15]{}, force[15]{}, crack=0, metalEnergy=0,metalFall=0;
 int count=0;
 int idx=-1,cursor=0;
 struct Osc {double x=1,y=0,c=1,s=0;};
 Osc modes[15]{};bool shortMode[15]{};
 Filter left{},right{},ring{};
 double power=0,follow=0,excite=0,wake=0,dec=0,fast=0,body=0,slow=0,lp=0,one=0,level=0,hold=0,lag=0;
 uint32_t seed=1;
 double white();
 void start(int,Id,const Patch&,double,unsigned);
 void tune(Id,const Patch&,double);
 void mix(double&,double&,Id,const Patch&,double,double,double);
};
struct TailCurve {
    int index=-1,segment=0;
    double clock=0,step=1,weight=1,norm=0,stop=0,blend=0;
    Bell eqL[5]{},eqR[5]{};
    Filter l{},r{};
    uint32_t state=7;
    bool released=false;
    void start(int,Id,double,unsigned);
    void tune(Id,const Patch&);
    void apply(double&,double&,Id,double,bool);
    double noise();
};
struct Voice {
    TailCurve curve{};
    Articulation art{};
    Texture texture{};
    Output output{};
    // Dedicated SD sustain: no per-hit tracking, no beating shell components.
    struct SnareRelease {
        double cycle=0,offset=0,level=.23;
        Filter hp1{},hp2{},lp{};
    } snare;
    Stereo steadySnare(double,double);
    Patch p{},goal{};
    Shaper colour{};
    double blend=0,dc=0;
    Id id=BD1;
    double sr=44100,time=0,dt=0,phase=0,phi=0,aux=0,aux2=0,amp=0,fast=0,slow=0,attack=0,
        vel=0,release=1,burst=0,tail=0,lastHit=0,dec=0,atk=0,drop=0,
        ndec=0,sweep=0,sweep2=0,damp=0,fade=0,smooth=0,coef=0,relCoef=0;
    std::array<double,6> metal{};
    std::array<Filter,5> filters{};
    uint32_t seed=1;
    int pos=0,tick=0,quality=2;
    uint32_t stroke=0;
    bool active=false,gate=false,choked=false,moving=false;
    Stereo old{},previous{};
    void prepare(Id,double,uint32_t);
    void start(Patch,double,const Shape& = Shape{});
    void update(Patch);
    void coeffs();
    double random();
    Stereo next(double sharedHat=0);
};
struct Frame { Stereo main; std::array<Stereo,6> pairs{}; };
struct Engine {
    std::array<Voice,Count> voices{};
    std::array<Patch,Count> patch{};
    std::array<Shape,Count> shapesByVoice{};
    std::array<int,Count> profileIndex{};
    std::array<double,Count> level{},gain{};
    std::array<double,6> hatPhase{},direct{};
    std::array<int,2> held{-1,-1};
    std::array<std::array<int,37>,2> stack{};
    std::array<int,2> depth{};
    double tomNoise=.08,reference=440;
    double sr=44100,master=.125,masterCurrent=.125,lag=0,hatHz=4800;
    unsigned disconnected=0;
    void prepare(double rate,uint32_t seed=1);
    void program(int index);
    void cc(int number,int value);
    void control(int number,double position);
    void tune(double a4);
    void note(int channel,int number,int velocity);
    void trigger(Id id,double velocity=1);
    void synth(Id id,int note,double velocity,bool tie=false);
    void stop();
    Frame next();
};
double metalSource(std::array<double,6>&,double);
}
