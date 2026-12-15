#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "OrraSim.h"
#include "OrraDebris.h"
#include "OrraResponse.h"
#include "OrraSpine.h"
#include "OrraAttention.h"
#include "OrraIdleGesture.h"
#include "OrraPresence.h"
#include "OrraFoot.h"
#include "OrraFootTrace.h"
#include "OrraGame.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class URectLightComponent;
class UTexture2D;
class ULightComponent;
class UExponentialHeightFogComponent;
struct FOrraFlex;
struct FOrraStudio;
struct FOrraYardPlayCheck;
namespace OrraGloveMotion { struct FSample; }
struct FOrraHandTrim
{
    float Fist=0, Cup=0, Fan=0, Oppose=0, Clearance=0, Wrap=0, Curl[4]{};
    void Apply(OrraGloveMotion::FSample& Input) const;
};
struct FOrraLimb
{
    UProceduralMeshComponent* Mesh;
    FString Key;
    FVector Pivot;
    TSharedPtr<FOrraFlex> Flex;
};
struct FOrraBead { FVector Last{}; int32 Cycle=-1; };
struct FOrraDrop { FVector Pos,Vel; float Radius,Floor,Age; };
struct FOrraPlant
{
    FVector Anchor{};
    // Last achieved ankle before the shared, purely vertical floor fit.
    FVector AnkleWorld{};
    bool HasAnkle=false;
    FVector SoleOrigin{};
    FVector PlantError{};
    bool Planted=false;
    float Heading=0, Pitch=0;
    float Elapsed=0, Duration=0, StepHeight=0;
    bool Ready=false, Released=false;
    // The pose immediately before a catch, take-off or release. Store
    // parent-relative rotations, independent of the camera or surface.
    FQuat DepartThigh=FQuat::Identity, DepartCalf=FQuat::Identity, DepartShoe=FQuat::Identity;
    bool HaveDeparture=false;
    float EvadeRelease=0;
    // First step from rest. Where this boot stood, where it will land
    // and how far through the step it was on the last frame.
    FVector StartFrom{}, StartLand{};
    float StartHeading=0, LandHeading=0, StartU=0;
    bool Starting=false;
    // The first step has landed and its footprint is not yet registered.
    bool FirstPlant=false;
    // Last step of a walk. Where this boot was and how fast it moved when
    // the path began, the mark it is going to and the time allowed.
    // Velocity is the boot's world velocity on the previous frame.
    FVector HaltFrom{}, HaltSpeed{}, HaltMark{}, Velocity{};
    float HaltClock=0, HaltTime=0, HaltLift=0, HaltHeading=0, HaltPitch=0;
    bool Halting=false, Gathering=false;
};
struct FOrraRig
{
    FOrraFootTrace FootTrace;
    TArray<FOrraLimb> Parts;
    TArray<FOrraBead> Beads;
    TMap<int,UMaterialInstanceDynamic*> Paints;
    FVector Last{}, BodyVelocity{};
    float Gait=0, Soak=0, Grime=0;
    // One while an evasion plays, then down to zero over the settle that
    // follows. The pelvis, the rest pose and the boots wait on it.
    float AfterEvasion=0;
    Orra::FPerformance Motion;
    Orra::FYardSpine Column;
    FOrraAttention Mind;
    FOrraIdleGesture Idle;
    Orra::FPresence Presence;
    FQuat ReviewAngle[4][3]{};
    FVector2D StrideDrive{};
    float ElbowDrive=0, WristDrive=0;
    FOrraPlant Feet[2];
    FOrraFootControl FootControl[2];
    float HeadTrack=0, ChestTrack=0, LookAhead=0, Compression=0, Damper=0;
    float LastHeadYaw=0;
    float GuardDrive=0, StalkDrive=0;
    float BreathPhase=0, Winded=0, LungVolume=0, CollarLift=0;
    // Each resting breath draws its own pace and depth.
    float BreathPace=1, BreathDepth=1;
    FRandomStream BreathDraw{3301};
    float LastHealth=-1.f, CollapseAt=-1.f;
    TArray<FTransform> FinalPoseAtContact;
    float Hem=0, HemVelocity=0, Hair=0, HairVelocity=0, LastHeading=0, Swerve=0;
    bool FirstPose=true;
};
struct FOrraImpact
{
    FVector Origin, Travel;
    float Time, Spread;
    EKind Kind;
    int32 Seed;
};
UCLASS()
class AOrraMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AOrraMode();
};

UCLASS()
class AOrraPawn : public APawn
{
    GENERATED_BODY()
public:
    AOrraPawn();
    void BeginPlay() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Tick(float DeltaSeconds) override;
    void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    FOrraSim Sim;
    void YardTick(const FOrraInput& Input, float Dt);
    void YardFilm();
    bool ProjectYardHair(const FString& Folder,int32 FrameIndex,float Dt);
    void PresentFrame(float Dt,bool Render);
    float YardRemainder=0;
    // The live camera and mesh share the same two physics samples.
    FVector PreviousRoot{};
    FVector PresentationRoot() const;
    float PreviousGait=0, PreviousYaw=0, PreviousClock=0;
    bool YardSampleValid=false, YardClose=false, YardContext=false, YardPerformance=false;
    Orra::FResponse YardZoom;
    float YardFraming=0, YardLensShift=0;
    FOrraInput YardPending{};
    int32 YardFrame=-1;
    bool YardCourse=false;
    Orra::FTrunkPose BodyTrim;
    UFUNCTION(Exec)
    void NellPose(FName Segment, float Bend, float Turn, float Tilt);
    FVector FingerTrim[2][5]{};
    FOrraHandTrim HandTrim[2];
    double GloveFrame=0, TurnFrame=0;
    float StationView=0;
    FVector BeltOffset{}, BeltSpeed{};
    float BeltYaw=0;
    bool BeltHistory=false;
    FVector BodyPins[5]{};
    FVector StageOrigin=FVector::ZeroVector;
    FQuat BodyAxes[5]{};
    UFUNCTION(Exec)
    void NellGrip(int32 Hand,float Fist,float Cup,float Fan,float Oppose,float ThumbClearance,float ThumbWrap);
    UFUNCTION(Exec)
    void NellCurl(int32 Hand,int32 Digit,float Curl);
    UFUNCTION(Exec)
    void NellFinger(int32 Hand, int32 Digit, float Base, float Middle, float Tip);
    bool YardRecord=false, YardJoints=false, YardRunStudy=false;
    TSharedPtr<FOrraYardPlayCheck> YardPlayCheck;
    TArray<TPair<FString,TWeakObjectPtr<ULightComponent>>> ReviewLights;
    // Final posed joint centres, before camera projection. Left arm, right
    // arm, left leg, right leg. Index 0 is the shoulder or hip.
    FVector YardChain[4][3]{};
    FVector YardBack[26]{};
    double YardFlexion[2]{};
    // The horizontal sightline must clear a 95 cm beam with a 14 cm
    // camera radius even when the player stops immediately against it.
    static constexpr float YardAimHeight=112.f;
    Orra::FResponse YardHeight;
    float Yaw=0, Pitch=-15, Zoom=445, Sensitivity=1;
    bool Help=false, Map=false, Pad=false, Hints=true, Cinematic=false;
    bool Started=false, Preview=false;
    FVector Eye{};
    FRotator Look{};
    int32 ViewIndex=-1;
    int32 TourFrame=0;
    void InitArt();
    void DrawWorld(float Dt);
    void HoldStrands();
    void UpdateView(float Dt);
    void PreviewScene(int32 Id);
    void SelfTest();
    void Atmosphere(float Dt);
    float BedLeft=0, BellLeft=0;
    int32 BellCount=0, PriorPall=0;
    TArray<EAct> PriorActs;
    void Sound(float PitchHz, float Seconds,float Gain,bool Bell=false);
    FOrraDebris Debris;
    TArray<FOrraDrop> Runoff;
    TArray<FOrraRig> Rigs;
    TArray<FOrraImpact> Impacts;
    TArray<TPair<UProceduralMeshComponent*,int32>> Gates;
    TArray<UProceduralMeshComponent*> Markers;
    UProceduralMeshComponent* PallMesh=nullptr;
    UProceduralMeshComponent* Effects=nullptr;
    UProceduralMeshComponent* Vapor=nullptr;
    UProceduralMeshComponent* Shadows=nullptr;
    bool FullWarnings=false;
    UPointLightComponent* ThreatLamp=nullptr;
    UPointLightComponent* ContactLamp=nullptr;
    UPointLightComponent* Glow=nullptr;
    UPROPERTY(Transient)
    TObjectPtr<class UOpenColorIODisplayExtensionWrapper> NightDisplay;
    bool DisplayReady=false;
    void SetNightDisplay();
    URectLightComponent* WindowKey=nullptr;
    URectLightComponent* WindowRim=nullptr;
    URectLightComponent* EyeLight=nullptr;
    TArray<UPointLightComponent*> PracticalLights;
    FVector EyePlane[2]{};
    FVector EyePlaneRoot{};
    bool PortraitShot=false;
    float PortraitMix=0;
    UExponentialHeightFogComponent* CityFog=nullptr;
    float LastBank=-1,LastIce=-1;
    FVector PrecipitationDrift{};
    FVector PallLocation{}, PallVelocity{};
    bool ImpactCamera=true;
    float CameraDrive=0, CameraClearance=1;
    Orra::FResponse CameraDrop,CameraRange;
    bool Study=false, Remix=false, NellStudy=false, PortraitTake=false;
    bool FaceStudy=false;
    FString TakeFolder() const;
    int32 MotionFrame=-1000;
    TArray<float> Mix;
    TSharedPtr<FOrraStudio> Studio;
    int32 LastContact=0;
    void Rehearse();
    UProceduralMeshComponent* CanalSurface=nullptr;
    TArray<FVector> CanalPoints, CanalNormals;
    TArray<FColor> CanalColors;
    float LastWave=-1;
    int32 PriorImpactId=0;
    float PriorLanding=0, PriorStep=0, PriorStrike=0, PriorDash=0, PriorHook=0, PriorDrive=0, ScuffLeft=0;
    bool PriorContact=false, PriorSwim=false, PriorBlock=false;
};
UCLASS()
class AOrraHUD : public AHUD
{
    GENERATED_BODY()
public:
    void DrawHUD() override;
};
