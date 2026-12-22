#pragma once
#include "Motion.h"
namespace nv {
struct BrakeTrial {
    int index=-1;
    double metres=0,seconds=0;
    bool stopped=false,valid=true;
    void start(Car& c,int id){
        const int keep=c.assists;
        c=Car{};
        c.assists=keep;
        constexpr double starts[]={146.,-14.,-143.,-438.,-342.};
        index=id;metres=seconds=0;stopped=false;valid=true;
        c.x=starts[id];
        const double slope=c.x>28.8?.0413:.07033;
        c.y=-10.9-(c.x-28.8)*slope;
        c.a=3.14159265359-std::atan(slope);
        c.speed=50./3.6;
        c.gear=3;c.rpm=2930.;
    }
    void advance(Car& c,double dt,const std::vector<Edge>& edges){
        if(stopped)return;
        double px=c.x,py=c.y;
        c.step(dt,-1.,0.,false,edges);
        seconds+=dt;
        metres+=std::hypot(c.x-px,c.y-py);
        for(auto& wheel:c.wheels)if(int(wheel.surface)!=index)valid=false;
        if(c.impact>0||seconds>22.)valid=false;
        if(!valid||c.speedKmh()<.2)stopped=true;
    }
};
}
