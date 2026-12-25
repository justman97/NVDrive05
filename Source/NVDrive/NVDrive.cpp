#include "NVDrive.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"
#include "Sound/SoundWave.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, NVDrive, "NVDrive");

ANVMode::ANVMode(){
    DefaultPawnClass=ATankDriver::StaticClass();
    HUDClass=ANVHUD::StaticClass();
}
void ANVMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage){
    Super::InitGame(MapName,Options,ErrorMessage);
    GetWorld()->SpawnActor<APlayerStart>(FVector(0,0,120),FRotator::ZeroRotator);
}
ATankDriver::ATankDriver(){
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Car")));
    Coach=CreateDefaultSubobject<USceneComponent>(TEXT("SuspendedBody"));
    Coach->SetupAttachment(GetRootComponent());
    Lens=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Lens->SetupAttachment(GetRootComponent());
    Lens->bConstrainAspectRatio=false;
}
void ATankDriver::Lighting(){
    AActor* Sky=GetWorld()->SpawnActor<AActor>();
    auto* Air=NewObject<USkyAtmosphereComponent>(Sky);
    Sky->SetRootComponent(Air);
    Air->RegisterComponent();
    auto* Sun=NewObject<UDirectionalLightComponent>(Sky);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-17,58,0));
    WinterSun=Sun;
    Sun->SetAtmosphereSunLight(true);
    Sun->DynamicShadowDistanceMovableLight=14000.f;
    Sun->DynamicShadowCascades=3;
    Sun->RegisterComponent();
    auto* Fog=NewObject<UExponentialHeightFogComponent>(Sky);
    Haze=Fog;
    Fog->RegisterComponent();
    auto* Fill=NewObject<USkyLightComponent>(Sky);
    Fill->SetMobility(EComponentMobility::Movable);
    SkyFill=Fill;
    Fill->RegisterComponent();
}

bool ATankDriver::BuildScene(){
    TArray<uint8> Bytes;
    if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("DriveData/Lenina.bin"))))return false;
    FMemoryReader Data(Bytes);
    int32 Magic=0, Count=0, Sections=0;
    Data<<Magic<<Count<<Sections;
    if(Magic!=0x3144564e||Count<1||Count>50000||Sections<1||Sections>3000)return false;
    float Pivot[6][3]={};
    Data.Serialize(Pivot,sizeof(Pivot));
    static_assert(sizeof(nv::Edge)==24);
    Streets.resize(Count);
    Data.Serialize(Streets.data(),Count*24);
    auto MakeMesh=[](AActor* MeshOwner,USceneComponent* Parent){
        auto* Mesh=NewObject<UProceduralMeshComponent>(MeshOwner);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(Parent) Mesh->SetupAttachment(Parent);
        else MeshOwner->SetRootComponent(Mesh);

        return Mesh;
    };
    for(int32 I=0;I<6;++I){
        auto* M=MakeMesh(this,(I==0||I==5)?Coach.Get():GetRootComponent());
        M->SetRelativeLocation(FVector(Pivot[I][0]-18.6,Pivot[I][1],Pivot[I][2]-(I==5?3.7f:0.f)));
        Pieces.Add(M);
    }
    TMap<int32,UProceduralMeshComponent*> Districts;
    TMap<int32,UMaterialInstanceDynamic*> Surfaces;
    UProceduralMeshComponent* ContactPatch=nullptr;
    constexpr const TCHAR* Names[]={TEXT("M_City"),TEXT("M_Cut"),TEXT("M_Glass")};
    for(int32 S=0;S<Sections;S++){
        int32 P=0,Tile=0,Id=0,Texture=0,Style=0,N=0,K=0;
        float Rough=0,Metal=0,Glow=0,Alpha=0;
        Data<<P<<Tile<<Id<<Texture<<Style<<N<<K<<Rough<<Metal<<Glow<<Alpha;
        if(Data.IsError()||P < -1||P>5||Style<0||Style>2||N<1||K<3||K%3||
            N>2000000||K>6000000||Data.TotalSize()-Data.Tell()<N*44+K*4)return false;
        UProceduralMeshComponent* M=nullptr;
        if(Id==214){
            // Contact layer follows the axles, never the pitched body.
            if(ContactPatch||P!=0)return false;
            ContactPatch=MakeMesh(this,GetRootComponent());
            ContactPatch->SetCastShadow(false);
            ContactPatch->SetRelativeLocation(FVector(-18.6,0.,0.));
            M=ContactPatch;
        }
        else if(P>=0)M=Pieces[P].Get();
        else{
            // Ground decals overlap the road. They should receive, but never cast, shadows.
            bool Ground=Id==0||(Id>=201&&Id<=205)||Id==61||Id==63||(Id>=116&&Id<=120)||Id==220;
            if(Id==215)Tile+=20000;
            if(Ground) Tile+=10000;
            M=Districts.FindRef(Tile);
            if(!M){
                auto* Block=GetWorld()->SpawnActor<AActor>();
                M=MakeMesh(Block,nullptr);
                M->SetCastShadow(!Ground&&Id!=215);
                if(Id==215)M->SetCullDistance(16500.f);
                Districts.Add(Tile,M);
            }
        }
        auto* Mat=Surfaces.FindRef(Id);
        if(!Mat){
            FString Key=Names[Style];
            if(Id==91||Id==95||Id==99)Key=TEXT("M_Leather");
            if(Id==0||Id==208)Key=TEXT("M_Frost");
            if(Id>=201&&Id<=205)Key=FString::Printf(TEXT("M_Road%d"),Id-201);
            if(Id==83)Key=TEXT("M_Paint");
            if(Id==84)Key=TEXT("M_VehicleGlass");
            if(Id==103)Key=TEXT("M_Tyres");
            if(Id==214)Key=TEXT("M_Contact");
            if(Id==215)Key=TEXT("M_Halo");
            if(Id==220)Key=TEXT("M_Sky");
            if((Id>=106&&Id<=108)||Id==127)Key=TEXT("M_Windows");
            if(Id==90||Id==74)Key=TEXT("M_Display");
            auto* Base=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Drive/%s.%s"),*Key,*Key));
            if(Id==84) Alpha=.155f;
            if(Id==91||Id==95||Id==99) Glow=.025f;
            if(Id==83){Rough=.195f;Metal=.29f;}
            if(Id==97||Id==98||Id==207) Glow=1.05f;
            if(Id==90||Id==74)Glow=1.f;
            if(Id==99){Rough=.48f;Metal=0.f;}
            if(Id==91){Rough=.73f;Metal=0.f;}
            if(Id==95||Id==103)Metal=0.f;
            if(Id==95)Rough=.67f;
            int32 Num=Texture<0?999:Texture;
            auto* Map=LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Drive/T%d.T%d"),Num,Num));
            if(!Base||!Map)return false;
            Mat=UMaterialInstanceDynamic::Create(Base,this);
            Mat->SetTextureParameterValue(TEXT("ColorMap"),Map);
            Mat->SetScalarParameterValue(TEXT("Rough"),Rough);
            Mat->SetScalarParameterValue(TEXT("Metal"),Metal);
            Mat->SetScalarParameterValue(TEXT("Glow"),Glow);
            Mat->SetScalarParameterValue(TEXT("Opacity"),Alpha);
            if(Id==8)StreetBulbs=Mat;
            if(Id==46)HallLights=Mat;
            if(Id==215)HaloMat=Mat;
            if(Id==220){
                SkyMat=Mat;
                DaySky=Map;
                EveningSky=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Drive/T221.T221"));
                if(!EveningSky)return false;
            }
            if((Id>=106&&Id<=108)||Id==127)WindowMats.Add(Mat);
            if(Id==74)ClusterMat=Mat;
            if(Id==90)RearMat=Mat;
            if(Id==88){TailMat=Mat;TailMat->SetScalarParameterValue(TEXT("Glow"),.75f);}
            Surfaces.Add(Id,Mat);
        }
        TArray<FVector> Pos,Normals;
        TArray<FVector2D> UV;
        TArray<FColor> Colors;
        TArray<FProcMeshTangent> Tangents;
        Pos.Reserve(N);Normals.Reserve(N);UV.Reserve(N);Colors.Reserve(N);Tangents.Reserve(N);
        for(int32 I=0;I<N;I++){
            float V[11];Data.Serialize(V,sizeof(V));
            Pos.Emplace(V[0],V[1],V[2]);
            // Group corners of the existing 10.91 m Y-lamps by their pole.
            if(Id==8&&FMath::Abs(V[2]-1088.7f)<.1f&&FMath::Abs(V[1]+.06f*V[0])<1050.f){
                bool Found=false;
                for(auto& Pole:Lanterns)if(FMath::Abs(Pole.X-V[0])<100.){
                    Pole.Y=FMath::Min(Pole.Y,double(V[1]));
                    Pole.Z=FMath::Max(Pole.Z,double(V[1]));
                    Found=true;break;
                }
                if(!Found)Lanterns.Emplace(V[0],V[1],V[1]);
            }
            FVector Normal(V[3],V[4],V[5]);
            Normals.Add(Normal);
            FVector Tangent=FVector::CrossProduct(FMath::Abs(Normal.Z)>.9?FVector::RightVector:FVector::UpVector,Normal);
            Tangents.Emplace(Tangent.GetSafeNormal(),false);
            UV.Emplace(V[6],V[7]);
            Colors.Add(FLinearColor(V[8],V[9],V[10],1.f).ToFColor(false));
        }
        TArray<int32> Indices;Indices.SetNumUninitialized(K);
        Data.Serialize(Indices.GetData(),K*4);
        for(auto J:Indices)if(J<0||J>=N)return false;
        if((Id>=201&&Id<=205)||Id==103){
            // Derive the frame from UV gradients, including mirrored islands.
            TArray<FVector> UDir,VDir;
            UDir.Init(FVector::ZeroVector,N);VDir.Init(FVector::ZeroVector,N);
            for(int32 J=0;J<K;J+=3){
                const int32 A=Indices[J],B=Indices[J+1],C=Indices[J+2];
                const FVector2D Q=UV[B]-UV[A],R=UV[C]-UV[A];
                const double Det=Q.X*R.Y-Q.Y*R.X;
                if(FMath::Abs(Det)<1.e-10)continue;
                const FVector E=Pos[B]-Pos[A],F=Pos[C]-Pos[A];
                const FVector Du=((E*R.Y-F*Q.Y)/Det).GetSafeNormal();
                const FVector Dv=((F*Q.X-E*R.X)/Det).GetSafeNormal();
                for(int32 L=0;L<3;L++){
                    UDir[Indices[J+L]]+=Du;
                    VDir[Indices[J+L]]+=Dv;
                }
            }
            for(int32 J=0;J<N;++J){
                const FVector Nz=Normals[J].GetSafeNormal();
                const FVector Tx=(UDir[J]-Nz*FVector::DotProduct(Nz,UDir[J])).GetSafeNormal();
                if(!Tx.IsNearlyZero()){
                    const bool Flip=FVector::DotProduct(FVector::CrossProduct(Nz,Tx),VDir[J])<0.;
                    Tangents[J]=FProcMeshTangent(Tx,Flip);
                }
            }
        }
        int32 Section=M->GetNumSections();
        M->CreateMeshSection(Section,Pos,Indices,Normals,UV,Colors,Tangents,false);
        M->SetMaterial(Section,Mat);
    }
    for(auto& Pair:Districts)Pair.Value->RegisterComponent();
    for(auto& Piece:Pieces)Piece->RegisterComponent();
    if(ContactPatch)ContactPatch->RegisterComponent();
    return !Data.IsError()&&Data.AtEnd();
}

void ATankDriver::ResetAt(int32 Id){
    CheckRoute.running=false;
    if(!CheckMessage.IsEmpty())Freeze=false;
    CheckMessage.Reset();
    int32 Aids=State.assists;
    Trial=nv::BrakeTrial{};
    State=nv::Car{};
    State.assists=Aids;
    HeadYaw=EyeSway=EyeDip=Horizon=0.;
    MirrorClock=GaugeClock=1.;
    if(Id==2){State.x=152;State.y=-15.96;State.a=3.10035;}
    if(Id==3){State.x=-340;State.y=15.1;State.a=3.0714;}
    if(Id==4){State.x=-568;State.y=-17.07;State.a=3.1043;}
    if(Id==5)nv::SnowField::startInPowder(State);
    Snow.reset(State,QualityMode);
    LastX=1.e6;Carry=0;CameraAngle=State.a;ChaseDistance=755;
    SetActorLocationAndRotation(FVector(State.x*100,State.y*100,6.8),FRotator(0,FMath::RadiansToDegrees(State.a),0));
}
void ATankDriver::BeginPlay(){
    Super::BeginPlay();
    ResetAt(1);
    Ready=BuildScene();
    if(!Ready){UE_LOG(LogTemp,Error,TEXT("NVDrive: data or assets unavailable. Run Start.bat."));return;}
    Lighting();
    Ready=InitWinter();
    if(!Ready){UE_LOG(LogTemp,Error,TEXT("NVDrive: M_Spindrift missing. Run Start.bat."));return;}
    InitCabin();
    InitRoadAudio();
    for(int32 I=0;I<12;I++){
        auto* W=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Drive/V8_%d.V8_%d"),I,I));
        UAudioComponent* Audio=nullptr;
        if(W){
            W->bLooping=true;
            Audio=UGameplayStatics::SpawnSound2D(this,W,.0002f,1.f,0.f,nullptr,false,false);
        }
        Motors.Add(Audio);
    }
    if(auto* StartClip=LoadObject<USoundWave>(nullptr,TEXT("/Game/Drive/Ignition.Ignition")))
        UGameplayStatics::PlaySound2D(this,StartClip,.58f);
}
void ATankDriver::UpdateSound(){
    constexpr double R[]={800.,1333.333,2000.,3000.,4000.,5333.333};
    int L=0;
    while(L<4 && State.rpm>R[L+1])++L;
    double Mix=FMath::Clamp((State.rpm-R[L])/(R[L+1]-R[L]),0.,1.);
    double Master=(Muted||Freeze)?0.:(View==1?.36:.63)*FMath::Clamp((Age-1.6)*1.6+State.load,0.,1.);
    for(int32 I=0;I<12;I++)if(auto* Audio=Motors[I].Get()){
        int J=I/2;
        double A=J==L?1-Mix:J==L+1?Mix:0;
        double Volume=Master*(.78+.22*State.load)*(1.-.23*std::sin(3.14159265*State.shiftTime/.29))*std::sqrt(A*(I%2?State.load:1-State.load));
        Audio->SetPitchMultiplier(float(FMath::Clamp(State.rpm/R[J],.55,1.9)));
        Audio->SetVolumeMultiplier(float(std::max(.00012,Volume)));
        Audio->SetLowPassFilterEnabled(View==1);
        Audio->SetLowPassFilterFrequency(1380.f);
        if(!Audio->IsPlaying()&&Volume>.001)Audio->Play();
        Audio->SetPaused(Muted||Freeze);
    }
}

void ATankDriver::Tick(float Dt){
    Super::Tick(Dt);
    APlayerController* PC=Cast<APlayerController>(GetController());
    if(!PC||!Ready)return;
    auto Down=[PC](FKey Key){return int(PC->IsInputKeyDown(Key));};
    auto Tap=[PC](FKey Key){return PC->WasInputKeyJustPressed(Key);};
    const bool TakeOver=Down(EKeys::W)||Down(EKeys::S)||Down(EKeys::A)||Down(EKeys::D)||
        Down(EKeys::SpaceBar)||Down(EKeys::J)||Down(EKeys::L);
    if(CheckRoute.running&&(TakeOver||Tap(EKeys::P)||Tap(EKeys::K)||Tap(EKeys::Q)||
        Tap(EKeys::Z)||Tap(EKeys::B)||Tap(EKeys::V)||Tap(EKeys::C)||Tap(EKeys::N)))CheckRoute.running=false;
    if(Tap(EKeys::G)&&!TakeOver){
        ResetAt(5);
        Freeze=false;
        CheckRoute.start(FPlatformTime::Seconds());
    }
    if(CheckRoute.running)CheckRoute.record(FPlatformTime::Seconds());
    InfoLeft=FMath::Max(0.f,InfoLeft-Dt);
    if(Tap(EKeys::H))ShowDash=!ShowDash;
    if(Tap(EKeys::V)){AAIndex=(AAIndex+1)%4;AppliedVideo=false;}
    if(Tap(EKeys::B)){ScaleIndex=(ScaleIndex+1)%3;AppliedVideo=false;}
    if(Tap(EKeys::Q)){
        QualityMode=(QualityMode+1)%3;ScaleIndex=0;
        AAIndex=QualityMode==2?1:0;AppliedVideo=false;
    }
    if(!AppliedVideo)Video(PC);
    if(Tap(EKeys::N)){SnowVisible=!SnowVisible;InfoLeft=4.f;FrameDuration=0.;FrameCount=SlowCount=0;}
    if(Tap(EKeys::K)){Dusk=!Dusk;ApplyLight();InfoLeft=4.f;FrameDuration=0.;FrameCount=SlowCount=0;}
    if(Tap(EKeys::Z)){
        State.assists=State.nextAssists();
        for(auto& W:State.wheels){W.pressure=1.;W.traction=1.;}
        InfoLeft=4.f;
        if(Trial.index>=0){Trial.start(State,Trial.index);Snow.reset(State,QualityMode);LastX=1.e6;CameraAngle=State.a;}
    }
    if(Tap(EKeys::T)){
        int32 Zone=(Trial.index+1)%5;
        ResetAt(2);
        Trial.start(State,Zone);Snow.reset(State,QualityMode);
        CameraAngle=State.a;
        Freeze=false;
    }
    if(Tap(EKeys::C)){View=(View+1)%3;MirrorClock=GaugeClock=1.;FrameDuration=0.;FrameCount=SlowCount=0;}
    if(Tap(EKeys::M))Muted=!Muted;
    if(Tap(EKeys::P)){Freeze=!Freeze;CheckMessage.Reset();}
    if(Tap(EKeys::F)){PC->ConsoleCommand(TEXT("stat fps"));InfoLeft=5.f;}
    if(Tap(EKeys::R)||Tap(EKeys::One))ResetAt(1);
    if(Tap(EKeys::Two))ResetAt(2);
    if(Tap(EKeys::Three))ResetAt(3);
    if(Tap(EKeys::Four))ResetAt(4);
    if(Tap(EKeys::Five)){ResetAt(5);InfoLeft=4.f;}
    if(Snow.preset!=QualityMode)Snow.reset(State,QualityMode);
    HeadYaw=nv::smooth(HeadYaw,View==1?49.*(Down(EKeys::L)-Down(EKeys::J)):0.,Dt,8.);
    int Throttle=Down(EKeys::W)-Down(EKeys::S);
    int Turn=Down(EKeys::D)-Down(EKeys::A);
    if(Trial.index>=0&&(Throttle||Turn||Down(EKeys::SpaceBar)))Trial.index=-1;
    constexpr double Step=1./120;
    if(!Freeze){Carry+=FMath::Min(Dt,.1f);Age+=Dt;}
    while(Carry>=Step){
        if(std::abs(LastX-State.x)+std::abs(LastY-State.y)>5){
            LocalEdges.clear();LastX=State.x;LastY=State.y;
            for(const auto& E:Streets)
                if(nv::Car::distance(LastX,LastY,E)<(E.r+15)*(E.r+15))LocalEdges.push_back(E);
        }
        if(CheckRoute.running){
            ++CheckRoute.step;
            State.step(Step,1.,nv::DriveCheck::steer(CheckRoute.step),false,LocalEdges);
        }
        else if(Trial.index>=0)Trial.advance(State,Step,LocalEdges);
        else State.step(Step,Throttle,Turn,Down(EKeys::SpaceBar)!=0,LocalEdges);
        Snow.step(State,Step);
        Carry-=Step;
        if(CheckRoute.running&&CheckRoute.step==nv::DriveCheck::ticks){Carry=0.;break;}
    }
    const bool Braking=State.brakeLevel>.1||Down(EKeys::SpaceBar);
    if(TailMat&&BrakeLit!=Braking){
        BrakeLit=Braking;
        TailMat->SetScalarParameterValue(TEXT("Glow"),Braking?4.7f:.75f);
    }
    UpdateSound();
    MixRoadAudio();
    Pose(Freeze?0.f:Dt);
    DrawSnow();
    UpdateStreetLamps();
    RefreshCabin(Dt);
    if(CheckRoute.running&&CheckRoute.step==nv::DriveCheck::ticks){
        CheckRoute.running=false;
        const auto Stats=CheckRoute.summary();
        int32 ScreenW=0,ScreenH=0;
        PC->GetViewportSize(ScreenW,ScreenH);
        const FString FileStem=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir())/
            (TEXT("Drive_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        const FString Report=FString::Printf(
            TEXT("NV06 width=%d height=%d scale=%d preset=%d aa=%d dusk=%d camera=%d snow=%d assists=%d frames=%d meanFPS=%.2f p99ms=%.3f peakMs=%.3f over20ms=%d"),
            ScreenW,ScreenH,RenderScale(),QualityMode,AAIndex,int32(Dusk),View,int32(SnowVisible),
            int32(State.assists),Stats.frames,Stats.meanFps,Stats.p99,Stats.peak,Stats.slow);
        UE_LOG(LogTemp,Display,TEXT("%s"),*Report);
        FFileHelper::SaveStringToFile(Report,*(FileStem+TEXT(".txt")));
        FScreenshotRequest::RequestScreenshot(FileStem+TEXT(".png"),false,false,false);
        CheckMessage=FString::Printf(TEXT("%.1f FPS    P99 %.1f ms    /    P  resume    G  repeat"),Stats.meanFps,Stats.p99);
        Freeze=true;
    }
    if(Age>5.&&!Freeze){
        FrameDuration+=Dt;
        ++FrameCount;
        if(Dt>.020f)++SlowCount;
        if(FrameDuration>=10.){
            int32 FrameW=0,FrameH=0;
            PC->GetViewportSize(FrameW,FrameH);
            UE_LOG(LogTemp,Display,TEXT("NV06 dusk=%d fxQuads=%d viewport=%dx%d scale=%d preset=%d camera=%d meanFPS=%.2f framesOver20ms=%d/%d"),
                int32(Dusk),SnowDrawn,FrameW,FrameH,RenderScale(),QualityMode,View,FrameCount/FrameDuration,SlowCount,FrameCount);
            FrameDuration=0.;FrameCount=SlowCount=0;
        }
    }
}
void ANVHUD::DrawHUD(){
    Super::DrawHUD();
    auto* PC=GetOwningPlayerController();
    auto* Driver=PC?Cast<ATankDriver>(PC->GetPawn()):nullptr;
    if(!Driver||!Canvas)return;
    if(!Driver->Ready){
        DrawText(TEXT("Missing drive assets. Run Start.bat"),FLinearColor::Red,35,55);
        return;
    }
    const auto& S=Driver->State;
    if(FScreenshotRequest::IsScreenshotRequested()&&!Driver->CheckMessage.IsEmpty())return;
    if(Driver->CheckRoute.running||!Driver->CheckMessage.IsEmpty()){
        DrawRect(FLinearColor(.004f,.011f,.023f,.81f),22,20,525,39);
        const FString Status=Driver->CheckRoute.running?
            FString::Printf(TEXT("TEST    %.1f / 10 s      WASD  take control"),Driver->CheckRoute.step/120.):
            Driver->CheckMessage;
        DrawText(Status,FLinearColor::White,35,30);
    }
    if(!Driver->ShowDash)return;
    const float Y=Canvas->SizeY-106.f;
    constexpr const TCHAR* RoadNames[]={TEXT("DRY"),TEXT("WET"),TEXT("PACKED SNOW"),TEXT("DEEP SNOW"),TEXT("ICE")};
    constexpr const TCHAR* Aids[]={TEXT("ABS  TCS  ESC"),TEXT("ABS ONLY"),TEXT("AIDS OFF"),TEXT("ABS  TCS  /  ESC OFF")};
    const FLinearColor Light(.62f,.84f,.99f),Back(.004f,.011f,.023f,.81f),Ice(.20f,.83f,.95f);
    if(Driver->InfoLeft>0.f){
        DrawRect(Back,22,Y-68,505,60);
        DrawText(FString::Printf(TEXT("N  SNOW %s     /     K  %s     /     5  DEEP SNOW"),
            Driver->SnowVisible?TEXT("ON"):TEXT("OFF"),Driver->Dusk?TEXT("TWILIGHT"):TEXT("DAY")),Light,35,Y-61);
        constexpr const TCHAR* Modes[]={TEXT("FXAA"),TEXT("TAA"),TEXT("OFF"),TEXT("TSR")};
        constexpr const TCHAR* Presets[]={TEXT("ECO"),TEXT("BALANCED"),TEXT("HIGH")};
        DrawText(FString::Printf(TEXT("0.6 /   %d x %d   /   Q  %s   /   V  %s   /   B  %d%%"),
            Canvas->SizeX,Canvas->SizeY,Presets[Driver->QualityMode],Modes[Driver->AAIndex],Driver->RenderScale()),
            FLinearColor::White,35,Y-35);
    }
    DrawRect(Back,22,Y,324,84);
    DrawRect(Ice,22,Y,3,84);
    DrawText(FString::Printf(TEXT("%03d km/h    %s%d    %d rpm"),FMath::RoundToInt(S.speedKmh()),
             S.direction<0?TEXT("R"):TEXT("D"),S.gear,int(S.rpm)),FLinearColor::White,38,Y+7,GEngine->GetMediumFont(),1.24f);
    DrawText(FString::Printf(TEXT("%s    /    %s"),RoadNames[int(S.surface)],Aids[S.assists]),
             (S.absActive||S.tcActive||S.escActive)?FLinearColor::Yellow:Light,38,Y+39);
    DrawText(FString::Printf(TEXT("4WD   %d : %d     SLIP   %+.1f deg"),int(S.frontShare*100),100-int(S.frontShare*100),S.beta()*57.29578),Light,38,Y+60);
    const auto& Test=Driver->Trial;
    if(Test.index>=0){
        DrawRect(Back,22,22,550,78);
        DrawText(FString::Printf(TEXT("50 - 0     /     %s     /     %.1f m     %.2f s"),RoadNames[Test.index],Test.metres,Test.seconds),Ice,38,34);
        DrawText(!Test.valid?TEXT("Run interrupted"):Test.stopped?TEXT("T  next     Z  change assists & retry     R  exit"):TEXT("Automatic braking     R  exit"),FLinearColor::White,38,63);
    }else if(S.boundary||S.x<-672||S.x>303||S.y<-130||S.y>168)
        DrawText(TEXT("Edge of map   /   1 - 5  change start"),FLinearColor::Yellow,30,30);
}
