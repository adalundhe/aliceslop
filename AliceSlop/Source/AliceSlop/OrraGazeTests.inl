{
    using Gaze=Orra::FSceneGaze;
    FOrraSim Gallery;
    Gallery.YardReset();
    Gaze Survey;
    const FVector StartEye(0,0,155);
    auto Sample=[&](FVector Origin,Gaze::EMode State,float Ahead=0.f,float Load=0.f)
    {
        return Survey.Sample(Gallery,Origin,FQuat::Identity,State,Ahead,Load,1.f/60.f,
            FVector2f::ZeroVector,FVector::ForwardVector);
    };
    const FVector RestPoint=StartEye+Sample(StartEye,Gaze::Quiet);
    const FVector SwayEye=StartEye+FVector(0,2,-2);
    Verify(Survey.Piece>=0 && RestPoint.X>1200. && RestPoint.X<=1270. &&
        (SwayEye+Sample(SwayEye,Gaze::Quiet)).Equals(RestPoint,.01),
        TEXT("Resting fixation holds the far platform despite head translation"));
    Gallery.Set.Add({TEXT("box"),{130,0,155},{6,90,90},{0,45,0},FLinearColor::White,0});
    const FVector NearEye=Sample(StartEye,Gaze::Quiet);
    Verify(Survey.Piece==Gallery.Set.Num()-1 && NearEye.X>125. && NearEye.X<127.,
        TEXT("New rotated geometry occludes a held fixation at the visible face"));
    Gallery.Set.Pop();
    const FVector RecoveryRay=Sample(StartEye,Gaze::Recover,0.f,1.f);
    Verify(RecoveryRay.Rotation().Pitch < -4. && Survey.Piece>=0,
        TEXT("Winded recovery redirects attention below the resting sightline"));
    Gallery.Nell.Vel=FVector(610,175,0);
    const FVector RunningRay=Sample(StartEye,Gaze::Travel,17.f,1.f);
    Verify(Survey.Piece>=0 && RunningRay.Rotation().Yaw>13. && RunningRay.X>200.,
        TEXT("Full exertion retains route anticipation and a real Yard target"));
    Gallery.Set.Reset();
    Sample(StartEye,Gaze::Quiet);
    Verify(Survey.Piece==INDEX_NONE,TEXT("Removing rendered scenery releases fixation"));
    for(int Hz:{30,60,120})
    {
        FOrraAttention Mind;
        bool Collinear=true;
        const FVector Adjustment(2,1,1);
        for(double Range:{119.,3270.,125.})
        {
            const FVector Destination(Range,15,-5);
            for(int Tick=0;Tick<Hz;++Tick)
            {
                FQuat Skull=FQuat::Identity;
                Mind.Fixate(Skull,Destination,1000,1.f/Hz,false,1.f);
            }
            const FQuat FinalSkull=FRotator(1.5,-2,4).Quaternion();
            Mind.ResolveEyes(FinalSkull,Adjustment);
            for(int Side=0;Side<2;++Side)
            {
                const FVector Axis=Side?FVector(1.61810257,-.06923061,-.03368612):FVector(1.62118115,.05239006,-.03588516);
                const FVector Socket(0,Side?3.04519:-3.04519,Side?-.015:.015);
                const FVector Goal=FinalSkull.UnrotateVector(Destination+Adjustment)-Socket;
                const FVector Actual=Mind.Globe[Side].RotateVector(Axis.GetSafeNormal())*Goal.Size();
                Collinear &= Actual.Equals(Goal,.025);
            }
        }
        Verify(Collinear,TEXT("Both optical axes reach one near/far point after final skull correction"));
    }
}
