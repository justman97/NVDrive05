#include "../Source/NVDrive/Trials.h"
#include <iostream>
#include <fstream>
#include <cassert>
int main(){
 std::ifstream file("Content/DriveData/Lenina.bin",std::ios::binary);
 file.seekg(84);std::vector<nv::Edge> e(5448);file.read((char*)e.data(),5448*24);assert(file);
 nv::Car c;
 for(int aid:{0,2})for(int i=0;i<5;i++){
    c.assists=aid;
    nv::BrakeTrial t;t.start(c,i);
    while(!t.stopped)t.advance(c,1./120.,e);
    std::cout<<aid<<" surface "<<i<<" OK="<<t.valid<<" x="<<c.x<<" m="<<t.metres<<" sec="<<t.seconds<<std::endl;
    assert(t.valid);
 }
}
