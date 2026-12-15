// The action layer owns only the rehearsal yard. Belt, boot, hand and
// neck attachments still pass through the shared deformation and IK solve.
const bool InAction=(S.Yard && S.Strike>0) || Evading;
// The long jump enters through heel contact. Its support clock outlasts
// Impact and remains independent of the on-demand dodge and gait clocks.
const bool DashLanding=S.DashRollTime>=0.f;
const float RollAge=S.DashRollTime;
const float RollCurl=DashLanding?Ease(.0f,.129f,RollAge)*(1.f-Ease(.457f,.663f,RollAge)):0.f;
const float RollFlight=DashLanding?Ease(.078f,.115f,RollAge)*(1.f-Ease(.477f,.531f,RollAge)):0.f;
const bool ActionRolling=Evading && S.DodgeStyle==FOrraSim::EDodge::Roll;
const bool ActionBurst=Evading && S.DodgeStyle==FOrraSim::EDodge::Burst;
const bool ActionGlide=Evading && !ActionRolling;
const bool ActionBound=ActionGlide && S.DodgeStyle==FOrraSim::EDodge::Step;
const bool MeasuredStep=InAction && (N.Grounded || ActionBound);
const float DressLoad=SharedMotion?float(S.Fabric.Load()):0.f;
const float ActionPelvis=SharedMotion?FMath::Max3(Slip,.75f*Cut,.58f*Brace):0.f;
const bool LastLight=!S.StrikeHeavy && !S.Plunge && S.Combo==2;
const float ActionSweep=Ease(AtHit-(S.StrikeHeavy?.235f:.205f),AtHit-.032f,StrikeT);
const float ActionPass=Ease(AtHit-.032f,AtHit+.174f,StrikeT)*(1-.75f*Arrest);
const float ActionWeight=Ease(0,AtHit-.155f,StrikeT)*(1-Ease(AtHit+.206f,1,StrikeT))*Carry;
const float Poise=Ease(0,.14f,StrikeT)*(1-Ease(.76f,1,StrikeT))*Carry;
const float Deflect=S.Yard && S.ImpactType==3?
    BeatAt(.25f-S.ImpactLeft,0,.057f,.232f)*S.ImpactForce:0.f;
const float GuardLoad=S.Yard && S.ImpactType==2?
    BeatAt(.25f-S.ImpactLeft,0,.076f,.25f)*S.ImpactForce:0.f;
// One body response to guard, block and deflect. OrraYardPose.inl assigns
// Shift and Torso on the ground afterwards and applies this again there.
const FVector GuardShift(-3.8*GuardLoad-1.8*Deflect,1.8*GuardLoad-.84*Bat,
    -4.9*GuardLoad-2.3*Deflect-(1.2+DressLoad)*Brace);
const FRotator GuardTorso(0.,5.2*Deflect-5.4*GuardLoad+2.8*Brace,
    3.2*Deflect-3.6*GuardLoad-2.6*Bat-2.2*Brace);

#include "OrraEvasionKeys.inl"
if(SharedMotion)
{
    // Shift the shoulder line first. The stance takes the reaction, while
    // a turned guard rolls through a smaller, quicker recovery.
    Shift+=GuardShift;
    Torso+=GuardTorso;
    if(S.Strike>0)
    {
        const float Accept=BeatAt(StrikeT,AtHit-.133f,AtHit+.061f,AtHit+.366f);
        const float SettleBack=BeatAt(StrikeT,AtHit+.17f,AtHit+.317f,1);
        Shift.Z-=(2.+1.8*DressLoad)*Poise+(S.StrikeHeavy?5.3:3.5)*Accept+1.9*SettleBack;
        Shift.Y+=Hand*(3.1*Accept-1.6*SettleBack);
        Torso.Yaw+=-Twist*.30f+Hand*(2.8*Coil+4.1*SettleBack);
        Torso.Pitch+=(LastLight?5*ActionPass-6*(1-ActionSweep):2.8*ActionPass)*ActionWeight;
        Torso.Roll+=Hand*(-3.8*Coil+3.6*Accept+1.8*SettleBack);
    }
    if(Evading)
    {
        const float Depth=ActionBound?Evasion.Height:Evasion.Height*(1.f+.12f*DressLoad);
        const double EntryHeight=Shift.Z;
        // Bias changes sign after the relay on a lateral dash. In the
        // backward step the pelvis retreats under a lifted sternum.
        const float AcrossHip=WorkingSide*Evasion.Transfer*(1.f-.45f*LateralTravel);
        const float BankTravel=SideTravel*Evasion.Lean;
        const float PitchTravel=ActionRolling?-Evasion.Lean:
            -3.f-5.f*EvasionLoad-Evasion.Lean*(ForeTravel+.35f*BackTravel);
        // A roll turns the chest toward its leading shoulder and lets that
        // shoulder drop as she goes in. A roll to the side keeps its keys.
        const float TwistTravel=FMath::Lerp(WorkingSide*Evasion.Twist+SideTravel*Evasion.Focus*.5f,RollTwist,RollDiagonal);
        const float RollTravel=ActionRolling?FMath::Lerp(-.48f*WorkingSide*Evasion.Twist+5.f*SideTravel*Gather,
            -10.f*RollShoulder*BeatAt(EvadeT,.05f,.20f,.36f),RollDiagonal):
            ActionBound?.9f*BankTravel+SideTravel*BoundBend+.64f*AcrossHip:.78f*BankTravel+.64f*AcrossHip;
        Shift=FMath::Lerp(Shift,FVector(Evasion.Lead*ForeTravel-(ActionRolling?4.f*Gather:0.f),
            Evasion.Lead*SideTravel+AcrossHip,Depth),EvasionWeight);
        // The braking keys already carry the hips back to standing. A
        // second fade here straightens the supporting knee too rapidly.
        if((ActionBurst || ActionRolling) && EvadeT>.5f)Shift.Z=Depth;
        if(ActionBound)Shift.Z=Depth+EntryHeight*(1.-EvasionWeight);
        Torso=FMath::Lerp(Torso,FRotator(PitchTravel,TwistTravel,RollTravel),EvasionWeight);
    }
}
auto ApplyActionArm=[&](FRotator& UpperPose,FQuat& InnerPose,FQuat& OuterPose)
{
    if(!SharedMotion)return;
    // Held guard, on the drive that already closes the fingers. The buckler
    // crosses the chest on a hinged elbow and faces the partner. The sword
    // hand waits low with the point above her head. Block, deflect and the
    // parry accent below all move from this pose.
    if(S.Yard && !Traversing && Brace>0 && (Left || S.YardSwordHeld))
    {
        UpperPose=FMath::Lerp(UpperPose,Left?FRotator(-4,79,22):FRotator(17,-2,4),Brace);
        InnerPose=FQuat::Slerp(InnerPose,(Left?FRotator(63,17,8):FRotator(53,-15,-6)).Quaternion(),Brace);
        OuterPose=FQuat::Slerp(OuterPose,(Left?FRotator(0,0,0):FRotator(-10,2,0)).Quaternion(),Brace);
    }
    if(Left)
    {
        UpperPose.Pitch+=6*Deflect-5*GuardLoad-3.5*Bat;
        UpperPose.Yaw+=9*Deflect-2.2*Bat;
        InnerPose=InnerPose*FRotator(10*GuardLoad-10*Deflect,6*Deflect,0).Quaternion();
        OuterPose=OuterPose*FRotator(-4*Bat,3.2*Deflect,-5*GuardLoad).Quaternion();
    }
    else
    {
        UpperPose.Roll-=3.6*Bat+4.3*Deflect;
        UpperPose.Pitch+=3.8*GuardLoad;
    }
    auto ToPosture=[&](const FRotator& A0,const FRotator& A1,const FRotator& A2,float Factor)
    {
        UpperPose=FMath::Lerp(UpperPose,A0,Factor);
        InnerPose=FQuat::Slerp(InnerPose,A1.Quaternion(),Factor);
        OuterPose=FQuat::Slerp(OuterPose,A2.Quaternion(),Factor);
    };
    // The contact accent follows the same clock as the defence test.
    // Keep the right hand present through hit stop, then release in an arc.
    const float Offer=Ease(0,.076f,FOrraSim::YardGuardActive+FOrraSim::YardGuardLift-S.Parry)*Ease(0,.058f,S.Parry);
    const float Return=S.ImpactType==3?Ease(0,.222f,S.ImpactLeft):0.f;
    const float Accent=FMath::Max(Offer,Return);
    if(!Left && Accent>0)
        ToPosture({63+8*Deflect,-16+25*Deflect,-12+4*Deflect},
            {23-9*Deflect,-9,8},{-18,15-10*Deflect,12},Accent);
    if(!InAction)return;
    if(S.Strike>0)
    {
        if(Left)
        {
            ToPosture({29-26*ActionSweep+10*ActionPass,9+11*ActionSweep,8+10*ActionSweep},
                {28+9*ActionSweep,14,-6},{-14,4,7},.88f*ActionWeight);
        }
        else
        {
            // A narrow first diagonal, the crossing return, a rising third
            // phrase and a longer descending accent. Keep the heavy silhouette
            // near the shoulder; its emphasis comes from the torso and feet.
            const FRotator Before=LastLight?FRotator(21,28,-17):Heavy?FRotator(89,19,-15):
                Reverse?FRotator(56,-42,12):FRotator(49,34,-15);
            const FRotator At=LastLight?FRotator(60,8,-9):Heavy?FRotator(72,10,-5):
                Reverse?FRotator(70,-24,-3):FRotator(74,5,-3);
            const FRotator After=LastLight?FRotator(91,-23,10):Heavy?FRotator(38,-10,5):
                Reverse?FRotator(56,26,-17):FRotator(48,-31,9);
            FRotator ActionArm=FMath::Lerp(FMath::Lerp(Before,At,ActionSweep),After,ActionPass);
            const float RecoverCatch=Arrest*BeatAt(StrikeT,AtHit,AtHit+.065f,AtHit+.24f);
            ActionArm.Pitch+=7*RecoverCatch;
            ActionArm.Yaw+=9*Hand*RecoverCatch;
            const float Extension=Ease(AtHit-.165f,AtHit,StrikeT);
            const float ActionElbow=(Heavy?25.f:17.f)*(1-Extension)-26*Extension+
                21*ActionPass+9*RecoverCatch;
            ToPosture(ActionArm,{ActionElbow,-.2*ActionElbow,Hand*7*ActionPass},
                {-10+14*Extension-11*ActionPass,Hand*(13-17*Extension),Hand*9*(1-ActionPass)},ActionWeight);
            const float Finish=BeatAt(StrikeT,AtHit+.134f,AtHit+.273f,1);
            ToPosture({27,5,-7},{14,-4,4},{-11,6,-3},.55f*Finish);
        }
    }
    if(Evading)
    {
        const float SignedReach=F*WorkingSide*Evasion.Arm;
        const float Span=ActionRolling?7.f+3.f*EvasionLoad:
            8.f+LateralTravel*(ActionBurst?21.f:15.f)*(1.f-.52f*EvasionLoad);
        const float Wave=ActionRolling?SignedReach:
            SignedReach*(1.f-1.56f*BackTravel)*(1.f-.14f*DressLoad);
        const float Open=ActionRolling?12.f+.68f*Evasion.Lean:8.f+5.f*EvasionLoad;
        // The short step throws the arms as well as the hips. They swing
        // away from the travel while the leg loads, are cast toward it
        // through the push, open into a rounded second in the air and press
        // down as the far boot takes the weight. An arm closes toward the
        // body by a third of what it opens, and the sword arm does less.
        const float HandCarry=(Left?S.YardShieldHeld:S.YardSwordHeld)?.72f:1.f;
        const float ArmWind=ActionBound?Orra::Phrase(EvadeT,{{0,0},{.5f*Orra::FShortBound::Load,.55f},
            {Orra::FShortBound::Load,1},{Orra::FShortBound::Low,.6f},{Orra::FShortBound::Release,0}}):0.f;
        const float ArmCast=ActionBound?Orra::Phrase(EvadeT,{{Orra::FShortBound::Load,0},{Orra::FShortBound::Release,1},
            {.5f*(Orra::FShortBound::Release+Orra::FShortBound::Catch),.75f},{Orra::FShortBound::Catch,.35f},
            {Orra::FShortBound::Absorb,0}}):0.f;
        const float ArmFloat=ActionBound?Orra::Phrase(EvadeT,{{Orra::FShortBound::Low,0},{Orra::FShortBound::Release,.45f},
            {.5f*(Orra::FShortBound::Release+Orra::FShortBound::Catch),1},{Orra::FShortBound::Catch,.7f},
            {Orra::FShortBound::Absorb,.25f},{Orra::FShortBound::Gather,0}}):0.f;
        const float ArmPress=ActionBound?Orra::Phrase(EvadeT,{{Orra::FShortBound::Catch,0},{Orra::FShortBound::Absorb,1},
            {Orra::FShortBound::Gather,.4f},{1,0}}):0.f;
        const float ArmAcross=SideTravel*(14.f*ArmWind-20.f*ArmCast);
        const float ArmAside=HandCarry*((F*ArmAcross>0.f?1.f:.35f)*ArmAcross+F*(22.f*ArmFloat+6.f*ArmPress));
        const float ArmAhead=HandCarry*(12.f*ArmFloat-9.f*ArmWind*(1.f-BackTravel)+14.f*BackTravel*ArmCast-6.f*ArmPress);
        // In a roll the arm away from the leading shoulder opens for
        // balance as she goes in and again as she comes up. Both arms throw
        // forward to bring her over her feet.
        const bool RollFarArm=Left!=(RollShoulder>0.f);
        const float RollBalance=RollFarArm?RollDiagonal*(BeatAt(EvadeT,.02f,.15f,.31f)+.8f*BeatAt(EvadeT,.66f,.80f,.97f)):0.f;
        const float RollThrow=RollDiagonal*BeatAt(EvadeT,.56f,.69f,.86f);
        ToPosture({Open-Wave*(1.f-.5f*LateralTravel*ArmFloat)+ArmAhead+22*RollThrow-14*RollBalance,
                4*F+.21*Wave-9*F*RollBalance,F*(Span+38*RollBalance)-.35*SideTravel*Evasion.Lean+ArmAside},
            {Evasion.Elbow+.22*Wave-12.f*ArmFloat-30*RollThrow-24*RollBalance,6*F-.17*Wave,-4*F},
            {-6-.12*Wave-5*EvasionLoad,4*F+.23*Wave,F*(3+EvasionLoad)},EvasionWeight);
    }
};
auto ApplyActionHead=[&](FQuat& LookPose)
{
    if(!SharedMotion)return;
    // The sightline precedes a weight transfer and opposes the shoulders.
    LookPose=LookPose*FRotator(-2.6*GuardLoad-1.3*Lunge,
        -3.8*Brace-4.2*Bat+Hand*(3.7*Reach+5.6*Through),
        2.1*Deflect-1.7*Brace+Hand*(1.8*Through-1.9*Coil)).Quaternion();
    if(Evading)
    {
        // Face relative to the body frame. Keep the gaze forward on
        // retreat, check the new lane, tuck the chin during a roll.
        // In a roll the head turns and tips toward the far shoulder, so the
        // neck is never on the line the back follows.
        const float GazeYaw=SideTravel*Evasion.Focus-.28f*WorkingSide*Evasion.Twist*(1.f-RollDiagonal)+34.f*RollTuck;
        const float GazePitch=ActionRolling?-Evasion.Lean-.74f*Evasion.Focus:
            -2.f-3.f*EvasionLoad+.12f*Evasion.Lean*ForeTravel;
        const float GazeRoll=ActionRolling?-.58f*RollSide*Evasion.Twist*(1.f-RollDiagonal)+18.f*RollTuck:
            .21f*SideTravel*Evasion.Lean-.18f*WorkingSide*Evasion.Transfer;
        LookPose=FQuat::Slerp(LookPose,FRotator(GazePitch,GazeYaw,GazeRoll).Quaternion(),EvasionWeight);
    }
};
// The soles receive the actual travelled distance. Advance toward a world
// target only during this foot's swing. Hold the previous world contact
// throughout support, even if movement is blocked by a rehearsal wall.
float StepPitch=0;
float EvasionClearance=0;
float EvasionSupport=0, EvasionBall=0, EvasionEdge=0;
auto ApplyActionFoot=[&](float& Along,float& Across,float& Height,float& ToeHeading)
{
    if(!MeasuredStep)return;
    const auto& Prior=R.Feet[Left?0:1];
    const float Stage=Evading?EvadeT:StrikeT;
    const float Seconds=Evading?S.DodgeTime:S.StrikeTime;
    const float LastStage=Stage-MotionDt/FMath::Max(.01f,Seconds);
    float LiftAt, SetAt, RiseBy, Ahead, YawOut;
    FVector Destination;
    if(Evading)
    {
        const auto Arc=EvasionLane.Transfer(ActionRolling,ActionBurst,FirstFoot,Stage);
        LiftAt=Arc.Off;
        SetAt=Arc.Down;
        RiseBy=Arc.Lift*(1.f-(ActionBound?.1f:.19f)*BackTravel);
        const double Remaining=S.DodgeRange*(Arc.Fraction-S.DodgeFraction(Stage));
        const float Lane=ActionBound?9.8f+LateralTravel*(FirstFoot?2.3f:.8f):
            10.f+LateralTravel*(FirstFoot?4.f:1.f);
        // A roll comes up over the far hip. The boot under the leading
        // shoulder lands ahead and the other behind it, a stride already
        // half taken, where a square squat has to start again from rest.
        Ahead=ActionBound?F*(1.7f+1.5f*BackTravel):F*(3.2f+4.f*BackTravel)+
            (ActionRolling?2.f+17.f*F*RollShoulder*RollDiagonal:0.f);
        Destination=N.Pos+S.SlipDir*Remaining+ActionForward*Ahead-ActionRight*(Lane*F);
        YawOut=-F*(FirstFoot?10.f:7.f)+SideTravel*(FirstFoot?8.f:4.f);
        if(ActionBound)
            YawOut=FRotator::NormalizeAxis(float(ActionForward.Rotation().Yaw)-ActorYaw+
                SideTravel*(FirstFoot?8.f:3.f)-F*(FirstFoot?7.f:5.f));
    }
    else
    {
        const bool Taking=Left==Reverse;
        const float Distance=(S.StrikeHeavy?58.f:LastLight?36.f:22.f)*S.AttackTravel;
        const float Remainder=1-Ease(S.StrikeHeavy?.18f:.04f,AtHit,StrikeT);
        LiftAt=Taking?(S.StrikeHeavy?.135f:.01f):AtHit-(S.StrikeHeavy?.19f:LastLight?.116f:.053f);
        SetAt=Taking?AtHit-.012f:AtHit+(S.StrikeHeavy?.22f:.267f);
        RiseBy=Taking?3.9f:4.8f;
        Ahead=Taking?14.f:-12.f;
        Destination=N.Pos+S.TargetDir*(Distance*Remainder)+Facing.RotateVector(FVector(Ahead,-F*12.5f,0));
        YawOut=-F*(Taking?6.f:16.f);
    }

    auto SweepAt=[&](float T)
    {
        if(!ActionBound)return Ease(LiftAt,SetAt,T);
        return Orra::FShortBound::Sweep(FMath::Clamp((T-LiftAt)/(SetAt-LiftAt),0.f,1.f),FirstFoot);
    };
    const float U=SweepAt(Stage), Previous=SweepAt(LastStage);
    const float ArcPhase=FMath::Clamp((Stage-LiftAt)/(SetAt-LiftAt),0.f,1.f);
    const float Share=Previous>=1.f?0.f:FMath::Clamp((U-Previous)/(1-Previous),0.f,1.f);
    const float PointToe=BeatAt(ArcPhase,0,.62f,1);
    const float Opening=BeatAt(Stage,LiftAt-.102f,LiftAt+.025f,LiftAt+.17f);
    const float Landing=BeatAt(Stage,SetAt-.109f,SetAt-.023f,SetAt+.102f);
    if(Evading)
    {
        // Move the pressure forward before release, then recover the
        // ankle before touchdown. A retreat presents the forefoot first.
        const float Relay=ActionBurst && LiftAt>.4f?Ease(LiftAt,LiftAt+.057f,Stage):1.f;
        const float PressOff=ActionBound?BeatAt(Stage,FMath::Max(0.f,LiftAt-.133f),LiftAt,LiftAt+.151f):
            Relay*BeatAt(Stage,LiftAt-.105f,LiftAt+.017f,LiftAt+.158f);
        const float ReceiveToe=ActionBound?BeatAt(Stage,SetAt-.147f,SetAt-.019f,SetAt+.105f):
            BeatAt(Stage,SetAt-.129f,SetAt-.029f,SetAt+.093f);
        const float FlightArc=ArcPhase*(1-ArcPhase)*4;
        if(ActionBound)
        {
            // Unwind through the ball of the driving foot. The leading
            // boot reaches while the rear knee folds under the pelvis.
            const float Fold=BeatAt(ArcPhase,.13f,FirstFoot?.39f:.45f,.79f);
            const float Receive=FirstFoot?7.f+4.f*LateralTravel+7.f*BackTravel:6.f;
            StepPitch=-(FirstFoot?7.f:18.f)*PressOff-(FirstFoot?6.f:10.f)*Fold-Receive*ReceiveToe;
            Height=RiseBy*FlightArc*FlightArc*(1.f-.18f*DressLoad);
        }
        else
        {
            const float FoldToe=BeatAt(ArcPhase,.04f,FirstFoot?.29f:.39f,.71f);
            const float SetAngle=(ActionBurst?6.f:2.f)*FMath::Max(0.f,ForeTravel)
                -9.f*LateralTravel-14.f*BackTravel;
            StepPitch=-(FirstFoot?9.f:20.f)*PressOff-(ActionBurst?14.f:8.f)*FoldToe+SetAngle*ReceiveToe;
            Height=RiseBy*FlightArc*FlightArc*(1.f-.22f*DressLoad)*(1.f+.5f*(.5f-ArcPhase));
        }
        // An action can interrupt a gathering step with the heel still
        // raised. Land the achieved heel over the available preparation
        // time, independently of how far the next destination is.
        if(Prior.Ready && Prior.HaveDeparture && !CutPose && Part.Flex && !Part.Flex->Outsole.IsEmpty())
        {
            const float SettleBy=FMath::Min(.092f/FMath::Max(.01f,Seconds),FMath::Max(.065f,LiftAt));
            if(Stage<SettleBy)
            {
                const FQuat PriorBoot=Prior.DepartThigh*Prior.DepartCalf*Prior.DepartShoe;
                const double Gap=Prior.AnkleWorld.Z-N.Pos.Z+Part.Flex->SoleLow(PriorBoot)-.09;
                const float Remaining=(1.f-Ease(0,SettleBy,Stage))/
                    FMath::Max(1.e-5f,1.f-Ease(0,SettleBy,LastStage));
                Height=FMath::Max(Height,float(Gap)*Remaining);
            }
        }
        EvasionClearance=Height;
        // The outgoing heel unloads before the toe. The outside edge
        // then catches the body, with the ball taking more in retreat.
        const float DownBeat=BeatAt(Stage,SetAt-.028f,SetAt+.037f,SetAt+.19f);
        if(ActionBound)
        {
            const float WeightOnLead=Ease(.01f,Orra::FShortBound::Open,Stage);
            const float ShareLoad=Ease(Orra::FShortBound::Gather,.995f,Stage);
            const float Leaving=FirstFoot?.5f*(1-WeightOnLead):.5f+.47f*WeightOnLead;
            const float ReceivingLoad=FirstFoot?1.f-.5f*ShareLoad:.5f*ShareLoad;
            EvasionSupport=!N.Grounded?0.f:Stage<LiftAt?Leaving:Stage>=SetAt?ReceivingLoad:0.f;
            EvasionBall=FMath::Max(PressOff,ReceiveToe*(FirstFoot?.94f:.58f));
            EvasionEdge=SideTravel*(3.5f*PressOff-4.8f*ReceiveToe+1.8f*DownBeat);
        }
        else
        {
            EvasionSupport=(1.f-Ease(.08f,2.6f,Height))*(1.f-Gather)*
                (.47f+.39f*PressOff+.54f*DownBeat+.16f*EvasionLoad);
            EvasionBall=FMath::Max(PressOff,ReceiveToe*(.34f+.66f*FMath::Max(BackTravel,LateralTravel)));
            EvasionEdge=-F*(2.1f*ReceiveToe-.85f*PressOff)-1.1f*SideTravel*DownBeat;
        }
    }
    else
    {
        Height=RiseBy*(1-.23f*DressLoad)*FMath::Square(FMath::Sin(PI*ArcPhase));
        StepPitch=-14.f*Opening-8*PointToe-9*Landing;
    }
    const bool HasAnchor=Prior.Ready && !CutPose;
    FVector Begin=HasAnchor?Prior.Anchor:N.Pos+Facing.RotateVector({4.*F,-10.*F,0});
    if(Evading && HasAnchor && Prior.HasAnkle && Prior.HaveDeparture)
    {
        // Only the first sample hands off from ordinary locomotion.
        // Anchor is the old request and can be well ahead of the foot.
        const FQuat PriorBoot=Prior.DepartThigh*Prior.DepartCalf*Prior.DepartShoe;
        Begin=Prior.AnkleWorld-Facing.RotateVector(PriorBoot.RotateVector(FVector(-.8,0,10)));
    }
    const FVector Point=FMath::Lerp(Begin,Destination,Share);
    FVector Here=Facing.UnrotateVector(Point-N.Pos);
    Here.Z=0;
    const float StartYaw=HasAnchor?FRotator::NormalizeAxis(Prior.Heading-ActorYaw):ToeHeading;
    ToeHeading=StartYaw+Share*FMath::FindDeltaAngleDegrees(StartYaw,YawOut);
    // Bound the reach after a reversed input, a blocked landing or the
    // previous clip ending on the opposite foot. Keep a little knee bend.
    // The bound instead projects once at the final hip socket and loaded
    // boot rocker. Clamping the anchor here also moved a planted heel.
    if(!ActionBound)
    {
        const FVector Socket(Shift.X,Shift.Y-8.8*F,0);
        const double Vertical=FMath::Clamp(76.+Shift.Z-Height+.22*StepPitch,0.,75.);
        const double Radius=FMath::Sqrt(75.8*75.8-Vertical*Vertical);
        Here=Socket+(Here-Socket).GetClampedToMaxSize(FMath::Min(42.,Radius));
    }
    const FVector Toe=FRotator(0,ToeHeading,0).RotateVector({11.,0.,0.});
    const double DeckLevel=ActionBound && !N.Grounded?S.Ground(N.Pos,.25f):N.Pos.Z;
    auto SafeContact=[&](double Scale)
    {
        const FVector Base=N.Pos+Facing.RotateVector(Here*Scale);
        return FMath::Abs(S.Ground(Base,5)-DeckLevel)<8. &&
            !S.YardBlocked(Base+Facing.RotateVector(Toe)+FVector(0,0,Height+.2),8.f,17.f);
    };
    if(!SafeContact(1.))
    {
        double NearLimit=0,FarLimit=1;
        for(int Itr=0;Itr<5;++Itr)
        {
            const double Mid=.5*(NearLimit+FarLimit);
            if(SafeContact(Mid))NearLimit=Mid;else FarLimit=Mid;
        }
        Here*=NearLimit;
    }
    Along=float(Here.X);
    Across=float(Here.Y);
};
auto ActionPitch=[&](float NormalPitch)
{
    if(MeasuredStep)return StepPitch;
    return S.Yard?NormalPitch-6*Lunge*(Left!=Reverse):NormalPitch;
};
auto FinishActionPose=[&](FQuat& PartRotation,FVector& PartTarget,const FVector& BindPivot)
{
    if(ActionRolling && Gather>0)
    {
        // Rotate in the requested direction. Rolling on one shoulder
        // shifts contact towards the opposite hip in the second half.
        const float RollTime=FMath::Clamp((EvadeT-.168f)/.565f,0.f,1.f);
        const float TurnFraction=RollTime*RollTime*(3.f-2.f*RollTime);
        const FVector TravelAxis(-DodgeDir.Y,DodgeDir.X,0);
        // Lead with one shoulder. A lean about her own forward axis, taken up
        // as she goes over and held to the far hip, carries the contact from
        // the back of that shoulder across the spine instead of over the
        // crown. A roll thrown square to the side keeps its small rock.
        const double LeadLean=Ease(.05f,.30f,TurnFraction)*(1.f-Ease(.74f,.97f,TurnFraction));
        const FQuat ShoulderBank(FVector::ForwardVector,FMath::Lerp(
            double(RollSide)*.22*FMath::Sin(UE_TWO_PI*TurnFraction),-.60*RollShoulder*LeadLean,double(RollDiagonal)));
        const FQuat TurnOver=FQuat(TravelAxis.GetSafeNormal(1.e-6,FVector::RightVector),
            UE_TWO_PI*TurnFraction)*ShoulderBank;
        // Contact and lift are constraints on the whole character. Round
        // the join between adjacent pads during support changes.
        const FVector Centre(13+3*Gather,0,-1);
        auto Support=[&](const FVector& SurfaceNormal)
        {
            const FVector Local=TurnOver.UnrotateVector(SurfaceNormal);
            auto Join=[](double A,double B,double Width)
            {
                const double Overlap=FMath::Max(0.,Width-FMath::Abs(A-B));
                return FMath::Max(A,B)+Overlap*Overlap/(4.*Width);
            };
            auto Pad=[&](double PX,double HalfWidth,double PZ,double Radius,double PY=0.)
            {
                return Radius+HalfWidth*FMath::Abs(Local.Y)-
                    FVector::DotProduct(FVector(PX,PY,PZ)-Centre,Local);
            };
            // The head is turned and tipped toward the far shoulder, off the
            // line of the roll. Keep its pad where the head is.
            const double Crown=Pad(36.-4.*RollDiagonal,10,35.-2.*RollDiagonal,13,12.*RollShoulder*RollDiagonal);
            double Extent=Join(Crown,Pad(18,19,31,11),11.); // shoulders
            Extent=Join(Extent,Pad(36,27,5,12),11.); // forearms
            Extent=Join(Extent,Pad(-2,6,-10,14),11.); // hips
            Extent=Join(Extent,Pad(30,11,6,9),11.); // knees
            // At steep pitch the toe box projects well beyond the heel.
            // Leave room for both while support crosses to the shoulder.
            const double Tread=Join(Pad(14,12,-41,11),Pad(28,12,-43,11),3.);
            return Join(Extent,Tread,17.);
        };
        const FVector From=Waist+Shift+Centre;
        FVector To=From*(1.-Gather);
        // The boot folds under a descending pelvis before the torso
        // turns. Let the measured tread finish the fit in that interval.
        const double CrouchedHeight=From.Z+7.5*Gather*(1.-Ease(.25f,.38f,EvadeT));
        To.Z=FMath::Lerp(CrouchedHeight,Support(FVector::UpVector),double(RollSupport));
        // The curled silhouette can be wider than the standing capsule.
        // Ease the common pivot away from a side or a convex corner.
        for(const auto& Obstacle:S.Walls)
        {
            if(Obstacle.Bounds.Max.Z<=N.Pos.Z+1.)continue;
            const FVector Origin=N.Pos+Facing.RotateVector(To);
            const FVector Separation=Origin-Obstacle.Bounds.GetClosestPointTo(Origin);
            const double Room=Separation.Size2D();
            if(Room<.01 || Room>75.)continue;
            const FVector Away=Facing.UnrotateVector(Separation.GetSafeNormal2D());
            To+=Away*(Gather*FMath::Max(0.,Support(Away)+.8-Room));
        }
        PartTarget=To+TurnOver.RotateVector(PartTarget-From);
        // Muscle anchors on the chest and pelvis must rotate with the
        // distal attachments. A somersault alone cannot change a span.
        SupportTurn=TurnOver;
        PartRotation=TurnOver*PartRotation;
    }
    if(ActionRolling && IsArm && Left && RollShoulder>0.f && RollDiagonal>0.f && ForeTravel>.2f &&
       !S.YardShieldHeld && Part.Flex)
    {
        // The leading hand finds the deck before its shoulder does. It
        // reaches down the line of travel, holds one deck mark while the
        // body turns over it and lets go as the shoulder arrives. The mark
        // is half a metre ahead of where the root is as the hand comes
        // down. A roll going backward keeps both hands in.
        const float RollReach=Ease(.15f,.31f,EvadeT)*(1.f-Ease(.385f,.54f,EvadeT))*RollDiagonal;
        if(RollReach>0.f)
        {
            const float PlantGate=Ease(.285f,.335f,EvadeT);
            const FVector PlantWay=DodgeDir.GetSafeNormal2D(1.e-6,FVector::ForwardVector);
            const FVector PlantRight(-PlantWay.Y,PlantWay.X,0.);
            const double RollCovered=S.DodgeRange*S.DodgeFraction(EvadeT);
            const FVector PlantMark=PlantWay*(S.DodgeRange*S.DodgeFraction(.345f)+52.-RollCovered)+
                PlantRight*7.+FVector(0.,0.,4.7);
            const FVector RollReachOut=PartTarget+PlantWay*36.+PlantRight*9.+FVector(0.,0.,-34.);
            FVector WristMark=FMath::Lerp(RollReachOut,PlantMark,double(PlantGate));
            WristMark.Z=FMath::Max(WristMark.Z,4.7);
            const FVector ReachUpper=Part.Flex->Joint-BindPivot,ReachFore=Part.Flex->Tip-Part.Flex->Joint;
            const FVector ReachElbowAxis=(ReachUpper^ReachFore).GetSafeNormal();
            const double ReachUpperSpan=ReachUpper.Size(),ReachForeSpan=ReachFore.Size();
            const FVector ToMark=WristMark-PartTarget;
            const FVector MarkAxis=ToMark.GetSafeNormal(1.e-6,FVector::ForwardVector);
            const double MarkSpan=FMath::Clamp(ToMark.Size(),.405*(ReachUpperSpan+ReachForeSpan),
                ReachUpperSpan+ReachForeSpan-.42);
            const double MarkAlong=(ReachUpperSpan*ReachUpperSpan-ReachForeSpan*ReachForeSpan+MarkSpan*MarkSpan)/(2.*MarkSpan);
            // The elbow leads to her own side of the line and a little up.
            const FVector ElbowHint=PlantWay*.5-PlantRight+FVector(0.,0.,.35);
            const FVector ElbowOut=(ElbowHint-MarkAxis*(ElbowHint|MarkAxis)).GetSafeNormal(1.e-6,-PlantRight);
            const FVector ElbowAt=MarkAxis*MarkAlong+
                ElbowOut*FMath::Sqrt(FMath::Max(0.,ReachUpperSpan*ReachUpperSpan-MarkAlong*MarkAlong));
            const FQuat ReachTop=FRotationMatrix::MakeFromXZ(ElbowAt,ElbowOut^MarkAxis).ToQuat()*
                FRotationMatrix::MakeFromXZ(ReachUpper,ReachElbowAxis).ToQuat().Inverse();
            const double ReachBind=FMath::Acos(FMath::Clamp((ReachUpper|ReachFore)/(ReachUpperSpan*ReachForeSpan),-1.,1.));
            const FQuat ReachHinge(ReachElbowAxis,FMath::Acos(FMath::Clamp(
                (MarkSpan*MarkSpan-ReachUpperSpan*ReachUpperSpan-ReachForeSpan*ReachForeSpan)/
                (2.*ReachUpperSpan*ReachForeSpan),-1.,1.))-ReachBind);
            // Palm down with the fingers turned in across the line.
            const FVector PalmLine=OrraGlove::Bones[0][2][1].Head-Part.Flex->Tip;
            const FVector PalmAcross=OrraGlove::Bones[0][1][1].Head-OrraGlove::Bones[0][4][1].Head;
            const FQuat PlantFlat=FRotationMatrix::MakeFromXY(PlantWay*.55+PlantRight*.83+FVector(0.,0.,-.12),
                PlantRight*.55-PlantWay*.83).ToQuat()*FRotationMatrix::MakeFromXY(PalmLine,PalmAcross).ToQuat().Inverse();
            // The hand leaves the deck as its shoulder comes over it and
            // does not go back. Held any longer, the folded arm has nowhere
            // to go and flips to the far side of the mark.
            // Off for now. Whatever the release, the wrist stayed on the
            // deck for six frames and was 30 to 55 cm away on the next.
            constexpr float RollPlantShare=0.f;
            const float RollHold=RollPlantShare*RollReach*Ease(3.f,30.f,float(ToMark|PlantWay));
            PartRotation=FQuat::Slerp(PartRotation,ReachTop,RollHold);
            LocalBend=FQuat::Slerp(LocalBend,ReachHinge,RollHold);
            LocalTip=FQuat::Slerp(LocalTip,(ReachTop*ReachHinge).Inverse()*PlantFlat,RollHold*PlantGate);
        }
    }
    if(SharedMotion && IsLeg && Part.Flex)
    {
        if((N.Grounded || LeavingDeck) && !S.Attached() && !Part.Flex->Outsole.IsEmpty())
        {
            // Accumulate both supports before moving the entire figure.
            const FVector Shin=Part.Flex->Tip-Part.Flex->Joint;
            const FVector Shoe=PartTarget+PartRotation.RotateVector(
                Part.Flex->Joint-BindPivot+LocalBend.RotateVector(Shin));
            const double ContactZ=Shoe.Z+Part.Flex->SoleLow(PartRotation*LocalBend*LocalTip);
            // Both boots can clear the ground together during the
            // brush or relay. Respect the lower of the two arcs. In a
            // roll transfer support to the torso, then back to the tread.
            double Fit=.09-ContactZ;
            if(DashLanding && Fit<0.)Fit*=1.-RollFlight;
            if(ActionRolling && Fit<0)Fit*=1.-RollUnload;
            if(ActionBurst && Fit<0)Fit=FMath::Min(0.,Fit+EvasionClearance);
            YardFloorOffset=FMath::Max(YardFloorOffset,Fit);
        }
        // The skirt renders after both boots. Pass through the solved pose,
        // including wall contacts, rather than inferring knees from speed.
        for(auto& Layer:R.Parts)if(Layer.Key==TEXT("skirt") && Layer.Flex)
        {
            const FVector KneePoint=PartTarget+PartRotation.RotateVector(Part.Flex->Joint-BindPivot);
            const FVector BootPoint=KneePoint+PartRotation.RotateVector(
                LocalBend.RotateVector(Part.Flex->Tip-Part.Flex->Joint));
            Layer.Flex->Contact.Legs[Left?0:1]={N.Pos+Facing.RotateVector(KneePoint),
                N.Pos+Facing.RotateVector(BootPoint),true};
            break;
        }
    }
    if(Part.Flex && Part.Flex->Drapery)
    {
        const FVector MeshOrigin=N.Pos+Facing.RotateVector(PartTarget-PartRotation.RotateVector(BindPivot));
        Part.Flex->SetClothContact(S,MeshOrigin,Facing*PartRotation,FMath::Max(Gather,RollCurl),MotionDt,CutPose);
    }
};
