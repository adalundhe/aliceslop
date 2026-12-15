#pragma once

#include <cmath>

// Simulation state shared by the playable character and the camera run.
// Seconds, cm/s, Celsius and [0,1] fractions. See ExertionReferences.md.
namespace Orra
{
namespace ExertionMath
{
inline float Unit(float X) { return X > 0.f ? (X < 1.f ? X : 1.f) : 0.f; }
inline float Ramp(float Low, float High, float X)
{
    const float T = Unit((X-Low)/(High-Low));
    return T*T*(3.f-2.f*T);
}
inline float Follow(float X, float Goal, float Dt, float Tau)
{
    return Unit(X + (Goal-X)*(-std::expm1(-Dt/Tau)));
}
// Exact update for constant recruitment and clearance rates per second.
inline float Pool(float X, float Gain, float Loss, float Dt)
{
    const float Rate = Gain+Loss;
    return Rate > 0.f ? Follow(X, Gain/Rate, Dt, 1.f/Rate) : X;
}
}

struct FExertion
{
    // Immediate gameplay channels. A high Legs value means more strain.
    float Burst=1.f, Legs=0.f, Form=1.f;
    // Continuous physiology and ventilation cues. Oxygen is uptake above
    // rest, Lactate is the excess pool, Warmth is local thermal readiness.
    float Oxygen=0.f, Lactate=0.f, Warmth=.80f, Breath=0.f;
    float Rhythm=0.f;
    // The action budget can refill before the physiological cost clears.
    float BurstDebt=0.f, HeartRate=60.f, HeatStress=0.f, CentralFatigue=0.f, Fuel=1.f;

    float Cold() const { return 1.f-ExertionMath::Ramp(.16f,.62f,Warmth); }
    float Heavy() const { return LegCue; }
    float Imbalance() const { return BalanceCue; }
    float CentralDrive() const
    {
        return 1.f-.26f*CentralFatigue-.17f*HeatStress-.11f*(1.f-Fuel);
    }
    float SprintScale() const
    {
        using namespace ExertionMath;
        return 1.f-.20f*Ramp(.19f,.99f,Legs)-.18f*Ramp(.35f,.98f,BurstDebt)
                 -.18f*Ramp(.08f,.88f,1.f-Fuel)-.16f*Ramp(.08f,.86f,CentralFatigue)
                 -.10f*Ramp(.02f,.86f,HeatStress)-.06f*Cold();
    }

    void Exposure(float Dt, float Wetness, float AmbientC)
    {
        if (!(Dt > 0.f) || !std::isfinite(AmbientC)) return;
        // Integrate heat production and environmental exchange together in Step.
        const float Wet = ExertionMath::Unit(Wetness);
        AmbientTarget = ExertionMath::Unit(.41f+.014f*AmbientC-.27f*Wet);
        CoolingRate = (1.f+Wet)/600.f;
        HotAir = ExertionMath::Ramp(23.f,40.f,AmbientC);
    }

    void Local(float LegFatigue, float TrunkFatigue, float ArmFatigue)
    {
        LocalLeg = ExertionMath::Unit(LegFatigue);
        LocalCore = ExertionMath::Unit(TrunkFatigue);
        LocalArm = ExertionMath::Unit(ArmFatigue);
    }

    float JumpScale() const
    {
        using namespace ExertionMath;
        return 1.f-.185f*Ramp(.23f,1.f,Legs)-.055f*Ramp(.24f,1.f,LocalLeg)
                 -.05f*Cold()-.06f*(1.f-Ramp(.01f,.16f,Burst))
                 -.13f*(1.f-SprintScale())-.09f*HeatStress;
    }
    float VaultScale() const
    {
        using namespace ExertionMath;
        return 1.f-.32f*Ramp(.22f,1.f,Legs)-.08f*LocalArm-.09f*(1.f-Form);
    }

    bool CanDash() const { return Ready(DashCost()); }
    bool CanLunge() const { return Ready(LungeCost()); }
    bool Dash()
    {
        if (!CanDash()) return false;
        Commit(DashCost(), .065f, .045f, .82f, .70f);
        return true;
    }
    bool Lunge()
    {
        if (!CanLunge()) return false;
        Commit(LungeCost(), .045f, .099f, .68f, .60f);
        return true;
    }
    void Jump(bool Linked)
    {
        // A linked takeoff converts the already paid run into flight.
        Commit(Linked ? 0.f : .155f, Linked ? .03f : .066f, .05f, .70f, .48f);
    }
    void Vault() { Commit(.115f, .128f, .105f, .68f, .45f); }
    void StepTransfer() { Commit(0.f, .04f, .025f, .34f, .20f); }
    bool Roll()
    {
        if (!Ready(.14f)) return false;
        Commit(.14f,.055f,.11f,.64f,.48f);
        return true;
    }
    // Part of a transfer already paid for. Wet clothing adds effort
    // without consuming the takeoff or landing credit a second time.
    void BreakRhythm() { Rhythm=ContactCredit=Hold=0.f; }
    void Carry(float Cost01)
    {
        const float Cost=ExertionMath::Unit(Cost01);
        Form=ExertionMath::Unit(Form-.14f*Cost);
        Pulse=ExertionMath::Unit(Pulse+.65f*Cost);
    }
    void Action(float Cost01)
    {
        const float Cost=ExertionMath::Unit(Cost01);
        if (Cost>0.f) Commit(.06f*Cost,0.f,.14f*Cost,.65f*Cost,.23f*Cost);
    }

    void Land(float DownCmS, float TravelCmS, float Alignment, bool ProtectedRoll)
    {
        using namespace ExertionMath;
        const float Speed = std::fabs(TravelCmS);
        const float Drop = Unit(std::fabs(DownCmS)/760.f);
        const float Braking = Unit(Speed/690.f)*(1.f-Unit(Alignment));
        const float Impact = Unit(Drop*Drop + .62f*Braking*Braking);
        // Preserve the cost of an excessive fall even with perfect heading.
        Rhythm = Ramp(130.f,310.f,Speed)*Ramp(.64f,.97f,Alignment)
               * (1.f-Ramp(ProtectedRoll ? 620.f : 480.f, 755.f, std::fabs(DownCmS)));
        Hold = ProtectedRoll ? 1.08f : .40f;
        ContactCredit=Rhythm;
        const float Shock = (ProtectedRoll ? .57f : 1.f)*Impact*(1.f-.94f*Rhythm);
        Legs = Unit(Legs+.36f*Shock);
        Form = Unit(Form-.19f*Shock-(ProtectedRoll ? .052f : 0.f));
        Pulse = Unit(Pulse+.36f*Impact);
    }

    void Step(float Dt, float SpeedCmS, bool Grounded, bool AllOut,
              float MuscleWork, float TrunkWork, float Alignment)
    {
        if (!(Dt>0.f) || !std::isfinite(Dt)) return;
        // Subdivide coupled responses, preserving elapsed time across hitches.
        const int Count = Dt <= 1.f/120.f ? 1 :
                          (Dt < 10.f ? static_cast<int>(std::ceil(120.f*Dt)) : 1200);
        const float Slice = Dt/static_cast<float>(Count);
        for (int I=0; I<Count; ++I)
            Advance(Slice, std::fabs(SpeedCmS), Grounded, AllOut, ExertionMath::Unit(MuscleWork),
                    ExertionMath::Unit(TrunkWork), ExertionMath::Unit(Alignment));
    }

private:
    friend struct FRecoveryAccess;
    float LocalLeg=0.f, LocalCore=0.f, LocalArm=0.f;
    float LegCue=0.f, BalanceCue=0.f;
    float AmbientTarget=.662f, CoolingRate=1.f/600.f, HotAir=0.f;
    float HeartReserve=0.f, Glycolytic=0.f, DriveSeconds=0.f;
    // A 1/120 s increment on an hours-long clock can be below one float ULP.
    double FuelUsed=0., NeuralLoad=0., ThermalLoad=0., RecoveryOxygen=0.;
    float Pulse=0.f, RefillDelay=0.f, Hold=0.f, ContactCredit=0.f;
    float Charge(float Price) const { return Price*(1.f-.30f*Rhythm); }
    float DashCost() const { return .25f+.038f*Cold(); }
    float LungeCost() const { return .22f+.031f*Cold(); }
    bool Ready(float Price) const
    {
        const float Due=Charge(Price);
        return Burst>=Due && BurstDebt+.84f*Due<=1.f && CentralDrive()>.55f;
    }

    void Commit(float Price, float Impact, float Instability, float EffortPulse, float Delay)
    {
        using namespace ExertionMath;
        const float Economy = Rhythm;
        BurstDebt=Unit(BurstDebt+.84f*Charge(Price));
        Burst=Unit(Burst-Charge(Price));
        Rhythm=0.f;
        Hold=0.f;
        Legs=Unit(Legs+Impact*(1.f-.965f*Economy));
        Form=Unit(Form-Instability*(1.f-.52f*Economy));
        Pulse=Unit(Pulse+EffortPulse*(1.f-.33f*Economy));
        if (RefillDelay < Delay) RefillDelay=Delay;
    }

    void Advance(float Dt, float Speed, bool Grounded, bool AllOut, float Work, float Core, float Alignment)
    {
        using namespace ExertionMath;
        const float Run = Grounded ? Ramp(260.f,565.f,Speed) : 0.f;
        const float Turn = Grounded ? (1.f-Alignment)*Ramp(60.f,350.f,Speed) : 0.f;
        const float Walk = Grounded ? Ramp(0.f,240.f,Speed) : 0.f;
        const float Drive = AllOut ? 1.f : 0.f;
        const float Demand = Unit(.18f*Walk+.41f*Run+.55f*Drive+.56f*Work+.27f*Core+.66f*Pulse);
        const float Hard = Ramp(.56f,.96f,Demand);
        const float Easy = Demand*(1.f-Hard);
        // Real elapsed seconds throughout. Use double precision for slow
        // reservoirs and exact gain/loss for a fixed level of demand.
        const auto LongPool=[Dt](double& State, double Gain, double Loss)
        {
            const double Rate=Gain+Loss;
            if (Rate>0.) State+=(Gain/Rate-State)*(-std::expm1(-Rate*Dt));
            return static_cast<float>(State);
        };
        const float Rest=1.f-Ramp(.08f,.48f,Demand);
        const float Active=Ramp(.08f,.92f,Demand);
        const float Burn=Active*Demand*Demand;
        FuelUsed+=Dt*(Burn/4800.-Rest/86400.);
        FuelUsed=FuelUsed<0. ? 0. : (FuelUsed>1. ? 1. : FuelUsed);
        Fuel=1.f-static_cast<float>(FuelUsed);
        Warmth=Pool(Warmth, .005f*Demand+CoolingRate*AmbientTarget,CoolingRate*(1.f-AmbientTarget),Dt);
        HeatStress=LongPool(ThermalLoad, (HotAir+.055f)*Burn/790., (1.-.75*HotAir)/850.);
        CentralFatigue=LongPool(NeuralLoad, Burn*(1.+HeatStress+FuelUsed)/2800., (1.-Hard)/1900.);
        const float Excess=LongPool(RecoveryOxygen,Burn/1100.,(1.-Hard)/680.);
        const float Uptake=Unit(Demand+.11f*Excess*(1.f-Demand));
        Oxygen=Follow(Oxygen,Uptake,Dt,Uptake>Oxygen ? 16.2f : 22.f);
        const float Deficit = Unit(Demand-Oxygen);
        HeartReserve=Follow(HeartReserve,Unit(.74f*Demand+.26f*Oxygen+.18f*HeatStress),
                            Dt,Demand>HeartReserve ? 18.f : 46.f);
        HeartRate=60.f+130.f*HeartReserve;
        Glycolytic=Pool(Glycolytic,Hard*(.009f+.041f*Deficit),.008f+.015f*Easy,Dt);
        Lactate=Follow(Lactate,Glycolytic,Dt,Glycolytic>Lactate ? 45.f : 1080.f/(1.f+1.9f*Easy));
        const float Ventilation=Unit(.54f*Demand+.22f*Oxygen+.11f*HeartReserve+.08f*Lactate
                                    +.12f*Deficit+.11f*HeatStress+.05f*Excess);
        Breath=Follow(Breath,Ventilation,Dt,Ventilation>Breath ? .88f : 7.f);

        // A committed dash has already paid for its first second. Forced
        // sustained drive beyond that still depletes both reserves.
        DriveSeconds=AllOut ? DriveSeconds+Dt : 0.f;
        const float Overrun=AllOut ? Unit((DriveSeconds-1.f)/Dt)*Dt : 0.f;
        const float DebtTau=32.f+65.f*Ramp(220.f,380.f,Speed)+36.f*Hard;
        BurstDebt=Unit(Follow(BurstDebt,0.f,Dt,DebtTau)+.19f*Overrun);
        Burst=Unit(Burst-.20f*Overrun);

        // Loaded trunk and arm support can erode poise with quiet feet.
        const float Load=.035f*Drive+.008f*Run+.035f*Turn+.011f*LocalLeg*Work;
        const float Recovery=.011f*(1.f-.75f*Run)*(1.f-.8f*Drive)*(1.f-.62f*Work);
        const float Residual=.32f*CentralFatigue+.28f*(1.f-Fuel);
        Legs=Pool(Legs,Load+Recovery*Residual,Recovery*(1.f-Residual),Dt);
        const float Instability=.046f*Core*Core+.049f*Turn+.024f*Drive
                               +.038f*Core*LocalCore+.019f*Work*LocalArm+.006f*CentralFatigue;
        Form=Pool(Form,.046f*(1.f-.85f*Core)*(1.f-.8f*Drive),Instability,Dt);
        LegCue=Follow(LegCue,Unit(Legs+.26f*LocalLeg),Dt,.23f);
        BalanceCue=Follow(BalanceCue,Unit(1.f-Form+.25f*LocalCore+.09f*LocalArm),Dt,.20f);

        const float ReadyTime=Dt>RefillDelay ? Dt-RefillDelay : 0.f;
        RefillDelay=RefillDelay>Dt ? RefillDelay-Dt : 0.f;
        if (AllOut && RefillDelay < .32f) RefillDelay=.32f;
        if (Grounded && !AllOut)
        {
            const float Recharge=(.55f+.06f*Oxygen)*(1.f-.94f*Run)*(1.f-.84f*Turn)
                                *(1.f-.38f*Hard)*(1.f-.13f*Cold());
            Burst=Unit(Burst+ReadyTime*Recharge);
        }
        if (Grounded && (Alignment < .60f || Speed < 75.f)) Hold=0.f;
        // Fade the last 80 ms and snap tiny timer residues to zero so a
        // transfer at the expiry boundary costs the same at all tick rates.
        Hold=Hold>Dt+.00001f ? Hold-Dt : 0.f;
        Rhythm=ContactCredit*Ramp(0.f,.08f,Hold);
        Pulse=Follow(Pulse,0.f,Dt,.80f);
    }
};
}

#include "OrraLocalFatigue.h"
