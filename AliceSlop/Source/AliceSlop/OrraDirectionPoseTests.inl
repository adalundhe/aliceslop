{
    const FVector Front=FVector::ForwardVector;
    const Orra::FYardStride Walk(Front*118.,Front,0.f);
    const Orra::FYardStride Side(FVector::RightVector*118.,Front,0.f);
    const Orra::FYardStride Back(-Front*118.,Front,0.f);
    Verify(FMath::Abs(Walk.Rate-Orra::YardStrideRate(118.f))<.00001f &&
        Side.Rate>Back.Rate && Back.Rate>Walk.Rate && Side.Span<Back.Span && Back.Span<Walk.Span,
        TEXT("Yard keeps the forward walk and shortens retreat and shuffle independently"));
    bool Contact=true, Clear=true, Lift=true, Heading=true, Cadence=true, Receiver=true, Edges=true;
    for(int32 D=0;D<8;++D)
    {
        const FVector Direction=Orra::Forward(45.f*D);
        float LastRate=0.f;
        for(float Speed:{100.f,118.f,148.f,210.f,300.f,420.f,540.f})
        {
            const Orra::FYardStride Travel(Direction*Speed,Front,0.f);
            Cadence &= Travel.Rate*Speed>LastRate;
            LastRate=Travel.Rate*Speed;
        }
        for(float Crouch:{0.f,.5f,1.f})
        {
            const Orra::FYardStride Cycle(Direction*100.,Front,Crouch);
            Contact &= Cycle.Rate*Cycle.Span>PI/2 && Cycle.Rate*Cycle.Span<PI;
            for(float Boot:{-1.f,1.f})
            for(float Edge:{-Cycle.Rate*Cycle.Span,Cycle.Rate*Cycle.Span})
            {
                const Orra::FGroundFoot A(Cycle,Edge-.0001f,Boot,float(Direction.X),float(Direction.Y),1,1);
                const Orra::FGroundFoot B(Cycle,Edge+.0001f,Boot,float(Direction.X),float(Direction.Y),1,1);
                Edges &= A.Free!=B.Free && FMath::Abs(A.Roll-B.Roll)<.01f &&
                    FMath::Abs(A.Toe-B.Toe)<.001f && FMath::Abs(A.Load-B.Load)<.001f;
            }
            for(int32 K=0;K<80;++K)
            {
                const float Phase=K*PI/40.f;
                const Orra::FGroundFoot LeftFoot(Cycle,Phase,1,float(Direction.X),float(Direction.Y),1,1);
                const Orra::FGroundFoot RightFoot(Cycle,Phase+PI,-1,float(Direction.X),float(Direction.Y),1,1);
                Contact &= !(LeftFoot.Free && RightFoot.Free);
                Clear &= LeftFoot.Y<-5.f && RightFoot.Y>5.f;
            }
        }
        const Orra::FYardStride Run(Direction*540.,Front,0.f);
        Lift &= Orra::RunClearance(0.f,540.f,Run)==0.f &&
                Orra::RunClearance(.5f*PI,540.f,Run)>0.f;
        const Orra::FYardLeap Slow(Direction*118.),Fast(Direction*540.);
        const float PlantAt=Orra::ContactPhase(Fast.Across,Run);
        const Orra::FGroundFoot LeadFoot(Run,PlantAt+(Fast.Lead<0?PI:0),Fast.Lead,
            Fast.Along,Fast.Across,1,1);
        const Orra::FGroundFoot FollowFoot(Run,PlantAt+(Fast.Lead<0?0:PI),-Fast.Lead,
            Fast.Along,Fast.Across,1,1);
        Receiver &= !LeadFoot.Free && LeadFoot.Clearance==0.f && FollowFoot.Free && FollowFoot.Clearance>1.f;
        const FVector A=Slow.AirFoot(Slow.Lead,.35f,0.f,0.f);
        const FVector B=Fast.AirFoot(Fast.Lead,.35f,0.f,0.f);
        Heading &= (A|Direction)>0. && (B|Direction)>0. && B.Z>A.Z &&
            Fast.AirFoot(Fast.Lead,1.f,0.f,0.f).IsNearlyZero();
    }
    Verify(Contact,TEXT("Yard crouched and upright walking retain double support in eight directions"));
    Verify(Edges,TEXT("Yard boots keep edge roll, toe flex and pad load continuous through contact"));
    {
        float Boot=0.f;
        const float Early=Orra::TrackContact(.41f,Walk,.25f,Boot);
        const bool Uncommitted=Boot==0.f;
        const float Arrive=Orra::TrackContact(.44f,Walk,.15f,Boot);
        const float Late=Orra::TrackContact(.41f,Walk,.06f,Boot);
        Verify(Uncommitted && Boot<0.f && FMath::Abs(Early-Arrive)>3.f && Arrive==Late,
            TEXT("Yard jump can change lead early and holds its receiving boot during final approach"));
    }
    {
        // Turn through the lead threshold on the first committed tick.
        // The integrated pose must have a boot in stance on touchdown.
        constexpr float Dt=1.f/120.f;
        bool Arrived=true;
        for(float Speed:{240.f,304.f,420.f,540.f})
        for(float Sign:{-1.f,1.f})
        {
            const float Before=.425f-.002f*Sign,After=.425f+.002f*Sign;
            const float Along=FMath::Sqrt(1.f-After*After);
            const Orra::FYardStride Prior(FVector(FMath::Sqrt(1.f-Before*Before),Before,0)*Speed,Front,0.f);
            const Orra::FYardStride Cycle(FVector(Along,After,0)*Speed,Front,0.f);
            float Phase=Orra::ContactPhase(Before,Prior),Boot=0.f;
            for(int Tick=19;Tick>0;--Tick)
            {
                const float Target=Orra::TrackContact(After,Cycle,Tick*Dt,Boot);
                Phase=Orra::AdvanceLandingPhase(Phase,Target,Tick*Dt,Dt);
            }
            Phase+=Speed*Cycle.Rate*Dt;
            const Orra::FGroundFoot Lead(Cycle,Phase+(Boot<0?PI:0),Boot,Along,After,1,1);
            const Orra::FGroundFoot Rear(Cycle,Phase+(Boot<0?0:PI),-Boot,Along,After,1,1);
            Arrived &= Boot==-Sign && !Lead.Free && Lead.Clearance==0.f && Rear.Free && Rear.Clearance>0.f;
        }
        Verify(Arrived,TEXT("Yard receiving boot accepts weight on first ground tick after diagonal steering"));
    }
    Verify(Cadence,TEXT("Yard step frequency rises continuously through eight directional speed sweeps"));
    Verify(Clear,TEXT("Yard side-step targets keep separate lanes through swing overrun"));
    Verify(Lift,TEXT("Yard run flight matches directional sole timing"));
    Verify(Receiver && Orra::ReceivingStride(0)==0.f && Orra::ReceivingStride(540)==1.f,
        TEXT("Moving jump arrives on the lead boot with trailing heel clear in eight directions"));
    {
        bool Stable=true;
        const FVector Hip(0,8.8,86);
        FVector Previous{};
        for(int I=0;I<=40;++I)
        {
            const FVector Target(-11.,9.3,9.+.125*I);
            const Orra::FFootPlant Air(Hip,{1.2,8.8,49.3},{-.8,8.8,10},Hip,Target,
                FQuat::Identity,true,0.,FVector::ZeroVector,0.,FQuat::Identity,FQuat::Identity,1.);
            Stable &= Air.Ankle.X< -10. && (!I || FVector::Dist(Air.Ankle,Previous)<.14);
            Previous=Air.Ankle;
        }
        Verify(Stable,TEXT("Airborne ankle retains its line across the straight-leg limit"));
    }
    bool Smooth=true,RollThrough=true;
    float Highest[3]{};
    const float Rates[]={118.f,304.f,540.f};
    for(int32 G=0;G<3;++G)
    {
        const Orra::FYardStride Cycle(Front*Rates[G],Front,0.f);
        for(int32 K=0;K<=100;++K)
        {
            const Orra::FGroundFoot Boot(Cycle,K*PI/50.f,1,1,0,1,1);
            Highest[G]=FMath::Max(Highest[G],Boot.Clearance);
        }
        for(float Edge:{-Cycle.Span*Cycle.Rate,Cycle.Span*Cycle.Rate})
        {
            const Orra::FGroundFoot Pre(Cycle,Edge-.0001f,1,1,0,1,1);
            const Orra::FGroundFoot Post(Cycle,Edge+.0001f,1,1,0,1,1);
            Smooth &= FMath::Abs(Pre.X-Post.X)<.02f && FMath::Abs(Pre.Pitch-Post.Pitch)<.01f &&
                FMath::Abs(Pre.Roll-Post.Roll)<.01f && FMath::Abs(Pre.Load-Post.Load)<.001f;
            if(G==0)RollThrough &= Edge<0.f?Pre.Pitch>7.f:Post.Pitch<-18.f;
        }
    }
    Verify(Highest[0]<Highest[1] && Highest[1]<Highest[2],TEXT("Yard walk, jog and run fold the free leg progressively higher"));
    Verify(Smooth && RollThrough,TEXT("Yard sole arcs meet both contacts continuously and walk rolls from heel to toe"));
    // Each arm swings with the opposite boot at every pace. Compare the
    // keyed shoulder sweep with both reaches over a whole cycle, as in
    // Tools/check-nell-ground.cpp. First contact is at -Arc on a boot's clock.
    bool Opposed=true;
    for(float Pace:Rates)
    {
        const Orra::FYardStride Cycle(Front*Pace,Front,0.f);
        const float Arc=Cycle.Rate*Cycle.Span;
        double Arm=0.,Own=0.,Other=0.,ArmOwn=0.,ArmOther=0.;
        constexpr int32 Samples=360;
        for(int32 K=0;K<Samples;++K)
        {
            const float Phase=K*2.f*PI/Samples;
            const float LeftArm=Orra::FArmSwing(Phase,true).Shoulder;
            const float LeftReach=Orra::FGroundFoot(Cycle,Phase,1,1,0,1,1).X;
            const float RightReach=Orra::FGroundFoot(Cycle,Phase+PI,-1,1,0,1,1).X;
            Arm+=LeftArm; Own+=LeftReach; Other+=RightReach;
            ArmOwn+=LeftArm*LeftReach; ArmOther+=LeftArm*RightReach;
            Opposed &= FMath::IsNearlyEqual(LeftArm,Orra::FArmSwing(Phase+PI,false).Shoulder,1.e-4f);
        }
        Opposed &= ArmOwn-Arm*Own/Samples<0. && ArmOther-Arm*Other/Samples>0. &&
            Orra::FArmSwing(-Arc,true).Shoulder<0.f && Orra::FArmSwing(-Arc-PI,true).Shoulder>0.f &&
            Orra::FArmSwing(-Arc-PI,false).Shoulder<0.f && Orra::FArmSwing(-Arc,false).Shoulder>0.f;
    }
    Verify(Opposed && Orra::FArmSwing(-Walk.Rate*Walk.Span,true).Shoulder<-.8f &&
        Orra::FArmSwing(-Walk.Rate*Walk.Span-PI,true).Shoulder>.8f,
        TEXT("Yard arms swing with the opposite boot and crest at its first contact when walking"));
    {
        // At a walk the hips swing under a quiet upper body. Compare the top
        // of the spine with the midpoint of the hip sockets at each support,
        // with the flank of the supporting side at rest and at work.
        const Orra::FYardStride Stroll(FVector(Orra::YardWalkSpeed,0,0),FVector(1,0,0),0);
        const FVector WaistAt(0,0,Orra::FYardSpine::Base),ToWaist=WaistAt-FVector(0,0,Orra::YardHipHeight);
        bool Quiet=true,Level=true,HipsOpposeSupport=true,Tilts=false;
        double Widest=0,Share=0;
        for(int Working=0;Working<2;++Working)
        for(int Carried=0;Carried<2;++Carried)
        for(int SupportSide=0;SupportSide<2;++SupportSide)
        {
            const Orra::FGroundBody Body(Stroll,SupportSide?PI:0.f,1,0,1,0,0,0,0,0,0);
            Orra::FTrunkPose Pose;
            Pose.Lower=Body.Lumbar; Pose.Ribs=Body.Ribs; Pose.Carriage=float(Carried);
            // The flank channels are left then right. Hold the supporting side.
            if(Working)Pose.Effort[2+(Body.Support>0?0:1)]=.4f;
            Orra::FYardSpine Rig;
            for(int K=0;K<120;++K)
                Rig.Solve(Body.Pelvis.Quaternion(),Body.Sternum.Quaternion(),0,1.f/60.f,K==0,Pose);
            const double Hips=Body.Centre.Y;
            const double Top=Hips+(Rig.Hip.Basis.RotateVector(ToWaist)-ToWaist).Y+Rig.Arc.Y+
                Rig.Sternum.RotateVector(FVector(0,0,Orra::FYardSpine::Count)).Y;
            const double Tilt=FMath::Abs(Rig.Sternum.Rotator().Roll-Body.Sternum.Roll);
            HipsOpposeSupport&=Hips*(SupportSide?-1.:1.)<-5.;
            if(Carried)
            {
                Quiet&=FMath::Abs(Top)<.32*FMath::Abs(Hips);
                Level&=Tilt<.5 && FMath::Abs(Body.Sternum.Roll)<.5;
                Widest=FMath::Max(Widest,FMath::Abs(Top));
                Share=FMath::Max(Share,FMath::Abs(Top/Hips));
            }
            else if(Working)Tilts|=Tilt>1.;
        }
        UE_LOG(LogTemp,Display,TEXT("YARD_SWAY_TEST top=%.2f share=%.3f"),Widest,Share);
        Verify(HipsOpposeSupport && Quiet,TEXT("Yard walk carries the top of the spine within a third of the hip swing"));
        Verify(Level && Tilts,TEXT("Yard walk keeps the shoulders level against the working flank"));
    }
    Orra::FPerformance TransferPose;
    TransferPose.Transfer(1.f,true,true,0.f);
    TransferPose.Transfer(0.f,false,false,1.f/60.f);
    const bool Releasing=TransferPose.Yoke.Value>.9f && TransferPose.Supported>.8f;
    for(int32 K=0;K<40;++K)TransferPose.Transfer(0.f,false,false,1.f/60.f);
    const bool Released=TransferPose.Yoke.Value<.01f && TransferPose.Supported==0.f;
    for(int32 K=0;K<50;++K)TransferPose.Transfer(1.f,true,false,1.f/60.f);
    Verify(Releasing && Released && TransferPose.Yoke.Value>.99f && TransferPose.Supported==1.f,
        TEXT("Yard changes support without a one-frame yoke cut and returns to full Listening influence"));
    Verify(Heading,TEXT("Yard leading boot follows launch direction and folds higher with speed"));
    const Orra::FYardLeap Up(FVector::ZeroVector);
    Verify(Up.AirFoot(-1,.35f,1.f,0.f).Y==0. && Up.AirFoot(1,.35f,1.f,0.f).Y==0. &&
        Up.AirFoot(-1,.35f,1.f,0.f).X==Up.AirFoot(1,.35f,1.f,0.f).X &&
        Orra::JumpLead(1.f)==-1.f && Orra::JumpLead(-1.f)==1.f,
        TEXT("Yard paired jump has no stride offset and lateral leads mirror"));
}
