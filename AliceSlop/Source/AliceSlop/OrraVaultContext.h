#pragma once
#include "CoreMinimal.h"

namespace Orra
{
enum class EVaultMove : uint8 { Refuse, Mantle, Step, Sweep, Tuck };
constexpr int32 SinglePassesBeforeTuck=3;

// All lengths in cm. The obstacle frame points into the wall, with the
// positive tangent to Nell's right when facing the wall squarely.
struct FVaultContext
{
    float NormalSpeed=0, TangentSpeed=0;   // cm/s
    float NormalAccel=0, TangentAccel=0;   // cm/s²
    float Alignment=1;                   // approach dot inward normal
    float SinceTurn=1;                   // seconds since a sharp change of course
    float Distance=62, Height=95, Depth=64;
    float LeftRoom=175, RightRoom=175;    // lateral room from route centre
    float Beyond=250;                    // clear root travel past the far edge
    float Headroom=300, LandingDrop=0;    // free height above top, drop from launch (+down)
    float Load=0, Wetness=0;              // carried mass and water on the support, 0..1
    float Grip=1, Stability=1;            // dry grip and structural support, 0..1
    float SurfaceSpeed=0, LandingGrip=1;  // support motion in cm/s, receiving grip 0..1
    float Fatigue=0, Recovery=0;          // fatigue, remaining recovery, 0..1
    float LoadedFoot=0, TangentIntent=0;  // -1 left through +1 right
    bool LeftFree=true, RightFree=false;
    int32 FreeSweeps=0; // prior successful single-hand passes with both hands available
    float ForwardIntent=1;                // 0 stop, 1 continue through
    EVaultMove LastMove=EVaultMove::Refuse;
    bool LastLeftHand=false;
    float RecentPlan=2;                   // seconds since last approach choice
    bool AllowTuck=true, AllowSweep=true; // cleared after a failed arc test
};

struct FVaultPlan
{
    EVaultMove Move=EVaultMove::Refuse;
    bool LeftHand=false;                 // single support, both hands for Tuck
    float Drive=0;                       // fraction of the available 105 cm of carry
    float DurationScale=1;               // additional time to establish support
    float Score=0;                       // greater is better, zero when refused
    int32 Alternatives=0;                // eligible transitions, including chosen hand
};

// Choose once at commitment. The caller still checks the actual arc and
// receiving surface. Constants tune the yard rig and its collision envelope.
inline FVaultPlan PlanVault(const FVaultContext& C)
{
    FVaultPlan Plan;
    for(float Value : {C.NormalSpeed,C.TangentSpeed,C.NormalAccel,C.TangentAccel,
        C.Alignment,C.SinceTurn,C.Distance,C.Height,C.Depth,C.LeftRoom,C.RightRoom,
        C.Beyond,C.Headroom,C.LandingDrop,C.Load,C.Wetness,C.Grip,C.Stability,
        C.SurfaceSpeed,C.LandingGrip,C.Fatigue,C.Recovery,C.LoadedFoot,C.TangentIntent,
        C.ForwardIntent,C.RecentPlan})
        if(!FMath::IsFinite(Value))return Plan;

    const float Load=FMath::Clamp(C.Load,0.f,1.f);
    const float Wet=FMath::Clamp(C.Wetness,0.f,1.f);
    const float Traction=FMath::Clamp(C.Grip,0.f,1.f)*(1.f-.42f*Wet);
    const float Unsteady=FMath::SmoothStep(3.f,68.f,FMath::Abs(C.SurfaceSpeed));
    const float Support=FMath::Min(Traction,C.Stability)*(1.f-.72f*Unsteady);
    const bool Broad=C.Depth>76.f;
    if(C.Height<45.f || C.Height>130.f || C.Depth<10.f ||
       C.Distance<27.9f || C.Distance>85.f || C.Alignment<.61f ||
       C.NormalSpeed< -35.f || Support<.34f || C.Stability<.45f ||
       C.Headroom<(Broad?176.f:100.f) || C.LandingGrip<.3f ||
       FMath::Min(C.LeftRoom,C.RightRoom)<28.f ||
       (!Broad && (C.Beyond<45.f || FMath::Abs(C.LandingDrop)>36.f)))
        return Plan;

    // Forecast momentum at hand placement. If Nell is still redirecting,
    // allow for lateral drift before committing either shoulder to the rail.
    const float ForwardSpeed=C.NormalSpeed+.115f*FMath::Clamp(C.NormalAccel,-1500.f,1200.f);
    const float Across=C.TangentSpeed+.115f*FMath::Clamp(C.TangentAccel,-1200.f,1200.f);
    const float Drift=Across*.115f;
    const float Left=C.LeftRoom+FMath::Min(Drift,0.f);
    const float Right=C.RightRoom-FMath::Max(Drift,0.f);
    const bool UseLeft=C.LeftFree && Left>=32.f;
    const bool UseRight=C.RightFree && Right>=32.f;
    if((!UseLeft && !UseRight) || FMath::Min(Left,Right)<28.f ||
       FMath::Abs(Across)>FMath::Max(130.f,ForwardSpeed))return Plan;

    const float Settled=FMath::SmoothStep(.04f,.29f,C.SinceTurn);
    const float Fatigue=FMath::Clamp(C.Fatigue,0.f,1.f);
    const float Recovery=FMath::Clamp(C.Recovery,0.f,1.f);
    const float Intent=FMath::Clamp(C.TangentIntent,-1.f,1.f);
    const float Foot=FMath::Clamp(C.LoadedFoot,-1.f,1.f);
    const float Square=FMath::SmoothStep(.61f,.96f,C.Alignment)*
        (1.f-FMath::SmoothStep(.17f,.86f,FMath::Abs(Across)/FMath::Max(150.f,ForwardSpeed)));
    const float Rise=FMath::SmoothStep(95.f,130.f,C.Height);
    const float Settle=FMath::Max(.65f*Fatigue,Recovery);
    const float FollowThrough=FMath::Clamp(C.ForwardIntent,0.f,1.f);
    const float Lateral=FMath::Clamp(Across/175.f+.8f*Intent,-1.f,1.f);
    const float BaseTime=1.f+.18f*(1-Support)+.12f*(1-Settled)+.10f*(1-Square)+.1f*Rise+.18f*Settle;

    // A late plant leaves less space for the dipping support step.
    // A very early request spends some approach speed reaching the lip.
    const float Room=FMath::SmoothStep(30.f,53.f,C.Distance)*
        (1.f-.34f*FMath::SmoothStep(72.f,85.f,C.Distance));
    const float Landing=FMath::Clamp(C.LandingGrip,0.f,1.f)*
        (1.f-.34f*FMath::SmoothStep(4.f,36.f,FMath::Abs(C.LandingDrop)));
    const float Carry=FMath::SmoothStep(155.f,523.f,ForwardSpeed)*Square*
        (.25f+.75f*Settled)*Room*(1.f-.19f*Load)*(1.f-.42f*Rise)*Support*
        Landing*(1.f-.65f*Settle);
    const float Drive=Broad?0.f:FMath::Min(Carry*(.4f+.6f*FollowThrough),(C.Beyond-45.f)/105.f);
    const bool Quick=!Broad && Drive>.48f && C.Height>=65.f && C.Height<=110.f &&
        Support>=.68f && Settled>.55f;

    // Only safe edges enter the ranking. Compare the cost of changing
    // supports on entry, carrying the body across, and braking on exit.
    // A short-lived preference keeps neighboring approach samples stable.
    const float SwitchCost=.065f*(1-FMath::SmoothStep(.04f,.26f,C.RecentPlan));
    auto Offer=[&](EVaultMove Move,bool LeftHand,float Reach,float Transfer,
                   float Preparation,float Crossing,float Exit)
    {
        ++Plan.Alternatives;
        const bool Changed=C.LastMove!=EVaultMove::Refuse &&
            (Move!=C.LastMove || (Move!=EVaultMove::Tuck && LeftHand!=C.LastLeftHand));
        const float Cost=Preparation+Crossing+Exit+(Changed?SwitchCost:0.f);
        const float Score=1.f/(1.f+Cost);
        if(Score<=Plan.Score)return;
        Plan.Move=Move;
        Plan.LeftHand=LeftHand;
        Plan.Score=Score;
        Plan.Drive=Reach;
        Plan.DurationScale=BaseTime+.045f*Transfer+(Broad?0.f:.09f*(1-Landing));
    };

    // Strict comparison preserves this order on exact ties. Each hand
    // has its own support-change cost and opposite-side sweep envelope.
    const bool Choice=UseLeft && UseRight;
    const bool SweepLane=C.AllowSweep && (Left>=75.f || Right>=75.f);
    const bool Vary=Choice && C.FreeSweeps>=SinglePassesBeforeTuck;
    for(bool LeftHand : {true,false})
    {
        if(!(LeftHand?UseLeft:UseRight))continue;
        const float Sign=LeftHand?1.f:-1.f;
        const float Transfer=FMath::Max(0.f,Sign*Foot);
        const float Counter=FMath::Max(0.f,-Sign*Lateral);
        // A neutral two-free-hand approach favours the left. A definite
        // turn, the loaded foot and room on the far side can reverse it.
        const float Preference=Choice && !LeftHand?
            .092f*(1-FMath::SmoothStep(.04f,.28f,FMath::Abs(Lateral))):0.f;
        const float Prepare=.085f*Transfer+.14f*Counter+Preference;
        if(Broad)
        {
            Offer(EVaultMove::Mantle,LeftHand,0.f,Transfer,Prepare,
                .18f*Rise+.12f*Load,.08f*(1-Support));
            continue;
        }
        if(C.Depth>=24.f && C.Headroom>=128.f)
        {
            // A deliberate step trades momentum for a longer support.
            const float StepDrive=FMath::Min(.48f,Drive);
            Offer(EVaultMove::Step,LeftHand,StepDrive,Transfer,Prepare,
                .08f+.06f*Rise,.45f*Drive*Drive+.3f*(Drive-StepDrive));
        }
        const float Lane=LeftHand?Right:Left;
        if(C.AllowSweep && Quick && Lane>=75.f)
        {
            const float Margin=1-FMath::SmoothStep(75.f,110.f,Lane);
            Offer(EVaultMove::Sweep,LeftHand,Drive,Transfer,
                Prepare+.12f*(1-Settled),.16f+.16f*Margin+.14f*(1-Support)+.1f*Load,
                .24f*(1-Landing)+.26f*(1-FollowThrough));
        }
    }
    if(C.AllowTuck && Quick && UseLeft && UseRight && FMath::Min(Left,Right)>=40.f &&
       Square>.75f && C.Depth>=24.f && C.Height>=78.f)
        Offer(EVaultMove::Tuck,false,Drive,0.f,
            .2f*(1-Square)+.25f*FMath::Abs(Lateral)+(SweepLane && !Vary?.24f:0.f),
            .09f+.18f*Load+.16f*Settle,
            .24f*(1-Landing)+.26f*(1-FollowThrough));
    return Plan;
}
}
