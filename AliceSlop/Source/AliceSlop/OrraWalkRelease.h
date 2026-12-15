#pragma once

namespace Orra
{
// A single footprint-to-footprint transfer in world space. The first
// eighth takes the load off the toe, the shin catches up under the hip
// at mid-swing, then the heel brakes into a stationary contact. Tangents
// are fractions of the full stride per swing, independent of frame rate.
struct FWalkRelease
{
    static constexpr float Segment(float U,float Start,float End,
                                   float A,float B,float InSlope,float OutSlope)
    {
        const float Duration=End-Start;
        const float T=(U-Start)/Duration;
        return A+(B-A)*T*T*(3.f-2.f*T)+Duration*T*(1.f-T)*(InSlope*(1.f-T)-OutSlope*T);
    }

    static constexpr float Travel(float U)
    {
        if(U<=0.f)return 0.f;
        if(U>=1.f)return 1.f;
        constexpr float Unloaded=.125f;
        constexpr float Gather=.078125f;
        if(U<Unloaded)return Segment(U,0.f,Unloaded,0.f,Gather,0.f,1.f);
        if(U<.5f)return Segment(U,Unloaded,.5f,Gather,.5f,1.f,1.5f);
        return Segment(U,.5f,1.f,.5f,1.f,1.5f,0.f);
    }

    static constexpr float Reach(float U,float Span,float TravelDuringSwing)
    {
        return (2.f*Span+TravelDuringSwing)*Travel(U)-Span-U*TravelDuringSwing;
    }
};
}
