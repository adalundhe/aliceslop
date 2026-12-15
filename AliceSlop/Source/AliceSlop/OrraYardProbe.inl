// Observation and eligibility are separate. All distances are in the obstacle
// frame so a rotated camera or an approach from the back gives the same test.
bool Occupied(const FOrraSim& S,FVector Point,float Margin)
{
    for(const auto& E:S.Enemies)
        if(E.Present && E.HP>0 && FMath::Abs(E.Pos.Z-Point.Z)<150 &&
            FVector::Dist2D(Point,E.Pos)<Margin+E.Width*.5f)return true;
    return false;
}

Orra::FVaultContext Probe(const FOrraSim& S,int Id,FVector Lip,FVector In,FVector End,FVector Approach)
{
    const auto& W=S.Walls[Id];
    const FVector Across=RightOf(In);
    const auto& N=S.Nell;
    const int Axis=FMath::Abs(In.X)>.5?0:1;
    const int Side=1-Axis;
    Orra::FVaultContext C;
    C.NormalSpeed=N.Vel|In; C.TangentSpeed=N.Vel|Across;
    C.NormalAccel=S.GroundDrive|In; C.TangentAccel=S.GroundDrive|Across;
    C.Alignment=FMath::Min(Approach|In,Orra::Forward(N.Yaw)|In);
    C.SinceTurn=S.SinceTurn;
    C.Distance=(Lip-N.Pos)|In;
    C.Height=Lip.Z-N.Pos.Z;
    C.Depth=W.Bounds.GetSize()[Axis];
    
    const float A=Lip[Side]-W.Bounds.Min[Side],B=W.Bounds.Max[Side]-Lip[Side];
    C.LeftRoom=Across[Side]>0?A:B;
    C.RightRoom=Across[Side]>0?B:A;
    C.Fatigue=FMath::Max(1.f-S.Effort.VaultScale(),S.Effort.Imbalance());
    C.Recovery=FMath::Clamp(FMath::Max3(S.Settle/.125f,S.Landing/S.YardLanding,S.Effort.Heavy()),0.f,1.f);
    C.Load=S.Fabric.Load();
    C.Grip=W.Grip; C.Stability=W.Stability;
    C.SurfaceSpeed=W.SurfaceVelocity.Size();
    C.Wetness=FMath::Max(S.SurfaceFilm,W.Water);
    C.LandingGrip=1-.32f*S.BootWater-.18f*S.SurfaceFilm;
    C.LoadedFoot=-FMath::Cos(S.Gait)*Ease(10,145,N.Vel.Size2D());
    C.LeftFree=!S.YardShieldHeld && !N.Block && S.Parry<=0;
    C.RightFree=!S.YardSwordHeld;
    C.FreeSweeps=S.FreeSweeps;
    C.TangentIntent=S.LastTravel|Across;
    C.ForwardIntent=FMath::Clamp(float(S.LastTravel|In),0.f,1.f);
    C.LandingDrop=N.Pos.Z-End.Z;
    if(S.PreviewWall==Id)
    {
        C.LastMove=S.VaultPlan.Move;
        C.LastLeftHand=S.VaultPlan.LeftHand;
        C.RecentPlan=S.PlanAge;
    }
    // Test the space swept by the counterbalancing arm, boots and skirt.
    for(int i=0;i<S.Walls.Num();++i)
    {
        if(i==Id || !S.On(S.Walls[i].Gate))continue;
        const FBox& Ob=S.Walls[i].Bounds;
        const double Offset=(Ob.GetCenter()-Lip)|In;
        const FVector Half=Ob.GetExtent();
        if(Offset+Half[Axis]<-42 || Offset-Half[Axis]>C.Depth+40 || Ob.Max.Z<Lip.Z-24)continue;
        const double Along=(Ob.GetCenter()-Lip)|Across;
        if(FMath::Abs(Along)<Half[Side]+28 && Ob.Min.Z>=Lip.Z)
            C.Headroom=FMath::Min(C.Headroom,float(Ob.Min.Z-Lip.Z));
        if(Ob.Min.Z>Lip.Z+92)continue;
        if(Along<0)C.LeftRoom=FMath::Min(C.LeftRoom,float(-Along-Half[Side]));
        else C.RightRoom=FMath::Min(C.RightRoom,float(Along-Half[Side]));
    }
    if(C.Depth<=76)
    {
        C.Beyond=0;
        // Keep a complete receiving footprint and reserve deceleration room.
        for(int d=45;d<=225;d+=5)
        {
            const FVector P=End+In*(d-45);
            if(!HasFloor(S,P) || Occupied(S,P,31))break;
            if(FMath::Abs(S.Ground(P+Across*15.,3)-P.Z)>3 ||
               FMath::Abs(S.Ground(P-Across*15.,3)-P.Z)>3)break;
            C.Beyond=d;
        }
        const float Retard=FMath::Max(380.f,1070*C.LandingGrip/(1+.28f*C.Load));
        // Solve for the fastest supported exit that leaves braking distance.
        const float Room=C.Beyond;
        for(float D=1.f;D>0;D-=.02f)
        {
            const float V=78+244*D, Reach=45+105*D;
            if(Reach+V*V/(2*Retard)<=Room)break;
            C.Beyond=FMath::Min(C.Beyond,Reach-2.1f);
        }
    }
    else if(Occupied(S,End,32))C.Stability=0;
    return C;
}
