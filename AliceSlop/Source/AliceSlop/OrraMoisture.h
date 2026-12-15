#pragma once
#include "CoreMinimal.h"
#include "OrraFabricAir.h"
#include "OrraPrecipitation.h"
#include "OrraVapour.h"
#include "OrraResources/Moisture.h"
#include <algorithm>
#include <cmath>

// Normalized, phase-weighted liquid supply. A committed impact uses
// Deposit separately. RelativeHumidity is a fraction in [0,1].
struct FOrraFabricExposure
{
    float Seconds=0, Rain=0, Immersion=0, RelativeAirCmS=0, Effort=0;
    float AirC=20, RelativeHumidity=.65f;
};

struct FOrraWaterBalance
{
    double BeforeKg=0, IncomingKg=0, EvaporatedKg=0, RunoffKg=0, AfterKg=0;
    bool Accepted=false;
    double RetainedKg() const {return AfterKg-BeforeKg;}
};

// Two porous layers in each of four vertical zones. Transfers use kg and
// explicit source/sink receipts. Keep surface saturation separate from
// retained mass and expose the original zone averages to the rig.
// See OrraMetal/Physics/MoistureResearch.md for evidence and limits.
struct FOrraMoisture
{
    using Data=orra::resources::Moisture::Data;
    using Resource=orra::Resource<Data>;
    static constexpr const auto& Standard=orra::resources::Moisture::LinedDress;

    // Source-compatible constants describe the standard costume only.
    static constexpr float TopCapacity=Standard.data.upperCapacityKgM2;
    static constexpr float SkirtCapacity=Standard.data.skirtCapacityKgM2;
    static constexpr float Area[4]={Standard.data.upperAreaM2,Standard.data.waistAreaM2,
        Standard.data.middleAreaM2,Standard.data.hemAreaM2};
    static constexpr float Capacity[4]={TopCapacity*Area[0],SkirtCapacity*Area[1],
        SkirtCapacity*Area[2],SkirtCapacity*Area[3]};
    static constexpr float FullKg=Capacity[0]+Capacity[1]+Capacity[2]+Capacity[3];

    float Upper=0, Waist=0, Middle=0, Hem=0;
    float EvaporationScale=Standard.data.evaporationScale;

private:
    struct Patch
    {
        double OuterKg=0, LiningKg=0;
        float Published=0;
        double Total() const {return OuterKg+LiningKg;}
    };
    struct State {Patch Zone[4]{};};
    orra::Instance<Data,State> Cloth{&Standard};

    const Data& Profile() const {return Cloth.base->data;}
    float Moisture(int I) const
    {
        return I==0 ? Upper : I==1 ? Waist : I==2 ? Middle : Hem;
    }
    double AreaM2(int I) const
    {
        const auto& D=Profile();
        return I==0 ? D.upperAreaM2 : I==1 ? D.waistAreaM2 : I==2 ? D.middleAreaM2 : D.hemAreaM2;
    }
    double OuterFraction(int I) const
    {
        return I ? Profile().skirtOuterFraction : Profile().upperOuterFraction;
    }
    Patch Uniform(int I,float Wet) const
    {
        const double Mass=CapacityKg(I)*double(Wet);
        const double Outer=Mass*OuterFraction(I);
        return {Outer,Mass-Outer,Wet};
    }
    Patch Read(int I) const
    {
        // Shared Yard callers may directly seed one zone. Such a write
        // specifies a total, so begin with uniform layer saturation.
        const float Wet=Moisture(I);
        const auto& Z=Cloth.state.Zone[I];
        return Wet==Z.Published ? Z : Uniform(I,std::clamp(Wet,0.f,1.f));
    }
    void Import()
    {
        for(int I=0;I<4;++I) Cloth.state.Zone[I]=Read(I);
    }
    void Publish()
    {
        float* Output[4]={&Upper,&Waist,&Middle,&Hem};
        for(int I=0;I<4;++I)
        {
            Patch& Z=Cloth.state.Zone[I];
            Z.Published=float(std::clamp(Z.Total()/CapacityKg(I),0.,1.));
            *Output[I]=Z.Published;
        }
    }
    double Stored() const
    {
        return Read(0).Total()+Read(1).Total()+Read(2).Total()+Read(3).Total();
    }
    static float Interpolate(float A,float B,float C,float Drop)
    {
        return Drop<.54f ? FMath::Lerp(A,B,FMath::SmoothStep(0.f,.54f,Drop))
                         : FMath::Lerp(B,C,FMath::SmoothStep(.54f,1.f,Drop));
    }
    // The pair's saturation difference decays exponentially. One signed
    // transfer preserves total mass across dissimilar pore capacities.
    static void Exchange(double& A,double& B,double CapA,double CapB,double Mix)
    {
        const double Flux=(A*CapB-B*CapA)*Mix/(CapA+CapB);
        A-=Flux;
        B+=Flux;
    }
    static void Connect(Patch& A,Patch& B,double CapA,double CapB,
                        double SkinA,double SkinB,double Mix)
    {
        Exchange(A.OuterKg,B.OuterKg,SkinA,SkinB,Mix);
        Exchange(A.LiningKg,B.LiningKg,CapA-SkinA,CapB-SkinB,Mix);
    }
    static double Fill(Patch& Z,double Offer,double Cap,double Shell)
    {
        const double In=std::min(Offer,std::max(0.,Cap-Z.Total()));
        const double Outer=std::min(In,std::max(0.,Shell-Z.OuterKg));
        Z.OuterKg+=Outer;
        Z.LiningKg+=In-Outer;
        return In;
    }
    static double Remove(Patch& Z,double Requested)
    {
        // Free surface liquid leaves first. An exhausted exterior can
        // transmit vapour from the lining at the zone's measured rate.
        const double A=std::min(Requested,Z.OuterKg);
        const double B=std::min(Requested-A,Z.LiningKg);
        Z.OuterKg-=A;
        Z.LiningKg-=B;
        return A+B;
    }

public:
    FOrraMoisture()=default;
    explicit FOrraMoisture(const Resource& Source) :
        EvaporationScale(Source.data.evaporationScale),Cloth(&Source)
    {
        if(!Valid(Source.data)) orra::resources::invalid("Invalid fabric coefficients");
    }
    FOrraMoisture(Resource&&)=delete;

    static constexpr bool Valid(const Data& D)
    {
        return D.upperAreaM2>0 && D.waistAreaM2>0 && D.middleAreaM2>0 && D.hemAreaM2>0 &&
            D.upperCapacityKgM2>0 && D.skirtCapacityKgM2>0 && D.upperOuterFraction>0 &&
            D.upperOuterFraction<1 && D.skirtOuterFraction>0 && D.skirtOuterFraction<1 &&
            D.upperExchangePerS>=0 && D.skirtExchangePerS>=0 && D.seamExchangePerS>=0 &&
            D.panelExchangePerS>=0 && D.heldFraction>=0 && D.heldFraction<=1 &&
            D.drainagePerS>=0 && D.activeDrainagePerS>=0 && D.upperCatch>=0 && D.waistCatch>=0 &&
            D.middleCatch>=0 && D.hemCatch>=0 && D.immersedHemKgM2S>=0 &&
            D.firstSplashFraction>=0 && D.firstSplashFraction<=1 &&
            D.downstreamSplashFraction>=0 && D.downstreamSplashFraction<=1 &&
            D.heatedDryGm2Min>=0 && D.stretchedDryGm2Min>=0 && D.coveredDryGm2Min>=0 &&
            D.exposedDryGm2Min>=0 && D.referenceC>=-80 && D.referenceC<=80 &&
            D.contactC>=D.referenceC && D.contactC<=80 && D.referenceHumidity>=0 &&
            D.referenceHumidity<1 && D.airSpeedCmS>0 && D.airGain>=0 && D.evaporationScale>=0 &&
            D.legDryGrip>=0 && D.legWetGrip>=0 && D.sceneryDryGrip>=0 && D.sceneryWetGrip>=0 &&
            D.sceneryPeakGrip>=0 && D.sceneryPeakFraction>0 && D.sceneryPeakFraction<1;
    }
    const Resource& Source() const {return *Cloth.base;}
    double CapacityKg(int I) const
    {
        if(I<0 || I>=4)orra::resources::invalid("Invalid fabric zone");
        return AreaM2(I)*(I ? Profile().skirtCapacityKgM2 : Profile().upperCapacityKgM2);
    }
    void Saturate(float Amount)
    {
        if(!std::isfinite(Amount))return;
        const float Wet=std::clamp(Amount,0.f,1.f);
        for(int I=0;I<4;++I) Cloth.state.Zone[I]=Uniform(I,Wet);
        Publish();
    }
    float WaterKg() const {return float(Stored());}
    float Load() const
    {
        return float(Stored()/(CapacityKg(0)+CapacityKg(1)+CapacityKg(2)+CapacityKg(3)));
    }
    float Skirt(float Drop) const {return Interpolate(Waist,Middle,Hem,Drop);}
    float AirScale(float Drop) const
    {
        constexpr float Dry=float(FOrraFabricAir::MassPerArea);
        return Dry/(Dry+Profile().skirtCapacityKgM2*Skirt(Drop));
    }
    float Layer(int I,bool Lining) const
    {
        if(I<0 || I>=4)orra::resources::invalid("Invalid fabric zone");
        const Patch Z=Read(I);
        const double Outer=OuterFraction(I);
        return float(std::clamp((Lining ? Z.LiningKg:Z.OuterKg)/
            (CapacityKg(I)*(Lining ? 1.-Outer:Outer)),0.,1.));
    }
    float Friction(float Drop,bool Leg) const
    {
        const auto& D=Profile();
        const float Wet=Interpolate(Layer(1,Leg),Layer(2,Leg),Layer(3,Leg),Drop);
        if(Leg)return FMath::Lerp(D.legDryGrip,D.legWetGrip,Wet);
        // Interfacial cling can peak before full saturation. Match
        // both endpoints and join the two branches with zero slope.
        const float Peak=D.sceneryPeakFraction;
        return Wet<Peak ? FMath::Lerp(D.sceneryDryGrip,D.sceneryPeakGrip,FMath::SmoothStep(0.f,Peak,Wet))
                        : FMath::Lerp(D.sceneryPeakGrip,D.sceneryWetGrip,FMath::SmoothStep(Peak,1.f,Wet));
    }
    template<class Visitor> void Visit(Visitor&& Add) const
    {
        for(auto Byte:Cloth.base->uuid.bytes)Add(Byte);
        Add(EvaporationScale);
        for(int I=0;I<4;++I)
        {
            const Patch Z=Read(I);
            Add(Z.OuterKg);
            Add(Z.LiningKg);
        }
    }

    // Receive a single committed splash. Unretained water exits the
    // hem in this receipt. No elapsed time or synthetic weather input.
    FOrraWaterBalance Deposit(int First,double Kg)
    {
        FOrraWaterBalance B{};
        B.BeforeKg=B.AfterKg=Stored();
        if(First<0 || First>=4 || !std::isfinite(Kg) || Kg<0 || !std::isfinite(B.BeforeKg))return B;
        B.Accepted=true;
        B.IncomingKg=Kg;
        if(!Kg)return B;
        Import();
        const auto& D=Profile();
        double Free=Kg;
        for(int I=First;I<4;++I)
        {
            const double Offer=I==3 ? Free : Free*(I==First ? D.firstSplashFraction:D.downstreamSplashFraction);
            const double Cap=CapacityKg(I);
            Free-=Fill(Cloth.state.Zone[I],Offer,Cap,Cap*OuterFraction(I));
        }
        Publish();
        B.AfterKg=Stored();
        B.RunoffKg=Free;
        return B;
    }

    // FAO 56 eq. 11. Used only to scale the ambient vapour deficit
    // relative to the textile chamber conditions.
    static double SaturationKPa(double C)
    {
        return FOrraVapour::SaturationKPa(C);
    }

    bool NeedsStep(float Rain=0,float Immersion=0) const
    {
        if(Rain>0 || Immersion>0)return true;
        if(!(Upper>0 || Waist>0 || Middle>0 || Hem>0))return false;
        if(EvaporationScale>0)return true;
        // A covered or sealed sample can stay wet indefinitely. Its
        // scheduler may stop once all connected pores have equilibrated.
        const auto& D=Profile();
        constexpr double Eps=1.e-12;
        double PriorShell=0, PriorInner=0;
        for(int I=0;I<4;++I)
        {
            const Patch Z=Read(I);
            const double Cap=CapacityKg(I), Skin=Cap*OuterFraction(I);
            if((D.drainagePerS>0 || D.activeDrainagePerS>0) &&
               Z.Total()/Cap>D.heldFraction+Eps)return true;
            const double Shell=Z.OuterKg/Skin, Inner=Z.LiningKg/(Cap-Skin);
            if((I ? D.skirtExchangePerS:D.upperExchangePerS)>0 &&
               std::abs(Shell-Inner)>Eps)return true;
            if(I && (I==1 ? D.seamExchangePerS:D.panelExchangePerS)>0 &&
               (std::abs(Shell-PriorShell)>Eps || std::abs(Inner-PriorInner)>Eps))return true;
            PriorShell=Shell;
            PriorInner=Inner;
        }
        return false;
    }
    FOrraWaterBalance Advance(const FOrraFabricExposure& E)
    {
        FOrraWaterBalance B{};
        B.BeforeKg=B.AfterKg=Stored();
        const auto Unit=[](float X){return X>=0 && X<=1;};
        if(!(E.Seconds>=0 && std::isfinite(E.Seconds) && Unit(E.Rain) && Unit(E.Immersion) &&
             E.RelativeAirCmS>=0 && std::isfinite(E.RelativeAirCmS) && Unit(E.Effort) &&
             E.AirC>=-100 && E.AirC<=100 && Unit(E.RelativeHumidity) &&
             std::isfinite(EvaporationScale) && std::isfinite(B.BeforeKg)))return B;
        B.Accepted=true;
        if(!E.Seconds || !NeedsStep(E.Rain,E.Immersion))return B;
        Import();
        const auto& D=Profile();
        // Bound work for long fast-forward requests. Ordinary input
        // intervals are integrated in one pass, including 30/60/120 Hz.
        const int Count=std::max(1,int(std::ceil(std::min(3600.,double(E.Seconds*30.f)))));
        const double H=double(E.Seconds)/Count;
        const double Flux=FOrraPrecipitation::ReceivedKgM2S(E.Rain);
        const double Supply[4]={Flux*D.upperCatch,Flux*D.waistCatch,Flux*D.middleCatch,
            Flux*D.hemCatch+double(D.immersedHemKgM2S)*E.Immersion};
        const double Reference=SaturationKPa(D.referenceC);
        const double Heated=SaturationKPa(D.contactC);
        const double Ambient=SaturationKPa(E.AirC);
        const double Vapour=Ambient*E.RelativeHumidity;
        const double FreeRate=(Ambient-Vapour)/(Reference*(1.-D.referenceHumidity));
        const double WarmRate=std::max(0.,Heated-Vapour)/(Heated-Reference*D.referenceHumidity);
        const double Vent=1.+D.airGain*std::sqrt(std::min(2.,double(E.RelativeAirCmS)/D.airSpeedCmS));
        const double Evap=std::max(0.f,EvaporationScale)*Vent/60000.;
        const double Rates[4]={
            (D.heatedDryGm2Min+(D.stretchedDryGm2Min-D.heatedDryGm2Min)*E.Effort)*WarmRate,
            D.coveredDryGm2Min*FreeRate,D.exposedDryGm2Min*FreeRate,D.exposedDryGm2Min*FreeRate};
        const double Drain=-std::expm1(-H*(D.drainagePerS+D.activeDrainagePerS*E.Effort));
        const double Seam=-std::expm1(-.5*H*D.seamExchangePerS);
        const double Edge=-std::expm1(-.5*H*D.panelExchangePerS);
        const double Panel=Edge*(2.-Edge);
        const double UpperMix=-std::expm1(-H*D.upperExchangePerS);
        const double SkirtMix=-std::expm1(-H*D.skirtExchangePerS);
        double Cap[4],Shell[4],Offer[4],EvapKg[4];
        for(int I=0;I<4;++I)
        {
            Cap[I]=CapacityKg(I);
            Shell[I]=Cap[I]*OuterFraction(I);
            Offer[I]=Supply[I]*AreaM2(I)*H;
            EvapKg[I]=Rates[I]*Evap*AreaM2(I)*H;
        }
        const double In=Offer[0]+Offer[1]+Offer[2]+Offer[3];
        auto& Z=Cloth.state.Zone;
        const auto Along=[&](int I,double Mix) {
            Connect(Z[I],Z[I+1],Cap[I],Cap[I+1],Shell[I],Shell[I+1],Mix);
        };
        for(int Tick=0;Tick<Count;++Tick)
        {
            B.IncomingKg+=In;
            double Free=0;
            for(int I=0;I<4;++I)
            {
                const double Available=Offer[I]+Free;
                Free=Available-Fill(Z[I],Available,Cap[I],Shell[I]);
                const double Mobile=std::max(0.,Z[I].Total()-D.heldFraction*Cap[I]);
                Free+=Remove(Z[I],Mobile*Drain);
                B.EvaporatedKg+=Remove(Z[I],EvapKg[I]);
                Exchange(Z[I].OuterKg,Z[I].LiningKg,Shell[I],Cap[I]-Shell[I],I ? SkirtMix:UpperMix);
            }
            B.RunoffKg+=Free;
            // Symmetric pair ordering avoids a preferred downward
            // direction for capillary transport. Gravity is above.
            Along(0,Seam);
            Along(2,Edge);
            Along(1,Panel);
            Along(2,Edge);
            Along(0,Seam);
            if(!In && Z[0].Total()+Z[1].Total()+Z[2].Total()+Z[3].Total()==0)break;
        }
        Publish();
        B.AfterKg=Stored();
        return B;
    }

    // Legacy Yard and shared five-argument path, also used by existing
    // tests. A liquid fraction is converted to a weather exposure once.
    void Step(float Dt,float Rain,float Immersion,float RelativeAir,float Effort)
    {
        if(!NeedsStep(Rain,Immersion) || Dt<=0)return;
        Advance({Dt,std::clamp(Rain,0.f,1.f),std::clamp(Immersion,0.f,1.f),
            std::max(0.f,RelativeAir),std::clamp(Effort,0.f,1.f),Profile().referenceC,
            FOrraPrecipitation::RelativeHumidity(Rain)});
    }
};

static_assert(FOrraMoisture::Valid(FOrraMoisture::Standard.data));
