#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "Trials.h"
#include "Snow.h"
#include "DriveCheck.h"
#include "NVDrive.generated.h"

class UCameraComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class USkyLightComponent;
class USpotLightComponent;
class UAudioComponent;
class UTextureRenderTarget2D;
class UTexture2D;
class USceneCaptureComponent2D;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

UCLASS()
class ANVMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ANVMode();
    virtual void InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage) override;
};

UCLASS()
class ANVHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class ATankDriver : public APawn
{
    GENERATED_BODY()
public:
    ATankDriver();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    nv::Car State;
    nv::BrakeTrial Trial;
    nv::DriveCheck CheckRoute;
    FString CheckMessage;
    bool Ready=false;
    int32 QualityMode=1;
    int32 View=0, AAIndex=0, ScaleIndex=0;
    float InfoLeft=0.f;
    bool ShowDash=true, Dusk=false, SnowVisible=true;
    int32 SnowDrawn=0;
    int32 RenderScale() const { return ScaleIndex==0?100:ScaleIndex==1?120:85; }
private:
    UPROPERTY() TObjectPtr<UCameraComponent> Lens;
    UPROPERTY() TObjectPtr<USceneComponent> Coach;
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> RearCapture;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> ClusterTarget;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> RearTarget;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ClusterMat;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RearMat;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TailMat;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> WinterSun;
    UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
    UPROPERTY() TObjectPtr<USkyLightComponent> SkyFill;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> SnowMesh;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StreetBulbs;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SkyMat;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HaloMat;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HallLights;
    UPROPERTY() TObjectPtr<UTexture2D> DaySky;
    UPROPERTY() TObjectPtr<UTexture2D> EveningSky;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> WindowMats;
    UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> LowBeams;
    UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> StreetPools;
    TArray<FVector> Lanterns, SnowCorners;
    TArray<FVector2D> SnowUV;
    TArray<FColor> SnowColor;
    nv::SnowField Snow;
    bool InitWinter();
    void ApplyLight();
    void DrawSnow();
    void UpdateStreetLamps();
    double FrameDuration=0.;
    int32 FrameCount=0,SlowCount=0;
    bool BrakeLit=false;
    UPROPERTY() TArray<TObjectPtr<UAudioComponent>> RoadSounds;
    double HeadYaw=0.,MirrorClock=1.,GaugeClock=1.,EyeSway=0.,EyeDip=0.,Horizon=0.;
    int32 PreviousGear=1;
    void InitCabin();
    void RefreshCabin(float Dt);
    void DrawCluster();
    void InitRoadAudio();
    void MixRoadAudio();
    void Pose(float Dt);
    void Video(APlayerController* PC);
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Pieces;
    UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Motors;
    std::vector<nv::Edge> Streets, LocalEdges;
    double Carry=0, Age=0, LastX=1e6,LastY=1e6, CameraAngle=0, ChaseDistance=755;
    bool AppliedVideo=false;
    bool Muted=false, Freeze=false;
    void ResetAt(int32 Id);
    bool BuildScene();
    void Lighting();
    void UpdateSound();
};
