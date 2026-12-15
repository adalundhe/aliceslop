#pragma once
#include "CoreMinimal.h"

namespace Orra
{
// Unequally spaced poses in normalized support time. Monotone cubic
// interpolation passes through each key without overtravel at a hold.
struct FMotionMark { float Time, Level; };
template<SIZE_T Count>
inline float Phrase(float U,const FMotionMark (&Marks)[Count])
{
    static_assert(Count>=2);
    if(U<=Marks[0].Time)return Marks[0].Level;
    if(U>=Marks[Count-1].Time)return Marks[Count-1].Level;
    SIZE_T I=0;
    while(I+1<Count-1 && U>Marks[I+1].Time)++I;
    auto Slope=[&](SIZE_T K){
        return (Marks[K+1].Level-Marks[K].Level)/(Marks[K+1].Time-Marks[K].Time);
    };
    auto Rate=[&](SIZE_T K){
        if(!K || K==Count-1)return 0.f;
        const float A=Slope(K-1),B=Slope(K);
        return A*B>0?2*A*B/(A+B):0.f;
    };
    const float Width=Marks[I+1].Time-Marks[I].Time;
    const float T=(U-Marks[I].Time)/Width;
    return FMath::CubicInterp(Marks[I].Level,Width*Rate(I),Marks[I+1].Level,Width*Rate(I+1),T);
}

// Keyed shoulder swing for the walk and run, +1 forward. Each arm travels
// with the opposite boot. The left boot runs on the gait phase and the
// right half a cycle later, so the left arm takes the right boot's clock.
// The shoulder crests as that boot arrives and is furthest back at its own
// side's contact. The elbow and hand arrive later. See Nell-Movement.md.
struct FArmSwing
{
    float Shoulder, Fore, Hand;
    FArmSwing(float GaitPhase,bool LeftArm)
    {
        const float Cycle=GaitPhase+(LeftArm?PI:0.f);
        const auto SweepAt=[Cycle](float Offset)
        {
            const float Turns=(Cycle+Offset)/(2.f*PI);
            return Phrase(Turns-FMath::FloorToFloat(Turns),{{0,-1},{.15f,-.7f},{.276f,.06f},
                {.43f,.87f},{.50f,1},{.657f,.56f},{.76f,-.12f},{.91f,-.87f},{1,-1}});
        };
        Shoulder=SweepAt(-.5f*PI+.12f);
        Fore=SweepAt(-.5f*PI-.17f);
        Hand=SweepAt(-.5f*PI-.38f);
    }
};

// A fast one-foot departure becomes a two-foot reach. Keep the leading
// knee up while the other catches it, then unfold at the knees. Feet
// sweep back towards the body before contact on a solid landing.
struct FDashFlight
{
    float Fold=0, Reach=0, Receive=0;
    FDashFlight(bool Active,float Flight,float Recovery)
    {
        if(!Active)return;
        if(Flight>=0)
        {
            Fold=Phrase(Flight,{{0,0},{.12f,.15f},{.43f,1},{.58f,.96f},{.8f,.61f},{1,0}});
            Reach=Phrase(Flight,{{.49f,0},{.63f,.35f},{.79f,1},{.85f,.94f},{1,0}});
            Receive=Phrase(Flight,{{.69f,0},{.88f,.27f},{1,.77f}});
        }
        else if(Recovery>=0)
            Receive=Phrase(Recovery,{{0,.77f},{.11f,1},{.26f,.43f},{.50f,0}});
    }
    void Boot(float Phase,bool Lead,float& X,float& Up) const
    {
        // Keep the outbound stride readable. The front thigh drives up
        // while the pushing foot stays behind the pelvis. Lift the rear
        // heel before bringing it through, then compress both shins.
        X=Lead?Phrase(Phase,{{0,21},{.20f,47},{.29f,44},{.47f,22},{.54f,24},{.79f,64},{.85f,63},{.96f,44},{1,31},{1.06f,4}}):
            Phrase(Phase,{{0,-19},{.165f,-43},{.265f,-30},{.365f,-10},{.475f,14},{.53f,21},{.80f,61},{.85f,60},{.96f,38},{1,24},{1.06f,-3}});
        Up=Lead?Phrase(Phase,{{0,27},{.19f,47},{.315f,51},{.45f,54},{.54f,54},{.78f,37},{.875f,21},{1,0}}):
            Phrase(Phase,{{0,0},{.16f,23},{.31f,34},{.48f,52},{.54f,53},{.78f,36},{.875f,21},{1,0}});
    }
};

// From the low point of the plié to the first grounded frame. Flight
// time is measured from velocity and gravity, independent of camera fps.
struct FJumpPhrase
{
    float Gather=0, Hinge=0, Sweep=0, Ankle=0, Finish=0, Suspend=0, Open=0, Absorb=0, Settle=0;
    // Wrist gathers toward the waist before the chest opens. The
    // values at lift-off and touchdown agree across all three branches.
    float FoldArm=0, DriveArm=0, Curl=0, GatherKnee=0, Receive=0;
    FJumpPhrase(float Support,float Flight,float Recovery)
    {
        if(Support>=0)
        {
            Gather=Phrase(Support,{{0,0},{.16f,.09f},{.455f,.81f},{.595f,1},{.72f,.82f},{.92f,.12f},{1,0}});
            Hinge=Phrase(Support,{{0,0},{.24f,.4f},{.54f,1},{.84f,.16f},{.96f,0}});
            Sweep=Phrase(Support,{{0,0},{.27f,.36f},{.445f,1},{.6f,.56f},{.775f,0}});
            FoldArm=Phrase(Support,{{0,0},{.18f,.27f},{.415f,.74f},{.625f,1},{.84f,.92f},{1,.72f}});
            DriveArm=Phrase(Support,{{.48f,0},{.67f,.18f},{.87f,.76f},{1,.96f}});
            Curl=Phrase(Support,{{0,0},{.33f,.46f},{.56f,1},{.73f,.66f},{.94f,0}});
            Ankle=Phrase(Support,{{.685f,0},{.865f,.32f},{1,1}});
            Finish=Phrase(Support,{{.52f,0},{.805f,.5f},{1,1}});
        }
        else if(Flight>=0)
        {
            FoldArm=Phrase(Flight,{{0,.72f},{.18f,.52f},{.45f,.66f},{.69f,.51f},{1,.31f}});
            DriveArm=Phrase(Flight,{{0,.96f},{.11f,1},{.41f,.74f},{.72f,.35f},{1,.17f}});
            GatherKnee=Phrase(Flight,{{0,0},{.2f,.44f},{.43f,1},{.56f,.91f},{.87f,0}});
            Curl=.47f*GatherKnee+Phrase(Flight,{{.7f,0},{1,.24f}});
            Receive=Phrase(Flight,{{.61f,0},{.86f,.58f},{1,.73f}});
            Ankle=Phrase(Flight,{{0,1},{.09f,.77f},{.255f,0}});
            Finish=Phrase(Flight,{{0,1},{.14f,.91f},{.46f,0}});
            Suspend=Phrase(Flight,{{0,0},{.2f,.5f},{.46f,1},{.6f,.93f},{.88f,.22f},{1,0}});
            Open=Phrase(Flight,{{.36f,0},{.68f,.75f},{.825f,1},{1,0}});
        }
        else if(Recovery>=0)
        {
            FoldArm=Phrase(Recovery,{{0,.31f},{.27f,.69f},{.55f,.38f},{1,0}});
            DriveArm=Phrase(Recovery,{{0,.17f},{.33f,.29f},{.62f,.12f},{1,0}});
            Curl=Phrase(Recovery,{{0,.24f},{.285f,.78f},{.55f,.44f},{1,0}});
            Receive=Phrase(Recovery,{{0,.73f},{.24f,1},{.5f,.43f},{.94f,0}});
            Absorb=Phrase(Recovery,{{0,0},{.08f,.4f},{.275f,1},{.42f,.91f},{.75f,.23f},{.97f,0}});
            Settle=Phrase(Recovery,{{0,0},{.22f,.58f},{.365f,1},{.76f,.28f},{1,0}});
        }
    }
};

// Directional weight transfer. Inputs are the horizontal direction in
// Nell's facing frame, attenuated at low speed. The paired vertical jump
// has no lateral or fore/aft impulse. No heading bins on diagonal travel.
struct FJumpTravel
{
    float Forward=0, Back=0, Side=0, Drive=0, Fan=0, Reverse=0, Collect=0;
    float Pitch=0, Bank=0, Twist=0, OffsetX=0, OffsetY=0;
    float Together=0;
    FJumpTravel(float X,float Y,float SpeedMix,float Lead,float Support,float Flight,float Recovery,float FromRest=0.f)
    {
        if(Support<0 && Flight<0 && Recovery<0)return;
        const float Effort=.68f+.32f*SpeedMix;
        Together=FromRest;
        Forward=FMath::Max(0.f,X)*Effort;
        Back=FMath::Max(0.f,-X)*Effort;
        Side=Y*Effort;
        // Drive the opposite arm through toe-off. Release the shoulders
        // later than the hips. Open to check rotation before receiving.
        float Load=0,Receive=0;
        if(Support>=0)
        {
            Load=Phrase(Support,{{0,0},{.29f,.53f},{.56f,1},{.86f,.31f},{1,0}});
            Drive=Phrase(Support,{{.28f,0},{.64f,.36f},{.88f,.87f},{1,1}});
            Reverse=Phrase(Support,{{0,0},{.32f,.86f},{.53f,1},{.76f,.16f},{1,-.87f}});
            Fan=Phrase(Support,{{.29f,0},{.70f,.25f},{1,.69f}});
        }
        else if(Flight>=0)
        {
            Drive=Phrase(Flight,{{0,1},{.19f,.96f},{.43f,.72f},{.71f,.13f},{.89f,-.08f},{1,0}});
            Reverse=Phrase(Flight,{{0,-.87f},{.14f,-1},{.42f,-.58f},{.72f,.33f},{1,.42f}});
            Fan=Phrase(Flight,{{0,.69f},{.27f,1},{.63f,.88f},{1,.34f}});
            Collect=Phrase(Flight,{{0,0},{.19f,.46f},{.51f,1},{.82f,.32f},{1,0}});
            Receive=Phrase(Flight,{{.51f,0},{.86f,.47f},{1,.67f}});
        }
        else
        {
            Reverse=Phrase(Recovery,{{0,.42f},{.21f,.67f},{.59f,.17f},{1,0}});
            Fan=Phrase(Recovery,{{0,.34f},{.18f,.39f},{.61f,0}});
            Receive=Phrase(Recovery,{{0,.67f},{.24f,1},{.69f,.12f},{1,0}});
        }
        // Rearward travel starts at the pelvis. The chest stays above it
        // and folds back over the knees as the boots reach behind.
        OffsetX=Forward*(1.5f*Load+2.4f*Drive+1.5f*Collect)-
            Back*(3.5f*Load+5.f*Drive+3.8f*Collect+1.9f*Receive);
        OffsetY=Side*(-3.7f*Load+3.4f*Drive+1.7f*Collect-2.4f*Receive);
        Pitch=-Forward*(2.5f*Load+10.f*Drive+5.f*Collect+5.f*Receive)
            +Back*(3.5f*Load+2.8f*Drive-4.3f*Collect-8.f*Receive);
        Bank=Side*(-4.f*Load+8.f*Drive+5.f*Collect-6.f*Receive);
        Pitch-=Together*(10.f*Load+5.f*Drive+4.f*Receive);
        Twist=Lead*(Forward*(1.f-Together)*(8.f*Drive+5.f*Collect-4.f*Receive)
            -Back*(6.f*Drive-3.f*Collect+4.f*Receive))+Side*(7.f*Load-10.f*Drive+5.f*Receive);
    }
    // SideSign +1 is Nell's left. The opposite arm drives a running
    // jump. In retreat both hands initially come forward, then sweep
    // down and apart. For side travel the outside arm opens farther.
    FRotator Arm(float SideSign,float Lead) const
    {
        const float Opposite=-SideSign*Lead;
        const float Lateral=FMath::Abs(Side);
        // Keep the runner's counter-swing close to the ribs. Both bent
        // arms rise together from rest and come down before the catch.
        const float Swing=Forward*FMath::Lerp((18*Opposite-2)*Drive-7*Collect,
            29.f*Drive-5.f*Collect,Together)
            +Back*(33*Reverse-(27+16*Opposite)*Drive-9*Collect)
            +Side*SideSign*(18*Drive+8*Collect)-Lateral*12*Drive;
        const float Spread=Forward*(5-4*Opposite*(1-Together))*Fan+Back*(16*Fan+5*Collect)+
            (25*Lateral-15*Side*SideSign)*Fan;
        return FRotator(Swing,SideSign*4.*Back*Reverse,SideSign*Spread);
    }
};

// Reversal uses the same world contact stations in the opposite order.
// Hold for over half of the cycle to leave time for load transfer.
inline float GripTrack(bool High,float Units,float& Lift)
{
    const float U=Units+(High?1.f:0.f);
    const float Anchor=2*FMath::FloorToFloat(U*.5f);
    const float T=U-Anchor;
    Lift=Phrase(T,{{0,0},{.12f,.24f},{.39f,1},{.58f,.88f},{.83f,.18f},{.94f,0}});
    return Anchor+2*Phrase(T,{{.055f,0},{.195f,.08f},{.47f,.52f},{.765f,.947f},{.934f,1}})-U;
}
}
