// Solve shoulder and pelvic motion in the facing frame, then
// convert to the display rig's pivot convention at the end. Distances in cm.
if (!E)
{
    const bool IsArm = Part.Key.StartsWith(TEXT("arm"));
    const bool IsLeg = Part.Key.StartsWith(TEXT("leg"));
    const bool IsHead = Part.Key == TEXT("head");
    const bool IsSkirt = Part.Key == TEXT("skirt");
    const bool Left = F > 0;
    const bool GloveArm=IsArm && Left && GloveFrame>0;
    const FQuat Facing = FRotator(0, ActorYaw, 0).Quaternion();
    const FVector LocalVelocity = Facing.UnrotateVector(N.Vel);
    // Share the full articulation, landing, and gait solvers for committed
    // movement. Outside it, the city keeps its own travel and swim poses.
    const bool SharedMotion=S.SharedMotion();
    const bool Evading=S.Dash>0.f && !S.DashRun;
    const bool Traversing=S.Yard && S.Attached();
    const float Speed = (S.Mantle || Traversing)?0.f:float(LocalVelocity.Size2D());
    auto Ease = [](float A, float B, float U) { return FMath::SmoothStep(A, B, U); };
    auto BeatAt = [&](float U, float A, float B, float C)
    {
        return Ease(A, B, U) * (1.f - Ease(B, C, U));
    };

    // Advance response filters once per character, independently of part order.
    if (&Part == &R.Parts[0] && S.HitPause <= 0)
    {
        const FVector2D TravelDir(LocalVelocity.X, LocalVelocity.Y);
        const FVector2D Desired = TravelDir.GetSafeNormal() * Ease(0, 116, Speed) * (Evading?0.:1.);
        const float Drive=float(Desired.Size());
        if(CutPose) R.ElbowDrive=R.WristDrive=Drive;
        Orra::ArmFollow(Drive,MotionDt,R.ElbowDrive,R.WristDrive);
        const float Catch = 1.f - FMath::Exp(-MotionDt * (Speed > 12 ? 17.f : 11.f));
        R.StrideDrive = CutPose?Desired:R.StrideDrive+(Desired-R.StrideDrive)*Catch;
        R.GuardDrive=M.Brace.Step(Guard?1.f:0.f,Guard?24.f:14.f,MotionDt);
        R.AfterEvasion=CutPose?0.f:Evading?1.f:FMath::Max(0.f,R.AfterEvasion-MotionDt/.45f);
        R.StalkDrive=M.Crouch.Step(N.Sneak?1.f:0.f,14.f,MotionDt);
        // The trunk comes to rest first. The forearm crosses the waist
        // only after the last step, followed by the weight of the hand.
        M.Rest.Step(1-Drive,Speed>20?14.f:9.3f,MotionDt);
        // A walk from rest shows before the root has travelled. Release
        // the stick and the first boot returns to its mark.
        const bool LeavingRest=SharedMotion && S.StartBoot!=0.f && !S.LastTravel.IsNearlyZero();
        if(CutPose)M.Leave.Reset(LeavingRest?1.f:0.f);
        M.Leave.Step(LeavingRest?1.f:0.f,LeavingRest?26.f:12.f,MotionDt);
        if(S.StartBoot!=0.f)M.LeaveSide=S.StartBoot;
    }

    const float StepX = float(R.StrideDrive.X);
    const float StepY = float(R.StrideDrive.Y);
    const float Pace = float(R.StrideDrive.Size());
    const float Sneak = R.StalkDrive;
    const float Sprint = SharedMotion?Ease(260,534,Speed):Ease(445,676,Speed);
    const float Walking = 1-Ease(170,370,Speed);
    const float HookT = S.HookLeft > 0 ? 1.f - S.HookLeft / FMath::Max(.01f, S.HookTime) : 0.f;
    const float Pull = S.Mantle ? 0 : BeatAt(HookT, 0, .26f, 1);
    const float MantleWeight=S.Mantle?Ease(0,.305f,HookT)*(1-Ease(.64f,1,HookT)):0;
    const float OverEdge=S.Mantle?Ease(0,.33f,HookT)*(1-Ease(.5f,.96f,HookT)):0;
    const float Approach = Air && !N.Swimming && N.Vel.Z < 0 && S.HookLeft <= 0
        ? (SharedMotion?Ease(0,.218f,S.LandingIn):Ease(0, 72, float(N.Pos.Z) - S.Ground(N.Pos, 5))) : 1;
    const float Jump = Air && !N.Swimming && !Traversing && S.Dash<=0 ? (S.HookLeft > 0 ? Pull+MantleWeight : Approach * Ease(0, .115f, S.AirTime)) : 0;
    const float Falling = S.Mantle?0:Jump * Ease(-150, 560, float(-N.Vel.Z));
    const float Rising = Jump - Falling;
    const float LandT = 1.f - S.Landing / (SharedMotion?FOrraSim::YardLanding:.25f);
    const float Load = Ease(90, SharedMotion?545:760, S.LandingSpeed) *
        (BeatAt(LandT, 0, .26f, .84f) - .13f * BeatAt(LandT, .7f, .86f, 1));
    // A forward sprint retains its stride, only evasions take the feet.
    const float EvadeT=Evading?1.f-S.Dash/FMath::Max(.01f,S.DodgeTime):1.f;
    const float Slip=Ease(0,.118f,EvadeT)*(1-Ease(.866f,1,EvadeT));
    const FVector DodgeDir=Facing.UnrotateVector(S.SlipDir);
    const float Stagger = Ease(0, .2f, S.Stun);
    const float FlinchT = .42f - S.HurtFlash;
    const float Flinch = (.48f * Ease(.32f, .42f, S.HurtFlash) +
        .7f * BeatAt(FlinchT, 0, .045f, .177f) - .31f * BeatAt(FlinchT, .14f, .21f, .42f))
        * (.51f + .76f * S.ImpactForce);
    const FVector SourceDir = S.ImpactLeft > 0 && S.Enemies.IsValidIndex(S.ImpactEnemy)
        ? Facing.UnrotateVector((S.Enemies[S.ImpactEnemy].Pos - N.Pos).GetSafeNormal2D())
        : FVector::ForwardVector;
    const float KickX = Flinch * float(SourceDir.X);
    const float KickY = Flinch * float(SourceDir.Y);
    const float Shock = S.ImpactForce * Ease(.06f, .25f, S.ImpactLeft);
    const float CatchBlow = S.ImpactType == 1 ? Shock : 0;
    const float Brace = R.GuardDrive;
    const float Bat = BeatAt((S.Yard?FOrraSim::YardGuardLift+FOrraSim::YardGuardActive:.21f) - S.Parry, 0, S.Yard?.122f:.078f, S.Yard?.26f:.21f) * Brace +
        (S.ImpactType == 3 ? .53f * Shock : 0);
    const float Check = S.ImpactType == 2 ? Shock : 0;
    const float Sip = BeatAt(.52f - S.Drink, 0, .24f, .52f);

    // The shoulder reaches extension at the damage frame in Battle(). A
    // backhand starts across the chest, and a heavy cut falls from overhead.
    const bool Heavy = S.StrikeHeavy || S.Combo == 2 || S.Plunge;
    const bool Reverse = !Heavy && S.Combo == 1;
    const float Hand = Reverse ? -1.f : 1.f;
    const float AtHit = S.StrikeHeavy ? .53f : .34f;
    const float StrikeT = S.Strike > 0 ? T : 0;
    const float Throw = Ease(AtHit - .145f, AtHit, StrikeT);
    const float Pass = Ease(AtHit, AtHit + .2f, StrikeT);
    const float Carry = Guard && S.StrikeDone ? 1 - Brace : 1.f;
    const float Ready = Ease(AtHit + .2f, 1, StrikeT);
    const float Coil = Ease(0, AtHit - .145f, StrikeT) * (1 - Throw);
    const float Reach = Throw * (1 - Pass) * Carry;
    const float Arrest = S.StrikeDone ? S.BindForce : 0;
    const float Through = Pass * (1 - Ready) * Carry * (1-.79f*Arrest);
    const float Cut = Reach + Through + Coil;
    const float Force = Heavy ? 1.32f : 1.f;
    const float Lunge = Force * (Reach + .54f * Through);
    const float Twist = Hand * Force * (22 * Coil - 16 * Reach - 31 * Through);
    const float Hips = Hand * Force * (12 * Coil - 14 * Throw * (1 - Ready) * Carry);
    const float LowCut = S.Plunge ? Reach + Through : 0;
    const float Available = (1 - Slip) * (1 - Jump) * (1 - Stagger);
    const float TravelWeight = Available * (1 - .63f * Cut) * (1 - .56f * Load);
    const float GaitPhase = S.Gait;
    const float Pendulum = FMath::Sin(GaitPhase + .09f) * TravelWeight;
    const float FreeStride=N.Swimming?0.f:(1-Cut)*(1-Brace)*(1-Pull)*(1-Sip)*TravelWeight;
    const float StrideSwing=FreeStride*StepX;
    const float Follow=FMath::Sin(GaitPhase-.34f);
    const float WristWave=FMath::Sin(GaitPhase-.59f);
    const float Jog=Ease(190,440,Speed);
    const float Stance = FMath::Cos(GaitPhase) * Pace * TravelWeight;
    const float Bounce = FMath::Cos(GaitPhase * 2 + .65f) * Pace * TravelWeight;
    const float Tired=FMath::Max3(S.Effort.Heavy(),S.Effort.Imbalance(),S.Effort.CentralFatigue);
    const float Exhale = (R.CollarLift*2-1)*(1+.52f*R.Winded)*(1-.72f*Cut);
    const float Tuck = FMath::Min(14.f, 4 * Brace + 7 * Sneak + 8 * Load + 5 * Coil +
        4 * Lunge + 7 * LowCut + 6 * Stagger);
    const float Push = M.Propulsion.Value * Available;
    const float Veer = M.SideLoad.Value * Available;
    const float Sway = (2.1f+.96f*Walking) * Stance;
    const float Stroke = FMath::Sin(Time * 4.65f);
    const float SwimRun = Ease(30, 330, Speed);

    const FVector Waist(0, 0, 99);
    FVector Shift=FVector::ZeroVector;
    FRotator Torso=FRotator::ZeroRotator;
    if(!SharedMotion || S.Strike>0 || S.Stun>0)
    {
        Shift=FVector(2 * Push - 4 * Coil + 7 * Lunge - 5 * KickX - 3 * Load - 2 * CatchBlow,
                     -Sway + 2 * Veer - 2 * Brace + Hand * (3 * Coil - 2 * Reach) - 6 * KickY,
                     -Tuck - .9f * Pace + (1.58f-.54f*Walking) * Bounce + 4 * Pull);
        Torso=FRotator(
            -2 - 6 * StepX * TravelWeight - 7 * Sprint * Available - 6 * Push - 15 * Sneak -
            6 * Brace + 4 * Check + 6 * Coil - 11 * Lunge - 15 * LowCut - 19 * Load -
            8 * Rising - 4 * Falling + 15 * KickX - 7 * Stagger +
            .94f * Exhale - 4 * Tired + 6 * Sip,
            6 * Pendulum * StepX + 10 * StepY * TravelWeight + 11 * Brace + 7 * Bat +
            Twist + 8 * Flinch - 12 * Pull,
            1.9f * Stance + 7 * Veer + 2 * Brace - 5 * Flinch - 14 * KickY +
            Hand * (5 * Coil - 7 * Through) + 4 * Rising);
    }
    // One hip accepts the weight. There is a slow, irregular transfer
    // with the sternum counter-rotating above it, never a symmetric bob.
    // The last foot has settled before the torso returns to the waiting pose.
    const float Undirected=(1-Brace)*(1-Cut)*(1-Jump)*(1-Slip)*(1-Stagger);
    const float Loose=M.Rest.Value*Undirected;
    const auto& ListenPose=R.Mind.Track;
    const float ListenWeight=R.Mind.BlendTrack*Loose;
    const float Rest=N.Swimming?0.f:FMath::Clamp(Loose*(1-Sneak)*(1-Pull)*(1-Sip),0.f,1.f);
    if(!SharedMotion)
    {
        Torso.Yaw+=.15f*R.ChestTrack*(1-Cut)-.41f*R.Swerve;
        Torso.Roll-=(3.8f*Walking+1.4f*Jog)*Stance*FreeStride;
        Torso.Pitch+=Walking*StrideSwing*(3.65f+.72f*FMath::Sin(GaitPhase*2-.4f));
    }
    if(S.Mantle)
    {
        Shift.Z-=8*BeatAt(HookT,0,.17f,.34f)+15*OverEdge+
            20*BeatAt(HookT,.20f,.48f,.80f)+8*BeatAt(HookT,.54f,.78f,1);
        Torso.Pitch-=49*OverEdge;
        Torso.Roll+=6*OverEdge;
        Torso.Yaw-=7*OverEdge;
    }
    if (N.Swimming)
    {
        // Keep the face clear when treading. Pitch through the surface on dive.
        const float Dive = FMath::Clamp(float(-N.Vel.Z) / 390.f, -1.f, 1.f);
        Shift = FVector(0, 0, -8 + 1.9f * Stroke - 4 * SwimRun);
        Torso = FRotator(-22 - 43 * SwimRun - 28 * Dive + 3 * Stroke,
            7 * Stroke + Twist, 9 * FMath::Sin(Time * 4.65f - .63f));
    }
    #include "OrraActionPose.inl"
    const float BoundAge=EvadeT*S.DodgeTime;
    const float BoundEntry=ActionBound?(1.f-Ease(0,.095f,BoundAge))/
        FMath::Max(.0001f,1.f-Ease(0,.095f,BoundAge-MotionDt)):0.f;
    if(SharedMotion && &Part==&R.Parts[0])
    {
        const FVector GroundDrive=Facing.UnrotateVector(S.GroundDrive);
        const bool Support=N.Grounded && !InAction && !Traversing;
        const FVector LoadVector=Support?GroundDrive:FVector::ZeroVector;
        const float Slow=FMath::Clamp(float(-(LoadVector|LocalVelocity.GetSafeNormal2D())/1450.),0.f,1.f);
        R.Column.Support(LoadVector,Support?S.FacingRate:0.f,Slow,MotionDt,CutPose);
        R.Column.Run.Step(float(LocalVelocity.X),float(LoadVector.X),Support,MotionDt,CutPose);
    }
    #include "OrraYardPose.inl"
    // One transfer controls the belt and BOTH legs. Fade out before a
    // planted action, take-off or landing so each retains its own load.
    // The trailing support continues to carry the waist after the root
    // starts braking. Hand it back to the idle pelvis over the gathering step.
    const float WalkTransfer=StepWeight*(1.f-YardStride.Jog)*(1.f-Sneak);
    // The attention envelope may yield to another focus while the stance
    // persists. Ease into the same captured support on every return to rest.
    ListeningAlpha=!InAction && !Traversing && N.Grounded && !N.Swimming && !S.Mantle?
        Ease(.02f,.995f,Rest)*(1.f-WalkTransfer)*(1.f-Preload)*(1.f-ExtendOff)*
        (1.f-RecoverStand)*(1.f-Ease(0.f,.16f,S.Landing)):0.f;
    if(SharedMotion)
    {
        const bool FreeArms=!InAction && !DashLanding && !Traversing && N.Grounded &&
            !N.Swimming && !S.Mantle && !Guard && Preload<=0 && ExtendOff<=0;
        // The resting pose waits for the body to settle after an evasion.
        if(&Part==&R.Parts[0])M.Transfer(ListeningAlpha*FMath::Square(1.f-R.AfterEvasion),FreeArms,CutPose,MotionDt);
        // The recorded support must release before the abdomen draws in.
        ListeningAlpha=M.Supported*(1.f-Ease(.0f,.8f,AirPhrase.Hinge+Preload+ExtendOff+AirPhrase.Absorb))*(1.f-RollCurl);
    }
    // The support pair stays planted while the chest recovers or prepares.
    // Fade to authored rest continuously, without resetting the arm springs.
    const float Stationary=ListeningAlpha;
    const float BreathDebt=Orra::FPresence::Recovery(R.Winded)*Stationary;
    const float Vigilance=R.Presence.Vigilance*Stationary;
    const float PostureDebt=Stationary*FMath::Max3(S.Effort.Heavy(),S.Effort.Imbalance(),S.Effort.Breath);
    const float Unseat=1.f-(1.f-.86f*Vigilance)*(1.f-.49f*BreathDebt)*(1.f-.58f*FMath::SmoothStep(.05f,.95f,PostureDebt));
    Torso.Pitch+=(-6.4f+2.8f*Exhale)*BreathDebt-3.4f*Vigilance;
    Torso.Yaw+=4.3f*Vigilance;
    // The gathering step and the hand leaving the waist have distinct
    // settling times. Keep the yoke, clavicles and arms on the same weight.
    YokeAlpha=SharedMotion?Ease(.005f,.98f,M.Yoke.Value):ListeningAlpha;
    YokeAlpha*=(1.f-Unseat)*(1.f-RollCurl);
    if(SharedMotion)YokeAlpha*=1.f-Ease(0.f,.8f,AirPhrase.Hinge+Preload+ExtendOff+AirPhrase.Absorb);
    Orra::FTrunkPose BodyPose;
    if(SharedMotion)
    {
        #include "OrraYardTrunk.inl"
        if(DashLanding)
        {
            // Pitch between the pelvis and rib cage before carrying
            // either over the shoulder. Left scapula reaches first.
            const double Cross=RollCurl*(1.-1.46*Ease(.225f,.405f,RollAge));
            Torso=FMath::Lerp(Torso,FRotator(-69.,-9.*Cross,7.*Cross),double(RollCurl));
            BodyPose.Lower.Pitch-=6.*RollCurl;
            BodyPose.Ribs.Pitch-=5.*RollCurl;
            BodyPose.Clavicle[0].Pitch+=8.*RollCurl;
            BodyPose.Brace=FMath::Max(BodyPose.Brace,.88f*RollCurl);
            for(int I=0;I<2;++I)
            {
                BodyPose.WallDrive[0][I]+=.32f*RollCurl;
                BodyPose.WallDrive[1][I]+=.43f*RollCurl;
                BodyPose.WallDrive[2][I]+=.38f*RollCurl;
                BodyPose.Effort[4+I]+=.28f*RollCurl*(I?1.f:.67f);
                BodyPose.Effort[6+I]+=.28f*RollCurl*(I?.67f:1.f);
            }
        }
    }
    // A single damped chest drives all attachments, once per frame.
    if(&Part==&R.Parts[0])
    {
        const float Response=Preload>0 || ExtendOff>0?38.f:S.Strike>0 || S.Dash>0 || S.Stun>0?(SharedMotion?42.f:69.f):
            Traversing?35.f:S.Mantle?42.f:21.f+10*Jog;
        if(CutPose)
        {
            M.SpinePitch.Reset(Torso.Pitch); M.SpineYaw.Reset(Torso.Yaw); M.SpineRoll.Reset(Torso.Roll);
        }
        M.SpinePitch.Step(Torso.Pitch,Response,MotionDt);
        M.SpineYaw.Step(Torso.Yaw,Response,MotionDt);
        M.SpineRoll.Step(Torso.Roll,Response,MotionDt);
    }
    // The recording already contains the upper back lag. Relax the
    // controller into that basis without adding a second time filter.
    Torso=FQuat::Slerp(FRotator(M.SpinePitch.Value,M.SpineYaw.Value,M.SpineRoll.Value).Quaternion(),
        Listening.Chest,YokeAlpha).Rotator();
    // A walk from rest shows in the chest and hips before a boot moves.
    // The body tips into the step and settles over the standing leg. The
    // stride takes both over as it gains weight.
    const float LeaveFree=SharedMotion && !InAction && !Traversing && N.Grounded?M.Leave.Value:0.f;
    const float Departing=LeaveFree*(1.f-Ease(.2f,.8f,Pace));
    const FVector LeaveWay=Facing.UnrotateVector(S.LastTravel);
    // Hold the lean until the stride carries its own.
    Torso.Pitch-=2.6f*LeaveFree*(1.f-Ease(.55f,1.f,Pace))*float(LeaveWay.X);
    FQuat Chest = Torso.Quaternion();
    // Anchor the belt to the weight-bearing hip and turn the upper
    // spine about the lower ribs. Keep the same endpoints for the
    // arms, head, neckline and uppermost row of the skirt.
    FRotator BeltAngles=GroundMotion.Pelvis;
    if(!SharedMotion)
    {
        BeltAngles=FRotator((N.Swimming?Torso.Pitch:.23*Torso.Pitch)-4*Push-
            7*Rising+4*Falling+4*Load+2*Bounce,
            .32*Torso.Yaw+Hips+Hand*8*Through+6*Pendulum*StepX-
            (12.8f+2.1f*Walking)*StrideSwing*FMath::Sin(GaitPhase+.16f),
            .39*Torso.Roll+(2+2.6f*Walking)*Stance+3*Veer);
    }
    // Preserve axial tilt but restore the actual socket bar. The captured
    // pelvis alone is a delta from a slightly canted bind pose.
    const FVector SocketAxis=(Listening.Side[1].Hip-Listening.Side[0].Hip).GetSafeNormal();
    const FQuat SupportSeat=FQuat::FindBetweenNormals(Listening.Seat.GetRightVector(),SocketAxis)*Listening.Seat;
    const FQuat HemFrame=FQuat::Slerp(BeltAngles.Quaternion(),SupportSeat,ListeningAlpha);
    const float HipWeight=FMath::Max3(ActionPelvis,HangWeight,FMath::Clamp(Rest+Pace*FreeStride,0.f,1.f));
    if(SharedMotion && &Part==&R.Parts[0])
    {
        R.Column.WalkWeight=FMath::Max(StepWeight,OnGround*Sneak);
        R.Column.CapturedLift=YokeAlpha;
        if(!E)
            for(int AxisId=0;AxisId<UE_ARRAY_COUNT(R.Column.Muscle.Loss);++AxisId)
                R.Column.Muscle.Loss[AxisId]=1.f-S.PathCapacity(FOrraSim::LimbCount+AxisId);
        // What the column above the pelvis has to answer: the pelvis's
        // change of velocity since the last pose, in her own frame. The
        // root's part is the simulation's velocity, so an uneven frame
        // cannot fake a shove. The hips' travel over the root is last frame's.
        const FVector HipsOverRoot=MotionDt>0.f?(M.WaistWas-M.WaistBefore)/double(MotionDt):FVector::ZeroVector;
        const FVector PelvisVelocity=FVector(N.Vel)+Facing.RotateVector(HipsOverRoot);
        if(CutPose || !M.ShoveReady)M.ShoveFrom=PelvisVelocity;
        M.ShoveReady=true;
        BodyPose.Shove=Facing.UnrotateVector(PelvisVelocity-M.ShoveFrom);
        M.ShoveFrom=PelvisVelocity;
        BodyPose.Slack=FMath::Clamp(S.Effort.Heavy()+.5f*S.Effort.Imbalance(),0.f,1.f);
        BodyPose.Follow=(1.f-FMath::Max3(HangWeight,VaultWeight,RollCurl))*(ActionRolling?1.f-EvasionWeight:1.f)*
            (Traversing?.3f:1.f);
        R.Column.Solve(HemFrame,Chest,FMath::Max3(HangWeight,FMath::Max(Gather,RollCurl),ActionPelvis),MotionDt,CutPose,BodyPose,ColumnPose.Point);
    }
    if(SharedMotion)
    {
        Chest=R.Column.Sternum;
        Torso=Chest.Rotator();
    }
    if(YardRecord && YardFrame>=0 && &Part==&R.Parts[0])
    {
        const auto& C=R.Column;
        const FRotator H=C.Link[0].Basis.Rotator(),L=C.Link[5].Basis.Rotator(),B=C.Link[10].Basis.Rotator();
        UE_LOG(LogTemp,Display,TEXT("YARD_MUSCLE %d %.5f %.5f %.5f %.5f %.5f %.5f"),
            YardFrame,C.Muscle.Net.Pitch,C.Muscle.Net.Yaw,C.Muscle.Net.Roll,C.Muscle.Rigidity.Value,
            C.Muscle.Shortest,C.Muscle.Longest);
        double SumTension=0.,Energy=0.,Braking=0.,Excitation=0.;
        for(const auto& Unit:C.Muscle.Motor)
        {
            SumTension+=Unit.Force;
            Energy+=Unit.Energy;
            Braking+=Unit.Braking;
            Excitation+=Unit.Activation;
        }
        UE_LOG(LogTemp,Display,TEXT("YARD_AXIAL_FORCE %d %.6f %.6f %.6f %.6f"),
            YardFrame,Excitation,SumTension,Energy,Braking);
        // Retain the distinct, unscaled input to Solve for the Night
        // transfer audit. YARD_AXIS always reports the fitted live rig.
        FString SourceAxis;
        for(const FVector& Site:ColumnPose.Point)
            SourceAxis+=FString::Printf(TEXT(" %.6f %.6f %.6f"),Site.X,Site.Y,Site.Z);
        UE_LOG(LogTemp,Display,TEXT("YARD_SOURCE_AXIS %d %.7f%s"),YardFrame,YokeAlpha,*SourceAxis);
        const FVector A=C.Socket(0,FOrraFlex::NellShoulder(-1)),D=C.Socket(1,FOrraFlex::NellShoulder(1));
        UE_LOG(LogTemp,Display,TEXT("YARD_TRUNK %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),
            YardFrame,H.Pitch,H.Yaw,H.Roll,L.Pitch,L.Yaw,L.Roll,B.Pitch,B.Yaw,B.Roll,
            Torso.Pitch,Torso.Yaw,Torso.Roll,A.X,A.Z,D.X,D.Z);
    }
    const FQuat Pelvis=SharedMotion?R.Column.Hip.Basis:FQuat::Slerp(Chest,HemFrame,HipWeight);
    if(OnGround>0.f)
    {
        // Shift describes the midpoint between hip sockets in the walk.
        // Reconstruct the waist from that midpoint after the hip response
        // so the legs, belt, bodice and skirt share one rigid pivot.
        const FVector ToWaist=Waist-FVector(0,0,Orra::YardHipHeight);
        Shift+=(Pelvis.RotateVector(ToWaist)-ToWaist)*OnGround;
    }
    if(ListeningAlpha>0.f)
    {
        // The cast pivots around the sash. Recover its translation from
        // the pelvis rather than adding a second sway to the fitted legs.
        const FVector RestHip(0.,0.,Orra::YardHipHeight);
        const FVector SocketBias=(Listening.Side[0].Hip+Listening.Side[1].Hip)*.5-Listening.Pelvis;
        Shift=FMath::Lerp(Shift,Listening.Pelvis+SocketBias+Pelvis.RotateVector(Waist-RestHip)-Waist,double(ListeningAlpha));
    }
    Shift+=Departing*FVector(1.5*LeaveWay.X,1.5*LeaveWay.Y+1.5*M.LeaveSide,-.4);
    if(SharedMotion)
    {
        // Use one continuously supported waist for every garment and limb.
        // Exact plant curves and recorded performance already carry velocity.
        for(int Axis=0;Axis<3;Axis++)
        {
            auto& X=M.Translation[Axis];
            if(&Part==&R.Parts[0])
            {
                if(ActionBound && !CutPose && BoundEntry>0.f)
                {
                    // Carry the incoming stance relative to the moving
                    // compression curve. Holding the old absolute height
                    // delays the bend until the last few support samples.
                    float Incoming=X.Value;
                    if(Axis==2)
                    {
                        const float PreviousPhase=FMath::Max(0.f,BoundAge-MotionDt)/S.DodgeTime;
                        Incoming+=Evasion.Height-Orra::FShortBound::Compression(PreviousPhase,
                            S.DodgeTime,FOrraSim::YardGravity,DressLoad);
                    }
                    X.Reset(FMath::Lerp(float(Shift[Axis]),Incoming,BoundEntry));
                }
                else if(CutPose || Traversing || YokeAlpha>.98f || ActionBound)X.Reset(float(Shift[Axis]));
                // She stands up out of an evasion over about a third of a second.
                else X.Step(float(Shift[Axis]),Axis==2?(Shift.Z<X.Value?76.f:R.AfterEvasion>0.f?13.f:62.f):68.f,MotionDt);
            }
            Shift[Axis]=X.Value;
        }
        if(&Part==&R.Parts[0])
        {
            if(CutPose)M.WaistWas=Shift;
            M.WaistBefore=M.WaistWas;
            M.WaistWas=Shift;
        }
    }
    const FVector Spine=FVector(0,0,FOrraFlex::SpineHeight)-Waist;
    const FVector Arc=SharedMotion?R.Column.Arc:Pelvis.RotateVector(Spine)-Chest.RotateVector(Spine);
    if(LowWall)
    {
        // Keep the planted palms reachable by translating the whole chain
        // together. Each shoulder retains its own authored clavicle offset.
        // Reserve travel for a bent elbow. Both shoulders remain seated in
        // the rib cage through contact and release.
        FVector Correction=FVector::ZeroVector;
        for(int SideId=0;SideId<2;++SideId)
        {
            const bool IsLeft=SideId==0;
            const double SupportWeight=S.PalmLoad(IsLeft);
            if(SupportWeight<=0.)continue;
            const double Dir=IsLeft?-1.:1.;
            const FVector Shoulder=FOrraFlex::NellShoulder(Dir);
            const FVector Elbow=FOrraFlex::NellElbow(Dir);
            const double ArmSpan=(Elbow-Shoulder).Size()+(FOrraFlex::NellWrist(Dir)-Elbow).Size()-.85;
            FVector Socket=Waist+Shift+Arc+Chest.RotateVector(R.Column.Socket(SideId,Shoulder)-Waist);
            Socket.Z+=.65f*R.CollarLift*(1+.47f*R.Winded);
            const FVector TowardLip=VaultWrist(IsLeft)-Socket-Correction;
            const double Excess=TowardLip.Size()-ArmSpan;
            if(Excess>-2.)
            {
                // Quadratic easing into the reach limit avoids a velocity kink.
                const double Share=Excess>=2.?Excess:(Excess+2.)*(Excess+2.)*.125;
                Correction+=TowardLip.GetSafeNormal()*(SupportWeight*Share);
            }
        }
        Shift+=Correction.GetClampedToMaxSize(14.);
    }
    if(SharedMotion && &Part==&R.Parts[0] && YokeAlpha>0.f)
    {
        // Constrain the actual yoke to the evaluated upper back, then
        // distribute each remaining sleeve offset towards its own seam.
        // These are additive bind corrections after the articulated solve.
        auto& C=R.Column;
        const auto Stage=OrraNightStage::At(R.Mind.Frame,TurnFrame>0.);
        const auto Base=OrraNightStage::At(97.,false);
        const FVector Origin=Waist+Shift+Arc;
        const double StageMix=R.Mind.BlendTrack;
        auto Fit=[&](FVector Bind,const FVector& Target)
        {
            FQuat Q=FQuat::Identity;
            C.Skin(Bind.Z,Bind,Q);
            return Chest.UnrotateVector(Target-Origin)+Waist-Bind;
        };
        C.RibFit=Fit(FVector(-.39483,2.51842,117.61814),FMath::Lerp(Base.Chest,Stage.Chest,StageMix))*YokeAlpha;
        C.CollarFit=Fit(FVector(-2.32545,.83349,134.38424),FMath::Lerp(Base.Collar,Stage.Collar,StageMix))*YokeAlpha;
        for(int I=0;I<2;++I)
            C.SleeveFit[I]=Fit(FOrraFlex::NellShoulder(I?1.:-1.),Listening.Side[I].Shoulder)*YokeAlpha;
    }
    if(Part.Flex && Part.Flex->Corset)
    {
        Part.Flex->BeltInChest=Chest.Inverse()*Pelvis;
        Part.Flex->Column=SharedMotion?&R.Column:nullptr;
        if(SharedMotion)
        {
            auto& Yoke=Part.Flex->Yoke;
            Yoke->Sample(GloveFrame>0.?GloveFrame:double(R.Mind.Frame),R.Mind.BlendTrack,YokeAlpha,Chest,Waist+Shift+Arc);
        }
    }
    FVector CervicalPoint[8];
    bool HaveNeck=false;
    FQuat Pose = Chest;
    FVector Joint = Waist;
    FVector JointTarget = Waist + Shift + (IsLeg ? FVector::ZeroVector : Arc);
    if (IsArm || IsHead || IsSkirt)
    {
        Joint = IsArm ? FOrraFlex::NellShoulder(-F) :
            IsHead ? FVector(.2, 0, 146.5-FOrraFace::HeadDrop) : FVector(0, 0, 101);
        if(IsSkirt)JointTarget=Waist+Shift+Pelvis.RotateVector(Joint-Waist);
        else JointTarget += Chest.RotateVector(Joint - Waist);
        if(IsArm || IsHead)
            JointTarget.Z+=(IsArm?.65f:.47f)*R.CollarLift*(1+.47f*R.Winded);
    }

    if (IsArm)
    {
        // The sleeve head rolls forward over the rib cage as the opposite
        // leg advances. Keep its seam tucked under the shoulder yoke.
        const float Lead=F*StrideSwing*FMath::Sin(GaitPhase+.35f);
        const float Drift=F*StrideSwing*Follow;
        const float Trail=F*StrideSwing*WristWave;
        if(SharedMotion)
            JointTarget+=Chest.RotateVector(R.Column.Socket(Left?0:1,Joint)-Joint);
        else JointTarget+=Chest.RotateVector(FVector(.93f*Lead,.19f*F*Lead,
            .44f*Lead+.38f*F*Stance*FreeStride-.32f*Rest*(Left?1.f:-1.f)));
        FRotator Arm(-7.,3.*F,5.*F);
        LocalBend=FRotator(12.,1.8*F,-F).Quaternion();
        LocalTip=FRotator(-2.,3.*F,-4.*F).Quaternion();
        if(!SharedMotion || S.Strike>0 || S.Stun>0)
        {
            // The buckler is on the left forearm. Its edge turns across Nell's
            // centreline as the shoulder rises. The opposite arm counters the cut.
            const float SwingWeight = (1 - Cut) * (1 - Brace) * (1 - Slip) * (1 - Jump);
            const float Pump = F * StepX * Pendulum * (23 - 9*Walking + 9 * Sprint) * SwingWeight *
                (Left ? .94f : .68f);
            const float CarryArm=(R.WristDrive-R.ElbowDrive)*SwingWeight*(1-Sip)*(1-Pull);
            Arm = FRotator(5 + Pump + 8 * Sneak + 8 * Load + Exhale + 16 * Stagger,
                F * (4 + 7 * StepY * Pendulum), F * (2 + 3 * Stance + 4 * Load));
            if (N.Swimming)
            {
                const float SwimPhase = Time * 4.65f + (Left ? 0 : PI);
                const float Sweep = FMath::Cos(SwimPhase);
                Arm = FRotator(54 + 23 * SwimRun + (24 + 66 * SwimRun) * Sweep, F * 8,
                    F * (26 + 24 * (1 + FMath::Sin(SwimPhase))));
            }
            else
            {
                Arm.Pitch += F * ((OpenJump?0.f:25.f) * Rising - 8 * Falling);
                Arm.Roll += F * (12 * Rising + 39 * Falling);
            }

            if (Left)
            {
                Arm.Pitch += 67 * Brace + 14 * Bat - 12 * Check + 23 * Coil - 25 * Lunge -
                    13 * Pull + 14 * Flinch;
                Arm.Yaw += 32 * Brace + 13 * Bat - 7 * Check + 12 * Coil - 8 * Reach;
                Arm.Roll += -26 * Brace - 5 * Bat + 8 * Through + 18 * Pull + 14 * Flinch;
            }
            else
            {
                Arm.Pitch += 18 * Brace - 8 * Bat - 19 * Flinch;
                Arm.Roll -= 7 * Brace + 17 * Flinch;
                Arm.Pitch = Arm.Pitch * (1 - Cut) + (Heavy ? 126 : Reverse ? 70 : 29) * Coil +
                    (Heavy ? 75 : Reverse ? 74 : 64) * Reach + (Heavy ? 23 : Reverse ? 49 : 58) * Through -
                    19 * LowCut + 112 * Sip;
                Arm.Yaw = Arm.Yaw * (1 - Cut) + (Heavy ? 7 : Reverse ? -44 : 30) * Coil -
                    (Reverse ? 43 : 15) * Reach + (Heavy ? -8 : Reverse ? 39 : -41) * Through - 21 * Sip;
                Arm.Roll = Arm.Roll * (1 - Cut) - 10 * Coil + 7 * Reach + Hand * 12 * Through;
                Arm.Pitch += 8 * CatchBlow;
                Arm.Yaw += 6 * Hand * CatchBlow;
                if (Pull > 0)
                {
                    const float AimUp = FMath::Clamp(float((S.HookEnd - S.HookStart).Rotation().Pitch), -40.f, 57.f);
                    Arm.Pitch += (99 + AimUp - Arm.Pitch) * Pull;
                    Arm.Yaw -= 21 * Pull;
                }
            }
            // Lead from the upper arm. During anticipation the elbow folds,
            // then extends while the forearm catches the shoulder at contact.
            const float Flexion=Left?
                (11+23*Sprint*Pace+18*Sneak+26*Brace-19*Bat+14*Coil+10*Flinch):
                (9+34*Sprint*Pace+16*Sneak+15*Brace+32*Coil-32*Reach-5*Through+27*Sip-12*Pull);
            const float Fold=N.Swimming?18+17*Stroke*F:
                Flexion+F*StepX*Pendulum*9*(1-Cut)+7*Load
                +FreeStride*Pace*(-24*Walking+21*Jog-9*Sprint)
                +Drift*(5+8*Jog)-Lead*7;
            const float Jolt=Arrest*BeatAt(StrikeT,AtHit,AtHit+.052f,AtHit+.196f);
            Arm.Pitch-=Fold*.51f-(Left?4:17)*Jolt;
            Arm.Yaw+=Hand*(Left?4:13)*Jolt;
            Arm.Yaw-=F*Fold*.14f;
            LocalBend=FRotator(Fold,F*Fold*.22f,-F*Fold*.06f).Quaternion();
            LocalTip=FRotator(-Fold*.21f+5*Reach-9*Through,F*(4*Pump/20+Bat*8),-F*(4+12*Brace+7*Coil)).Quaternion();
            Arm.Pitch+=Exhale*.83f;
            Arm.Pitch+=(-12.5f*Walking+3.8f*Jog)*FreeStride*Pace+.9f*Lead;
            Arm.Roll+=F*(4.3f*Walking+1.6f*Jog)*FreeStride*Pace-F*2.4f*Drift;
            Arm.Yaw+=F*(3.4f*Lead-2.7f*Drift);
            if(!Left)LocalTip*=FRotator(-13*Pace*FreeStride,28*Pace*FreeStride,0).Quaternion();
            if(!N.Swimming)
            {
                Arm.Pitch+=(Left?7:13)*CarryArm;
                LocalTip=LocalTip*FRotator(-14*CarryArm+6*Trail,3*F*CarryArm-3*F*Drift,
                    5*F*CarryArm+4*F*Trail).Quaternion();
            }
            Arm.Pitch+=Vigilance*6.f+BreathDebt*(1.6f*Exhale-2.2f);
            Arm.Roll+=F*(3.1f*Vigilance+1.4f*BreathDebt);
        }
        const int Index=Left?0:1;
        if(GloveArm)
        {
            // Each sampled rotation is absolute from its own cast bind.
            // Convert only once to the differential chain in FOrraFlex.
            const auto Stage=OrraGloveStage::AtFrame(GloveFrame);
            JointTarget=Stage.Shoulder;
            Pose=Stage.Upper;
            LocalBend=(Stage.Upper.Inverse()*Stage.Forearm).GetNormalized();
            LocalTip=(Stage.Forearm.Inverse()*Stage.Hand).GetNormalized();
            M.Upper[Index].Step(Chest.Inverse()*Pose,0,0,true);
            M.Forearm[Index].Step(LocalBend,0,0,true);
            M.Wrist[Index].Step(LocalTip,0,0,true);
        }
        else
        {
            // Traversal keeps its order. On the ground the walking carriage
            // comes first so guard, block, deflect and the parry accent show.
            if(Traversing)ApplyActionArm(Arm,LocalBend,LocalTip);
            ApplyYardArm(Arm,LocalBend,LocalTip);
            if(!Traversing)ApplyActionArm(Arm,LocalBend,LocalTip);
            const float Rate=SharedMotion && S.ReleaseTime>0?14.f+8.f*Ease(0,.36f,.36f-S.ReleaseTime):
                Preload>0 || ExtendOff>0?39.f:S.Strike>0 || S.Dash>0 || S.Stun>0?(SharedMotion?52.f:76.f):
                (S.Mantle || Guard || S.Parry>0)?38.f:22.f+10*Jog;
            const FQuat SleeveHead=SharedMotion?FQuat::Slerp(FQuat::Identity,R.Column.Collar[Index].Basis,.42):FQuat::Identity;
            const auto& Source=Listening.Side[Index];
            const float Return=YokeAlpha;
            JointTarget=FMath::Lerp(JointTarget,Source.Shoulder,double(Return));
            // Filter the free arm continuously. Blend the measured chain
            // last so returning to a keyed pose never resets visible joints.
            const FQuat UpperFree=M.Upper[Index].Step(SleeveHead*Arm.Quaternion(),Rate,MotionDt,CutPose);
            const FQuat BendFree=M.Forearm[Index].Step(LocalBend,Rate*.93f,MotionDt,CutPose);
            const FQuat TipFree=M.Wrist[Index].Step(LocalTip,Rate*.84f,MotionDt,CutPose);
            Pose=FQuat::Slerp(Chest*UpperFree,Source.Upper,Return);
            LocalBend=FQuat::Slerp(BendFree,Source.Upper.Inverse()*Source.Forearm,Return);
            LocalTip=FQuat::Slerp(TipFree,Source.Forearm.Inverse()*Source.Hand,Return);
        }
        if(S.Mantle)
        {
            // Reach for the edge separately on each side. Keep the hand in
            // deck space while the shoulder rises through the support phase.
            const float U=HookT+(Left?0.f:-.047f);
            const float Contact=Ease(.015f,.305f,U)*(1-Ease(.435f,.71f,U));
            const FVector Elbow=FOrraFlex::NellElbow(-F);
            const FVector Wrist=FOrraFlex::NellWrist(-F);
            const FVector Upper=Elbow-Joint,Lower=Wrist-Elbow;
            const double A=Upper.Size(),B=Lower.Size();
            const FVector Edge=Facing.UnrotateVector(S.HookEnd-N.Pos);
            const FVector Goal(Edge.X-52,-19*F,Edge.Z+5);
            const FVector ReachAxis=(Goal-JointTarget).GetSafeNormal();
            const double Span=FMath::Clamp((Goal-JointTarget).Size(),A-B+1.,A+B-.25);
            const double Along=(A*A-B*B+Span*Span)/(2*Span);
            const FVector Outside(-.5,-F,.34);
            const FVector Out=(Outside-ReachAxis*(Outside|ReachAxis)).GetSafeNormal();
            const FVector BendAt=Along*ReachAxis+Out*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
            const FQuat Top=FQuat::FindBetweenNormals(Upper.GetSafeNormal(),BendAt.GetSafeNormal());
            const FQuat Bottom=FQuat::FindBetweenNormals(Lower.GetSafeNormal(),(Span*ReachAxis-BendAt).GetSafeNormal());
            const FQuat Flat=FQuat::FindBetweenVectors(FVector(3.4,0,-10),FVector(10,0,-3));
            Pose=FQuat::Slerp(Pose,Top,Contact);
            LocalBend=FQuat::Slerp(LocalBend,Top.Inverse()*Bottom,Contact);
            LocalTip=FQuat::Slerp(LocalTip,Bottom.Inverse()*Flat,Contact);
        }
        if(SharedMotion && !GloveArm && R.Idle.Uses(Index) && YokeAlpha>0.f && !Traversing && !S.Mantle)
        {
            if(!Left)
            {
                const FVector BindElbow=FOrraFlex::NellElbow(1.);
                R.Idle.Reach(OrraNightStage::Listening[0].Skull,R.Mind.RestingHead(),JointTarget,
                    BindElbow-Joint,FOrraFlex::NellWrist(1.)-BindElbow,YokeAlpha,Pose,LocalBend,LocalTip);
            }
            else
            {
                // Apply just the glove study's movement relative to frame 1.
                // The current shoulder, ribs, camera and face keep their own clocks.
                const auto Start=OrraGloveStage::AtFrame(1.);
                const auto Sample=OrraGloveStage::AtFrame(R.Idle.GloveFrame());
                const double W=R.Idle.Blend*YokeAlpha;
                auto Delta=[&](FQuat Initial,FQuat Current){
                    return FQuat::Slerp(FQuat::Identity,Current*Initial.Inverse(),W);
                };
                Pose=Delta(Start.Upper,Sample.Upper)*Pose;
                LocalBend=Delta(Start.Upper.Inverse()*Start.Forearm,Sample.Upper.Inverse()*Sample.Forearm)*LocalBend;
                LocalTip=Delta(Start.Forearm.Inverse()*Start.Hand,Sample.Forearm.Inverse()*Sample.Hand)*LocalTip;
                if(R.Idle.Kind==FOrraIdleGesture::Brush)
                {
                    // A single downward sweep along the bodice.
                    const double StrokePhase=R.Idle.Stroke();
                    Pose=FQuat(FVector::RightVector,(-.24+.28*StrokePhase)*W)*Pose;
                    LocalTip=FQuat(FVector::ForwardVector,(.12-.23*StrokePhase)*W)*LocalTip;
                }
            }
        }
        if(Traversing || ReachWall>0) YardReach(Joint,JointTarget,Pose,LocalBend,LocalTip,Chest,Index);
        if(SharedMotion && Left && Part.Flex)
        {
            #include "OrraHandContact.inl"
        }
    }
    else if (IsHead)
    {
        if(!SharedMotion)JointTarget+=Chest.RotateVector(FVector(1.15,0,-.48));
        const bool LiveFocus=Part.Flex && !NellStudy;
        if(LiveFocus)Part.Flex->Attention=R.Mind;
        const float Survey = R.HeadTrack;
        const float Glance = (1-M.Focus.Value)* ((LiveFocus?0.f:5.1f * FMath::Sin(Time * 1.37f))+
            .31f*Survey*(Preview?0.f:1.f)) * (1 - Cut);
        Pose = FRotator(-2.2-1.67f*Rest+.23 * Torso.Pitch + .63f * Exhale - 7 * Load + 10 * KickX +
            13 * Sip + 12 * Pull - 5 * Falling + (N.Swimming ? 21 * SwimRun : 0),
            .23 * Torso.Yaw + Glance + 4.25f*Rest - 5 * Hand * Coil, .31 * Torso.Roll - 5 * KickY + (LiveFocus?0.f:FMath::Sin(Time * 2)*(1-.51f*Rest))+Rest*(.16f+.23f*Exhale)).Quaternion();
        // Let the eyes acquire a direction first. At rest the head
        // follows the rotated shoulder line with a small further glance.
        if(Rest>0)
        {
            const float Search=Preview?0.f:Survey;
            const FQuat HeadLook=FRotator(-.8f-.7f*Exhale, .215f*Search+(LiveFocus?0.f:1.8f*FMath::Sin(Time*1.37f)),
                .45f*Exhale).Quaternion();
            Pose=FQuat::Slerp(Pose,Chest*HeadLook,Rest*(1-M.Focus.Value));
        }
        if(SharedMotion && YokeAlpha>0.f)
            Pose=FQuat::Slerp(Pose,OrraNightStage::Listening[0].Head,YokeAlpha);
        if(LiveFocus && !R.Mind.Resting && !R.Mind.FollowingTake)
            Pose=Pose*Part.Flex->Attention.Head.Quaternion();
        ApplyActionHead(Pose);
        ApplyYardHead(Pose);
        if(YardRecord && YardFrame>=0 && S.Traverse==EYardTraverse::Hang)
            UE_LOG(LogTemp,Display,TEXT("YARD_HANG %d %.3f %.3f %.3f %.3f"),
                YardFrame,S.SlideSpeed,S.HangLag,Pose.Rotator().Yaw,Shift.Y);
        if(YardFree)Pose=FRotator(1.8*R.Column.Fore.Value,17*R.Column.Pivot.Value,
            -3.9*R.Column.Side.Value).Quaternion()*Pose;
        if(Part.Flex)
        {
            const FVector EyeLever=FVector(6.15764,0,158.121-FOrraFace::HeadDrop)-Joint;
            if(LiveFocus)
            {
                #include "OrraFixation.inl"
            }
            // Solve the collar in the same facing frame as the head. Match
            // the bodice's lift in chest space, then remove the full head
            // transform, including the small forward lean above.
            auto& Neck=*Part.Flex;
            // The face mesh has its armature factored out by the exporter.
            // Reapply the measured cranial pose once, upstream of neck skin.
            const bool Turning=TurnFrame>0.;
            // Attention changes the pose *within* the standing rig. It must
            // never select a different origin for the head on a quiet beat.
            const float SeatWeight=Turning?1.f:SharedMotion?YokeAlpha:0.f;
            const float Gesture=Turning?1.f:R.Mind.FaceTrack*(1-M.Focus.Value);
            const float SourceWeight=SeatWeight*Gesture;
            const auto Native=OrraNightStage::At(Turning?TurnFrame:R.Mind.Frame,Turning);
            Pose=FQuat::Slerp(Pose,Native.Head,SourceWeight);
            if(LiveFocus && !Turning && R.Mind.Calm>0.f)
                Pose=FQuat::Slerp(Pose,R.Mind.RestingHead(),R.Mind.Calm);
            if(DashLanding)
                Pose=FQuat::Slerp(Pose,Chest*FRotator(-32.,21.,-6.).Quaternion(),RollCurl);
            if(SharedMotion && LiveFocus)
                Pose=R.Column.NeckEffort(Pose,MotionDt,CutPose,1.-SeatWeight,
                    S.PathCapacity(2*OrraMuscle::SCM),S.PathCapacity(2*OrraMuscle::SCM+1));
            const double Lift=.51*R.LungVolume*(1+.47f*R.Winded);
            const FVector Collar=Waist+Shift+Arc+Chest.RotateVector(Neck.NeckRoot-Waist+
                R.Column.CollarFit+FVector(0,0,Lift*R.Column.BreathAt(Neck.NeckRoot.Z)));
            if(SharedMotion)
            {
                if(!Neck.Cervical)Neck.Cervical=MakeUnique<FOrraCervical>();
                const float Glide=.48f*Push+.24f*Pace+.19f*Load+ListenWeight*ListenPose.NeckReach;
                // At a walk the neck leans back toward the middle, so the
                // head travels less than the collar beneath it. The reel's
                // head moves a third as far as its chest.
                const float Across=.26f*Veer+(.32f-1.06f*StepWeight*(1.f-Sneak))*Stance+ListenWeight*ListenPose.NeckSway;
                const FVector Bend=Neck.Cervical->Solve(Chest,Pose,Glide,Across,MotionDt,CutPose);
                Neck.Cervical->Sample(R.Mind.Frame,Turning,SourceWeight);
                // Express the joint as a lever from the measured upper
                // thorax. Only locomotion supplies a free cervical bend.
                const auto& Base=OrraNightStage::Listening[0];
                const FVector Lever=FVector(0.,0.,155.-FOrraFace::HeadDrop)-Joint;
                const FVector BaseLink=Base.Skull-Base.Head.RotateVector(Lever)-Base.Collar;
                const FVector TakeLink=Native.Skull-Native.Head.RotateVector(Lever)-Native.Collar;
                const FVector BindBack(-2.32545,.83349,134.38424);
                FVector UpperBack=BindBack;
                FQuat BackBasis;
                R.Column.Skin(UpperBack.Z,UpperBack,BackBasis);
                const FVector SupportAt=Waist+Shift+Arc+Chest.RotateVector(UpperBack-Waist);
                const FVector LocalLink=OrraNightIdle::Frames[0].Chest.UnrotateVector(BaseLink);
                const FVector MovingLink=Chest.RotateVector(LocalLink)+Bend;
                const FVector SeatedLink=FMath::Lerp(BaseLink,TakeLink,double(Gesture));
                JointTarget=SupportAt+FMath::Lerp(MovingLink,SeatedLink,double(SeatWeight));
                const FVector BindC7(0,0,Orra::FYardSpine::Top);
                FVector C7=BindC7;
                FQuat NeckBase;
                R.Column.Skin(C7.Z,C7,NeckBase);
                if(LiveFocus)
                {
                    const FVector C7At=Waist+Shift+Arc+Chest.RotateVector(C7-Waist);
                    const auto& NeckChain=*Neck.Cervical;
                    const FQuat C3=NeckChain.Joints[4].Basis;
                    R.Column.Cervical03=FTransform(C3,NeckChain.Centres[4]-C3.RotateVector(NeckChain.Rest[4]));
                    R.Column.MeasureNeck(Pose,JointTarget-C7At,BindBack+LocalLink-BindC7);
                }
                if(YardJoints || YardRecord)
                {
                    for(int I=1;I<=8;I++)
                    {
                        const FVector Live=Waist+Shift+Arc+Chest.RotateVector(C7-Waist+Neck.Cervical->Centres[I]);
                        CervicalPoint[I-1]=Pose.UnrotateVector(Live-JointTarget);
                    }
                    HaveNeck=true;
                }
            }
            Neck.CollarRotation=Pose.Inverse()*Chest;
            Neck.CollarOffset=Joint-Neck.NeckRoot+Pose.UnrotateVector(Collar-JointTarget);
            if(LiveFocus)
            {
                EyeBreathDebt=BreathDebt;
                EyeListening=ListeningAlpha;
                EyeYoke=YokeAlpha;
            }
        }
    }
    else if (IsSkirt)
    {
        // A slower turn at the waist lets the long back panel carry past the
        // shoulder, with the hem lifting on takeoff and settling after impact.
        Pose = SharedMotion?Pelvis:HemFrame;
    }
    else if (IsLeg)
    {
        const FVector Hip(0, -Orra::YardHalfSeat * F, Orra::YardHipHeight);
        const float Phase = GaitPhase + (Left ? 0 : PI);
        auto& Foot=R.Feet[Left?0:1];
        const auto& Other=R.Feet[Left?1:0];
        if(Part.Flex && N.Swimming)Part.Flex->LoadSole();

        if (N.Swimming)
        {
            Foot={};
            LocalBend=FRotator(-24 + 21 * F * FMath::Sin(Time*8.5f-.72f),0,0).Quaternion();
            LocalTip=FRotator(-28,0,0).Quaternion();
            Joint = Hip;
            JointTarget += Chest.RotateVector(Hip - Waist);
            Pose = Chest * FRotator(-8 + F * (9 + 13 * SwimRun) * FMath::Sin(Time * 8.5f),
                0, F * (4 + 4 * Stroke)).Quaternion();
        }
        else
        {
            const bool GroundStride=YardFree || (!SharedMotion && !S.Mantle && !InAction);
            // Fraction of the first step from rest taken by this boot, or -1.
            const float FirstU=YardFree && N.Grounded && !MeasuredStep?
                S.FirstStep(F,YardStride.Span*YardStride.Rate):-1.f;
            const float FirstPeel=FirstU>=0.f?Orra::FFirstStep::Peel(FirstU)*M.Leave.Value:0.f;
            // The peeling boot bends at the ball and pivots on its toe
            // before the root has the speed that rolls an ordinary step.
            const float Rollover=FMath::Max(FirstPeel,
                GroundStride && N.Grounded && (SharedMotion || !N.Sneak) && S.Stun<=0 && S.StandFromLedge<=0?
                Orra::RunSupport(S.SpringLeft,S.Landing)*Ease(30,125,Speed):0.f);
            const float Running=Ease(180,460,Speed);
            const float RunStep=Rollover*Running*(1-CatchStep);
            float FootX,FootY,Clearance,BootYaw,ToeOff;
            float EdgeRoll=0.f,PressureGain=0.f;
            double ToeLoad;
            float SwingWalk=0.f;
            bool Swinging;
            if(SharedMotion)
            {
                const Orra::FGroundFoot Step(YardStride,Phase,F,AlongGround,AcrossGround,
                    BootDrive,1.f-.08f*S.HemTension);
                FootX=Step.X;
                FootY=Step.Y;
                Clearance=Step.Clearance;
                BootYaw=Step.Yaw;
                ToeOff=Step.Pitch*(1.f-.16f*S.Effort.Heavy()*Sprint*Step.Toe);
                ToeLoad=Step.Toe;
                EdgeRoll=Step.Roll;
                PressureGain=Step.Load*StepWeight;
                if(YardFree && N.Grounded && !MeasuredStep && S.SpringTime<=0 &&
                   S.Landing<=0 && CatchStep<=0 && S.StandFromLedge<=0 && Sneak<.999f)
                    SwingWalk=Step.SwingWalk*Ease(.72f,.98f,BootDrive)*(1.f-Sneak);
                Swinging=Step.Free && BootDrive>.06f;
                if(FirstU>=0.f)
                {
                    // The first step of a walk from rest. Both ends are
                    // fixed in the world. The boot leaves the mark it
                    // stood on and meets a contact placed from the
                    // distance the body still has to cover.
                    if(!Foot.Starting)
                    {
                        Foot.Starting=true;
                        Foot.StartFrom=Foot.Anchor;
                        Foot.StartHeading=Foot.Heading;
                    }
                    const FVector StartVelocity(N.Vel.X,N.Vel.Y,0);
                    const FVector StartWay=StartVelocity.SizeSquared()>25.?StartVelocity.GetSafeNormal():S.LastTravel.IsNearlyZero()?
                        Facing.RotateVector(FVector(AlongGround,AcrossGround,0)).GetSafeNormal2D():S.LastTravel;
                    const FVector LocalWay=Facing.UnrotateVector(StartWay);
                    const float StartHem=1.f-.08f*S.HemTension;
                    const float StartArc=YardStride.Span*YardStride.Rate;
                    const Orra::FGroundFoot FirstLift(YardStride,Orra::FFirstStep::Phase(YardStride,FirstU),F,
                        float(LocalWay.X),float(LocalWay.Y),1.f,StartHem);
                    const Orra::FGroundFoot FirstLand(YardStride,.001f-StartArc,F,float(LocalWay.X),float(LocalWay.Y),1.f,StartHem);
                    const float FirstReach=Orra::FFirstStep::Reach;
                    const FVector FirstContact=N.Pos+StartWay*((1.f-FirstU)*Orra::FFirstStep::Advance(YardStride))+
                        Facing.RotateVector(FVector(FirstReach*FirstLand.X,FMath::Lerp(-F*9.6f,FirstLand.Y,FirstReach),0));
                    const FVector FirstSole=FMath::Lerp(Foot.StartFrom,FirstContact,double(Orra::FFirstStep::Travel(FirstU)));
                    const FVector FirstLocal=Facing.UnrotateVector(FirstSole-N.Pos);
                    const float FirstTurn=FRotator::NormalizeAxis(ActorYaw+FirstLand.Yaw-Foot.StartHeading);
                    FootX=float(FirstLocal.X);
                    FootY=float(FirstLocal.Y);
                    Clearance=FirstLift.Clearance;
                    BootYaw=FRotator::NormalizeAxis(Foot.StartHeading+FirstTurn*Ease(.1f,.9f,FirstU)-ActorYaw);
                    ToeOff=FirstLift.Pitch*Orra::FFirstStep::Peel(FirstU);
                    ToeLoad=FirstLift.Toe*Orra::FFirstStep::Peel(FirstU);
                    EdgeRoll=FirstLift.Roll*Orra::FFirstStep::Peel(FirstU);
                    PressureGain=0.f;
                    SwingWalk=0.f;
                    Swinging=FirstU>0.f && FirstU<1.f;
                    Foot.StartLand=FirstContact;
                    Foot.LandHeading=ActorYaw+FirstLand.Yaw;
                    Foot.StartU=FirstU;
                }
            }
            else
            {
                // The city has its own stride scale and swimming approach.
                const float Rate=Orra::StrideRate(Speed,Sneak);
                const float Span=Orra::HalfStep(Speed,Sneak);
                const float Contact=Span*Rate;
                const float Cycle=FMath::Fmod(Phase,2.f*PI);
                const float ArcLength=2*PI-2*Contact;
                const float RollPhase=(Cycle-Contact)/ArcLength;
                const float Flight=FMath::Clamp(RollPhase,0.f,1.f);
                const float Lift=FMath::Square(FMath::Sin(PI*Flight));
                const float TravelInAir=ArcLength/Rate;
                const float FootTravel=Cycle<Contact?-Cycle/Rate:Cycle>2*PI-Contact?
                    (2*PI-Cycle)/Rate:(2*Span+TravelInAir)*Ease(0,1,Flight)-Span-TravelInAir*Flight;
                const float FootStep=FootTravel*TravelWeight;
                const float Outward=FMath::Max(-4.f,-F*StepY*FootStep*.73f);
                FootX=StepX*FootStep+F*(8*Brace+4*Sneak+6*Load)+F*Hand*(5*Coil-12*Lunge)+
                    F*(24*Rising+10*Falling+13*Pull);
                FootY=float(Hip.Y)-F*(Outward+1+3*Brace+2*Sneak+4*Cut+4*Load+4*Falling);
                Clearance=Lift*Pace*TravelWeight*(10+6*Sprint-3*Walking-3*Sneak)+
                    (Left?11*Rising:3*Rising)+3*Falling+4*Pull;
                BootYaw=-F*(6+8*Brace)+11*StepY+Hips*.4f;
                const float BackwardRoll=Rollover*Ease(.18f,.88f,-StepX)*(1-CatchStep);
                const float ToeRoll=-24*BeatAt(RollPhase,-.093f,.18f,.56f)+10*BeatAt(RollPhase,.56f,.9f,1.11f);
                const float SupportPhase=(Cycle>PI?Cycle-2.f*PI:Cycle)/Contact;
                const bool InFlight=Flight>0 && Flight<1;
                const float PushOffPitch=-(21+9*Running)*(InFlight?1-Ease(.05f,.50f,Flight):
                    Ease(-.08f-.34f*RunStep,1.f,SupportPhase));
                const float ReceivePitch=(11-4*Running)*(InFlight?Ease(.64f,.96f,Flight):1-Ease(-1.f,-.35f,SupportPhase));
                const float RetreatPitch=InFlight?6*(1-Ease(.04f,.36f,Flight))-(17.f+8.f*Running)*Ease(.46f,.96f,Flight):
                    6*Ease(.08f,1.f,SupportPhase)-(17.f+8.f*Running)*(1-Ease(-1.f,.28f,SupportPhase));
                ToeOff=FMath::Lerp(FMath::Lerp(ToeRoll,PushOffPitch+ReceivePitch,Rollover),RetreatPitch,BackwardRoll)*Pace*TravelWeight;
                ToeLoad=FMath::Lerp(InFlight?1-Ease(0,.17f,Flight):Ease(.05f,.94f,SupportPhase),
                    InFlight?Ease(.83f,1.f,Flight):1-Ease(-.94f,-.05f,SupportPhase),BackwardRoll);
                Swinging=InFlight && Pace>.06f;
            }
            if(S.Mantle)
            {
                const float FoldLeg=BeatAt(HookT,Left?.18f:.34f,Left?.51f:.67f,.945f);
                FootX=FMath::Lerp(FootX,Left?21.f:-22.f,MantleWeight);
                Clearance+=FoldLeg*(Left?33:26);
            }
            // A planted pair in Night Listening, in the same actor space
            // as the pelvis. Foot targets stop following the changing gait
            // before the upper body finishes settling.
            const auto& RestLeg=Listening.Side[Left?0:1];
            const FRotator SeatedBoot=RestLeg.Boot.Rotator();
            const bool QuietLane=!Traversing && N.Grounded && (SharedMotion || !N.Sneak) && !MeasuredStep &&
                S.SpringTime<=0 && S.Landing<=0 && S.StandFromLedge<=0 && CatchStep<=0 &&
                S.Stun<=0 && !InAction;
            const float QuietDrive=QuietLane?FMath::Max(ListeningAlpha,(1.f-Ease(.06f,.83f,Pace))*FreeStride):0.f;
            // The travelling foot finishes its step as the root stops.
            // Residual arm and pelvic drive can outlast that contact.
            float QuietFoot=FMath::Lerp(QuietDrive,1.f,
                Ease(.60f,.85f,QuietDrive)*(1.f-Ease(0.f,18.f,Speed)));
            // Resting knee and boot rotations belong to the upright pelvis.
            // Releasing crouch must not restore them before the hips rise.
            if(SharedMotion)QuietFoot*=1.f-Sneak;
            if(FirstU>=0.f)QuietFoot*=1.f-M.Leave.Value;
            if(QuietFoot>0.f)
            {
                const FVector SeatOrigin=RestLeg.Ankle-RestLeg.Boot.RotateVector(FVector(-.8,0.,10.));
                FootX=FMath::Lerp(FootX,float(SeatOrigin.X),QuietFoot);
                FootY=FMath::Lerp(FootY,float(SeatOrigin.Y),QuietFoot);
                BootYaw=FMath::Lerp(BootYaw,float(SeatedBoot.Yaw),QuietFoot);
                Clearance*=1.f-QuietFoot;
            }
            // The last step of an unhurried walk. A boot that is in the air
            // when the stick is released, or leaves the floor afterwards,
            // travels on one path to its resting mark at the place the
            // root will stop. It keeps its speed at the start and has none
            // at the mark, which is fixed in the world, so it is never
            // drawn back under her as the root slows. The other boot
            // starts its gathering step as soon as this one is down.
            const bool HaltLane=SharedMotion && YardFree && QuietLane && S.Strolling && S.LastTravel.IsNearlyZero() && !CutPose;
            const bool HaltDone=Foot.Halting && Foot.HaltClock>=Foot.HaltTime;
            if(!HaltLane || (Speed<3.f && (!Foot.Halting || HaltDone)))Foot.Halting=false;
            if(HaltLane && (Foot.Halting || Speed>=3.f))
            {
                const FVector HaltDrift(N.Vel.X,N.Vel.Y,0);
                const double HaltPace=HaltDrift.Size();
                const FVector HaltWay=HaltPace>1.?HaltDrift/HaltPace:FVector::ZeroVector;
                // The brake takes a moment to build. Allow for that ground.
                const double BrakeBuilt=HaltPace>1.?FMath::Clamp(-(S.GroundDrive|HaltWay)/Orra::WalkDrive(HaltPace,0.,true),0.,1.):1.;
                const FVector HaltSeat=RestLeg.Ankle-RestLeg.Boot.RotateVector(FVector(-.8,0.,10.));
                const FVector HaltRest=N.Pos+HaltWay*(Orra::WalkHalt(HaltPace)+.04*HaltPace*(1.-BrakeBuilt))+
                    Facing.RotateVector(FMath::Lerp(FVector(HaltSeat.X,HaltSeat.Y,0.),FVector(0.,-F*9.6,0.),double(Sneak)));
                const double HaltFar=FVector::Dist2D(HaltRest,Foot.Anchor);
                const bool OtherDown=Other.Halting && Other.HaltClock>=Other.HaltTime;
                const bool StepsUp=!Foot.Halting && !Swinging && OtherDown && !Foot.Released && Foot.Duration<=0 && HaltFar>2.;
                if(!Foot.Halting && ((Swinging && Clearance>.02f) || StepsUp))
                {
                    Foot.Halting=true;
                    Foot.Gathering=StepsUp;
                    Foot.HaltClock=0.f;
                    // A planted boot leaves from the footprint it made.
                    Foot.HaltFrom=StepsUp && Foot.Planted?
                        FVector(Foot.SoleOrigin.X,Foot.SoleOrigin.Y,Foot.Anchor.Z):Foot.Anchor;
                    Foot.HaltLift=StepsUp?0.f:Clearance;
                    Foot.HaltPitch=StepsUp?0.f:ToeOff;
                    Foot.HaltHeading=Foot.Heading;
                    // The gathering boot takes its time. The reaching one
                    // has to be down before the weight arrives.
                    Foot.HaltTime=StepsUp?FMath::Clamp(float(HaltFar)/110.f+.1f,.2f,.36f):
                        FMath::Clamp(float(HaltFar)/190.f+.08f,.16f,.34f);
                    Foot.HaltSpeed=StepsUp?FVector::ZeroVector:
                        FVector(Foot.Velocity.X,Foot.Velocity.Y,0).GetClampedToMaxSize(2.5*HaltFar/Foot.HaltTime);
                }
                if(Foot.Halting)
                {
                    if(Foot.HaltClock<Foot.HaltTime)Foot.HaltMark=HaltRest;
                    Foot.HaltClock+=MotionDt;
                    const float HaltU=FMath::Clamp(Foot.HaltClock/Foot.HaltTime,0.f,1.f);
                    const FVector HaltSole=FMath::CubicInterp(Foot.HaltFrom,Foot.HaltSpeed*double(Foot.HaltTime),
                        Foot.HaltMark,FVector::ZeroVector,double(HaltU));
                    const FVector HaltLocal=Facing.UnrotateVector(HaltSole-N.Pos);
                    const float HaltRise=FMath::Min(Foot.Gathering?4.6f:3.4f,float(FVector::Dist2D(Foot.HaltMark,Foot.HaltFrom))/7.f);
                    const float HaltTurn=FRotator::NormalizeAxis(ActorYaw+float(SeatedBoot.Yaw)-Foot.HaltHeading);
                    FootX=float(HaltLocal.X);
                    FootY=float(HaltLocal.Y);
                    Clearance=Foot.HaltLift*FMath::Square(1.f-HaltU)+HaltRise*FMath::Sin(PI*HaltU);
                    BootYaw=FRotator::NormalizeAxis(Foot.HaltHeading+HaltTurn*Ease(.1f,.9f,HaltU)-ActorYaw);
                    // The gathering boot peels from the heel. Both arrive
                    // with the heel a little ahead of the toe, then flat.
                    ToeOff=Foot.HaltPitch*(1.f-Ease(0.f,.6f,HaltU))-(Foot.Gathering?15.f*BeatAt(HaltU,0.f,.26f,.62f):0.f)+
                        4.f*BeatAt(HaltU,.5f,.82f,1.f);
                    ToeLoad*=1.f-HaltU;
                    EdgeRoll*=1.f-HaltU;
                    PressureGain=0.f;
                    SwingWalk=0.f;
                    Swinging=HaltU<1.f;
                    // In the air the boot keeps the pitch of its own path.
                    // The resting pitch and knee line leave over the first
                    // fifth of the step and return as it lands.
                    QuietFoot*=1.f-Ease(0.f,.2f,HaltU)*(1.f-Ease(.55f,1.f,HaltU));
                }
            }
            ApplyActionFoot(FootX,FootY,Clearance,BootYaw);
            if(Evading)
            {
                ToeLoad=EvasionBall;
                EdgeRoll=EvasionEdge;
            }
            ApplyYardStep(FootX,FootY,Clearance,BootYaw);
            if(KneePass>0.f && F*S.RunningLead>0.f && Clearance>.1f)Swinging=true;
            // Ground stride fades to zero at release. Its shrinking step
            // must not drag the loaded sole back under a travelling pelvis.
            // In retreat the rear foot presses first, then reaches back.
            const bool RunPush=OpenJump && N.Grounded && S.RestLaunch<.01f &&
                (((KneePass>0.f || LongLeap) && F*S.RunningLead<0.f) ||
                 (Leap.Along<-.89f && Speed>205.f && F*Leap.Lead>0.f));
            if(RunPush)
            {
                // Bring the foot to the deck ahead of the moving hip.
                // Cancel approach travel as the ball of the foot accepts
                // weight. Preserve extension for the last ankle roll.
                // Place the free boot ahead of the hip before pinning it.
                // During a fast reversal it may still carry an old anchor.
                const bool FastTransfer=LongLeap || Leap.Along<-.89f;
                const float PushWeight=LongLeap?1.f-Ease(.115f,.25f,S.SpringLeft):
                    FastTransfer?1.f-Ease(.102f,.206f,S.SpringLeft):
                    1.f-Ease(.068f,.133f,S.SpringLeft);
                const float PushReach=FMath::Clamp(Speed*S.SpringLeft-(Leap.Along<-.89f?16.f:21.f),-22.f,LongLeap?26.f:24.f);
                if(FastTransfer && PushWeight>0.f)Swinging=true;
                FootX=FMath::Lerp(FootX,PushReach*Leap.Along,PushWeight);
                Clearance*=1.f-PushWeight;
                // The swing carries the toe low. Level the sole as it
                // comes to the plant. The last roll then lifts the heel.
                ToeOff*=1.f-PushWeight;
            }
            // Both heels receive the long jump. Let the trailing foot
            // leave first and keep the leading sole fixed in world space
            // while the centre of mass passes over it.
            const bool LongCatch=LongLeap && JumpRecovery && !DashLanding &&
                LandT*FOrraSim::YardLanding<(F*S.RunningLead>0.f?.089f:.045f);
            const bool JumpPlant=LongCatch || (RunPush && S.SpringLeft<=.068f);
            if(JumpPlant)
            {
                Swinging=false;
                if(LongCatch)Clearance=0;
            }
            Clearance+=DeckStep;
            // Use the same clock as the committed push and catch. An unloaded
            // boot can still be within a millimetre of the deck.
            const auto BoundArc=EvasionLane.Transfer(false,false,FirstFoot,EvadeT);
            const bool BoundFree=ActionBound && (!N.Grounded ||
                (EvadeT>=BoundArc.Off && EvadeT<BoundArc.Down) || Clearance>.015f);
            const bool BoundPlant=ActionBound && !BoundFree;
            const bool Pinned=JumpPlant || BoundPlant;
            if(BoundFree)EvasionSupport=0.f;
            // Keep the last actual contact in world space. Leaving a plant
            // can start partway through the gait, especially after a turn.
            const FVector Want=N.Pos+Facing.RotateVector({FootX,FootY,0});
            const float WantYaw=ActorYaw+BootYaw;
            const bool TurningOnDeck=Pressing && PressT>=.98f;
            const bool Airborne=(!N.Grounded && !TurningOnDeck) || Slip>.01f || S.HookLeft>0;
            // Distance phase can freeze halfway through swing during a
            // stop. As soon as the fitted sole has reached the deck, let
            // the other foot gather before the rising hip runs out of reach.
            const bool ArrivingAtRest=QuietFoot>.95f && Speed<5.f && Clearance<.16f &&
                !CutPose && Part.Flex && Part.Flex->FootRig;
            bool GroundedAtRest=false;
            if(ArrivingAtRest)
            {
                const auto& Sole=*Part.Flex->FootRig;
                GroundedAtRest=Sole.HeelContact>.8;
                for(const auto& Toe:Sole.Toe)if(Toe.Contact>.8)GroundedAtRest=true;
            }
            const bool Released=ActionBound?BoundFree:MeasuredStep?Clearance>.015f:
                Airborne || (Swinging && !GroundedAtRest);
            const bool Initialize=CutPose || !Foot.Ready;
            const FVector AnchorBefore=Foot.Anchor;
            if(Initialize)
            {
                Foot={};
                Foot.Ready=true;
                Foot.Anchor=Want;
                Foot.Heading=WantYaw;
                Foot.Released=Released;
            }
            const double Miss=FVector::Dist2D(Foot.Anchor,Want);
            const float YawGap=FRotator::NormalizeAxis(WantYaw-Foot.Heading);
            const bool Loaded=!Other.Released && Other.Duration<=0;
            const bool Stretched=FVector::Dist2D(Foot.Anchor,N.Pos)>45. || FMath::Abs(YawGap)>(TurningOnDeck?21:85);
            // A measured transfer has already advanced the free boot from
            // its world anchor. Never start a second walk cycle on top.
            // The flight track is already relative to the moving pelvis.
            // A world-space catch-up here would drag the free heel back
            // by the distance travelled since the start of the jump.
            if(MeasuredStep || FlightPhase>=0 || JumpPlant || (RunPush && (LongLeap || Leap.Along<-.89f)))Foot.Duration=0;
            else if(Foot.Duration<=0 && ((Released && !Foot.Released) ||
                (!Released && (Stretched || (Loaded && (Miss>12. || FMath::Abs(YawGap)>33 ||
                    (QuietFoot>.94f && Speed<5.f && R.AfterEvasion<.4f && (Miss>1.5 || FMath::Abs(YawGap)>4.f))))))))
            {
                Foot.Elapsed=0;
                if(Released && !Foot.Planted)Foot.SoleOrigin=Foot.Anchor;
                Foot.Duration=Released?(Airborne?.083f:FMath::Lerp(.15f,.065f,Jog)):
                    FMath::Lerp(.215f,.102f,FMath::Max(Jog,Stretched?1.f:0.f));
                // During travel the swing curve already lifts the free boot.
                // Retargeting the support ankle mustn't lift the other foot.
                // Pace lags behind braking. Once the opposite boot has
                // accepted the weight, lift this one through its entire
                // catch-up step even if the stride drive is still high.
                const float Gathering=YardFree && Loaded && !Airborne && CatchStep<=0 &&
                    S.SpringTime<=0 && S.Landing<=0 && S.StandFromLedge<=0?
                    (1-Ease(35,116,Speed))*Ease(4,18,float(Miss)):0.f;
                Foot.StepHeight=Released?0.f:SharedMotion?5.4f*FMath::Max(Gathering,1-Ease(.01f,.34f,Pace))*(1-Cut):5.4f;
            }
            // The first step from rest has just ended. Keep the contact it
            // was aimed at. The stride underneath is still gaining reach.
            const bool FirstLanded=Foot.Starting && FirstU<0.f && Foot.StartU>.8f && !CutPose;
            if(FirstU<0.f)Foot.Starting=false;
            if(FirstLanded)
            {
                Foot.Anchor=Foot.StartLand;
                Foot.Heading=Foot.LandHeading;
                Foot.Duration=0;
                Foot.FirstPlant=true;
            }
            if(YardFree && Foot.Released && !Released && !MeasuredStep && !Airborne && !FirstLanded &&
               (Speed>70.f || GroundedAtRest) && !Stretched && Miss<30. && CatchStep<=0)
            {
                // First sample after touchdown. Register the true world
                // plant instead of the previous airborne frame (up to
                // 18 cm stale at 30 fps). Leave the heel fixed through load.
                Foot.Anchor=Want;
                Foot.Heading=WantYaw;
                Foot.Duration=0;
            }
            Foot.Released=Released;
            float Blend=(MeasuredStep || Released || (JumpPlant && !Foot.Planted))?1.f:0.f;
            if(Foot.Duration>0)
            {
                // Consume just this frame's share of the remaining arc.
                // A changing target and heading can be followed mid-step.
                const float Before=Ease(0,Foot.Duration,Foot.Elapsed);
                const float Hurry=Ease(40,70,float(FVector::Dist2D(Foot.Anchor,N.Pos)));
                Foot.Elapsed+=MotionDt*FMath::Lerp(1.f,FMath::Max(1.f,Foot.Duration/.08f),Hurry);
                const float After=Ease(0,Foot.Duration,Foot.Elapsed);
                Blend=After>=1.f?1.f:(After-Before)/(1.f-Before);
                Clearance+=Foot.StepHeight*FMath::Square(FMath::Sin(PI*FMath::Min(1.f,Foot.Elapsed/Foot.Duration)));
                if(After>=1.f)Foot.Duration=0;
            }
            Foot.Anchor+=Blend*(Want-Foot.Anchor);
            if(SwingWalk>0.f && Released && Foot.Duration>0 && Foot.StepHeight==0.f)
            {
                // The swing already has a zero world velocity at release.
                // Fade just the last plant's error, never the travel itself.
                const FVector FreeAnchor=Want+Foot.PlantError*(1.f-Ease(0,Foot.Duration,Foot.Elapsed));
                Foot.Anchor=FMath::Lerp(Foot.Anchor,FreeAnchor,SwingWalk);
            }
            Foot.Heading=FRotator::NormalizeAxis(Foot.Heading+Blend*YawGap);
            // YardBoot owns the legs in flight. Seed the stance solver from
            // its receiving heel instead of the hidden walk cycle underneath.
            // Keep the contact in world space through weight acceptance.
            if(!OutsideLeg && ((LowWall && S.VaultOver && PathT>.84f) ||
                (CatchStep>0 && !Released && !Stretched)))
            {
                const FVector Across(-S.Inward.Y,S.Inward.X,0);
                Foot.Anchor=S.TraverseEnd+S.Inward*(14.8+6.*S.VaultDrive)+Across*(12.*Lobe);
                Foot.Heading=S.Inward.Rotation().Yaw+9.f*Lobe;
                Foot.Duration=0;
                Foot.StepHeight=0;
                if(!Traversing)Clearance=0;
            }
            if(Initialize || MotionDt<=0.f)Foot.Velocity=FVector::ZeroVector;
            else Foot.Velocity=(Foot.Anchor-AnchorBefore)/double(MotionDt);
            const FVector Anchored=Facing.UnrotateVector(Foot.Anchor-N.Pos);
            FootX=Anchored.X; FootY=Anchored.Y;
            BootYaw=FRotator::NormalizeAxis(Foot.Heading-ActorYaw);
            const FQuat Seat=SharedMotion?Pelvis:FQuat::Slerp(FRotator(0,Hips,0).Quaternion(),Pelvis,HipWeight);
            const FVector HipTarget = Waist + Shift + Seat.RotateVector(Hip - Waist);
            // Present the forefoot to a predicted landing. Let the heel
            // come down while the knees absorb the descent. A running
            // arrival uses a flatter leading foot than a paired jump.
            const float ToeReceive=YardFree && !S.VaultArrival && S.StandFromLedge<=0?
                (N.Grounded?Ease(95,490,S.LandingSpeed)*(1-Ease(0,.265f,LandT)):
                Ease(95,420,float(-N.Vel.Z))*(1-Ease(.0f,.205f,S.LandingIn))):0.f;
            const float SetDown=ToeReceive*(30.f-23.f*Running);
            const float FlightAnkle=OpenJump && FlightPhase>=0?
                (1.f-Receiving)*Leap.AirPitch(F,AirPhrase.Suspend,StandingLaunch):0.f;
            const float PushHeel=F*S.RunningLead<0.f?13.f*KneePass:0.f;
            // Roll through the foot. The heel leaves first and the boot is
            // on its toe as the root lifts. The free boot of a running jump
            // keeps its earlier, smaller angle.
            const float AerialPitch=SharedMotion?-(28.f+12.f*PairWeight+PushHeel)*ToeDrive*(F*S.RunningLead>0.f?.5f:1.f)-
                (8.f+9.f*PairWeight)*AirPhrase.Suspend+3.f*AirPhrase.Open-SetDown+FlightAnkle+13.f*LongArc.Reach:-16.f*Jump;
            // At a standing jump the pelvis can still be at full height
            // after QuietLane ends, or return there before it resumes.
            // Preserve the support leg through that interval. Switching
            // immediately to the flexed-leg reach collapses the horizontal
            // reach circle, snapping a planted ankle beneath the hip.
            // QuietFoot alone owns the step back to the listening mark.
            const float StandingSupport=YardFree && N.Grounded && !S.WallSpring &&
                !S.VaultArrival && !MeasuredStep && (S.SpringTime>0 || S.Landing>0)?
                (1.f-Ease(2.f,45.f,Speed))*Ease(.0f,.48f,ListeningAlpha)*(1.f-Sneak):0.f;
            const float SeatedLeg=FMath::Max(QuietFoot,StandingSupport);
            const float RunPitch=FMath::Lerp(ActionPitch(ToeOff+AerialPitch),float(SeatedBoot.Pitch),SeatedLeg);
            // In the air the toes point, at an angle held against the floor.
            // Following the last solved shin fed the leg solve its own
            // answer and swung the leading leg of a running jump to chest
            // height. The leading boot lets go early to meet the deck.
            const float FootPoint=OpenJump && FlightPhase>=0 && Foot.HaveDeparture && !Initialize?
                FMath::Max(PointHold,ToeDrive)*(F*S.RunningLead>0.f?1.f-Ease(.2f,.5f,FlightPhase):1.f):0.f;
            const float PitchGoal=LongLeap && JumpRecovery?
                RunPitch*Ease(.075f,.175f,LandT*FOrraSim::YardLanding):
                FMath::Lerp(RunPitch,FMath::Min(RunPitch,-32.f),FootPoint);
            const float PitchRate=MeasuredStep?56.f:27+18*Jog+30*ToeDrive;
            // Blend the actual departing boot before measuring the tread.
            // The knee is then free to flex as the socket starts lowering.
            const float EntryKeep=Foot.HaveDeparture && !Initialize?BoundEntry:0.f;
            Foot.Pitch=Initialize || ActionBound?PitchGoal:
                FMath::Lerp(Foot.Pitch,PitchGoal,1-FMath::Exp(-MotionDt*PitchRate));
            // The unloaded outer edge meets first. Pressure crosses to
            // the inside ball through stance. Roll is about the boot's
            // own forward axis, including side steps and a reversed gait.
            const float HeelEdge=Ease(0,9,Foot.Pitch);
            const float BallEdge=Ease(0,19,-Foot.Pitch);
            const float AtDeck=1-Ease(.2f,5.f,Clearance);
            const float BootRoll=SharedMotion?EdgeRoll*AtDeck:-F*Rollover*AtDeck*TravelWeight*
                (2.5f*HeelEdge-.7f-1.1f*BallEdge)-1.25f*StepY*RunStep*AtDeck;
            Pose=FRotator(Foot.Pitch,BootYaw,FMath::Lerp(BootRoll,float(SeatedBoot.Roll),SeatedLeg)).Quaternion();
            if(EntryKeep>0.f)
            {
                const FQuat IncomingBoot=Foot.DepartThigh*Foot.DepartCalf*Foot.DepartShoe;
                Pose=FQuat::Slerp(Pose,IncomingBoot,EntryKeep);
                Foot.Pitch=float(Pose.Rotator().Pitch);
            }
            // Pick the lowest edge of the actual heel or toe, then fit it to
            // the local deck. Any vertical take-up stays inside the skirt.
            Joint = FVector(0, Hip.Y, 0);
            JointTarget = FVector(FootX, FootY, Clearance);
            float SoleHeight=0.f;
            const float SpringRoll=Evading?EvasionBall:FMath::Max(ToeDrive,ToeReceive);
            const float RigidRoll=FMath::Max(Rollover,SpringRoll);
            const FVector BootPivot=Joint;
            // A limited shin and shoe can leave the actual contact strip
            // different from the requested one. Both use the loaded tread.
            auto PivotDeltaAt=[&](const FQuat& Boot,const FVector& Axis,double Low)
            {
                FVector Strip=FVector::ZeroVector,Original=FVector::ZeroVector;
                const auto& LoadedSole=Part.Flex->Tread();
                double Sum=0.;
                for(int32 I=0;I<LoadedSole.Num();++I)
                {
                    const FVector& V=LoadedSole[I];
                    const double Weight=FMath::Max(0.,.15-((V|Axis)-Low));
                    Strip+=V*Weight;
                    Original+=Part.Flex->Outsole[I]*Weight;
                    Sum+=Weight;
                }
                if(Sum<=0.)return FVector::ZeroVector;
                const FVector Lever=Part.Flex->Tip-BootPivot+Strip/Sum;
                const FVector Flat=FRotator(0,BootYaw,0).RotateVector(Part.Flex->Tip-BootPivot+Original/Sum);
                return Flat-Boot.RotateVector(Lever);
            };
            if(Part.Flex && Part.Flex->Outsole.Num()>0)
            {
                // The first few degrees of heel lift leave the ball down.
                // Once the vamp runs out of flex, the toe becomes the pivot.
                const double BendLimit=FMath::Max((11.+5.*Running)*(.58*AtDeck+.42*ToeLoad)*Rollover*TravelWeight,
                    Evading?12.*EvasionBall:(N.Grounded?22.:4.)*ToeDrive+16.*ToeReceive)*(1.-.18*S.Fabric.Load());
                const double Bend=BendLimit>1.e-5?FMath::DegreesToRadians(
                    BendLimit*FMath::Tanh(FMath::Max(0.,-double(Foot.Pitch))/BendLimit)):0.;
                // Gait flight raises the entire figure after the leg solve.
                // Account for it here so neither sole bears load in air.
                const float AirGap=SharedMotion && GroundStride && N.Grounded?
                    DashStrideLift*Orra::StrideFlightWeight(S.SpringLeft,S.Landing)*Ease(30,125,Speed)*
                    Orra::RunClearance(GaitPhase,Speed,YardStride):0.f;
                const float Seated=GroundStride && N.Grounded?1-Ease(.08f,2.6f,Clearance+AirGap):0.f;
                const float Impact=Ease(95,620,S.LandingSpeed)*BeatAt(LandT,0,.14f,.47f);
                const double Pressure=Evading?EvasionSupport:Seated*((SharedMotion?FMath::Lerp(.47f,0.f,StepWeight)+PressureGain:.47f+.38f*Rollover+.17f*RunStep)+
                    .45*Preload+.6*ToeDrive+.85*Impact);
                // DriveLimb measures the finalized ankle after sole fitting.
                // Feed that leg's completed motor state into the next fit.
                if(Part.Flex->FootRig)
                {
                    auto& Signal=Part.Flex->FootRig->Motor;
                    if(!SharedMotion || Initialize)Signal={};
                    else if(MotionDt>0.)
                    {
                        const auto* Leg=Part.Flex->LimbResponse.Get();
                        if(!Leg || Leg->Arm || Leg->Side!=(Left?0:1) || !Leg->Ready)
                            UE_LOG(LogTemp,Fatal,TEXT("Missing fitted leg motor for %s"),*Part.Key);
                        const int First=FOrraLimbResponse::FirstMuscle-Leg->FirstGroup;
                        Signal={Leg->Drive[First+OrraMuscle::Calf].Value,Leg->Drive[First+OrraMuscle::Tibialis].Value};
                    }
                }
                Part.Flex->DriveFoot(R.FootControl[Left?0:1],MotionDt,CutPose,Foot.Pitch,
                    Bend,Pressure,FMath::Max(ToeLoad,double(ToeDrive)),.11*Pressure*(1.-Ease(0,5,-Foot.Pitch)),
                    .085*Pressure*(1.-Ease(0,5,Foot.Pitch)));
                // A city ramp can run along either world axis. Only tilt
                // the boot on a continuous plane, never across a stair.
                FVector Grade=FVector::UpVector;
                double DeckZ=0.;
                if(!SharedMotion && N.Grounded && !S.Mantle)
                {
                    const FVector At=N.Pos+Facing.RotateVector(FVector(FootX,FootY,0));
                    const double Base=S.Ground(At,20);
                    if(FMath::Abs(Base-N.Pos.Z)<20.)
                    {
                        DeckZ=FMath::Clamp(Base-N.Pos.Z,-9.,14.);
                        auto TiltAt=[&](const FVector& Axis){
                            const FVector Step=Facing.RotateVector(Axis)*4.;
                            const double A=S.Ground(At-Step,20),B=S.Ground(At+Step,20);
                            return FMath::Abs(A+B-2.*Base)<.05 && FMath::Abs(B-A)<6.?(A-B)/8.:0.;
                        };
                        Grade.X=TiltAt(FVector::ForwardVector);
                        Grade.Y=TiltAt(FVector::RightVector);
                        Pose=FQuat::Slerp(FQuat::Identity,
                            FQuat::FindBetweenVectors(FVector::UpVector,Grade),AtDeck)*Pose;
                    }
                }
                if(Part.Flex->FootRig)Part.Flex->FootRig->Grade=Grade;
                const FVector BootCentre=Pose.RotateVector(Part.Flex->Tip-Joint);
                const FVector ContactAxis=Pose.UnrotateVector(Grade);
                double Low=1.e6;
                for(const FVector& V:Part.Flex->Tread())Low=FMath::Min(Low,V|ContactAxis);
                if(RigidRoll>0)
                {
                    // Roll around the heel, forefoot and toe as pressure
                    // migrates. Average a thin contact strip so adjacent
                    // tread vertices trading places cannot snap the ankle.
                    const FVector PivotDelta=PivotDeltaAt(Pose,ContactAxis,Low);
                    JointTarget.X+=RigidRoll*PivotDelta.X;
                    JointTarget.Y+=RigidRoll*PivotDelta.Y;
                }
                SoleHeight=float(.09+DeckZ-(BootCentre|Grade)-Low-
                    (JointTarget.X-FootX)*Grade.X-(JointTarget.Y-FootY)*Grade.Y);
            }
            JointTarget.Z += SoleHeight;
            const FVector Ankle(-.8,Hip.Y,10);
            const FVector Knee(1.2,Hip.Y,49.3);
            FVector Goal=JointTarget+Pose.RotateVector(Ankle-Joint);
            const bool PlainWalk=YardFree && N.Grounded && Sneak<.999f && S.StandFromLedge<=0 &&
                S.SpringTime<=0 && S.Landing<=0 && CatchStep<=0 && S.Stun<=0 &&
                StepX>0.f && FMath::Abs(StepY)<.22f && Speed<284.f;
            // Anchor only the footprint under load. The ankle travels around
            // the changing tread contact, so subtract that lever when capturing
            // the achieved footprint and put it back for each new boot pitch.
            const FVector Rocker(Goal.X-Anchored.X,Goal.Y-Anchored.Y,0.);
            auto SoleLever=[&](const FQuat& Boot,double Low)
            {
                FVector Offset=Boot.RotateVector(Ankle-BootPivot);
                if(RigidRoll>0 && Part.Flex && !Part.Flex->Outsole.IsEmpty())
                    Offset+=RigidRoll*PivotDeltaAt(Boot,Boot.UnrotateVector(FVector::UpVector),Low);
                Offset.Z=0.;
                return Offset;
            };
            // A heel can pass within a millimetre of the deck while the
            // leg is still extending. Wait for its actual stance interval.
            const bool AtLoad=Pinned || (PlainWalk && !Released && Foot.Duration<=0 &&
                Clearance<.16f && (Foot.Planted || Pace>.32f));
            const FVector PlantPoint=Pinned && Foot.Planted?
                Facing.UnrotateVector(Foot.SoleOrigin-N.Pos):Anchored;
            if(Pinned)
            {
                Goal.X=PlantPoint.X+Rocker.X;
                Goal.Y=PlantPoint.Y+Rocker.Y;
            }
            if(PlainWalk && !Initialize && Foot.HasAnkle)
            {
                const FVector Travelling=Goal;
                if(AtLoad && Foot.Planted)
                {
                    const FVector Pin=Facing.UnrotateVector(Foot.SoleOrigin-N.Pos)+Rocker;
                    Goal.X=Pin.X;
                    Goal.Y=Pin.Y;
                }
                else if(Released && Foot.Duration>0 && Foot.StepHeight==0.f)
                {
                    // The projected plant and ideal stride can differ by
                    // millimetres. Unload that offset over the first part
                    // of toe release instead of jumping onto the free arc.
                    const FVector Pin=Facing.UnrotateVector(Foot.SoleOrigin-N.Pos)+Rocker;
                    const double Hold=(1.-SwingWalk)*FMath::Exp(-100.*Foot.Elapsed);
                    Goal.X=FMath::Lerp(Goal.X,Pin.X,Hold);
                    Goal.Y=FMath::Lerp(Goal.Y,Pin.Y,Hold);
                }
                const FVector Prior=Facing.UnrotateVector(Foot.AnkleWorld-N.Pos);
                // The first step arrives on its mark on the frame it lands.
                const double Freedom=Released || FirstLanded?1.:AtLoad && !Foot.Planted?.40:
                    Foot.Duration>0?Ease(.03f,1.4f,Clearance):0.;
                // A step can span the entire acceleration into a jog.
                // Let its plant and release constraints yield continuously.
                // Crouching hands the boots to the stalking step by degrees.
                const double JogFreedom=FMath::Max(double(Sneak),double(FMath::Max3(Ease(118.f,284.f,Speed),
                    Ease(.11f,.22f,FMath::Abs(StepY)),1.f-Ease(0.f,.12f,StepX))));
                Goal=FMath::Lerp(Orra::WalkHandoff(Goal,Prior,MotionDt,Freedom),Travelling,JogFreedom);
            }
            // Keep the standing leg's extension reserve continuous when
            // the walking phase fades. A landing reserve here crouches
            // both legs even when both toe boxes are flat on the stone.
            // Inherit the incoming bend plane and axial twist in IK.
            // Blending local quaternions after the contact solve would
            // straighten the knee again and drive the boot into the floor.
            const float LegReach=EntryKeep>0.f?EntryKeep:FMath::Max(WalkTransfer,SeatedLeg);
            const float HintWeight=EntryKeep>0.f?EntryKeep:SeatedLeg;
            const FVector KneePlane=EntryKeep>0.f?Foot.DepartThigh.RotateVector(Knee-Hip):RestLeg.Knee-RestLeg.Hip;
            const FQuat HintThigh=EntryKeep>0.f?Foot.DepartThigh:RestLeg.Thigh;
            const FQuat HintShin=EntryKeep>0.f?Foot.DepartThigh*Foot.DepartCalf:RestLeg.Shin;
            const bool FreeJump=FlightPhase>=0;
            const float HandoffTime=LongLeap && S.SpringLeft>0.f?S.SpringTime-S.SpringLeft:
                FreeJump?S.AirTime:1.f;
            if(Foot.HaveDeparture && HandoffTime<.08f && !JumpPlant)
            {
                // Unload from the achieved local leg, including its last
                // extension limit. Never integrate the lane speed twice.
                const FVector Before=HipTarget+Foot.DepartThigh.RotateVector(
                    Knee-Hip+Foot.DepartCalf.RotateVector(Ankle-Knee));
                const double Hold=(1.-Ease(0,.08f,HandoffTime))*FMath::Exp(-MotionDt*32.);
                Goal.X=FMath::Lerp(Goal.X,Before.X,Hold);
                Goal.Y=FMath::Lerp(Goal.Y,Before.Y,Hold);
            }
            // Carry the ankle direction into recovery. At full extension
            // the planted reach circle can shrink to a point for one frame.
            if(ActionBound)
            {
                // A toe can be close to the rising root throughout flight.
                // Release the fixed-height reach circle over the push and
                // recover it by contact, independently of the torso fade.
                const float Edge=.045f/FMath::Max(.01f,S.DodgeTime);
                Foot.EvadeRelease=Ease(BoundArc.Off,BoundArc.Off+Edge,EvadeT)*
                    (1.f-Ease(BoundArc.Down-Edge,BoundArc.Down,EvadeT));
            }
            else if(Evading)Foot.EvadeRelease=1.f-EvasionWeight;
            else Foot.EvadeRelease=FMath::Max(0.f,Foot.EvadeRelease-float(MotionDt)/.086f);
            const double FreeArc=Pinned?0.:Evading?FMath::Max(Foot.EvadeRelease,Ease(.04f,2.5f,Clearance)):
                FreeJump?1.:FMath::Max(Foot.EvadeRelease,Receiving*FMath::Max(
                1.f-Ease(0.f,.052f,VaultAge),Ease(.2f,4.f,Clearance)));
            const FQuat BootAim=Pose;
            const Orra::FFootPlant IK(Hip,Knee,Ankle,HipTarget,Goal,Pose,SharedMotion,LegReach,
                KneePlane,HintWeight,HintThigh,HintShin,FreeArc);
            // What each leg was asked to do, for tracing a snap to its cause.
            // Flags: swinging 1, released 2, pinned 4, at load 8, planted 16,
            // plain walk 32, airborne 64, jump plant 128, run push 256,
            // last step 512, first step 1024, catch-up step 2048.
            static const bool YardLegTrace=FParse::Param(FCommandLine::Get(),TEXT("YardLegTrace"));
            if(YardLegTrace && YardRecord && YardFrame>=0)
                UE_LOG(LogTemp,Display,TEXT("YARD_LEG %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),
                    YardFrame,Left?2:3,
                    int(Swinging)+2*int(Released)+4*int(Pinned)+8*int(AtLoad)+16*int(Foot.Planted)+32*int(PlainWalk)+
                    64*int(Airborne)+128*int(JumpPlant)+256*int(RunPush)+512*int(Foot.Halting)+1024*int(FirstU>=0.f)+
                    2048*int(Foot.Duration>0),
                    FootX,FootY,Clearance,BootYaw,Foot.Pitch,ToeOff,QuietFoot,SeatedLeg,LegReach,float(FreeArc),EntryKeep,
                    Rollover,RigidRoll,SwingWalk,Blend,float(Goal.X),float(Goal.Y),float(Goal.Z),
                    float(HipTarget.X),float(HipTarget.Y),float(HipTarget.Z));
            Joint=Hip;
            JointTarget=IK.Hip;
            Pose=IK.Upper;
            LocalBend=IK.Lower;
            LocalTip=IK.Boot;
            if(SharedMotion)
            {
                // Ankle limits must never translate the hip.
                const double Angle=FQuat::Identity.AngularDistance(LocalTip);
                constexpr double Limit=46.*PI/180.;
                if(Angle>Limit)
                {
                    LocalTip=FQuat::Slerp(FQuat::Identity,LocalTip,Limit/Angle);
                }
                const bool TakingHold=S.Traverse==EYardTraverse::Catch || (LowWall && PathT<.31f);
                const bool LettingGo=!Traversing && !N.Grounded && S.ReleaseTime>0;
                if(Foot.HaveDeparture && (TakingHold || LettingGo))
                {
                    // A catch begins in the exact pose that left the jump.
                    // A release carries the last bent leg into the fall,
                    // fading out before the landing solver needs the boot.
                    const float Keep=TakingHold?1.f:LetGoWeight;
                    Pose=FQuat::Slerp(Pose,Foot.DepartThigh,Keep);
                    LocalBend=FQuat::Slerp(LocalBend,Foot.DepartCalf,Keep);
                    LocalTip=FQuat::Slerp(LocalTip,Foot.DepartShoe,Keep);
                    JointTarget=HipTarget;
                }
                if(Traversing) YardBoot(Hip,HipTarget,Knee,Ankle,Pose,JointTarget,LocalBend,LocalTip);
                if(ActionRolling)
                {
                    // Gather one knee across the shoulder as the other
                    // opens out. Let the receiving boot reach the ground
                    // while the trailing shin is still folding under her.
                    const float FoldLeg=Ease(FirstFoot?.09f:.153f,FirstFoot?.26f:.319f,EvadeT)*
                        (1-Ease(FirstFoot?.528f:.593f,FirstFoot?.755f:.822f,EvadeT));
                    const float LegSwap=1-2*Ease(.34f,.60f,EvadeT);
                    const float FoldLead=(FirstFoot?1.f:-1.f)*LegSwap;
                    const float SweepKnee=9.f*SideTravel*LegSwap;
                    Pose=FQuat::Slerp(Pose,FRotator(105+11*FoldLead,-F*6+SweepKnee,3*F).Quaternion(),FoldLeg);
                    LocalBend=FQuat::Slerp(LocalBend,FRotator(-123-9*FoldLead,0,0).Quaternion(),FoldLeg);
                    LocalTip=FQuat::Slerp(LocalTip,FRotator(-18+6*FoldLead,0,0).Quaternion(),FoldLeg);
                }
                // Keep the free chain continuous at the straight-leg
                // singularity. Exact rung and wall targets own loaded poses.
                if(!Initialize && !TakingHold && !LettingGo && Foot.HaveDeparture &&
                   (!Traversing || TurningOnDeck) && Part.Flex && Part.Flex->Outsole.Num())
                {
                    auto FollowArc=[&](FQuat Previous,FQuat GoalQ,double PerSec){
                        const double AngleRad=Previous.AngularDistance(GoalQ);
                        const double Allowed=FMath::DegreesToRadians(PerSec)*MotionDt;
                        return AngleRad<=Allowed?GoalQ:FQuat::Slerp(Previous,GoalQ,Allowed/AngleRad);
                    };
                    auto AnklePos=[&](){
                        return Pose.RotateVector(Knee-Hip+LocalBend.RotateVector(Ankle-Knee));
                    };
                    const FVector TargetAnkle=AnklePos();

                    // A stationary footprint at sprint speed demands faster
                    // extension than the leg's unloaded recovery swing.
                    // Give the receiving ankle time to reach the plant before locking it.
                    // Any running push has to get its boot to the plant in
                    // time. A slow leg arrives late and is snapped onto the
                    // pin on the frame the plant begins.
                    const double GatherRate=RunPush?Ease(.02f,.091f,S.SpringTime-S.SpringLeft):0.;
                    const double DriveRate=(JumpPlant?1.:GatherRate)*Ease(195.f,540.f,Speed);
                    // Once the trailing heel has folded, its shorter lever
                    // can swing through faster. Release before the reach.
                    const double RearFold=LongLeap && F*S.RunningLead<0.f?
                        Ease(.32f,.415f,FlightPhase)*(1.f-Ease(.49f,.575f,FlightPhase)):0.;
                    const double HipRate=FMath::Lerp(465.+125.*RearFold,875.,DriveRate);
                    const double ShinRate=FMath::Lerp(FMath::Lerp(570.,414.,double(WalkTransfer)),875.,DriveRate);
                    LocalBend=FollowArc(Foot.DepartCalf,LocalBend,TurningOnDeck?470.:ActionRolling?625.:YardFree?ShinRate:660.);
                    const FVector Axis=AnklePos();
                    // Rotate the new shin toward the old target to retain
                    // the intended line, then match the loaded sole height.
                    Pose=FollowArc(Foot.DepartThigh,FQuat::FindBetweenVectors(Axis,TargetAnkle)*Pose,TurningOnDeck?385.:ActionRolling?585.:HipRate);
                    if(ActionBound || JumpPlant)
                    {
                        // Compensate for the parent rotations that actually
                        // survived the rate limits before slewing the ankle.
                        LocalTip=(Pose*LocalBend).Inverse()*BootAim;
                        const double Turn=FQuat::Identity.AngularDistance(LocalTip);
                        if(Turn>Limit)LocalTip=FQuat::Slerp(FQuat::Identity,LocalTip,Limit/Turn);
                    }
                    LocalTip=FollowArc(Foot.DepartShoe,LocalTip,435.);
                    // Limiting a fast backward step can put the heel below
                    // the floor, then above it one frame later. Re-solve
                    // the loaded chain using the actual limited boot angle
                    // before moving the entire body to meet the tread.
                    const float PlantLoad=Pinned?1.f:Evading?FMath::Min(1.f,1.7f*EvasionSupport):
                        FMath::Max3(Rollover,ToeDrive,ToeReceive)*(1-CatchStep)*(1-Ease(0,8,Clearance));
                    if(PlantLoad>0.f && !FreeJump)
                    {
                        const FQuat BootNow=Pose*LocalBend*LocalTip;
                        FVector Centre=HipTarget+AnklePos();
                        const double ContactLevel=.09+Clearance;
                        auto ContactError=[&](const FVector& At,const FQuat& Orientation)
                        {
                            const double Low=Part.Flex->SoleLow(Orientation);
                            FVector Delta=Pinned?PlantPoint+SoleLever(Orientation,Low)-At:FVector::ZeroVector;
                            Delta.Z=ContactLevel-At.Z-Low;
                            return Delta;
                        };
                        const FVector Error=ContactError(Centre,BootNow);
                        if(Error.SizeSquared()>FMath::Square(Pinned?.03:.15))
                        {
                            Centre+=PlantLoad*Error;
                            const Orra::FFootPlant Fit(Hip,Knee,Ankle,HipTarget,Centre,BootNow,true,LegReach,
                                KneePlane,HintWeight,HintThigh,HintShin,FreeArc);
                            const FQuat Thigh=FollowArc(Foot.DepartThigh,Fit.Upper,HipRate);
                            const FQuat Shin=FollowArc(Foot.DepartCalf,Fit.Lower,BoundPlant?660.:ShinRate);
                            FQuat Shoe=(Thigh*Shin).Inverse()*BootNow;
                            const double Turn=FQuat::Identity.AngularDistance(Shoe);
                            if(Turn>Limit)Shoe=FQuat::Slerp(FQuat::Identity,Shoe,Limit/Turn);
                            Shoe=FollowArc(Foot.DepartShoe,Shoe,435.);
                            const FVector At=HipTarget+Thigh.RotateVector(Knee-Hip+Shin.RotateVector(Ankle-Knee));
                            const FVector Residual=ContactError(At,Thigh*Shin*Shoe);
                            if(Residual.SizeSquared()<Error.SizeSquared())
                            {
                                Pose=Thigh;
                                LocalBend=Shin;
                                LocalTip=Shoe;
                            }
                        }
                    }
                }
                // Once unloaded, update the departure joint history on
                // every falling frame. Landing against the last wall brace
                // would pull the ankle backwards and lift the whole body.
                if(LetGoWeight<=0 && !TakingHold)
                {
                    Foot.HasAnkle=YardFree && N.Grounded;
                    Foot.AnkleWorld=N.Pos+Facing.RotateVector(HipTarget+
                        Pose.RotateVector(Knee-Hip+LocalBend.RotateVector(Ankle-Knee)));
                    FVector AchievedLever=Rocker;
                    if(Pinned && Part.Flex && !Part.Flex->Outsole.IsEmpty())
                    {
                        const FQuat AchievedBoot=Pose*LocalBend*LocalTip;
                        AchievedLever=SoleLever(AchievedBoot,Part.Flex->SoleLow(AchievedBoot));
                    }
                    const FVector Footprint=Foot.AnkleWorld-Facing.RotateVector(AchievedLever);
                    const bool FirstPrint=Foot.FirstPlant && AtLoad && !Foot.Planted;
                    if(AtLoad && !Foot.Planted)Foot.SoleOrigin=Footprint;
                    if(AtLoad || Released)Foot.FirstPlant=false;
                    // The first step can land short of its mark at the end of
                    // the leg's reach. The anchor follows the print it made.
                    if(Pinned || FirstPrint)
                    {
                        // Carry the achieved world pin into push-off, including
                        // a shortened step against a wall or a reach limit.
                        Foot.Anchor.X=Foot.SoleOrigin.X;
                        Foot.Anchor.Y=Foot.SoleOrigin.Y;
                    }
                    if(!Released)Foot.PlantError=AtLoad?Foot.SoleOrigin-Want:FVector::ZeroVector;
                    Foot.Planted=AtLoad;
                    if(YardRecord && YardJoints && YardFrame>=0 && AtLoad)
                        UE_LOG(LogTemp,Display,TEXT("YARD_PLANT %d %d %.4f %.4f"),YardFrame,Left?2:3,
                            Footprint.X-Foot.SoleOrigin.X,Footprint.Y-Foot.SoleOrigin.Y);
                    Foot.HaveDeparture=true;
                    Foot.DepartThigh=Pose;
                    Foot.DepartCalf=LocalBend;
                    Foot.DepartShoe=LocalTip;

                }
                else Foot.Planted=false;
            }
        }
    }

    // Recover the bodice pivot through the same rigid support turn and
    // translation. The limb's independent reach cancels from this offset.
    const FVector ToColumn=Waist+Shift+Arc-JointTarget;
    if(DashLanding)
    {
        #include "OrraDashRoll.inl"
    }
    if(!GloveArm)FinishActionPose(Pose,JointTarget,Joint);
    if(SharedMotion && (IsArm || IsLeg) && Part.Flex && !GloveArm)
        Orra::DistributeTwist(IsArm,Part.Flex->Joint-Joint,Part.Flex->Tip-Part.Flex->Joint,
            LocalBend,LocalTip,1.-YokeAlpha);
    if(SharedMotion && (IsArm || IsLeg))
        ColumnPivot=N.Pos+Facing.RotateVector(JointTarget+SupportTurn.RotateVector(ToColumn));
    if(HaveNeck)
        for(int I=0;I<8;++I)
            YardBack[18+I]=N.Pos+Facing.RotateVector(JointTarget+Pose.RotateVector(CervicalPoint[I]));
    if(SharedMotion && IsArm)
        M.VisibleArm[Left?0:1]={(Chest.Inverse()*Pose).GetNormalized(),LocalBend,LocalTip};
    if(Part.Flex && Part.Flex->NightSkirt)
        Part.Flex->NightSkirt->Sample(GloveFrame>0.?GloveFrame:double(R.Mind.Frame),R.Mind.BlendTrack,TurnFrame>0.?0.:YokeAlpha,Pose,JointTarget,Joint);
    if(IsLeg && !N.Swimming && Part.Flex && Part.Flex->FootRig)
    {
        auto& SoleRig=*Part.Flex->FootRig;
        const FVector AnkleAt=N.Pos+Facing.RotateVector(JointTarget+Pose.RotateVector(
            Part.Flex->Joint-Joint+LocalBend.RotateVector(Part.Flex->Tip-Part.Flex->Joint)));
        const FQuat FootAxis=Facing*Pose*LocalBend*LocalTip;
        SoleRig.Observe(Part.Flex->Tread(),FootAxis.UnrotateVector(Facing.RotateVector(SoleRig.Grade)),
            N.Grounded?AnkleAt.Z-S.Ground(AnkleAt,20):1000.);
        if(YardRecord && YardJoints && YardFrame>=0)
        {
            const auto& Toes=SoleRig.Toe;
            double ToeMotion=0.;
            for(int I=0;I<Part.Flex->LoadedTread.Num();++I)
                if(Part.Flex->Outsole[I].X>14.)
                    ToeMotion=FMath::Max(ToeMotion,(Part.Flex->LoadedTread[I]-Part.Flex->Outsole[I]).Size());
            UE_LOG(LogTemp,Display,TEXT("YARD_FOOT %d %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f"),
                YardFrame,Left?2:3,SoleRig.HeelContact,Toes[0].Contact,Toes[1].Contact,Toes[2].Contact,Toes[3].Contact,
                Toes[4].Contact,SoleRig.Calf,SoleRig.Shin,SoleRig.Intrinsic,SoleRig.Fascia,SoleRig.ArchHeight,SoleRig.Tilt,
                Toes[0].Angle,Toes[1].Angle,Toes[2].Angle,Toes[3].Angle,Toes[4].Angle,Toes[0].Flex,Toes[4].Flex,ToeMotion);
        }
    }
    if(IsArm)
    {
        BodyPins[Left?2:3]=N.Pos+Facing.RotateVector(JointTarget);
        BodyAxes[Left?2:3]=Facing*Pose;
    }
    if(Part.Flex && Part.Flex->Corset)
    {
        for(int Bone : {1,4})
        {
            FVector Point=Bone==1?FVector(-2.32545,.83349,134.38424):FVector(-.39483,2.51842,117.61814);
            FQuat Local=FQuat::Identity;
            if(SharedMotion)R.Column.Skin(Point.Z,Point,Local);
            BodyPins[Bone]=N.Pos+Facing.RotateVector(JointTarget+Pose.RotateVector(Point-Joint));
            BodyAxes[Bone]=Facing*Pose*Local;
        }
    }
    if((YardJoints || YardRecord) && Part.Flex)
    {
        auto WorldPoint=[&](const FVector& P){
            return N.Pos+Facing.RotateVector(JointTarget+Pose.RotateVector(P-Joint));
        };
        if(IsArm || IsLeg)
        {
            auto& Points=YardChain[(IsLeg?2:0)+(Left?0:1)];
            Points[0]=WorldPoint(Joint);
            Points[1]=WorldPoint(Part.Flex->Joint);
            Points[2]=WorldPoint(Part.Flex->Joint+LocalBend.RotateVector(Part.Flex->Tip-Part.Flex->Joint));
            if(IsLeg)
            {
                const FVector UpperDir=(Points[1]-Points[0]).GetSafeNormal();
                const FVector LowerDir=(Points[2]-Points[1]).GetSafeNormal();
                YardFlexion[Left?0:1]=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(UpperDir|LowerDir,-1.,1.)));
            }
        }
        if(Part.Flex->Corset)
        {
            if(YardRecord && YardFrame>=0)
            {
                const FQuat Applied=Facing*Pose;
                const FVector RibsOffset=Applied.RotateVector(R.Column.RibFit);
                const FVector NeckOffset=Applied.RotateVector(R.Column.CollarFit);
                UE_LOG(LogTemp,Display,TEXT("YARD_AXIS_FIT %d %.7f %.7f %.7f %.7f %.7f %.7f"),
                    YardFrame,RibsOffset.X,RibsOffset.Y,RibsOffset.Z,NeckOffset.X,NeckOffset.Y,NeckOffset.Z);
            }
            for(int Index=0;Index<=17;Index++)
            {
                FVector P=Orra::FYardSpine::RestAt(Index)+FVector(0,0,Orra::FYardSpine::Base);
                FQuat QSkin;
                R.Column.Skin(P.Z,P,QSkin);
                YardBack[Index]=WorldPoint(P);
            }
        }
    }
    if(YardRecord && YardFrame>=0 && (IsArm||IsLeg) && Part.Flex)
    {
        auto Angle=[](FVector A,FVector B)
        {
            return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A.GetSafeNormal()|B.GetSafeNormal(),-1.,1.)));
        };
        const FVector Prox=Part.Flex->Joint-Joint,Dist=Part.Flex->Tip-Part.Flex->Joint;
        const int Limb=(IsLeg?2:0)+(Left?0:1);
        const FQuat Angles[]={IsArm?Chest.Inverse()*Pose:Pose,LocalBend,LocalTip};
        double TravelDeg[3];
        for(int k=0;k<3;++k)
        {
            auto& Prev=R.ReviewAngle[Limb][k];
            TravelDeg[k]=CutPose?0:FMath::RadiansToDegrees(Prev.AngularDistance(Angles[k]));
            Prev=Angles[k];
        }
        const double BendAngle=Angle(Prox,LocalBend.RotateVector(Dist));
        const double EndAngle=IsArm?Angle(Dist,LocalTip.RotateVector(FVector(3.4,0,-10))):
            FMath::RadiansToDegrees(LocalTip.AngularDistance(FQuat::Identity));
        const FVector EndPosition=JointTarget+Pose.RotateVector(Prox+LocalBend.RotateVector(Dist));
        const FVector Mark=N.Pos+Facing.RotateVector(EndPosition);
        if(IsLeg && YardJoints && !Part.Flex->Outsole.IsEmpty())
        {
            // Both sole regions and the socket share YARD_HIPS floor lift.
            // Keep the candidate for each boot through double support.
            const FQuat Boot=Facing*Pose*LocalBend*LocalTip;
            const FVector Up=Boot.UnrotateVector(FVector::UpVector);
            double Heel=1.e6,Fore=1.e6;
            for(const FVector& V:Part.Flex->Tread())
            {
                double& MinZ=V.X<4.?Heel:Fore;
                MinZ=FMath::Min(MinZ,V|Up);
            }
            const FVector Socket=Facing.RotateVector(JointTarget);
            UE_LOG(LogTemp,Display,TEXT("YARD_TREAD %d %d %.4f %.4f %.4f %.4f %.4f"),
                YardFrame,Limb,Mark.Z-N.Pos.Z+Heel,Mark.Z-N.Pos.Z+Fore,Socket.X,Socket.Y,Socket.Z);
        }
        if(IsLeg && !Part.Flex->Outsole.IsEmpty())
        {
            // Boot pitch against the floor, ankle pitch against the shin
            // (positive is dorsiflexed) and the lowest heel, ball and toe
            // points above the root's floor, with the first toe's bend.
            // The checks read the roll through the foot from this.
            const FQuat BootWorld=Facing*Pose*LocalBend*LocalTip;
            const FVector BootUp=BootWorld.UnrotateVector(FVector::UpVector);
            const FVector BootAhead=BootWorld.RotateVector(FVector::ForwardVector);
            double HeelLow=1.e6,BallLow=1.e6,ToeLow=1.e6;
            for(const FVector& V:Part.Flex->Tread())
            {
                double& LowZ=V.X<4.?HeelLow:V.X<15.?BallLow:ToeLow;
                LowZ=FMath::Min(LowZ,V|BootUp);
            }
            UE_LOG(LogTemp,Display,TEXT("YARD_TOES %d %d %.3f %.3f %.3f %.3f %.3f %.3f"),YardFrame,Limb,
                FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(BootAhead.Z,-1.,1.))),double(LocalTip.Rotator().Pitch),
                Mark.Z-N.Pos.Z+HeelLow,Mark.Z-N.Pos.Z+BallLow,Mark.Z-N.Pos.Z+ToeLow,
                Part.Flex->FootRig?Part.Flex->FootRig->Toe[0].Angle:0.);
        }
        if(WallPull && IsLeg && PressT<.25f)
        {
            const FQuat Boot=Facing*Pose*LocalBend*LocalTip;
            FVector Front=Mark;
            for(const FVector& V:Part.Flex->Tread())
            {
                const FVector At=Mark+Boot.RotateVector(V);
                if(((At-Front)|S.Inward)>0)Front=At;
            }
            UE_LOG(LogTemp,Display,TEXT("YARD_BRACE %d %d %.3f %.3f %.3f"),YardFrame,Limb,
                SearchTime,Front.Z,(S.Grip-Front)|S.Inward);
        }
        UE_LOG(LogTemp,Display,TEXT("YARD_JOINT %d %d %d %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f"),
            YardFrame,int(S.Traverse),Limb,BendAngle,EndAngle,TravelDeg[0],TravelDeg[1],TravelDeg[2],
            Mark.X,Mark.Y,Mark.Z,Shift.Z,Torso.Pitch,float(N.Vel.Size2D()));
    }
    // Undo any common bob and lean before attaching the new local pose.
    // Thus a whole-character pitch cannot swing planted boots off the floor.
    const FQuat ToRig = Whole.Inverse() * Facing;
    Rot = (ToRig * Pose).Rotator();
    Offset = Whole.UnrotateVector(N.Pos - Pos) + ToRig.RotateVector(JointTarget)
        - Part.Pivot - Rot.Quaternion().RotateVector(Joint - Part.Pivot);
}
