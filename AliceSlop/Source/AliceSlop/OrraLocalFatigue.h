#pragma once

#include <algorithm>
#include <cmath>

namespace Orra
{
struct FExertion;
enum class EFatigueJoint { General, Shoulder, Elbow, Hand, Trunk, Hip, Knee, Ankle };

// One instance per actuator. Times in seconds, fractions of fresh capacity.
// See LocalFatigueReferences.md for model, rates and simulation assumptions.
struct FLocalFatigue
{
    float Resting=1.f, Active=0.f, Fatigued=0.f;
    float Fast=0.f, Slow=0.f, Damage=0.f, Load=0.f;
    float Capacity() const { return 1.f-Load; }
    bool CanHold(float Requested) const { return Requested<=Capacity(); }

    // Requested is the target before the peripheral force limit. Replacing
    // it with the delivered force would make a failing hold self-unload.
    void Step(float Dt, float Requested, float ForceFraction, float LengthRate,
              float FastShare, const FExertion&, EFatigueJoint Joint=EFatigueJoint::General)
    {
        if(!(Dt>0.f) || !std::isfinite(Dt) || !std::isfinite(Requested) ||
           !std::isfinite(ForceFraction) || !std::isfinite(LengthRate) || !std::isfinite(FastShare))return;
        const double Share=Unit(FastShare), Drive=Unit(Requested);
        const double Lengthening=Unit(LengthRate/4.), Shortening=Unit(-LengthRate/4.);
        const double Cost=1.+.35*Shortening-.38*Lengthening;
        const FRates Rates=ForJoint(Joint);
        const double Extra=Joint==EFatigueJoint::Hand?29.:14.;
        // Integrate long calls on the same clock as the live solver. After
        // release, use coarser intervals only once recruitment has settled.
        double Remaining=Dt;
        while(Remaining>0.)
        {
            const double Tick=RestSeconds>=2. && Drive==0.?1.:double(1.f/120.f);
            const double H=std::min(Remaining,std::max(Tick,double(Dt)/1000000.));
            const double Recruit=-std::expm1(-10.*H);
            RestSeconds=Drive<.05?RestSeconds+H:0.;
            const double Relief=Unit(1.-Drive/.05)*Unit((120.-RestSeconds)/90.);
            const double Recovery=-std::expm1(-Rates.R*(1.+Extra*Relief)*H);
            const double Target=Unit(Drive/(1.-Loss));
            // Recruit in proportion to each cohort's size. As one empties
            // let the other take up the unmet portion of the same request.
            const double FastGap=std::max(0.,Target+Rapid.F-1.)*Share;
            const double SlowGap=std::max(0.,Target+Enduring.F-1.)*(1.-Share);
            Rapid.Move(Target+(Share>0.?SlowGap/Share:0.),Recruit,Recovery,1.27*Rates.F*Cost*H);
            Enduring.Move(Target+(Share<1.?FastGap/(1.-Share):0.),Recruit,Recovery,.77*Rates.F*Cost*H);
            const double Working=Share*Rapid.A+(1.-Share)*Enduring.A;
            // Lengthening costs less immediate recruitment energy. Only
            // loaded active lengthening adds a longer-lived force deficit.
            const double Stress=Working*Unit(ForceFraction)*Lengthening;
            const double Gain=.006*Stress*Stress;
            const double Rate=Gain+std::log(2.)/14400.;
            Loss+=(.30*Gain/Rate-Loss)*(-std::expm1(-Rate*H));
            Remaining-=H;
        }
        Publish(Share);
    }

private:
    friend struct FRecoveryAccess;

    // A restored cohort must expose its force loss before the first push.
    void Publish(double Share)
    {
        Fast=float(Rapid.F);
        Slow=float(Enduring.F);
        Active=float(Share*Rapid.A+(1.-Share)*Enduring.A);
        Fatigued=float(Share*Rapid.F+(1.-Share)*Enduring.F);
        Resting=std::max(0.f,1.f-Fatigued-Active);
        Damage=float(Loss);
        Load=Fatigued+(1.f-Fatigued)*Damage;
    }

    struct FRates { double F,R; };
    static FRates ForJoint(EFatigueJoint Joint)
    {
        switch(Joint)
        {
        case EFatigueJoint::Shoulder:return {.01820,.00168};
        case EFatigueJoint::Elbow:return {.00912,.00094};
        case EFatigueJoint::Hand:return {.00980,.00064};
        case EFatigueJoint::Trunk:return {.00755,.00075};
        case EFatigueJoint::Knee:return {.01500,.00149};
        case EFatigueJoint::Ankle:return {.00589,.00058};
        default:return {.00970,.00091}; // Hip has no separate fit in this set.
        }
    }
    static double Unit(double X) { return std::clamp(X,0.,1.); }
    struct FCohort
    {
        // Resting is always 1-A-F. Each substep transfers only from
        // available units, so a transfer never creates or discards mass.
        double A=0., F=0.;
        void Move(double Target, double Recruit, double Recovery, double Dose)
        {
            A+=(std::min(Target,1.-F)-A)*Recruit;
            const double Spent=A*(-std::expm1(-Dose));
            F+=Spent-F*Recovery;
            A-=Spent;
        }
    };
    FCohort Rapid, Enduring;
    double Loss=0., RestSeconds=0.;
};
}
