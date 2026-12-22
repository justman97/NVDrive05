#include "../Source/NVDrive/Snow.h"
#include <fstream>
#include <iostream>
#include <cassert>
#include <iomanip>
#include <array>
using namespace nv;
constexpr double dt=1./120;
static unsigned total(const SnowField& fx){
    return fx.emitted[0]+fx.emitted[1]+fx.emitted[2]+fx.emitted[3];
}
static unsigned bench(Surface s,double speed,double slip,double slide=0){
    Car c;c.speed=speed;c.slide=slide;
    for(auto& w:c.wheels){w.surface=s;w.fz=5200;w.omega=(speed+slip)/Car::radius;}
    SnowField fx;fx.reset(c,1);
    for(int i=0;i<120;i++){c.x+=speed*dt;fx.step(c,dt);}
    if(slip==0&&slide==0&&speed==12)
        std::cout<<"1 second, 12 m/s, surface "<<int(s)<<" total "<<total(fx)<<" tracks "<<fx.tracks.size()<<"\n";
    return total(fx);
}
int main(){
    std::ifstream file("Content/DriveData/Lenina.bin",std::ios::binary);
    file.seekg(84);std::vector<Edge> e(5448);file.read((char*)e.data(),5448*24);assert(file);
    for(auto s:{Surface::Dry,Surface::Wet,Surface::Ice}){
        assert(bench(s,12.,0.)==0);assert(bench(s,12.,7.,3.)==0);
    }
    const auto p=Surface::Powder;
    auto packed=bench(Surface::Packed,12.,0.),deep=bench(p,12.,0.);
    assert(deep>packed*3&&packed>0);
    assert(bench(p,0.,0.)==0&&bench(p,0.,7.)>0);
    assert(bench(p,12.,6.)>deep&&bench(p,12.,0.,3.)>deep);
    assert(bench(p,-12.,0.)==deep);
    Car a;SnowField f;f.reset(a,1);
    for(auto& w:a.wheels){w.surface=p;w.fz=5400;w.omega=34;}
    a.wheels[0].fz=0;a.wheels[1].surface=Surface::Dry;
    a.speed=13;a.slide=3;
    for(int j=0;j<120;j++)f.step(a,dt);
    assert(f.emitted[0]==0&&f.emitted[1]==0&&f.emitted[2]<f.emitted[3]);
    std::cout<<"split, unloaded FL and dry FR, slide right";
    for(auto n:f.emitted)std::cout<<" "<<n;
    std::cout<<"\n";
    const auto count=total(f);const double time=f.clock;
    f.step(a,0.);assert(f.clock==time&&total(f)==count);
    a.speed=a.slide=0.;for(auto& w:a.wheels)w.omega=0.;
    for(int j=0;j<180;j++)f.step(a,dt);
    assert(f.grains.empty()&&total(f)==count);
    for(int mode=0;mode<3;mode++){
        Car c;SnowField::startInPowder(c);f.reset(c,mode);
        int fan=0,visible=0,peak=0,draw=0,road=0;
        for(int j=0;j<120*11;j++){
            c.step(dt,1.,0.,false,e);
            f.step(c,dt);
            if(j==0)for(const auto& w:c.wheels)assert(w.surface==p);
            if(c.surface==p)++road;
            assert(c.impact==0);
            const auto& cap=SnowField::limits[mode];
            assert(int(f.grains.size())<=cap.debris&&int(f.flakes.size())==cap.air&&int(f.tracks.size())<=cap.trail);
            peak=std::max(peak,int(f.grains.size()));
            if(j%2)continue;
            using V=FlakeVector;
            const V fw{std::cos(c.a),std::sin(c.a),0},right{-fw.y,fw.x,0};
            const V eye=V{c.x,c.y,1.593}-fw*.401-right*.368;
            int vertices=0;
            bool seen=false;
            f.render(c,eye,right,{0,0,1},true,[&](auto kind,V pos,V u,V v,V tint,double alpha){
                vertices+=4;
                assert(alpha>0&&alpha<=1&&tint.squared()<=3.01);
                assert(std::isfinite(pos.squared()+u.squared()+v.squared()));
                if(kind==SnowField::Crust||kind==SnowField::Mist){
                    V delta=pos-eye;
                    double x=delta.dot(fw),y=std::abs(delta.dot(right));
                    if(pos.z>1.22&&x>.35&&y>.36*x&&y<1.07*x&&alpha>.08){seen=true;fan++;}
                }
            });
            visible+=int(seen);
            draw=std::max(draw,vertices);
            assert(vertices<=SnowField::cornerCount(mode));
        }
        std::cout<<"5, preset "<<mode<<", seconds in powder "<<double(road)*dt<<", peak grains "<<peak
                 <<", peak drawn quads "<<draw/4<<", outer cockpit frustum samples "<<fan<<", frames "<<visible<<"/660, final x "<<c.x<<"\n";
        assert(c.x>-430&&visible>18);
        f.reset(c,mode);assert(f.grains.empty()&&f.tracks.empty()&&total(f)==0);
    }
    // Stress all quality levels with alternating direction, surface, wheelspin
    // and teleports. Render with oblique viewing axes, including a rear view.
    for(int tick=0;tick<15000;tick++){
        if(tick%1000==0)f.reset(a,(tick/1000)%3);
        a.speed=std::sin(.0024*tick)*31.;
        a.slide=std::sin(.021*tick)*7.;
        a.yaw=std::sin(.006*tick);
        a.a+=a.yaw*dt;
        a.x+=a.speed*dt*std::cos(a.a);a.y+=a.speed*dt*std::sin(a.a);
        for(int i=0;i<4;i++){
            a.wheels[i].omega=(a.speed+14*std::sin(.09*tick+i))/Car::radius;
            a.wheels[i].surface=Surface((tick/160+2*i)%5);
        }
        f.step(a,dt);
        if(tick%3)continue;
        int num=0;
        f.render(a,{a.x,a.y,1.52},{std::sin(a.a),-std::cos(a.a),0},{0,0,1},(tick/1000)%2!=0,
            [&](auto,FlakeVector pos,FlakeVector u,FlakeVector v,FlakeVector tint,double alpha){
                num+=4;
                assert(std::isfinite(pos.squared()+u.squared()+v.squared()+tint.squared()));
                assert(alpha<=1.&&alpha>0);
            });
        assert(num<=SnowField::cornerCount(f.preset));
    }
    std::cout<<"15000 mixed snow steps, 5000 mesh passes OK\n";
    std::cout<<"All snow checks passed\n";
}
