// The motion course uses wall coordinates for hand contacts and world
// coordinates for foot plants. The camera and draw mesh pivots can both move.
using EYardTraverse=FOrraSim::ETraverse;
const bool YardFree=SharedMotion && !InAction && !Traversing;
const bool LowWall=Traversing && S.Traverse==EYardTraverse::Vault;
const float VaultAge=FOrraSim::YardLanding-S.Landing;
const float CatchStep=YardFree && S.VaultArrival && S.Landing>0?
    1-Ease(.041f,.258f,VaultAge):0;
const bool OnRail=Traversing && S.RailIndex>=0;
const bool Pressing=Traversing && (S.Traverse==EYardTraverse::Climb ||
    S.Traverse==EYardTraverse::Descend);
const float PathT=S.TraverseT;
const float Lobe=S.VaultPlan.LeftHand?-1.f:1.f;
const bool OutsideLeg=Left!=S.VaultPlan.LeftHand;
// Descend spends its first .22 turning towards the edge, then reverses
// the same root path and contacts as a climb.
const float PressT=Pressing?(S.Traverse==EYardTraverse::Climb?S.PressPhase(PathT):
    1-FMath::Clamp((PathT-.22f)/.78f,0.f,1.f)):0.f;
// One step from the lip into the standing pose. Reverse the same footfall
// after turning around for a descent, with the other boot still loaded.
const float DeckStep=Pressing?(Left?8*BeatAt(PressT,.714f,.798f,.902f):
    4*BeatAt(PressT,.865f,.924f,.978f)):0.f;
const float HangWeight=S.Traverse==EYardTraverse::Catch?Ease(0,.83f,PathT):
    S.Traverse==EYardTraverse::Mount?Ease(.04f,.98f,PathT):
    S.Traverse==EYardTraverse::Dismount?1-Ease(.06f,.94f,PathT):
    Pressing?1-Ease(.72f,1.f,PressT):
    LowWall?Ease(.0f,.166f,PathT)*(S.VaultOver?1.f:1-Ease(.794f,.997f,PathT)):Traversing?1.f:0.f;
// Keep the last stride under the reach and the last vault pose over
// the receiving boot. Only the hand constraint ends at palm release.
const float ApproachStride=LowWall && PathT<.166f?1.f-HangWeight:0.f;
const float VaultWeight=LowWall?HangWeight:CatchStep;
Orra::FVaultMotion VaultMotion;
if(LowWall || CatchStep>0)
    VaultMotion.Sample(LowWall?PathT:1.f,S.VaultPlan,S.VaultOver,S.VaultDrive);
const bool WallPull=Pressing && !OnRail && S.Traverse==EYardTraverse::Climb;
const float SearchTime=S.WallSupportTime(PathT);
const float FirstToe=WallPull?Ease(.05f,.217f,SearchTime):0;
const float NextToe=WallPull?Ease(.203f,.383f,SearchTime):0;
const float BraceIntoWall=NextToe*(1-Ease(.025f,.248f,PressT));
const float TopFold=WallPull?Ease(.526f,.775f,PressT)*(1-.18f*Ease(.878f,1,PressT)):0.f;
const float RecoverStand=YardFree?.82f*Ease(.02f,.645f,S.StandFromLedge):0;
const float OnDeck=TopFold+RecoverStand;
const float Suspended=Traversing && !OnRail && !LowWall?HangWeight*
    (1-Ease(.0f,.26f,PressT))*(1-NextToe):0;
const float LeadLook=S.HangLook*Suspended;
const float SwingLoad=Suspended*FMath::Clamp(S.HangLag/7.f,-1.f,1.f);
const float ReachWall=YardFree && S.WallSpring && !N.Grounded?
    Ease(0,.153f,S.AirTime)*(1-Ease(.26f,.47f,S.AirTime))*
    (1-Ease(104.f,175.f,float(FVector::Dist2D(S.WallSight,N.Pos)))):0.f;
const float RailBeat=OnRail?FMath::Cos(PI*S.RailStep):FMath::Sin(PI*S.ShimmyDistance/23.f);
const FVector WallHere=Facing.UnrotateVector((ReachWall>0?S.WallSight:S.Grip)-N.Pos);
const FVector WallNormal=Facing.UnrotateVector(ReachWall>0?S.WallFace:S.Inward);
const FVector WallAlong(-WallNormal.Y,WallNormal.X,0);
auto VaultWrist=[&](bool IsLeft)
{
    return Facing.UnrotateVector(S.VaultWristWorld(IsLeft)-N.Pos);
};
const float RailBias=OnRail?1.f-Ease(0,.18f,PressT):0;
const float AtTop=BeatAt(PressT,.15f,.56f,.97f);
// Traversal velocity is already the constrained path speed at frame one.
// Recover the incoming stride profile at the held gait phase.
const FVector StrideVelocity=ApproachStride>0?
    S.TransferEntry/FMath::Max(.01f,S.TraverseDuration):N.Vel;
const Orra::FYardStride YardStride(StrideVelocity,Orra::Forward(N.Yaw),S.StrideCrouch);
const bool OpenJump=YardFree && !S.WallSpring && S.SpringTime>0;
// A two-foot push has a direction before the centre of mass accelerates.
const FVector AirDrive=OpenJump && !N.Grounded?
    FMath::Lerp(S.LaunchPlanar,N.Vel,double(Ease(.086f,.32f,S.AirTime))):
    (OpenJump?FMath::Lerp(N.Vel,S.JumpIntent*Orra::YardWalkSpeed,
        double(S.RestLaunch*Ease(.01f,.20f,S.SpringLeft))):N.Vel);
Orra::FYardLeap Leap(Facing.UnrotateVector(AirDrive));
if(OpenJump && S.RunningLead!=0.f)Leap.Lead=S.RunningLead;
const float PairWeight=OpenJump?1.f-Leap.Reach:0.f;
const float WallLoad=S.WallSpring?1.f:0.f;
const float BendT=S.SpringLeft>0?1-S.SpringLeft/S.SpringTime:1;
const float FlightDuration=FMath::Max(.16f,2.f*(S.AirTime+float(N.Vel.Z)/FOrraSim::YardGravity));
// Blend in the predicted deck height as the boots approach contact.
const float LandingClock=S.DashJump && S.LandingIn<.24f?
    FMath::Lerp(FlightDuration,S.AirTime+S.LandingIn,1.f-Ease(.04f,.24f,S.LandingIn)):FlightDuration;
const float FlightPhase=YardFree && !N.Grounded && S.SpringTime>0?
    FMath::Clamp(S.AirTime/FMath::Max(.16f,LandingClock),0.f,1.f):-1.f;
const Orra::FJumpPhrase AirPhrase(YardFree && S.SpringLeft>0?BendT:-1.f,FlightPhase,
    YardFree && S.Landing>0?LandT:-1.f);
const bool JumpRecovery=YardFree && S.Landing>0 && !OpenJump && !S.JumpArrival.IsNearlyZero();
Orra::FYardLeap Arrival(Facing.UnrotateVector(S.JumpArrival));
if(JumpRecovery && S.RunningLead!=0.f)Arrival.Lead=S.RunningLead;
// Raise the unweighted foot before the final toe pivot, then let the
// airborne knee curve take over. Never reset through a paired stance.
const float KneePass=OpenJump && S.RunningLead!=0.f ?
    Ease(145,420,Speed)*FMath::Max(0.f,Leap.Along)*(N.Grounded?
        Ease(.26f,1.f,BendT)*(1.f-Ease(.115f,.181f,S.SpringLeft)):
        1.f-Ease(.01f,.35f,FlightPhase)):0.f;
const auto& TravelLeg=JumpRecovery?Arrival:Leap;
const float RunningReach=(OpenJump || JumpRecovery) && S.RunningLead!=0.f?
    TravelLeg.Long*FMath::Max(0.f,TravelLeg.Along):0.f;
const bool LongLeap=S.DashJump && (OpenJump || JumpRecovery);
const Orra::FDashFlight LongArc(LongLeap,FlightPhase,JumpRecovery?LandT:-1.f);
const float StandingLaunch=(OpenJump || JumpRecovery)?S.RestLaunch*Ease(.05f,.92f,TravelLeg.Along):0.f;
const Orra::FJumpTravel JumpTravel(TravelLeg.Along,TravelLeg.Across,TravelLeg.Long,TravelLeg.Lead,
    OpenJump && S.SpringLeft>0?BendT:-1.f,OpenJump?FlightPhase:-1.f,JumpRecovery?LandT:-1.f,StandingLaunch);
const float Preload=AirPhrase.Gather,BackSwing=AirPhrase.Sweep;
const float ToeDrive=AirPhrase.Ankle,ExtendOff=AirPhrase.Finish;
// The feet stay pointed through the rise and the crest, then let go to
// reach for the floor. It takes over from the push as that fades.
const float PointHold=OpenJump && FlightPhase>=0?
    Orra::Phrase(FlightPhase,{{0,0},{.255f,1},{.5f,1},{.8f,.25f},{1,0}}):0.f;
// Ground motion follows actual travel even while facing stays locked.
// Redirect through a support already in progress. Never replay the same
// step under a committed action, a hang or a jump.
const float OnGround=YardFree && N.Grounded?
    Orra::RunSupport(S.SpringLeft,S.Landing)*(1.f-RecoverStand)*(1.f-CatchStep):ApproachStride;
const float StridePace=ApproachStride>0?Ease(0,116,float(StrideVelocity.Size2D())):Pace;
const float StepWeight=OnGround*StridePace*(1.f-(OpenJump?S.RestLaunch:0.f));
// Arrange the receiving stride before the ground is reached. The upper
// body retains its independent compression and recovery after contact.
const float NextStride=OpenJump && !N.Grounded?
    Orra::ReceivingStride(Speed)*(1.f-Ease(.021f,Orra::ReceiveStart,S.LandingIn)):
    YardFree && N.Grounded && S.Landing>0 && S.SpringTime<=0?S.StrideArrival:0.f;
// A two-foot launch can accelerate into a running exit. At a lower
// landing speed let both soles arrive before the next step is released.
const float PairCatch=StandingLaunch*(1.f-Ease(.49f,.91f,TravelLeg.Long));
const float Receiving=NextStride*(1.f-PairCatch*(JumpRecovery?1.f-Ease(.10f,.42f,LandT):1.f));
const float BootDrive=FMath::Lerp(StepWeight,Pace,Receiving);
const float AlongGround=Pace>.0001f?StepX/Pace:0.f;
const float AcrossGround=Pace>.0001f?StepY/Pace:0.f;
const auto& SupportColumn=R.Column;
const Orra::FGroundBody GroundMotion(YardStride,GaitPhase,AlongGround,AcrossGround,StepWeight,
    OnGround*Sneak,OnGround*SupportColumn.Fore.Value,OnGround*SupportColumn.Side.Value,
    OnGround*SupportColumn.Sink.Value,OnGround*SupportColumn.Pivot.Value,
    OnGround*SupportColumn.Run.Launch.Value);
if(YardFree || ApproachStride>0)
{
    Shift=GroundMotion.Centre;
    Torso=GroundMotion.Sternum;
    Torso.Pitch+=OnGround*(.85f*Exhale-2.8f*Tired);
    Torso.Yaw+=OnGround*(.17f*R.ChestTrack-.31f*R.Swerve);
    if(YardFree)
    {
        #include "OrraFlight.inl"
        // The ground pose above replaced what the action layer added.
        // Guard, block and deflect ride on it here.
        Shift+=GuardShift;
        Torso+=GuardTorso;
    }
}
if(LowWall || CatchStep>0)
{
    // GroundMotion already carries the complementary weight.
    Shift+=VaultMotion.Seat*VaultWeight;
    Torso+=VaultMotion.Chest*VaultWeight;
}
else if(Traversing)
{
    // Load the receiving shoulder before the hip changes sides. The
    // rung distance drives phase in both directions and on reversals.
    const float Tension=Orra::Phrase(PressT,{{0,0},{.11f,.76f},{.185f,1},{.37f,.38f},{.55f,0}});
    const float HandOver=Orra::Phrase(PressT,{{.18f,0},{.32f,.5f},{.455f,1},{.655f,.42f},{.91f,0}});
    const float LayOver=Orra::Phrase(PressT,{{.08f,0},{.32f,.33f},{.516f,.95f},{.64f,1},{.77f,.72f},{.98f,0}});
    const float SeatOver=Orra::Phrase(PressT,{{.22f,0},{.39f,-14},{.505f,-28},{.635f,-15},{.79f,-11},{.97f,0}});
    const float ReachSet=S.Traverse==EYardTraverse::Catch?
        Orra::Phrase(PathT,{{0,0},{.48f,1},{.73f,.78f},{1,0}}):0;
    const float CarrySide=RailBeat*(1-Ease(.015f,.23f,PressT));
    const float Lowering=S.Traverse==EYardTraverse::Descend?1.f:0.f;
    const float LadderPress=FMath::Clamp(S.RailSpeed/110.f,-1.f,1.f)*RailBias;
    FVector Centre(2.-10.6*RailBias-6.5*Tension+4.8*HandOver+3.1*LayOver,
        3.1*CarrySide-5.4*LayOver+2*Lowering*HandOver,
        SeatOver-1.6-2*RailBias-2.1*Tension+.55*Exhale+1.4*ReachSet);
    FRotator ChestAngle(-6.-19*RailBias-4*LadderPress-14*Tension-55*LayOver+Exhale,
        -5.2*CarrySide+9*HandOver+4*LayOver,2.4*CarrySide+4.5*LayOver);
    if(!OnRail)
    {
        const float Unloaded=1-Ease(.01f,.28f,PressT);
        const float ReachSide=FirstToe-1.65f*NextToe;
        Centre+=FVector(4.5-10.7*FirstToe,4.6*ReachSide,-5.4*NextToe-1.6*FMath::Abs(LeadLook))*Unloaded;
        Centre.Y+=5.7*SwingLoad;
        ChestAngle+=FRotator(3.-9.8*FirstToe-8*NextToe,
            7.2*ReachSide+11*LeadLook,6.2*ReachSide+2.4*LeadLook)*Unloaded;
        ChestAngle.Yaw-=5.6*SwingLoad;
        ChestAngle.Roll-=6.1*SwingLoad;
    }
    Shift=FMath::Lerp(Shift,Centre,HangWeight);
    Torso=FMath::Lerp(Torso,ChestAngle,HangWeight);
}
// A release ends the grip immediately. The mass at the hips and ribs
// still has to leave its actual hanging pose, including residual sway.
const float LetGoWeight=YardFree && S.ReleaseTime>0 && !N.Grounded && !CutPose?
    Approach*(1-Ease(0,.14f,.36f-S.ReleaseTime)):0;
if(S.Traverse==EYardTraverse::Hang || S.Traverse==EYardTraverse::Ladder)
{
    M.GripCentre=Shift;
    M.GripChest=Torso;
}
else if(LetGoWeight>0)
{
    Shift=FMath::Lerp(Shift,M.GripCentre,double(LetGoWeight));
    Torso=FMath::Lerp(Torso,M.GripChest,double(LetGoWeight));
}

// Arrive on the deck in a squat. The legs begin to straighten
// before the chest opens, even if no new input follows the climb.
if(OnDeck>0)
{
    Shift.Z-=27.5*OnDeck;
    Shift.X-=3.3*OnDeck;
    Shift.Y-=3.9*OnDeck;
    Torso.Pitch=FMath::Lerp(Torso.Pitch,FMath::Min(Torso.Pitch-6.,-54.),double(OnDeck));
    Torso.Yaw+=8*OnDeck;
    Torso.Roll-=6*OnDeck;
}

// Half the cycle is a world-locked hold. Each limb then passes the other
// through two rungs while the opposite pair supports the body. The same
// function works in reverse and holds a pose when the player pauses.
auto RailCycle=[&](bool High,float Distance,float& Arch)
{
    return Orra::GripTrack(High,Distance,Arch);
};
auto ApplyYardHead=[&](FQuat& Aim)
{
    if(LowWall || CatchStep>0)
    {
        const FQuat LookAt=FRotator(-VaultMotion.LookDown+.7*Exhale,
            VaultMotion.LookAside,.16*Torso.Roll).Quaternion();
        Aim=FQuat::Slerp(Aim,LookAt,VaultWeight);
    }
    else if(Traversing)
    {
        const float LookBelow=OnRail?Ease(3.f,91.f,-S.RailSpeed):0;
        const float CheckDown=S.Traverse==EYardTraverse::Descend?-19.f*(1-Ease(.14f,.78f,PressT)):-29.f*LookBelow;
        const float NextHold=OnRail?FMath::Sin(PI*S.RailStep+FMath::Clamp(S.RailSpeed*.009f,-1.f,1.f)):RailBeat;
        const float FindBoot=WallPull?BeatAt(SearchTime,0,.115f,.42f):0;
        const FQuat LookAt=FRotator(-27*FindBoot+14.f-45*AtTop+CheckDown
            +.85f*Exhale+FMath::Clamp(.087f*S.RailSpeed,-9.f,9.f),
            36*LeadLook+(OnRail?5.5:2.1)*NextHold+12*FindBoot,
            .21*Torso.Roll-5*LeadLook).Quaternion();
        Aim=FQuat::Slerp(Aim,LookAt,HangWeight);
    }
    else if(OpenJump || JumpRecovery)
    {
        const float Orient=.78f*JumpTravel.Fan+.22f*JumpTravel.Collect;
        Aim=FRotator(-5.*LongArc.Reach-4.5*JumpTravel.Forward*JumpTravel.Collect,
            18.*JumpTravel.Side*Orient-7.*JumpTravel.Back*Orient,-.34*JumpTravel.Bank).Quaternion()*Aim;
    }
};
auto ApplyYardArm=[&](FRotator& UpperArm,FQuat& ElbowQ,FQuat& WristQ)
{
    // Each arm keeps a slow copy of the drive on the body. Step it once a
    // frame whatever she is doing, so it never restarts from a stale value.
    const int ArmSlot=Left?0:1;
    if(CutPose)
    {
        M.ArmFore[ArmSlot].Reset(SupportColumn.Fore.Value);
        M.ArmSide[ArmSlot].Reset(SupportColumn.Side.Value);
    }
    const float ForeFelt=M.ArmFore[ArmSlot].Step(SupportColumn.Fore.Value,6.5f,MotionDt);
    const float SideFelt=M.ArmSide[ArmSlot].Step(SupportColumn.Side.Value,6.5f,MotionDt);
    if(LowWall && ApproachStride<=0)
    {
        VaultMotion.Arm(OutsideLeg,F,VaultWeight,UpperArm,ElbowQ,WristQ);
        return;
    }
    if(Pressing)
    {
        const float Balance=BeatAt(PressT,.45f,.68f,.95f);
        const FRotator Counter((Left?38.:9.)-.28*Torso.Pitch,-9.*F,30.*F);
        UpperArm=FMath::Lerp(UpperArm,Counter,Balance);
        ElbowQ=FQuat::Slerp(ElbowQ,FRotator(7.,5.*F,2.*F).Quaternion(),Balance);
        WristQ=FQuat::Slerp(WristQ,FRotator(-10.,0.,-14.*F).Quaternion(),Balance);
    }
    if(!YardFree && ApproachStride<=0)return;
    // Original keyed shoulder swing, with elbow and wrist arriving later.
    // Each arm travels with the opposite boot. The earlier phase gave the
    // same-side boot's clock, which swung arm and leg forward together.
    // Arm amplitude responds to the carried load, including empty hands.
    const Orra::FArmSwing ArmSwing(GaitPhase,Left);
    const float ShoulderWave=ArmSwing.Shoulder;
    const float ForeWave=ArmSwing.Fore;
    const float HandWave=ArmSwing.Hand;
    const float Amplitude=(Left?S.YardShieldHeld:S.YardSwordHeld)?.72f:1.f;
    // A hand that holds nothing rides higher in front and opens behind as
    // the pace rises. The sword hand keeps its level carry. The blade stands
    // above the line of the forearm and would tip back toward her face.
    const float FreeHand=(Left?S.YardShieldHeld:S.YardSwordHeld)?0.f:1.f;
    // Finish the arm sweep on the same support as the boots. A held
    // gait phase must never reassert itself at either edge of flight.
    const float Effort=ApproachStride>0?StridePace:StepWeight*(1.f-Preload);
    const float ArmJog=Ease(150,320,ApproachStride>0?float(StrideVelocity.Size2D()):Speed);
    const float ArmSprint=ApproachStride>0?Ease(260,534,float(StrideVelocity.Size2D())):Sprint;
    // Travel to the side keeps a smaller swing with the opposite boot.
    const float SideStride=FMath::Abs(AcrossGround)*(1.f-FMath::Abs(AlongGround));
    const float Rotation=ShoulderWave*(AlongGround+.4f*SideStride)+AcrossGround*.49f*F;
    // The Night forearm already has flexion in its reference pose.
    // Keep the additional fold independent of humeral extension. The
    // torso pitches forward in load, so part of its swing is already
    // present when we place this chain in the sternum frame.
    // The reference walk's wrist travels about 15% of height. The user asked
    // for a little more. The jog and sprint keep their earlier totals.
    const float ElbowStroke=7+3*ArmJog+FreeHand*(8*ArmJog+9*ArmSprint);
    const float GaitElbow=11+Sneak*15+Effort*(5+26*ArmJog+11*ArmSprint+ForeWave*ElbowStroke);
    // A leaning trunk carries the shoulders ahead of the hips. The arm
    // still swings about the plumb line, not about the spine.
    const float ArmPlumb=FreeHand*Effort*ArmJog*FMath::Clamp(-float(Torso.Pitch),0.f,30.f);
    const float LeadArm=-F*Leap.Lead*Leap.Reach*(1.f-StandingLaunch);
    const float GatherArm=(1.f-.34f*Leap.Long)*AirPhrase.FoldArm;
    const float BendElbow=GaitElbow+41*GatherArm-14*FreeHand*AirPhrase.DriveArm+LeadArm*8*AirPhrase.DriveArm+
        (JumpTravel.Forward*(6+9*LeadArm)-JumpTravel.Back*8)*JumpTravel.Drive-
        9*FMath::Abs(JumpTravel.Side)*JumpTravel.Fan;
    // A free arm winds further back and drives up to shoulder height. The
    // sword arm keeps the smaller lift, which already stands the blade up.
    const float LiftArm=AirPhrase.DriveArm*(38+24*FreeHand+LeadArm*(19-9*JumpTravel.Forward))
        -(10+13*StandingLaunch+8*FreeHand)*BackSwing+5*AirPhrase.Receive;
    UpperArm=FRotator(-4-(.44-.2*FreeHand*ArmJog)*GaitElbow+ArmPlumb+Amplitude*Effort*(21+11*ArmJog+7*ArmSprint)*Rotation+
        5.6*Sneak+1.1*Exhale+LiftArm+4*AirPhrase.Curl,
        F*(4.+2.3*ForeWave*Effort+2*Sneak-5*GatherArm)-6*StepY,
        F*(4.+3*Sneak+4.5*Effort+6*GatherArm+(11-6*JumpTravel.Forward)*AirPhrase.Suspend+
            (12-7*JumpTravel.Forward)*AirPhrase.Open+9*AirPhrase.Receive)
        -6*StepY-7*Leap.Across*AirPhrase.Suspend);
    UpperArm+=JumpTravel.Arm(F,TravelLeg.Lead);
    UpperArm.Roll+=F*3.5*Amplitude*Effort*SideStride*FMath::Abs(ShoulderWave);
    UpperArm.Pitch+=22.*LongArc.Fold+17.*LongArc.Reach;
    // In the air the arms open for balance. They press forward and out as
    // the knees take the landing, in proportion to the fall.
    const float LandPress=AirPhrase.Absorb*Ease(80.f,595.f,S.LandingSpeed);
    UpperArm.Roll+=F*Amplitude*(12.*AirPhrase.Suspend+16.*AirPhrase.Open+8.*LandPress);
    UpperArm.Pitch+=7.*FreeHand*LandPress;
    UpperArm.Roll+=F*(9.*LongArc.Fold+6.*LongArc.Receive);
    // The arms hang from a body that is pushed about. They trail a start,
    // swing forward into a stop and back through it once it has ended, lag
    // a sideways push and open as she turns. The sword arm answers less.
    const float ArmTrail=SupportColumn.Fore.Value-.55f*ForeFelt;
    const float ArmDrift=SupportColumn.Side.Value-.55f*SideFelt;
    UpperArm.Pitch-=20.*Amplitude*ArmTrail;
    UpperArm.Roll+=Amplitude*(12.*ArmDrift+F*(3.*FMath::Abs(ArmDrift)+7.*FMath::Abs(SupportColumn.Pivot.Value)));
    if(YardFree && !LongLeap && !DashLanding)
        UpperArm.Roll+=F*S.Effort.Imbalance()*(3.5+3.*Effort+4.*AirPhrase.Receive);
    ElbowQ=FRotator(BendElbow,.15*F*BendElbow,-F*.075*BendElbow).Quaternion();
    WristQ=FRotator(-.21*BendElbow+3.8*HandWave*Effort+3*AirPhrase.Open,
        F*(3+2.4*HandWave*Effort),-F*(4.+4.7*HandWave*Effort)).Quaternion();
    // The registered palm already slopes away from the radius at zero
    // wrist rotation. Steer its long axis, preserving roll and a soft bend.
    // Carry the free swing into the vault blend. For an unplanned drop,
    // prepare during the predicted approach instead of snapping at contact.
    const float Brace=!YardFree || S.WallSpring || S.StandFromLedge>0?0.f:
        OpenJump?(N.Grounded?Ease(0,.35f,BendT):1.f):
        !N.Grounded?Ease(.02f,.09f,S.AirTime)*(1.f-Ease(.02f,.18f,S.LandingIn)):
        S.Landing>0 && !S.VaultArrival?1.f-Ease(.42f,1.f,LandT):0.f;
    const float Carry=FMath::Max(Brace,Effort);
    if(Carry>0.f)
    {
        const FVector Pivot=FOrraFlex::NellWrist(-F);
        const FVector Fore=(Pivot-FOrraFlex::NellElbow(-F)).GetSafeNormal();
        const FVector Palm=WristQ.RotateVector(OrraGlove::Bones[Left?0:1][2][1].Head-Pivot);
        const FQuat Lift=FQuat::FindBetweenNormals(Palm.GetSafeNormal(),Fore);
        WristQ=FQuat::Slerp(FQuat::Identity,Lift,.68*Carry)*WristQ;
    }
    if(WallLoad>0 && (S.SpringLeft>0 || !N.Grounded))
    {
        // Offset the catching palms. Lead with the upper arm and allow the
        // forearm to unfold as the wrists approach the actual edge.
        const float Beat=S.SpringLeft>0?BendT:1.f+S.AirTime*3.f;
        const float ReachTime=Beat-(Left?.046f:0.f);
        const float Raise=Orra::Phrase(ReachTime,{{.36f,0},{.67f,.32f},{.88f,.91f},{1.07f,1},{1.54f,1},{2.18f,0}});
        const float Unfold=Orra::Phrase(ReachTime,{{.63f,0},{.91f,.32f},{1.14f,.87f},{1.43f,1}});
        UpperArm=FMath::Lerp(UpperArm,FRotator(72.+55.*Unfold-.43*Torso.Pitch,2.*F,F*(17.-6.*Unfold)),double(Raise));
        ElbowQ=FQuat::Slerp(ElbowQ,FRotator(34.-29.*Unfold,F*(6.-3.*Unfold),0.).Quaternion(),Raise);
        WristQ=FQuat::Slerp(WristQ,FRotator(-3.-12.*Unfold,0.,-5.*F).Quaternion(),Raise);
    }
    if(VaultWeight>0)VaultMotion.Arm(OutsideLeg,F,VaultWeight,UpperArm,ElbowQ,WristQ);
};
// The free-arm filters are still running under Listening. Start a reach
// from the arm actually on screen, including the final gesture and hand fit.
const auto& LastArm=M.VisibleArm[Left?0:1];
const FQuat PriorUpper=LastArm.Upper;
const FQuat PriorElbow=LastArm.Elbow;
const FQuat PriorPalm=LastArm.Palm;
auto YardReach=[&](const FVector& Shoulder,FVector& Socket,FQuat& UpperQ,FQuat& ElbowQ,
    FQuat& WristQ,const FQuat& Rib,int SideId)
{
    float ArcLift=0;
    const float Slide=RailCycle(Left,S.ShimmyDistance/23.f,ArcLift);
    const float OnLip=1-Ease(.53f,.70f,PressT);
    // Roll from hooked fingers onto the base of the palm as the shoulder
    // clears the lip. Make room for the forearm beside the ribs.
    const float PressPalm=Ease(.045f,.225f,PressT);
    const float BraceWidth=BeatAt(PressT,.025f,.222f,.49f);
    FVector Goal=WallHere-WallNormal*(4.9+3.1*ArcLift*OnLip-5.5*PressPalm)
        +WallAlong*(-(23.+.8*Ease(0,.13f,PressT))*F+23.*(Slide-.5f)*OnLip);
    Goal.Z+=-2.8+8.1*Ease(0,.27f,PressT)+2.8*ArcLift*OnLip;
    float Contact=HangWeight;
    if(Pressing)Contact=1-Ease(Left?.447f:.495f,Left?.652f:.694f,PressT);
    if(WallPull)
    {
        // The heel of the hand rolls onto the deck. Keep the far palm
        // loaded while the near leg moves past the lip.
        Goal+=WallNormal*(20.*Ease(.35f,.66f,PressT));
        Contact=1-Ease(Left?.546f:.612f,Left?.75f:.816f,PressT);
    }
    if(ReachWall>0)Contact=ReachWall;
    if(S.Traverse==EYardTraverse::Catch)
        Contact=FMath::Lerp(S.ReachLead,1.f,Ease(Left?.0f:.09f,Left?.62f:.76f,PathT));
    float RungGrip=0;
    if(OnRail)
    {
        if(S.Traverse==EYardTraverse::Dismount)Contact=1-Ease(0,1,PathT);
        float ReachArc=0;
        const float StepHeight=RailCycle(!Left,S.RailStep,ReachArc);
        FVector OnBar=WallNormal*(21.-5.1*ReachArc)+WallAlong*(-17.*F);
        OnBar.Z=146.+30*StepHeight+1.4*ReachArc;
        // A rung stays in place while the root enters and leaves the ladder.
        if(S.Traverse==EYardTraverse::Mount)OnBar+=Facing.UnrotateVector(S.TraverseEnd-N.Pos);
        if(S.Traverse==EYardTraverse::Dismount)OnBar+=Facing.UnrotateVector(S.TraverseStart-N.Pos);
        if(Pressing)OnBar+=WallHere-WallNormal*33.-FVector(0,0,S.HangHeight);
        RungGrip=1-Ease(0,Left?.16f:.09f,PressT);
        Goal=FMath::Lerp(Goal,OnBar,RungGrip);
    }
    else if(LowWall)
    {
        Goal=VaultWrist(Left);
        Contact=S.PalmLoad(Left);
        // Bring the approaching fingers above the front edge before
        // bearing weight. The arc vanishes at full wrist contact.
        if(PathT<.20f)Goal.Z+=12.*FMath::Sin(PI*Contact);
    }
    if(Contact<=0)return;
    const FVector Elbow=FOrraFlex::NellElbow(-F);
    const FVector Wrist=FOrraFlex::NellWrist(-F);
    const FVector Upper=Elbow-Shoulder,Lower=Wrist-Elbow;
    const double A=Upper.Size(), B=Lower.Size();
    // Work in the authored hinge frame. Its forearm is already bent in
    // bind pose, so the local joint angle must subtract that first bend.
    const FVector UpperAxis=Upper/A, ForeAxis=Lower/B;
    const FVector BindHinge=(UpperAxis^ForeAxis).GetSafeNormal();
    const double BindFlex=FMath::Acos(FMath::Clamp(UpperAxis|ForeAxis,-1.,1.));
    auto ReachAt=[&](double Degrees)
    {
        return FMath::Sqrt(A*A+B*B+2*A*B*FMath::Cos(FMath::DegreesToRadians(Degrees)));
    };
    const double Shortest=ReachAt(133.), Longest=ReachAt(14.);
    const FVector Direction=(Goal-Socket).GetSafeNormal(1.e-6,WallNormal);
    const double Distance=(Goal-Socket).Size();
    double SafeReach=FMath::Clamp(Distance,Shortest+.55,Longest-.55);
    if(!LowWall)
    {
        // The distance-to-angle derivative is steep near extension.
        // Start sharing reach with the shoulder before the elbow locks.
        // In the reverse direction, let the shoulder travel down as the
        // elbow folds. Only spend the existing socket travel allowance.
        constexpr double Zone=7.;
        const double Begin=Longest-Zone;
        if(Distance>Begin)SafeReach=Begin+Zone*FMath::Tanh((Distance-Begin)/Zone);
        if(!CutPose && MotionDt>0 && Contact>.55f)
        {
            const double PriorFlex=FMath::RadiansToDegrees(FMath::Acos(
                FMath::Clamp(UpperAxis|PriorElbow.RotateVector(ForeAxis),-1.,1.)));
            const double Advance=537.*MotionDt;
            const double Near=ReachAt(FMath::Clamp(PriorFlex+Advance,14.,133.));
            const double Far=ReachAt(FMath::Clamp(PriorFlex-Advance,14.,133.));
            SafeReach=FMath::Lerp(SafeReach,FMath::Clamp(SafeReach,Near,Far),
                double(Ease(.55f,.93f,Contact)));
        }
    }
    if(!LowWall)Socket+=Direction*FMath::Clamp(Distance-SafeReach,-3.8,4.2)*Contact;
    const double Span=FMath::Clamp((Goal-Socket).Size(),Shortest,Longest);
    const double Along=(A*A-B*B+Span*Span)/(2*Span);
    // An outward pole keeps both elbows on their respective sides of
    // the ribcage, including the instant a hand passes shoulder height.
    const FVector Outward=WallAlong*(-F);
    const float Downward=Ease(-.6f,.55f,float(-Direction.Z));
    const FVector Hint=Outward*(.78+.30*BraceWidth)-WallNormal*(.34+.55*Downward)
        -FVector::UpVector*(.94-.56*Downward);
    const FVector Fallback=(Direction^WallNormal).GetSafeNormal(1.e-6,Outward);
    FVector Pole=(Hint-Direction*(Hint|Direction)).GetSafeNormal(1.e-6,Fallback);
    if(!LowWall && !CutPose && MotionDt>0 && Contact>.6f)
    {
        const FVector Earlier=(Direction^(Rib*PriorUpper).RotateVector(BindHinge)).GetSafeNormal(1.e-6,Pole);
        const double Swivel=FMath::Atan2(Direction|(Earlier^Pole),Earlier|Pole);
        const double Budget=FMath::DegreesToRadians(390.)*MotionDt;
        const double Residual=Swivel-FMath::Clamp(Swivel,-Budget,Budget);
        const FVector Guided=FQuat(Direction,-Residual*Ease(.60f,.95f,Contact)).RotateVector(Pole);
        if((Guided|Outward)>.15)Pole=Guided;
    }
    const FVector BendAt=Along*Direction+Pole*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
    const FVector Hinge=(Pole^Direction).GetSafeNormal();
    const FQuat BindFrame=FRotationMatrix::MakeFromXZ(UpperAxis,BindHinge).ToQuat();
    const FQuat ArmFrame=FRotationMatrix::MakeFromXZ(BendAt,Hinge).ToQuat();
    const FQuat UpperGoal=(ArmFrame*BindFrame.Inverse()).GetNormalized();
    const double Flex=FMath::Acos(FMath::Clamp((Span*Span-A*A-B*B)/(2*A*B),-1.,1.));
    const FQuat ElbowGoal(BindHinge,Flex-BindFlex);
    const FQuat ForeGoal=UpperGoal*ElbowGoal;
    const double PalmRise=LowWall?-4.5:FMath::Lerp(4.,-4.5,double(Ease(0,.27f,PressT)))*(1.-RungGrip)+4.4*RungGrip;
    // Swing the palm within a cone about the forearm. Solving a second
    // absolute world rotation here would put the elbow twist in the wrist.
    const FVector PalmAxis=FVector(3.4,0,-10).GetSafeNormal();
    const FVector PalmReach=ForeGoal.UnrotateVector(
        (WallNormal*9.+FVector(0.,0.,PalmRise)).GetSafeNormal());
    auto LimitPalm=[&](const FVector& Desired)
    {
        const double Dot=FMath::Clamp(Desired|ForeAxis,-1.,1.);
        const double Tilt=FMath::Min(FMath::Acos(Dot),FMath::DegreesToRadians(52.));
        const FVector Tangent=(Desired-ForeAxis*Dot).GetSafeNormal(1.e-6,BindHinge);
        const FVector SafePalm=ForeAxis*FMath::Cos(Tilt)+Tangent*FMath::Sin(Tilt);
        return FQuat::FindBetweenNormals(PalmAxis,SafePalm);
    };
    const FQuat PalmGoal=LimitPalm(PalmReach);
    UpperQ=FQuat::Slerp(UpperQ,UpperGoal,Contact);
    ElbowQ=FQuat::Slerp(ElbowQ,ElbowGoal,Contact);
    WristQ=FQuat::Slerp(WristQ,PalmGoal,Contact);
    // During release consume the remaining rotation over the free
    // frames. A held rung or lip always keeps its exact position.
    if(!LowWall && !CutPose && Contact<.99f && MotionDt>0)
    {
        auto ReleaseArc=[&](FQuat Prior,FQuat Wanted,double Degrees)
        {
            const double Turn=Prior.AngularDistance(Wanted);
            const double Budget=FMath::DegreesToRadians(Degrees)*MotionDt;
            return Turn<=Budget?Wanted:FQuat::Slerp(Prior,Wanted,Budget/Turn);
        };
        UpperQ=Rib*ReleaseArc(PriorUpper,Rib.Inverse()*UpperQ,615.);
        ElbowQ=ReleaseArc(PriorElbow,ElbowQ,550.);
        WristQ=ReleaseArc(PriorPalm,WristQ,480.);
    }
    // Carry the actual pose across the handoff. Otherwise the free-arm
    // response resumes from the hidden pose it was solving underneath.
    if(Contact>.99f || !LowWall)
    {
        M.Upper[SideId].Step(Rib.Inverse()*UpperQ,0,0,true);
        M.Forearm[SideId].Step(ElbowQ,0,0,true);
        M.Wrist[SideId].Step(WristQ,0,0,true);
    }
};

auto ApplyYardStep=[&](float& X,float& Y,float& Up,float& Heading)
{
    if(!YardFree)return;
    const float Paired=PairWeight*(N.Grounded?Ease(0,.34f,BendT):1.f);
    X=FMath::Lerp(X,F*1.6f,Paired);
    Y=FMath::Lerp(Y,-F*10.1f,Paired);
    Heading=FMath::Lerp(Heading,-F*6.5f,Paired);
    Up*=1-Preload*(1-.74f*Leap.Long);
    if(FlightPhase>=0)
    {
        const FVector Offset=OpenJump?Leap.AirFoot(F,FlightPhase,PairWeight,AirPhrase.Open,StandingLaunch):
            Leap.WallFoot(F,FlightPhase,AirPhrase.Open);
        X+=(1.f-Receiving)*float(Offset.X);
        Y+=(1.f-Receiving)*float(Offset.Y);
        Up+=(1.f-Receiving)*(float(Offset.Z)+(6.f*PairWeight+3.f*Leap.Reach)*AirPhrase.GatherKnee);
        X+=2.4f*PairWeight*AirPhrase.GatherKnee;
        Heading+=(1.f-Receiving)*6.f*Leap.Across*AirPhrase.Suspend;
    }
    if(JumpRecovery)X+=PairCatch*16.f*(1.f-Ease(0.f,.25f,LandT));
    if(KneePass>0.f)
    {
        if(F*S.RunningLead>0.f)
        {
            X=FMath::Lerp(X,16.f+5.f*RunningReach,KneePass);
            Up=FMath::Lerp(Up,21.f+6.f*RunningReach,KneePass);
        }
        else if(!N.Grounded)X=FMath::Lerp(X,-12.f-6.f*RunningReach,KneePass);
    }
    if(!LongLeap && RunningReach>0.f && (FlightPhase>=0 || JumpRecovery))
    {
        // The incoming stride takes over contact timing, but the reaching
        // leg still leads. Carry the split past the start of that blend.
        const float Split=RunningReach*(JumpRecovery?1.f-Ease(0,.34f,LandT):
            Orra::Phrase(FlightPhase,{{0,0},{.18f,.86f},{.49f,1},{.81f,1.21f},{1,1}}));
        if(F*S.RunningLead>0.f)
        {
            X+=12.f*Split;
            if(!JumpRecovery)Up+=RunningReach*Orra::Phrase(FlightPhase,
                {{0,0},{.18f,12.f},{.44f,10.f},{.71f,13.f},{.81f,10.f},{.98f,0}});
        }
        else
        {
            X-=11.f*Split;
            Up+=6.f*Split;
        }
    }
    if(LongLeap && (FlightPhase>=0 || JumpRecovery))
    {
        const bool Leads=F*S.RunningLead>0.f;
        const float Pairing=JumpRecovery?1.f-Ease(.08f,.39f,LandT):1.f;
        if(JumpRecovery)
        {
            // The airborne track ends ahead of the hips. As weight
            // passes over the boots, leave the same track moving back.
            const float DownTime=LandT*FOrraSim::YardLanding;
            const float CatchX=(Leads?31.f:24.f)-FMath::Min(Leads?49.f:27.f,DownTime*float(S.JumpArrival.Size2D()));
            X=FMath::Lerp(X,CatchX,1.f-Ease(Leads?.083f:.043f,Leads?.19f:.164f,DownTime));
            Up*=1.f-Pairing;
        }
        else LongArc.Boot(FlightPhase,Leads,X,Up);
        const float OpenStride=JumpRecovery?0.f:Orra::Phrase(FlightPhase,
            {{0,0},{.19f,2.8f},{.31f,2.6f},{.49f,0}});
        Y=FMath::Lerp(Y,-F*(10.f+1.8f*LongArc.Fold+OpenStride),Pairing);
        Heading=FMath::Lerp(Heading,-F*4.f,Pairing);
    }
    if(CatchStep>0 && OutsideLeg)
    {
        const float GatherHeel=Ease(.023f,.21f,VaultAge);
        Up=FMath::Lerp(Up,(14.f+11.f*S.VaultDrive)*(1.f-GatherHeel),CatchStep);
        X=FMath::Lerp(X,FMath::Lerp(-17.f-12.f*S.VaultDrive,-6.f,GatherHeel),CatchStep);
    }
    // Leave the toe clear of the wall when a stride is interrupted.
    const FVector Toe=FRotator(0,Heading,0).RotateVector(FVector(12,0,0));
    auto Blocked=[&](float Scale){
        const FVector Probe=FVector(X*Scale,Y*Scale,Up+.2)+Toe;
        return S.YardBlocked(N.Pos+Facing.RotateVector(Probe),7.5f,19.f);
    };
    if(Blocked(1))
    {
        float Lo=0,Hi=1;
        for(int32 Iter=0;Iter<5;Iter++)
        {
            const float Mid=.5f*(Lo+Hi);
            if(Blocked(Mid))Hi=Mid; else Lo=Mid;
        }
        X*=Lo;Y*=Lo;
    }
};
auto YardBoot=[&](const FVector& Root,const FVector& HipHere,const FVector& KneeBone,
    const FVector& FootBone,FQuat& Thigh,FVector& RootAt,FQuat& Calf,FQuat& Shoe)
{
    if(HangWeight<=0)return;
    float Arch=0;
    FVector Goal=HipHere+FVector(-6.,2.*SwingLoad,-72.);
    double BootAngle=-28., OpenAngle=18., SoleLevel=0., SupportWeight=0.;
    const float BraceFoot=(Left?NextToe:FirstToe)*(1-Ease(Left?.052f:.104f,Left?.20f:.254f,PressT));
    // Height is measured from the lip. On the 222 cm yard wall these
    // are the two reachable mortar bands at 77.3 cm and 64.6 cm.
    const double Course=S.Grip.Z-(Left?144.7:157.4);
    if(!OnRail && !LowWall)
    {
        // Both boots swing in the same direction under a moving grip.
        // Keep one heel slightly higher. There is no floor step cycle.
        Goal=HipHere+FVector(Left?-6.:-10.,-2.8*F+8.6*SwingLoad-3.8*LeadLook,
            (Left?-71.:-74.)+2.6*F*SwingLoad);
        Goal=FMath::Lerp(Goal,WallHere+WallNormal*(-11.)-WallAlong*(21.*F)
            +FVector(0,0,Course+13.-S.Grip.Z),double(BraceFoot));
        BootAngle=-28.+8.*BraceFoot;
        OpenAngle=19+42*BraceFoot;
    }
    if(OnRail)
    {
        const float Rung=RailCycle(Left,S.RailStep,Arch);
        Goal=WallNormal*(13.6-12.*Arch)+WallAlong*(-12.*F);
        SoleLevel=2.6+30.*Rung;
        Goal.Z=SoleLevel+10.;
        BootAngle=-14.*Arch;
        OpenAngle=31.+5.*Arch;
        SupportWeight=1.-Arch;
    }
    if(Pressing)
    {
        // Let the thigh come over first. The toe trails below and outside
        // the lip until the pelvis has risen enough to clear it. Use the
        // same continuous path backwards when lowering onto the wall.
        const float Draw=Ease(Left?.09f:.23f,Left?.46f:.553f,PressT);
        const float Over=Ease(Left?.535f:.607f,Left?.692f:.79f,PressT);
        const float Set=Ease(Left?.714f:.865f,Left?.902f:.978f,PressT);
        const FVector Tucked=HipHere+FVector(Left?-1.:-10.,-6.*F,Left?-34.:-40.);
        const FVector Plant=WallHere+WallNormal*(Left?15.:22.)-WallAlong*(12.*F)+FVector(0,0,10.1);
        Goal=FMath::Lerp(Goal,Tucked,Draw);
        Goal=FMath::Lerp(Goal,Plant,Over);
        Goal.Z+=6.*BeatAt(Over,0,.5f,1);
        Goal=FMath::Lerp(Goal,FVector(Left?7.:-17.,-11.*F,10.1+WallHere.Z),Set);
        Goal.Z+=DeckStep;
        BootAngle=FMath::Lerp(FMath::Lerp(BootAngle,-28.,double(Draw)),0.,double(Over));
        OpenAngle=FMath::Lerp(OpenAngle,41.,double(Draw));
        OpenAngle=FMath::Lerp(OpenAngle,9.,double(Over));
        SupportWeight=FMath::Lerp(SupportWeight*(1.-Ease(0,.24f,Draw)),1.,double(Ease(.53f,1,Over)));
        SoleLevel=FMath::Lerp(SoleLevel,WallHere.Z+.15+DeckStep,double(Ease(0,.53f,Over)));
    }
    Orra::FVaultMotion::FBoot VaultBoot;
    if(LowWall)
    {
        VaultBoot=VaultMotion.Boot(OutsideLeg,HipHere,Facing.UnrotateVector(S.TraverseStart-N.Pos),
            WallHere,Facing.UnrotateVector(S.TraverseEnd-N.Pos),WallNormal,WallAlong,S.VaultSample.Depth);
        Goal=VaultBoot.Anchor;
        BootAngle=VaultBoot.Pitch;
        OpenAngle=VaultBoot.Turn;
        SoleLevel=VaultBoot.Ground;
        SupportWeight=VaultBoot.Load;
    }

    // The authored thigh and shin are slightly bent in their bind frame.
    // Solve in one hip plane, with a signed knee hinge about local Y.
    // Independent shortest arcs lose the plane near a deeply folded knee.
    const FVector Femur=KneeBone-Root, ShinBone=FootBone-KneeBone;
    const double A=Femur.Size(), B=ShinBone.Size();
    const double UpperRest=FMath::RadiansToDegrees(FMath::Atan2(Femur.X,-Femur.Z));
    const double LowerRest=FMath::RadiansToDegrees(FMath::Atan2(ShinBone.X,-ShinBone.Z));
    const double Minimum=FMath::Sqrt(A*A+B*B+2.*A*B*FMath::Cos(FMath::DegreesToRadians(133.)));
    const double TurnOut=-F*OpenAngle;
    const FQuat TurnFrame=FRotator(0,TurnOut,0).Quaternion();
    FQuat Top, Hinge, AnkleTurn;
    auto FitLeg=[&]()
    {
        const FVector Target=TurnFrame.UnrotateVector(Goal-HipHere);
        const double Down=FMath::Max(16.,-Target.Z);
        const double SideBend=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(-Target.Y,Down)),-22.,22.);
        const double Drop=FMath::Sqrt(Down*Down+Target.Y*Target.Y);
        const double Span=FMath::Clamp(FMath::Sqrt(Target.X*Target.X+Drop*Drop),Minimum,A+B-.1);
        const double Fold=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
            (Span*Span-A*A-B*B)/(2.*A*B),-1.,1.)));
        const double Aim=FMath::Atan2(Target.X,Drop)+FMath::Acos(FMath::Clamp(
            (A*A+Span*Span-B*B)/(2.*A*Span),-1.,1.));
        const double Raise=FMath::Clamp(FMath::RadiansToDegrees(Aim)-UpperRest,-19.,114.);
        Top=FRotator(0,TurnOut,SideBend).Quaternion()*FRotator(Raise,0,0).Quaternion();
        Hinge=FRotator(UpperRest-LowerRest-Fold,0,0).Quaternion();
        const FQuat Sole=FRotator(BootAngle,-F*(7.+.25*OpenAngle),0).Quaternion();
        const FRotator Desired=((Top*Hinge).Inverse()*Sole).Rotator();
        AnkleTurn=FRotator(FMath::Clamp(Desired.Pitch,-38.,28.),
            FMath::Clamp(Desired.Yaw,-18.,18.),FMath::Clamp(Desired.Roll,-13.,13.)).Quaternion();
    };
    FitLeg();
    if(BraceFoot>0 && Part.Flex && !Part.Flex->Outsole.IsEmpty())
    {
        // Register the rotated front edge of the boot against the
        // visible course. Never pull the knee through its hinge limit.
        for(int It=0;It<3;++It)
        {
            const FVector Socket=HipHere+Top.RotateVector(Femur+Hinge.RotateVector(ShinBone));
            const FQuat Turn=Top*Hinge*AnkleTurn;
            FVector ToePoint=FVector::ZeroVector;
            for(const auto& P:Part.Flex->Tread())
            {
                const FVector Sample=Turn.RotateVector(P);
                if((Sample|WallNormal)>(ToePoint|WallNormal))ToePoint=Sample;
            }
            const FVector TipAt=Socket+ToePoint;
            const double Gap=((WallHere-TipAt)|WallNormal)-.35;
            const double Rise=Course-N.Pos.Z-TipAt.Z;
            Goal+=BraceFoot*BraceFoot*(WallNormal*FMath::Clamp(Gap,-7.,7.)+
                FVector(0,0,FMath::Clamp(Rise,-5.,5.)));
            FitLeg();
        }
    }
    // Re-fit the chain to the actual lowest point of the rotated boot.
    // Preserve the hip and both bone lengths even at a difficult contact.
    if(SupportWeight>0 && Part.Flex && !Part.Flex->Outsole.IsEmpty())
    {
        for(int Iteration=0;Iteration<2;++Iteration)
        {
            const FVector Socket=HipHere+Top.RotateVector(Femur+Hinge.RotateVector(ShinBone));
            const double Bottom=Socket.Z+Part.Flex->SoleLow(Top*Hinge*AnkleTurn);
            const double Correction=FMath::Clamp(SoleLevel-Bottom,-6.,8.);
            Goal.Z+=Correction*SupportWeight;
            FitLeg();
        }
    }
    if(VaultBoot.Flight>0.)
    {
        // Keep a single anatomical hinge throughout the unsupported arc.
        // The two supported endpoints use Nell's measured sole and rest axes.
        const FQuat Plane=FRotator(0,VaultBoot.Twist,VaultBoot.Bank).Quaternion();
        const FQuat Raise=FRotator(VaultBoot.Flexion-UpperRest,0,0).Quaternion();
        const FQuat Fold=FRotator(UpperRest-LowerRest-VaultBoot.Knee,0,0).Quaternion();
        const FQuat Point=FRotator(VaultBoot.Point,0,0).Quaternion();
        Top=FQuat::Slerp(Top,Plane*Raise,VaultBoot.Flight);
        Hinge=FQuat::Slerp(Hinge,Fold,VaultBoot.Flight);
        AnkleTurn=FQuat::Slerp(AnkleTurn,Point,VaultBoot.Flight);
    }
    Thigh=FQuat::Slerp(Thigh,Top,HangWeight);
    Calf=FQuat::Slerp(Calf,Hinge,HangWeight);
    Shoe=FQuat::Slerp(Shoe,AnkleTurn,HangWeight);
    RootAt=FMath::Lerp(RootAt,HipHere,HangWeight);
    if(LowWall && PathT<.31f && Part.Flex && !Part.Flex->Outsole.IsEmpty())
    {
        // A blended departure can send the toe below both solved poses.
        // Recheck the actual outsole after the flight and entry blends,
        // allowing for the common floor correction applied to all parts.
        const double FitOffset=CutPose?0.:M.TakeoffFit*(1.-Ease(0,.10f,PathT));
        const double Deck=S.TraverseStart.Z-N.Pos.Z+.09-FitOffset;
        const FQuat Shin=Thigh*Calf;
        const FQuat Sole=Shin*Shoe;
        const FVector Above=Thigh.RotateVector(Femur);
        FVector At=RootAt+Above+Shin.RotateVector(ShinBone);
        const double Lift=Deck-At.Z-Part.Flex->SoleLow(Sole);
        if(Lift>0.)
        {
            At.Z+=Lift;
            const Orra::FFootPlant Fit(Root,KneeBone,FootBone,RootAt,At,Sole,
                true,1.,Above,1.,Thigh,Shin);
            Thigh=Fit.Upper;
            Calf=Fit.Lower;
            const double Angle=FQuat::Identity.AngularDistance(Fit.Boot);
            const double Limit=FMath::DegreesToRadians(46.);
            Shoe=Angle>Limit?FQuat::Slerp(FQuat::Identity,Fit.Boot,Limit/Angle):Fit.Boot;
        }
    }
};
