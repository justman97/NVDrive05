#pragma once
#include <cmath>
#include <algorithm>
#include <vector>

// SI units. Body +x forward, +y right. Positive yaw turns right.
// The simulation reference is the centre of mass, 18.6 cm ahead of the mesh origin.
namespace nv {
struct Edge { float x,y,u,v,r,type; };
enum class Surface { Dry, Wet, Packed, Powder, Ice };
struct TireData { double friction, sliding, resistance, roughness; };
inline constexpr TireData rubber[]={
    {.96,.85,.014,.002}, {.72,.79,.016,.003}, {.485,.84,.026,.008},
    {.35,.80,.061,.018}, {.182,.795,.012,.0025}
};
inline const TireData& tire(Surface s){ return rubber[static_cast<int>(s)]; }
inline double sat(double v) { return std::clamp(v,0.,1.); }
inline double approach(double v,double target,double amount) {
    return v+std::clamp(target-v,-amount,amount);
}
inline double smooth(double v,double target,double dt,double rate){
    return v+(target-v)*(-std::expm1(-dt*rate));
}
inline double dist2(double x,double y,const Edge& e){
    double dx=e.u-e.x,dy=e.v-e.y;
    double t=sat(((x-e.x)*dx+(y-e.y)*dy)/(dx*dx+dy*dy+.000001));
    double u=x-e.x-t*dx,v=y-e.y-t*dy;
    return u*u+v*v;
}
// The road mesh is cut on these exact world-space boundaries by Tools/surfaces.py.
inline Surface region(double x) {
    if(x>55.)return Surface::Dry;
    if(x>-95.)return Surface::Wet;
    if(x>-340.)return Surface::Packed;
    if(x>-430.)return Surface::Ice;
    if(x>-515.)return Surface::Powder;
    return Surface::Packed;
}
inline Surface sample(double x,double y,const std::vector<Edge>& nearEdges){
    for(const auto& e:nearEdges)if(e.type>0&&dist2(x,y,e)<=e.r*e.r)return region(x);
    return Surface::Powder;
}
// Spatial (not camera-time) profile. Two rounded pavement joints on the dry approach.
inline double height(double x,double y,Surface s){
    double z=tire(s).roughness*(.53*std::sin(1.43*x+.41*y)+.29*std::sin(3.69*x-1.6*y)
                  +.18*std::sin(6.65*x+3.19*y));
    for(double centre:{102.,115.}){
        double t=(x-centre)/.74;
        if(std::abs(t)<1.)z+=.024*(1.+std::cos(3.14159265359*t))*.5;
    }
    return z;
}
struct Wheel {
    double spin=0,omega=0,ground=0,dz=0,fz=0,slip=0,alpha=0,fx=0,fy=0;
    double hub=0,hubSpeed=0,contactAngle=0;
    double pressure=1,traction=1,mu=.45;
    Surface surface=Surface::Packed;
};
struct Car {
    double x=-140,y=16,a=-.068,speed=0,slide=0,steer=0,rpm=820,load=0;
    int gear=1,direction=1,previousGear=1;
    bool boundary=false,first=true,absActive=false,tcActive=false,escActive=false;
    int assists=0; // 0 all, 1 ABS only, 2 mechanical, 3 ABS + traction only
    int overrideRoad=-1; // repeatable brake and slalom tests
    double parkingLever=0,rack=0,yaw=0,stopTime=0,brakeLevel=0,accel=0,lateral=0,shiftTime=0;
    double roll=0,pitch=0,heave=0,rollRate=0,pitchRate=0,vz=0;
    double throttle=0,frontShare=.465,slipSound=0,impact=0;
    Wheel wheels[4]{};
    Surface surface=Surface::Packed;
    bool hasTractionControl() const {return assists==0||assists==3;}
    int nextAssists() const {return assists==0?3:assists==3?1:assists==1?2:0;}
    static constexpr double mass=2230.,gravity=9.81,iz=3970.,cg=.745,radius=.38;
    static constexpr double wheelbase=2.746,halfTrack=.805,front=1.28,rear=wheelbase-front;
    static constexpr double offset=.186;
    static constexpr double axle(int i){return i<2?front:-rear;}
    static constexpr double side(int i){return i%2?halfTrack:-halfTrack;}
    static double distance(double xx,double yy,const Edge& e){return dist2(xx,yy,e);}
    static double follow(double oldValue,double newValue,double dt,double rate){
        return smooth(oldValue,newValue,dt,rate);
    }
    double frontAngle(bool right) const {
        return std::atan2(wheelbase*std::tan(steer),wheelbase+(right?-halfTrack:halfTrack)*std::tan(steer));
    }
    double wheelAngle() const { return steer*12.5; }
    double speedKmh() const {return std::hypot(speed,slide)*3.6;}
    double beta() const {return std::atan2(slide,std::max(std::abs(speed),1.));}
    void sampleWheels(double dt,const std::vector<Edge>& edges){
        const double c=std::cos(a),s=std::sin(a);
        for(int i=0;i<4;i++){
            auto& w=wheels[i];
            const double xx=x+axle(i)*c-side(i)*s, yy=y+axle(i)*s+side(i)*c;
            w.surface=overrideRoad<0?sample(xx,yy,edges):static_cast<Surface>(overrideRoad);
            const double z=height(xx,yy,w.surface);
            if(first){ w.hub=w.ground=z; w.omega=speed/radius; w.mu=tire(w.surface).friction; }
            w.dz=std::clamp((z-w.ground)/dt,-1.3,1.3);
            w.ground=z;
            w.mu=smooth(w.mu,tire(w.surface).friction,dt,w.mu>tire(w.surface).friction?30.:10.);
        }
        surface=overrideRoad<0?sample(x,y,edges):static_cast<Surface>(overrideRoad);
        first=false;
    }
    void controls(double dt,double pedal,double turn,bool hand){
        double v=std::abs(speed);
        // A slide adds available steering lock only when the driver steers into it.
        // This shapes keyboard input, never changes yaw or applies the brakes.
        double loose=sat((.72-.25*(wheels[0].mu+wheels[1].mu+wheels[2].mu+wheels[3].mu))/.55);
        double extra=std::min(.21,.76*std::abs(beta()))*sat(speed/7.);
        bool counter=turn*beta()>.008&&speed>0.;
        rack=smooth(rack,turn,dt,(std::abs(turn)<.01||rack*turn<0)?12.:counter?7.2:5.1);
        if(std::abs(turn)<.001&&std::abs(rack)<.001)rack=0;
        double authority=.568/(1.+(.0125+.006*loose)*v*v);
        if(rack*beta()>0.)authority+=extra;
        steer=approach(steer,std::clamp(authority*rack*(.47+.53*std::abs(rack)),-.568,.568),dt*(counter?2.45:1.75));
        if(std::hypot(speed,slide)>.08||hand)stopTime=0;
        else stopTime+=dt;
        if(pedal*direction<0&&stopTime>=.30)direction=-direction;
        // An impulse from the space bar should not lock the rear axle in one tick.
        parkingLever=approach(parkingLever,hand?1.:0.,dt*(hand?3.6:22.));
        brakeLevel=smooth(brakeLevel,std::max(0.,-pedal*direction),dt,17.);
        double driver=hand?0.:std::max(0.,pedal*direction);
        throttle=smooth(throttle,driver,dt,driver<throttle?14.:6.7-3.7*loose);
    }
    double engine(double dt){
        constexpr double ratios[]={4.71,3.14,2.1,1.67,1.29,1.,.84,.67};
        constexpr double finalDrive=3.91;
        const double wheelRPM=std::abs((wheels[0].omega+wheels[1].omega+wheels[2].omega+wheels[3].omega)*2.387324146);
        shiftTime=std::max(0.,shiftTime-dt);
        if(direction<0||std::abs(speed)<.3){gear=previousGear=1;shiftTime=0.;}
        else if(shiftTime==0.){
            double coupled=wheelRPM*ratios[gear-1]*finalDrive;
            int next=gear;
            if(gear<8&&wheelRPM<std::abs(speed)*31.+48.&&coupled>2240.+2580.*throttle)++next;
            else if(gear>1&&coupled<1100.+970.*throttle&&wheelRPM*ratios[gear-2]*finalDrive<4350.)--next;
            if(next!=gear){previousGear=gear;gear=next;shiftTime=.29;}
        }
        // Blend input shaft speed and wheel torque through the clutch handover.
        const double t=sat(1.-shiftTime/.29);
        const double blend=t*t*(3.-2.*t);
        const double forwardRatio=ratios[previousGear-1]*(1.-blend)+ratios[gear-1]*blend;
        const double ratio=(direction>0?forwardRatio:3.27)*finalDrive;
        const double clutch=1.-.73*std::sin(3.14159265*shiftTime/.29);
        const double freeRPM=820.+throttle*1210.;
        rpm=smooth(rpm,std::clamp(std::max(freeRPM,wheelRPM*ratio+throttle*115.),820.,6080.),dt,11.);
        const double torque=std::clamp(370.-.000048*std::pow(std::max(0.,1950.-rpm),2)
                 -.000025*std::pow(std::max(0.,rpm-3550.),2),158.,370.);
        double fSlip=.5*(std::abs(wheels[0].slip)+std::abs(wheels[1].slip));
        double rSlip=.5*(std::abs(wheels[2].slip)+std::abs(wheels[3].slip));
        frontShare=smooth(frontShare,.465+.065*sat((.65-tire(surface).friction)/.42)+std::clamp((rSlip-fSlip)*.37,-.10,.14),dt,8.);
        double reduction=0.;
        for(auto& w:wheels)reduction+=w.traction;
        load=smooth(load,throttle*clutch*reduction*.25,dt,13.);
        const double limiter=sat((5990.-rpm)/450.)*sat(((direction>0?43.:9.)-std::abs(speed))/1.8);
        return direction*throttle*torque*ratio*.826*clutch*limiter;
    }
    // Linear spring and asymmetric damper at each corner, progressive bump stops.
    void suspension(double dt){
        constexpr double unsprung=56.;
        double lift=0,bank=0,nose=0;
        for(int i=0;i<4;i++){
            auto& w=wheels[i];
            double d=axle(i),b=side(i);
            double rest=mass*gravity*.5*(i<2?rear:front)/wheelbase;
            double squeeze=w.hub-heave-d*pitch+b*roll;
            double crc=w.hubSpeed-vz-d*pitchRate+b*rollRate;
            double bar=(w.hub-wheels[i^1].hub+2.*b*roll)*(i<2?12600.:9100.);
            double spring=squeeze*(i<2?40500.:36200.)+crc*(crc>0?3350.:4350.)+bar;
            spring+=std::max(0.,squeeze-.085)*135000.;
            // The suspension links resist part of the pitch couple. The same
            // force reaches the contact patches instead of disappearing.
            double link=-mass*cg*accel*(accel*direction<0?.52:.19)/(2.*wheelbase);
            // Deflections measured from loaded ride height. The tyre can push only.
            const double transmitted=spring+(i<2?link:-link);
            w.fz=std::max(0.,rest+245000.*(w.ground-w.hub)+680.*(w.dz-w.hubSpeed));
            w.hubSpeed+=dt*(w.fz-rest-transmitted)/unsprung;
            lift+=transmitted; bank-=transmitted*b; nose+=transmitted*d;
        }
        for(auto& w:wheels)w.hub+=dt*w.hubSpeed;
        vz+=dt*lift/(mass-4.*unsprung);
        rollRate+=dt*(bank-lateral*mass*cg-2900.*rollRate)/1150.;
        pitchRate+=dt*(nose+accel*mass*cg-13300.*pitchRate)/3820.;
        roll+=dt*rollRate; pitch+=dt*pitchRate; heave+=dt*vz;
    }
    void forces(double dt,bool hand){
        suspension(dt);
        const double v=std::abs(speed);
        double totalTorque=engine(dt);
        double desired=speed*std::tan(steer)/(wheelbase+.0038*v*v);
        double available=0.;
        for(const auto& w:wheels)available+=w.mu*w.fz;
        double cap=available/(mass*std::max(v,2.));
        double error=std::clamp(desired,-cap,cap)-yaw+std::clamp(2.1*beta(),-.55,.55);
        double stability=(assists==0&&!hand&&speed>4.)?sat((std::abs(error)-.07)*3.2):0.;
        if(stability>.04)escActive=true;
        totalTorque*=1.-stability*.79;
        const double wheelSpeeds[]={wheels[0].omega,wheels[1].omega,wheels[2].omega,wheels[3].omega};
        double fx=-.56*speed*v,fy=0.,mz=0.,scrub=0.;
        for(int i=0;i<4;i++){
            Wheel& w=wheels[i];
            const auto& road=tire(w.surface);
            const double angle=i<2?frontAngle(i==1):0.,c=std::cos(angle),s=std::sin(angle);
            const double d=axle(i),b=side(i);
            const double vx=speed-yaw*b,vy=slide+yaw*d;
            const double u=c*vx+s*vy,q=-s*vx+c*vy;
            const double denom=std::max(4.,std::abs(u));
            w.slip=(radius*w.omega-u)/denom;
            w.alpha=std::atan2(q,denom);
            double brakeSlip=-w.slip*(u<0?-1.:1.);
            // Understeer: inside rear. Oversteer: outside front.
            const bool under=desired*error>0.;
            const double correction=b*error>0.&&((i>=2)==under)?stability*(under?1350.:1960.):0.;
            if(assists!=2&&(brakeLevel>.05||correction>0.)&&std::abs(u)>1.65&&brakeSlip>.14)
                w.pressure=std::max(.025,w.pressure-dt*42.);
            else w.pressure=std::min(1.,w.pressure+dt*6.3);
            if(w.pressure<.98)absActive=true;
            if(hasTractionControl()&&w.slip*direction>(i<2?.114:.093)&&throttle>.02)
                w.traction=std::max(.025,w.traction-dt*22.);
            else w.traction=std::min(1.,w.traction+dt*3.2);
            if(w.traction<.98)tcActive=true;
            // Torque split plus limited coupling on each axle.
            double motor=totalTorque*(i<2?frontShare:1.-frontShare)*.5*w.traction;
            motor+=std::clamp((wheelSpeeds[i^1]-w.omega)*12.,-145.,145.);
            double brake=w.pressure*(brakeLevel*(i<2?2910.:1860.)+correction);
            if(i>=2)brake+=3100.*parkingLever*parkingLever;
            // Reflected engine drag grows with wheel overspeed on lift-off.
            double overrun=std::max(0.,std::abs(w.omega)-std::abs(u)/radius);
            brake+=(1.-throttle)*(sat(v/2.)*32.+std::min(230.,overrun*5.));
            // Combined-slip tyre. Smooth falloff past the peak. No imposed yaw or lateral velocity.
            const double peak=w.mu*w.fz*std::clamp(1.+.085*(1.-w.fz/5500.),.82,1.1);
            const double winter=sat((.72-w.mu)/.55);
            // Lateral deformation relaxes over rolling distance, including after a slide.
            w.contactAngle=smooth(w.contactAngle,w.fz>0.?w.alpha:0.,dt,denom/(.20+.10*winter));
            const double sx=11.4*w.slip,sy=-(i<2?8.5+3.*winter:10.4+5.6*winter)*w.contactAngle;
            const double demand=std::hypot(sx,sy);
            const double falloff=1.-(1.-road.sliding)*sat((demand-1.55)/3.);
            const double factor=peak*falloff*std::tanh(demand)/std::max(1.e-7,demand);
            w.fx=sx*factor;
            w.fy=sy*factor;
            const double rolling=road.resistance*w.fz*std::tanh(u*2.);
            const double bodyX=c*(w.fx-rolling)-s*w.fy,bodyY=s*(w.fx-rolling)+c*w.fy;
            fx+=bodyX; fy+=bodyY; mz+=bodyY*d-bodyX*b;
            // Implicit damping of tyre reaction at low rolling speeds.
            const double inertia=3.3+std::max(0.,dt*11.4*peak*radius*radius/denom-2.85);
            const double freeOmega=w.omega+dt*(motor-w.fx*radius)/inertia;
            w.omega=std::clamp(approach(freeOmega,0.,dt*brake/inertia),-190.,190.);
            w.spin=std::remainder(w.spin+w.omega*dt,6.28318530718);
            scrub=std::max(scrub,sat((demand-.76)*.53)*sat((std::abs(q)+std::abs(radius*w.omega-u))/3.));
        }
        slipSound=smooth(slipSound,scrub,dt,14.);
        const double ax=fx/mass,ay=fy/mass;
        accel=smooth(accel,ax,dt,23.);lateral=smooth(lateral,ay,dt,23.);
        yaw+=dt*mz/iz;
        const double ct=std::cos(yaw*dt),st=std::sin(yaw*dt);
        double u=speed+ax*dt,w=slide+ay*dt;
        speed=u*ct+w*st;slide=w*ct-u*st;
        if(throttle<.008&&std::hypot(speed,slide)<.055&&std::abs(yaw)<.05){
            speed=slide=yaw=0;
            for(auto& tireWheel:wheels)tireWheel.omega=0;
        }
        a+=yaw*dt;
        x+=(std::cos(a)*speed-std::sin(a)*slide)*dt;
        y+=(std::sin(a)*speed+std::cos(a)*slide)*dt;
    }
    void step(double dt,double pedal,double turn,bool hand,const std::vector<Edge>& edges){
        if(dt<=0)return;
        double px=x,py=y,pa=a;
        controls(dt,std::clamp(pedal,-1.,1.),std::clamp(turn,-1.,1.),hand);
        sampleWheels(dt,edges);
        absActive=tcActive=escActive=false;
        const int steps=std::max(1,int(std::ceil(dt*600.-1.e-8)));
        for(int n=0;n<steps;++n)forces(dt/steps,hand);
        impact=std::max(0.,impact-dt*3.);
        boundary=x<-688||x>319||y<-145||y>183;
        bool hit=boundary;
        const double ca=std::cos(a),sa=std::sin(a);
        for(auto& e:edges)if(!hit&&e.type==0){
            for(double d:{-1.58,-.18,1.17}){
                if(dist2(x+d*ca,y+d*sa,e)<(.945+e.r)*(.945+e.r)){hit=true;break;}
            }
        }
        if(hit){
            impact=std::max(impact,sat(std::hypot(speed,slide)/7.));
            x=px;y=py;a=pa;speed=slide=yaw=load=0;
            for(auto& w:wheels)w.omega=0.;
        }
    }
};
}
