// One-off camera positions for the art tour. The actors, sets and
// lighting are the same ones created at the start of play.
if(Id>=10 && Id<=18)
{
    struct FPortrait { EKind Kind; float Angle, Dist, Height, Aim, Lead; };
    const FPortrait Frames[]={
        {EKind::Vesper,  17, 111,159,159,   6},
        {EKind::Paper,  -28, 185,124,145,   6},
        {EKind::Caller,  -15, 304,109,145,  10},
        {EKind::Crawler, 13, 255, 29, 52,  29},
        {EKind::Mimic,  14, 448, 93,101,  40},
        {EKind::Vale,    20, 1065,135,378,  36},
        {EKind::Widow,  -12, 769,106,226,  21},
        {EKind::Warden, 20, 527,142,185,  26},
        {EKind::Choir,   16, 470, 72, 85,   7}};
    const FPortrait& Frame=Frames[Id-10];
    Sim.TrainWon=Sim.GardenWon=true;
    for(auto& E:Sim.Enemies)
    {
        if(E.Kind!=Frame.Kind)continue;
        E.Present=E.Active=E.Visible=true;
        if(Id==12)E.Yaw=170;
        if(Id==16)E.Yaw=161;
        const FVector Direction=Orra::Forward(E.Yaw+Frame.Angle);
        Eye=E.Pos+Direction*Frame.Dist+FVector(0,0,Frame.Height);
        Look=(E.Pos+Orra::Forward(E.Yaw)*Frame.Lead+FVector(0,0,Frame.Aim)-Eye).Rotation();
        Sim.Nell.Pos=E.Pos+Direction*(Frame.Dist+86);
        Sim.Nell.Yaw=Yaw=Look.Yaw;
        break;
    }
}
if(Id==19)
{
    Sim.Nell.Pos={-3550,76,0};
    Sim.Nell.Yaw=-34;
    Eye=Sim.Nell.Pos+Orra::Forward(-9)*168+FVector(0,0,133);
    Look=(Sim.Nell.Pos+FVector(0,0,138)-Eye).Rotation();
    Yaw=Look.Yaw;
}
if(Id==20)
{
    // Run an actual hit through the normal combat, AI and animation clocks.
    Sim.Nell.Pos={-2670,25,0};
    Sim.Nell.Yaw=0;
    for(auto& E:Sim.Enemies)if(E.Kind==EKind::Caller){E.Alert=true;E.Yaw=180;}
    Eye={-2740,412,92};
    Look=(FVector(-2560,30,101)-Eye).Rotation();
    Yaw=Look.Yaw;
    for(int k=0;k<37;k++)
    {
        FOrraInput Input;
        Input.Heavy=k==1;
        Sim.Step(Input,1.f/60);
        DrawWorld(1.f/60);
    }
    UE_LOG(LogTemp,Display,TEXT("ORRA PREVIEW: %d impacts after heavy attack"),Impacts.Num());
}
