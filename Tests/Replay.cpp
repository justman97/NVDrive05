// Recorded at 30 Hz from the same 120 Hz integration as the game.
#include "../Source/NVDrive/Trials.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <cassert>
int main(){
 std::ifstream in("Content/DriveData/Lenina.bin",std::ios::binary);
 in.seekg(84);std::vector<nv::Edge> e(5448);in.read((char*)e.data(),5448*24);assert(in);
 std::cout<<std::fixed<<std::setprecision(5)<<"[";
 for(int n=0;n<13;n++){
    if(n)std::cout<<",";
    std::cout<<"[";
    nv::Car c{0,0,0,15};
    nv::BrakeTrial t;
    if(n<10){c.assists=n%2?2:0;t.start(c,n/2);}else{c.overrideRoad=2;c.assists=n==12?0:1;}
    for(int j=0;j<=3000;j++){
        bool done=n<10?t.stopped:j==480;
        if(j%4==0||done){
            if(j)std::cout<<",";
            if(n<10)std::cout<<"["<<j/120.<<","<<t.metres<<","<<c.speedKmh()<<"]";
            else std::cout<<"["<<j/120.<<","<<c.beta()*57.29578<<","<<c.roll*57.29578<<","<<c.yaw*57.29578<<","<<c.wheelAngle()*57.29578<<"]";
        }
        if(done)break;
        if(n<10)t.advance(c,1./120.,e);
        else c.step(1./120.,j>80&&j<190?1.:0.,j<145?1.:j<225&&n==11?-1.:0.,false,{});
    }
    assert(t.valid);
    std::cout<<"]";
 }
 std::cout<<"]\n";
}
