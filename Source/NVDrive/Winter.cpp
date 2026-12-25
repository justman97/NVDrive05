#include "NVDrive.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

bool ATankDriver::InitWinter(){
    auto* SnowMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Drive/M_Spindrift.M_Spindrift"));
    if(!SnowMaterial)return false;
    AActor* Weather=GetWorld()->SpawnActor<AActor>();
    // World-space mesh stays outside the car's mirror exclusion list.
    SnowMesh=NewObject<UProceduralMeshComponent>(Weather);
    Weather->SetRootComponent(SnowMesh.Get());
    SnowMesh->SetMobility(EComponentMobility::Movable);
    SnowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SnowMesh->SetCastShadow(false);
    SnowMesh->SetMaterial(0,SnowMaterial);
    SnowMesh->RegisterComponent();
    auto MakeSpot=[](AActor* Host,float Power,float Radius,float Inner,float Outer,FLinearColor Hue){
        auto* Beam=NewObject<USpotLightComponent>(Host);
        Beam->SetMobility(EComponentMobility::Movable);
        Beam->SetIntensityUnits(ELightUnits::Candelas);
        Beam->SetIntensity(Power);
        Beam->SetLightColor(Hue);
        Beam->SetInnerConeAngle(Inner);
        Beam->SetOuterConeAngle(Outer);
        Beam->SetAttenuationRadius(Radius);
        Beam->SetCastShadows(false);
        Beam->SetVisibility(false);
        return Beam;
    };
    for(int32 Sign:{-1,1}){
        auto* Beam=MakeSpot(this,1450.f,4200.f,5.5f,18.f,FLinearColor(.89f,.94f,1.f));
        Beam->SetupAttachment(Coach.Get());
        Beam->SetRelativeLocationAndRotation(FVector(224.,Sign*64.,88.),FRotator(-3.65,Sign*3.4,0));
        Beam->RegisterComponent();
        LowBeams.Add(Beam);
    }
    for(const auto& Pole:Lanterns){
        if(Pole.Z-Pole.Y<400.)continue;
        auto* Lamp=MakeSpot(Weather,430.f,2210.f,23.f,62.f,FLinearColor(1.f,.55f,.235f));
        Lamp->SetWorldLocationAndRotation(FVector(Pole.X+14.,(Pole.Y+Pole.Z)*.5,1085.),FRotator(-90.,0.,0.));
        Lamp->RegisterComponent();
        StreetPools.Add(Lamp);
    }
    ApplyLight();
    return true;
}

void ATankDriver::ApplyLight(){
    if(SkyMat){
        SkyMat->SetTextureParameterValue(TEXT("ColorMap"),Dusk?EveningSky.Get():DaySky.Get());
        SkyMat->SetScalarParameterValue(TEXT("Glow"),Dusk?.64f:1.55f);
    }
    for(auto& Mat:WindowMats)Mat->SetScalarParameterValue(TEXT("Glow"),Dusk?2.45f:0.f);
    if(HaloMat)HaloMat->SetScalarParameterValue(TEXT("Glow"),Dusk?.64f:0.f);
    if(HallLights)HallLights->SetScalarParameterValue(TEXT("Glow"),Dusk?1.32f:.05f);
    WinterSun->SetWorldRotation(FRotator(Dusk?-6.5:-17.,58.,0.));
    WinterSun->SetIntensity(Dusk?1.12f:4.08f);
    WinterSun->SetLightColor(Dusk?FLinearColor(.69f,.78f,1.f):FLinearColor(1.f,.853f,.709f));
    SkyFill->SetIntensity(Dusk?1.22f:1.12f);
    Haze->SetFogDensity(Dusk?.026f:.016f);
    Haze->SetFogHeightFalloff(.32f);
    Haze->SetFogMaxOpacity(Dusk?.64f:.52f);
    Haze->SetStartDistance(Dusk?5200.f:9700.f);
    Haze->SetFogInscatteringColor(Dusk?FLinearColor(.117f,.178f,.264f):FLinearColor(.48f,.58f,.70f));
    if(StreetBulbs)StreetBulbs->SetScalarParameterValue(TEXT("Glow"),Dusk?5.8f:1.3f);
    for(auto& Beam:LowBeams)Beam->SetVisibility(Dusk);
    SkyFill->RecaptureSky();
    MirrorClock=1.;
}

void ATankDriver::UpdateStreetLamps(){
    const double Limit=QualityMode==0?4300.:QualityMode==1?7100.:9300.;
    for(auto& Lamp:StreetPools){
        const double Distance2=FVector::DistSquaredXY(GetActorLocation(),Lamp->GetComponentLocation());
        const bool Show=Dusk&&Distance2<Limit*Limit;
        if(Show){
            const float Fraction=float(FMath::Clamp((Limit-FMath::Sqrt(Distance2))/1550.,0.,1.));
            const float Power=490.f*Fraction*Fraction*(3.f-2.f*Fraction);
            if(FMath::Abs(Lamp->Intensity-Power)>1.f)Lamp->SetIntensity(Power);
        }
        if(Lamp->IsVisible()!=Show)Lamp->SetVisibility(Show);
    }
}

void ATankDriver::DrawSnow(){
    if(SnowMesh->IsVisible()!=SnowVisible)SnowMesh->SetVisibility(SnowVisible);
    SnowDrawn=0;
    if(!SnowVisible)return;
    const int32 Count=nv::SnowField::cornerCount(QualityMode);
    const bool Rebuild=SnowCorners.Num()!=Count;
    if(Rebuild){
        SnowCorners.SetNumUninitialized(Count);
        SnowUV.SetNumZeroed(Count);
        SnowColor.SetNumZeroed(Count);
    }
    using V=nv::FlakeVector;
    auto Convert=[](FVector A)->V{return {A.X,A.Y,A.Z};};
    const auto Eye=Convert(Lens->GetComponentLocation()*.01);
    int32 At=0;
    Snow.render(State,Eye,Convert(Lens->GetRightVector()),Convert(Lens->GetUpVector()),Dusk,
        [&](nv::SnowField::Kind Sprite,V Mid,V U,V W,V Tint,double Alpha){
            if(At+4>Count)return;
            const double X=.5*(int32(Sprite)&1),Y=.5*(int32(Sprite)>>1);
            const FColor Ink=FLinearColor(float(Tint.x),float(Tint.y),float(Tint.z),float(Alpha)).ToFColor(false);
            for(int32 I=0;I<4;++I){
                const bool RightSide=I==1||I==2,Lower=I>1;
                const V P=Mid+U*(RightSide?1.:-1.)+W*(Lower?-1.:1.);
                SnowCorners[At]=FVector(P.x*100.,P.y*100.,P.z*100.);
                SnowUV[At]=FVector2D(X+(RightSide?.497:.003),Y+(Lower?.497:.003));
                SnowColor[At++]=Ink;
            }
        });
    SnowDrawn=At/4;
    // Unused triangles collapse at the ground, keeping the local bounds tight.
    const FVector Spare(State.x*100.,State.y*100.,0.);
    for(;At<Count;++At){
        SnowCorners[At]=Spare;SnowUV[At]=FVector2D::ZeroVector;SnowColor[At]=FColor::Transparent;
    }
    const TArray<FVector> NoNormals;
    const TArray<FProcMeshTangent> NoTangents;
    if(Rebuild){
        TArray<int32> Idx;
        Idx.Reserve(Count/4*6);
        for(int32 I=0;I<Count;I+=4){
            Idx.Add(I);Idx.Add(I+1);Idx.Add(I+2);Idx.Add(I+2);Idx.Add(I+3);Idx.Add(I);
        }
        SnowMesh->CreateMeshSection(0,SnowCorners,Idx,NoNormals,SnowUV,SnowColor,NoTangents,false);
    }else{
        SnowMesh->UpdateMeshSection(0,SnowCorners,NoNormals,SnowUV,SnowColor,NoTangents);
    }
}
