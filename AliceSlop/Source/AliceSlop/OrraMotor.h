#pragma once
#include "CoreMinimal.h"
#include "OrraTissueData.h"
#include <cstddef>
#include <functional>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace Orra
{
// Precomputed per-unit constants for the 240 Hz motor solver. Eliminates
// per-substep exp() and invariant divisions across all 112 body paths.
struct FMotorSpec
{
    double AlphaRise, AlphaFall;
    double Mass, Path, PathPerTick, MassPerTick;
    double InvOptimalM, Slope, InvSlope, MaxStretch;
    double PeakN, InvPeakN, StiffNPerM, EccM1, Ecc3, RatioScale;
    int DelayI, ReflexI;
    double DelayFrac, ReflexFrac;

    static FMotorSpec Make(const OrraTissue::FUnit& U)
    {
        constexpr double Tick=1./240.;
        constexpr int Steps=32;
        const double M=U.MuscleKg+U.TendonKg/3.;
        const double P=U.OptimalM+U.SlackM;
        const double S=M/Tick+U.DampingNsPerM+Tick*U.StiffNPerM;
        const double DT=FMath::Clamp(U.Delay/Tick,0.,double(Steps-2));
        const double RT=FMath::Clamp(U.Reflex/Tick,0.,double(Steps-2));
        const int DI=int(DT);
        const int RI=int(RT);
        return FMotorSpec{
            1.-FMath::Exp(-Tick/U.Rise),
            1.-FMath::Exp(-Tick/U.Fall),
            M,
            P,
            P/Tick,
            M/Tick,
            1./U.OptimalM,
            S,
            1./S,
            .09*U.SlackM,
            U.PeakN,
            1./U.PeakN,
            U.StiffNPerM,
            U.Eccentric-1.,
            3.*(U.Eccentric-1.),
            .085*U.OptimalM/P,
            DI,
            RI,
            DT-DI,
            RT-RI
        };
    }

    struct FTable;
    static const FTable& Tables();
    static const FMotorSpec* Find(const OrraTissue::FUnit& U);
};

struct FMotorSpec::FTable
{
    static constexpr int AxialN=int(UE_ARRAY_COUNT(OrraTissue::Axial));
    static constexpr int LimbN=int(UE_ARRAY_COUNT(OrraTissue::Limb));
    static constexpr int WallN=int(UE_ARRAY_COUNT(OrraTissue::Wall));
    FMotorSpec Axial[AxialN];
    FMotorSpec Limb[LimbN][2];
    FMotorSpec Wall[WallN][2];
    FTable()
    {
        for(int i=0;i<AxialN;++i)
            Axial[i]=FMotorSpec::Make(OrraTissue::Axial[i]);
        for(int i=0;i<LimbN;++i)
            for(int s=0;s<2;++s)
                Limb[i][s]=FMotorSpec::Make(OrraTissue::Limb[i][s]);
        for(int i=0;i<WallN;++i)
            for(int s=0;s<2;++s)
                Wall[i][s]=FMotorSpec::Make(OrraTissue::Wall[i][s]);
    }
};

inline const FMotorSpec::FTable& FMotorSpec::Tables()
{
    static const FTable Instance;
    return Instance;
}

inline const FMotorSpec* FMotorSpec::Find(const OrraTissue::FUnit& U)
{
    const FTable& T=Tables();
    const void* P=&U;
    std::less<const void*> Lt;
    if(!Lt(P,OrraTissue::Limb) && Lt(P,OrraTissue::Limb+FTable::LimbN))
    {
        const std::size_t Off=static_cast<std::size_t>(
            static_cast<const char*>(P)-reinterpret_cast<const char*>(OrraTissue::Limb));
        if(Off%sizeof(OrraTissue::FUnit)==0)
        {
            const std::size_t Idx=Off/sizeof(OrraTissue::FUnit);
            return &T.Limb[Idx>>1][Idx&1];
        }
    }
    if(!Lt(P,OrraTissue::Axial) && Lt(P,OrraTissue::Axial+FTable::AxialN))
    {
        const std::size_t Off=static_cast<std::size_t>(
            static_cast<const char*>(P)-reinterpret_cast<const char*>(OrraTissue::Axial));
        if(Off%sizeof(OrraTissue::FUnit)==0)
            return &T.Axial[Off/sizeof(OrraTissue::FUnit)];
    }
    if(!Lt(P,OrraTissue::Wall) && Lt(P,OrraTissue::Wall+FTable::WallN))
    {
        const std::size_t Off=static_cast<std::size_t>(
            static_cast<const char*>(P)-reinterpret_cast<const char*>(OrraTissue::Wall));
        if(Off%sizeof(OrraTissue::FUnit)==0)
        {
            const std::size_t Idx=Off/sizeof(OrraTissue::FUnit);
            return &T.Wall[Idx>>1][Idx&1];
        }
    }
    return nullptr;
}

// SI except for the normalized path length. Each actuator owns both a
// delayed motor command and a separate delayed stretch feedback signal.
// Use the same internal clock at gameplay, film and solver frame rates.
struct FMotorUnit
{
    static constexpr double Tick=1./240.;
    static constexpr double InvTick=240.;
    static constexpr int Steps=32;
    static_assert((Steps&(Steps-1))==0,"Steps must be a power of two");
    float Command[Steps]{},Feedback[Steps]{};
    int Head=0;
    double Accumulator=0., Activation=0., Stretch=0., Speed=0., Force=0., Energy=0.;
    double Ratio=1., Previous=1., FibreRate=0., Braking=0.;
    bool Ready=false;

    static double DelayedFast(const float* Signal,int CurHead,int I,double Frac)
    {
        const int J=(CurHead-I)&(Steps-1);
        return FMath::Lerp(double(Signal[J]),double(Signal[(J-1)&(Steps-1)]),Frac);
    }

    double Delayed(const float* Signal,double Seconds) const
    {
        const double T=FMath::Clamp(Seconds*InvTick,0.,double(Steps-2));
        const int I=int(T);
        return DelayedFast(Signal,Head,I,T-I);
    }

    double AdvanceSpec(const FMotorSpec& Spec,double Demand,double Length,double Dt,bool Reset,double Available=1.)
    {
        Demand=FMath::Clamp(Demand,0.,1.);
        // Reduced active fibre capacity enters the series solve, before
        // tendon extension, braking power or stored energy are computed.
        const double Peak=Spec.PeakN*FMath::Clamp(Available,0.,1.);
        Length=FMath::Clamp(Length,.5,1.55);
        if(Reset || !Ready)
        {
            *this=FMotorUnit{};
            Ready=true;
            Previous=Ratio=Length;
            for(float& X:Command)X=float(Demand);
            Activation=Demand;
            Force=Peak*Activation;
            Stretch=FMath::Min(Spec.MaxStretch,Force/Spec.StiffNPerM);
            Energy=.5*Spec.StiffNPerM*Stretch*Stretch;
            return Force;
        }
        if(Dt<=0.)return Force;
        const double Duration=FMath::Min(Dt,.25);
        const double Start=Ratio;
        Accumulator+=Duration;
        double LastV=0.;
        bool Stepped=false;
        while(Accumulator+1.e-10>=Tick)
        {
            Accumulator-=Tick;
            const double Now=FMath::Lerp(Start,Length,FMath::Clamp(1.-Accumulator/Duration,0.,1.));
            const double V=(Now-Previous)*Spec.PathPerTick;
            Previous=Now;
            const double Fibre=1.+((Now-1.)*Spec.Path-Stretch)*Spec.InvOptimalM;
            const double Rate=FMath::Clamp((V-Speed)*Spec.InvOptimalM,-8.,8.);
            Head=(Head+1)&(Steps-1);
            Command[Head]=float(Demand);
            Feedback[Head]=float(FMath::Clamp(.24*(Fibre-1.)+.023*Rate,0.,.18));
            const double Drive=FMath::Clamp(DelayedFast(Command,Head,Spec.DelayI,Spec.DelayFrac)+
                DelayedFast(Feedback,Head,Spec.ReflexI,Spec.ReflexFrac)*FMath::Min(1.,3.*Activation),0.,1.);
            Activation+=(Drive-Activation)*(Drive>Activation?Spec.AlphaRise:Spec.AlphaFall);
            // Shortening loses force, active lengthening brakes and
            // stretches the elastic element. Limit very short chords at folds.
            const double PeakAct=Peak*Activation;
            const double DF=Fibre-1.;
            const double Arg=4.2*DF*DF;
            const double Capacity=PeakAct>0.?
                (Arg==0.?1.:Arg>=1.139434283188365?.32:FMath::Max(.32,FMath::Exp(-Arg))):.32;
            const double Over=FMath::Max(0.,Fibre-1.06);
            const double Passive=FMath::Min(.16,1.45*Over*Over);
            // The fibre velocity is the path velocity minus the NEW series
            // velocity. Using last tick's value here makes a stiff Achilles
            // alternate between eccentric and concentric under steady load.
            // Solve the monotone series equilibrium on the physical interval.
            const double Constant=Spec.StiffNPerM*Stretch-Spec.MassPerTick*Speed-Spec.PeakN*Passive;
            const double ActiveN=PeakAct*Capacity;
            double Lo=-Stretch*InvTick,Hi=(Spec.MaxStretch-Stretch)*InvTick;
            double Trial=FMath::Clamp(Speed,Lo,Hi);
            bool Converged=false;
            if(PeakAct==0.)
            {
                if(FMath::Abs(Spec.Slope*Trial+Constant)<1.e-7)
                    Converged=true;
                else
                {
                    const double Sol=-Constant*Spec.InvSlope;
                    if(Sol>=Lo && Sol<=Hi)
                    {
                        Trial=Sol;
                        Converged=true;
                    }
                }
            }
            if(!Converged)
            {
                const double ActiveInvOpt=ActiveN*Spec.InvOptimalM;
                constexpr double Inv11=1./11.;
                constexpr double NegSlope=1./11.+.15;
                for(int Iter=0;Iter<9;++Iter)
                {
                    const double R=(V-Trial)*Spec.InvOptimalM;
                    double Gain,Gradient;
                    if(R>=0.)
                    {
                        const double InvDen=1./(3.+R);
                        Gain=1.+Spec.EccM1*R*InvDen;
                        Gradient=Spec.Ecc3*InvDen*InvDen;
                    }
                    else
                    {
                        const double InvDen=1./(1.-.15*R);
                        const double Raw=(1.+R*Inv11)*InvDen;
                        if(Raw>.32)
                        {
                            Gain=Raw;
                            Gradient=NegSlope*InvDen*InvDen;
                        }
                        else
                        {
                            Gain=.32;
                            Gradient=0.;
                        }
                    }
                    const double Residual=Spec.Slope*Trial+Constant-ActiveN*Gain;
                    if(FMath::Abs(Residual)<1.e-7)break;
                    if(Residual>0.)Hi=Trial;else Lo=Trial;
                    const double Next=Trial-Residual/(Spec.Slope+ActiveInvOpt*Gradient);
                    Trial=Next<Lo || Next>Hi?.5*(Lo+Hi):Next;
                }
            }
            Speed=Trial;
            LastV=V;
            Stretch=FMath::Clamp(Stretch+Tick*Speed,0.,Spec.MaxStretch);
            Stepped=true;
        }
        if(Stepped)
        {
            FibreRate=(LastV-Speed)*Spec.InvOptimalM;
            Force=Spec.StiffNPerM*Stretch;
            Energy=.5*Force*Stretch;
            Braking=FMath::Max(0.,LastV-Speed)*Force;
        }
        Ratio=Length;
        return Force;
    }

    double Advance(const OrraTissue::FUnit& U,double Demand,double Length,double Dt,bool Reset,double Available=1.)
    {
        if(const FMotorSpec* Cached=FMotorSpec::Find(U))
            return AdvanceSpec(*Cached,Demand,Length,Dt,Reset,Available);
        return AdvanceSpec(FMotorSpec::Make(U),Demand,Length,Dt,Reset,Available);
    }

#if defined(__aarch64__)
    static inline float64x2_t Pack2(double A,double B)
    {
        const double V[2]={A,B};
        return vld1q_f64(V);
    }
#endif

    // Advance two ready motors simultaneously in 2-wide float64x2_t NEON.
    // Falls back to AdvanceSpec when either motor is uninitialized or skewed.
    static void AdvancePair(
        FMotorUnit& M0,const FMotorSpec& S0,double Demand0,double Length0,double Available0,
        FMotorUnit& M1,const FMotorSpec& S1,double Demand1,double Length1,double Available1,
        double Dt)
    {
#if defined(__aarch64__)
        if(!M0.Ready || !M1.Ready || Dt<=0. || M0.Accumulator!=M1.Accumulator)
        {
            M0.AdvanceSpec(S0,Demand0,Length0,Dt,false,Available0);
            M1.AdvanceSpec(S1,Demand1,Length1,Dt,false,Available1);
            return;
        }
        Demand0=FMath::Clamp(Demand0,0.,1.);
        Demand1=FMath::Clamp(Demand1,0.,1.);
        const double Peak0=S0.PeakN*FMath::Clamp(Available0,0.,1.);
        const double Peak1=S1.PeakN*FMath::Clamp(Available1,0.,1.);
        Length0=FMath::Clamp(Length0,.5,1.55);
        Length1=FMath::Clamp(Length1,.5,1.55);
        const double Duration=FMath::Min(Dt,.25);
        double Acc=M0.Accumulator+Duration;

        const float64x2_t vZero=vdupq_n_f64(0.);
        const float64x2_t vOne=vdupq_n_f64(1.);
        const float64x2_t vHalf=vdupq_n_f64(.5);
        const float64x2_t vThree=vdupq_n_f64(3.);
        const float64x2_t vTick=vdupq_n_f64(Tick);
        const float64x2_t vInvTick=vdupq_n_f64(InvTick);
        const float64x2_t vTol=vdupq_n_f64(1.e-7);
        const float64x2_t vPt15=vdupq_n_f64(.15);
        const float64x2_t vInv11=vdupq_n_f64(1./11.);
        const float64x2_t vFloor=vdupq_n_f64(.32);
        const float64x2_t vNegSlope=vdupq_n_f64(1./11.+.15);

        const float64x2_t vStart=Pack2(M0.Ratio,M1.Ratio);
        const float64x2_t vLength=Pack2(Length0,Length1);
        const float64x2_t vSpan=vsubq_f64(vLength,vStart);
        float64x2_t vPrev=Pack2(M0.Previous,M1.Previous);
        float64x2_t vStretch=Pack2(M0.Stretch,M1.Stretch);
        float64x2_t vSpeed=Pack2(M0.Speed,M1.Speed);
        float64x2_t vAct=Pack2(M0.Activation,M1.Activation);

        const float64x2_t vPath=Pack2(S0.Path,S1.Path);
        const float64x2_t vPathPerTick=Pack2(S0.PathPerTick,S1.PathPerTick);
        const float64x2_t vMassPerTick=Pack2(S0.MassPerTick,S1.MassPerTick);
        const float64x2_t vInvOpt=Pack2(S0.InvOptimalM,S1.InvOptimalM);
        const float64x2_t vStiff=Pack2(S0.StiffNPerM,S1.StiffNPerM);
        const float64x2_t vPeakN=Pack2(S0.PeakN,S1.PeakN);
        const float64x2_t vPeak=Pack2(Peak0,Peak1);
        const float64x2_t vSlope=Pack2(S0.Slope,S1.Slope);
        const float64x2_t vInvSlope=Pack2(S0.InvSlope,S1.InvSlope);
        const float64x2_t vMaxStretch=Pack2(S0.MaxStretch,S1.MaxStretch);
        const float64x2_t vEccM1=Pack2(S0.EccM1,S1.EccM1);
        const float64x2_t vEcc3=Pack2(S0.Ecc3,S1.Ecc3);
        const float64x2_t vAlphaRise=Pack2(S0.AlphaRise,S1.AlphaRise);
        const float64x2_t vAlphaFall=Pack2(S0.AlphaFall,S1.AlphaFall);

        int Head0=M0.Head;
        int Head1=M1.Head;
        float64x2_t vLastV=vZero;
        bool Stepped=false;

        while(Acc+1.e-10>=Tick)
        {
            Acc-=Tick;
            const float64x2_t vBlend=vdupq_n_f64(FMath::Clamp(1.-Acc/Duration,0.,1.));
            const float64x2_t vNow=vaddq_f64(vStart,vmulq_f64(vSpan,vBlend));
            const float64x2_t vV=vmulq_f64(vsubq_f64(vNow,vPrev),vPathPerTick);
            vPrev=vNow;
            const float64x2_t vFibre=vaddq_f64(vOne,
                vmulq_f64(vsubq_f64(vmulq_f64(vsubq_f64(vNow,vOne),vPath),vStretch),vInvOpt));
            const float64x2_t vRate=vminq_f64(vdupq_n_f64(8.),
                vmaxq_f64(vdupq_n_f64(-8.),vmulq_f64(vsubq_f64(vV,vSpeed),vInvOpt)));
            const float64x2_t vDF=vsubq_f64(vFibre,vOne);
            const float64x2_t vFb=vminq_f64(vdupq_n_f64(.18),vmaxq_f64(vZero,
                vaddq_f64(vmulq_f64(vdupq_n_f64(.24),vDF),vmulq_f64(vdupq_n_f64(.023),vRate))));
            Head0=(Head0+1)&(Steps-1);
            Head1=(Head1+1)&(Steps-1);
            M0.Command[Head0]=float(Demand0);
            M1.Command[Head1]=float(Demand1);
            M0.Feedback[Head0]=float(vgetq_lane_f64(vFb,0));
            M1.Feedback[Head1]=float(vgetq_lane_f64(vFb,1));
            const float64x2_t vCmdD=Pack2(
                DelayedFast(M0.Command,Head0,S0.DelayI,S0.DelayFrac),
                DelayedFast(M1.Command,Head1,S1.DelayI,S1.DelayFrac));
            const float64x2_t vFbD=Pack2(
                DelayedFast(M0.Feedback,Head0,S0.ReflexI,S0.ReflexFrac),
                DelayedFast(M1.Feedback,Head1,S1.ReflexI,S1.ReflexFrac));
            const float64x2_t vDrive=vminq_f64(vOne,vmaxq_f64(vZero,
                vaddq_f64(vCmdD,vmulq_f64(vFbD,vminq_f64(vOne,vmulq_f64(vThree,vAct))))));
            const float64x2_t vAlpha=vbslq_f64(vcgtq_f64(vDrive,vAct),vAlphaRise,vAlphaFall);
            vAct=vaddq_f64(vAct,vmulq_f64(vsubq_f64(vDrive,vAct),vAlpha));

            const float64x2_t vPeakAct=vmulq_f64(vPeak,vAct);
            const float64x2_t vArg=vmulq_f64(vdupq_n_f64(4.2),vmulq_f64(vDF,vDF));
            const double PA0=vgetq_lane_f64(vPeakAct,0);
            const double PA1=vgetq_lane_f64(vPeakAct,1);
            double Cap0=.32,Cap1=.32;
            if(PA0>0.)
            {
                const double A0=vgetq_lane_f64(vArg,0);
                Cap0=A0==0.?1.:A0>=1.139434283188365?.32:FMath::Max(.32,FMath::Exp(-A0));
            }
            if(PA1>0.)
            {
                const double A1=vgetq_lane_f64(vArg,1);
                Cap1=A1==0.?1.:A1>=1.139434283188365?.32:FMath::Max(.32,FMath::Exp(-A1));
            }
            const float64x2_t vActiveN=vmulq_f64(vPeakAct,Pack2(Cap0,Cap1));
            const float64x2_t vOver=vmaxq_f64(vZero,vsubq_f64(vFibre,vdupq_n_f64(1.06)));
            const float64x2_t vPassive=vminq_f64(vdupq_n_f64(.16),
                vmulq_f64(vdupq_n_f64(1.45),vmulq_f64(vOver,vOver)));

            const float64x2_t vConstant=vsubq_f64(
                vsubq_f64(vmulq_f64(vStiff,vStretch),vmulq_f64(vMassPerTick,vSpeed)),
                vmulq_f64(vPeakN,vPassive));
            float64x2_t vLo=vnegq_f64(vmulq_f64(vStretch,vInvTick));
            float64x2_t vHi=vmulq_f64(vsubq_f64(vMaxStretch,vStretch),vInvTick);
            float64x2_t vTrial=vminq_f64(vHi,vmaxq_f64(vLo,vSpeed));
            uint64x2_t vDone=vdupq_n_u64(0);
            if(PA0==0. && PA1==0.)
            {
                const float64x2_t vRes0=vaddq_f64(vmulq_f64(vSlope,vTrial),vConstant);
                const uint64x2_t vZeroRes=vcltq_f64(vabsq_f64(vRes0),vTol);
                const float64x2_t vSol=vnegq_f64(vmulq_f64(vConstant,vInvSlope));
                const uint64x2_t vInBounds=vandq_u64(vcgeq_f64(vSol,vLo),vcleq_f64(vSol,vHi));
                vTrial=vbslq_f64(vZeroRes,vTrial,vbslq_f64(vInBounds,vSol,vTrial));
                vDone=vorrq_u64(vZeroRes,vInBounds);
            }
            const float64x2_t vActiveInvOpt=vmulq_f64(vActiveN,vInvOpt);
            for(int Iter=0;Iter<9;++Iter)
            {
                if((vgetq_lane_u64(vDone,0)&vgetq_lane_u64(vDone,1))!=0)break;
                const float64x2_t vR=vmulq_f64(vsubq_f64(vV,vTrial),vInvOpt);
                const uint64x2_t vPos=vcgeq_f64(vR,vZero);
                const float64x2_t vDen=vbslq_f64(vPos,
                    vaddq_f64(vThree,vR),
                    vsubq_f64(vOne,vmulq_f64(vPt15,vR)));
                const float64x2_t vInvDen=vdivq_f64(vOne,vDen);
                const float64x2_t vInvDen2=vmulq_f64(vInvDen,vInvDen);
                const float64x2_t vPosGain=vaddq_f64(vOne,vmulq_f64(vmulq_f64(vEccM1,vR),vInvDen));
                const float64x2_t vPosGrad=vmulq_f64(vEcc3,vInvDen2);
                const float64x2_t vRawNeg=vmulq_f64(vaddq_f64(vOne,vmulq_f64(vR,vInv11)),vInvDen);
                const uint64x2_t vAboveFloor=vcgtq_f64(vRawNeg,vFloor);
                const float64x2_t vNegGain=vbslq_f64(vAboveFloor,vRawNeg,vFloor);
                const float64x2_t vNegGrad=vbslq_f64(vAboveFloor,vmulq_f64(vNegSlope,vInvDen2),vZero);
                const float64x2_t vGain=vbslq_f64(vPos,vPosGain,vNegGain);
                const float64x2_t vGrad=vbslq_f64(vPos,vPosGrad,vNegGrad);
                const float64x2_t vRes=vsubq_f64(
                    vaddq_f64(vmulq_f64(vSlope,vTrial),vConstant),
                    vmulq_f64(vActiveN,vGain));
                vDone=vorrq_u64(vDone,vcltq_f64(vabsq_f64(vRes),vTol));
                if((vgetq_lane_u64(vDone,0)&vgetq_lane_u64(vDone,1))!=0)break;
                const uint64x2_t vGt0=vcgtq_f64(vRes,vZero);
                vHi=vbslq_f64(vDone,vHi,vbslq_f64(vGt0,vTrial,vHi));
                vLo=vbslq_f64(vDone,vLo,vbslq_f64(vGt0,vLo,vTrial));
                const float64x2_t vNext=vsubq_f64(vTrial,
                    vdivq_f64(vRes,vaddq_f64(vSlope,vmulq_f64(vActiveInvOpt,vGrad))));
                const uint64x2_t vOut=vorrq_u64(vcltq_f64(vNext,vLo),vcgtq_f64(vNext,vHi));
                const float64x2_t vUpd=vbslq_f64(vOut,vmulq_f64(vHalf,vaddq_f64(vLo,vHi)),vNext);
                vTrial=vbslq_f64(vDone,vTrial,vUpd);
            }
            vSpeed=vTrial;
            vLastV=vV;
            vStretch=vminq_f64(vMaxStretch,vmaxq_f64(vZero,vaddq_f64(vStretch,vmulq_f64(vTick,vSpeed))));
            Stepped=true;
        }
        M0.Accumulator=Acc;
        M1.Accumulator=Acc;
        M0.Ratio=Length0;
        M1.Ratio=Length1;
        if(Stepped)
        {
            const float64x2_t vDiffV=vsubq_f64(vLastV,vSpeed);
            const float64x2_t vFibreRate=vmulq_f64(vDiffV,vInvOpt);
            const float64x2_t vForce=vmulq_f64(vStiff,vStretch);
            const float64x2_t vEnergy=vmulq_f64(vHalf,vmulq_f64(vForce,vStretch));
            const float64x2_t vBraking=vmulq_f64(vmaxq_f64(vZero,vDiffV),vForce);
            M0.Head=Head0;
            M1.Head=Head1;
            M0.Previous=vgetq_lane_f64(vPrev,0);
            M1.Previous=vgetq_lane_f64(vPrev,1);
            M0.Stretch=vgetq_lane_f64(vStretch,0);
            M1.Stretch=vgetq_lane_f64(vStretch,1);
            M0.Speed=vgetq_lane_f64(vSpeed,0);
            M1.Speed=vgetq_lane_f64(vSpeed,1);
            M0.Activation=vgetq_lane_f64(vAct,0);
            M1.Activation=vgetq_lane_f64(vAct,1);
            M0.FibreRate=vgetq_lane_f64(vFibreRate,0);
            M1.FibreRate=vgetq_lane_f64(vFibreRate,1);
            M0.Force=vgetq_lane_f64(vForce,0);
            M1.Force=vgetq_lane_f64(vForce,1);
            M0.Energy=vgetq_lane_f64(vEnergy,0);
            M1.Energy=vgetq_lane_f64(vEnergy,1);
            M0.Braking=vgetq_lane_f64(vBraking,0);
            M1.Braking=vgetq_lane_f64(vBraking,1);
        }
#else
        M0.AdvanceSpec(S0,Demand0,Length0,Dt,false,Available0);
        M1.AdvanceSpec(S1,Demand1,Length1,Dt,false,Available1);
#endif
    }
};
}
