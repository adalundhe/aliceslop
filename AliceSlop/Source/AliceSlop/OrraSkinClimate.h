#pragma once

#include "OrraExertion.h"

// Relative film coverage, independent of rain, grime and the saved sebum
// map. Taylor & Machado-Moreira (PMID 23849497) report high forehead flow.
// Smith & Havenith (PMID 22811031) found regional differences in trained
// women. The four regions, rates and gains here are visual approximations.
struct FOrraSkinClimate
{
    float Forehead=0.f, Nose=0.f, Cheek=0.f, Chin=0.f;
    float LastTime=-1.f;

    // Use simulation seconds. A repeated draw or camera cut cannot advance
    // evaporation. A rewound simulation starts with clean skin.
    void Step(float Time,const Orra::FExertion& Body)
    {
        using namespace Orra::ExertionMath;
        if(!std::isfinite(Time))return;
        if(LastTime<0.f || Time<LastTime)
        {
            Forehead=Nose=Cheek=Chin=0.f;
            LastTime=Time;
            return;
        }
        const float Dt=Time-LastTime;
        if(!(Dt>0.f))return;
        LastTime=Time;
        const float Metabolic=.53f*Body.Oxygen+.28f*Body.Breath+
            .19f*Ramp(78.f,174.f,Body.HeartRate);
        const float Heat=Unit(Metabolic*(1.f-.65f*Body.Cold())+.56f*Body.HeatStress);
        // Deposition uses uncovered area. Evaporation continues through
        // recovery. Pool integrates both terms exactly for constant load.
        Forehead=Pool(Forehead,Ramp(.13f,.83f,Heat)/8.f,1.f/43.f,Dt);
        Nose=Pool(Nose,Ramp(.18f,.91f,Heat)/13.f,1.f/31.f,Dt);
        Cheek=Pool(Cheek,Ramp(.27f,.98f,Heat)/22.f,1.f/24.f,Dt);
        Chin=Pool(Chin,Ramp(.21f,.95f,Heat)/17.f,1.f/28.f,Dt);
    }

    // M_NellFace multiplies this shared drive by NellWindowResponse.B.
    // Independent local adjustments to relief and flow travel in UV1/2.
    float Film() const {return .38f*Forehead+.17f*Nose+.32f*Cheek+.13f*Chin;}
};
