#pragma once
#include "CoreMinimal.h"
#include "OrraWorld.h"
#include "OrraMoisture.h"
#include "OrraGround.h"
#include "OrraGroundStep.h"
#include "OrraExertion.h"
#include "OrraVaultContext.h"
#include "OrraVaultMotion.h"

enum class EKind : uint8 { Watch, Usher, Crawler, Shade, Drowned, Caller, Mimic, Warden, Choir, Penitent, Sweep, Veil, Plate, Moth, Knell, Gutter, Vale, Widow, Hearse, Paper, Vesper };
enum class EAct : uint8 { Idle, Seek, Wind, Swing, Recover, Stun, Dead };
enum class EShape : uint8 { Arc, Line, Disc, Ring };
enum class EMove : uint8 { Walk, Light, Heavy, Dodge, Block, Parry, Jump, Reel };
struct FOrraEnemy
{
    EKind Kind = EKind::Watch;
    FVector Pos{}, Home{}, Seen{}, Aim{};
    float HP=80, MaxHP=80, Yaw=180, Suspicion=0, Timer=0, Duration=0, Reach=0, Width=0, Radius=1400, HitFlash=0;
    bool Active=false, Alert=false, Parryable=true, Visible=true, Vulnerable=true;
    EAct State=EAct::Idle;
    EShape Shape=EShape::Arc;
    int32 Move=0;
    bool Present=true;
    FVector Echo[3]{};
    bool Boss() const { return Kind >= EKind::Vale; }
    #include "OrraEnemyFields.inl"
};
#include "OrraContact.inl"
struct FOrraAction
{
    EMove Move;
    FVector Pos, Dir;
    float Time;
};
struct FOrraNoise
{
    FVector Pos;
    float Range, Time;
    int64 Serial;
};
struct FOrraHero
{
    FVector Pos{}, Vel{};
    float HP=100, Yaw=0;
    bool Sneak=false, Block=false, Swimming=false, Grounded=true;
};
struct FOrraDeck
{
    FVector Center, Size; // surface center, full size. Slope is dz/dx.
    float Slope=0, CrossSlope=0;
    int32 Gate=0;
};
struct FOrraWall
{
    FBox Bounds;
    int32 Gate=0;
    EOrraBody Finish=EOrraBody::Stone;
    float Grip=1, Stability=1, Water=0;
    FVector SurfaceVelocity{};
};
class FOrraSim
{
public:
    bool Yard=false;
    enum class EDodge : uint8 { Step, Roll, Burst };
    EDodge DodgeStyle=EDodge::Step, QueuedStyle=EDodge::Step;
    float DodgeTime=0, GuardDelay=0, DodgeRange=0, AttackTravel=1;
    FVector DodgeFacing{1,0,0};
    float DodgeFraction(float U) const;
    int32 YardHits=0, YardBlocks=0, YardParries=0, YardAvoids=0;
    int32 Chain=0, Measure=0, BeatsLeft=0;
    float Pressure=0, Opening=0, Settle=0, BeatGlow=0, PoiseTime=0, StringTime=0;
    float FollowBeat=0, GuardBuffer=0, AttackBuffer=0, FootBuffer=0;
    FVector StepIntent{};
    bool LinkOpen() const;
    void LinkBeat(float Amount);
    void YardRhythm(float Dt);
    void LayoutYard();
    void YardStep(const FOrraInput& I,float Dt);
    void YardPartner(float Dt);
    void YardReset();
    #include "OrraTraversal.inl"
    FOrraHero Nell;
    TArray<FOrraEnemy> Enemies;
    TArray<FOrraAction> History;
    TArray<FOrraNoise> Noises;
    TArray<FOrraContact> Contacts;
    int32 ContactSerial=0;
    float BindForce=0;
    void Touch(EOrraBody Body,EOrraBlow Blow,FVector Point,float Force,int Type);
    int64 LastSound=0;
    TArray<FOrraDeck> Decks;
    TArray<FOrraWall> Walls;
    float Time=0;
    void TickAI(float Dt);
    void HitNell(int32 Source, float Damage, float GuardDamage, bool Parryable);
    void Hurt(int32 Index, float Damage, float StunTime=0.f);
    bool Clear(FVector A, FVector B) const; // eye positions
    float Ground(FVector P, float Step=55) const;
    bool Water(FVector P) const;
    bool Wet(FVector P) const; // rain
    float Exposure(FVector P) const; // .2 to 1
    bool Solid(FVector P, float Radius=40) const; // feet
    void Noise(FVector P, float Range);
    void Notice(FString Message, float Seconds=3);
    #include "OrraAIFields.inl"
    #include "OrraPlayerFields.inl"
};
