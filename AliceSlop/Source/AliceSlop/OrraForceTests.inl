{
    auto NewScene=[]()
    {
        FOrraSim Model; Model.Layout(); Model.Enemies.Reset();
        return Model;
    };
    auto Walk=[&](float StepSize)
    {
        FOrraSim Model=NewScene();
        FOrraInput I; I.Dir={1,0,0};
        for(int k=0;k<FMath::RoundToInt(1/StepSize);++k)Model.Step(I,StepSize);
        return Model.Nell.Pos.X;
    };
    FOrraSim S=NewScene();
    FOrraInput Input; Input.Dir={1,0,0};
    S.Step(Input,.01f);
    Verify(S.Nell.Vel.X>0 && S.Nell.Vel.X<130,TEXT("a first step builds speed"));
    for(int k=0;k<20;k++)S.Step(Input,.01f);
    Verify(FMath::IsNearlyEqual(S.Nell.Vel.X,454.,.5),TEXT("walking reaches cruising speed"));
    double Before=S.Nell.Pos.X;
    for(int k=0;k<10;k++)S.Step({},.01f);
    Verify(S.Nell.Pos.X>Before+6 && S.Nell.Pos.X<Before+24 && S.Nell.Vel.X==0,TEXT("braking plants within one shoe length"));
    Verify(FMath::Abs(Walk(1.f/90)-Walk(1.f/180))<3,TEXT("travel agrees across simulation rates"));
    Input={};Input.Jump=true; S.Step(Input,.01);
    for(int k=0;k<113 && !S.Nell.Grounded;k++)S.Step({},.01);
    Verify(S.LandingSpeed>520 && S.Landing>0 && S.Nell.Grounded,TEXT("landing captures downward momentum"));
    auto Advance=[&](bool Heavy)
    {
        FOrraSim M=NewScene();
        FOrraInput I;I.Attack=!Heavy;I.Heavy=Heavy;
        double X=M.Nell.Pos.X;
        M.Step(I,.01);
        for(int k=0;k<90;k++)M.Step({},.01);
        return M.Nell.Pos.X-X;
    };
    Verify(Advance(true)>Advance(false)+25,TEXT("committed swing carries farther than quick cut"));
    FOrraEnemy Attacker; Attacker.Kind=EKind::Paper;
    Attacker.Home=Attacker.Pos=S.Nell.Pos+FVector(145,0,0);S.Enemies.Add(Attacker);
    S.Impact(0,1,.88f);
    float LightBody=S.Enemies[0].Recoil.Size();
    S.Enemies[0].Kind=EKind::Hearse; S.Enemies[0].Recoil=FVector::ZeroVector;
    S.Impact(0,1,.88f);
    Verify(LightBody>S.Enemies[0].Recoil.Size()*6,TEXT("the carriage resists displacement more than the double"));
    Input={};Input.Evade=true;
    float Clock=S.Time;
    S.Step(Input,.01f);
    Verify(Clock==S.Time && S.Dash<=0,TEXT("action clock holds for heavy contact"));
    for(int k=0;k<8;k++)S.Step({},.01f);
    Verify(S.Dash>0 && S.IFrames>0,TEXT("dodge tap survives contact pause"));
    S.Dash=S.IFrames=0; S.Impact(0,2,.55f);
    Input={};Input.Guard=true; S.Step(Input,.01f);
    for(int k=0;k<4;k++)S.Step({},.01f);
    Verify(S.Parry>0,TEXT("guard tap survives contact pause"));
}
