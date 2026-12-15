#pragma once
#include "CoreMinimal.h"
#include "OrraGroundStep.h"
#include "OrraMovementScore.h"

namespace Orra
{
// A spherical proximal joint can turn the bone about its shaft. An elbow
// flexes while the radioulnar pivot carries pronation. A flexed knee
// permits more axial rotation than an extended one. Factor longitudinal
// rotation out of the end joint without moving the solved contact point.
inline void DistributeTwist(bool Arm,const FVector& Upper,const FVector& Lower,
                             FQuat& Bend,FQuat& End,double Weight)
{
    const FVector Axis=Lower.GetSafeNormal();
    if(Weight<=0. || Axis.IsNearlyZero())return;
    const double Angle=FMath::Acos(FMath::Clamp(Upper.GetSafeNormal()|Bend.RotateVector(Axis),-1.,1.));
    const double Arc=Arm?1.30:FMath::Lerp(.035,.23,FMath::SmoothStep(.08,1.12,Angle));
    const double D=Axis|FVector(End.X,End.Y,End.Z);
    // Fade close to the half-turn ambiguity rather than switching the
    // twist direction discontinuously when a rolling limb passes it.
    const double Signed=2.*FMath::Atan2(D*(End.W<0.?-1.:1.),FMath::Abs(End.W));
    const double Take=Weight*FMath::SmoothStep(.01,.30,FMath::Abs(End.W))*
        Arc*FMath::Tanh(Signed*(Arm?.94:.56)/Arc);
    const FQuat Turn(Axis,Take);
    Bend=(Bend*Turn).GetNormalized();
    End=(Turn.Inverse()*End).GetNormalized();
}
}

namespace Orra
{
inline constexpr double YardHipHeight=86.;
inline constexpr double YardHalfSeat=8.8;

// Radians per cm of travel. At walking speed the two contact intervals
// overlap slightly. Shorter crouched steps keep that overlap.
inline float StrideRate(float Speed,float Crouch)
{
    return FMath::Lerp(.047f+.015f*Crouch,.028f,FMath::SmoothStep(170.f,370.f,Speed));
}

// Local velocity before toe-off and then through flight. The feet keep
// the launch impulse while the release finishes, then follow air steering.
struct FYardLeap
{
    float Along, Across, Reach, Lead, Long;
    FYardLeap(const FVector& Travel)
    {
        const float Speed=float(Travel.Size2D());
        const FVector Direction=Travel.GetSafeNormal2D();
        Reach=FMath::SmoothStep(12.f,115.f,Speed);
        Long=FMath::SmoothStep(115.f,480.f,Speed);
        Along=float(Direction.X)*Reach;
        Across=float(Direction.Y)*Reach;
        Lead=JumpLead(Across);
    }

    // A wall approach must still leave clearance for the grip and brace.
    FVector WallFoot(float Boot,float Phase,float Open) const
    {
        const float Leading=(1.f+Boot*Lead)*.5f;
        const float Fold=Phrase(Phase,{{0,0},{.16f,.44f},{.35f,1},{.52f,.85f},{.83f,.1f},{1,0}});
        const float Tail=Phrase(Phase,{{0,0},{.24f,.51f},{.55f,1},{.72f,.84f},{1,0}});
        const float Separate=Fold*(Leading*23.f-12.f)+Open*(Leading*19.f-4.f);
        const float Side=Leading*12.f*Fold+Open*(Leading*10.f-3.f);
        return FVector(Along*Separate-(1.f-Leading)*Tail*12.f*Reach,
            Across*Side,Leading*Fold*(13.f+6.f*Long)+(1.f-Leading)*Tail*(8.f+8.f*Long));
    }

    // Free flight, in cm from the boot's own lane. The approach to the
    // floor hands these offsets back to the incoming supported stride.
    FVector AirFoot(float Boot,float Phase,float Paired,float Open,float StandingLaunch=0.f) const
    {
        const float Fold=Phrase(Phase,{{0,0},{.16f,.44f},{.35f,1},{.52f,.85f},{.83f,.1f},{1,0}});
        const float Leading=(1.f+Boot*Lead)*.5f;
        const float Forward=FMath::Max(0.f,Along),Back=FMath::Max(0.f,-Along);
        const float Lateral=FMath::Abs(Across);
        const float Effort=.64f+.36f*Long;

        // Drive one thigh forward before the other heel has finished
        // folding. The leading shin opens while the free heel stays high.
        const float Drive=Phrase(Phase,{{0,0},{.18f,.47f},{.37f,1},{.50f,.93f},{.77f,.13f},{1,0}});
        const float Trail=Phrase(Phase,{{0,0},{.21f,.49f},{.53f,1},{.73f,.72f},{1,0}});
        const float ReachOut=Phrase(Phase,{{0,0},{.18f,.32f},{.47f,1},{.71f,.74f},{1,0}});
        // When the leading side changes, shorten the trailing sweep so
        // the two boots gather under the hips instead of both going back.
        float Ahead=FMath::Lerp(-(17.f+11.f*Lead*Lead)*Trail,25.f*ReachOut+6.f*Open,Leading);
        // Sustain the lead knee through the crest while the trailing
        // heel folds later. The shin opens on the way down.
        float AdvanceLift=FMath::Lerp(19.f*Trail,29.f*Drive,Leading);
        // A forward jump from rest leaves both heels behind the rising
        // hips. Fold both knees together, then bring the boots through.
        // A fast exit can unfold into a stride only after the shared tuck.
        if(StandingLaunch>0.f && Forward>0.f)
        {
            const float RunOut=FMath::SmoothStep(.49f,.91f,Long);
            const float Together=StandingLaunch*(1.f-RunOut*FMath::SmoothStep(.53f,.84f,Phase));
            const float Sweep=Phrase(Phase,{{0,0},{.24f,-21.f},{.39f,-15.f},{.58f,10.f},
                {.76f,29.f},{.86f,26.f},{1,16.f/Effort}});
            const float Tuck=Phrase(Phase,{{0,0},{.19f,7.f},{.37f,26.f},{.52f,32.f},{.77f,12.f},{1,0}});
            Ahead=FMath::Lerp(Ahead,Sweep,Together);
            AdvanceLift=FMath::Lerp(AdvanceLift,Tuck,Together);
        }

        // In retreat, reach back low with the receiving foot. The other
        // knee folds up in front later, balancing the rearward translation.
        const float Search=Phrase(Phase,{{0,0},{.23f,.51f},{.55f,1},{.76f,.72f},{1,0}});
        const float Check=Phrase(Phase,{{0,0},{.20f,.26f},{.47f,1},{.69f,.7f},{1,0}});
        const float Behind=FMath::Lerp(17.f*Check,-24.f*Search-4.f*Open,Leading);
        const float RetreatLift=FMath::Lerp(23.f*Check,10.f*Fold,Leading);

        // The outer boot opens first. Keep the inner heel behind the
        // pelvis as it gathers. Diagonals blend the two timing patterns.
        const float Spread=Phrase(Phase,{{0,0},{.2f,.42f},{.39f,1},{.69f,.7f},{1,0}});
        const float Side=FMath::Lerp(-5.f*Trail,16.f*Spread+5.f*Open,Leading);
        const float SideLift=FMath::Lerp(20.f*Trail,15.f*Spread,Leading);
        const float Lift=(Forward*AdvanceLift+Back*RetreatLift+Lateral*SideLift)/
            FMath::Max(.0001f,Forward+Back+Lateral);
        return FVector(Effort*(Forward*Ahead+Back*Behind-Lateral*(1.f-Leading)*7.f*Trail)-4.f*Paired*Fold,
            Effort*Across*Side,Paired*(6.f+.35f*Boot)*Fold+(1.f-Paired)*Effort*Lift);
    }

    float AirPitch(float Boot,float Suspend,float StandingLaunch=0.f) const
    {
        // Flex the forward ankle as the shin opens. In retreat present
        // the ball of the reaching foot and let the other heel recover.
        const float Leading=(1.f+Boot*Lead)*.5f;
        const float ForwardPitch=FMath::Lerp(FMath::Lerp(-13.f,7.f,Leading),-6.f,StandingLaunch);
        return Suspend*(FMath::Max(0.f,Along)*ForwardPitch+
            FMath::Max(0.f,-Along)*FMath::Lerp(5.f,-9.f,Leading)+
            FMath::Abs(Across)*FMath::Lerp(-8.f,2.f,Leading));
    }
};

// A waiting pose and its first travelling target can straddle different
// boot lanes. Limit only the planar demand on the ankle. The support solver
// still controls the heel, toe and tread height through the whole transfer.
inline FVector WalkHandoff(const FVector& Request,const FVector& Prior,double Dt,double Swing)
{
    const FVector D=Request-Prior;
    auto Travel=[](double Change,double Envelope)
    {
        const double Soft=.76*Envelope;
        if(FMath::Abs(Change)<=Soft)return Change;
        return FMath::Sign(Change)*(Soft+(Envelope-Soft)*
            FMath::Tanh((FMath::Abs(Change)-Soft)/(Envelope-Soft)));
    };
    // A planted ankle rolls about the sole. The freed heel accelerates
    // along the lane much faster than it can move laterally.
    Dt=FMath::Max(Dt,1.e-5);
    return FVector(Prior.X+Travel(D.X,Dt*(66.+345.*Swing)),
                   Prior.Y+Travel(D.Y,Dt*(20.+68.*Swing)),Request.Z);
}

inline float HalfStep(float Speed,float Crouch)
{
    return 34+3*FMath::SmoothStep(445.f,676.f,Speed)
        +2.8f*(1-FMath::SmoothStep(170.f,370.f,Speed))-8.8f*Crouch;
}

// Exact response of two successive first-order lags over a constant input.
// During braking the forearm settles before the hand, even at low frame rate.
inline void ArmFollow(float Drive,float Dt,float& Elbow,float& Wrist)
{
    const float T=Dt*(Drive>Elbow?19.f:11.f);
    const float Decay=FMath::Exp(-T);
    Wrist=Drive+Decay*((Wrist-Drive)+T*(Elbow-Drive));
    Elbow=Drive+Decay*(Elbow-Drive);
}

// Project unreachable steps to the leg's reach at this support height.
// Keep the authored socket. Extending either side of the pelvis to pin
// a distant toe breaks rigid hip separation, especially at double support.
inline FVector WithinReach(FVector Socket,FVector Target,double Length)
{
    const FVector D=Target-Socket;
    const double Vertical=FMath::Clamp(D.Z,-Length,Length);
    const double Radius=FMath::Sqrt(FMath::Max(0.,Length*Length-Vertical*Vertical));
    const double R=D.Size2D();
    const double Margin=FMath::Min(4.,Radius);
    if(R<=Radius-Margin || R<.0001)return Socket+FVector(D.X,D.Y,Vertical);
    const double Reach=Margin<.001?Radius:Radius-Margin+Margin*FMath::Tanh((R-Radius+Margin)/Margin);
    return Socket+FVector(D.X*Reach/R,D.Y*Reach/R,Vertical);
}

// Analytic two-link chain. The yard keeps the hip fixed and resolves
// excess reach at the ankle. The city retains its existing solver.
struct FFootPlant
{
    FVector Hip, Knee, Ankle;
    FQuat Upper, Lower, Boot;
    FFootPlant(FVector Root,FVector Mid,FVector End,FVector Pelvis,FVector Goal,FQuat Sole,
        bool Soften=false,double Walk=0.,FVector BendHint=FVector::ZeroVector,double HintWeight=0.,
        FQuat SourceThigh=FQuat::Identity,FQuat SourceShin=FQuat::Identity,double FreeArc=0.)
    {
        const double A=(Mid-Root).Size(), B=(End-Mid).Size();
        // The walking knee needs room to open while bearing weight.
        // Leave the wider flexion reserve for running and landings.
        const double Reserve=FMath::Lerp(FMath::Lerp(1.15,.34,Walk),.15,HintWeight);
        if(Soften)
        {
            // For a loaded sole, keep height. In flight, preserve direction.
            // At full extension the horizontal radius of a fixed-height
            // reach can collapse to zero within a single frame.
            const double Length=A+B-Reserve;
            const FVector Planted=WithinReach(Pelvis,Goal,Length);
            const FVector Flying=Pelvis+(Goal-Pelvis).GetClampedToMaxSize(Length);
            Goal=FMath::Lerp(Planted,Flying,FreeArc);
        }
        const FVector Down=(Goal-Pelvis).GetSafeNormal(1.e-6,FVector(0,0,-1));
        double D=FMath::Clamp((Goal-Pelvis).Size(),FMath::Abs(A-B)+.1,A+B-.082);
        if(Soften)
        {
            // The derivative of knee flexion becomes singular at full
            // extension. Ease the last few centimetres into a soft stop.
            const double Remaining=FMath::Max(0.,A+B-D);
            if(Remaining<4.)
                D=FMath::Lerp(A+B-1.-Remaining*(.5+.0625*Remaining),D,Walk);
        }
        const double Along=(A*A-B*B+D*D)/(2*D);
        FVector Pole=Sole.RotateVector(FVector::ForwardVector);
        Pole=(Pole-Down*(Pole|Down)).GetSafeNormal(1.e-6,FVector::ForwardVector);
        if(HintWeight>0.)
        {
            // Rotate the source bend plane to the achieved leg axis. A
            // raised tread must never change thigh length to follow it.
            const FVector Hint=(BendHint-Down*(BendHint|Down)).GetSafeNormal(1.e-6,Pole);
            Pole=FMath::Lerp(Pole,Hint,HintWeight).GetSafeNormal(1.e-6,Pole);
        }
        Hip=Soften?Pelvis:Goal-Down*D;
        Knee=Hip+Down*Along+Pole*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
        Ankle=Soften?Hip+Down*D:Goal;
        // Keep the authored twist about each solved axis. Contact can
        // redirect a segment without erasing the rotation of the boot shaft.
        auto Segment=[&](const FVector& Bind,const FVector& Axis,const FQuat& Source){
            const FQuat Free=FQuat::FindBetweenVectors(Bind,Axis);
            if(HintWeight<=0.)return Free;
            const FQuat Corrected=FQuat::FindBetweenVectors(Source.RotateVector(Bind),Axis)*Source;
            return FQuat::Slerp(Free,Corrected,HintWeight);
        };
        const FQuat Thigh=Segment(Mid-Root,Knee-Hip,SourceThigh);
        const FQuat Calf=Segment(End-Mid,Ankle-Knee,SourceShin);
        Upper=Thigh;
        Lower=Thigh.Inverse()*Calf;
        Boot=Calf.Inverse()*Sole;
    }
};
}
