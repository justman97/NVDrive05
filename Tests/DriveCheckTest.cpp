#include "../Source/NVDrive/DriveCheck.h"
#include "../Source/NVDrive/Snow.h"
#include <cassert>
#include <fstream>
#include <iostream>
int main(){
    nv::DriveCheck test;
    assert(test.summary().frames==0);
    test.start(0.);
    for(int j=0;j<600;++j){
        test.step=2*j;
        test.record((j+1)/60.);
    }
    auto sixty=test.summary();
    assert(sixty.frames==480&&sixty.slow==0&&std::abs(sixty.meanFps-60.)<1.e-6);
    test.start(0.);
    test.step=300;
    for(int j=0;j<100;++j)test.record(j<98?.016*(j+1):.016*98+.042*(j-97));
    auto mixed=test.summary();
    assert(mixed.frames==100&&mixed.slow==2&&std::abs(mixed.p99-42.)<1.e-6);
    std::ifstream f("Content/DriveData/Lenina.bin",std::ios::binary);
    f.seekg(84);
    std::vector<nv::Edge> edges(5448),local;
    f.read(reinterpret_cast<char*>(edges.data()),5448*24);
    assert(f);
    nv::Car a,b;
    nv::SnowField::startInPowder(a);
    b=a;
    double x=1.e6,y=0.;
    for(int j=1;j<=test.ticks;++j){
        if(std::abs(x-b.x)+std::abs(y-b.y)>5.){
            local.clear();x=b.x;y=b.y;
            for(const auto& edge:edges)
                if(nv::Car::distance(x,y,edge)<(edge.r+15)*(edge.r+15))local.push_back(edge);
        }
        a.step(1./120.,1.,test.steer(j),false,edges);
        b.step(1./120.,1.,test.steer(j),false,local);
        assert(a.x==b.x&&a.y==b.y&&a.a==b.a&&a.speed==b.speed);
    }
    assert(a.x>-430&&a.x<-340);
    std::cout<<"Synthetic frame intervals and 1200 steps with local edges OK, end "<<a.x<<" "<<a.y<<"\n";
}
