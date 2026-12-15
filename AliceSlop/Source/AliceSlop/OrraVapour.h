#pragma once
#include <cmath>

// FAO 56, equation 11. Temperature in Celsius and pressure in kPa.
struct FOrraVapour
{
    static double SaturationKPa(double Celsius)
    {
        return .6108*std::exp(17.27*Celsius/(Celsius+237.3));
    }
};
