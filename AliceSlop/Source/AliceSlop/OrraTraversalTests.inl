{
    using TraversalMode=FOrraSim::ETraverse;
    const float DtYard=1.f/120.f;
    {
        bool Delayed=true,Release=true,Compliance=true,Cadence=true,Brake=true;
        int Paths=0;
        auto Probe=[&](const OrraTissue::FUnit& U)
        {
            ++Paths;
            Orra::FMotorUnit M;
            M.Advance(U,0.,1.,0.,true);
            Delayed&=M.Advance(U,.75,1.,M.Tick,false)==0.;
            for(int I=1;I<48;I++)M.Advance(U,.75,1.,M.Tick,false);
            Compliance&=M.Activation>.70 && M.Force>0. && M.Stretch>0. && M.Energy>0. &&
                FMath::Abs(.5*M.Force*M.Stretch-M.Energy)<1.e-6;
            for(int Hz:{30,60,120})
            {
                Orra::FMotorUnit R;
                R.Advance(U,0.,1.,0.,true);
                for(int I=0;I<Hz/5;I++)R.Advance(U,.75,1.,1./Hz,false);
                Cadence&=FMath::Abs(R.Force-M.Force)<1.e-4;
            }
            auto Shorter=M,Longer=M;
            for(int I=1;I<=8;I++)
            {
                Shorter.Advance(U,.75,1.-.001*I,M.Tick,false);
                Longer.Advance(U,.75,1.+.001*I,M.Tick,false);
            }
            Brake&=Longer.Braking>0. && Longer.Force>Shorter.Force;
            M.Advance(U,0.,1.,.09,false);
            Release&=M.Activation>.04 && M.Activation<.60 && M.Force>0.;
            for(int I=0;I<6;I++)M.Advance(U,0.,1.,.1,false);
            Release&=M.Activation<.001;
        };
        for(const auto& U:OrraTissue::Axial)Probe(U);
        for(const auto& Pair:OrraTissue::Limb)for(const auto& U:Pair)Probe(U);
        for(const auto& Pair:OrraTissue::Wall)for(const auto& U:Pair)Probe(U);
        Verify(Paths==112 && Delayed && Release,TEXT("All motor paths delay excitation and unload progressively"));
        Verify(Compliance && Brake,TEXT("Active lengthening absorbs work and loads the series spring"));
        Verify(Cadence,TEXT("Muscle force agrees at 30, 60 and 120 Hz"));
        {
            Orra::FYardSpine Neck;
            const FQuat Frame=FRotator(98,32,-16).Quaternion();
            const FVector Bind(2.5,0.,8.);
            Neck.Sternum=Frame;
            Neck.NeckEffort(Frame,DtYard,true,1.);
            Neck.MeasureNeck(Frame,Frame.RotateVector(Bind),Bind);
            bool Fitted=true;
            for(double Length:Neck.NeckLength)Fitted&=FMath::Abs(Length-1.)<1.e-6;
            // Translate the skull without changing the requested angles.
            // This is invisible to an angular estimate about a rigid C7.
            Neck.MeasureNeck(Frame,Frame.RotateVector(Bind+FVector(0.,1.,0.)),Bind);
            Fitted&=Neck.NeckLength[0]<.995 && Neck.NeckLength[1]>1.005;
            const FQuat Seated=Neck.NeckEffort(Frame,DtYard,false,0.);
            for(int I=0;I<2;++I)
                Fitted&=FMath::Abs(Neck.NeckMotor[I].Ratio-Neck.NeckLength[I])<1.e-6;
            Neck.NeckEffort(Frame,DtYard,true,1.);
            Verify(Fitted && Seated.AngularDistance(Frame)<1.e-6 &&
                Neck.NeckMotor[0].Ratio==1. && Neck.NeckMotor[1].Ratio==1.,
                TEXT("SCM senses final lateral skull travel, preserves seated rotation and clears history on cuts"));
        }
        const FVector Long(0,0,-35);
        const FQuat Contact(FVector::UpVector,.91);
        auto Split=[&](bool Arm,double Angle)
        {
            FQuat Joint(FVector::RightVector,Angle),Tip=Contact;
            const FQuat Before=Joint;
            Orra::DistributeTwist(Arm,Long,Long,Joint,Tip,1.);
            Verify((Joint*Tip).AngularDistance(Before*Contact)<1.e-5 &&
                (Joint.RotateVector(Long)-Before.RotateVector(Long)).Size()<1.e-5,
                TEXT("Shaft rotation preserves end position and orientation"));
            return Joint.AngularDistance(Before);
        };
        Verify(Split(true,.7)>Split(false,.7) && Split(false,.7)>Split(false,0.),
            TEXT("Forearm pivot is freer than flexed knee, extended knee resists rotation"));
    }
    FOrraSim TestYard;
    TestYard.LayoutYard();
    TestYard.Enemies.Reset();
    auto AdvanceYard=[&](FOrraInput Command,int Steps)
    {
        for(int K=0;K<Steps;++K)
        {
            TestYard.Step(Command,DtYard);
            Command.Use=Command.Jump=false;
        }
    };
    FOrraInput Ahead;
    Ahead.Dir=FVector(1,0,0);Ahead.ForwardAxis=1;Ahead.Sprint=true;
    {
        auto Standing=TestYard;
        FOrraInput Rise; Rise.Jump=true;
        Standing.Step(Rise,DtYard);
        for(int Tick=0;Tick<51;++Tick)Standing.Step({},DtYard);
        Verify(Standing.SpringLeft>0 && Standing.Nell.Grounded && Standing.Nell.Pos.Z==0,
            TEXT("Yard jump begins with grounded support"));
        for(int Tick=0;Tick<42;++Tick)Standing.Step({},DtYard);
        Verify(!Standing.Nell.Grounded && Standing.Nell.Vel.Z>315 && Standing.SpringLeft==0,
            TEXT("Yard one jump tap releases the spring without a second input"));
        for(int Tick=0;Tick<63;++Tick)Standing.Step({},DtYard);
        Verify(Standing.Nell.Grounded && Standing.Landing>0 && Standing.SpringTime==0,
            TEXT("Yard jump lands before returning to rest"));
        {
            Orra::FRunLoad Run;
            Run.Step(148,0,true,DtYard,true);
            for(int Tick=0;Tick<35;++Tick)Run.Step(148+10*Tick,1190,true,DtYard,false);
            const float Push=Run.Launch.Value;
            for(int Tick=0;Tick<100;++Tick)Run.Step(540,0,true,DtYard,false);
            Verify(Push>.96f && Run.Carry.Value>.99f && Run.Launch.Value<.01f,
                TEXT("Yard sustained running lean survives the end of propulsion"));
            Run.Step(0,-1300,true,.075f,false);
            const float Remaining=Run.Carry.Value;
            Run.Step(0,0,true,.55f,false);
            Verify(Remaining>.52f && Remaining<.95f && Run.Carry.Value<.01f,
                TEXT("Yard chest carries through braking and settles at rest"));
            Run.Step(-480,1200,true,DtYard,true);
            Verify(Run.Launch.Value==0 && Run.Carry.Value==0,
                TEXT("Yard braking out of reverse does not cue a forward sprint"));
        }
        {
            bool Fixed=true;
            for(int I=-60;I<=60;I+=3)
            {
                const FVector Seat(4.,8.8,83.);
                const Orra::FFootPlant Step({0,8.8,86},{1.2,8.8,49.3},{-.8,8.8,10},
                    Seat,{double(I),12.,10.},FQuat::Identity,true);
                Fixed&=Step.Hip.Equals(Seat,1.e-5) && (Step.Ankle-Seat).Size()<76. &&
                    FMath::Abs((Step.Knee-Seat).Size()-FVector(1.2,0.,-36.7).Size())<1.e-4;
            }
            Verify(Fixed,TEXT("Yard unreachable foot targets shorten the step without moving a hip socket"));
        }
        Orra::FYardSpine Rig;
        {
            Orra::FTrunkPose Trim;
            Orra::FYardSpine ShoulderStudy;
            Trim.Set(TEXT("Left"),FRotator(0,9,6));
            ShoulderStudy.Solve(FQuat::Identity,FQuat::Identity,0,DtYard,true,Trim);
            const FVector Left(-1,-15.75,135.6),Right(-1,15.75,135.6);
            const FVector Socket=ShoulderStudy.Socket(0,Left);
            FVector Cloth=Left;
            FQuat Rotation;
            ShoulderStudy.Skin(Left.Z,Cloth,Rotation);
            Verify(Socket.X>Left.X+1.5 && Socket.Z>Left.Z+1 && Cloth.Equals(Socket,.001) &&
                ShoulderStudy.Socket(1,Right).Equals(Right,.001) && ShoulderStudy.Hip.Basis.IsIdentity(),
                TEXT("Yard left clavicle carries its yoke without moving the other shoulder or pelvis"));
            Trim.Set(TEXT("Reset"),FRotator::ZeroRotator);
            Trim.Set(TEXT("Pelvis"),FRotator(3,-9,5));
            ShoulderStudy.Solve(FQuat::Identity,FQuat::Identity,0,DtYard,true,Trim);
            Verify(ShoulderStudy.Hip.Basis.Rotator().Yaw< -8.9 && ShoulderStudy.Socket(0,Left).Equals(Left,.001) &&
                ShoulderStudy.Rotation[Orra::FYardSpine::Count].IsIdentity(),
                TEXT("Yard independent hip trim leaves sternum orientation and both clavicle channels free"));
        }
        const FQuat WaistQ=FRotator(-8,11,4).Quaternion(),ChestQ=FRotator(-28,-9,3).Quaternion();
        Rig.Support({1200,0,0},0,0,DtYard,true);
        Rig.Solve(WaistQ,ChestQ,.4f,DtYard,true);
        auto RealPoint=[&](FVector P)
        {
            FQuat Q;
            Rig.Skin(P.Z,P,Q);
            return Rig.Arc+ChestQ.RotateVector(P-FVector(0,0,99));
        };
        Verify(RealPoint({6,11,99}).Equals(WaistQ.RotateVector({6,11,0}),.001) &&
            RealPoint({6,11,135}).Equals(Rig.Arc+ChestQ.RotateVector({6,11,36}),.001),
            TEXT("Yard deforming bodice meets belt and shoulders without an offset"));
        // Test every loaded segment against its curved bind length. A
        // straight chord through the abdomen moves off-axis in a bend.
        double AxialError=0, RestArc=0;
        for(int k=0;k<Orra::FYardSpine::Count;k++)
        {
            const FVector X=Rig.RestAxis[k]+FVector(0,0,99),Y=Rig.RestAxis[k+1]+FVector(0,0,99);
            RestArc+=FVector::Dist(X,Y);
            AxialError+=FMath::Abs(FVector::Dist(RealPoint(X),RealPoint(Y))-FVector::Dist(X,Y));
        }
        Verify(AxialError<.001 && RestArc>36 && RestArc<37 && Rig.Rib.Basis.AngularDistance(Rig.Lumbar.Basis)>.04,
            TEXT("Yard spine bends under load without stretching the centreline"));
        {
            Orra::FYardSpine Actuated;
            Orra::FTrunkPose Curl;
            Curl.Effort[10]=Curl.Effort[11]=.9f;
            Actuated.Solve(FQuat::Identity,FQuat::Identity,0,DtYard,true,Curl);
            const double FreePitch=Actuated.Sternum.Rotator().Pitch;
            // Arc is the correction relative to a rigid rotated column.
            // Inspect the final shoulder centre in pelvis space.
            const FVector FreeEnd=Actuated.Arc+Actuated.Sternum.RotateVector(FVector(0,0,36));
            UE_LOG(LogTemp,Display,TEXT("YARD_FLEXION %.5f %.5f %.5f %.5f %.5f"),FreePitch,
                Actuated.Link[5].Basis.Rotator().Pitch,FreeEnd.X,Actuated.Muscle.Stretch[10],Actuated.Muscle.Stretch[0]);
            Verify(FreePitch< -12 && Actuated.Muscle.Stretch[10]<.98 && Actuated.Muscle.Stretch[0]>1.01 &&
                Actuated.Muscle.Fullness[0]>0 && Actuated.Hip.Basis.IsIdentity() &&
                Actuated.Link[5].Basis.Rotator().Pitch< -3 && FreeEnd.X>2 && FreeEnd.Z<36,
                TEXT("Yard paired abdominal shortening curls the visible ribs and lengthens the back above fixed hips"));
            for(int Band=0;Band<3;Band++)for(int Side=0;Side<2;Side++)
            {
                Orra::FYardSpine BeltRig;
                Orra::FTrunkPose Tight;
                Tight.WallDrive[Band][Side]=.84f;
                BeltRig.Solve(FQuat::Identity,FQuat::Identity,0,DtYard,true,Tight);
                const double H=Band==0?101.5:Band==1?105.:113.;
                FVector A(2.,Side?9.:-9.,H),B(2.,-A.Y,H);
                FQuat S;
                BeltRig.Skin(H,A,S);
                BeltRig.Skin(H,B,S);
                Verify(FMath::Abs(BeltRig.Muscle.ArcRatio[Band][Side]-1.)<1.e-6 &&
                    FMath::Abs(A.Y)<8.96 && FMath::Abs(FMath::Abs(B.Y)-9.)<.0001,
                    TEXT("Transversus contracts its own side of the fitted waist at the intended level"));
            }
            Curl.Brace=1;
            Actuated.Solve(FQuat::Identity,FQuat::Identity,0,DtYard,true,Curl);
            Verify(Actuated.Sternum.Rotator().Pitch>FreePitch+3,
                TEXT("Yard abdominal bracing reduces flexion at equal drive"));
            for(int Side=0;Side<2;Side++)
            {
                Orra::FTrunkPose Wind;
                Wind.Effort[4+Side]=Wind.Effort[7-Side]=.95f;
                Actuated.Solve(FQuat::Identity,FQuat::Identity,0,DtYard,true,Wind);
                Verify((Side?1:-1)*Actuated.Sternum.Rotator().Yaw>1.5,
                    TEXT("Yard crossed obliques drive opposite thoracic turns"));
            }
            for(int Frame=0;Frame<60;Frame++)
                Actuated.Solve(FQuat::Identity,FQuat::Identity,0,1.f/60.f,false);
            Verify(Actuated.Sternum.IsIdentity(.0001) && Actuated.Arc.Size()<.001 &&
                FMath::Abs(Actuated.Muscle.Longest-1.)<.001,
                TEXT("Yard residual tension releases continuously back to bind"));
        }
    }
    AdvanceYard({},30);
    Verify(TestYard.HemTension==0 && TestYard.HemOpen==0 && TestYard.HemGather==0 &&
        TestYard.HemTwist==0 && TestYard.Gait==0,TEXT("Yard resting skirt produces no strain or foot motion"));
    {
        FOrraMoisture Swatch;
        Swatch.EvaporationScale=0;
        Swatch.Hem=.6f;
        const float BeforeWick=Swatch.WaterKg();
        Swatch.Step(8,0,0,0,0);
        Verify(Swatch.Middle>.02f && FMath::Abs(Swatch.WaterKg()-BeforeWick)<.0001f,
            TEXT("Yard wicking conserves water across dissimilar panel areas"));
        Swatch.Saturate(1);
        Swatch.Step(9,0,0,0,0);
        Verify(Swatch.Load()>.70f && Swatch.Load()<.80f,
            TEXT("Yard free water drains while held water remains without evaporation"));
        Swatch.EvaporationScale=120;
        auto Ventilated=Swatch;
        Swatch.Step(20,0,0,0,0);
        Ventilated.Step(20,0,0,540,1);
        Verify(Ventilated.WaterKg()<Swatch.WaterKg() && Swatch.Upper<Swatch.Hem && Swatch.Load()>.1f,
            TEXT("Yard air movement and heat accelerate drying without an instant reset"));
        Swatch.Step(300,0,0,0,0);
        Verify(Swatch.Load()==0 && Swatch.AirScale(1)==1,TEXT("Yard drying restores dry mass and wind response"));
        auto ApronYard=TestYard;
        ApronYard.Nell.Pos=FVector(0,-1510,0);
        for(int K=0;K<120;++K)ApronYard.Step(Ahead,DtYard);
        Verify(ApronYard.Nell.Pos.X>300 && ApronYard.Fabric.Skirt(1)>.55f &&
            ApronYard.Fabric.Skirt(0)<.05f && ApronYard.Fabric.AirScale(1)<.7f,
            TEXT("Yard leaving shallow water keeps the hem heavy and the waist almost dry"));
        auto RainYard=TestYard;
        FOrraInput Shower;
        Shower.Soak=true;
        for(int K=0;K<240;++K)RainYard.Step(Shower,DtYard);
        Verify(RainYard.Fabric.Upper>.38f && RainYard.Fabric.Load()>.2f && RainYard.Fabric.Load()<.8f,
            TEXT("Yard rain gradually wets the whole outfit"));
    }
    auto WetSprint=TestYard;
    WetSprint.Fabric.Saturate(1);
    for(int K=0;K<32;++K)WetSprint.Step(Ahead,DtYard);
    AdvanceYard(Ahead,4);
    const double FirstPush=TestYard.Nell.Vel.X;
    AdvanceYard(Ahead,28);
    Verify(FirstPush>0 && FirstPush<25 && TestYard.Nell.Vel.X>180 && TestYard.Nell.Vel.X<340,
        TEXT("Yard sprint builds speed through the first supporting step"));
    Verify(WetSprint.Nell.Vel.X<TestYard.Nell.Vel.X && WetSprint.HemOpen<TestYard.HemOpen,
        TEXT("Yard retained water slows initial acceleration and skirt opening"));
    Verify(TestYard.HemOpen>0 && TestYard.HemOpen<TestYard.Nell.Vel.Size2D()/540. &&
        TestYard.HemTension>.08f,TEXT("Yard pleat opening trails the accelerating legs"));
    {
        // A/B one fixed update from the very same state. Remove just the
        // feedback load in B, leaving both integrators and all inputs intact.
        auto Taut=TestYard, Slack=TestYard;
        Slack.HemTension=0;
        FOrraInput TurnRight=Ahead;
        TurnRight.Dir=FVector(0,1,0);
        Taut.Step(TurnRight,DtYard);
        Slack.Step(TurnRight,DtYard);
        auto RelativeRate=[&](const FOrraSim& Model)
        {
            const float Speed=float(Model.Nell.Vel.Size2D());
            return (Model.Gait-TestYard.Gait)/(Speed*DtYard*Orra::YardStrideRate(Speed));
        };
        Verify(Taut.Nell.Vel.Y<Slack.Nell.Vel.Y && Taut.Nell.Yaw<Slack.Nell.Yaw &&
            RelativeRate(Taut)>RelativeRate(Slack),TEXT("Yard fabric load resists a pivot and shortens the step"));
    }
    AdvanceYard(Ahead,70);
    Verify(TestYard.HemOpen>.8f && TestYard.HemTension<.1f && TestYard.Nell.Vel.X>539,
        TEXT("Yard open folds permit sustained full pace"));
    {
        auto ReverseYard=TestYard;
        FOrraInput Reverse=Ahead;
        Reverse.Dir=-Ahead.Dir;
        // Check the overlap while weight is transferring. Braking and
        // reaching the opposite heading now take more than 200 ms.
        int LoadedAt=-1;
        for(int K=0;K<78;++K)
        {
            ReverseYard.Step(Reverse,DtYard);
            // Test both components beyond the free slack (4 cm and .14).
            // Combined resistance must exceed the translational pull alone.
            const float BeyondSlack=(ReverseYard.HemOffset.Size()-4.f)/22.f;
            if(LoadedAt<0 && ReverseYard.HemOffset.X>5 && ReverseYard.HemTension>BeyondSlack+.012f &&
                FMath::Abs(ReverseYard.HemTwist)>.16f && ReverseYard.Nell.Vel.X>0)LoadedAt=K;
        }
        UE_LOG(LogTemp,Display,TEXT("YARD reversal simultaneous load tick %d"),LoadedAt);
        Verify(LoadedAt>=0,
            TEXT("Yard hem momentum winds the skirt during a running reversal"));
        for(int K=0;K<235;++K)ReverseYard.Step({},DtYard);
        Verify(ReverseYard.HemTension==0 && ReverseYard.HemOpen<.001f && FMath::Abs(ReverseYard.HemTwist)<.001f,
            TEXT("Yard fabric settles without retaining a speed penalty"));
    }
    {
        // Hold geometry fixed and vary one input at a time before running
        // the same decisions through the movement simulation below.
        using MoveChoice=Orra::EVaultMove;
        using VaultInput=Orra::FVaultContext;
        VaultInput Rail;
        Rail.NormalSpeed=540;
        const auto OneHand=Orra::PlanVault(Rail);
        Verify(OneHand.Move==MoveChoice::Sweep && OneHand.LeftHand &&
               OneHand.Alternatives==2 && OneHand.Score>0 && OneHand.Drive>.99f,
            TEXT("Vault ranks the available left sweep above a step at speed"));
        auto Hands=Rail;
        Hands.LeftFree=false;
        const auto NoHands=Orra::PlanVault(Hands);
        Hands.RightFree=true;
        const auto OtherHand=Orra::PlanVault(Hands);
        Hands.LeftFree=true;
        const auto FirstFree=Orra::PlanVault(Hands);
        Hands.FreeSweeps=Orra::SinglePassesBeforeTuck;
        const auto BothHands=Orra::PlanVault(Hands);
        Verify(NoHands.Move==MoveChoice::Refuse && NoHands.Alternatives==0 && NoHands.Score==0 &&
               OtherHand.Move==MoveChoice::Sweep && !OtherHand.LeftHand &&
               FirstFree.Move==MoveChoice::Sweep && FirstFree.LeftHand &&
               BothHands.Move==MoveChoice::Tuck && BothHands.Alternatives==5,
            TEXT("Vault support follows gear occupancy on either hand"));
        {
            Orra::FVaultMotion FirstSweep,SecondSweep,ForwardTuck,FootAssist;
            auto DampRail=Rail;
            DampRail.Wetness=1.f;
            const auto StepPlan=Orra::PlanVault(DampRail);
            bool SupportTiming=true,JointRanges=true;
            for(int Frame=0;Frame<=120;++Frame)
            {
                const double Phase=Frame/120.;
                FirstSweep.Sample(Phase,OneHand,true,1.);
                SecondSweep.Sample(Phase,OtherHand,true,1.);
                ForwardTuck.Sample(Phase,BothHands,true,1.);
                FootAssist.Sample(Phase,StepPlan,true,.25);
                auto FootAt=[](const Orra::FVaultMotion& Transfer,bool Outside)
                {
                    return Transfer.Boot(Outside,{0,0,86},{0,0,0},{45,0,95},{200,0,0},
                        {1,0,0},{0,1,0},64.);
                };
                const auto FarBoot=FootAt(FootAssist,true);
                if(Phase>.44 && Phase<.55)
                    SupportTiming&=FarBoot.Load>.99 && FMath::Abs(FarBoot.Anchor.Z-105.)<.001 &&
                        FootAt(FootAssist,false).Load==0.;
                if(Phase>.33 && Phase<.58)
                    SupportTiming&=FootAt(ForwardTuck,true).Flight>.99 && FootAt(ForwardTuck,false).Flight>.99;
                for(bool Outside:{false,true})
                {
                    const auto A=FootAt(FirstSweep,Outside),B=FootAt(SecondSweep,Outside);
                    const auto C=FootAt(ForwardTuck,Outside);
                    JointRanges&=A.Bank==-B.Bank && A.Twist==-B.Twist && A.Knee==B.Knee &&
                        FMath::Max(A.Knee,C.Knee)<=133. && FMath::Max(FMath::Abs(A.Point),FMath::Abs(C.Point))<=46.;
                }
            }
            Verify(SupportTiming,TEXT("Step-support ankle holds the top and tuck frees both feet"));
            Verify(JointRanges,TEXT("Vault sweep mirrors the hip plane and both flight arcs respect hinge limits"));
        }
        Hands.FreeSweeps=0;
        Hands.TangentIntent=-.68f;
        const auto RightBrace=Orra::PlanVault(Hands);
        Hands.TangentIntent=0;
        Verify(RightBrace.Move==MoveChoice::Sweep && !RightBrace.LeftHand,
            TEXT("Leftward carry can put the right hand down with both palms free"));
        auto Narrow=Hands;
        Narrow.LeftRoom=Narrow.RightRoom=52.f;
        Verify(Orra::PlanVault(Narrow).Move==MoveChoice::Tuck &&
               Orra::PlanVault(Narrow).Alternatives==3,
            TEXT("Vault tucks in a lane without space to sweep either way"));
        Hands.AllowTuck=false;
        const auto Retry=Orra::PlanVault(Hands);
        Hands.AllowSweep=false;
        Verify(Retry.Move==MoveChoice::Sweep && Retry.LeftHand && Retry.Alternatives==4 &&
               Orra::PlanVault(Hands).Move==MoveChoice::Step &&
               Orra::PlanVault(Hands).Alternatives==2,
            TEXT("Rejected arcs rerank remaining contacts with a deterministic tie break"));
        Hands.AllowSweep=true;
        Hands.TangentIntent=.25f;
        const auto Redirect=Orra::PlanVault(Hands);
        Hands.LastMove=MoveChoice::Sweep;
        Hands.LastLeftHand=false;
        Hands.RecentPlan=.02f;
        const auto HoldSide=Orra::PlanVault(Hands);
        Hands.RecentPlan=.35f;
        Verify(Redirect.LeftHand && !HoldSide.LeftHand && Orra::PlanVault(Hands).LeftHand,
            TEXT("Small steering changes retain the last support briefly and then release it"));
        Hands.RecentPlan=.02f;
        Hands.RightFree=false;
        Verify(Orra::PlanVault(Hands).LeftHand && Orra::PlanVault(Hands).Move==MoveChoice::Sweep,
            TEXT("A newly occupied hand invalidates even a recent winning transition"));
        auto VaryRail=[&](float VaultInput::*Field,float Value)
        {
            auto Sample=Rail;
            Sample.*Field=Value;
            return Orra::PlanVault(Sample);
        };
        Verify(VaryRail(&VaultInput::Distance,28).Move==MoveChoice::Step &&
               VaryRail(&VaultInput::Distance,86).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::Depth,120).Move==MoveChoice::Mantle &&
               VaryRail(&VaultInput::Height,131).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::Headroom,92).Move==MoveChoice::Refuse,
            TEXT("Vault separates close steps, deep platforms and unreachable obstacles"));
        Verify(VaryRail(&VaultInput::Beyond,80).Move==MoveChoice::Step &&
               VaryRail(&VaultInput::Beyond,44).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::LandingDrop,37).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::LandingGrip,.2f).Move==MoveChoice::Refuse,
            TEXT("Vault checks landing distance, drop and traction before commitment"));
        Verify(VaryRail(&VaultInput::SurfaceSpeed,80).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::Stability,.4f).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::Grip,.2f).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::Wetness,1).Move==MoveChoice::Step &&
               VaryRail(&VaultInput::Load,1).Drive<OneHand.Drive,
            TEXT("Moving or weak supports block entry and water changes carry and support"));
        Verify(VaryRail(&VaultInput::SinceTurn,.03f).Move==MoveChoice::Step &&
               VaryRail(&VaultInput::ForwardIntent,0).Move==MoveChoice::Step &&
               VaryRail(&VaultInput::TangentSpeed,600).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::Alignment,.5f).Move==MoveChoice::Refuse &&
               VaryRail(&VaultInput::NormalSpeed,-80).Move==MoveChoice::Refuse,
            TEXT("Vault respects braking intent, recent turns and motion relative to the face"));
        Verify(VaryRail(&VaultInput::Recovery,1).Move==MoveChoice::Step &&
               VaryRail(&VaultInput::Fatigue,1).DurationScale>OneHand.DurationScale &&
               VaryRail(&VaultInput::LoadedFoot,1).DurationScale>OneHand.DurationScale,
            TEXT("Recovery, exertion and a support change affect the next transfer"));
    }
    {
        auto Pass=TestYard;
        auto ClearRail=[&](bool Both,int Count)
        {
            // Start a fresh approach but keep the preceding clearances.
            const int Previous=Pass.FreeSweeps;
            Pass=TestYard;
            Pass.FreeSweeps=Previous;
            Pass.YardSwordHeld=false;
            Pass.YardShieldHeld=false;
            Pass.Nell.Pos=FVector(478.,0.,0.);
            Pass.Nell.Vel=FVector(540,0,0);
            auto Cue=Ahead;
            Cue.Jump=true;
            Pass.Step(Cue,DtYard);
            if(Pass.Traverse!=TraversalMode::Vault || Pass.TuckVault()!=Both ||
                (!Both && !Pass.VaultPlan.LeftHand) || Pass.FreeSweeps!=Previous)return false;
            int Locks=0;
            for(int K=0;K<200 && Pass.Attached();++K)
            {
                const float L=Pass.PalmLoad(true),R=Pass.PalmLoad(false);
                if((!Both && R!=0) || (Pass.TraverseT>.76f && (L!=0 || R!=0)))return false;
                if(L==1.f && (!Both || R==1.f))++Locks;
                Pass.Step(Ahead,DtYard);
            }
            return Locks>=12 && Pass.VaultArrival && Pass.FreeSweeps==Count &&
                Pass.PalmLoad(true)==0 && Pass.PalmLoad(false)==0;
        };
        Verify(ClearRail(false,1) && ClearRail(false,2) && ClearRail(false,3) &&
            ClearRail(true,0) && ClearRail(false,1),
            TEXT("Free palms repeat single supports then share a tuck and unload before landing"));
    }
    {
        auto LaunchFrom=[&](float Speed,float Drive,bool Wet)
        {
            auto Scene=TestYard;
            Scene.Nell.Pos=FVector(478.,0.,0.);
            Scene.Nell.Vel=FVector(Speed,0,0);
            Scene.GroundDrive=FVector(Drive,0,0);
            if(Wet)Scene.Fabric.Saturate(1);
            auto Cue=Ahead;
            Cue.Jump=true;
            Scene.Step(Cue,DtYard);
            return Scene;
        };
        const auto WalkOver=LaunchFrom(148,0,false);
        auto FastOver=LaunchFrom(540,0,false);
        const auto CheckOver=LaunchFrom(335,-1210,false);
        const auto DriveOver=LaunchFrom(335,1110,false);
        const auto WetOver=LaunchFrom(540,0,true);
        Verify(FastOver.Traverse==TraversalMode::Vault && WalkOver.Traverse==TraversalMode::Vault &&
               FastOver.TraverseEnd.X>WalkOver.TraverseEnd.X+95 && DriveOver.TraverseEnd.X>CheckOver.TraverseEnd.X+55 &&
               WetOver.TraverseEnd.X<FastOver.TraverseEnd.X && WetOver.TraverseDuration>FastOver.TraverseDuration,
               TEXT("Yard rail exit responds to approach speed, drive, braking and wet cloth"));
        double Slowest=1000;
        for(int K=0;K<200 && FastOver.Attached();K++)
        {
            FastOver.Step(Ahead,DtYard);
            if(FastOver.TraverseT>.61f)Slowest=FMath::Min(Slowest,FastOver.Nell.Vel.X);
        }
        Verify(FastOver.VaultArrival && FastOver.Nell.Grounded && Slowest>250 &&
               FMath::IsNearlyEqual(FastOver.LandingSpeed,4.f*float(FastOver.Grip.Z-25.)/FastOver.TraverseDuration,1.f),
               TEXT("Yard fast leg transfer preserves horizontal momentum into landing"));
        Verify(FastOver.SideVault() && !WalkOver.SideVault() && !CheckOver.SideVault() &&
               DriveOver.SideVault(), TEXT("Yard separates a running side vault from a supported step"));
        auto WallJump=TestYard;
        WallJump.Nell.Pos=FVector(935,0,0);
        WallJump.Nell.Vel=FVector(540,0,0);
        auto Cue=Ahead;
        Cue.Jump=true;
        WallJump.Step(Cue,DtYard);
        Verify(WallJump.WallSpring && WallJump.SpringTime>.37f && WallJump.Nell.Grounded,
               TEXT("Yard approach into a high wall reserves a deeper support step"));
    }
    AdvanceYard(Ahead,85);
    Verify(TestYard.Nell.Grounded && FMath::Abs(TestYard.Nell.Pos.X-512.)<.02 && !TestYard.YardBlocked(TestYard.Nell.Pos),
        TEXT("Yard full sprint stops on the front of the timber obstacle"));
    FOrraInput Launch=Ahead;
    Launch.Jump=true;
    AdvanceYard(Launch,1);
    Verify(TestYard.Traverse==TraversalMode::Vault && TestYard.VaultOver,TEXT("Yard thin timber initiates a clearance vault"));
    AdvanceYard({},49);
    Verify(TestYard.HemGather>.85f,TEXT("Yard vault gathers the skirt before crossing the rail"));
    AdvanceYard({},137);
    Verify(TestYard.Nell.Grounded && TestYard.Nell.Pos.X>644 && FMath::Abs(TestYard.Nell.Pos.Z)<.02,
        TEXT("Yard vault ends on actual ground beyond the obstacle"));
    TestYard.Nell.Pos=FVector(1242,0,0);
    {
        auto CatchEntry=TestYard;
        CatchEntry.Step(Launch,DtYard);
        for(int K=0; K<120 && !CatchEntry.Attached(); ++K)CatchEntry.Step(Ahead,DtYard);
        Verify(CatchEntry.Traverse==TraversalMode::Catch && CatchEntry.TraverseT==0.f &&
            CatchEntry.Nell.Pos.Equals(CatchEntry.TraverseStart,.001),
            TEXT("Yard lip catch preserves the last flight endpoint on the acquiring tick"));
        CatchEntry.Step(Ahead,DtYard);
        Verify(CatchEntry.Traverse==TraversalMode::Catch &&
            FMath::IsNearlyEqual(CatchEntry.TraverseT,DtYard/CatchEntry.TraverseDuration,1.e-5f),
            TEXT("Yard lip catch consumes exactly one grip tick after acquisition"));
    }
    // Count the full standing gather, ascent and catch. Continue
    // holding forward after capture to verify it cannot auto-climb.
    AdvanceYard(Launch,FMath::CeilToInt((FOrraSim::YardGather+.66f)/DtYard));
    Verify(TestYard.Traverse==TraversalMode::Hang && FMath::Abs(TestYard.Nell.Pos.Z-42)<.02,
        TEXT("Yard high jump holds a ledge while forward stays pressed"));
    {
        auto Suspended=TestYard;
        auto& Support=Suspended.SupportForce;
        const double Charged=Support.Capacity(1000.,0.,false,.2);
        auto Expected=Support;
        Expected.Capacity(0.,0.,false,DtYard);
        Suspended.Step({},DtYard);
        const bool Single=Support.Stance.IsValidIndex(0) &&
            Support.Stance[0].Head==Expected.Stance[0].Head;
        for(int K=1;K<120;++K)Suspended.Step({},DtYard);
        Verify(Single && Suspended.Traverse==TraversalMode::Hang && Charged>100. &&
            Support.LastForceN<.001*Charged && Support.StoredJ<.001*Expected.StoredJ,
            TEXT("A sustained hang unloads the stance drive once per tick before release"));
    }
    FOrraInput Across;
    Across.RightAxis=1;
    AdvanceYard(Across,66);
    Verify(TestYard.Traverse==TraversalMode::Hang && TestYard.Nell.Pos.Y>30 &&
        FMath::Abs(TestYard.Grip.Y-TestYard.Nell.Pos.Y)<.01,TEXT("Yard lateral hand and body anchors travel together"));
    auto WetClimb=TestYard;
    WetClimb.Fabric.Saturate(1);
    WetClimb.Step(Launch,DtYard);
    AdvanceYard(Launch,1);
    Verify(WetClimb.Traverse==TraversalMode::Climb && WetClimb.TraverseDuration>TestYard.TraverseDuration &&
        WetClimb.Effort.Form<TestYard.Effort.Form,TEXT("Yard loaded pull-over takes extra work"));
    AdvanceYard({},46);
    Verify(TestYard.HemGather>.85f,TEXT("Yard climbing gathers the skirt as the knee rises"));
    Verify(TestYard.PressPhase(TestYard.TraverseT)==0 && FMath::Abs(TestYard.Nell.Pos.Z-42.f)<.1f,
        TEXT("Yard hands hold the lip while boots find separate supports"));
    AdvanceYard({},270);
    Verify(TestYard.Nell.Grounded && FMath::Abs(TestYard.Nell.Pos.Z-222.)<.01,
        TEXT("Yard ledge pull-over plants on the upper deck"));
    FOrraInput UseEdge;
    UseEdge.Use=true;
    AdvanceYard(UseEdge,249);
    Verify(TestYard.Traverse==TraversalMode::Hang,TEXT("Yard climb down from above leaves hands on the edge"));
    AdvanceYard(UseEdge,76);
    Verify(!TestYard.Attached() && TestYard.Nell.Grounded && TestYard.Nell.Pos.Z==0,
        TEXT("Yard release falls to ground without automatically catching again"));
    TestYard.Nell.Pos=FVector(475,-620,0);
    AdvanceYard(UseEdge,55);
    Verify(TestYard.Traverse==TraversalMode::Ladder && TestYard.RailStep==0,
        TEXT("Yard ladder entry works without movement input"));
    AdvanceYard(Ahead,90);
    const double Halfway=TestYard.Nell.Pos.Z;
    AdvanceYard({},70);
    Verify(Halfway>48 && TestYard.Nell.Pos.Z==60 && TestYard.RailStep==2 &&
        TestYard.Nell.Vel.IsNearlyZero(),TEXT("Yard upward release settles both feet on rungs"));
    AdvanceYard(Ahead,115);AdvanceYard({},222);
    Verify(TestYard.Nell.Grounded && TestYard.Nell.Pos.Z==300,TEXT("Yard ladder transfers onto its top deck"));
    for(float WetLevel : {0.f,1.f})
    {
        auto GapYard=TestYard;
        GapYard.Fabric.Saturate(WetLevel);
        for(int K=0;K<140 && GapYard.Nell.Pos.X<875.;++K)GapYard.Step(Ahead,DtYard);
        GapYard.Step(Launch,DtYard);
        Verify(GapYard.SpringTime>.21f && GapYard.SpringTime<.25f,
            TEXT("Yard last running support is shorter than the full standing gather"));
        bool Anticipated=false;
        for(int K=0;K<129;++K)
        {
            GapYard.Step(Ahead,DtYard);
            if(GapYard.Nell.Pos.X<1320 && GapYard.LandingIn<.2f && GapYard.Nell.Vel.Z<0)
                Anticipated=true;
        }
        Verify(Anticipated,TEXT("Yard descending legs prepare for the next gallery before crossing its edge"));
        Verify(GapYard.Nell.Pos.X>1330 && GapYard.Nell.Pos.Z==300 && GapYard.Nell.Grounded,
            WetLevel>0 ? TEXT("Yard saturated outfit still permits the gallery jump")
                       : TEXT("Yard full running jump lands on the opposite gallery with cloth feedback enabled"));
    }
    AdvanceYard(UseEdge,212);
    FOrraInput Back;
    Back.ForwardAxis=-1;
    AdvanceYard(Back,50);
    AdvanceYard({},73);
    Verify(TestYard.RailStep==3 && TestYard.Nell.Pos.Z==90 && TestYard.Nell.Vel.IsNearlyZero(),
        TEXT("Yard downward release settles both feet on rungs"));
    AdvanceYard(Back,206);
    Verify(TestYard.Nell.Grounded && TestYard.Nell.Pos.Z==0 && TestYard.Nell.Pos.X<500,
        TEXT("Yard top ladder mount descends and steps off at floor height"));
    FOrraInput RollAway;
    RollAway.Dir=FVector(-1,0,0);
    RollAway.Roll=RollAway.Evade=true;
    AdvanceYard(RollAway,1);AdvanceYard({},28);
    Verify(TestYard.Dash>0 && TestYard.HemGather>.85f,TEXT("Yard roll draws up the hem"));
}
{
    // Repeat the same solved pose and vary only the load. Re-seed each
    // trial so no previous motion can masquerade as static recruitment.
    using FLimb=FOrraLimbResponse;
    FOrraSim RecruitmentTrial;
    RecruitmentTrial.Yard=true;
    const FQuat Id=FQuat::Identity;
    auto Activity=[](const FLimb& Limb,int Group)
    {
        return Limb.Drive[FLimb::FirstMuscle+(Group-Limb.FirstGroup)].Value;
    };
    bool Holds=true, Selective=true, Prepares=true, Surface=true, Registered=true, Anchored=true;
    bool CrossSection=true;
    for(int SideId=0;SideId<2;++SideId)
    {
        const double Sgn=SideId?1.:-1.;
        FLimb Sleeve(true,{-1.,15.75*Sgn,135.6},{-3.88,21.915*Sgn,107.7},{8.015,26.673*Sgn,88.668});
        FLimb Leg(false,{0.,8.8*Sgn,86.},{1.2,8.8*Sgn,49.3},{-.8,8.8*Sgn,10.});
        {
            const auto& Tib=Leg.Path[OrraMuscle::Tibialis-Leg.FirstGroup];
            const auto& Per=Leg.Path[OrraMuscle::Fibularis-Leg.FirstGroup];
            const auto& Wrist=Sleeve.Path[OrraMuscle::Forearm-Sleeve.FirstGroup];
            const auto* Bind=OrraMuscle::Joint[SideId];
            const auto Offset=OrraMuscle::Limb[OrraMuscle::Forearm][SideId].B-Bind[2];
            Verify((Tib.B-Leg.End).Equals(FVector(5.7,-1.9*Sgn,-3.8),.0001) &&
                   (Per.B-Leg.End).Equals(FVector(9.,3.*Sgn,-5.9),.0001) &&
                   FMath::Abs(((Wrist.B-Sleeve.End)| (Sleeve.End-Sleeve.Hinge).GetSafeNormal())-
                              (Offset|(Bind[2]-Bind[1]).GetSafeNormal()))<.0001,
                   TEXT("Raised boot and wrist insertions preserve their own local frame"));
            // Displace the socket independently of a bent, rolling trunk.
            // A muscle rotating about the socket instead of its spinal
            // origin would give the same length before and after this move.
            Orra::FYardSpine BackRig;
            BackRig.Solve(FRotator(7,11,0).Quaternion(),FRotator(-28,-9,3).Quaternion(),.4f,1.f/60.f,true);
            const FQuat RollFrame=FRotator(119,44,8).Quaternion();
            const FVector PivotWorld(132.,-18.,75.), Base(0.,0.,Orra::FYardSpine::Base);
            FLimb::FSupport Support;
            Support.SetColumn(BackRig,RollFrame,PivotWorld);
            Support.Collar=RollFrame*BackRig.Sternum;
            auto CheckAttachment=[&](FLimb& Tissue,int Group,int Index)
            {
                const auto& Line=Tissue.Path[Group-Tissue.FirstGroup];
                const auto& Span=OrraMuscle::Limb[Group][SideId];
                FVector Axis=Base+Orra::FYardSpine::RestAt(Index);
                FQuat Skin;
                BackRig.Skin(Axis.Z,Axis,Skin);
                const FVector Fixed=PivotWorld+Support.Collar.RotateVector(
                    Axis-Base+Skin.RotateVector(Span.A-OrraAxial::Spine[Index]));
                Support.Body=Tissue.Arm?Support.Collar:RollFrame*BackRig.Link[0].Basis;
                for(double Lift:{0.,6.})
                {
                    const FVector Socket=PivotWorld+RollFrame.RotateVector(Tissue.Root-Base+FVector(1.,0.,Lift));
                    Tissue.Step(RecruitmentTrial,1.f/60.f,true,Socket,Support.Body,Tissue.Root,Id,Id,-10.,0.,Support);
                    const FVector Moving=Socket+Support.Body.RotateVector(Line.B-Tissue.Root);
                    Anchored&=FMath::Abs(Line.Ratio*Line.Rest-(Moving-Fixed).Size())<1.e-5;
                }
            };
            CheckAttachment(Sleeve,OrraMuscle::Latissimus,0);
            CheckAttachment(Sleeve,OrraMuscle::Serratus,8);
            CheckAttachment(Sleeve,OrraMuscle::Rhomboid,13);
            CheckAttachment(Leg,OrraMuscle::Iliopsoas,2);
            const int LevatorId=OrraMuscle::Levator-Sleeve.FirstGroup;
            auto NeckSpan=[&](double Rise)
            {
                BackRig.Cervical03=FTransform(Id,FVector(0.,0.,Rise));
                Support.SetColumn(BackRig,RollFrame,PivotWorld);
                Support.Body=Support.Collar;
                const FVector Socket=PivotWorld+RollFrame.RotateVector(Sleeve.Root-Base);
                Sleeve.Step(RecruitmentTrial,1.f/60.f,true,Socket,Support.Body,Sleeve.Root,Id,Id,-10.,0.,Support);
                return Sleeve.Path[LevatorId].Ratio;
            };
            const double Low=NeckSpan(0.);
            Verify(NeckSpan(1.)>Low+.018,TEXT("A moving C3 recruits the levator at the scapula"));

        }
        auto Pose=[&](FLimb& Limb,double Pad=0.)
        {
            Limb.Step(RecruitmentTrial,1.f/60.f,true,Limb.Root,Id,Limb.Root,Id,Id,-10.,0.,{Id,Id,Pad});
            for(int I=0;I<Limb.Groups;I++)
                Registered&=FMath::Abs(Limb.Path[I].Ratio-1.)<1.e-6;
        };
        RecruitmentTrial.Traverse=FOrraSim::ETraverse::Free;
        RecruitmentTrial.Nell.Grounded=false;
        RecruitmentTrial.Nell.Vel=FVector(0,0,-450.);
        RecruitmentTrial.LandingIn=1.f;
        Pose(Sleeve);
        const double FreeGrip=Activity(Sleeve,OrraMuscle::Forearm);
        RecruitmentTrial.Traverse=FOrraSim::ETraverse::Hang;
        RecruitmentTrial.Grip=Sleeve.End;
        RecruitmentTrial.Inward=FVector::ForwardVector;
        Pose(Sleeve);
        Holds&=Activity(Sleeve,OrraMuscle::Forearm)>FreeGrip+.5;
        Verify(Activity(Sleeve,OrraMuscle::Infraspinatus)>.05 &&
            Activity(Sleeve,OrraMuscle::Subscapularis)>.05 &&
            Activity(Sleeve,OrraMuscle::Supraspinatus)>.05 &&
            Activity(Sleeve,OrraMuscle::Rhomboid)>.05,TEXT("Loaded hand recruits cuff and scapular support"));
        RecruitmentTrial.Traverse=FOrraSim::ETraverse::Vault;
        RecruitmentTrial.TraverseT=.25f;
        RecruitmentTrial.VaultPlan.LeftHand=SideId==0;
        RecruitmentTrial.Grip+=Sleeve.End-RecruitmentTrial.VaultWristWorld(SideId==0);
        Pose(Sleeve);
        const double Planted=Activity(Sleeve,OrraMuscle::Triceps);
        RecruitmentTrial.VaultPlan.LeftHand=SideId!=0;
        Pose(Sleeve);
        Selective&=Planted>Activity(Sleeve,OrraMuscle::Triceps)+.5;

        RecruitmentTrial.Traverse=FOrraSim::ETraverse::Free;
        RecruitmentTrial.LandingIn=.01f;
        RecruitmentTrial.LandingBoot=SideId?-1.f:1.f;
        Pose(Leg);
        const double Lead=Activity(Leg,OrraMuscle::Vastus);
        RecruitmentTrial.LandingBoot*=-1.f;
        Pose(Leg);
        Prepares&=Lead>Activity(Leg,OrraMuscle::Vastus)+.08;
        RecruitmentTrial.Nell.Grounded=true;
        RecruitmentTrial.Nell.Vel=FVector::ZeroVector;
        Pose(Leg,1.);
        Verify(Activity(Leg,OrraMuscle::Brevis)>.03 && Activity(Leg,OrraMuscle::Gracilis)>.03 &&
            Activity(Leg,OrraMuscle::Fibularis)>.03 && Activity(Leg,OrraMuscle::TibPosterior)>.03,
            TEXT("Boot contact loads medial thigh and both ankle stabilisers"));
        {
            // Disable one leg drive at a time with no change in pitch or
            // ground pressure. Probe actual vertices near both insertions.
            FOrraFoot Boot;
            auto Responds=[&](const FVector& Site,bool Posterior)
            {
                int32 Idx=0;
                for(int32 I=1;I<Boot.Skin.Num();++I)
                    if((Boot.Skin[I].Rest-Site).SizeSquared()<(Boot.Skin[Idx].Rest-Site).SizeSquared())Idx=I;
                auto Sample=[&](bool Cut)
                {
                    Boot.Step({},1./60.,Cut,0.,0.,0.,0.,0.,0.);
                    return Boot.Deform(Boot.Skin[Idx].Rest,Idx);
                };
                const FVector Rest=Sample(true);
                const FOrraFoot::FDrive Both{Activity(Leg,OrraMuscle::Calf),Activity(Leg,OrraMuscle::Tibialis)};
                Boot.Motor=Both;
                const FVector Active=Sample(false);
                if(!Sample(true).Equals(Rest,1.e-6))return false;
                Boot.Motor=Both;
                if(Posterior)Boot.Motor.Calf=0.;
                else Boot.Motor.Shin=0.;
                const FVector Change=Active-Sample(false);
                return (Posterior? -Change.X:Change.Z)>.0001;
            };
            Verify(Boot.Read(Sgn) && !Boot.Skin.IsEmpty() && Responds(Boot.Achilles,true) &&
                Responds(Boot.Tibialis,false),TEXT("Per-leg calf and shin forces move fitted boot vertices and reset on cuts"));
        }
        TArray<FLimb::FSample> Samples;
        const FVector P=FMath::Lerp(Leg.Root,Leg.Hinge,.58)+FVector(3.,0.,0.);
        Leg.Bind(Samples,0,P,FVector::ForwardVector,FVector::UpVector);
        if(Samples.Num()!=1){Surface=false;continue;}
        FVector Loaded=P,Disabled=P;
        FQuat LoadedQ=Id,DisabledQ=Id;
        Leg.Apply(Samples[0],Loaded,LoadedQ);
        Leg.Drive[FLimb::FirstMuscle+(OrraMuscle::Vastus-Leg.FirstGroup)].Reset(0.f);
        Leg.Apply(Samples[0],Disabled,DisabledQ);
        Surface&=(Loaded-Disabled).Size()>.001 && LoadedQ.AngularDistance(DisabledQ)>1.e-5;
        // Same activation and bone pose. Change cross section at constant
        // length, then remove the measured fan at unchanged motor force.
        const int Pec=OrraMuscle::Pectoral-Sleeve.FirstGroup;
        const FVector Rib(9.,6.*Sgn,128.);
        auto Shift=[&](double Scale)
        {
            auto Spec=OrraTissue::Limb[OrraMuscle::Pectoral][SideId];
            Spec.PeakN*=Scale; Spec.MuscleKg*=Scale; Spec.TendonKg*=Scale;
            Spec.StiffNPerM*=Scale; Spec.DampingNsPerM*=Scale;
            Orra::FMotorUnit Unit;
            Unit.Advance(Spec,.35,1.,1./60.,true);
            const double Force=Unit.Advance(Spec,.36,.995,1./60.,false);
            Sleeve.Drive[FLimb::FirstMuscle+Pec].Reset(FLimb::Load(OrraMuscle::Pectoral,Force));
            TArray<FLimb::FSample> FanSamples;
            Sleeve.Bind(FanSamples,0,Rib,FVector::ForwardVector,FVector::UpVector,true);
            FVector Pos=Rib;
            FQuat Q=Id;
            if(!FanSamples.IsEmpty())Sleeve.Apply(FanSamples[0],Pos,Q);
            return Pos;
        };
        const FVector Nominal=Shift(1.),Larger=Shift(1.5);
        Sleeve.Path[Pec].Regions.Reset();
        CrossSection&=FVector::Dist(Nominal,Larger)>.0001 && FVector::Dist(Shift(1.5),Larger)>.0001;
    }
    Verify(Registered,TEXT("Night limb attachments have unit length ratios in both fitted bind poses"));
    Verify(Anchored,TEXT("A moving socket leaves latissimus, serratus and iliopsoas origins on their rolled spinal links"));
    Verify(Holds,TEXT("A stationary hanging hand sustains forearm activity"));
    Verify(Selective,TEXT("Vault loads only the selected triceps at matched wrist proximity"));
    Verify(Prepares,TEXT("The committed landing boot preactivates its knee extensors before contact"));
    Verify(Surface,TEXT("Disabling the loaded vastus changes both stocking position and shading frame"));
    Verify(CrossSection,TEXT("Pectoral strength and measured cross sections independently deform both sides of the bodice"));
}
