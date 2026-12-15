// Forward long-jump landing, from first heel touch to the first free
// stride. All lanes use the actual distance travelled on the clear deck.
// Local X points along the run. The left palm accepts the first load,
// then the left shoulder and finally the opposite side of the pelvis.
const FVector DeckTravel=Facing.UnrotateVector(N.Pos-S.DashRollStart);
const double RunIn=.08*(S.JumpArrival.Size2D()-290.);
const double Widen=S.Effort.Imbalance();
const double HipMix=Ease(0.f,.066f,RollAge)*(1.-Ease(.557f,FOrraSim::RollDuration,RollAge));
const double TurnDegrees=Orra::Phrase(RollAge,{{0,0},{.084f,6},{.165f,41},{.229f,89},
    {.307f,153},{.413f,230},{.534f,316},{.617f,354},{.677f,360}});
const double BankDegrees=Orra::Phrase(RollAge,{{0,0},{.108f,4},{.212f,17},
    {.281f,26},{.353f,12},{.425f,-13},{.504f,-8},{.635f,0}});
SupportTurn=FQuat(FVector::ForwardVector,FMath::DegreesToRadians(BankDegrees))*
    FQuat(FVector::RightVector,FMath::DegreesToRadians(TurnDegrees));

// Drive one pivot through the articulated column. A direct rotation about
// the standing waist would lower the skull into the deck at inversion.
const FVector SeatOffset=Pelvis.RotateVector(FVector(0.,0.,Orra::YardHipHeight)-Waist);
const FVector OldSeat=Waist+Shift+SeatOffset;
const double HipArc=Orra::Phrase(RollAge,{{0,74},{.083f,48},{.137f,50},{.204f,60},
    {.266f,63},{.315f,61},{.355f,54},{.399f,36},{.448f,20},{.483f,25},{.535f,43},{.609f,68},{.70f,84}});
const double Rock=Orra::Phrase(RollAge,{{0,0},{.092f,-11},{.187f,-18},{.245f,-15},
    {.33f,4},{.413f,14},{.496f,8},{.578f,-3},{.682f,0}});
const FVector CollarPoint=Arc-SeatOffset+Chest.RotateVector(FVector(-2.3,0,43.2));
const FVector Cranium=CollarPoint+(Chest*FRotator(-32.,21.,-6.).Quaternion()).RotateVector(FVector(3.,0.,14.));
const double CrownRoom=12.5-SupportTurn.RotateVector(Cranium).Z;
const double ShoulderRoom=10.-SupportTurn.RotateVector(CollarPoint+Chest.RotateVector(FVector(-3.,-16.,-7.))).Z;
auto SoftFloor=[](double H,double Floor)
{
    const double Margin=FMath::Max(0.,8.-FMath::Abs(H-Floor));
    return FMath::Max(H,Floor)+Margin*Margin/32.;
};
const double Lowering=3.*S.Effort.Legs*BeatAt(RollAge,0,.08f,.17f)+
    4.*Widen*BeatAt(RollAge,.47f,.58f,.70f);
const double Elevation=SoftFloor(SoftFloor(HipArc-Lowering,CrownRoom),ShoulderRoom);
const FVector RollSeat=FMath::Lerp(OldSeat,FVector(Rock,-BankDegrees*.25,Elevation),HipMix);
JointTarget=RollSeat+SupportTurn.RotateVector(JointTarget-OldSeat);
Pose=SupportTurn*Pose;

if(IsLeg && Part.Flex && !Part.Flex->Outsole.IsEmpty())
{
    // Hold the incoming heels once, in world space. The trail boot leaves
    // early. Curl both shins toward the seat, then step out on the right.
    const bool Leading=F*S.RunningLead>0.f;
    const float Peel=Ease(Leading?.085f:.054f,Leading?.198f:.173f,RollAge);
    const float ReturnStep=Ease(Left?.418f:.35f,Left?.55f:.487f,RollAge);
    const double FreeBoot=Peel*(1.-ReturnStep);
    const double WalkOut=Ease(Left?.524f:.557f,FOrraSim::RollDuration,RollAge);
    const double HeelRise=Ease(Leading?.026f:.018f,Leading?.128f:.102f,RollAge);
    const FQuat Press=FRotator(-50.*HeelRise,-4.*F,0.).Quaternion();
    const FQuat FoldShoe=SupportTurn*FRotator(-62.,-6.*F,0.).Quaternion();
    const FQuat StepShoe=FRotator(Left?-19.:2.,-F*(8.+4.*Widen),0.).Quaternion();
    FQuat Shoe=FQuat::Slerp(FQuat::Slerp(Press,FoldShoe,Peel),StepShoe,ReturnStep);
    const FVector ExitAnkle=JointTarget+Pose.RotateVector(Part.Flex->Joint-Joint+
        LocalBend.RotateVector(Part.Flex->Tip-Part.Flex->Joint));
    Shoe=FQuat::Slerp(Shoe,Pose*LocalBend*LocalTip,WalkOut);
    const double TreadHeight=.09-Part.Flex->SoleLow(Shoe);
    const FVector Receive((Leading?31.:24.)+4.*HeelRise-DeckTravel.X,-F*10.,TreadHeight);
    const FVector Hover=RollSeat+SupportTurn.RotateVector(FVector(Left?-5.:4.,-F*12.,Left?-30.:-27.));
    const FVector Recover(RunIn+(Left?164.:182.)-DeckTravel.X,-F*(13.+4.*Widen),TreadHeight);
    FVector AnkleGoal=FMath::Lerp(FMath::Lerp(Receive,Hover,double(Peel)),Recover,double(ReturnStep));
    AnkleGoal=FMath::Lerp(AnkleGoal,ExitAnkle,WalkOut);
    AnkleGoal.Z=FMath::Max(AnkleGoal.Z,TreadHeight);
    // Solve in the moving pelvis frame to avoid the half-turn ambiguity
    // of a world-space thigh. The knee plane follows the rotating torso.
    const FQuat BaseThigh=SupportTurn.Inverse()*Pose;
    const FVector PoleHint=FMath::Lerp(FVector(1.,-F*.10,0.),
        BaseThigh.RotateVector(Part.Flex->Joint-Joint).GetSafeNormal(),WalkOut);
    const Orra::FFootPlant Fit(Joint,Part.Flex->Joint,Part.Flex->Tip,FVector::ZeroVector,
        SupportTurn.UnrotateVector(AnkleGoal-JointTarget),SupportTurn.Inverse()*Shoe,true,
        WalkOut,PoleHint,1.,FQuat::Slerp(FQuat::Identity,BaseThigh,WalkOut),
        FQuat::Slerp(FQuat::Identity,BaseThigh*LocalBend,WalkOut),FreeBoot);
    // The target and bend guide already contain the handoff. Mixing
    // the joints again would shorten the leg and drag down the hips.
    Pose=SupportTurn*Fit.Upper;
    LocalBend=Fit.Lower;
    LocalTip=Fit.Boot;
}
if(IsArm && Part.Flex && !GloveArm)
{
    // Carry the right arm close while the left reaches in front. During
    // load the heel of the hand has a fixed deck-space goal. On release
    // the wrist travels around the knee rather than under the shoulder.
    const float CatchArm=Ease(0,.138f,RollAge)*(1.f-Ease(.46f,.672f,RollAge));
    const float Palm=Left?Ease(.047f,.214f,RollAge)*(1.f-Ease(.267f,.348f,RollAge)):0.f;
    const float ArmCarry=Left?Ease(.047f,.214f,RollAge)*(1.f-Ease(.267f,.39f,RollAge)):0.f;
    const FVector PalmGoal(RunIn+86.-DeckTravel.X,-29.,4.7-DeckTravel.Z);
    const FVector Nest=RollSeat+SupportTurn.RotateVector(
        FVector(Left?39.:34.,-F*(23.+6.*Widen),Left?6.:12.));
    FVector WristAim=FMath::Lerp(Nest,PalmGoal,double(ArmCarry));
    // Lead the elbow around the outside of the knee. Going straight
    // from the support patch to the thigh would align the wrist ray
    // and bend guide just as the elbow clears the shoulder.
    if(Left)
        WristAim+=FVector(23.,-13.,0.)*BeatAt(RollAge,.267f,.351f,.467f);
    WristAim.Z=FMath::Max(WristAim.Z,PalmGoal.Z+10.*(1.-Palm));
    const FVector Upper=Part.Flex->Joint-Joint,Lower=Part.Flex->Tip-Part.Flex->Joint;
    const FVector HingeAxis=(Upper^Lower).GetSafeNormal();
    const double A=Upper.Size(),B=Lower.Size();
    const FVector ToGoal=WristAim-JointTarget;
    const FVector ReachAxis=ToGoal.GetSafeNormal(1.e-6,FVector(1.,0.,0.));
    const double Reserve=10.*(1.-Ease(.182f,.214f,RollAge));
    const double EndReach=A+B-.42;
    double Span=FMath::Max(ToGoal.Size(),.405*(A+B));
    if(Reserve>.001 && Span>EndReach-Reserve)
        Span=EndReach-Reserve+Reserve*FMath::Tanh((Span-EndReach+Reserve)/Reserve);
    Span=FMath::Min(Span,EndReach);
    const double Along=(A*A-B*B+Span*Span)/(2.*Span);
    const float Guide=Left?Ease(.047f,.214f,RollAge)*(1.f-Ease(.346f,.446f,RollAge)):0.f;
    const FVector Hint=FMath::Lerp(SupportTurn.RotateVector(FVector(-.6,-F,.2)),
        FVector(-.55-.32*BeatAt(RollAge,.267f,.308f,.363f),-F,.12),double(Guide));
    const FVector Outside=(Hint-ReachAxis*(Hint|ReachAxis)).GetSafeNormal(1.e-6,FVector(0.,-F,0.));
    const FVector Elbow=ReachAxis*Along+Outside*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
    const FQuat Top=FRotationMatrix::MakeFromXZ(Elbow,Outside^ReachAxis).ToQuat()*
        FRotationMatrix::MakeFromXZ(Upper,HingeAxis).ToQuat().Inverse();
    const double BindFlex=FMath::Acos(FMath::Clamp((Upper|Lower)/(A*B),-1.,1.));
    const FQuat Hinge(HingeAxis,FMath::Acos(FMath::Clamp((Span*Span-A*A-B*B)/(2.*A*B),-1.,1.))-BindFlex);
    const FQuat Fore=Top*Hinge;
    const FVector PalmAxis=OrraGlove::Bones[0][2][1].Head-Part.Flex->Tip;
    const FVector AcrossPalm=OrraGlove::Bones[0][1][1].Head-OrraGlove::Bones[0][4][1].Head;
    FQuat Flat=FRotationMatrix::MakeFromXY(FVector(1.,.22,-.23),FVector::RightVector).ToQuat()*
        FRotationMatrix::MakeFromXY(PalmAxis,AcrossPalm).ToQuat().Inverse();
    if(Palm>0.f && Part.Flex->Fingers)
    {
        // A fixed wrist does not guarantee contact. Bring the lowest
        // posed finger pad to the deck as the digit tendons uncurl.
        double Tilt=-.29;
        for(int D=0;D<5;++D)
            for(int K=1;K<=(D?3:2);++K)
            {
                const int Row=D?(K==1?36:K==2?64:92):(K==1?53:92);
                const auto& Bone=Part.Flex->Fingers->Palette[D][Row];
                const FVector Point=Bone.Q.RotateVector(OrraHand::Positions[0][D][K])+Bone.Offset;
                const FVector FingerPad=Flat.RotateVector(Point-Part.Flex->Tip);
                const double Radius=FMath::Sqrt(FingerPad.X*FingerPad.X+FingerPad.Z*FingerPad.Z);
                if(Radius>4.1 && FingerPad.X>0.)
                    Tilt=FMath::Max(Tilt,FMath::Asin(-4.05/Radius)-FMath::Atan2(FingerPad.Z,FingerPad.X));
            }
        Flat=FQuat(FVector::RightVector,-FMath::Min(Tilt,.29))*Flat;
    }
    const FQuat Fold=FQuat::FindBetweenNormals(FVector(3.4,0.,-10.).GetSafeNormal(),Lower.GetSafeNormal());
    Pose=FQuat::Slerp(Pose,Top,CatchArm);
    LocalBend=FQuat::Slerp(LocalBend,Hinge,CatchArm);
    LocalTip=FQuat::Slerp(LocalTip,FQuat::Slerp(Fold,Fore.Inverse()*Flat,Palm),CatchArm);
    if(YardRecord && YardFrame>=0 && Palm>.999f)
    {
        const FVector Contact=JointTarget+Top.RotateVector(Upper+Hinge.RotateVector(Lower));
        const FVector Mark=DeckTravel+Contact;
        UE_LOG(LogTemp,Display,TEXT("YARD_ROLL_HAND %d %.5f %.4f %.4f %.4f %.4f"),
            YardFrame,RollAge,Mark.X,Mark.Y,Mark.Z,(Contact-PalmGoal).Size());
    }
}
