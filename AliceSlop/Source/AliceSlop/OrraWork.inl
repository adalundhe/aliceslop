// The same fibre mix weights recruitment during play and the force available
// at a stationary restart. Path order is paired limbs, axial paths, paired wall.
static float OrraFastShare(int Path)
{
    constexpr int FirstAxial=2*UE_ARRAY_COUNT(OrraTissue::Limb);
    constexpr int FirstWall=FirstAxial+UE_ARRAY_COUNT(OrraTissue::Axial);
    if(Path>=FirstWall)return .32f;
    if(Path>=FirstAxial)return OrraMuscle::Axial[Path-FirstAxial].Group/2==4?.26f:.39f;
    switch(Path/2)
    {
        case OrraMuscle::GluteMax:return .54f;
        case OrraMuscle::Vastus: case OrraMuscle::RectusFemoris:
        case OrraMuscle::Triceps: case OrraMuscle::Pectoral:return .56f;
        case OrraMuscle::Calf:return .36f;
        case OrraMuscle::Hamstring:return .57f;
        case OrraMuscle::Fibularis: case OrraMuscle::TibPosterior:return .32f;
        case OrraMuscle::SCM:return .30f;
        default:return .46f;
    }
}

// The 120 Hz movement solver, not the render thread, owns endurance.
// Each path uses its exported tissue properties and delayed 240 Hz motor.
// Outside the stance solve, lengths and recruitment are estimates from
// support, movement phase and effort. See ExertionReferences.md.
void FOrraSim::UpdateEffort(float Dt)
{
    if(MuscleWork.IsEmpty())MuscleWork.SetNum(PathCount);
    const float Speed=float(Nell.Vel.Size2D());
    const auto Unit=[](float X){return FMath::Clamp(X,0.f,1.f);};
    const bool Air=!Nell.Grounded && !Attached();
    const bool Vaulting=Traverse==ETraverse::Vault || Mantle;
    const bool Suspended=(Attached() || HookLeft>0) && !Vaulting;
    const bool Rolling=DashRollTime>=0.f || (Dash>0 && DodgeStyle==EDodge::Roll);
    const float Align=LastTravel.IsNearlyZero()?0.f:Unit(float(LastTravel|Nell.Vel.GetSafeNormal2D()));
    const float Pace=Unit(Speed/700.f);
    const float Locomotion=(Nell.Grounded || Nell.Swimming) && !Rolling?Pace:0.f;
    const float TurnLoad=Unit(FMath::Abs(FacingRate)/440.f+.6f*(1.f-Align)*Locomotion);
    const float Load=SpringLeft>0?FMath::Sin(PI*(1.f-SpringLeft/SpringTime)*.76f):0.f;
    const float CatchLoad=Landing>0?Unit(LandingSpeed/530.f)*FMath::Square(Landing/(SharedMotion()?YardLanding:.25f)):0.f;
    const float Leap=Air && SpringTime>0?Unit(1.f-FMath::Abs(float(Nell.Vel.Z))/540.f):0.f;
    const float Tuck=Leap*(DashJump?1.f:.52f);
    const float Climbing=Suspended?Unit(.15f+FMath::Abs(RailSpeed)/165.f+
        FMath::Abs(SlideSpeed)/110.f+float(Nell.Vel.Size())/220.f):0.f;
    const float Action=Strike>0 && StrikeTime>0?FMath::Sin(PI*Strike/StrikeTime):0.f;
    const float Brace=Unit(float(Nell.Block)*.35f+(Parry>0?.51f:0.f)+float(Stun>0)*.45f);
    const float Evade=Dash>0 && !DashRun?FMath::Sin(PI*Dash/FMath::Max(.01f,DodgeTime)):0.f;
    const float Bend=Unit(Load+.88f*CatchLoad+.36f*float(Nell.Sneak)+.8f*Tuck+.62f*float(Rolling));
    const float Haul=Unit(.64f*Climbing+.72f*float(Vaulting)+.71f*float(Rolling));
    const float Stabilize=Unit(.32f*TurnLoad+.53f*Haul+.41f*Action+.34f*Brace+
        .43f*Evade+.25f*Locomotion+.36f*Bend+.12f*float(Air));
    Effort.Exposure(Dt,Nell.Swimming?1.f:FMath::Max3(SurfaceFilm,Fabric.Load(),.42f*BootWater),YardAmbientC);
    // Maintaining posture and quiet tidal breathing are the resting
    // reference. They still excite the motor without accruing a work debt.
    const float BreathingWork=FMath::SmoothStep(.14f,.95f,Effort.Breath);
    float Fatigue[3]{},Work[3]{},Mass[3]{};
    using JointType=Orra::EFatigueJoint;
    auto Recruit=[&](int Path,int Region,const OrraTissue::FUnit& Tissue,float Activity,
                     float Excursion,JointType Joint=JointType::Trunk,const Orra::FMotorUnit* Support=nullptr)
    {
        auto& UnitState=MuscleWork[Path];
        auto& Motor=UnitState.Motor;
        const double Ratio=1.+.085*Excursion*Tissue.OptimalM/(Tissue.OptimalM+Tissue.SlackM);
        if(!Motor.Ready)Motor.Advance(Tissue,0.,1.,0.,true);
        Motor.Advance(Tissue,Unit(Activity),Ratio,Dt,false,PathCapacity(Path));
        const auto& Source=Support && Support->Force>Motor.Force?*Support:Motor;
        const float Force=Unit(float(Source.Force/Tissue.PeakN));
        // Keep requested load independent of delivered force as capacity falls.
        const float Tone=Path>=LimbCount && Path<LimbCount+AxialCount?.044f:Region==1?.035f:0.f;
        const float Extra=Unit(Activity-Tone);
        const float Request=Support?FMath::Max(Extra,float(Support->Activation)):Extra;
        UnitState.Local.Step(Dt,Request,Force,float(Source.FibreRate),OrraFastShare(Path),Effort,Joint);
        const float Kg=float(Tissue.MuscleKg);
        Fatigue[Region]+=Kg*UnitState.Local.Load;
        Work[Region]+=Kg*Unit(.6f*float(Source.Activation)+.4f*Force-Tone-.003f);
        Mass[Region]+=Kg;
    };
    for(int Side=0;Side<2;++Side)
    {
        const float Sign=Side?1.f:-1.f;
        const float Swing=Sign*FMath::Sin(Gait);
        const float Support=Unit(.52f+.48f*Sign*FMath::Cos(Gait));
        const float Push=Unit(Locomotion*(.37f+.63f*Support)+Load+.85f*CatchLoad+
            .42f*Climbing+.54f*Evade+.34f*Action+.19f*float(Nell.Sneak));
        const float Lift=Unit(.9f*Tuck+.47f*Climbing+.56f*float(Vaulting)+.55f*float(Rolling)+
            Locomotion*(.15f+.67f*(1-Support)));
        const float Balance=Unit(TurnLoad*(.58f+Sign*.2f)+.4f*Push+.28f*Lift+.42f*Evade);
        const float PalmDemand=Suspended?Unit(SupportDemand(Traverse==ETraverse::Ladder,Side==0)+.25f*Climbing):
            Mantle?.68f*FMath::Sin(PI*Unit(HookLeft/FMath::Max(.01f,HookTime))):PalmLoad(Side==0);
        const float Press=Unit(PalmDemand+.91f*Action*(Side?1.f:.47f)+Brace+.55f*Evade+
            (Rolling?(Side?.37f:.9f):0.f));
        const float Sweep=Unit((Nell.Swimming?.36f:0.f)+.35f*Press+.40f*Locomotion*(1-Swing*.58f)+.43f*Leap+.63f*Load+.31f*CatchLoad);
        for(int Group=0;Group<UE_ARRAY_COUNT(OrraTissue::Limb);++Group)
        {
            const bool Leg=Group<OrraMuscle::Biceps;
            float Demand=Leg?Balance:.59f*Press+.41f*Sweep;
            float Change=Leg?.48f*Bend-.42f*Swing*Pace:.44f*Swing*Pace-.46f*Press;
            int GroundSlot=-1;
            switch(Group)
            {
                case OrraMuscle::GluteMax: GroundSlot=0; Demand=Push; break;
                case OrraMuscle::Vastus: GroundSlot=1; Demand=.92f*Push+.23f*Bend; break;
                case OrraMuscle::Calf: GroundSlot=2; Demand=.92f*Push+.12f*Balance; break;
                case OrraMuscle::Hamstring: GroundSlot=3; Demand=.65f*Push+.49f*Lift; Change*=-1; break;
                case OrraMuscle::Iliopsoas: case OrraMuscle::Sartorius: case OrraMuscle::Tibialis:
                    Demand=Lift; Change*=-1; break;
                case OrraMuscle::RectusFemoris: Demand=.57f*Lift+.51f*Push; break;
                case OrraMuscle::Fibularis: case OrraMuscle::TibPosterior: Demand=.63f*Balance+.33f*Push; break;
                case OrraMuscle::Biceps: case OrraMuscle::Brachialis: Demand=.59f*PalmDemand+.7f*Sweep; break;
                case OrraMuscle::Triceps: case OrraMuscle::Pectoral: Demand=Press; break;
                case OrraMuscle::Latissimus: Demand=.83f*PalmDemand+.41f*Sweep; break;
                case OrraMuscle::Forearm: Demand=FMath::Max(PalmDemand,.87f*Press+.13f*Sweep); break;
                case OrraMuscle::SCM: Demand=.035f+.49f*Stabilize+.19f*TurnLoad; break;
                default: break;
            }
            const JointType Joint=Group==OrraMuscle::SCM?JointType::Trunk:
                Group==OrraMuscle::Forearm?JointType::Hand:
                Group==OrraMuscle::Biceps || Group==OrraMuscle::Brachialis || Group==OrraMuscle::Triceps?JointType::Elbow:
                !Leg?JointType::Shoulder:Group>=OrraMuscle::Fibularis?JointType::Ankle:
                Group==OrraMuscle::Hamstring || Group==OrraMuscle::Vastus || Group==OrraMuscle::RectusFemoris?
                JointType::Knee:JointType::Hip;
            const int Index=2*GroundSlot+Side;
            const auto* Stance=SupportForce.Stance.IsValidIndex(Index)?&SupportForce.Stance[Index]:nullptr;
            Recruit(2*Group+Side,Leg?0:Group==OrraMuscle::SCM?1:2,OrraTissue::Limb[Group][Side],
                Demand,Change,Joint,Stance);
            if(GroundSlot>=0)
                SupportForce.Available[Index]=PathCapacity(2*Group+Side);
        }
        for(int Row=0;Row<3;++Row)
            Recruit(LimbCount+AxialCount+Row*2+Side,1,OrraTissue::Wall[Row][Side],
                .035f+.47f*Stabilize+.25f*Bend+.18f*BreathingWork,-.51f*Bend);
    }
    for(int Path=0;Path<AxialCount;++Path)
    {
        const auto& Span=OrraMuscle::Axial[Path];
        const float Factor=Span.Group%2?1.f:-1.f;
        const float Twist=Factor*(.27f*FMath::Sin(Gait)*Locomotion+.33f*TurnLoad+.22f*Action);
        const float BendSign=Span.Group/2<3?-1.f:1.f;
        const float Range=1.f-.29f*float(Span.Start)/17.f;
        Recruit(LimbCount+Path,1,OrraTissue::Axial[Path],
            .044f+Range*(.63f*Stabilize+.29f*Bend+.21f*Twist)+.10f*BreathingWork,
            Range*(BendSign*Bend+Twist));
    }
    for(int Region=0;Region<3;++Region)
    {
        Work[Region]/=Mass[Region];
        Fatigue[Region]/=Mass[Region];
    }
    Effort.Local(Fatigue[0],Fatigue[1],Fatigue[2]);
    Effort.Step(Dt,SharedMotion()?Speed:Speed*(540.f/685.f),Nell.Grounded,DashRun,
        Unit(Work[0]+.39f*Work[2]),Unit(Work[1]+.25f*Work[2]),Align);
    const float Redden=Unit(.71f*Effort.Breath+.46f*Effort.Oxygen+
        .27f*FMath::SmoothStep(.80f,.98f,Effort.Warmth))*(1.f-.68f*Effort.Cold());
    SkinFlush+=(Redden-SkinFlush)*(1.f-FMath::Exp(-Dt/(Redden>SkinFlush?3.2f:17.f)));
}
