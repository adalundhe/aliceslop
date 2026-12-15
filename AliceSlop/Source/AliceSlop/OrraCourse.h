#pragma once
#include "OrraSim.h"

namespace Orra
{
// The same physical starting positions are available on keys 3 through 9.
// This score contains player inputs only. No joint or blend overrides.
struct FRehearsal
{
    int Route;
    const TCHAR* Label;
    FVector Start;
    float Facing, View, Tilt, Range;
    // Live station changes relocate the same player. A recorded take
    // deliberately starts from the same rested baseline every time.
    void MovePlayer(FOrraSim& Scene) const
    {
        const auto Body=Scene.Effort;
        const float Flush=Scene.SkinFlush;
        const auto Support=Scene.SupportForce;
        auto Paths=MoveTemp(Scene.MuscleWork);
        Place(Scene);
        Scene.Effort=Body;
        Scene.SkinFlush=Flush;
        for(int I=0;I<UE_ARRAY_COUNT(Support.Available);++I)
            Scene.SupportForce.Available[I]=Support.Available[I];
        Scene.MuscleWork=MoveTemp(Paths);
        // No previous direction or plant survives a teleport.
        Scene.Effort.BreakRhythm();
    }
    void Place(FOrraSim& Scene) const
    {
        Scene.YardReset();
        Scene.Nell.Pos=Start;
        Scene.Nell.Yaw=Facing;
    }
};
inline const FRehearsal Stations[]={
    {8,TEXT("Arcade   /   Walk and stop"),{-710,-1160,0},0,163,-2,72},
    {9,TEXT("Long lane   /   Crouch, run and jump"),{-615,-1160,0},0,119,-4,353},
    {3,TEXT("Open floor   /   Change direction"),{-570,-1150,0},0,-65,-6,368},
    {0,TEXT("Low rail   /   High wall"),{0,0,0},0,-54,-8,387},
    {1,TEXT("Balcony   /   Lower and traverse"),{1316,24,222},180,-51,-8,390},
    {2,TEXT("Ladder   /   Climb and return"),{475,-620,0},0,65,-6,398},
    {5,TEXT("Upper walk   /   Cross the gap"),{586,-620,300},0,69,-9,394}
};
inline constexpr int ShotFrames=480;
inline FOrraInput CourseInput(int Route,int Frame,const FOrraSim& Scene)
{
    FOrraInput In{};
    auto Travel=[&](double X,double Y,float Speed=1.f,bool Fixed=false)
    {
        In.Dir=FVector(X,Y,0).GetSafeNormal2D()*FMath::Min(1.f,Speed);
        In.ForwardAxis=In.Dir.X;
        In.RightAxis=In.Dir.Y;
        In.Strafe=Fixed;
        In.Sprint=Speed>1.f;
    };
    auto During=[&](int First,int Limit){return Frame>=First && Frame<Limit;};
    switch(Route)
    {
    case 11:
        // Use actual gameplay actions, then return across the gap
        // without the burst and finish with a standing jump.
        if(During(14,122))Travel(1,0,2);
        if(During(167,259))Travel(-1,0,2,true);
        In.Evade=In.Burst=Frame==34;
        In.Jump=Frame==48 || Frame==203 || Frame==335;
        break;
    case 10:
        // Open-floor review. Hold facing and press direction and jump
        // together, release just after lift-off, let each transfer finish.
        In.Jump=Frame==16 || Frame==176 || Frame==336;
        if(During(16,68))Travel(1,0,2,true);
        if(During(176,228))Travel(0,1,1,true);
        if(During(336,388))Travel(1,-1,1,true);
        break;
    case 12:
        // Review only, on the long lane. A steady jog, a steady sprint, a
        // quarter turn at speed, a reversal and back down to a jog.
        if(During(10,130)){Travel(1,0,2); In.Dir*=.55;}
        if(During(130,250))Travel(1,0,2);
        if(During(250,300))Travel(0,-1,2);
        if(During(300,345))Travel(0,1,2);
        if(During(345,400)){Travel(0,1,2); In.Dir*=.55;}
        break;
    case 8:
        if(During(118,369))Travel(1,0,.65f+.35f*FMath::SmoothStep(118.f,144.f,float(Frame)));
        break;
    case 9:
        In.Sneak=During(58,181);
        if(During(8,121))Travel(1,0);
        if(During(156,379))
        {
            Travel(1,0);
            if(Frame>=211)
            {
                In.Sprint=true;
                In.Dir*=.52+.48*FMath::SmoothStep(232.,285.,double(Frame));
            }
        }
        In.Jump=Frame==294;
        break;
    case 3:
        if(During(10,66))Travel(0,1,1,true);
        if(During(66,108))Travel(-1,.34,1,true);
        if(During(113,148))Travel(1,0,2,true);
        // Both leading legs, then a neutral-input retreat. Leave the
        // entire loaded recovery between taps, even with damp fabric.
        if(Frame==168 || Frame==222 || Frame==276 || Frame==334 || Frame==406)
        {
            In.Strafe=true;
            In.Evade=true;
            In.Roll=Frame==334;
            In.Burst=Frame==406;
            if(Frame==168)Travel(0,-1,1,true);
            if(Frame==222)Travel(0,1,1,true);
            if(In.Roll)In.Dir=FVector(1,.35,0).GetSafeNormal();
            if(In.Burst)In.Dir=FVector(1,0,0);
        }
        break;
    case 0:
        if(Frame<232 && Scene.Traverse!=FOrraSim::ETraverse::Hang)Travel(1,0,2);
        In.Jump=Frame==70 || (Scene.Nell.Grounded && Frame<232 &&
            Scene.Nell.Pos.X>932 && Scene.SpringTime<=0) || Frame==290;
        if(During(236,276))In.RightAxis=.74f;
        break;
    case 1:
        In.Use=Frame==19 || Frame==254;
        if(During(149,192))In.RightAxis=-1;
        if(During(208,242))In.RightAxis=1;
        if(During(301,394))Travel(-1,0,1,true);
        break;
    case 2:
        In.Use=Frame==4 || Frame==248;
        if(During(26,76) || During(92,172))In.ForwardAxis=1;
        if(During(344,476))In.ForwardAxis=-1;
        break;
    case 5:
        if(During(14,123))Travel(1,0,2);
        if(During(167,259))Travel(-1,0,2,true);
        In.Jump=Frame==56 || Frame==188 || Frame==335;
        break;
    default:
        checkNoEntry();
    }
    return In;
}
}
