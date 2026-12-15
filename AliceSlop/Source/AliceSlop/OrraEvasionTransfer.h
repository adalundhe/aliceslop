#pragma once

#include <cmath>

namespace Orra
{
struct FEvasionTransfer
{
    float Off,Down,Fraction,Lift;
};

// Both clocks are fractions of the committed step duration. Travel
// integrates the horizontal speed of the supporting leg. It is linear
// from the last toe leaving the deck to the first toe meeting it again.
struct FShortBound
{
    static constexpr float Release=.335f, Catch=.71f;
    static constexpr float Open=.09f, Gather=.89f;
    static constexpr float Load=.15f, Absorb=.82f;
    // The pelvis reaches its lowest point later than the trunk keys load.
    // It can only fall as fast as gravity. Stand is the crouch left when
    // the action ends, in cm. The rise to standing belongs to the settle
    // that follows, and at full height the spread boots are out of reach.
    static constexpr float Low=.245f, Stand=12.f;

    // Centimetres relative to the moving root. Take up its velocity
    // exactly at toe-off and again at first contact. The drop before the
    // push and the rise after the catch are a fall and an arrest at no more
    // than gravity, so neither can outrun a planted boot.
    static float Compression(float T,float Seconds,float Gravity,float FabricLoad)
    {
        const float Speed=.5f*Gravity*Seconds*(Catch-Release);
        const float Reach=5.3f+1.15f*FabricLoad;
        const float Push=.5f*Speed*Seconds*(Release-Low);
        const float Sink=(2.f/3.f)*Speed*Seconds*(Absorb-Catch);
        auto Fall=[](float U){return U<.5f?2.f*U*U:1.f-2.f*(1.f-U)*(1.f-U);};
        if(T<Low)return -(Reach+Push)*Fall(T/Low);
        if(T<Release)
        {
            const float U=(T-Low)/(Release-Low);
            return -Reach-Push*(1.f-U*U);
        }
        if(T<Catch)return -Reach;
        if(T<Absorb)
        {
            const float U=(T-Catch)/(Absorb-Catch);
            return -Reach-Sink*U*(1.5f-.5f*U*U);
        }
        return -(Stand+(Reach+Sink-Stand)*(1.f-Fall((T-Absorb)/(1.f-Absorb))));
    }

    static double Travel(double Phase)
    {
        constexpr double Start=.072, End=.905;
        constexpr double Push=Release-Start, Brake=End-Catch;
        constexpr double Area=.5*(Push+Brake)+(Catch-Release);
        auto Integral=[](double U){return U*U*U*(1.-.5*U);};
        if(Phase<=Start)return 0.;
        if(Phase>=End)return 1.;
        if(Phase<Release)return Push*Integral((Phase-Start)/Push)/Area;
        if(Phase>Catch)return 1.-Brake*Integral((End-Phase)/Brake)/Area;
        return (.5*Push+Phase-Release)/Area;
    }

    // Delay the lead's reach and gather the rear leg early. A symmetric
    // pair of smoothsteps spreads the boots too far at mid-flight.
    static float Sweep(float U,bool First)
    {
        const float Bell=4.f*U*(1.f-U);
        return U*U*(3.f-2.f*U)+(First?-.136f:.136f)*Bell*Bell;
    }
};

// Use the facing and travel committed at the start of the evasion.
// The rig marks the left boot +1. Actor right has a positive side dot.
struct FEvasionLane
{
    float Fore,Side;

    template<class TVector>
    static FEvasionLane Project(const TVector& Travel,const TVector& Forward,const TVector& Right)
    {
        return {float(Travel|Forward),float(Travel|Right)};
    }

    bool Lateral() const {return std::abs(Side)>.20f;}
    float Lead() const {return Lateral()?(Side<0?1.f:-1.f):(Fore>=0?1.f:-1.f);}

    // One swing interval per world target. The lateral dash repeats a
    // leading and gathering pair to keep each leg in its own lane.
    FEvasionTransfer Transfer(bool Rolling,bool Burst,bool First,float Phase) const
    {
        if(Rolling)
            return First?FEvasionTransfer{.09f,.758f,1,7}:FEvasionTransfer{.17f,.826f,1,10};
        if(!Burst)
            return First?FEvasionTransfer{FShortBound::Open,FShortBound::Catch,1,9}:
                FEvasionTransfer{FShortBound::Release,FShortBound::Gather,1,12};
        if(Lateral())
        {
            if(First)return Phase<.515f?FEvasionTransfer{.048f,.39f,.435f,9}:FEvasionTransfer{.515f,.802f,1,7};
            return Phase<.628f?FEvasionTransfer{.19f,.493f,.49f,7}:FEvasionTransfer{.628f,.944f,1,9};
        }
        // Let the loaded boot release as the pelvis passes over it.
        // Waiting through the entire second drive traps it behind the hip.
        if(First)return Phase<.475f?FEvasionTransfer{.043f,.389f,.45f,11}:FEvasionTransfer{.475f,.93f,1,8};
        return {.197f,.766f,1,14};
    }
};
}
