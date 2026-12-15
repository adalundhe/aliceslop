{
    FOrraSim Rehearsal;
    auto Place=[&](int Measure)
    {
        Rehearsal.YardReset();
        Rehearsal.Nell.Pos=FVector(310,954,0);
        Rehearsal.Target=0;
        Rehearsal.Measure=Measure;
    };
    auto Advance=[&](int Ticks,FOrraInput Action={})
    {
        for(int i=0;i<Ticks;++i)
        {
            Rehearsal.Step(Action,1.f/120);
            Action={};
        }
    };
    auto Respond=[&](bool Tap)
    {
        auto& E=Rehearsal.Enemies[0];
        FOrraInput Control;
        Control.Guard=Tap && E.State==EAct::Wind && E.Timer<=.117f;
        Rehearsal.Step(Control,1.f/120);
    };
    Place(1);
    for(int i=0;i<246;++i)Respond(true);
    Verify(Rehearsal.YardParries==2 && Rehearsal.YardBlocks==0 && Rehearsal.Chain==2 &&
           Rehearsal.Pressure>.7f,TEXT("Yard paired cue accepts two distinct responses"));
    Advance(970);
    Verify(Rehearsal.Chain==0 && Rehearsal.Pressure<=0,TEXT("Yard pressure and phrase expire with rest"));
    Place(2);
    for(int i=0;i<331;++i)Respond(true);
    Verify(Rehearsal.YardParries==3 && Rehearsal.Opening>0 && Rehearsal.Enemies[0].State==EAct::Stun,
        TEXT("Yard three clean beats break balance"));
    FOrraInput GuardTap; GuardTap.Guard=true;
    Place(0); Advance(104); Advance(16,GuardTap);
    Verify(!Rehearsal.YardParries && !Rehearsal.YardBlocks && Rehearsal.Nell.HP<100,
        TEXT("Yard late cue cannot skip the initial guard lift"));
    Place(0); Advance(68); Advance(27,GuardTap); Advance(25,GuardTap);
    Verify(!Rehearsal.YardParries && Rehearsal.Nell.HP<100,TEXT("Yard repeated early taps cannot renew parry"));
    FOrraInput Side; Side.Evade=true; Side.Dir=FVector(0,1,0);
    Place(0); Advance(93); Advance(29,Side);
    Verify(Rehearsal.YardAvoids==1 && Rehearsal.Nell.HP>=100,TEXT("Yard evasion earns a beat on the partner cue"));
    Rehearsal.YardReset(); Advance(9,Side); Advance(FMath::CeilToInt(120*Rehearsal.DodgeTime),Side);
    Verify(Rehearsal.Dash==0 && Rehearsal.Chain==0,TEXT("Yard an early second step expires"));
    Rehearsal.YardReset(); Advance(1,Side);
    Advance(FMath::RoundToInt(120*(Rehearsal.DodgeTime-.10f)));
    const bool CanLink=Rehearsal.LinkOpen();
    Side.Dir=FVector(1,0,0); Advance(28,Side);
    Verify(CanLink && Rehearsal.Dash>0 && Rehearsal.SlipDir.X>.99 && Rehearsal.Chain==1 &&
           Rehearsal.Pressure==0,TEXT("Yard late input reserves a new direction without pressure on empty space"));
    Rehearsal.YardReset(); Side.Roll=true; Advance(1,Side);
    const float TravelDry=Rehearsal.DodgeRange,TimeDry=Rehearsal.Settle;
    Rehearsal.YardReset(); Rehearsal.Fabric.Saturate(1.f); Advance(1,Side);
    Verify(Rehearsal.DodgeRange<TravelDry && Rehearsal.Settle>TimeDry &&
           Rehearsal.Settle>Rehearsal.DodgeTime,TEXT("Yard soaked roll has less range, more recovery"));
    UE_LOG(LogTemp,Display,TEXT("YARD roll dry %.2f cm %.3f s, soaked %.2f cm %.3f s"),
        TravelDry,TimeDry,Rehearsal.DodgeRange,Rehearsal.Settle);
}
