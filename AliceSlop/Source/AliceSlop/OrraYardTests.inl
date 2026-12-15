{
    FOrraSim Lab;
    auto AtRing=[&]()
    {
        Lab.YardReset();
        Lab.Nell.Pos=FVector(310,954,0);
        Lab.Target=0;
    };
    auto PlayFor=[&](FOrraInput Input,int Ticks)
    {
        for(int i=0;i<Ticks;++i)
        {
            Lab.Step(Input,1.f/120);
            Input.Attack=Input.Heavy=Input.Roll=Input.Evade=Input.Burst=false;
            Input.Dir=FVector::ZeroVector;
        }
    };
    AtRing();
    FOrraInput Guard;
    Guard.Guard=true; PlayFor(Guard,125);
    Verify(Lab.YardBlocks==1 && Lab.YardParries==0 && Lab.Nell.HP>=100,TEXT("Yard sustained guard blocks and costs poise"));
    AtRing(); PlayFor({},93); PlayFor(Guard,36);
    Verify(Lab.YardParries==1 && Lab.Enemies[0].State==EAct::Stun,TEXT("Yard late guard opens the counter window"));
    FOrraInput Cut;
    Cut.Attack=true; PlayFor(Cut,47);
    Verify(Lab.YardHits==1,TEXT("Yard sword connects after parry"));
    Lab.YardReset();
    PlayFor(Cut,66); PlayFor(Cut,68); PlayFor(Cut,3);
    Verify(Lab.Combo==2 && Lab.Strike>0 && !Lab.StrikeHeavy && !Lab.YardHits,TEXT("Yard three cuts chain with no distant contact"));
    AtRing();
    FOrraInput LongCut; LongCut.Heavy=true;
    PlayFor(LongCut,44);
    const bool Loaded=Lab.StrikeHeavy && Lab.YardHits==0;
    PlayFor({},25);
    Verify(Loaded && Lab.YardHits==1,TEXT("Yard heavy has a separate windup and damage event"));
    FOrraInput Avoid;
    Avoid.Evade=true;
    Lab.YardReset(); PlayFor(Avoid,111);
    Verify(FMath::Abs(Lab.Nell.Pos.X+145)<.1 && Lab.Nell.Grounded && Lab.Dash<=0 && Lab.Settle<=0,
        TEXT("Yard neutral evade lands and completes its retreat"));
    Lab.YardReset(); Avoid.Dir=FVector(0,1,0); Avoid.Roll=true; PlayFor(Avoid,133);
    Verify(FMath::Abs(Lab.Nell.Pos.Y-185)<4 && Lab.Nell.Grounded,TEXT("Yard roll travels along lateral input"));
    Lab.YardReset(); Avoid.Dir=FVector(1,0,0); Avoid.Roll=false; Avoid.Burst=true; PlayFor(Avoid,93);
    Verify(FMath::Abs(Lab.Nell.Pos.X-238)<4,TEXT("Yard dash moves further in a shorter time"));
    Lab.Nell.Pos.X=410;
    PlayFor(Avoid,93);
    Verify(Lab.Nell.Pos.X>=511.98 && Lab.Nell.Pos.X<=512.01 && !Lab.YardBlocked(Lab.Nell.Pos),TEXT("Yard dash stops at a closed wall"));
}
{
    const FVector Front(1,0,0), Side(0,1,0);
    const FVector Slow=FOrraFabricAir::Pressure(-Front*180.,Front,1.);
    const FVector Fast=FOrraFabricAir::Pressure(-Front*360.,Front,1.);
    const FVector Edge=FOrraFabricAir::Pressure(-Front*360.,Side,1.);
    Verify(Fast.X<0 && Fast.Equals(Slow*4.,1.e-4) && Edge.Size()<.1*Fast.Size(),TEXT("Yard projected drag grows with speed squared and falls edge on"));
    FOrraFabricAir Match{Front*300,0,0};
    Verify(Match.Acceleration({},Front,-Front*300,1.).IsNearlyZero(),TEXT("Yard no air load on a fold stationary in world space"));
    auto Drift=[&](FVector Speed,int Hz,double Seconds=1.,float Gather=0)
    {
        FOrraDrape Skirt;
        FOrraFabricAir AirLoad{Speed,0,Gather};
        int Frames=FMath::RoundToInt(Hz*Seconds);
        for(int i=0;i<Frames;++i)
            Skirt.Step(1.f/Hz,float(i)/Hz,{},0,.85f,0,0,false,{},&AirLoad);
        return Skirt;
    };
    const int FrontHem=(FOrraDrape::Depth-1)*FOrraDrape::Width+8, RearHem=FrontHem-8;
    const FVector Run=Front*540;
    auto Running=Drift(Run,60);
    const auto ForwardLoad=Running.Nodes[FrontHem].D;
    const auto BackLoad=Drift(-Run,60).Nodes[RearHem].D;
    const auto SideLoad=Drift(Side*540,60).Nodes[FrontHem+4].D;
    Verify(ForwardLoad.X< -2 && Running.Nodes[RearHem].D.X< -1 && BackLoad.X>2 && SideLoad.Y< -2 &&
        Running.Nodes[8].D.IsZero(),TEXT("Yard moving cloth streams opposite travel forward, backward and sideways with belt pinned"));
    Verify(Drift(Run,30).Nodes[FrontHem].D.Equals(ForwardLoad,.21) &&
        Drift(Run,120).Nodes[FrontHem].D.Equals(ForwardLoad,.21),TEXT("Yard aerodynamic displacement stable at 30, 60 and 120 fps"));
    Verify(Drift(Run,60,1.,1).Nodes[RearHem].D.Size()<Running.Nodes[RearHem].D.Size(),
        TEXT("Yard gathering reduces exposed fabric"));
    FOrraFabricAir Still;
    Running.Step(1.f/60,1,{},0,0,0,0,false,{},&Still);
    bool Trails=Running.Nodes[FrontHem].D.X< -1;
    for(int i=0;i<180;++i)Running.Step(1.f/60,1+i/60.f,{},0,0,0,0,false,{},&Still);
    Verify(Trails && Running.Nodes[FrontHem].D.Size()<.01,TEXT("Yard hem carries momentum then settles when travel stops"));
    UE_LOG(LogTemp,Display,TEXT("YARD air motion at 540 cm/s, front %.2f reverse %.2f lateral %.2f cm"),ForwardLoad.X,BackLoad.X,SideLoad.Y);
}
