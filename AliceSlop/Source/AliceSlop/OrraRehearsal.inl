// Five four-second takes at a fixed simulation rate. Uses the shipped
// encounters, camera solver, movement, combat and audio synthesis.
void AOrraPawn::Rehearse()
{
    constexpr float Dt=1.f/30;
    const int Limit=FaceStudy?240:PortraitTake?54:Study?480:600;
    const FString Directory=TakeFolder();
    if(MotionFrame<0){DrawWorld(Dt);++MotionFrame;return;}
    if(MotionFrame>=Limit)
    {
        if(MotionFrame==Limit && !NellStudy)
        {
            TArray<uint8> Bytes;
            Bytes.Append(reinterpret_cast<const uint8*>(Mix.GetData()),Mix.Num()*sizeof(float));
            FFileHelper::SaveArrayToFile(Bytes,*(Directory/TEXT("mix.f32")));
        }
        if(++MotionFrame==Limit+5)FPlatformMisc::RequestExit(false);
        return;
    }
    if(Study)
    #include "OrraStudy.inl"
    const int Cut=MotionFrame/120, K=MotionFrame%120;
    const EKind Targets[]={EKind::Caller,EKind::Vale,EKind::Widow,EKind::Hearse,EKind::Paper};
    if(K==0)
    {
        const FVector Start[]={{-3660,0,0},{-446,125,0},{3480,-4620,320},{3600,4620,475},{9780,-65,1060}};
        Sim=FOrraSim(); Sim.Layout();
        Sim.Night=Cut==2?135:Cut==3?123:103;
        Runoff.Reset(); Debris=FOrraDebris{};
        Sim.Nell.Pos=Start[Cut]; Sim.Reel=Cut>=2;
        Sim.GardenWon=Sim.Filled=Sim.Valve=Cut>=3;
        Sim.Pall=Cut==3?2:0; Sim.TrainWon=Cut==4;
        Sim.Step({},.01f);
        Sim.Target=Sim.Nearest(Targets[Cut]);
        auto& Opponent=Sim.Enemies[Sim.Target];
        Opponent.Alert=true; Opponent.Seen=Sim.Nell.Pos;
        Opponent.Yaw=(Sim.Nell.Pos-Opponent.Pos).Rotation().Yaw;
        Opponent.SearchUntil=4;
        Sim.Nell.Yaw=Yaw=Opponent.Yaw+180;
        Pitch=Cut==1?1:-9; Zoom=Cut==1?516:Cut==3?585:385;
        PallLocation=Sim.RoofCenter();PallVelocity=FVector::ZeroVector;
        LastContact=0;
        PriorActs.Reset(); Impacts.Reset();
        BedLeft=0;LastWave=-1;
        for(auto& R:Rigs){R.FirstPose=true;R.Hair=R.Hem=R.HairVelocity=R.HemVelocity=R.Swerve=0;R.LastHealth=-1;R.StrideDrive=FVector2D::ZeroVector;}
    }
    int32 Focus=Sim.Nearest(Targets[Cut]);
    FOrraInput Input;
    if(Focus>=0)
    {
        auto& E=Sim.Enemies[Focus];
        const FVector D=E.Pos-Sim.Nell.Pos;
        const FVector Ahead=D.GetSafeNormal2D(), Side(-Ahead.Y,Ahead.X,0);
        const float Range=D.Size2D();
        Input.Yaw=D.Rotation().Yaw;
        // On the short-range encounters swing round to the shield side
        // as Nell closes, so the impact isn't hidden behind her shoulder.
        float Close=1-FMath::SmoothStep(186.f,505.f,Range);
        float Shoulder=Cut==4?-39.f:Cut==0?-26.f:Cut==1?-22.f:Cut==2?-20.f:0.f;
        Yaw=Orra::Turn(Yaw,Input.Yaw+Close*Shoulder,Dt*9);
        if(Cut==4 || Cut==0)Zoom=385-97*Close;
        Input.Sprint=true;
        if(Range>Sim.BodyRadius(E)+152 && Cut!=3)Input.Dir=Ahead;
        if(Cut==0 && K==15)Input.Jump=true;
        if(E.State==EAct::Wind && E.Parryable && E.Timer<.145f)
            Input.Guard=true;
        else if(Cut==3 && K>=42 && K<64)
        {Input.Dir=Side; Input.Evade=K==45;}
        else if(!E.Parryable && E.State==EAct::Wind && E.Timer<.092f && Sim.Dash<=0)
        {Input.Dir=Side;Input.Evade=true;}
        else if(Range<Sim.BodyRadius(E)+196 && Sim.Strike<=0 && E.State!=EAct::Wind)
        {
            Input.Heavy=Cut!=4 || K>70;
            Input.Attack=!Input.Heavy;
        }
        else if(Cut==3 && K>=64)Input.Dir=Ahead;
    }
    const int32 Prev=Sim.ImpactId;
    for(int i=0;i<4;i++)
    {
        Sim.Step(Input,Dt*.25f);
        Input.Evade=Input.Jump=Input.Attack=Input.Heavy=false;
    }
    if(Sim.ImpactId!=Prev)UE_LOG(LogTemp,Display,TEXT("ORRA TAKE %d frame %d contact type %d"),Cut,K,Sim.ImpactType);
    Atmosphere(Dt);
    UpdateView(Dt); DrawWorld(Dt);
    if(!Remix)FScreenshotRequest::RequestScreenshot(Directory/FString::Printf(TEXT("take%04d.png"),MotionFrame),false,false);
    ++MotionFrame;
}
