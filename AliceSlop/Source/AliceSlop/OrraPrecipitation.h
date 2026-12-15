#pragma once
#include "OrraResources/Precipitation.h"

// Input is the locally exposed, phase-weighted liquid fraction. The same
// rate feeds each receiving material once. A visual droplet count has no
// bearing on environmental flux or the mass of a simulated droplet.
struct FOrraPrecipitation
{
    static constexpr const auto& Profile=orra::resources::Precipitation::CoastalShower;
    static_assert(Profile.data.peakMmPerHour>=0 && Profile.data.weatherSecondsPerSecond>0 &&
        Profile.data.dryRelativeHumidity>=0 && Profile.data.wetRelativeHumidity<=1 &&
        Profile.data.dryRelativeHumidity<=Profile.data.wetRelativeHumidity);

    // One mm of water over one square metre is one kg at 1000 kg/m³.
    static constexpr float LiquidKgM2S(float Liquid)
    {
        return Profile.data.peakMmPerHour*Fraction(Liquid)/3600.f;
    }
    static constexpr float ReceivedKgM2S(float Liquid)
    {
        return LiquidKgM2S(Liquid)*Profile.data.weatherSecondsPerSecond;
    }
    static constexpr float RelativeHumidity(float Liquid)
    {
        const auto& P=Profile.data;
        return P.dryRelativeHumidity+(P.wetRelativeHumidity-P.dryRelativeHumidity)*Fraction(Liquid);
    }
private:
    static constexpr float Fraction(float x) {return x>0.f ? (x<1.f ? x:1.f) : 0.f;}
};
