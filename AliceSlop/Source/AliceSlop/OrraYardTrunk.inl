// The upper trunk leads changes of direction. Vertical support alternates
// once per step, lateral bend and axial winding once per whole stride.
BodyPose=BodyTrim;
BodyPose.Lower.Pitch-=1.45f*BreathDebt;
BodyPose.Ribs.Pitch+=BreathDebt*(1.75f*Exhale-1.25f);
for(int I=0;I<2;++I)
    BodyPose.Clavicle[I].Roll+=(I?-1.f:1.f)*(2.4f*BreathDebt*Exhale+1.6f*Vigilance);
if(ListenWeight>0)
{
    const auto& A=ListenPose.L;
    const auto& B=ListenPose.R;
    // Listening.Seat already includes the complete evaluated pelvic rotation.
    BodyPose.Lower+=FRotator(6*(ListenPose.BackCurve-.36),7*(A.InternalOblique-B.InternalOblique),
        6*(A.Flank-B.Flank))*ListenWeight;
    BodyPose.Ribs+=FRotator(3*ListenPose.Sternum-4*(A.Erector+B.Erector-.12),
        -5*(A.ExternalOblique-B.ExternalOblique),1.4*(ListenPose.RibBalance+.47))*ListenWeight;
    for(int SideId=0;SideId<2;SideId++)
    {
        const auto& Blade=SideId?B:A;
        const float Dir=SideId?-1.f:1.f;
        BodyPose.Clavicle[SideId]+=FRotator(2*Blade.Swing,Dir*7*Blade.BladeSlide,
            Dir*(6*Blade.CollarLift+2*Blade.Shoulder))*ListenWeight;
    }
}
const float WeightedStep=GroundMotion.Support;
const float HeelShock=GroundMotion.Compression;
const float WindUp=GroundMotion.Turn;
const float UpperCurl=ActionRolling?EvasionWeight*Evasion.Lean/62.f:0.f;
// The pelvis follows the chest into a roll and the waist bends away from the
// leading shoulder. One part in thirty is the whole turn toward it.
const float LeadShoulder=ActionRolling?EvasionWeight*FMath::Lerp(RollSide*Evasion.Twist/15.f,RollTwist/30.f,RollDiagonal):0;
const float TurningWeight=ActionGlide?WorkingSide*EvasionWeight*Evasion.Transfer/5.f:0;
// Drive each brace from the supporting leg. Preserve some control in
// flight, then absorb through the new side before following through.
const float BoundSupport=ActionBound?EvasionWeight*(N.Grounded?EvasionLoad:0.f):0.f;
const float EvasionBrace=ActionBound?.28f*EvasionWeight+.72f*BoundSupport:EvasionWeight;
const float RailPull=LowWall?0.f:HangWeight*RailBeat*(1-Ease(0,.24f,PressT));
const float UpWall=Pressing?BeatAt(PressT,.10f,.34f,.72f):0;
const float LoadDown=Load;
const float RaiseKnee=Pressing?BeatAt(PressT,.34f,.60f,.89f):0;

// Pendular load acts below the grip. Oppose the turning ribs at
// the hips as a hand releases, then compress over the bracing boot.
BodyPose.Pelvis+=FRotator(6*BraceIntoWall+5*OnDeck,-9*LeadLook+7*SwingLoad-7*BraceIntoWall,
    6*SwingLoad-3*LeadLook+6*BraceIntoWall);
BodyPose.Lower+=FRotator(-6*BraceIntoWall-6*OnDeck,3*SwingLoad,-3*SwingLoad);
BodyPose.Ribs+=FRotator(-5*BraceIntoWall-6*OnDeck,5*LeadLook,4*LeadLook-3*BraceIntoWall);

// Compress through the hip while the ribs draw toward the pelvis.
// The eccentric catch is later than contact. Rotation starts over the
// support foot and unwinds through the opposite shoulder on departure.
const float Compress=AirPhrase.Hinge+.61f*LongArc.Fold;
const float Rebound=AirPhrase.Absorb*Ease(80.f,595.f,S.LandingSpeed);
const float Counterturn=(1.f-StandingLaunch)*Leap.Lead*Leap.Reach*(Compress-.65f*ExtendOff)+.093f*JumpTravel.Twist;
const float SideSpring=Leap.Across*(Compress+.55f*AirPhrase.Suspend)+.085f*JumpTravel.Bank;
const float CrouchHold=OnGround*Sneak;
const float SideBrace=OnGround*(R.Column.Side.Value+.45f*AcrossGround*StridePace);
const float PivotLead=OnGround*R.Column.Pivot.Value;
const float CaptureFree=1.f-YokeAlpha;
BodyPose.Pelvis+=FRotator(-13.5*Preload-8.6*Rebound+2.8*ExtendOff,-4.7*Counterturn,-3.*SideSpring);
BodyPose.Lower+=FRotator(-2.9*Compress-2.1*Rebound+3.4*ExtendOff,-3.8*PivotLead-2.1*Counterturn,
    -3.2*SideSpring-1.7*SideBrace);
BodyPose.Ribs+=FRotator(-1.2*Compress-1.4*Rebound+2.*ExtendOff,5.4*PivotLead+3.1*Counterturn,
    2.4*SideSpring+1.8*SideBrace);
// Yield successively above the lumbar curve. Free the upper thorax
// before the pelvis finishes rising and round it again over the knees.
const float RibCurl=.6f*LongArc.Fold+AirPhrase.Curl*(1.f-.43f*Leap.Long);
BodyPose.Sternum.Pitch-=6.1*RibCurl;
BodyPose.Ribs.Pitch-=1.8*AirPhrase.GatherKnee;
const float PivotEffort=.79f*PivotLead+.45f*WindUp+.38f*Counterturn+.4f*LeadShoulder+
    .56f*TurningWeight+.43f*RailPull+.38f*SwingLoad+.38f*LeadLook;
const float SideEffort=SideBrace+.55f*SideSpring-.48f*WeightedStep+.36f*SwingLoad+
    .45f*TurningWeight+.25f*RaiseKnee;
const float WallEffort=.6f*HangWeight+.55f*CatchStep+.5f*UpWall+.32f*OnDeck;
const float AbdominalLoad=.92f*Compress+.66f*Rebound+.82f*UpperCurl+.32f*CrouchHold+
    .34f*VaultWeight+.35f*RaiseKnee+.17f*WallEffort+.14f*HeelShock+.14f*EvasionBrace;
BodyPose.Brace=CaptureFree*FMath::Clamp(.22f*StepWeight+.25f*CrouchHold+.36f*Preload+
    .58f*Rebound+.46f*EvasionBrace+.55f*VaultWeight+.33f*WallEffort,0.f,1.f);
for(int I=0;I<2;++I)
{
    const float Sign=I?1.f:-1.f;
    const float CoilSide=Sign*PivotEffort;
    const float HoldSide=Sign*SideEffort;
    const float SupportTension=.17f*StepWeight+.12f*CrouchHold+.28f*WallEffort+.16f*Rebound+
        BoundSupport*(.18f+.09f*Sign*TurningWeight);
    // Regional recruitment is an authored control. The lower and
    // upper wraps carry opposing rotational bias as she shifts support.
    BodyPose.WallDrive[0][I]=.49f*BodyPose.Brace+CaptureFree*(.23f*RaiseKnee+.16f*HoldSide+.12f*CoilSide);
    BodyPose.WallDrive[1][I]=.31f*BodyPose.Brace+CaptureFree*(.32f*AbdominalLoad+.11f*HoldSide+.09f*CoilSide);
    BodyPose.WallDrive[2][I]=.27f*BodyPose.Brace+CaptureFree*(.32f*RibCurl+.22f*WallEffort-.12f*CoilSide);
    BodyPose.Effort[I]=CaptureFree*(SupportTension+.86f*ExtendOff+.17f*AirPhrase.Open+.09f*HoldSide);
    BodyPose.Effort[2+I]=CaptureFree*(.45f*SupportTension+.69f*HoldSide);
    BodyPose.Effort[4+I]=CaptureFree*(.47f*SupportTension+.82f*CoilSide+.21f*HoldSide+.14f*AbdominalLoad);
    BodyPose.Effort[6+I]=CaptureFree*(.5f*SupportTension-.82f*CoilSide+.21f*HoldSide+.14f*AbdominalLoad);
    BodyPose.Effort[8+I]=CaptureFree*(.42f*SupportTension+.29f*FMath::Abs(PivotEffort)+.18f*ExtendOff);
    BodyPose.Effort[10+I]=CaptureFree*(AbdominalLoad+.1f*HoldSide);
    // A seated take already contains its muscle result. Only carry
    // active gesture tension into the newly free portion of the pose.
    const auto& Recorded=I?ListenPose.R:ListenPose.L;
    const float CarryOver=ListenWeight*CaptureFree;
    BodyPose.Effort[I]+=CarryOver*Recorded.Erector;
    BodyPose.Effort[2+I]+=CarryOver*Recorded.Flank;
    BodyPose.Effort[4+I]+=CarryOver*Recorded.InternalOblique;
    BodyPose.Effort[6+I]+=CarryOver*Recorded.ExternalOblique;
    BodyPose.Effort[8+I]+=CarryOver*Recorded.Multifidus;
}
BodyPose.Lower+=GroundMotion.Lumbar;
BodyPose.Ribs+=GroundMotion.Ribs;
// A dancer carries her shoulders at every pace on the ground. The trunk
// muscles bend the waist over the supporting hip and the ribs give that
// tilt back.
BodyPose.Carriage=StepWeight;
BodyPose.Pelvis+=FRotator(3.6*LoadDown+6.8*UpperCurl,
    -4.1*TurningWeight+7.4*RaiseKnee+4.1*RailPull+6.2*LeadShoulder,
    -4.4*TurningWeight+4.5*RaiseKnee);
// A short bound tips the pelvis with the lean. The side-bend is the
// difference the spine carries between that and the sternum.
if(ActionBound)BodyPose.Pelvis.Roll+=.55f*EvasionWeight*SideTravel*Evasion.Lean;
BodyPose.Lower+=FRotator(-3.1*LoadDown-6.8*UpperCurl,1.6*RailPull,-4.0*LeadShoulder);
BodyPose.Ribs+=FRotator(-2.3*LoadDown-3.8*UpperCurl,1.7*TurningWeight-3.3*RailPull,2.8*LeadShoulder);
Torso.Pitch+=-5.4*UpperCurl-3.6*LoadDown-2.1*UpWall;
Torso.Yaw+=4.8*TurningWeight-6.1*LeadShoulder-3.4*RailPull;
Torso.Roll+=3.3*TurningWeight+2.2*RailPull;
Torso+=BodyPose.Sternum;
Shift.Z-=1.9*LoadDown;

const float RunCarry=OnGround*R.Column.Run.Carry.Value;
const float StartDrive=OnGround*R.Column.Run.Launch.Value;
const float FollowLoad=GroundMotion.Compression;

// Each clavicle arcs around its own medial pivot. Reach and lift can be
// edited separately while the hand stays locked at a loaded wall contact.
for(int ShoulderId=0;ShoulderId<2;++ShoulderId)
{
    const float SideSign=ShoulderId?-1.f:1.f;
    const float ArmPass=SideSign*WindUp;
    const float SupportArm=SideSign*RailPull;
    const float Curve=ShoulderId?1.f:.87f;
    const float Hold=ShoulderId?.48f:1.f;
    const double Protract=(4.3+3.9*Jog-2.15*WalkTransfer)*ArmPass*Curve+3.1*Brace*Hold+
        (ShoulderId?6.:2.)*(Reach-.55f*Coil)+3.2*SupportArm+3.6*UpWall-5.4*SideSign*LeadLook+3*BraceIntoWall+
        8.4*UpperCurl-1.9*BackSwing+4.7*AirPhrase.DriveArm+3.1*RibCurl+2.8*SideSign*TurningWeight+
        (3.2*RunCarry+2.2*StartDrive)*ArmPass+2.1*StartDrive+
        .14*JumpTravel.Arm(SideSign,TravelLeg.Lead).Pitch;
    const double Elevate=(1.-.62*WalkTransfer)*(1.8*ArmPass+2.2*SideSign*WeightedStep+1.2*HeelShock)+(1.4*Jog+1.9*Sprint)*ArmPass+
        4.5*(HangWeight+CatchStep)-6.*UpWall-4*SideSign*LeadLook+2*SwingLoad*SideSign+1.6*SupportArm+4.4*UpperCurl+
        2.4*LoadDown+2.5*ExtendOff+1.05*Exhale-.85*Rest*SideSign+
        1.9*RunCarry*SideSign*GroundMotion.Turn-1.4*FollowLoad*RunCarry;
    BodyPose.Clavicle[ShoulderId]+=FRotator(
        -1.9*ArmPass-1.2*SupportArm-2.8*UpperCurl,SideSign*Protract,SideSign*Elevate);
}

if(VaultWeight>0)
{
    BodyPose.Pelvis+=VaultMotion.Pelvis*VaultWeight;
    BodyPose.Lower+=VaultMotion.Lumbar*VaultWeight;
    BodyPose.Ribs+=VaultMotion.Ribs*VaultWeight;
}
if(LowWall)
{
    for(int ShoulderId=0;ShoulderId<2;++ShoulderId)
    {
        // Protract each scapula under its own support, then let it settle.
        const double Palm=S.PalmLoad(ShoulderId==0);
        const double ShoulderSide=ShoulderId?-1.:1.;
        BodyPose.Clavicle[ShoulderId]+=FRotator(-2.*Palm,4.*ShoulderSide*Palm,2.*ShoulderSide*Palm);
    }
}

// Use the respiratory phase already shared with the face, skin and cloth.
// The ribs lead the collar. Their difference picks out the active part of
// expiration without clenching the abdominal wall throughout the pause.
const float AirLoad=S.Effort.Breath*CaptureFree;
const float BreathLift=2.f*R.LungVolume-1.f;
const float CollarTravel=2.f*R.CollarLift-1.f;
const float Expiration=AirLoad*Ease(.0f,.28f,R.CollarLift-R.LungVolume);
// Reduce the extra thoracic excursion as the recorded resting performance
// and its recovery layer take back control. Keep hand supports undisturbed.
const float HandSupport=FMath::Max3(HangWeight,VaultWeight,RollCurl);
const float MobileChest=(1.f-HandSupport)*(ActionRolling?1.f-EvasionWeight:1.f);
const float RibTravel=MobileChest*AirLoad*(1.f-BreathDebt);
BodyPose.Ribs.Pitch+=1.25f*RibTravel*BreathLift;
Torso.Pitch+=RibTravel*(1.85f*BreathLift-.85f);

// Poor poise softens the upright carriage and makes the sternum follow
// the supporting side. On a ledge the compensating curve stays below the
// shoulders and follows the actual swing, with no added timer or hand offset.
const float PoiseLoss=S.Effort.Imbalance()*CaptureFree;
const float LoosePosture=PoiseLoss*MobileChest;
const float SupportLean=LoosePosture*(1.6f*WeightedStep+1.25f*PivotLead+1.6f*TurningWeight);
Torso.Pitch-=LoosePosture*(2.75f+1.75f*Brace);
Torso.Roll+=SupportLean;
BodyPose.Lower.Roll+=1.6f*PoiseLoss*SwingLoad-.55f*SupportLean;
BodyPose.Ribs.Roll-=1.1f*PoiseLoss*SwingLoad;

// Once stationary, leg strain settles over one hip with the soles left
// planted. A breathless stop instead rounds forward, opening on each
// intake. Both recede continuously as the original Listening pose returns.
const float RestRelease=Stationary*MobileChest*CaptureFree*(1.f-Vigilance);
const float HipRest=RestRelease*S.Effort.Heavy();
const float CatchBreath=RestRelease*S.Effort.Breath;
BodyPose.Lower+=FRotator(-2.1f*HipRest-1.2f*CatchBreath,1.8f*HipRest,2.5f*HipRest);
BodyPose.Ribs.Roll-=1.65f*HipRest;
Torso.Pitch-=2.6f*HipRest+CatchBreath*(3.2f-1.65f*BreathLift);
Torso.Roll-=2.1f*HipRest;
for(int I=0;I<2;++I)
{
    const float Dir=I?-1.f:1.f;
    BodyPose.WallDrive[0][I]+=.11f*Expiration;
    BodyPose.WallDrive[1][I]+=.15f*Expiration;
    BodyPose.WallDrive[2][I]+=.08f*Expiration;
    const float CollarRise=1.65f*RibTravel*CollarTravel+CatchBreath*(1.5f*CollarTravel-.85f)
        -.95f*LoosePosture-Dir*1.7f*HipRest;
    BodyPose.Clavicle[I]+=FRotator(0.,Dir*(2.2f*LoosePosture+1.85f*CatchBreath),Dir*CollarRise);
}
