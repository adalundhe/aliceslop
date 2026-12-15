// The world-space common sole adjustment and action pivot are now final.
// Resolve the two axes and write the face exactly once for motion vectors.
const auto& SkullWorld=EyePart->Mesh->GetComponentTransform();
const FQuat EyeBasis=FRotator(0,ActorYaw,0).Quaternion();
const FQuat Seated=EyeBasis.Inverse()*SkullWorld.GetRotation();
const FVector SocketMid=SkullWorld.TransformPosition(FVector(6.15764,0,158.121-FOrraFace::HeadDrop));
if(!E)
{
    const FVector Half=SkullWorld.TransformVector(FVector(0,3.04519,-.015));
    EyePlaneRoot=N.Pos;
    EyePlane[0]=SocketMid-Half;
    EyePlane[1]=SocketMid+Half;
}
const FVector LocalAim=R.Mind.ResolveEyes(Seated,EyeBasis.UnrotateVector(R.Mind.SightOrigin-SocketMid));
EyePart->Flex->Attention=R.Mind;
if(Fanlight && !E)
{
    auto& Pads=*EyePart->Flex;
    Pads.LoadFace(SkullWorld.GetRotation().UnrotateVector(Inertia),MotionDt,CutPose);
    if(YardRecord && YardFrame>=0)
        UE_LOG(LogTemp,Display,TEXT("FANLIGHT tissue %d %.6f"),YardFrame,Pads.Cushion.Size()*10.);
}
EyePart->Flex->Pose(EyePart->Mesh,EyeBend,EyeTip,Time,M.Exertion.Value,
    FMath::Clamp(S.HurtFlash*2.42f,0.f,1.f),
    FMath::Clamp((R.LookAhead-.68f*R.HeadTrack)*.043f,-1.f,1.f),R.LungVolume,R.Winded,CutPose);
// Record the actual seated rotation, including the last cervical blend.
if(S.SharedMotion() && YardRecord && YardFrame>=0)
{
    const auto& Intent=R.Mind;
    const auto H=Seated.Rotator();
    const int32 Pick=Intent.Subject;
    UE_LOG(LogTemp,Display,TEXT("YARD_PRESENCE %d %d %.5f %.5f %.5f %.5f %d"),
        YardFrame,R.Presence.Subject,R.Presence.Vigilance,EyeBreathDebt,EyeListening,EyeYoke,int32(R.Presence.Engaged));
    UE_LOG(LogTemp,Display,TEXT("YARD_THOUGHT %d %d %.5f %.4f %.4f %d"),YardFrame,
        int32(Intent.QuietMode),Intent.Calm,Intent.Regard.X,Intent.Regard.Y,Pick);
    UE_LOG(LogTemp,Display,TEXT("YARD_LOOK %d %.5f %.8f %d %.3f %.3f %.3f %.3f %.3f %.4f %.4f %.4f %.4f %.4f"),
        YardFrame, Intent.Frame, Intent.BlendTrack, Pick, H.Yaw,H.Pitch,H.Roll,Intent.EyeYaw,Intent.EyePitch,
        Intent.Mix(Intent.Blink(0),Intent.Track.L.Blink),Intent.Mix(Intent.Part,Intent.Track.JawOpen),
        Intent.Mix(Intent.LipContact,Intent.Track.LipContact),R.LungVolume,R.Winded);
    const auto& FocusPoint=Intent.Scene.Point;
    UE_LOG(LogTemp,Display,TEXT("YARD_FIXATION %d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f"),
        YardFrame,Intent.Scene.Piece,FocusPoint.X,FocusPoint.Y,FocusPoint.Z,
        SocketMid.X,SocketMid.Y,SocketMid.Z,LocalAim.X,LocalAim.Y,LocalAim.Z);
}
