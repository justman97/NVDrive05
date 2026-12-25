#include "NVDrive.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"

void ATankDriver::InitCabin(){
    if(!ClusterMat||!RearMat)return;
    auto Screen=[this](int32 W,int32 H){
        UTextureRenderTarget2D* Target=NewObject<UTextureRenderTarget2D>(this);
        Target->RenderTargetFormat=RTF_RGBA8_SRGB;
        Target->ClearColor=FLinearColor(.004f,.009f,.018f);
        Target->InitAutoFormat(W,H);
        Target->UpdateResourceImmediate(true);
        return Target;
    };
    ClusterTarget=Screen(768,296);
    ClusterMat->SetTextureParameterValue(TEXT("ColorMap"),ClusterTarget.Get());
    RearTarget=Screen(800,320);
    RearMat->SetTextureParameterValue(TEXT("ColorMap"),RearTarget.Get());
    // Single wide capture. Each physical mirror has a separate UV crop.
    RearCapture=NewObject<USceneCaptureComponent2D>(this);
    RearCapture->SetupAttachment(Coach.Get());
    RearCapture->SetRelativeLocation(FVector(-192.,0.,156.));
    RearCapture->SetRelativeRotation(FRotator(-4.,180.,0.));
    RearCapture->TextureTarget=RearTarget.Get();
    RearCapture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    RearCapture->FOVAngle=105.f;
    RearCapture->bCaptureEveryFrame=false;
    RearCapture->bCaptureOnMovement=false;
    RearCapture->ShowFlags.SetMotionBlur(false);
    RearCapture->ShowFlags.SetDynamicShadows(false);
    RearCapture->ShowFlags.SetAmbientOcclusion(false);
    RearCapture->HideActorComponents(this);
    RearCapture->RegisterComponent();
    DrawCluster();
}
void ATankDriver::RefreshCabin(float Dt){
    if(!RearCapture||View!=1||Freeze)return;
    GaugeClock+=Dt;
    MirrorClock+=Dt;
    if(GaugeClock>=1./24.){DrawCluster();GaugeClock=std::fmod(GaugeClock,1./24.);}
    const double Hz=QualityMode==0?10.:QualityMode==1?16.:24.;
    if(MirrorClock>=1./Hz){
        RearCapture->MaxViewDistanceOverride=QualityMode==0?8000.f:QualityMode==1?14500.f:22000.f;
        RearCapture->CaptureScene();
        MirrorClock=std::fmod(MirrorClock,1./Hz);
    }
}
void ATankDriver::DrawCluster(){
    if(!ClusterTarget)return;
    UCanvas* Panel=nullptr;
    FVector2D Size;
    FDrawToRenderTargetContext Context;
    UKismetRenderingLibrary::ClearRenderTarget2D(this,ClusterTarget.Get(),FLinearColor(.004f,.008f,.016f));
    UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this,ClusterTarget.Get(),Panel,Size,Context);
    if(Panel){
        const FLinearColor White(.89f,.96f,1.f),Blue(.048f,.63f,.93f),Dim(.086f,.154f,.21f),Orange(1.f,.24f,.045f);
        auto Label=[Panel](const FString& Str,double X,double Y,double FontSize,FLinearColor Ink){
            Panel->K2_DrawText(GEngine->GetMediumFont(),Str,FVector2D(X,Y),FVector2D(FontSize,FontSize),
                Ink,0.f,FLinearColor::Transparent,FVector2D::ZeroVector,true,true,false,FLinearColor::Black);
        };
        auto Dial=[&](double X,double Amount,bool Tach){
            const FVector2D O(X,149.);
            for(int32 I=0;I<=48;++I){
                double Phi=2.27+4.885*I/48.;
                FVector2D D(std::cos(Phi),std::sin(Phi));
                auto Ink=I>39&&Tach?Orange:I<=Amount*48.?Blue:Dim;
                Panel->K2_DrawLine(O+D*(I%4?109.:99.),O+D*121.,I%4?4.f:6.f,Ink);
            }
            double Phi=2.27+4.885*FMath::Clamp(Amount,0.,1.);
            FVector2D Pointer(std::cos(Phi),std::sin(Phi));
            Panel->K2_DrawLine(O+Pointer*81.,O+Pointer*128.,5.f,White);
        };
        Dial(144.,State.rpm/6500.,true);
        Dial(624.,State.speedKmh()/180.,false);
        Label(FString::Printf(TEXT("%.1f"),State.rpm*.001),144,141,3.8,White);
        Label(TEXT("x1000"),144,194,1.52,Blue);
        Label(FString::FromInt(FMath::RoundToInt(State.speedKmh())),624,141,3.8,White);
        Label(TEXT("km/h"),624,194,1.52,Blue);
        Label(FString::Printf(TEXT("%s%d"),State.direction<0?TEXT("R"):TEXT("D"),State.gear),384,98,1.8,Blue);
        Label(FString::FromInt(FMath::RoundToInt(State.speedKmh())),384,168,4.3,White);
        const TCHAR* Aid=State.absActive?TEXT("ABS"):State.escActive?TEXT("ESC"):State.tcActive?TEXT("TCS"):TEXT("km/h");
        Label(Aid,384,217,1.50,State.absActive||State.escActive||State.tcActive?Orange:White);
        Label(State.assists==0?TEXT("4WD"):State.assists==3?TEXT("ESC OFF"):State.assists==1?TEXT("ABS ONLY"):TEXT("AIDS OFF"),384,253,1.65,
              State.assists==0?Blue:Orange);
    }
    UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this,Context);
}
