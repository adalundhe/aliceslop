// Inertia of the roof on its overhead rail. The tilt is acceleration-
// dependent. The hanging frame swings back as the drum takes the strain.
{
    const FVector Destination=S.RoofCenter();
    const float Step=FMath::Min(Dt,.05f);
    const FVector TargetVel=((Destination-PallLocation)*3.1).GetClampedToMaxSize(2180.);
    const FVector Pull=(TargetVel-PallVelocity)*5.6;
    PallVelocity+=Pull*Step;
    PallLocation+=PallVelocity*Step;
    if((Destination-PallLocation).SizeSquared()<1 && PallVelocity.SizeSquared()<10)
    {PallLocation=Destination;PallVelocity=FVector::ZeroVector;}
    const double Sway=FMath::Clamp(Pull.Y*.00037,-3.2,3.2);
    PallMesh->SetRelativeLocationAndRotation(PallLocation,FRotator(.28*FMath::Sin(Time*.61),0,Sway+.41*FMath::Cos(Time*.82)));
}
if(N.Pos.X>280 && N.Pos.X<8940)
{
    // Pressure fronts radiate from moving bodies. The receding ripples use
    // the same wave origin for both the foam and the displaced water mesh.
    TArray<FVector,TInlineAllocator<8>> Sources;
    auto Wake=[&](FVector P,float Strength,float Delay)
    {
        if(!S.Water(P) || P.Z> -32 || P.Z< -298)return;
        P.Z=Strength;
        Sources.Add(P);
        for(int k=0;k<2;k++)
        {
            float Phase=FMath::Frac(Time*.86f+.5f*k+Delay);
            float Alpha=(1-Phase)*Strength*.043f;
            G.Ring({P.X,P.Y,-74.},40+Phase*134,1.4f-Phase*.87f,{.21,.48,.52,Alpha},25+Delay*240,291+Delay*240);
        }
    };
    if(N.Swimming)Wake(N.Pos,FMath::Clamp(float(N.Vel.Size2D())/239.f,.39f,1.5f),0);
    for(auto& E:S.Enemies)
        if(E.Active && E.HP>0 && E.Visible && (E.Kind==EKind::Drowned || E.Kind==EKind::Veil))
            Wake(E.Pos,E.State==EAct::Swing?1.81f:E.Alert?1.26f:.49f,.37f);
    if(LastWave<0 || Time-LastWave>=.031f)
    {
        LastWave=Time;
        for(auto& P:CanalPoints)
        {
            float H=2.2f*FMath::Sin(P.X*.019+Time*2.6+P.Y*.011)
                    +1.68f*FMath::Cos(P.Y*.034-Time*3.4-P.X*.013);
            for(const auto& Center:Sources)
            {
                const double Dist=FVector::DistSquared2D(P,Center);
                if(Dist<180000.)H+=Center.Z*7*FMath::Cos(FMath::Sqrt(Dist)*.037-Time*6.2)*FMath::Square(1-Dist/180000.);
            }
            P.Z=H-81;
        }
        for(int y=1;y<128;y++)for(int x=1;x<118;x++)
        {
            int i=y*119+x;
            CanalNormals[i]=FVector(CanalPoints[i-1].Z-CanalPoints[i+1].Z,CanalPoints[i-119].Z-CanalPoints[i+119].Z,100).GetSafeNormal();
        }
        CanalSurface->UpdateMeshSection(0,CanalPoints,CanalNormals,{},CanalColors,{});
    }
}
