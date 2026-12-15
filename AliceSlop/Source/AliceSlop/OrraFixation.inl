// Keep player intent, visible contacts and a recorded diagnostic ahead of
// incidental glances. Never use the orbit camera as a resting destination.
using FSceneFocus=Orra::FSceneGaze;
auto& Intent=R.Mind;
const FVector From=N.Pos+Facing.RotateVector(JointTarget+Pose.RotateVector(EyeLever));
Intent.SightOrigin=From;
FVector Sight{};
int32 Pick=INDEX_NONE;
const int32 SubjectId=R.Presence.Subject;
if(S.Enemies.IsValidIndex(SubjectId))
{
    const FVector Point=S.Enemies[SubjectId].Pos+FVector(0,0,144);
    const FVector Ray=Facing.UnrotateVector(Point-From);
    if(Ray.X>38 && FMath::Abs(Ray.Y)<1.4*Ray.X && FMath::Abs(Ray.Z)<.53*Ray.X && S.Clear(From,Point))
    {
        Sight=Ray;
        Pick=100+SubjectId;
    }
}
if(S.Yard && Pick<0 && !R.Presence.Engaged && !Intent.Resting && !Intent.FollowingTake)
{
    FVector Feature;
    if(Orra::SupportLook(S,From,Feature))
    {
        const FVector Local=Facing.UnrotateVector(Feature-From);
        if(Local.X>8 && FMath::Abs(Local.Y)<1.2*Local.X)
        {
            Sight=Local;
            Pick=10+int32(S.Traverse);
        }
    }
}
if(Pick<0 && !Intent.FollowingTake && TurnFrame<=0.)
{
    const float Work=FMath::Max(M.Exertion.Value,BreathDebt);
    const FSceneFocus::EMode Activity=(Traversing || DashLanding)?FSceneFocus::Transfer:
        R.Presence.Engaged?FSceneFocus::Watch:
        (S.SpringLeft>0 || Air || S.Landing>0)?FSceneFocus::Approach:
        !Intent.Resting?FSceneFocus::Travel:Work>.24f?FSceneFocus::Recover:FSceneFocus::Quiet;
    const float Route=R.Presence.Engaged?0.f:R.LookAhead;
    Sight=Intent.Scene.Sample(S,From,Facing,Activity,Route,Work,MotionDt,Intent.Landmark,Pose.GetForwardVector());
    if(Intent.Scene.Piece>=0)Pick=1000+Intent.Scene.Piece;
}
else
{
    Intent.Scene.Mode=FSceneFocus::Unset;
    Intent.Scene.Piece=INDEX_NONE;
    if(Pick<0)Sight=Pose.GetForwardVector()*1.e8;
}
const float HeadShare=Traversing || ReachWall>0 || Air || DashLanding?0.f:
    (1-.48f*Pace)*(1-Cut)*(1-Brace)*(1-M.Focus.Value);
Intent.Fixate(Pose,Sight,Pick,MotionDt,CutPose,HeadShare);
