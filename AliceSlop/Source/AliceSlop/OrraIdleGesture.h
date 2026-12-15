#pragma once
#include "CoreMinimal.h"
#include "Math/RandomStream.h"

// These are optional layers over the planted Night pose. Only sampled once
// per actor. Choosing a gesture never restarts a breath, expression or blink.
struct FOrraIdleGesture
{
    enum EKind : uint8 { None, Hair, Glove, Brush };
    EKind Kind=None, Previous=None;
    FRandomStream Draw{3741};
    float Wait=0, Age=0, Duration=1, Blend=0, Interrupt=0, Phase=0;
    FVector2f Look{};
    FVector Wrist{},Palm{},Tips{};
    bool Touch=false;

    static float Ease(float T)
    {
        T=FMath::Clamp(T,0.f,1.f);
        return T*T*T*(10.f+T*(6.f*T-15.f));
    }
    float Stroke()const{return Ease((Phase-.36f)/.30f);}
    bool Uses(int Index)const{return Blend>0 && Index==(Kind==Hair?1:0);}
    // Follow one of the Blender glove phrases at its authored rate.
    float GloveFrame()const{return FMath::Min(168.f,(Kind==Brush?78.f:1.f)+Age*24.f);}

    void Step(float Dt,bool Still,bool LeftFree,bool RightFree,bool Cut)
    {
        if(Cut || Kind!=Hair)Touch=false;
        if(Cut)
        {
            Kind=None; Interrupt=Age=Phase=Blend=0; Look=FVector2f::ZeroVector;
            Wait=Draw.FRandRange(3.4f,5.2f);
            return;
        }
        if(Kind==None)
        {
            if(!Still || (!LeftFree && !RightFree))
            {
                Wait=FMath::Max(Wait,3.5f);
                return;
            }
            Wait-=Dt;
            if(Wait>0)return;
            // Varied lengths of stillness. No immediate repeat, even when
            // one hand is occupied. The right hand reaches behind the clasp.
            EKind Options[3]; int Count=0;
            if(RightFree && Previous!=Hair)Options[Count++]=Hair;
            if(LeftFree && Previous!=Glove)Options[Count++]=Glove;
            if(LeftFree && Previous!=Brush)Options[Count++]=Brush;
            if(!Count || (Previous!=None && Draw.FRand()<.21f))
            {
                Previous=None;
                Wait=Draw.FRandRange(4.f,8.f);
                return;
            }
            Kind=Previous=(RightFree && Previous==None)?Hair:Options[Draw.RandRange(0,Count-1)];
            Duration=Kind==Hair?Draw.FRandRange(3.08f,3.45f):Kind==Brush?3.68f:6.96f;
            Age=Phase=Interrupt=0;
        }
        if(!Still || !(Kind==Hair?RightFree:LeftFree) || Interrupt>0)
            Interrupt+=Dt;
        else Age+=Dt;
        Phase=FMath::Min(Age/Duration,1.f);
        const float Release=1-Ease(Interrupt/.34f);
        const float Lift=Kind==Glove?.62f:Duration*.355f;
        Blend=Ease(Age/Lift)*Ease((Duration-Age)/Lift)*Release;
        const float LookEnd=Kind==Glove?3.4f:Duration-.22f;
        Look=(Kind==Hair?FVector2f(2.5f,-.8f):FVector2f(-2.f,-5.f))
            *(Ease(Age/.65f)*Ease((LookEnd-Age)/.8f)*Release);
        if(Phase>=1 || Interrupt>=.34f)
        {
            Kind=None; Blend=Interrupt=0; Look=FVector2f::ZeroVector;
            Wait=Draw.FRandRange(5.6f,11.8f);
        }
    }

    // Solve the shoulder and elbow in the current body's frame. The two
    // segment lengths and hinge plane come from the bind, never from a
    // translated wrist. The palm turns independently as the fingers pass
    // from the temple to the hair behind the ear.
    void Reach(const FVector& Skull,const FQuat& Head,const FVector& Socket,
               const FVector& Upper,const FVector& Lower,double Amount,
               FQuat& Arm,FQuat& Elbow,FQuat& Hand)
    {
        const double T=Stroke();
        const FVector Goal=Skull+Head.RotateVector(FVector(10.-8.*T,13.7+.85*T,-6.+2.8*FMath::Sin(PI*T)));
        const FVector Aim=(Goal-Socket).GetSafeNormal();
        const double A=Upper.Size(),B=Lower.Size();
        const double D=FMath::Clamp((Goal-Socket).Size(),FMath::Abs(A-B)+.5,A+B-.5);
        const double Along=(D*D+A*A-B*B)/(2.*D);
        const FVector Pole=FVector::VectorPlaneProject(FVector(.42,.76,-1.),Aim).GetSafeNormal();
        const FVector Humerus=Aim*Along+Pole*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
        const FVector Radius=Aim*D-Humerus;
        const FVector Hinge=(Humerus^Radius).GetSafeNormal();
        const FVector Axis=(Upper^Lower).GetSafeNormal();
        auto Basis=[](FVector X,FVector Z){return FRotationMatrix::MakeFromXZ(X,Z).ToQuat();};
        const FQuat U=Basis(Humerus,Hinge)*Basis(Upper,Axis).Inverse();
        const FQuat F=Basis(Radius,Hinge)*Basis(Lower,Axis).Inverse();
        const FVector AlongHand=Head.RotateVector(FVector(-.54-.21*T,-.20,.84));
        const FQuat P=Basis(AlongHand,Head.RotateVector(FVector(0,-1,0)))*
            Basis(FVector(3.71,-.24,-8.28),FVector(0,-1,0)).Inverse();
        const double W=Blend*Amount;
        Arm=FQuat::Slerp(Arm,U,W);
        Elbow=FQuat::Slerp(Elbow,U.Inverse()*F,W);
        Hand=FQuat::Slerp(Hand,F.Inverse()*P,W);
    }
};
