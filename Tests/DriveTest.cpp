#include "../Source/NVDrive/Motion.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <random>
#include <chrono>
using nv::Car;
constexpr double dt=1./120;
static std::vector<nv::Edge> edges;
static void routeTests(){
    std::ifstream in("Content/DriveData/Lenina.bin",std::ios::binary);
    int n=0;
    in.seekg(4);in.read((char*)&n,4);in.seekg(84);
    assert(n==5448);
    edges.resize(n);in.read((char*)edges.data(),n*24);assert(in);
    int starts=0;
    for(Car c:{Car{},Car{152,-15.96,3.10035},Car{-340,15.1,3.0714},Car{-568,-17.07,3.1043}}){
        double startX=c.x;
        for(int i=0;i<480;i++)c.step(dt,1,0,false,edges);
        assert(std::abs(startX-c.x)>10.&&c.speed>4.5&&c.impact==0);
        std::cout<<"Spawn "<<++starts<<"   4s: "<<c.speedKmh()<<" km/h\n";
    }
    // Sample the continuous westbound strip at tyre coordinates, through the junctions.
    int seen=0;
    for(double x=152.;x>-575.;x-=.5){
        double y=-10.9-(x-28.8)*(x>28.8?.0413:.07033);
        Car c{x,y,3.0714};c.sampleWheels(dt,edges);
        seen|=1<<static_cast<int>(c.surface);
        for(auto& w:c.wheels)assert(w.fz==0.);
    }
    assert(seen==31);
    Car split{-94.9,-2.,3.0714};
    split.step(dt,0,0,false,edges);
    assert(split.wheels[0].surface==nv::Surface::Packed&&split.wheels[2].surface==nv::Surface::Wet);
    Car barrier;
    for(int i=0;i<650;i++)barrier.step(dt,1,0,false,{{-124,0,-124,30,.1f,0}});
    assert(barrier.x<-126&&barrier.x>-128);
    std::cout<<"Map, collision and mixed-axle surfaces OK\n";
}
static double braking(int road,int aids,double kmh){
    Car c{0,0,0,kmh/3.6};c.assists=aids;c.overrideRoad=road;
    int intervention=0;
    for(int i=0;i<3000&&c.speed>.01;i++){
        c.step(dt,-1,0,false,{});intervention+=int(c.absActive);
    }
    assert(c.speed<.02&&c.direction==1);
    assert((intervention>0)==(aids!=2));
    return c.x;
}
static void acceleration(){
    std::cout<<"Surface 0-60[s] | 40-0[m] | 60-0[m] | ABS off 60-0[m] | peak slip TCS on/off\n";
    double prior=0;
    for(int r=0;r<5;r++){
        double time=0,slip[2]={},brake=braking(r,0,60),low=braking(r,0,40),locked=braking(r,2,60);
        assert(brake>prior&&brake>low*1.7&&locked>brake);
        prior=brake;
        for(int h:{0,1}){
            Car c{0,0,0};c.assists=h;c.overrideRoad=r;
            for(int i=0;i<3600&&c.speedKmh()<60;i++){
                c.step(dt,1,0,false,{});
                slip[h]=std::max(slip[h],std::abs(c.wheels[2].slip));
                if(!h)time+=dt;
            }
            assert(c.speedKmh()>=60);
        }
        if(r>=2)assert(slip[0]<slip[1]*.45);
        std::cout<<r<<"    "<<time<<"    "<<low<<"    "<<brake<<"    "<<locked<<"    "<<slip[0]<<"/"<<slip[1]<<"\n";
    }
    Car c{0,0,0};c.overrideRoad=0;int t=0;double nose=0,result=0;
    while(++t<1800&&c.speedKmh()<100){c.step(dt,1,0,false,{});nose=std::max(nose,c.pitch);}
    assert(c.gear>=4&&t*dt<12&&t*dt>8&&nose>.01);
    result=braking(0,0,100);
    std::cout<<"Dry 0-100: "<<(t-1)*dt<<" s, brake100 "<<result<<" m, gear "<<c.gear<<"\n";
    for(int i=0;i<120;++i)c.step(dt,-1,0,false,{});
    assert(c.pitch<-.01&&c.wheels[0].fz>c.wheels[2].fz);
    for(int i=0;i<420;++i)c.step(dt,-1,0,false,{});
    assert(c.speed<0&&c.direction<0);
    for(int i=0;i<250;++i)c.step(dt,0,0,true,{});
    assert(c.speed==0);
}
static void handling(){
    double peak[3]={},end[3]={};
    for(int k=0;k<3;k++){
        Car c{0,0,0,15};c.overrideRoad=2;c.assists=k==2?0:1;
        bool active=false;
        for(int j=0;j<480;j++){
            c.step(dt,j>80&&j<190?1.:0.,j<145?1.:j<225&&k==1?-1.:0.,false,{});
            active|=c.escActive;
            peak[k]=std::max(peak[k],std::abs(c.beta())*57.29578);
        }
        end[k]=std::abs(c.beta())*57.29578;
        assert(active==(k==2));
        std::cout<<"Snow scenario "<<k<<": peak sideslip "<<peak[k]<<" deg, at 4s "<<end[k]<<" deg\n";
    }
    // Retain a visible breakaway while allowing recovery on throttle lift.
    assert(peak[0]>4 && peak[0]<9 && end[0]<1 && end[1]<1 && peak[2]<peak[0]);
    for(int d:{-1,1}){
        Car c{0,0,0,16};c.overrideRoad=0;
        for(int j=0;j<100;j++)c.step(dt,0,.7*d,false,{});
        std::cout<<"Steer, yaw, roll, FL,FR "<<c.steer<<" "<<c.yaw<<" "<<c.roll<<" "<<c.wheels[0].fz<<" "<<c.wheels[1].fz<<"\n";
        assert(d*c.roll<-.015&&d*c.yaw>0&&c.wheels[d>0?0:1].fz>c.wheels[d>0?1:0].fz);
        assert(std::abs(c.frontAngle(d>0))>std::abs(c.frontAngle(d<0)));
        assert(std::abs(c.yaw)<std::abs(c.speed*std::tan(c.steer)/Car::wheelbase));
        for(int j=0;j<250;j++)c.step(dt,0,0,false,{});
        assert(c.wheelAngle()==0.);
        for(int j=0;j<260;j++)c.step(dt,0,d,false,{});
        assert(std::abs(c.roll)<.2);
    }
    Car joint{98,0,0,10};joint.overrideRoad=0;
    double sprung=0,wheel=0;
    for(int i=0;i<145;++i){
        joint.step(dt,0,0,false,{});
        sprung=std::max(sprung,std::abs(joint.heave));wheel=std::max(wheel,joint.wheels[0].ground);
    }
    assert(sprung>.002&&sprung<wheel&&wheel>.021);
    std::cout<<"Joint peak at wheel "<<wheel*1000<<" mm, body "<<sprung*1000<<" mm\n";
    for(int j=0;j<720;j++)joint.step(dt,0,0,true,{});
    assert(joint.speed==0&&std::abs(joint.vz)<.001&&std::abs(joint.pitchRate)<.001);
}
int main(){
    std::cout<<std::fixed<<std::setprecision(2);
    routeTests();acceleration();handling();
    std::mt19937 gen(344);Car c{};int gas=0,turn=0;
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<60000;i++){
        if(i%150==0){gas=int(gen()%3)-1;turn=int(gen()%3)-1;c.overrideRoad=int(gen()%5);c.assists=int(gen()%4);}
        c.step(dt,gas,turn,(i%1000)<45,{});
        assert(std::isfinite(c.speed+c.slide+c.yaw+c.a+c.rpm+c.heave+c.pitch+c.roll));
        assert(std::abs(c.roll)<.24&&std::abs(c.pitch)<.18&&c.gear<=8&&c.gear>=1);
        for(auto& w:c.wheels)assert(w.fz>=0&&std::isfinite(w.omega));
    }
    std::cout<<"60000 randomized ticks OK, standalone ms: "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<"\n";
}
