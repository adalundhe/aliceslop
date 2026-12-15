// Close views of the live animation. No character animation is baked into
// these takes. The Nell study uses two additional lamp positions on Bell Street.
{
    const int TakeLength=PortraitTake?18:120;
    // Hold the opening shot for two complete breaths at a fixed focal length.
    const int Extra=FaceStudy?120:0;
    const int Take=FMath::Max(0,MotionFrame-Extra)/TakeLength;
    const int Frame=MotionFrame-(Take?Extra:0)-Take*TakeLength;
    const int Shot=NellStudy?0:Take;
    const float U=PortraitTake?.39f:Frame/(119.f+(Take?0:Extra));
    const float Ramp=FMath::SmoothStep(0.f,1.f,U);
    const EKind Subject=Shot==2?EKind::Vesper:EKind::Hearse;
    if(!Frame)
    {
        const FVector Marks[]={{-3550,76,0},{3260,4305,475},{10535,135,1060},{3600,4620,475}};
        Sim=FOrraSim();Sim.Layout();
        Sim.Nell.Pos=Marks[Shot];Sim.Nell.Yaw=Shot==0?-34:Shot==1?6:0;
        Sim.Pall=Shot==1?1:Shot==3?2:0;Sim.Night=135;Sim.Reel=NellStudy || Shot>0;
        Sim.Filled=Sim.Valve=Sim.GardenWon=Shot>=2;
        Sim.TrainWon=Shot==2;
        if(Shot>=2)
        {
            auto& Actor=Sim.Enemies[Sim.Nearest(Subject)];
            Actor.Alert=true;Actor.Seen=Sim.Nell.Pos;Actor.SearchUntil=5;
            Actor.Yaw=(Sim.Nell.Pos-Actor.Pos).Rotation().Yaw;
        }
        PallLocation=Sim.RoofCenter();PallVelocity=FVector::ZeroVector;
        LastContact=0;
        Runoff.Reset();Debris=FOrraDebris{};PriorActs.Reset();Impacts.Reset();
        BedLeft=0;LastWave=-1;
        for(auto& R:Rigs)
        {
            R.FirstPose=true;R.Hair=R.Hem=R.HairVelocity=R.HemVelocity=R.Swerve=0;
            R.LastHealth=-1;R.StrideDrive=FVector2D::ZeroVector;
            R.GuardDrive=R.StalkDrive=R.Gait=0;
        }
    }
    FOrraInput Input;
    Yaw=Shot==0?-45+59*FMath::SmoothStep(.2f,.31f,U)-81*FMath::SmoothStep(.64f,.8f,U):0;
    Input.Yaw=Yaw;
    if(FaceStudy)
    {
        // Ordinary look inputs, allowing longer holds to judge fixations.
        auto LookAt=[&](float A,float B){return FMath::SmoothStep(A,B,float(Frame));};
        Input.Yaw=Yaw=-34-31*LookAt(22,31)+64*LookAt(56,71)-28*LookAt(107,126)
            +17*LookAt(153,169)-46*LookAt(191,207)+24*LookAt(217,238);
    }
    if(Shot==1)
    {
        if(Frame<29){Input.Dir=Orra::Forward(6);Input.Sprint=true;}
        if(Frame>=39 && Frame<81){Input.Yaw=Yaw=83;Input.Guard=true;}
        if(Frame>=81 && Frame<95){Input.Dir=Orra::Forward(-66);Input.Evade=Frame==81;}
    }
    if(Shot==3 && Frame>=42 && Frame<64){Input.Dir=Orra::Forward(90);Input.Evade=Frame==45;}
    for(int I=0;I<4;I++)
    {
        Sim.Step(Input,Dt*.25f);
        Input.Evade=false;
    }
    Atmosphere(Dt);
    const FVector Up=FVector::UpVector;
    FVector AimPoint;
    if(FaceStudy)
    {
        AimPoint=Sim.Nell.Pos+FVector(8,-3.6,151.3);
        Eye=AimPoint+Orra::Forward(-54)*50+Up*2.1;
    }
    else if(PortraitTake && Take!=1)
    {
        const float Azimuth=Take==0?-10.2f:18.f;
        Eye=Sim.Nell.Pos+Orra::Forward(Azimuth)*(Take==0?73:88)+Up*(156-FOrraFace::HeadDrop);
        AimPoint=Sim.Nell.Pos+FVector(9,1.8,156-FOrraFace::HeadDrop);
    }
    else if(PortraitTake)
    {
        Eye=Sim.Nell.Pos+Orra::Forward(18-69*Ramp)*272+Up*103;
        AimPoint=Sim.Nell.Pos+Up*85+Orra::Forward(56)*4;
    }
    else if(Shot==0)
    {
        Eye=Sim.Nell.Pos+Orra::Forward(-9-45*Ramp)*(118-22*Ramp)+Up*(147+10*Ramp);
        AimPoint=Sim.Nell.Pos+Up*(146+5*Ramp)+Orra::Forward(-34)*3;
    }
    else if(Shot==1)
    {
        Eye=Sim.Nell.Pos+Orra::Forward(142-60*Ramp)*(268+96*Ramp)+Up*(128-31*Ramp);
        AimPoint=Sim.Nell.Pos+Up*97;
    }
    else
    {
        const auto& Actor=Sim.Enemies[Sim.Nearest(Subject)];
        const float Face=Shot==2?169.f:184.f;
        if(Shot==2)
        {
            Eye=Actor.Pos+Orra::Forward(Face+22-29*Ramp)*(212-79*Ramp)+Up*(135+22*Ramp);
            AimPoint=Actor.Pos+Orra::Forward(Face)*6+Up*(138+17*Ramp);
        }
        else
        {
            Eye=Actor.Pos+Orra::Forward(Face+48+15*Ramp)*(1190-116*Ramp)+Up*(103+120*Ramp);
            AimPoint=Actor.Pos+Orra::Forward(Face)*106+Up*254;
        }
    }
    Look=(AimPoint-Eye).Rotation();
    Zoom=FVector::Dist(AimPoint,Eye);
    DrawWorld(Dt);
    if(!Remix && !FaceStudy)FScreenshotRequest::RequestScreenshot(Directory/FString::Printf(TEXT("take%04d.png"),MotionFrame),false,false);
    ++MotionFrame;
    return;
}
