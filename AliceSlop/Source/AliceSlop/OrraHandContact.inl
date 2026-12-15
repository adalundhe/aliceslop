// Work in facing space, before the common floor correction. All garment
// points are from this frame, including skirt lift and the rib cage turn.
auto& Fingers=Part.Flex->Fingers;
if(!Fingers)Fingers=MakeUnique<FOrraDigits>();
const bool GloveStudy=GloveFrame>0;
Part.Flex->StudyFrame=float(GloveFrame);
auto HandInput=GloveStudy ? OrraGloveMotion::AtFrame(GloveFrame) :
    FOrraDigits::Rest(HandTrack.L,HandPose.Side[0],R.Mind.RestTrack*YokeAlpha,YokeAlpha,
        .12f*M.Exertion.Value+.18f*R.GuardDrive,float(LocalTip.Rotator().Pitch)/48);
if(!GloveStudy && R.Idle.Uses(0))
    FOrraDigits::Gesture(HandInput,R.Idle.GloveFrame(),R.Idle.Blend*YokeAlpha);
if(!GloveStudy)HandTrim[0].Apply(HandInput);
Fingers->Pose(0,HandInput,S.PalmLoad(true),GloveStudy?nullptr:FingerTrim[0],MotionDt,CutPose,GloveStudy || YokeAlpha>=1.f);
const float SeatWeight=GloveStudy?0.f:4.f*YokeAlpha*(1.f-YokeAlpha)*(1-Ease(0,.15f,ReachWall));
if(SeatWeight>0 && !Traversing && !S.Mantle)
{
    const FVector UpperLink=Pose.RotateVector(Part.Flex->Joint-Joint);
    const FQuat ElbowPose=Pose*LocalBend, PalmPose=ElbowPose*LocalTip;
    const FVector WristAt=JointTarget+UpperLink+ElbowPose.RotateVector(Part.Flex->Tip-Part.Flex->Joint);
    // Include the edges of the shortened glove, distal pads and nails.
    FVector Pads[15]; int Count=0;
    for(int D=0;D<5;++D)
    {
        for(int J=1;J<=(D?3:2);++J)
        {
            const int Sample=D?(J==1?36:J==2?64:92):(J==1?53:92);
            const auto& Node=Fingers->Palette[D][Sample];
            const FVector P=Node.Q.RotateVector(OrraHand::Positions[0][D][J])+Node.Offset;
            Pads[Count++]=WristAt+PalmPose.RotateVector(P-Part.Flex->Tip);
        }
    }
    double Depth=0;
    for(const auto& Garment:R.Parts)
    {
        if(!Garment.Flex || (!Garment.Flex->Corset && Garment.Key!=TEXT("skirt")))continue;
        const FTransform Surface=Garment.Mesh->GetRelativeTransform();
        const FQuat Q=Facing.Inverse()*Surface.GetRotation();
        const FVector SurfaceOrigin=Facing.UnrotateVector(Surface.GetLocation()-N.Pos);
        for(const auto& Strip:Garment.Flex->Strips)
        {
            for(const auto& P:Strip.Points)
            {
                const FVector At=SurfaceOrigin+Q.RotateVector(P);
                if(At.X<1 || At.Z<83 || At.Z>121 || At.Y>17 || At.Y< -24)continue;
                for(int J=0;J<Count;++J)
                {
                    const FVector Diff=At-Pads[J];
                    const double RadiusSq=Diff.Y*Diff.Y+Diff.Z*Diff.Z;
                    if(RadiusSq<3.24)Depth=FMath::Max(Depth,Diff.X+.91-.32*RadiusSq);
                }
            }
        }
    }
    // Open space through the shoulder, counter-rotate at the elbow. Retain
    // contact on approach, let the palm settle more slowly on release.
    const float Demand=FMath::Min(7.f,float(Depth));
    auto& Relief=Fingers->PalmRelief;
    if(CutPose)Relief.Reset(Demand);
    const float PalmTravel=SeatWeight*Relief.Step(Demand,Demand>Relief.Value?32.f:17.f,MotionDt);
    const double Length=FMath::Max(1.,FMath::Sqrt(UpperLink.X*UpperLink.X+UpperLink.Z*UpperLink.Z));
    // Keep full clearance near the bodice. As the arm swings level
    // the inverse projection becomes singular. Ease both endpoints
    // toward the same limit so the decaying correction cannot step
    // to zero when the upper arm passes the old 0.9 lever cutoff.
    auto LeverPitch=[](double X)
    {
        const double U=FMath::Abs(X);
        const double Soft=U<=.78?U:.78+.15*FMath::Tanh((U-.78)/.15);
        return FMath::Asin(X<0.?-Soft:Soft);
    };
    const double ElbowPitch=LeverPitch((UpperLink.X+PalmTravel)/Length)-LeverPitch(UpperLink.X/Length);
    Pose=FQuat(FVector::RightVector,-ElbowPitch)*Pose;
    LocalBend=Pose.Inverse()*ElbowPose;
    if(YardRecord && YardFrame>=0)
        UE_LOG(LogTemp,Display,TEXT("YARD_PALM %d %.3f %.3f %.3f"),YardFrame,Depth,PalmTravel,SeatWeight);
}
else Fingers->PalmRelief.Reset(0);
