#pragma once
#include "Motion.h"
#include <cstdint>

// All coordinates are world metres. There are no UE dependencies so that a
// recorded drive and the live renderer can use precisely the same simulation.
namespace nv {
struct FlakeVector {
    double x=0,y=0,z=0;
    FlakeVector operator+(FlakeVector v) const {return {x+v.x,y+v.y,z+v.z};}
    FlakeVector operator-(FlakeVector v) const {return {x-v.x,y-v.y,z-v.z};}
    FlakeVector operator*(double k) const {return {x*k,y*k,z*k};}
    double dot(FlakeVector v) const {return x*v.x+y*v.y+z*v.z;}
    double squared() const {return dot(*this);}
};
struct SnowField {
    using V=FlakeVector;
    enum Kind { Mist, Crust, Flurry, Imprint };
    struct Grain {
        V p,v;
        double age,life,size,angle,twist,density;
        int axleId;
        Kind kind;
        bool bow;
    };
    struct Airborne { V p; double phase,size; };
    struct Track {V start,end; double stamp,shade;};
    struct LastPrint { V p; bool valid=false; };
    struct Limit {int debris,air,trail; double rate;};
    static constexpr Limit limits[]={{200,300,144,.57},{420,640,240,1.},{680,1050,320,1.47}};
    static constexpr double floorZ=.068;
    static constexpr int cornerCount(int quality) {
        const auto& b=limits[quality];
        return 4*(b.debris+b.air+b.trail);
    }
    std::vector<Grain> grains;
    std::vector<Airborne> flakes;
    std::vector<Track> tracks;
    LastPrint contact[4]{};
    double fraction[4]{},clock=0,energy=0;
    unsigned emitted[4]{};
    int preset=1;
    int sequence=0;
    std::uint32_t seed=0x65fe221u;
    double noise(){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return double(seed>>8)/16777216.;
    }
    static void startInPowder(Car& c){
        c.x=-510.;c.y=39.79;c.a=-.03991;
    }
    void reset(const Car& c,int quality){
        clock=energy=0;sequence=0;
        preset=std::clamp(quality,0,2);
        const auto& cap=limits[preset];
        seed=0x65fe221u;
        grains.clear();tracks.clear();flakes.clear();
        grains.reserve(cap.debris);tracks.reserve(cap.trail+4);flakes.reserve(cap.air);
        for(int i=0;i<4;i++){fraction[i]=0;emitted[i]=0;contact[i].valid=false;}
        for(int j=0;j<cap.air;j++)
            flakes.push_back({{c.x+23*(noise()-.5),c.y+23*(noise()-.5),6.*noise()},6.28*noise(),.012+.023*noise()});
    }
    static double wrap(double v,double length){
        return v-length*std::floor(v/length);
    }
    void integrate(const Car& c,double dt,V wind){
        for(auto& f:flakes){
            // A wrapped snow volume, independent of turn rate and camera yaw.
            f.phase+=dt*1.52;
            f.p.x=c.x-11.5+wrap(f.p.x+dt*(wind.x+.25*std::sin(f.phase))-c.x+11.5,23.);
            f.p.y=c.y-11.5+wrap(f.p.y+dt*(wind.y+.19*std::cos(f.phase))-c.y+11.5,23.);
            f.p.z=wrap(f.p.z-dt*(.43+26*f.size),6.);
        }
        for(auto& g:grains){
            g.age+=dt;
            const bool fog=g.kind==Mist;
            // Small fragments lose their initial forward velocity to air drag.
            double drag=fog?(g.bow?2.45:4.7):(g.bow?1.50:1.04);
            g.v.x+=(wind.x-g.v.x)*drag*dt;
            g.v.y+=(wind.y-g.v.y)*drag*dt;
            g.v.z-=dt*(fog?2.45+2.55*g.v.z:9.81+.47*g.v.z);
            g.p=g.p+g.v*dt;
            g.angle+=dt*g.twist;
        }
        grains.erase(std::remove_if(grains.begin(),grains.end(),[](const Grain& g){
            return g.age>=g.life||g.p.z<=floorZ;
        }),grains.end());
    }
    void press(int i,V point,bool deep){
        auto& last=contact[i];
        double d=(last.p-point).squared();
        if(!last.valid||d>1.44){last={point,true};return;}
        if(d<.13)return;
        tracks.push_back({last.p,point,clock,deep?.53:.19});
        last.p=point;
    }
    void step(const Car& c,double dt){
        if(dt<=0)return;
        clock+=dt;
        const auto& cap=limits[preset];
        const V wind={-.48+.32*std::sin(.67*clock),.83+.39*std::cos(.42*clock),0};
        integrate(c,dt,wind);
        const V ahead{std::cos(c.a),std::sin(c.a),0},right{-ahead.y,ahead.x,0};
        double sound=0;
        // Rotate the first emitter when the budget is saturated.
        sequence=(sequence+1)%4;
        for(int j=0;j<4;++j){
            int i=(j+sequence)%4;
            const auto& w=c.wheels[i];
            const bool deep=w.surface==Surface::Powder;
            if((!deep&&w.surface!=Surface::Packed)||w.fz<=100){
                fraction[i]=0;contact[i].valid=false;continue;
            }
            const double x=Car::axle(i),y=Car::side(i),sgn=y<0?-1.:1.;
            V patch=V{c.x,c.y,floorZ+.011}+ahead*x+right*y;
            press(i,patch,deep);
            const double steer=i<2?c.frontAngle(i==1):0.;
            const V forward=ahead*std::cos(steer)+right*std::sin(steer);
            const V across=right*std::cos(steer)-ahead*std::sin(steer);
            V hub=ahead*(c.speed-c.yaw*y)+right*(c.slide+c.yaw*x);
            const double u=hub.dot(forward),v=hub.dot(across),rim=w.omega*Car::radius;
            const double slip=rim-u;
            const double travel=sat((std::abs(u)-.65)/16.);
            const double dig=sat((std::abs(slip)-.34)/6.7+std::abs(v)/4.);
            const double load=sat((w.fz-100)/5450.);
            const double outside=std::clamp(1.+sgn*v*.23,.49,1.62);
            // Furrows vary across the width of the road. This changes only
            // how much snow is picked up and never steers or slows the car.
            const double depth=deep?sat(.80+.17*std::sin(.67*patch.x+1.57*patch.y)
                                +.12*std::cos(.42*patch.x-2.21*patch.y)
                                +.08*std::sin(1.7*patch.x+2.5*patch.y)):1.;
            const double intensity=std::min(1.48,(deep?travel+.77*dig:.19*travel+.37*dig)*outside*std::sqrt(load));
            sound+=intensity*.25;
            const double count=intensity*cap.rate*175.*dt;
            fraction[i]+=count;
            int n=int(fraction[i]);
            fraction[i]-=n;
            const double way=(std::abs(u)>.8?u:rim)<0?-1.:1.;
            const bool leading=(i<2)==(way>0);
            while(n-->0&&int(grains.size())<cap.debris){
                const bool bow=leading&&deep&&noise()<depth*.66*sat(travel*1.62);
                const bool haze=noise()<(bow?.31:.46);
                double force=std::min(1.14,travel+.52*dig)*(deep?.53+.52*depth:.65);
                double kick=force*(1.15+noise()*3.05);
                V p=patch+across*(sgn*(.09+.13*noise()))+forward*(way*(bow?.24:-.15)+.12*(noise()-.5))-hub*(noise()*dt);
                p.z=.12+noise()*.135;
                V velocity;
                if(bow){
                    // The leading edge cuts a high fan beside the bonnet. The
                    // fragments must pass the side glass before losing speed.
                    velocity=hub*(1.105+.25*noise())+across*(sgn*(.29+.88*noise()+.27*kick));
                    velocity.z=(haze?6.6:5.92)*force+3.1*noise()*force;
                }else{
                    const double eject=std::clamp(.24*slip,-6.,6.);
                    velocity=hub*(.14+.52*noise())-forward*(way*(.24+kick*.85)+eject)
                              +across*(sgn*(.34+kick*(leading?1.:1.26))+v*.42);
                    velocity.z=.44+force*(.66+noise()*(haze?2.0:3.52));
                }
                const double size=haze?.44+noise()*.47:.024+std::pow(noise(),2.)*(bow?.068:.078);
                const double life=haze?.68+.73*noise():.46+.68*noise();
                double density=(haze?(bow?.30:.43):.99)*(.61+noise()*.39)*(deep?.64+.36*depth:.78);
                grains.push_back({p,velocity,0,life,size,noise()*6.28,(noise()-.5)*(haze?1.3:12.),
                                  density,i,haze?Mist:Crust,bow});
                ++emitted[i];
            }
        }
        energy=smooth(energy,sound,dt,9.);
        int cut=std::max(0,int(tracks.size())-cap.trail);
        while(cut<int(tracks.size())&&clock-tracks[cut].stamp>11.)++cut;
        if(cut)tracks.erase(tracks.begin(),tracks.begin()+cut);
    }
    // Return centre, half-axes, linear RGB and coverage for a single atlas.
    // Back-to-front layers: tyre impressions, turbulent puffs, chips, snowfall.
    template<class Emit> void render(const Car& c,V eye,V right,V up,bool dusk,Emit emit) const{
        const V ahead{std::cos(c.a),std::sin(c.a),0},side{-ahead.y,ahead.x,0};
        V centre{c.x,c.y,0},motion=ahead*c.speed+side*c.slide;
        auto tint=[&](V d,double white){
            if(!dusk)return V{.81,.89,1.}*white;
            double x=d.dot(ahead),y=d.dot(side);
            double cone=sat((x-1.6)*.6)*sat((2.3+.33*x-std::abs(y))*1.6)*sat((2.2-d.z)*1.5);
            return V{.43,.55,.74}*(white*.94)+V{.52,.46,.30}*(white*cone);
        };
        for(const auto& t:tracks){
            V mid=(t.end+t.start)*.5;
            V d=t.end-t.start;
            const double len=std::sqrt(d.squared());
            const double opacity=t.shade*sat((11.-clock+t.stamp)*.43)*sat((32.-std::sqrt((mid-centre).squared()))*.16);
            if(opacity>.004)emit(Imprint,mid,V{d.y,-d.x,0}*(.18/len),d*.58,V{.034,.052,.08}*(dusk?.42:1.),opacity);
        }
        for(Kind type:{Mist,Crust})for(const auto& g:grains){
            if(g.kind!=type)continue;
            const V d=g.p-centre;
            const double along=d.dot(ahead),lateral=std::abs(d.dot(side));
            const double outside=sat(std::max((lateral-.94)*5.5,(std::abs(along+.2)-2.26)*4.));
            const double age=g.age/g.life;
            const bool fog=type==Mist;
            double radius=g.size*(fog?.45+1.82*age:1.-.26*age);
            const double distance=std::sqrt((g.p-eye).squared());
            const double opacity=g.density*sat(g.age*24)*sat((1.-age)*(fog?1.6:4.))
                                *outside*sat((distance-radius-.19)*2.)*sat((g.p.z-floorZ)*11.);
            if(opacity<.004)continue;
            double a=std::cos(g.angle)*radius,b=std::sin(g.angle)*radius;
            V r=right*a+up*b,h=up*a-right*b;
            if(!fog){
                // Stretch only along relative, screen-plane velocity.
                V velocity=g.v-motion;
                V projected=right*velocity.dot(right)+up*velocity.dot(up);
                const double amount=std::sqrt(projected.squared());
                if(amount>.3){
                    V alongImage=projected*(1./amount);
                    r=(right*alongImage.dot(up)-up*alongImage.dot(right))*radius;
                    h=alongImage*(radius+std::min(.056,.0037*amount));
                }
            }
            emit(type,g.p,r,h,tint(d,fog?.89:.995),opacity);
        }
        for(const auto& f:flakes){
            const V d=f.p-centre;
            double clear=sat(std::max({std::abs(d.dot(ahead)+.18)-2.45,std::abs(d.dot(side))-1.07,d.z-2.04})*2.35);
            double distance=std::sqrt((f.p-eye).squared());
            double opacity=clear*.72*sat((distance-.6)*1.2)*sat((11.5-std::max(std::abs(d.x),std::abs(d.y)))*.5)*sat(f.p.z*3.)*sat((6.-f.p.z)*2.);
            if(opacity<=.004)continue;
            V relative=V{-.55,.77,-.43-26*f.size}-motion;
            V streak=relative-(f.p-eye)*(relative.dot(f.p-eye)/(distance*distance));
            const double mag=std::sqrt(streak.squared());
            const double radius=f.size*(.75+.035*distance);
            V projection=right*streak.dot(right)+up*streak.dot(up);
            V l=projection.squared()<.000001?up:projection*(1./std::sqrt(projection.squared()));
            V u=right*l.dot(up)-up*l.dot(right);
            emit(Flurry,f.p,u*radius,l*(radius+std::min(.075,.0033*mag)),tint(d,1.),opacity);
        }
    }
};
}
