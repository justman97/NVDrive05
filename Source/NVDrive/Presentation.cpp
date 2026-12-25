#include "NVDrive.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWave.h"

void ATankDriver::Pose(float Dt){
    constexpr double Deg=57.29577951308232;
    const auto& S=State;
    SetActorLocationAndRotation(FVector(S.x*100,S.y*100,6.8),FRotator(0,S.a*Deg,0));
    // The chassis and instruments are sprung. Wheel centres follow each contact patch.
    Coach->SetRelativeLocationAndRotation(FVector(0,0,S.heave*100),FRotator(S.pitch*Deg,0,S.roll*Deg));
    for(int32 I=0;I<4;++I){
        const auto& W=S.wheels[I];
        Pieces[I+1]->SetRelativeLocationAndRotation(
            FVector(nv::Car::axle(I)*100,nv::Car::side(I)*100,38.+100.*W.hub),
            FRotator(-W.spin*Deg,I<2?S.frontAngle(I==1)*Deg:0.,0.));
    }
    const FVector ColumnAxis=FVector(-.90432581,0.,.42684287).GetSafeNormal();
    Pieces[5]->SetRelativeRotation(FQuat(ColumnAxis,S.wheelAngle()));
    EyeSway=nv::smooth(EyeSway,S.lateral,Dt,7.);
    EyeDip=nv::smooth(EyeDip,S.accel,Dt,8.);
    Horizon=nv::smooth(Horizon,S.heave,Dt,7.);
    double SlipView=FMath::Clamp(S.beta(),-.35,.35)*nv::sat(S.speed/6.);
    CameraAngle=nv::smooth(CameraAngle,S.a+.52*SlipView+std::clamp(.17*S.yaw,-.095,.095),Dt,5.9);
    if(View==0){
        double Delta=CameraAngle-S.a;
        const double Boom=755.+std::clamp(4.*EyeDip,-22.,18.);
        double Range=Boom;
        for(double D=2.6;D<Boom*.01;D+=.32){
            double X=S.x-D*std::cos(CameraAngle),Y=S.y-D*std::sin(CameraAngle);
            bool Hit=false;
            for(const auto& E:LocalEdges)if(E.type==0&&nv::dist2(X,Y,E)<(E.r+.36)*(E.r+.36)){Hit=true;break;}
            if(Hit){Range=(D-.3)*100;break;}
        }
        ChaseDistance=Range<ChaseDistance?Range:nv::smooth(ChaseDistance,Range,Dt,4.);
        Range=ChaseDistance;
        Lens->SetRelativeLocation(FVector(-Range*std::cos(Delta),-Range*std::sin(Delta),301.+Horizon*65.+EyeDip*.35));
        Lens->SetRelativeRotation(FRotator(-9.45-(755.-Range)*.017-EyeDip*.028,Delta*Deg,S.roll*Deg*.085));
        Lens->SetFieldOfView(71.f+float(std::abs(S.speed)*.105));
    }else{
        const bool Seat=View==1;
        // Move the eye with the seat, retaining a little head isolation at high frequencies.
        const FVector SeatEye=Coach->GetRelativeTransform().TransformPosition(FVector(-40.1,-36.8,154.));
        const FVector Head(-.21*EyeDip,-.27*EyeSway,38.*(Horizon-S.heave));
        double Height=153.2+Horizon*44.+S.heave*56.;
        Lens->SetRelativeLocation(Seat?SeatEye+Head:
            FVector(89.1,0.,Height+S.pitch*88.));
        Lens->SetRelativeRotation(FRotator((Seat?-10.5:-4.5)+S.pitch*Deg*(Seat?.60:.88)+EyeDip*.014,
            Seat?HeadYaw+FMath::Clamp(S.yaw*6.+SlipView*7.,-4.,4.):0.,S.roll*Deg*(Seat?.56:.86)));
        Lens->SetFieldOfView(Seat?90.f:83.f);
    }
}
void ATankDriver::Video(APlayerController* PC){
    static constexpr const TCHAR* Modes[]={TEXT("r.AntiAliasingMethod 1"),TEXT("r.AntiAliasingMethod 2"),
        TEXT("r.AntiAliasingMethod 0"),TEXT("r.AntiAliasingMethod 4")};
    PC->ConsoleCommand(Modes[AAIndex]);
    PC->ConsoleCommand(QualityMode==0?TEXT("r.Streaming.PoolSize 768"):QualityMode==1?TEXT("r.Streaming.PoolSize 1000"):TEXT("r.Streaming.PoolSize 1400"));
    PC->ConsoleCommand(QualityMode==0?TEXT("r.Shadow.DistanceScale 0.62"):TEXT("r.Shadow.DistanceScale 1"));
    PC->ConsoleCommand(QualityMode==2?TEXT("r.SSR.HalfResSceneColor 0"):TEXT("r.SSR.HalfResSceneColor 1"));
    PC->ConsoleCommand(TEXT("r.SecondaryScreenPercentage.GameViewport 100"));
    PC->ConsoleCommand(FString::Printf(TEXT("r.ScreenPercentage %d"),RenderScale()));
    PC->ConsoleCommand(QualityMode==0?TEXT("r.Shadow.MaxResolution 1024"):TEXT("r.Shadow.MaxResolution 2048"));
    PC->ConsoleCommand(QualityMode==0?TEXT("r.SSR.Quality 0"):QualityMode==1?TEXT("r.SSR.Quality 2"):TEXT("r.SSR.Quality 3"));
    PC->ConsoleCommand(QualityMode==0?TEXT("r.AmbientOcclusionLevels 0"):QualityMode==1?TEXT("r.AmbientOcclusionLevels 1"):TEXT("r.AmbientOcclusionLevels 2"));
    PC->ConsoleCommand(QualityMode==0?TEXT("r.Shadow.CSM.MaxCascades 2"):TEXT("r.Shadow.CSM.MaxCascades 3"));
    PC->ConsoleCommand(TEXT("t.MaxFPS 60"));
    InfoLeft=5.f;AppliedVideo=true;FrameDuration=0.;FrameCount=SlowCount=0;
}
void ATankDriver::InitRoadAudio(){
    constexpr const TCHAR* Names[]={TEXT("Roll"),TEXT("Slush"),TEXT("Slip"),TEXT("Wind"),TEXT("Brake"),TEXT("Town")};
    for(auto N:Names){
        auto* W=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Drive/%s.%s"),N,N));
        UAudioComponent* Track=nullptr;
        if(W){
            W->bLooping=true;
            Track=UGameplayStatics::SpawnSound2D(this,W,.0002f,1.f,0.f,nullptr,false,false);
        }
        RoadSounds.Add(Track);
    }
}
void ATankDriver::MixRoadAudio(){
    const double Speed=nv::sat(State.speedKmh()/104.);
    const double Roll=std::sqrt(Speed);
    double Cover=0.,Ice=0.,Travel=0.;
    for(const auto& Tire:State.wheels){
        Ice+=Tire.surface==nv::Surface::Ice?.25:0.;
        Travel+=.25*std::abs(Tire.hubSpeed-State.vz);
        Cover+=.25*(Tire.surface==nv::Surface::Packed?.72:Tire.surface==nv::Surface::Powder?1.:Tire.surface==nv::Surface::Wet?.34:0.);
    }
    const double Spray=nv::sat(Cover*(Roll*.38+State.slipSound*.85));
    const double Texture=1.+.55*nv::sat(Travel*2.);
    const double Gains[]={.41*Roll*Texture*(1.-Cover*.74-Ice*.46),.40*Roll*Cover+.32*Spray,.46*State.slipSound*(1.-.41*Cover-.32*Ice),
        .42*Speed*Speed,.23*State.brakeLevel*Roll*(State.absActive?1.32:1.),.115};
    const double Mix=View==1?.46:.9;
    for(int32 I=0;I<RoadSounds.Num();++I)if(auto* Audio=RoadSounds[I].Get()){
        Audio->SetVolumeMultiplier(float(std::max(.00012,Mix*Gains[I])));
        Audio->SetPitchMultiplier(I==5?1.f:float(.73+Speed*.66+(I==1?.17*Spray:0.)-(I==2?Cover*.23+Ice*.16:0.)));
        Audio->SetLowPassFilterEnabled(View==1);
        Audio->SetLowPassFilterFrequency(1480.f);
        if(!Audio->IsPlaying()&&!Muted&&!Freeze)Audio->Play();
        Audio->SetPaused(Muted||Freeze);
    }
    if(PreviousGear!=State.gear&&!Muted&&!Freeze&&State.speedKmh()>5.){
        if(auto* Shift=LoadObject<USoundWave>(nullptr,TEXT("/Game/Drive/Shift.Shift")))
            UGameplayStatics::PlaySound2D(this,Shift,float(.39*Mix));
    }
    PreviousGear=State.gear;
}
