#pragma once
#include "CoreMinimal.h"

// One subframe clock for the sampled rig. P,A,B,N are consecutive
// authored frames. Duplicating the exterior samples eases into a hold.
struct FOrraNightCurve
{
    int32 P,A,B,N;
    double U,In,Out;
    FOrraNightCurve(double Frame,int32 Count)
    {
        const double X=FMath::Clamp(Frame,0.,double(Count-1));
        A=int32(X);
        P=FMath::Max(A-1,0);
        B=FMath::Min(A+1,Count-1);
        N=FMath::Min(A+2,Count-1);
        const double T=X-A;
        U=T*T*(3.-2.*T);
        In=T*(1.-T)*(1.-T);
        Out=-T*T*(1.-T);
    }

    // Steffen's local monotone cubic. The same slope enters and leaves
    // a key. Flat intervals and reversals (e.g. a lid seal) cannot overshoot.
    static double Slope(double L,double R)
    {
        if(L*R<=0.)return 0.;
        return FMath::Sign(L)*FMath::Min(.5*FMath::Abs(L+R),2.*FMath::Min(FMath::Abs(L),FMath::Abs(R)));
    }
    double Blend(double Prev,double From,double To,double Next)const
    {
        const double D=To-From;
        return From+U*D+In*Slope(From-Prev,D)+Out*Slope(D,Next-To);
    }
    FVector Blend(const FVector& Prev,const FVector& From,const FVector& To,const FVector& Next)const
    {
        return FVector(Blend(Prev.X,From.X,To.X,Next.X),Blend(Prev.Y,From.Y,To.Y,Next.Y),
                       Blend(Prev.Z,From.Z,To.Z,Next.Z));
    }
    FQuat Blend(FQuat Prev,FQuat From,FQuat To,FQuat Next)const
    {
        // Cubic on a continuous hemisphere, then project back to S3.
        // The tangent at a shared key is independent of the chosen arc.
        // Preserve actual holds, including the ends of the recording.
        if((Prev|From)<0.)Prev=Prev*(-1.);
        if((From|To)<0.)To=To*(-1.);
        if((To|Next)<0.)Next=Next*(-1.);
        const FQuat D=To-From;
        if(D.SizeSquared()<1.e-24)return From;
        FQuat Q=From+D*U;
        if((From-Prev).SizeSquared()>=1.e-24)Q=Q+(To-Prev)*(.5*In);
        if((Next-To).SizeSquared()>=1.e-24)Q=Q+(Next-From)*(.5*Out);
        return Q.GetNormalized();
    }
    template<class TRead>
    auto Read(TRead Key)const
    {
        if(U==0.)return Key(A);
        using TValue=decltype(Key(A));
        return TValue(Blend(Key(P),Key(A),Key(B),Key(N)));
    }
};
