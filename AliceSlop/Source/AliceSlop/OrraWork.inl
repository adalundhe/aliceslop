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
    float FatigueSide[2][3]{},WorkSide[2][3]{},MassSide[2][3]{};
    const auto& Specs=Orra::FMotorSpec::Tables();
    using JointType=Orra::EFatigueJoint;
    auto FinishRecruit=[&](int Path,int Region,const OrraTissue::FUnit& Tissue,const Orra::FMotorSpec& Spec,
                           float Activity,JointType Joint,const Orra::FMotorUnit* Support,
                           float (&FatigueDst)[3],float (&WorkDst)[3],float (&MassDst)[3])
    {
        auto& UnitState=MuscleWork[Path];
        auto& Motor=UnitState.Motor;
        const auto& Source=Support && Support->Force>Motor.Force?*Support:Motor;
        const float Force=Unit(float(Source.Force*Spec.InvPeakN));
        // Keep requested load independent of delivered force as capacity falls.
        const float Tone=Path>=LimbCount && Path<LimbCount+AxialCount?.044f:Region==1?.035f:0.f;
        const float Extra=Unit(Activity-Tone);
        const float Request=Support?FMath::Max(Extra,float(Support->Activation)):Extra;
        UnitState.Local.Step(Dt,Request,Force,float(Source.FibreRate),OrraFastShare(Path),Effort,Joint);
        const float Kg=float(Tissue.MuscleKg);
        FatigueDst[Region]+=Kg*UnitState.Local.Load;
        WorkDst[Region]+=Kg*Unit(.6f*float(Source.Activation)+.4f*Force-Tone-.003f);
        MassDst[Region]+=Kg;
    };
    const float SinGait=FMath::Sin(Gait);
    const float CosGait=FMath::Cos(Gait);
    const float MantleDemand=Mantle?.68f*FMath::Sin(PI*Unit(HookLeft/FMath::Max(.01f,HookTime))):0.f;
    float Swing[2],Push[2],Lift[2],Balance[2],PalmDemand[2],Press[2],Sweep[2];
    for(int Side=0;Side<2;++Side)
    {
        const float Sign=Side?1.f:-1.f;
        Swing[Side]=Sign*SinGait;
        const float Support=Unit(.52f+.48f*Sign*CosGait);
        Push[Side]=Unit(Locomotion*(.37f+.63f*Support)+Load+.85f*CatchLoad+
            .42f*Climbing+.54f*Evade+.34f*Action+.19f*float(Nell.Sneak));
        Lift[Side]=Unit(.9f*Tuck+.47f*Climbing+.56f*float(Vaulting)+.55f*float(Rolling)+
            Locomotion*(.15f+.67f*(1-Support)));
        Balance[Side]=Unit(TurnLoad*(.58f+Sign*.2f)+.4f*Push[Side]+.28f*Lift[Side]+.42f*Evade);
        PalmDemand[Side]=Suspended?Unit(SupportDemand(Traverse==ETraverse::Ladder,Side==0)+.25f*Climbing):
            Mantle?MantleDemand:PalmLoad(Side==0);
        Press[Side]=Unit(PalmDemand[Side]+.91f*Action*(Side?1.f:.47f)+Brace+.55f*Evade+
            (Rolling?(Side?.37f:.9f):0.f));
        Sweep[Side]=Unit((Nell.Swimming?.36f:0.f)+.35f*Press[Side]+.40f*Locomotion*(1-Swing[Side]*.58f)+
            .43f*Leap+.63f*Load+.31f*CatchLoad);
    }
    const int LimbGroups=int(UE_ARRAY_COUNT(OrraTissue::Limb));
    for(int Group=0;Group<LimbGroups;++Group)
    {
        const bool Leg=Group<OrraMuscle::Biceps;
        const int Region=Leg?0:Group==OrraMuscle::SCM?1:2;
        int GroundSlot=-1;
        float Demand[2],Change[2];
        for(int Side=0;Side<2;++Side)
        {
            float D=Leg?Balance[Side]:.59f*Press[Side]+.41f*Sweep[Side];
            float C=Leg?.48f*Bend-.42f*Swing[Side]*Pace:.44f*Swing[Side]*Pace-.46f*Press[Side];
            switch(Group)
            {
                case OrraMuscle::GluteMax: GroundSlot=0; D=Push[Side]; break;
                case OrraMuscle::Vastus: GroundSlot=1; D=.92f*Push[Side]+.23f*Bend; break;
                case OrraMuscle::Calf: GroundSlot=2; D=.92f*Push[Side]+.12f*Balance[Side]; break;
                case OrraMuscle::Hamstring: GroundSlot=3; D=.65f*Push[Side]+.49f*Lift[Side]; C*=-1; break;
                case OrraMuscle::Iliopsoas: case OrraMuscle::Sartorius: case OrraMuscle::Tibialis:
                    D=Lift[Side]; C*=-1; break;
                case OrraMuscle::RectusFemoris: D=.57f*Lift[Side]+.51f*Push[Side]; break;
                case OrraMuscle::Fibularis: case OrraMuscle::TibPosterior: D=.63f*Balance[Side]+.33f*Push[Side]; break;
                case OrraMuscle::Biceps: case OrraMuscle::Brachialis: D=.59f*PalmDemand[Side]+.7f*Sweep[Side]; break;
                case OrraMuscle::Triceps: case OrraMuscle::Pectoral: D=Press[Side]; break;
                case OrraMuscle::Latissimus: D=.83f*PalmDemand[Side]+.41f*Sweep[Side]; break;
                case OrraMuscle::Forearm: D=FMath::Max(PalmDemand[Side],.87f*Press[Side]+.13f*Sweep[Side]); break;
                case OrraMuscle::SCM: D=.035f+.49f*Stabilize+.19f*TurnLoad; break;
                default: break;
            }
            Demand[Side]=D;
            Change[Side]=C;
        }
        const JointType Joint=Group==OrraMuscle::SCM?JointType::Trunk:
            Group==OrraMuscle::Forearm?JointType::Hand:
            Group==OrraMuscle::Biceps || Group==OrraMuscle::Brachialis || Group==OrraMuscle::Triceps?JointType::Elbow:
            !Leg?JointType::Shoulder:Group>=OrraMuscle::Fibularis?JointType::Ankle:
            Group==OrraMuscle::Hamstring || Group==OrraMuscle::Vastus || Group==OrraMuscle::RectusFemoris?
            JointType::Knee:JointType::Hip;
        const int Path0=2*Group;
        const int Path1=Path0+1;
        const auto& S0=Specs.Limb[Group][0];
        const auto& S1=Specs.Limb[Group][1];
        auto& M0=MuscleWork[Path0].Motor;
        auto& M1=MuscleWork[Path1].Motor;
        if(!M0.Ready)M0.AdvanceSpec(S0,0.,1.,0.,true);
        if(!M1.Ready)M1.AdvanceSpec(S1,0.,1.,0.,true);
        Orra::FMotorUnit::AdvancePair(
            M0,S0,Unit(Demand[0]),1.+double(Change[0])*S0.RatioScale,PathCapacity(Path0),
            M1,S1,Unit(Demand[1]),1.+double(Change[1])*S1.RatioScale,PathCapacity(Path1),Dt);
        for(int Side=0;Side<2;++Side)
        {
            const int Path=2*Group+Side;
            const int Index=2*GroundSlot+Side;
            const auto* Stance=GroundSlot>=0 && SupportForce.Stance.IsValidIndex(Index)?&SupportForce.Stance[Index]:nullptr;
            FinishRecruit(Path,Region,OrraTissue::Limb[Group][Side],Specs.Limb[Group][Side],
                Demand[Side],Joint,Stance,FatigueSide[Side],WorkSide[Side],MassSide[Side]);
            if(GroundSlot>=0)
                SupportForce.Available[Index]=PathCapacity(Path);
        }
    }
    const float WallDemand=.035f+.47f*Stabilize+.25f*Bend+.18f*BreathingWork;
    const float WallExcursion=-.51f*Bend;
    const float WallAct=Unit(WallDemand);
    for(int Row=0;Row<3;++Row)
    {
        const int Path0=LimbCount+AxialCount+Row*2;
        const int Path1=Path0+1;
        const auto& S0=Specs.Wall[Row][0];
        const auto& S1=Specs.Wall[Row][1];
        auto& M0=MuscleWork[Path0].Motor;
        auto& M1=MuscleWork[Path1].Motor;
        if(!M0.Ready)M0.AdvanceSpec(S0,0.,1.,0.,true);
        if(!M1.Ready)M1.AdvanceSpec(S1,0.,1.,0.,true);
        Orra::FMotorUnit::AdvancePair(
            M0,S0,WallAct,1.+double(WallExcursion)*S0.RatioScale,PathCapacity(Path0),
            M1,S1,WallAct,1.+double(WallExcursion)*S1.RatioScale,PathCapacity(Path1),Dt);
        FinishRecruit(Path0,1,OrraTissue::Wall[Row][0],S0,WallDemand,JointType::Trunk,nullptr,
            FatigueSide[0],WorkSide[0],MassSide[0]);
        FinishRecruit(Path1,1,OrraTissue::Wall[Row][1],S1,WallDemand,JointType::Trunk,nullptr,
            FatigueSide[1],WorkSide[1],MassSide[1]);
    }
    for(int Region=0;Region<3;++Region)
    {
        Fatigue[Region]=FatigueSide[0][Region]+FatigueSide[1][Region];
        Work[Region]=WorkSide[0][Region]+WorkSide[1][Region];
        Mass[Region]=MassSide[0][Region]+MassSide[1][Region];
    }
    const float BaseTwist=.27f*SinGait*Locomotion+.33f*TurnLoad+.22f*Action;
    const float BaseAxial=.63f*Stabilize+.29f*Bend;
    for(int Path=0;Path<AxialCount;Path+=2)
    {
        const auto AxialInputs=[&](int Idx,float& OutAct,float& OutExc)
        {
            const auto& Span=OrraMuscle::Axial[Idx];
            const float Factor=Span.Group%2?1.f:-1.f;
            const float Twist=Factor*BaseTwist;
            const float BendSign=Span.Group/2<3?-1.f:1.f;
            const float Range=1.f-.29f*float(Span.Start)/17.f;
            OutAct=.044f+Range*(BaseAxial+.21f*Twist)+.10f*BreathingWork;
            OutExc=Range*(BendSign*Bend+Twist);
        };
        float Act0=0.f,Exc0=0.f;
        AxialInputs(Path,Act0,Exc0);
        const int Full0=LimbCount+Path;
        const auto& S0=Specs.Axial[Path];
        auto& M0=MuscleWork[Full0].Motor;
        if(!M0.Ready)M0.AdvanceSpec(S0,0.,1.,0.,true);
        if(Path+1<AxialCount)
        {
            float Act1=0.f,Exc1=0.f;
            AxialInputs(Path+1,Act1,Exc1);
            const int Full1=Full0+1;
            const auto& S1=Specs.Axial[Path+1];
            auto& M1=MuscleWork[Full1].Motor;
            if(!M1.Ready)M1.AdvanceSpec(S1,0.,1.,0.,true);
            Orra::FMotorUnit::AdvancePair(
                M0,S0,Unit(Act0),1.+double(Exc0)*S0.RatioScale,PathCapacity(Full0),
                M1,S1,Unit(Act1),1.+double(Exc1)*S1.RatioScale,PathCapacity(Full1),Dt);
            FinishRecruit(Full0,1,OrraTissue::Axial[Path],S0,Act0,JointType::Trunk,nullptr,Fatigue,Work,Mass);
            FinishRecruit(Full1,1,OrraTissue::Axial[Path+1],S1,Act1,JointType::Trunk,nullptr,Fatigue,Work,Mass);
        }
        else
        {
            M0.AdvanceSpec(S0,Unit(Act0),1.+double(Exc0)*S0.RatioScale,Dt,false,PathCapacity(Full0));
            FinishRecruit(Full0,1,OrraTissue::Axial[Path],S0,Act0,JointType::Trunk,nullptr,Fatigue,Work,Mass);
        }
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
    constexpr float FixedTick=1.f/120.f;
    static const float FlushRise=1.f-FMath::Exp(-FixedTick/3.2f);
    static const float FlushFall=1.f-FMath::Exp(-FixedTick/17.f);
    const float FlushAlpha=Dt==FixedTick?(Redden>SkinFlush?FlushRise:FlushFall):
        1.f-FMath::Exp(-Dt/(Redden>SkinFlush?3.2f:17.f));
    SkinFlush+=(Redden-SkinFlush)*FlushAlpha;
}
