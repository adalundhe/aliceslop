// Exercise the model without the renderer, then commit through Yard input.
{
    constexpr float EffortDt=1.f/120.f;
    Orra::FExertion Reserve;
    bool Paid=true;
    for(int Attempt=0;Attempt<4;++Attempt)Paid&=Reserve.Dash();
    const float SpentLegs=Reserve.Legs;
    Verify(Paid && !Reserve.Dash() && !Reserve.Lunge() && Reserve.Burst==0.f &&
        Reserve.Legs==SpentLegs && Reserve.Heavy()==0 && Reserve.Imbalance()==0 && Reserve.Breath==0,
        TEXT("Four fresh bursts share one reserve and failed requests have no side effects"));
    int RefillTicks=0;
    bool SmoothCues=true;
    while(Reserve.Burst<1.f && RefillTicks<361)
    {
        const float BeforeBreath=Reserve.Breath;
        Reserve.Step(EffortDt,210,true,false,.19f,.075f,1.f);
        SmoothCues&=FMath::Abs(Reserve.Breath-BeforeBreath)<.014f;
        ++RefillTicks;
    }
    Verify(RefillTicks>=240 && RefillTicks<=360 && SmoothCues && Reserve.Burst==1 &&
        Reserve.Heavy()>.1f && Reserve.Breath>.1f && Reserve.Lactate>0.f && Reserve.Oxygen>.01f,
        TEXT("Smooth travel restores burst in two to three seconds while breathing and leg load persist"));
    Orra::FExertion FastRun,HoldCore,ColdRest;
    for(int Sample=0;Sample<12000;++Sample)
    {
        FastRun.Step(.01f,540,true,false,.52f,.25f,1.f);
        HoldCore.Step(EffortDt,0,false,false,.12f,.95f,1.f);
        ColdRest.Exposure(.05f,1.f,-5.f);
        ColdRest.Step(.05f,0,true,false,0,0,1);
    }
    Verify(FastRun.Legs>.4f && FastRun.Form>.9f && FastRun.JumpScale()<.97f &&
        FastRun.VaultScale()<.95f && HoldCore.Legs<.01f && HoldCore.Imbalance()>.4f,
        TEXT("Sustained speed limits launch and vault reach independently of suspended trunk fatigue"));
    Verify(ColdRest.Cold()>.9f && ColdRest.Dash() && ColdRest.Dash() && ColdRest.Dash() && !ColdRest.Dash(),
        TEXT("Cold wet exposure makes explosive work more expensive"));
    for(int Sample=0;Sample<12000;++Sample)ColdRest.Step(.05f,490,true,false,.5f,.18f,1.f);
    Verify(ColdRest.Cold()<.15f,TEXT("Sustained muscle work rebuilds thermal readiness in cold air"));

    Orra::FExertion OnBeat;
    OnBeat.Land(515,640,1,true);
    OnBeat.Carry(.08f);
    OnBeat.Step(.85f,320,true,false,.25f,.25f,1.f);
    auto OffBeat=OnBeat;
    OffBeat.Step(.5f,320,true,false,.25f,.25f,1.f);
    OnBeat.Vault();
    OffBeat.Vault();
    const float CleanCost=OnBeat.Legs;
    OnBeat.Vault();
    Verify(CleanCost<.02f && CleanCost<.12f*OffBeat.Legs && OnBeat.Legs>CleanCost+.12f,
        TEXT("A flowing roll saves leg strain on exactly one timely transfer"));
    bool Cadence=true;
    for(int Hz:{30,60,90,120,240})
    {
        Orra::FExertion Timed;
        Timed.Burst=.20f;
        Timed.Land(360,540,1,false);
        auto Discount=Timed;
        Cadence&=Discount.CanDash() && Discount.Dash() && FMath::Abs(Discount.Burst-.025f)<.0001f;
        for(int Sample=0;Sample<2*Hz/5;++Sample)Timed.Step(1.f/Hz,300,true,false,.3f,.3f,1.f);
        Cadence&=Timed.Rhythm==0;
    }
    Verify(Cadence,TEXT("Burst eligibility uses the discounted price and transfer credit expires at 400 ms across tick rates"));

    Orra::FExertion Fresh;
    Orra::FLocalFatigue Rapid,Enduring,Passive,Isometric;
    for(int Sample=0;Sample<600;++Sample)
    {
        Rapid.Step(EffortDt,.9f,.82f,-1.5f,.57f,Fresh);
        Enduring.Step(EffortDt,.9f,.82f,-1.5f,.25f,Fresh);
        Passive.Step(EffortDt,0,.1f,1.5f,.57f,Fresh);
        Isometric.Step(EffortDt,.3f,.2f,0,.33f,Fresh);
    }
    Verify(Rapid.Fast>Rapid.Slow && Rapid.Load>Enduring.Load && Enduring.Load>Isometric.Load &&
        Isometric.Load>0 && Passive.Load==0,TEXT("Local fatigue distinguishes fast recruitment, holding and passive stretch"));
    const float Loaded=Rapid.Load;
    Rapid.Step(30,0,0,0,.57f,Fresh);
    Verify(Rapid.Load>0 && Rapid.Load<Loaded && Rapid.Load>.25f*Loaded,TEXT("Unloaded muscle recovers on its own slower clock"));

    Orra::FExertion Repeated;
    int Granted=0;
    for(int K=0;K<12;++K)
    {
        if(Repeated.Dash())++Granted;
        Repeated.Step(1.5f,210,true,false,.3f,.15f,1.f);
    }
    Verify(Granted>=3 && Granted<9 && Repeated.BurstDebt>0,
        TEXT("Repeated spaced bursts encounter a real recovery limit"));
    Orra::FExertion ShortRun,LongRun;
    for(int Second=0;Second<3600;++Second)
    {
        LongRun.Step(1,540,true,false,.52f,.25f,1.f);
        if(Second==119)ShortRun=LongRun;
    }
    Verify(LongRun.Fuel<ShortRun.Fuel-.3f && LongRun.CentralFatigue>ShortRun.CentralFatigue+.3f &&
        LongRun.SprintScale()<ShortRun.SprintScale()-.2f && LongRun.HeartRate>90.f,
        TEXT("Two minutes and one hour of forced effort do not have the same cost"));
    ShortRun.Step(60,0,true,false,0,0,1);
    LongRun.Step(60,0,true,false,0,0,1);
    Verify(LongRun.Fuel<ShortRun.Fuel && LongRun.Legs>ShortRun.Legs && LongRun.Breath>ShortRun.Breath,
        TEXT("Long efforts leave a slower recovery tail"));
    Orra::FMotorUnit StrongUnit,SpentUnit;
    const auto& Actuator=OrraTissue::Limb[OrraMuscle::Calf][0];
    for(int K=0;K<120;++K)
    {
        StrongUnit.Advance(Actuator,.76,1.,EffortDt,K==0);
        SpentUnit.Advance(Actuator,.76,1.,EffortDt,K==0,.32);
    }
    Verify(SpentUnit.Force<StrongUnit.Force*.5 && SpentUnit.Energy<StrongUnit.Energy*.4,
        TEXT("Active force and tendon energy change inside the series solve"));
    FOrraSim Track;
    Track.LayoutYard();
    Track.Enemies.Reset();
    Track.Walls.Reset();
    Track.Ladders.Reset();
    Track.Decks.SetNum(1);
    Track.Nell.Pos=FVector(-300,0,0);
    Track.Nell.Yaw=0;
    {
        auto Quiet=Track;
        Quiet.Nell.Grounded=true;
        for(int K=0;K<120*150;++K)Quiet.UpdateEffort(EffortDt);
        float PeakIdle=0.f;
        for(const auto& Row:Quiet.MuscleWork)PeakIdle=FMath::Max(PeakIdle,Row.Local.Load);
        Verify(PeakIdle<.001f && Quiet.Effort.Breath<.01f && Quiet.Effort.Imbalance()<.01f &&
            Quiet.Effort.Fuel>.999f && Quiet.SkinFlush<.01f,TEXT("Resting tone keeps the motors active without tiring a stationary body"));
    }
    FOrraInput TravelInput;
    TravelInput.Dir=FVector(1,0,0);
    TravelInput.Sprint=true;
    {
        auto Still=Track;
        auto Tap=TravelInput;
        Tap.Burst=true;
        Still.Step(Tap,EffortDt);
        Tap.Burst=false;
        Tap.Jump=true;
        Still.Step(Tap,EffortDt);
        Verify(!Still.DashRun && !Still.DashJump,TEXT("Burst from rest cannot skip the run-up to a long jump"));
    }
    for(int Sample=0;Sample<130;++Sample)Track.Step(TravelInput,EffortDt);
    {
        auto Moved=Track;
        Moved.Effort.Dash();
        Moved.Effort.Land(390,540,1,true);
        Orra::Stations[1].MovePlayer(Moved);
        Verify(Moved.Effort.Burst<1.f && Moved.Effort.Rhythm==0.f &&
            Moved.Effort.Oxygen==Track.Effort.Oxygen && Moved.SkinFlush==Track.SkinFlush &&
            Moved.MuscleWork.Num()==FOrraSim::PathCount && Moved.LocalLoad(0)==Track.LocalLoad(0),
            TEXT("Moving to another station preserves the athlete and clears momentum"));
    }
    {
        auto City=Track;
        City.Yard=false;
        City.Target=-1;
        FOrraInput Go{};
        Go.Dir=FVector::ForwardVector;
        Go.Sprint=true;
        Go.Evade=Go.Burst=true;
        City.Step(Go,EffortDt);
        const float Committed=City.Effort.Burst;
        const bool Fast=City.DashRun && City.DodgeTime>.90f && Committed<1.f;
        Go.Evade=Go.Burst=false;
        Go.Jump=true;
        City.Step(Go,EffortDt);
        Verify(Fast && !City.DashRun && City.Dash<=0 && City.DashJump && City.SpringLeft>0 &&
            City.Effort.Burst==Committed && !City.Yard,
            TEXT("City and Yard share dash commitment, jump cancellation and a single payment"));
    }
    bool Paths=Track.MuscleWork.Num()==FOrraSim::PathCount;
    for(const auto& PathState:Track.MuscleWork)
        Paths&=PathState.Motor.Ready && PathState.Local.Load>=0 && PathState.Local.Load<=1;
    Verify(Paths && Track.LocalLoad(0)>0 && Track.LocalLoad(1)>0 &&
        Track.LocalLoad(FOrraSim::LimbCount)>0 && Track.LocalLoad(FOrraSim::PathCount-1)>0 &&
        Track.Effort.Oxygen>0 && Track.Effort.Breath>0,
        TEXT("Live running advances both legs, axial paths, abdominal wall and whole-body metabolism"));
    {
        auto Sideways=Track;
        auto Tap=TravelInput;
        Tap.Dir=FVector(0,1,0);
        Tap.Strafe=Tap.Burst=true;
        Sideways.Step(Tap,EffortDt);
        Tap.Burst=false;
        Tap.Jump=true;
        Sideways.Step(Tap,EffortDt);
        Verify(Sideways.Dash>0 && !Sideways.DashRun && !Sideways.DashJump,
            TEXT("A lateral burst retains its own motion without gaining forward long jump"));
    }
    {
        auto Exhausted=Track;
        Exhausted.Effort.Burst=0;
        auto Tap=TravelInput;
        Tap.Burst=true;
        Exhausted.Step(Tap,EffortDt);
        const bool Denied=Exhausted.Dash==0 && !Exhausted.DashRun;
        Tap.Burst=false;
        Tap.Dir=FVector(0,1,0);
        Tap.Evade=true;
        Exhausted.Step(Tap,EffortDt);
        Verify(Denied && Exhausted.Dash>0 && Exhausted.DodgeStyle==FOrraSim::EDodge::Step,
            TEXT("Empty burst reserve still permits a quick sidestep"));
    }
    {
        auto Slip=Track;
        Slip.Traverse=FOrraSim::ETraverse::Hang;
        Slip.Nell.Grounded=false;
        for(int K=0;K<14000;++K)Slip.UpdateEffort(EffortDt);
        const bool Deficit=Slip.GripCapacity()<Slip.GripDemand(false);
        if(Deficit)Slip.Step({},EffortDt);
        Verify(Deficit && !Slip.Attached() && Slip.Nell.Vel.Z<0,
            TEXT("A prolonged unsupported hang loses grip and releases into a fall"));
        auto RollTest=Track;
        auto T=TravelInput;
        T.Evade=T.Roll=true;
        RollTest.Step(T,EffortDt);
        Verify(RollTest.Dash>0 && RollTest.Effort.Burst<.9f && RollTest.Effort.Form<.95f,
            TEXT("Roll dodge pays both explosive and balance costs"));
    }
    TravelInput.Burst=true;
    Track.Step(TravelInput,EffortDt);
    TravelInput.Burst=false;
    auto Unbroken=Track;
    for(int Sample=0;Sample<145;++Sample)Unbroken.Step(TravelInput,EffortDt);
    Verify(!Unbroken.DashRun && Unbroken.Dash==0 && Unbroken.Nell.Vel.X<600,
        TEXT("Holding the sprint input cannot prolong a paid burst indefinitely"));
    for(int Sample=0;Sample<40;++Sample)Track.Step(TravelInput,EffortDt);
    Verify(Track.DashRun && Track.Nell.Vel.X>560 && FMath::Abs(Track.Effort.Burst-.75f)<.001f,
        TEXT("Forward burst from an established run accelerates and debits exactly once"));
    TravelInput.Jump=true;
    Track.Step(TravelInput,EffortDt);
    TravelInput.Jump=false;
    const bool Cancelled=Track.Dash==0 && !Track.DashRun && Track.DashJump;
    for(int Sample=0;Sample<90 && Track.Nell.Grounded;++Sample)Track.Step(TravelInput,EffortDt);
    Verify(Cancelled && Track.DashJump && !Track.Nell.Grounded && Track.Nell.Vel.X>540 &&
        FMath::Abs(Track.Effort.Burst-.75f)<.001f,
        TEXT("Long takeoff cancels the burst and converts the paid impulse into forward flight"));
    for(int Sample=0;Sample<180 && !Track.Nell.Grounded;++Sample)Track.Step(TravelInput,EffortDt);
    Verify(Track.Nell.Grounded && Track.DashRollTime>=0 && Track.Effort.Rhythm>.8f,
        TEXT("Aligned long jump on an open floor reaches protected rolling contact and transfer credit"));
}
