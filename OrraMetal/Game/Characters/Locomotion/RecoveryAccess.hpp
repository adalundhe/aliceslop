#pragma once
#include "Game/Characters/Locomotion/Recovery.hpp"
#include "OrraExertion.h"
#include "OrraLocalFatigue.h"

namespace Orra {
// Rig validates the entire record before restoring it. The engine owns
// SkinFlush, the path ordering and the stance capacity cache.
struct FRecoveryAccess {
	static orra::Recovery Save( const FExertion& e ) {
		orra::Recovery r;
		r.burst = e.Burst;
		r.legs = e.Legs;
		r.form = e.Form;
		r.oxygen = e.Oxygen;
		r.lactate = e.Lactate;
		r.warmth = e.Warmth;
		r.breath = e.Breath;
		r.burstDebt = e.BurstDebt;
		r.localLeg = e.LocalLeg;
		r.localCore = e.LocalCore;
		r.localArm = e.LocalArm;
		r.legCue = e.LegCue;
		r.balanceCue = e.BalanceCue;
		r.heartReserve = e.HeartReserve;
		r.glycolytic = e.Glycolytic;
		r.pulse = e.Pulse;
		r.refillDelay = e.RefillDelay;
		r.fuelUsed = e.FuelUsed;
		r.neuralLoad = e.NeuralLoad;
		r.thermalLoad = e.ThermalLoad;
		r.recoveryOxygen = e.RecoveryOxygen;
		return r;
	}

	static orra::Recovery::Path Save( const FLocalFatigue& f ) {
		return { f.Rapid.A, f.Rapid.F, f.Enduring.A, f.Enduring.F, f.Loss, f.RestSeconds };
	}

	static void Restore( const orra::Recovery& r, FExertion& e ) {
		// A stopped start clears transfer credit and all-out duration.
		// Exposure will be sampled from the current site on the next tick.
		e = {};
		e.Burst = r.burst;
		e.Legs = r.legs;
		e.Form = r.form;
		e.Oxygen = r.oxygen;
		e.Lactate = r.lactate;
		e.Warmth = r.warmth;
		e.Breath = r.breath;
		e.BurstDebt = r.burstDebt;
		e.LocalLeg = r.localLeg;
		e.LocalCore = r.localCore;
		e.LocalArm = r.localArm;
		e.LegCue = r.legCue;
		e.BalanceCue = r.balanceCue;
		e.HeartReserve = r.heartReserve;
		e.Glycolytic = r.glycolytic;
		e.Pulse = r.pulse;
		e.RefillDelay = r.refillDelay;
		e.FuelUsed = r.fuelUsed;
		e.NeuralLoad = r.neuralLoad;
		e.ThermalLoad = r.thermalLoad;
		e.RecoveryOxygen = r.recoveryOxygen;
		// Match Advance's rounding without consuming a simulation tick.
		e.Fuel = 1.f - float( e.FuelUsed );
		e.CentralFatigue = float( e.NeuralLoad );
		e.HeatStress = float( e.ThermalLoad );
		e.HeartRate = 60.f + 130.f * e.HeartReserve;
	}

	static void Restore( const orra::Recovery::Path& p, float fastShare, FLocalFatigue& f ) {
		f.Rapid = { p.rapidActive, p.rapidFatigued };
		f.Enduring = { p.enduringActive, p.enduringFatigued };
		f.Loss = p.loss;
		f.RestSeconds = p.restSeconds;
		f.Publish( FLocalFatigue::Unit( fastShare ) );
	}
};
} // namespace Orra
