#pragma once
#include "CoreMinimal.h"

// Clothing coordinates and speeds in cm and cm/s. These are tuning values
// for a lined skirt, not measured coefficients of the source costume.
struct FOrraFabricAir
{
    FVector Velocity{}; // body relative to air in the skirt's frame
    double Angular=0;   // radians/s around local up
    double Gather=0;    // projected area lost to tucked folds
    static constexpr double Density=1.2, MassPerArea=.62;

    static FVector Pressure(FVector RelativeAir,FVector Normal,double AreaRatio)
    {
        // Divide pressure times projected area by patch mass. The undeformed
        // area cancels. 0.01 converts the quadratic term to centimetres.
        const double Through=RelativeAir|Normal;
        const double K=.005*Density*AreaRatio/MassPerArea;
        const FVector Along=RelativeAir-Normal*Through;
        // Some shielding behind the upwind face and a small skin friction term.
        // Blend smoothly across grazing incidence.
        const double Cd=.88-.36*FMath::SmoothStep(-35.,35.,Through);
        return ((Normal*(Cd*Through*FMath::Abs(Through))+
                Along*(.044*Along.Size()))*K).GetClampedToMaxSize(5800.);
    }
    FVector Acceleration(FVector Position,FVector Normal,FVector GuideSpeed,double AreaRatio) const
    {
        const FVector Rotating(-Angular*Position.Y,Angular*Position.X,0);
        return Pressure(-Velocity-Rotating-GuideSpeed,Normal,AreaRatio*(1.-.60*Gather));
    }
};
