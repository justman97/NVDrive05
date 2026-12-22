#include "../Source/NVDrive/Motion.h"
#include <iostream>
#include <cassert>
#include <iomanip>
using nv::Car;
constexpr double dt=1./120., deg=57.29578;
int main(){
    std::cout<<std::fixed<<std::setprecision(3);
    Car mode;
    for(int id:{3,1,2,0}){mode.assists=mode.nextAssists();assert(mode.assists==id);}
    for(int surface=0;surface<5;surface++){
        Car c{0,0,0,60./3.6};c.overrideRoad=surface;
        double peak=0,frontLoad=0;
        for(int i=0;i<1800&&c.speed>.01;i++){
            c.step(dt,-1.,0.,false,{});
            peak=std::max(peak,-c.pitch*deg);
            frontLoad=std::max(frontLoad,(c.wheels[0].fz+c.wheels[1].fz)/(c.mass*c.gravity));
        }
        assert(peak<2.1&&frontLoad>.55&&c.speed<.01);
        std::cout<<"60-0 on "<<surface<<" pitch "<<peak<<" front fraction "<<frontLoad<<" metres "<<c.x<<"\n";
    }
    for(int surface:{2,4})for(int aid:{0,3,1,2}){
        double end[2]={},peak[2]={};
        for(int counter=0;counter<2;counter++){
            Car c{0,0,0,15};c.assists=aid;c.overrideRoad=surface;
            for(int j=0;j<480;j++){
                c.step(dt,j>80&&j<190?1.:0.,j<145?1.:j<225&&counter?-1.:0.,false,{});
                assert(aid==0||!c.escActive);
                assert(c.hasTractionControl()||!c.tcActive);
                peak[counter]=std::max(peak[counter],std::abs(c.beta())*deg);
            }
            end[counter]=std::abs(c.beta())*deg;
        }
        std::cout<<"road "<<surface<<" aids "<<aid<<" peak "<<peak[0]<<" end "<<end[0]<<" counter peak "<<peak[1]<<" counter end "<<end[1]<<"\n";
        if(surface==2)assert(peak[0]<9.&&end[0]<1.);
        if(surface==4&&aid!=0)assert(end[0]>5.&&end[1]<2.);
    }
    for(int aid:{3,1,2}){
        Car c{0,0,0,15};c.assists=aid;c.overrideRoad=2;
        double handPeak=0,spin=0;
        for(int j=0;j<260;j++){
            c.step(dt,j>100?1.:0.,j<90?1.:0.,j>=50&&j<95,{});
            assert(!c.escActive);
            handPeak=std::max(handPeak,std::abs(c.beta())*deg);
            spin=std::max(spin,c.wheels[2].slip);
        }
        std::cout<<"handbrake "<<aid<<" peak sideslip "<<handPeak<<" spin "<<spin<<"\n";
        assert(handPeak>7.);
    }
}
