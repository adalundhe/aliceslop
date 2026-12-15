#pragma once
#include "OrraMotor.h"
#include "OrraMuscleData.h"

namespace Orra
{
// Reduced stance model, separate from the render-rate deformation state.
// Predict the force envelope on the simulation clock, including in a copy
// used to reserve a real takeoff surface. No renderer state affects play.
struct FGroundRecruitment
{
    TArray<FMotorUnit> Stance;
    double Available[8]{1.,1.,1.,1.,1.,1.,1.,1.};
    double LastForceN=0.,StoredJ=0.,AbsorbedW=0.;
    static constexpr int Groups[]={OrraMuscle::GluteMax,OrraMuscle::Vastus,OrraMuscle::Calf,OrraMuscle::Hamstring};
    double Capacity(double Request,double Speed,bool Brake,double Dt)
    {
        // Estimated moment arms divided by effective support levers. These
        // project internal tension to the travel axis, not a measured GRF.
        constexpr double Push[]={.083,.055,.077,.027},Stop[]={.058,.090,.043,.068};
        const double* Ratio=Brake?Stop:Push;
        constexpr int Count=UE_ARRAY_COUNT(Groups)*2;
        if(Stance.IsEmpty())Stance.SetNum(Count);
        // Increase recruitment to meet a force target while reserve permits.
        double Max=0.;
        for(int I=0;I<Count;I++)Max+=Ratio[I/2]*OrraTissue::Limb[Groups[I/2]][I%2].PeakN*Available[I];
        const double Demand=FMath::Clamp(Request/FMath::Max(1.e-6,Max),0.,1.);
        LastForceN=StoredJ=AbsorbedW=0.;
        for(int I=0;I<Count;++I)
        {
            const auto& U=OrraTissue::Limb[Groups[I/2]][I%2];
            auto& M=Stance[I];
            if(!M.Ready)M.Advance(U,0.,1.,0.,true);
            // Shorten against acceleration, yield eccentrically on arrest.
            const double Offset=(Brake?.033:-.024)*FMath::Clamp(Speed/540.,0.,1.)*Demand;
            const double Target=1.+Offset*U.OptimalM/(U.OptimalM+U.SlackM);
            const double Length=FMath::Lerp(M.Ratio,Target,1.-FMath::Exp(-Dt/U.Fall));
            LastForceN+=Ratio[I/2]*M.Advance(U,Demand,Length,Dt,false,Available[I]);
            StoredJ+=M.Energy;
            AbsorbedW+=M.Braking;
        }
        return LastForceN;
    }
};
}
