#pragma once
#include "OrraSim.h"
#include "OrraResponse.h"

namespace Orra
{
// Rendering state only. Pressure and physical recovery are independent:
// acquiring a subject cannot refill her breath, and stopping cannot cancel it.
struct FPresence
{
    FResponse Attention;
    int32 Subject=INDEX_NONE;
    float Vigilance=0, Linger=0;
    bool Engaged=false;

    void Step(const FOrraSim& S,float Dt,bool Cut)
    {
        if(Cut)*this=FPresence{};
        else if(Dt<=0)return;
        const auto& N=S.Nell;
        int32 Next=INDEX_NONE;
        double Best=0;
        bool Direct=false;
        for(int32 I=0;I<S.Enemies.Num();++I)
        {
            const auto& Actor=S.Enemies[I];
            if(!Actor.Visible || !Actor.Present || Actor.HP<=0 || Actor.State==EAct::Dead)continue;
            const bool Focused=S.Target==I;
            // Alert stays true for the idle rehearsal partner even in an empty yard.
            const bool Addressing=Actor.State==EAct::Wind || Actor.State==EAct::Swing;
            const bool Responding=Addressing || Actor.State==EAct::Seek || Actor.State==EAct::Recover;
            if(!Focused && !(Actor.Active && Actor.Alert && Responding))continue;
            const FVector Delta=Actor.Pos-N.Pos;
            const double Distance=Delta.Size();
            if(!Focused && (Distance>890 || FMath::Abs(Delta.Z)>230))continue;
            // A lock wins. Otherwise avoid changing subjects every time two
            // moving actors pass one another at about the same distance.
            const double Score=Focused?10.:(Addressing?2.:1.)+.24*(I==Subject)-Distance/1100.;
            if(Score<=Best || !S.Clear(N.Pos+FVector(0,0,145),Actor.Pos+FVector(0,0,138)))continue;
            Next=I; Best=Score; Direct=Addressing;
        }
        Subject=Next;
        const bool Busy=N.Block || S.Parry>0 || S.Strike>0 || S.Stun>0 || S.HurtFlash>.05f;
        const bool Now=Busy || Next!=INDEX_NONE;
        Linger=Now?1.3f:FMath::Max(0.f,Linger-Dt);
        Engaged=Linger>0;
        const float Urgency=Direct || Busy?1.f:Next!=INDEX_NONE?(Next==S.Target?.78f:.69f):
            .58f*FMath::SmoothStep(0.f,1.3f,Linger);
        if(Cut)Attention.Reset(Urgency);
        Vigilance=FMath::Clamp(Attention.Step(Urgency,Urgency>Vigilance?14.f:5.f,Dt),0.f,1.f);
    }

    static float Demand(const FOrraSim& S)
    {
        const auto& N=S.Nell;
        const float Speed=float(N.Vel.Size2D());
        // Vertical / constrained movement can leave the horizontal capsule
        // nearly still. Keep its cost on the same clock as breathing.
        using Motion=FOrraSim::ETraverse;
        float Load=0.f;
        switch(S.Traverse)
        {
        case Motion::Climb: case Motion::Vault: Load=.94f; break;
        case Motion::Mount: case Motion::Dismount: case Motion::Catch: Load=.68f; break;
        case Motion::Ladder: Load=.32f+.51f*FMath::SmoothStep(5.f,96.f,FMath::Abs(S.RailSpeed)); break;
        case Motion::Hang: Load=.47f+.25f*FMath::SmoothStep(5.f,85.f,FMath::Abs(S.SlideSpeed)); break;
        case Motion::Descend: Load=.57f; break;
        default: break;
        }
        if(N.Swimming)Load=FMath::Max(Load,.48f);
        else if(!N.Grounded || S.SpringTime>0 || S.Landing>0)Load=FMath::Max(Load,.62f);
        if(S.HookLeft>0 || S.Mantle || S.Dash>0)Load=FMath::Max(Load,.77f);
        const float Running=.82f*Speed/660.f;
        const float Fatigue=.22f*S.Effort.Breath+.16f*S.Effort.Imbalance();
        return FMath::Clamp(FMath::Max(Running,Load)+Fatigue+(S.Strike>0?.45f:0.f),0.f,1.f);
    }
    static float Recovery(float Winded) { return FMath::SmoothStep(.225f,.75f,Winded); }
};
}
