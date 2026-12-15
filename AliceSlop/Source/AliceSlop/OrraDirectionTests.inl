// Drive the same keyboard/stick conversion as play. Camera yaw, strafe
// and input device vary independently on an empty copy of the Yard floor.
{
    constexpr float D=1.f/120.f;
    FOrraSim Floor;
    Floor.LayoutYard();
    Floor.Enemies.Reset();
    Floor.Walls.Reset();
    Floor.Ladders.Reset();
    Floor.Decks.SetNum(1);
    Floor.Nell.Pos=FVector(400,0,0);
    constexpr float Camera=37.f;
    const FVector View=Orra::Forward(Camera);
    Floor.Nell.Yaw=Camera;
    auto Advance=[](FOrraSim& Run,FOrraInput In,int Steps)
    {
        for(int It=0;It<Steps;++It)
        {
            Run.Step(In,1.f/120.f);
            In.Jump=In.Evade=In.Burst=In.Roll=false;
        }
    };
    bool Walk=true,Jog=true,RunFast=true,Low=true,Turn=true,Arc=true,Flick=true,Launch=true;
    bool Evasions[]={true,true,true};
    bool Controls=true,Committed=true,Paired=true,BoundArc=true,BoundCarry=true;
    double SprintRange=0.;
    for(int Octant=0;Octant<8;++Octant)
    for(float Azimuth:{0.f,Camera})
    for(bool Fixed:{false,true})
    for(bool Analog:{false,true})
    {
        const FVector Dir=Orra::Forward(Azimuth+45.f*Octant);
        const FVector Side(-Dir.Y,Dir.X,0);
        const FVector Local=Orra::Forward(45.f*Octant);
        const auto Axes=Orra::FMoveAxes::Read(!Analog && Local.X>.5,!Analog && Local.X<-.5,
            !Analog && Local.Y>.5,!Analog && Local.Y<-.5,Analog?float(Local.X):0.f,Analog?float(Local.Y):0.f);
        FOrraInput Input;
        Axes.Apply(Input,Azimuth,Orra::Forward,true);
        Input.Strafe=Fixed;
        Controls&=Input.Dir.Equals(Dir,1.e-5) && Input.Yaw==Azimuth && Axes.StickActive==Analog;
        double Previous=0;
        for(int PaceIndex=0;PaceIndex<4;++PaceIndex)
        {
            auto Run=Floor;
            auto Move=Input;
            Move.Sneak=PaceIndex==0;
            Move.Sprint=PaceIndex==3;
            Orra::FMoveAxes::ApplyJog(Move,PaceIndex==2,Run.Attached());
            Advance(Run,Move,130);
            const auto& Body=Run.Nell;
            const double Along=Body.Vel|Dir;
            const bool Straight=FMath::Abs((Body.Pos-Floor.Nell.Pos)|Side)<.25 && Body.Grounded;
            Turn&=(Orra::Forward(Body.Yaw)|(Fixed?Orra::Forward(Azimuth):Dir))>.992;
            if(PaceIndex==0)
            {
                Move.Dir=FVector::ZeroVector;
                Low&=Straight && Body.Sneak && Along>97;
                Advance(Run,Move,90);
                Low&=Body.Sneak && Body.Vel.Size()<1;
                Advance(Run,{},40);
                Low&=!Body.Sneak;
                continue;
            }
            if(PaceIndex==1)Walk&=Straight && FMath::Abs(Along-Orra::YardWalkSpeed)<1.;
            if(PaceIndex==2)Jog&=Straight && FMath::Abs(Along-297)<1.;
            if(PaceIndex==3)RunFast&=Straight && FMath::Abs(Along-540)<1.;
            Move.Jump=true;
            Advance(Run,Move,1);
            Move.Jump=false;
            for(int T=0;Body.Grounded && T<105;++T)Run.Step(Move,D);
            const FVector Point=Body.Pos;
            Launch&=!Body.Grounded && (Run.LaunchPlanar|Dir)>Along-1. && Body.Vel.Z>290;
            bool Fell=false;
            for(int T=0;!Body.Grounded && T<131;++T)
            {
                Run.Step({},D);
                Fell|=Body.Vel.Z<0;
            }
            const double Range=(Body.Pos-Point)|Dir;
            if(Octant==0 && Azimuth==Camera && Fixed && !Analog && PaceIndex==3)SprintRange=Range;
            Arc&=Fell && Body.Grounded && Run.Landing>0 && Run.LandingBoot==0.f && Run.LaunchPlanar.IsNearlyZero() &&
                Range>Previous+15 && FMath::Abs((Body.Pos-Point)|Side)<.25;
            Previous=Range;
        }
        auto Brief=Floor;
        Input.Jump=true;
        Brief.Step(Input,D);
        Input.Jump=false;
        Advance(Brief,{},96);
        Flick&=!Brief.Nell.Grounded && (Brief.LaunchPlanar|Dir)>70;
        for(int Action=0;Action<3;++Action)
        {
            auto Evader=Floor;
            auto Cmd=Input;
            Cmd.Evade=true;
            Cmd.Roll=Action==1;
            Cmd.Burst=Action==2;
            Evader.Step(Cmd,D);
            const auto Kind=Action==0?FOrraSim::EDodge::Step:Action==1?FOrraSim::EDodge::Roll:FOrraSim::EDodge::Burst;
            const double Extent=Evader.DodgeRange;
            Evasions[Action]&=Evader.Dash>0 && Evader.DodgeStyle==Kind && (Evader.SlipDir|Dir)>.999;
            // Turn the camera after the tap. Neither the committed world
            // direction nor the lead boot should follow the new heading.
            auto Redirect=Input;
            Axes.Apply(Redirect,Azimuth+135.f,Orra::Forward,true);
            Advance(Evader,Redirect,6);
            Committed&=(Evader.SlipDir|Dir)>.999 && (Evader.DodgeFacing|View)>.999;
            if(Azimuth==Camera && Cmd.Burst)
            {
                const FVector Right(-View.Y,View.X,0);
                const auto Lane=Orra::FEvasionLane::Project(Evader.SlipDir,Evader.DodgeFacing,Right);
                const bool LeadLeft=Octant==0 || Octant>=5;
                const bool Relay=Octant!=0 && Octant!=4;
                Paired&=(Lane.Lead()>0)==LeadLeft && Lane.Lateral()==Relay;
                for(bool LeftBoot:{false,true})
                {
                    const bool FirstFoot=Lane.Lead()==(LeftBoot?1.f:-1.f);
                    const auto Early=Lane.Transfer(false,true,FirstFoot,.3f);
                    const auto Late=Lane.Transfer(false,true,FirstFoot,.7f);
                    const bool Twice=Relay || LeftBoot==LeadLeft;
                    Paired&=(Early.Fraction<1)==Twice && Late.Fraction==1 &&
                        (Twice?Early.Down<Late.Off:Early.Off==Late.Off);
                }
            }
            if(Action==0)
            {
                // Sample the real pawn, including the split tick that
                // leaves the last toe. Clearance from lifted shoes alone
                // must not satisfy a flight regression.
                double Peak=0.;
                int FreeSamples=0;
                BoundCarry&=FMath::Abs(Extent-145.)<.01 && FMath::Abs(Evader.DodgeTime-.80f)<.0001f;
                for(int Tick=0;Tick<100;++Tick)
                {
                    Evader.Step({},D);
                    const auto& Body=Evader.Nell;
                    const double Height=Body.Pos.Z-Floor.Nell.Pos.Z;
                    const double Air=double(Evader.DodgeTime-Evader.Dash)-.268;
                    if(Air>0. && Air<.300)
                    {
                        const double Expected=.5*FOrraSim::YardGravity*Air*(.300-Air);
                        BoundArc&=!Body.Grounded && FMath::Abs(Height-Expected)<.025 &&
                            FMath::Abs(Body.Vel.Z-FOrraSim::YardGravity*(.150-Air))<.25;
                        if(Air>D)BoundCarry&=FMath::Abs((Body.Vel|Dir)-145./(.80*.604))<.25;
                        Peak=FMath::Max(Peak,Height);
                        ++FreeSamples;
                    }
                    else BoundArc&=Body.Grounded && FMath::Abs(Height)<.01;
                }
                BoundArc&=Peak>15.2 && Peak<15.31 && FreeSamples==36;
                BoundCarry&=Evader.Nell.Vel.Size()<.1 && Evader.Landing==0.f && Evader.AirTime==0.f;
            }
            else Advance(Evader,{},156);
            const FVector Delta=Evader.Nell.Pos-Floor.Nell.Pos;
            Evasions[Action]&=Extent>80 && FMath::Abs((Delta|Dir)-Extent)<5. && FMath::Abs(Delta|Side)<.1 &&
                Evader.Nell.Grounded && Evader.Dash<=0 && Evader.Settle<=0;
        }
    }
    auto Vertical=Floor;
    auto AttentionTest=Floor;
    AttentionTest.LastTravel=-View;
    const bool Behind=FMath::IsNearlyZero(Orra::TravelLook(AttentionTest,Camera));
    AttentionTest.LastTravel=Orra::Forward(Camera+90);
    const float Rightward=Orra::TravelLook(AttentionTest,Camera);
    AttentionTest.LastTravel=Orra::Forward(Camera-90);
    Verify(Behind && Rightward>15 && Rightward<35 &&
        FMath::IsNearlyEqual(Orra::TravelLook(AttentionTest,Camera),-Rightward,.01f),
        TEXT("Yard look anticipates visible turns and ignores travel behind Nell"));
    FOrraInput Go;
    Go.Jump=true;
    Advance(Vertical,Go,106);
    Verify(!Vertical.Nell.Grounded && Vertical.Nell.Pos.Z>10 && Vertical.LaunchPlanar.IsNearlyZero() &&
        FVector::Dist2D(Vertical.Nell.Pos,Floor.Nell.Pos)<.1,TEXT("Yard straight jump has no planar drift"));
    double Peaks[3]={};
    for(int Way=0;Way<3;++Way)
    {
        auto Trial=Floor;
        FOrraInput LeapInput{};
        LeapInput.Yaw=Camera;
        LeapInput.Strafe=LeapInput.Sprint=true;
        LeapInput.Dir=Orra::Forward(Camera+90*Way);
        Advance(Trial,LeapInput,130);
        LeapInput.Jump=true;
        for(int Tick=0;Tick<150;++Tick)
        {
            Trial.Step(LeapInput,D);
            LeapInput.Jump=false;
            Peaks[Way]=FMath::Max(Peaks[Way],Trial.Nell.Pos.Z);
        }
    }
    Verify(Peaks[0]>Peaks[1]+3 && Peaks[1]>Peaks[2]+3 && Peaks[2]>60,
        TEXT("With facing locked, equal-speed forward, lateral and retreat launches have distinct arcs"));
    auto Broad=Floor;
    FOrraInput FromStand{};
    FromStand.Dir=View; FromStand.Yaw=Camera; FromStand.Strafe=FromStand.Sprint=FromStand.Jump=true;
    Advance(Broad,FromStand,54);
    const bool SetFeet=Broad.Nell.Grounded && FVector::Dist2D(Floor.Nell.Pos,Broad.Nell.Pos)<1.;
    FromStand.Jump=false;
    Advance(Broad,FromStand,42);
    Verify(SetFeet && Broad.RestLaunch>.99f && !Broad.Nell.Grounded && (Broad.LaunchPlanar|View)>100.,
        TEXT("Held direction from rest builds forward momentum only after the planted gather"));
    auto Approach=Floor;
    Advance(Approach,FromStand,130);
    auto OppositeFoot=Approach;
    OppositeFoot.Gait+=PI;
    FromStand.Jump=true;
    Advance(Approach,FromStand,102);
    Advance(OppositeFoot,FromStand,102);
    Verify(!Approach.Nell.Grounded && Approach.RunningLead*OppositeFoot.RunningLead==-1.f &&
        Approach.LandingBoot==Approach.RunningLead && OppositeFoot.LandingBoot==OppositeFoot.RunningLead &&
        Approach.Nell.Pos.Equals(OppositeFoot.Nell.Pos,.01) && !Approach.DashJump && !OppositeFoot.DashJump,
        TEXT("Half a stride swaps the driving knee and receiving boot without changing running range"));
    // Compare toe-off to touchdown only. The approach and any distance
    // covered by the burst before pressing jump must not inflate the range.
    bool DashLoad=true,DashCost=true,DashFlight=true,DashLand=true,DashReset=true;
    for(int Variant=0;Variant<7;++Variant)
    {
        auto Trial=Floor;
        auto RunIn=FromStand;
        RunIn.Jump=false;
        Advance(Trial,RunIn,62+Variant*13);
        if(Variant==6)Trial.Gait+=PI;
        FOrraInput Tap{};
        Tap.Burst=true;
        Tap.Yaw=Camera;
        if(Variant!=0)Tap.Dir=View;
        const float Paid=Trial.Effort.Burst-.25f;
        if(Variant==2 || Variant==4)
        {
            Advance(Trial,Tap,30);
            DashLoad&=Trial.Dash>0 && Trial.Nell.Grounded && !Trial.DashJump;
            if(Variant==2)Tap={}; // The other trial presses burst again with jump.
        }
        Tap.Jump=true;
        Trial.Step(Tap,D);
        const auto& Body=Trial.Nell;
        DashCost&=FMath::Abs(Trial.Effort.Burst-Paid)<.01f;
        DashLoad&=Trial.DashJump && Body.Grounded && Trial.SpringLeft>0 && Trial.Dash<=0;
        auto Release=[&]()
        {
            const float Before=Trial.Effort.Burst;
            FOrraInput ReverseInput{};
            if(Variant==4 && Trial.SpringTime>0)
            {
                ReverseInput.Dir=-View;
                ReverseInput.Yaw=Camera+180;
            }
            Trial.Step(ReverseInput,D);
            DashCost&=Trial.Effort.Burst>=Before-.001f;
        };
        // Check the support duration at several approach speeds. Allow the
        // support time selected by the sim, with a separate upper bound.
        const float Planned=Trial.SpringTime;
        const int Budget=FMath::CeilToInt(Planned/D)+1;
        DashLoad&=Planned>0.f && Planned<1.25f;
        int Loading=0;
        for(;Loading<Budget && Body.Grounded;++Loading)
        {
            DashLoad&=Trial.DashJump;
            Release();
        }
        const FVector Takeoff=Body.Pos;
        const FVector ReleasedVelocity=Trial.LaunchPlanar;
        DashFlight&=!Body.Grounded && Body.Vel.Z>0 && (Trial.LaunchPlanar|View)>540.;
        bool Descending=false;
        for(int Tick=0;Tick<150 && !Body.Grounded;++Tick)
        {
            DashFlight&=Trial.DashJump && (Body.Vel|View)>540.;
            Descending|=Body.Vel.Z<0;
            Release();
        }
        const FVector Span=Body.Pos-Takeoff;
        const double Across=FMath::Abs(Span.Y*View.X-Span.X*View.Y);
        UE_LOG(LogTemp,Display,TEXT("YARD_DASH_TEST %d load=%.3f launch=%.2f distance=%.2f lateral=%.3f"),
            Variant,(Loading+1)*D,ReleasedVelocity|View,Span|View,Across);
        // With lateral entry a small residual side velocity is physical.
        // Preserve the launch heading, including on input reversal.
        DashFlight&=Descending && SprintRange>0. && (Span|View)>SprintRange+20. &&
            Across<(Variant==6?12.:.25) && (Span.GetSafeNormal2D()|ReleasedVelocity.GetSafeNormal2D())>.99999;
        DashLand&=Body.Grounded && Trial.Landing>0 && Trial.DashJump;
        for(int Tick=0;Tick<180;++Tick)
        {
            Release();
            DashLand&=Trial.DashJump==(Trial.Landing>0 || Trial.DashRollTime>=0);
        }
        Advance(Trial,Go,106);
        DashReset&=!Trial.DashJump && !Body.Grounded && Trial.LaunchPlanar.IsNearlyZero();
    }
    Verify(DashLoad,TEXT("Forward dash jump loads on a running tap, mid-burst and at speed"));
    Verify(DashCost,TEXT("Linking a jump pays for exactly one burst"));
    Verify(DashFlight,TEXT("Released forward dash jump carries faster and farther than a sprint jump"));
    Verify(DashLand,TEXT("Long jump persists through touchdown and clears when landing ends"));
    Verify(DashReset,TEXT("A later ordinary jump leaves vertically without residual dash drive"));
    auto Interrupted=Floor;
    FOrraInput DashTap=FromStand;
    DashTap.Jump=false;
    Advance(Interrupted,DashTap,110);
    DashTap.Jump=DashTap.Burst=true;
    Interrupted.Step(DashTap,D);
    Interrupted.Stun=.15f;
    Interrupted.Step({},D);
    Verify(!Interrupted.DashJump && Interrupted.DashDrive.IsNearlyZero() &&
        Interrupted.SpringLeft<=0 && Interrupted.Nell.Grounded,
        TEXT("Interruption releases the dash gather before takeoff"));
    bool DashOnly=true;
    // Attempt both a simultaneous press and a jump after commitment.
    for(int Case=0;Case<10;++Case)
    for(int Delay:{0,12})
    {
        auto Trial=Floor;
        FOrraInput Tap{};
        Tap.Yaw=Camera;
        Tap.Dir=Case<7?Orra::Forward(Camera+45.f*(Case+1)):View;
        Tap.Evade=true;
        Tap.Roll=Case==7;
        Tap.Burst=Case<7 || Case==9;
        auto OtherEntry=FromStand;
        OtherEntry.Jump=false;
        Advance(Trial,OtherEntry,110);
        if(Case==9)Trial.Effort.Burst=0;
        if(Delay)
        {
            Advance(Trial,Tap,Delay);
            Tap={};
            Tap.Dir=View;
        }
        Tap.Jump=true;
        for(int Tick=0;Tick<150;++Tick)
        {
            Trial.Step(Tap,D);
            Tap={};
            DashOnly&=!Trial.DashJump;
        }
    }
    Verify(DashOnly,TEXT("Side, diagonal and backward bursts, rolls, steps and denied bursts cannot long jump"));
    auto Retreat=Floor;
    Go={}; Go.Evade=true;
    Advance(Retreat,Go,100);
    Verify(((Retreat.Nell.Pos-Floor.Nell.Pos)|View)<-90,TEXT("Yard neutral step retreats relative to current facing"));
    Verify(Controls,TEXT("Yard keys and stick map to all octants at each camera heading"));
    Verify(Committed,TEXT("Yard evasion keeps its direction and facing through camera changes"));
    Verify(BoundArc,TEXT("Yard short step leaves the deck, follows gravity and plants across all octants"));
    Verify(BoundCarry,TEXT("Yard short step conserves planar speed in flight and finishes its own recovery"));
    Verify(Paired,TEXT("Yard lateral and diagonal dashes repeat both boot transfers"));
    Verify(Walk,TEXT("Yard walks in eight directions at two view headings"));
    Verify(Jog,TEXT("Yard intermediate run in eight directions"));
    Verify(RunFast,TEXT("Yard full run in eight directions"));
    Verify(Low,TEXT("Yard creeps, stops low and rises in eight directions"));
    Verify(Turn,TEXT("Yard free turns and held facing diverge as requested"));
    Verify(Launch,TEXT("Yard jump preserves requested launch velocity through takeoff"));
    Verify(Arc,TEXT("Yard directional jumps travel farther at each pace, fall and land after release"));
    Verify(Flick,TEXT("Yard direction tapped with jump survives the gather"));
    Verify(Evasions[0],TEXT("Yard recovers from eight-way quick steps including both sidesteps"));
    Verify(Evasions[1],TEXT("Yard rolls in eight directions at expected range"));
    Verify(Evasions[2],TEXT("Yard dashes in eight directions at expected range"));
    {
        // Speed at 120 Hz through a start from rest and a release at pace.
        // Limits for the walk come from the gait record in Nell-Movement.md.
        // The sprint and guard limits only hold their existing response.
        struct FStartStop
        {
            float Pace=0,To90=0,Push=0,StepTime=0,StepPace=0,StepTravel=0,Boot=0;
            float StopTime=0,StopTravel=0,Brake=0,Half=0;
        };
        auto Measure=[&](FVector Heading,bool Sprint,bool Guard,bool Low)
        {
            FStartStop Out;
            auto Run=Floor;
            FOrraInput Go;
            Go.Dir=Heading; Go.Yaw=Camera; Go.Sprint=Sprint; Go.Guard=Guard; Go.Sneak=Low; Go.Strafe=true;
            FOrraInput Halt;
            Halt.Yaw=Camera; Halt.Sneak=Low; Halt.Strafe=true;
            if(Low)Advance(Run,Halt,90);
            const FVector From=Run.Nell.Pos;
            double Last=0;
            for(int Tick=1;Tick<=300;++Tick)
            {
                const float Boot=Run.StartBoot;
                Run.Step(Go,D);
                const double Now=Run.Nell.Vel.Size2D();
                Out.Push=FMath::Max(Out.Push,float((Now-Last)/D));
                if(Tick==1)Out.Boot=Run.StartBoot;
                if(Boot!=0.f && Run.StartBoot==0.f && Out.StepTime==0.f)
                {
                    Out.StepTime=Tick*D;
                    Out.StepPace=float(Now);
                    Out.StepTravel=float(FVector::Dist2D(From,Run.Nell.Pos));
                }
                Last=Now;
            }
            Out.Pace=float(Last);
            auto Again=Floor;
            if(Low)Advance(Again,Halt,90);
            for(int Tick=1;Tick<=300 && Out.To90==0.f;++Tick)
            {
                Again.Step(Go,D);
                if(Again.Nell.Vel.Size2D()>=.9*Out.Pace)Out.To90=Tick*D;
            }
            const FVector Released=Run.Nell.Pos;
            for(int Tick=1;Tick<=300;++Tick)
            {
                Run.Step(Halt,D);
                const double Now=Run.Nell.Vel.Size2D();
                Out.Brake=FMath::Max(Out.Brake,float((Last-Now)/D));
                if(Out.Half==0.f && Now<=.5*Out.Pace)Out.Half=Tick*D;
                if(Out.StopTime==0.f && Now<1.)
                {
                    Out.StopTime=Tick*D;
                    Out.StopTravel=float(FVector::Dist2D(Released,Run.Nell.Pos));
                }
                Last=Now;
            }
            return Out;
        };
        const FVector Right(-View.Y,View.X,0);
        const FStartStop Stroll=Measure(View,false,false,false),Dash=Measure(View,true,false,false);
        const FStartStop Ward=Measure(View,false,true,false),Creep=Measure(View,false,false,true);
        const FStartStop Across=Measure(Right,false,false,false),Away=Measure(-Right,false,false,false);
        for(const auto* Each:{&Stroll,&Creep,&Ward,&Dash})
            UE_LOG(LogTemp,Display,TEXT("YARD_START_TEST pace=%.1f to90=%.3f push=%.0f step=%.3f at=%.1f travel=%.1f boot=%.0f stop=%.3f half=%.3f distance=%.1f brake=%.0f"),
                Each->Pace,Each->To90,Each->Push,Each->StepTime,Each->StepPace,Each->StepTravel,Each->Boot,
                Each->StopTime,Each->Half,Each->StopTravel,Each->Brake);
        Verify(FMath::Abs(Stroll.Pace-Orra::YardWalkSpeed)<1. && Stroll.To90>.42f && Stroll.To90<.66f &&
               Stroll.Push<300.f,TEXT("Yard walk from rest gains pace over about half a second, under a third of gravity"));
        Verify(Stroll.Boot==1.f && Stroll.StepTime>.36f && Stroll.StepTime<.60f &&
               Stroll.StepPace>.60f*Stroll.Pace && Stroll.StepPace<.93f*Stroll.Pace &&
               Stroll.StepTravel>16.f && Stroll.StepTravel<27.f,
               TEXT("Yard first step from rest lands short and before full pace on the left boot"));
        Verify(Across.Boot==-1.f && Away.Boot==1.f,TEXT("Yard first step to the right starts on the right boot"));
        Verify(Stroll.StopTime>.38f && Stroll.StopTime<.62f && Stroll.StopTravel>18.f && Stroll.StopTravel<30.f &&
               Stroll.Brake<360.f && Stroll.Half<.5f*Stroll.StopTime,
               TEXT("Yard walk stops inside one step, braking hardest at first"));
        Verify(Creep.Boot==1.f && Creep.To90>.34f && Creep.Push<300.f && Creep.StopTime>.3f && Creep.Brake<360.f,
               TEXT("Yard crouched walk starts and stops as gently as the upright walk"));
        Verify(Dash.Boot==0.f && Dash.Push>900.f && Dash.Brake>1200.f && Dash.StopTime<.62f && Dash.StopTravel<140.f &&
               Ward.Boot==0.f && Ward.Push>450.f && Ward.Brake>600.f,
               TEXT("Yard sprint and guard keep their quick start and stop"));
    }
}
