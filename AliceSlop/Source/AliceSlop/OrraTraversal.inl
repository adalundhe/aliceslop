// Yard motion state. Pos is the standing-equivalent sole point, Grip is in world cm.
enum class ETraverse : uint8 { Free, Catch, Hang, Climb, Descend, Vault, Mount, Ladder, Dismount };
struct FRail
{
    FVector Bottom, Inward;
    float Height;
};
TArray<FRail> Ladders;
ETraverse Traverse=ETraverse::Free;
// The buckler normally rides on the forearm. Gripping it reserves the left palm.
bool YardSwordHeld=true, YardShieldHeld=false;
FVector Grip{}, Inward{}, TraverseStart{}, TraverseEnd{};
FVector GroundDrive{}, TransferEntry{};
Orra::FGroundRecruitment SupportForce;
float FacingRate=0, TransferExit=0;
float TraverseT=0, TraverseDuration=0, TraverseYaw=0, HangHeight=180;
float RailStep=0, RailSpeed=0, ShimmyDistance=0, SlideSpeed=0;
int32 RailIndex=-1, GripWall=-1;
bool VaultOver=false, ClimbArmed=false, VaultArrival=false, WallSpring=false;
float VaultDrive=0, StandFromLedge=0;
Orra::FVaultContext VaultSample{};
Orra::FVaultPlan VaultPlan{};
int32 FreeSweeps=0;
enum class ESupport : uint8 { None, Assess, Load, Plant, Clear, Receive, Recover, Blocked };
ESupport SupportPhase=ESupport::None;
int32 PreviewWall=-1;
FVector LastTravel{},TurnBasis{};
float SinceTurn=2, PlanAge=2, SurfaceFilm=0, BootWater=0, ExitBrake=0;
bool SideVault() const { return VaultOver && VaultPlan.Move==Orra::EVaultMove::Sweep; }
bool TuckVault() const { return VaultOver && VaultPlan.Move==Orra::EVaultMove::Tuck; }
bool FastVault() const { return SideVault() || TuckVault(); }
FVector VaultWristWorld(bool IsLeft) const
{
    const double Depth=SideVault()?15.:TuckVault()?17.:12.;
    const double Span=SideVault()?29.:TuckVault()?27.:24.;
    const FVector Across(-Inward.Y,Inward.X,0.);
    return Grip+Inward*FMath::Min(Depth,double(VaultSample.Depth)-3.)+
        Across*(IsLeft?-Span:Span)+FVector(0.,0.,5.4);
}
// Drive wrist IK and the Blender finger controls from the same hand-specific
// support window. The free arm and the flight after release carry no load.
float PalmLoad(bool IsLeft) const
{
    if(DashRollTime>=0.f)return IsLeft?FMath::SmoothStep(.10f,.21f,DashRollTime)*(1.f-FMath::SmoothStep(.27f,.33f,DashRollTime)):0.f;
    if(Traverse!=ETraverse::Vault)return Attached()?1.f:0.f;
    auto Hold=[](float T,float Start,float Lock,float Push,float End)
    {
        return FMath::SmoothStep(Start,Lock,T)*(1.f-FMath::SmoothStep(Push,End,T));
    };
    if(TuckVault())return Hold(TraverseT-(IsLeft?0.f:.012f),.008f,.177f,.352f,.56f);
    if(IsLeft!=VaultPlan.LeftHand)return 0.f;
    if(SideVault())return Hold(TraverseT,.008f,.156f,.536f,.747f);
    return Hold(TraverseT,.015f,.158f,.345f,.525f);
}
FVector WallSight{}, WallFace{};
float ReachLead=0;
float HangLook=0, HangLag=0, HangVelocity=0;
static constexpr float FootSearch=.42f, WallPress=1.56f;
float WallSupportTime(float T) const
{
    return Traverse==ETraverse::Climb && RailIndex<0?T*(FootSearch+WallPress):0;
}
float PressPhase(float T) const
{
    if(Traverse!=ETraverse::Climb || RailIndex>=0)return T;
    return FMath::Clamp((WallSupportTime(T)-FootSearch)/WallPress,0.f,1.f);
}
static constexpr float YardLanding=.43f, YardGravity=1360.f;
float LandingIn=1.f;
float LandingBoot=0.f;
// Carry a travelling arrival through compression even as the player brakes.
float StrideArrival=0.f;
static constexpr float YardGuardLift=.075f, YardGuardActive=.185f;
static constexpr float YardGather=.77f, YardRunningSupport=.23f;
float SpringLeft=0, SpringTime=0;
float StrideCrouch=0;
// An unhurried walk keeps that character until the boots are still, so
// releasing a sprint still stops hard. StartBoot is the boot taking the
// first step from rest, +1 left and -1 right, until it lands. StartGait is
// the stride phase that step began at. StillFor counts rest on the ground.
bool Strolling=false;
float StartBoot=0, StartGait=0, StillFor=1;
// Stride phase still owed after a short first step, in radians.
float GaitDebt=0;
// Fraction of the first step from rest completed by this boot, or -1.
float FirstStep(float Boot,float Arc) const
{
    if(StartBoot==0.f || Boot!=StartBoot)return -1.f;
    return FMath::Clamp((Gait-StartGait)/FMath::Max(.05f,PI-Arc-Orra::StartStance),0.f,1.f);
}
float JumpRequest=0, GraceLeft=0, ReleaseTime=0;
// The support step can outlast a key tap. Keep its intended direction
// until push-off and the actual takeoff velocity through flight.
FVector JumpIntent{}, LaunchPlanar{}, JumpArrival{};
// Incoming momentum at the request, before the last push builds speed.
float RestLaunch=0.f;
float RunningLead=0.f;
// Captured on a paid, grounded forward burst. Remains valid through
// absorption even if the player releases the button before toe-off.
bool DashJump=false, DashRun=false;
bool SharedMotion() const
{
    return Yard || Dash>0 || DashRun || DashJump || DashRollTime>=0.f || SpringTime>0;
}
static constexpr float RollDuration=.70f;
float DashRollTime=-1.f;
FVector DashRollStart{};
float YardAmbientC=18.f, SkinFlush=0.f;
Orra::FExertion Effort;
// Every simulation actuator owns a motor history and a local fatigue
// history. Lazy allocation avoids a large fixed stack per test scene.
struct FPathLoad
{
    Orra::FMotorUnit Motor;
    Orra::FLocalFatigue Local;
};
static constexpr int LimbCount=UE_ARRAY_COUNT(OrraTissue::Limb)*2;
static constexpr int AxialCount=UE_ARRAY_COUNT(OrraTissue::Axial);
static constexpr int PathCount=LimbCount+AxialCount+UE_ARRAY_COUNT(OrraTissue::Wall)*2;
TArray<FPathLoad> MuscleWork;
void UpdateEffort(float Dt);
float LocalLoad(int Path) const {return MuscleWork.IsValidIndex(Path)?MuscleWork[Path].Local.Load:0.f;}
float PathCapacity(int Path) const
{
    return (1.f-LocalLoad(Path))*Effort.CentralDrive()*(1.f-.065f*Effort.Cold());
}
float GripCapacity() const
{
    const int Pair=2*OrraMuscle::Forearm;
    return FMath::Min(PathCapacity(Pair),PathCapacity(Pair+1));
}
float GripDemand(bool Ladder) const
{
    // Share body and carried load between hands. A ladder also supports
    // both boots. The internal force to hand-force ratio is estimated.
    const auto& Pair=OrraTissue::Limb[OrraMuscle::Forearm];
    const double Kg=OrraTissue::BodyKg+OrraTissue::CarriedKg+Fabric.WaterKg();
    return float(Kg*9.81*(Ladder?.38:1.)/(.49*(Pair[0].PeakN+Pair[1].PeakN)));
}
// The Yard's grip model still distributes support equally.
float SupportDemand(bool Ladder,bool /*IsLeft*/) const {return GripDemand(Ladder);}
float LegDrive() const
{
    float Weakest=1.f;
    for(int Group:{OrraMuscle::Calf,OrraMuscle::Vastus,OrraMuscle::GluteMax})
        Weakest=FMath::Min(Weakest,FMath::Min(PathCapacity(2*Group),PathCapacity(2*Group+1)));
    return FMath::SmoothStep(.16f,.94f,Weakest);
}
float SprintFraction() const {return Effort.SprintScale()*LegDrive();}
float JumpFraction() const {return Effort.JumpScale()*FMath::Sqrt(LegDrive());}
float BurstSpeed() const {return (Orra::YardWalkSpeed+(705.f-Orra::YardWalkSpeed)*SprintFraction())*
    (1.f-.12f*Effort.Legs-.09f*Effort.Cold()-.085f*Fabric.Load());}
FVector DashDrive{};
FOrraMoisture Fabric;
// Drape & gait share these channels. +Twist carries the front fold to Nell's right.
float HemOpen=0, HemTension=0, HemGather=0, HemTwist=0;
// Relative displacement, absolute velocity. Centimetres, degrees and seconds.
FVector HemOffset{}, HemVelocity{};
float HemYawLag=0, HemAngularRate=0, HemOpenRate=0, HemGatherRate=0;
bool Attached() const { return Traverse!=ETraverse::Free; }
bool YardBlocked(FVector Foot,float Radius=28.f,float Height=176.f) const;
void YardTravel(const FOrraInput& I,float Dt);
void YardMove(const FOrraInput& I,float Dt);
