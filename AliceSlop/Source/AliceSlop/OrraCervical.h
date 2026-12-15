#pragma once
#include "OrraAxialData.h"
#include "OrraResponse.h"
#include "OrraNightCervical.h"

// Measure each frame relative to the sternum. The face is carried by
// the cradle, with most yaw at C1–2 and most nod at the skull.
struct FOrraCervical
{
    Orra::FSwing Joints[9];
    OrraNightCervical::FFrame Recorded{};
    double RecordedWeight=0;
    void Sample(double Frame,bool Turn,double Weight)
    {
        RecordedWeight=Weight;
        if(Weight>0.)Recorded=OrraNightCervical::AtFrame(Frame,Turn);
    }
    FVector Centres[9]{},Rest[9]{};
    FQuat Skin[9];
    FVector Solve(const FQuat& Chest,const FQuat& Skull,float Reach,float Sway,float Dt,bool Cut)
    {
        using namespace OrraAxial;
        FQuat Difference=Chest.Inverse()*Skull;
        if(Difference.W<0)Difference*= -1.;
        const auto Angles=Difference.ToRotationVector();
        double Amount[4]{};
        for(int I=0;I<=8;I++)
        {
            if(I)for(int Axis=0;Axis<4;Axis++)Amount[Axis]+=Cervical[Axis][I-1];
            const FVector Local(Angles.X*Amount[1]+.12217*Sway*Amount[3],
                Angles.Y*Amount[2]+.13963*Reach*Amount[3],Angles.Z*Amount[0]);
            const auto Q=I==0?FQuat::Identity:I==8?Difference:FQuat::MakeFromRotationVector(Local);
            Joints[I].Step(Q,41.+I*2.,Dt,Cut || I==0 || I==8);
            // Retarget height of the actual chain to the fitted game neck.
            const double U=Neck[I].Z/Neck[8].Z;
            Rest[I]=Neck[I]-Neck[8]*U+FVector(2.5,0,10.9)*U;
            Skin[I]=Difference.Inverse()*Joints[I].Basis;
            if(I)Centres[I]=Centres[I-1]+FQuat::Slerp(Joints[I-1].Basis,Joints[I].Basis,.5).RotateVector(Rest[I]-Rest[I-1]);
        }
        return Chest.RotateVector(Centres[8]-Rest[8]);
    }
    void Warp(float W,FVector Root,FVector Offset,FVector& Point,FQuat& Q) const
    {
        const double X=8*FMath::Clamp(1.-W,0.,1.);
        const int K=FMath::Min(FMath::FloorToInt(X),7);
        const double U=X-K;
        Q=FQuat::FastLerp(Skin[K],Skin[K+1],U).GetNormalized();
        // Integrate the deviation from the line between both fixed ends.
        // Keep the larynx and the collar from opening a gap on a deep tuck.
        const FVector Curved=FMath::Lerp(Centres[K],Centres[K+1],U)-Centres[8]*(X/8);
        const FVector RestBend=FMath::Lerp(Rest[K],Rest[K+1],U)-Rest[8]*(X/8);
        Point=Root+Offset*W+Q.RotateVector(Point-Root-RestBend)+Skin[0].RotateVector(Curved);
    }
};
