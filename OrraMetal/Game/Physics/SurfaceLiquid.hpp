#pragma once
#include "Game/Physics/LiquidStorage.hpp"
#include "Engine/Physics/Thermo/WaveModes.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

// SI. Surface owners keep the authoritative liquid charge. Numbers per
// unit area in this file partition or request that same charge. They
// never create a second supply in pores, on the skin or at a contact.
namespace orra::physics::wetting {
inline constexpr double gravity = 9.80665;

struct Fluid {
	double densityKgM3, viscosityPaS, tensionNm, kelvin;
	double nu() const { return viscosityPaS / densityKgM3; }
	bool valid() const {
		return densityKgM3 > 0 && viscosityPaS > 0 && tensionNm >= 0 && kelvin > 0 &&
			   std::isfinite( densityKgM3 + viscosityPaS + tensionNm + kelvin );
	}
	static Fluid at( const liquids::Properties& d ) {
		const Fluid f{ d.densityKgM3, d.viscosityPaS, d.tensionNm, d.kelvin };
		if ( !f.valid() )
			throw std::invalid_argument( "Missing liquid properties" );
		return f;
	}
	static Fluid at( const liquids::storage::Pool& p ) {
		const Fluid f{ p.densityKgM3, p.viscosityPaS, p.tensionNm, p.phase.kelvin };
		if ( !( p.phase.liquidKg > 0 && f.valid() ) )
			throw std::invalid_argument( "No mobile phase" );
		return f;
	}
	water::Dispersion mode( double k, double depthM, double normal ) const {
		return water::modes::surface( k, depthM, normal, densityKgM3, tensionNm, viscosityPaS );
	}
};
struct Regime {
	double reynolds, weber, capillary, bond, froude;
};
inline Regime regime( Fluid f, double velocityMps, double lengthM, double acceleration ) {
	if ( !( f.valid() && lengthM > 0 && acceleration > 0 &&
			std::isfinite( velocityMps + lengthM + acceleration ) && f.tensionNm > 0 ) )
		throw std::invalid_argument(
			"Surface regime needs a positive length, tension and restoring acceleration" );
	const double speed = std::abs( velocityMps );
	return { speed * lengthM / f.nu(), f.densityKgM3 * speed * speed * lengthM / f.tensionNm,
			 f.viscosityPaS * speed / f.tensionNm,
			 f.densityKgM3 * acceleration * lengthM * lengthM / f.tensionNm,
			 speed / std::sqrt( acceleration * lengthM ) };
}

// The angles belong to a solid / liquid pair. A substitution such as
// glycerol on metal needs its own angles, even if both fills share a bed.
struct Angles {
	double advancingCos, recedingCos;
	static Angles degrees( double advancing, double receding ) {
		if ( !( receding >= 0 && receding <= advancing && advancing <= 180 ) )
			throw std::invalid_argument( "Invalid contact angle interval" );
		constexpr double rad = std::numbers::pi / 180.;
		return { std::cos( advancing * rad ), std::cos( receding * rad ) };
	}
	// Force per length along the contact line. The width projected on a
	// traversal belongs to geometry, not to this property of the pair.
	double retentionNm( Fluid f ) const { return f.tensionNm * ( recedingCos - advancingCos ); }
	double suctionPa( Fluid f, double radiusM, bool advancing ) const {
		if ( !( radiusM > 0 ) )
			throw std::invalid_argument( "Unknown pore radius" );
		return 2 * f.tensionNm * ( advancing ? advancingCos : recedingCos ) / radiusM;
	}
};
enum class Branch : unsigned char { Dry, Pinned, Advancing, Receding, Saturated };
struct Motion {
	double signedDrivingN{}, resistedN{};
	Branch branch{};
};
inline Motion front( Angles angle, Fluid fluid, double forceN, double widthM ) {
	if ( !( widthM >= 0 && fluid.valid() && std::isfinite( forceN + widthM ) ) )
		throw std::invalid_argument( "Invalid contact line" );
	const double pin = widthM * angle.retentionNm( fluid );
	const double held = std::clamp( forceN, -pin, pin );
	return { forceN - held, held,
			 forceN > pin	 ? Branch::Advancing
			 : forceN < -pin ? Branch::Receding
							 : Branch::Pinned };
}
inline double shearPa( Fluid f, double depthM, double slipMps, double normal, double manningN ) {
	if ( !( depthM > 0 ) )
		return 0;
	const double tau = 3. * f.viscosityPaS * std::abs( slipMps ) / depthM +
					   f.densityKgM3 * normal * manningN * manningN * slipMps * slipMps / std::cbrt( depthM );
	return std::copysign( tau, slipMps );
}
// A capillary store and a connected, gravity-draining store. The
// microscopic coat excludes actual surveyed depressions. All capacities
// are distances per unit projected area. Sorptivity and conductivity
// are with respect to the measured reference liquid of the given pair.
struct Porous {
	double connectedM{}, capillaryM{}, coatM{}, sorptivityMRootS{}, conductivityMps{};
	static Porous make( double thicknessM, double connected, double capillary, double retainedMm,
						double sorptivityKgM2RootS, double conductivity, Fluid reference ) {
		if ( !( reference.valid() && thicknessM >= 0 && connected >= 0 && connected <= 1 && capillary >= 0 &&
				capillary <= connected && retainedMm >= 0 && sorptivityKgM2RootS >= 0 && conductivity >= 0 &&
				std::isfinite( thicknessM + retainedMm + sorptivityKgM2RootS + conductivity ) &&
				( connected > 0 || ( !sorptivityKgM2RootS && !conductivity ) ) ) )
			throw std::invalid_argument( "Invalid pore or coating law" );
		return { connected * thicknessM, capillary * thicknessM, .001 * retainedMm,
				 sorptivityKgM2RootS / reference.densityKgM3, conductivity };
	}
	Porous condition( Fluid reference, Fluid actual, double normal ) const {
		if ( !( normal >= 0 && std::isfinite( normal ) && reference.tensionNm > 0 && reference.valid() &&
				actual.valid() ) )
			throw std::invalid_argument( "Invalid surface reference" );
		auto result = *this;
		// Lucas-Washburn scaling for the same wetting geometry, Darcy
		// conductivity scaling for the same intrinsic permeability.
		result.sorptivityMRootS *= std::sqrt( ( actual.tensionNm / reference.tensionNm ) *
											  ( reference.viscosityPaS / actual.viscosityPaS ) );
		result.conductivityMps *= ( reference.nu() / actual.nu() ) * ( normal / gravity );
		return result;
	}
};
struct Storage {
	double poreM{}, coatM{}, mobileM{}, percolatedM{};
	double retainedM() const { return poreM + coatM; }
	double remainingM() const { return retainedM() + mobileM; }
	double sumM() const { return remainingM() + percolatedM; }
};
// totalM includes the liquid already in pores. An old ice fraction and
// any vapor have been removed by the thermodynamic owner before entry.
// A closed backing limits transmission but may still take up water.
inline Storage divide( const Porous& law, double totalM, double priorPoreM, double seconds,
					   double creditM = std::numeric_limits<double>::infinity() ) {
	if ( !( seconds >= 0 && priorPoreM >= 0 && totalM >= 0 && creditM >= 0 &&
			std::isfinite( seconds + priorPoreM + totalM ) ) )
		throw std::invalid_argument( "Invalid liquid partition" );
	const double previous = std::min( { priorPoreM, totalM, law.connectedM } );
	const double S2t = law.sorptivityMRootS * law.sorptivityMRootS * seconds;
	// Evaluate sqrt(I²+S²dt)-I via its conjugate to retain slow wicking.
	double wick = 0.;
	if ( previous < law.capillaryM && S2t > 0 )
		wick =
			std::min( law.capillaryM - previous, S2t / ( std::sqrt( previous * previous + S2t ) + previous ) );
	const double travel = law.conductivityMps * seconds;
	const double entering = std::min( totalM - previous, wick + travel );
	const double through =
		std::min( { travel, creditM, std::max( 0., previous + entering - law.capillaryM ) } );
	const double pore = std::min( law.connectedM, std::max( 0., previous + entering - through ) );
	const double top = std::max( 0., totalM - through - pore );
	const double coat = std::min( top, law.coatM );
	return { pore, coat, top - coat, through };
}
// The effective wetted flow area per metre of face and hydraulic
// depth are distinct. Pressure and impulse are extensive in the former.
// Project the unresolved part of physical relief onto the viscous
// conductance. The surveyed triangles already own all larger slopes.
// A two-gap estimate with equal areas uses the geometric mean of the
// parallel and series conductances of films at d(1 +/- a), each ~h^3.
// The series combination of the relief and the available mean depth
// bounds a below one. This is a closure, not a measured roughness law.
template <class T> inline T viscousMobility( T depth, T relief ) {
	if ( !( depth > 0 ) )
		return 0;
	if ( !( relief > 0 ) )
		return 1;
	const T r = depth / ( depth + relief );
	const T gap = r * ( T( 2 ) - r );
	return gap * std::sqrt( gap );
}
// Linear no-slip shear and an independently fitted quadratic roughness
// term. Use the positive implicit root. Either term can dominate without
// a change of equation, a depth cut or a Reynolds-number switch.
template <class T> inline T resisted( T q, T areaM, T h, T gravityN2, T dt, T viscosity ) {
	if ( !( h > 0 && areaM > 0 ) )
		return 0;
	const T linear = T( 1 ) + T( 3 ) * viscosity * dt / ( h * h );
	if ( !gravityN2 || !q )
		return q / linear;
	const T an = dt * gravityN2 / ( areaM * h * std::cbrt( h ) );
	return T( 2 ) * q / ( linear + std::sqrt( linear * linear + T( 4 ) * an * std::abs( q ) ) );
}
struct Resistance {
	double velocityMps{}, bedImpulseNsM2{}, dissipatedJm2{}, shearPa{};
};
// A translating bed exchanges momentum with the sheet. Dissipated
// energy is relative to the support. It excludes the bed's own work.
inline Resistance slip( Fluid f, double depthM, double velocityMps, double supportMps, double gravityNormal,
						double n, double seconds ) {
	if ( !( f.valid() && depthM > 0 && gravityNormal >= 0 && n >= 0 && seconds > 0 &&
			std::isfinite( depthM + velocityMps + supportMps + gravityNormal + n + seconds ) ) )
		throw std::invalid_argument( "Invalid moving liquid support" );
	const double before = velocityMps - supportMps;
	const double after =
		resisted( before * depthM, depthM, depthM, gravityNormal * n * n, seconds, f.nu() ) / depthM;
	const double impulse = f.densityKgM3 * depthM * ( before - after );
	return { supportMps + after, impulse, .5 * impulse * ( before + after ), impulse / seconds };
}

// One sediment class. A dry deposit, remaining base and suspension
// are stores. Erosion and deposition are signed internal transfers,
// never additional stores. Loading and inventory are in kg/m².
struct Grain {
	double diameterM{}, particleKgM3{}, criticalPa{}, erodeKgM2SPa{}, depositPa{};
	double specificWorkJkg{};
	bool valid() const {
		return diameterM > 0 && particleKgM3 > 0 && criticalPa >= 0 && erodeKgM2SPa >= 0 && depositPa >= 0 &&
			   depositPa <= criticalPa && specificWorkJkg >= 0 &&
			   std::isfinite( diameterM + particleKgM3 + criticalPa + erodeKgM2SPa + depositPa +
							  specificWorkJkg );
	}
	double fallMps( Fluid f, double normal ) const {
		if ( !( normal >= 0 && std::isfinite( normal ) && valid() && f.valid() ) )
			throw std::invalid_argument( "Invalid settling state" );
		// Ferguson & Church, natural-grain form. A floating particle
		// requires a surface carrier and gets zero downward settlement.
		const double reduced = std::max( 0., particleKgM3 / f.densityKgM3 - 1. ) * normal;
		return reduced * diameterM * diameterM /
			   ( 20. * f.nu() + std::sqrt( .75 * 1.1 * reduced * diameterM * diameterM * diameterM ) );
	}
};
struct Transport {
	double detached{}, resuspended{}, settled{}, workJm2{};
};
struct Stock {
	double bed{}, loose{}, suspended{};
	bool valid() const {
		return bed >= 0 && loose >= 0 && suspended >= 0 && std::isfinite( bed + loose + suspended );
	}
	double total() const { return bed + loose + suspended; }
	// Caller supplies a measured dissipation budget and local wet area.
	// Untouched dry solid cannot become suspended at rest. Only remove
	// loose grains from the stock before reaching the parent surface.
	Transport exchange( const Grain& grain, Fluid f, double normal, double depthM, double wet, double stressPa,
						double dissipationJm2, double seconds ) {
		if ( !( valid() && grain.valid() && f.valid() && normal >= 0 && depthM >= 0 && wet >= 0 && wet <= 1 &&
				seconds >= 0 && dissipationJm2 >= 0 &&
				std::isfinite( normal + depthM + stressPa + seconds + dissipationJm2 ) ) )
			throw std::invalid_argument( "Invalid surface exchange" );
		Transport r;
		if ( !( depthM > 0 && wet > 0 ) ) {
			r.settled = suspended;
			loose += suspended;
			suspended = 0;
			return r;
		}
		if ( !( seconds > 0 ) )
			return r;
		const double shear = std::abs( stressPa );
		if ( shear > grain.criticalPa && dissipationJm2 > 0 ) {
			const double demand = seconds * wet * grain.erodeKgM2SPa * ( shear - grain.criticalPa );
			const double budget = grain.specificWorkJkg > 0 ? dissipationJm2 / grain.specificWorkJkg : demand;
			const double move = std::min( demand, budget );
			r.resuspended = std::min( move, loose );
			r.detached = std::min( move - r.resuspended, bed );
			r.workJm2 = ( r.resuspended + r.detached ) * grain.specificWorkJkg;
			bed -= r.detached;
			loose -= r.resuspended;
			suspended += r.resuspended + r.detached;
		} else if ( shear < grain.depositPa && suspended > 0. ) {
			// Uniform suspension in the actual flooded part. Integrate
			// first-order settling exactly over the interval.
			const double removal = grain.fallMps( f, normal ) * ( 1. - shear / grain.depositPa ) * wet / depthM;
			r.settled = suspended * ( -std::expm1( -seconds * removal ) );
			loose += r.settled;
			suspended -= r.settled;
		}
		return r;
	}
	double transport( double fraction ) {
		if ( !( fraction >= 0 && fraction <= 1 && valid() ) )
			throw std::invalid_argument( "Invalid suspended load transfer" );
		const double paid = suspended * fraction;
		suspended -= paid;
		return paid;
	}
};
} // namespace orra::physics::wetting
