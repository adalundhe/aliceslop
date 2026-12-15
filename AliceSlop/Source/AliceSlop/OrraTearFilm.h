#pragma once
#include <cmath>

namespace Orra
{
// Optical response to a measured wet-margin closure. No control over the
// lids themselves. See Art/Anatomy/Nell-Gaze.md for units and observations.
struct FTearFilm
{
    static constexpr double SettleSeconds=1.05;
    double Fresh=0., RiseMm=0.;
    double LastTime=-1., Released=-2.;
    bool Sealed=false;

    static double Ramp(double T)
    {
        return T<=0. ? 0. : T>=1. ? 1. : T*T*(3.-2.*T);
    }

    void Step(double Time,double ApertureMm,bool Cut)
    {
        if(Cut || LastTime<0. || Time<LastTime)
        {
            Sealed=false;
            Released=Time-2.;
        }
        LastTime=Time;
        // Hysteresis avoids repeated wetting from small changes near seal.
        if(ApertureMm<1.5)Sealed=true;
        else if(Sealed && ApertureMm>=2.)
        {
            Sealed=false;
            Released=Time;
        }
        const double Age=Time-Released;
        // The lid obscures the film while closed. Soften its reappearance
        // with both time and actual opening, including at low frame rates.
        Fresh=Ramp(Age/.085)*Ramp((ApertureMm-2.)/5.)*(1.-Ramp(Age/SettleSeconds));
        RiseMm=Fresh>0. ? 2.*(1.-std::exp(-Age/.23)) : 0.;
    }

    double Slope(double LowMm,double HighMm) const
    {
        if(Fresh<=0. || LowMm<=-.4 || LowMm>=3.7 || HighMm<=.18)return 0.;
        // The shared pixel shader owns the .272 mm strip. Filter the
        // transient curvature across neighbouring globe samples. The
        // upper portion relaxes first as the film spreads upward.
        const double Rim=Ramp((LowMm+.4)/.54)*(1.-Ramp((LowMm-.14)/.72));
        const double Edge=(LowMm-.136)/.4;
        const double Front=(LowMm-RiseMm)/1.5;
        const double Wave=Front*(1.-Ramp(std::abs(Front)))*Ramp(LowMm/.58);
        return Fresh*Ramp((HighMm-.18)/1.2)*(.021*Rim*Edge+.009*Wave);
    }
};
}
