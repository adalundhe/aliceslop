#pragma once
#include "CoreMinimal.h"
#include "OrraTissueData.h"

namespace Orra
{
// SI except for the normalized path length. Each actuator owns both a
// delayed motor command and a separate delayed stretch feedback signal.
// Use the same internal clock at gameplay, film and solver frame rates.
struct FMotorUnit
{
    static constexpr double Tick=1./240.;
    static constexpr int Steps=32;
    float Command[Steps]{},Feedback[Steps]{};
    int Head=0;
    double Accumulator=0., Activation=0., Stretch=0., Speed=0., Force=0., Energy=0.;
    double Ratio=1., Previous=1., FibreRate=0., Braking=0.;
    bool Ready=false;

    double Delayed(const float* Signal,double Seconds) const
    {
        const double T=FMath::Clamp(Seconds/Tick,0.,double(Steps-2));
        const int I=int(T);
        const int J=(Head-I+Steps)%Steps;
        return FMath::Lerp(double(Signal[J]),double(Signal[(J+Steps-1)%Steps]),T-I);
    }
    double Advance(const OrraTissue::FUnit& U,double Demand,double Length,double Dt,bool Reset,double Available=1.)
    {
        Demand=FMath::Clamp(Demand,0.,1.);
        // Reduced active fibre capacity enters the series solve, before
        // tendon extension, braking power or stored energy are computed.
        const double Peak=U.PeakN*FMath::Clamp(Available,0.,1.);
        Length=FMath::Clamp(Length,.5,1.55);
        if(Reset || !Ready)
        {
            *this=FMotorUnit{};
            Ready=true;
            Previous=Ratio=Length;
            for(float& X:Command)X=float(Demand);
            Activation=Demand;
            Force=Peak*Activation;
            Stretch=FMath::Min(.09*U.SlackM,Force/U.StiffNPerM);
            Energy=.5*U.StiffNPerM*Stretch*Stretch;
            return Force;
        }
        if(Dt<=0.)return Force;
        const double Duration=FMath::Min(Dt,.25);
        const double Start=Ratio;
        const double Mass=U.MuscleKg+U.TendonKg/3.;
        const double Path=U.OptimalM+U.SlackM;
        Accumulator+=Duration;
        while(Accumulator+1.e-10>=Tick)
        {
            Accumulator-=Tick;
            const double Now=FMath::Lerp(Start,Length,FMath::Clamp(1.-Accumulator/Duration,0.,1.));
            const double V=(Now-Previous)*Path/Tick;
            Previous=Now;
            const double Fibre=1.+((Now-1.)*Path-Stretch)/U.OptimalM;
            const double Rate=FMath::Clamp((V-Speed)/U.OptimalM,-8.,8.);
            FibreRate=Rate;
            Head=(Head+1)%Steps;
            Command[Head]=float(Demand);
            Feedback[Head]=float(FMath::Clamp(.24*(Fibre-1.)+.023*Rate,0.,.18));
            const double Drive=FMath::Clamp(Delayed(Command,U.Delay)+
                Delayed(Feedback,U.Reflex)*FMath::Min(1.,3.*Activation),0.,1.);
            const double Time=Drive>Activation?U.Rise:U.Fall;
            Activation+=(Drive-Activation)*(1.-FMath::Exp(-Tick/Time));
            // Shortening loses force, active lengthening brakes and
            // stretches the elastic element. Limit very short chords at folds.
            const double Capacity=FMath::Max(.32,FMath::Exp(-4.2*FMath::Square(Fibre-1.)));
            const double Passive=FMath::Min(.16,1.45*FMath::Square(FMath::Max(0.,Fibre-1.06)));
            // The fibre velocity is the path velocity minus the NEW series
            // velocity. Using last tick's value here makes a stiff Achilles
            // alternate between eccentric and concentric under steady load.
            // Solve the monotone series equilibrium on the physical interval.
            const double Slope=Mass/Tick+U.DampingNsPerM+Tick*U.StiffNPerM;
            const double Constant=U.StiffNPerM*Stretch-Mass*Speed/Tick-U.PeakN*Passive;
            const double ActiveN=Peak*Activation*Capacity;
            double Lo=-Stretch/Tick,Hi=(.09*U.SlackM-Stretch)/Tick;
            double Trial=FMath::Clamp(Speed,Lo,Hi);
            for(int Iter=0;Iter<9;Iter++)
            {
                const double R=(V-Trial)/U.OptimalM;
                const double Gain=R>=0.?1.+(U.Eccentric-1.)*R/(3.+R):
                    FMath::Max(.32,(1.+R/11.)/(1.-.15*R));
                const double Gradient=R>=0.?3.*(U.Eccentric-1.)/FMath::Square(3.+R):
                    Gain>.32?(1./11.+.15)/FMath::Square(1.-.15*R):0.;
                const double Residual=Slope*Trial+Constant-ActiveN*Gain;
                if(FMath::Abs(Residual)<1.e-7)break;
                if(Residual>0.)Hi=Trial;else Lo=Trial;
                const double Next=Trial-Residual/(Slope+ActiveN*Gradient/U.OptimalM);
                Trial=Next<Lo || Next>Hi?.5*(Lo+Hi):Next;
            }
            Speed=Trial;
            FibreRate=(V-Speed)/U.OptimalM;
            const double New=FMath::Clamp(Stretch+Tick*Speed,0.,.09*U.SlackM);
            Stretch=New;
            Force=U.StiffNPerM*Stretch;
            Energy=.5*Force*Stretch;
            Braking=FMath::Max(0.,V-Speed)*Force;
        }
        Ratio=Length;
        return Force;
    }
};
}
