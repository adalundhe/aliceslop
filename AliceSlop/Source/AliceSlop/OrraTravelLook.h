#pragma once
#include "OrraSim.h"

namespace Orra
{
// The game camera may face Nell. Only a visible change of route should
// cue a glance. Ease out continuously as the route passes behind her.
inline float TravelLook(const FOrraSim& S,float Heading)
{
    if(S.Attached())return 0;
    const FVector Direction=S.Dash>0?S.SlipDir:
        S.LastTravel.IsNearlyZero()?S.Nell.Vel:S.LastTravel;
    if(Direction.SizeSquared2D()<.01)return 0;
    const float Angle=FMath::FindDeltaAngleDegrees(Heading,float(Direction.Rotation().Yaw));
    const float Peripheral=1.f-FMath::SmoothStep(86.f,128.f,FMath::Abs(Angle));
    const float Share=S.Dash>0?.52f:.82f;
    return Share*Peripheral*FMath::Clamp(Angle,-38.f,38.f);
}

// A climb owns head orientation. The eye target follows the next support
// independently, staying inside the wall ends and on the visible side.
inline bool SupportLook(const FOrraSim& S,const FVector& Eye,FVector& Point)
{
    using E=FOrraSim::ETraverse;
    if(S.Traverse==E::Hang && S.Walls.IsValidIndex(S.GripWall))
    {
        const FVector Side(-S.Inward.Y,S.Inward.X,0);
        Point=S.Walls[S.GripWall].Bounds.GetClosestPointTo(S.Grip+Side*(S.HangLook*26.));
        Point+=FVector(0,0,2)-S.Inward*3.;
    }
    else if(S.Traverse==E::Ladder && S.Ladders.IsValidIndex(S.RailIndex))
    {
        const auto& Ladder=S.Ladders[S.RailIndex];
        Point=Ladder.Bottom-S.Inward*3.;
        const double Height=Eye.Z-Ladder.Bottom.Z+FMath::Clamp(double(S.RailSpeed)*.42,-30.,30.);
        Point.Z+=FMath::Clamp(FMath::RoundToDouble(Height/30.)*30.,0.,double(Ladder.Height));
    }
    else if(S.WallSpring && S.SpringTime>0 && !S.Attached())
        Point=S.WallSight-S.WallFace*3.+FVector(0,0,3);
    else return false;
    return S.Clear(Eye,Point);
}
}
