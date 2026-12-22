#include "../Source/NVDrive/Snow.h"
#include "../Source/NVDrive/DriveCheck.h"
#include <fstream>
#include <cassert>
#include <iostream>
using namespace nv;
using V=FlakeVector;
// Offline replay export for validating the particle projection independently of the RHI.
int main(int argc,char** argv){
    std::ifstream file("Content/DriveData/Lenina.bin",std::ios::binary);
    file.seekg(84);std::vector<Edge> e(5448);file.read((char*)e.data(),5448*24);assert(file);
    std::ofstream out(argc>1?argv[1]:"frames.bin",std::ios::binary);
    for(int view=0;view<2;view++){
        Car c;SnowField::startInPowder(c);
        SnowField f;f.reset(c,1);
        double horizon=0,cam=c.a,dip=0,sway=0;
        for(int j=1;j<=120*10;j++){
            constexpr double dt=1./120.;
            double steer=DriveCheck::steer(j);
            c.step(dt,1.,steer,false,e);
            f.step(c,dt);
            if(j%2==0){
                dip=smooth(dip,c.accel,2*dt,8.);sway=smooth(sway,c.lateral,2*dt,7.);
                horizon=smooth(horizon,c.heave,2*dt,7.);
                cam=smooth(cam,c.a+.40*std::clamp(c.beta(),-.35,.35)*sat(c.speed/6.),2*dt,5.9);
            }
            if(j%5||j<=600)continue;
            double yaw=view?c.a+std::clamp(c.yaw*3.,-2.,2.)*.01745329:cam;
            double pitch=view?(-13.45+dip*.014)*.01745329+c.pitch*.6:(-9.45-dip*.028)*.01745329;
            double roll=c.roll*(view?.56:.085);
            V fw{std::cos(yaw)*std::cos(pitch),std::sin(yaw)*std::cos(pitch),std::sin(pitch)};
            V tangent{-std::sin(yaw),std::cos(yaw),0};
            V vert{-std::cos(yaw)*std::sin(pitch),-std::sin(yaw)*std::sin(pitch),std::cos(pitch)};
            V right=tangent*std::cos(roll)-vert*std::sin(roll),up=tangent*std::sin(roll)+vert*std::cos(roll);
            V body{std::cos(c.a),std::sin(c.a),0},side{-body.y,body.x,0};
            V eye=view?V{c.x,c.y,1.593+horizon*.44+c.heave*.56}-body*(.401+dip*.001)-side*(.368+sway*.0014):
                        V{c.x-7.55*std::cos(cam),c.y-7.55*std::sin(cam),3.078+horizon*.5+dip*.0053};
            std::vector<float> verts;
            f.render(c,eye,right,up,true,[&](auto kind,V mid,V u,V v,V tint,double alpha){
                for(int k:{0,1,2,2,3,0}){
                    bool r=k==1||k==2,b=k>1;
                    V p=mid+u*(r?1.:-1.)+v*(b?-1.:1.);
                    for(double z:{p.x,p.y,p.z,.5*(int(kind)&1)+(r?.497:.003),.5*(int(kind)>>1)+(b?.497:.003),tint.x,tint.y,tint.z,alpha})
                        verts.push_back(float(z));
                }
            });
            double payload[]={double(verts.size()),double(view),c.x,c.y,c.a,c.pitch,c.roll,c.heave,c.wheelAngle(),
                c.wheels[0].spin,c.wheels[1].spin,c.wheels[2].spin,c.wheels[3].spin,
                c.frontAngle(false),c.frontAngle(true),eye.x,eye.y,eye.z,fw.x,fw.y,fw.z,right.x,right.y,right.z,up.x,up.y,up.z,
                view?94.:71.+.105*std::abs(c.speed),c.speedKmh(),c.rpm,c.load,f.energy,c.slipSound,double(c.gear),
                c.wheels[0].ground,c.wheels[1].ground,c.wheels[2].ground,c.wheels[3].ground};
            out.write((char*)payload,sizeof(payload));out.write((char*)verts.data(),verts.size()*sizeof(float));
            if(!view&&j%60==0)std::cerr<<j/120.<<" s "<<c.x<<" "<<c.y<<" "<<c.speedKmh()<<" kph, "<<c.rpm<<" rpm, "<<f.grains.size()<<" grains\n";
        }
    }
}
