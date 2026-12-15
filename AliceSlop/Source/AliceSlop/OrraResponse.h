#pragma once
#include "CoreMinimal.h"

namespace Orra
{
// Exact critically damped response over a frame. Keep velocity through
// changes of intent so a reversal first has to arrest the previous motion.
struct FResponse
{
    float Value=0, Rate=0;
    void Reset(float X) { Value=X; Rate=0; }
    float Step(float Target,float Omega,float Dt)
    {
        if(Dt<=0) return Value;
        const float X=Value-Target, C=Rate+Omega*X, Decay=FMath::Exp(-Omega*Dt);
        Rate=(Rate-Omega*C*Dt)*Decay;
        Value=Target+(X+C*Dt)*Decay;
        return Value;
    }
    float TurnTo(float Target,float Omega,float MaxSpeed,float Dt)
    {
        // Bound the closing speed at large angles, e.g. reversing the stick.
        // Re-evaluate at short intervals when the render rate drops.
        const int Count=FMath::Clamp(FMath::CeilToInt(Dt*120.f),1,24);
        for(int k=0;k<Count;k++)
        {
            const float Gap=FRotator::NormalizeAxis(Target-Value);
            const float Limit=2*MaxSpeed/Omega;
            Step(Value+FMath::Clamp(Gap,-Limit,Limit),Omega,Dt/Count);
            Value=FRotator::NormalizeAxis(Value);
        }
        return Value;
    }
};
struct FSwing
{
    FResponse Pitch,Yaw,Roll;
    FQuat Step(FQuat Target,float Omega,float Dt,bool Reset)
    {
        // The arm lives in its parent's frame. Stay on the short arc even
        // when the rotation crosses a pole in the Euler representation.
        Target.Normalize();
        if(Reset)
        {
            Basis=Target;
            Pitch.Reset(0); Yaw.Reset(0); Roll.Reset(0);
        }
        if(Dt<=0) return Basis;
        FQuat Delta=Target*Basis.Inverse();
        if(Delta.W<0) Delta=Delta*-1.;
        const FVector Arc=Delta.ToRotationVector();
        Pitch.Value=Yaw.Value=Roll.Value=0;
        const FVector Advance(Pitch.Step(Arc.X,Omega,Dt),Yaw.Step(Arc.Y,Omega,Dt),Roll.Step(Arc.Z,Omega,Dt));
        Basis=(FQuat::MakeFromRotationVector(Advance)*Basis).GetNormalized();
        return Basis;
    }
    FQuat Basis=FQuat::Identity;
};
// Exact under-damped response over a frame for a target held through it. A
// carried part that arrives late, passes its line and settles, where
// FResponse arrives without passing. Damping is the ratio, below one.
struct FSpring
{
    float Value=0, Rate=0;
    void Reset(float X=0.f) { Value=X; Rate=0; }
    float Step(float Target,float Omega,float Damping,float Dt)
    {
        if(Dt<=0) return Value;
        const float Ratio=FMath::Clamp(Damping,.05f,.98f);
        const float Decay=Ratio*Omega, Beat=Omega*FMath::Sqrt(1.f-Ratio*Ratio);
        const float X=Value-Target, Fade=FMath::Exp(-Decay*Dt);
        const float C=FMath::Cos(Beat*Dt), Sn=FMath::Sin(Beat*Dt);
        const float Carry=(Rate+Decay*X)/Beat;
        Value=Target+Fade*(X*C+Carry*Sn);
        Rate=Fade*(Rate*C-(Decay*Rate+Omega*Omega*X)/Beat*Sn);
        return Value;
    }
};
struct FPerformance
{
    FResponse Facing,Rest,Yoke,Brace,Crouch,Weight,Focus;
    // Rises when a walk from rest is requested, before the root has moved.
    // LeaveSide keeps the boot that stepped first, +1 left and -1 right.
    FResponse Leave;
    float LeaveSide=0.f;
    float Supported=0.f;
    // The pelvis's velocity at the last pose and the waist's place over the
    // root on the two poses before this one. The column answers the change.
    FVector ShoveFrom=FVector::ZeroVector, WaistWas=FVector::ZeroVector, WaistBefore=FVector::ZeroVector;
    bool ShoveReady=false;
    double TakeoffFit=0., LastDeck=0., LastSoleFit=0.;
    FVector GripCentre=FVector::ZeroVector;
    FRotator GripChest=FRotator::ZeroRotator;
    // Actions can change on a single simulation tick. Keep the pelvis and
    // yoke continuous while the two authored poses exchange support.
    void Transfer(float Target,bool Free,bool Cut,float Dt)
    {
        if(Cut)
        {
            Supported=Target;
            Yoke.Reset(Target);
            return;
        }
        if(Dt<=0.f)return;
        Supported=FMath::Clamp(Target,Supported-9.f*Dt,Supported+6.f*Dt);
        Yoke.Step(Target,Free?(Target>Yoke.Value?19.f:13.f):26.f,Dt);
    }
    FResponse Propulsion,SideLoad,SpineYaw,SpinePitch,SpineRoll,Attention,Exertion;
    FResponse Translation[3];
    FSwing Upper[2],Forearm[2],Wrist[2];
    // The drive on the body as each arm last felt it. The arm answers the
    // difference, so it trails a push and swings through once when it ends.
    FResponse ArmFore[2],ArmSide[2];
    struct FArmFrame
    {
        FQuat Upper=FQuat::Identity,Elbow=FQuat::Identity,Palm=FQuat::Identity;
    };
    FArmFrame VisibleArm[2];
    void Reset(float Heading,float Pace,bool Blocking,bool Sneaking)
    {
        *this=FPerformance{};
        Facing.Reset(Heading);
        Rest.Reset(1-Pace);
        Brace.Reset(Blocking?1.f:0.f);
        Crouch.Reset(Sneaking?1.f:0.f);
    }
};
}
