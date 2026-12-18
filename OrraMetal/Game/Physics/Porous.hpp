#pragma once
#include "Game/Physics/Aerosol.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/City/Exposure.hpp"
#include "Game/Physics/FluidLoad.hpp"
#include "Game/Physics/Fall.hpp"
#include "Game/Graphs/Generated/PoreExposure.hpp"
#include "OrraPrecipitation.h"

namespace orra::physics::porous {
// Rectangle area below a plane. The two half-height contributions
// are absolute values. The sum of two uniform coordinates has a
// trapezoidal density including the one-axis and horizontal limits.
inline double below( double z, double a, double b ) {
	if ( a < b )
		std::swap( a, b );
	if ( z >= a + b )
		return 1.;
	if ( z <= -( a + b ) )
		return 0.;
	const double d = std::abs( z );
	if ( d <= a - b )
		return .5 + .5 * z / a;
	const double t = a + b - d;
	const double cut = t * t / ( 8. * a * b );
	return z > 0. ? 1. - cut : cut;
}
struct Areas {
	double wetM2{}, airM2{}, rainM2{}, wetKgRootS{}, rainKgRootS{};
};
// The liquid field supplies a time-averaged column and the same
// half-step orientation used by the drag and displacement solve.
inline Areas exposed( const Body& b, const Property& p, const water::Contact& c, V3 skyNormal = { 0, 0, 1 } ) {
	const auto h = b.shape.halfCm;
	const bool liquid = c.reach != 0;
	const double level = double( c.surfaceCm ) - c.centreCm.z;
	const double bed = double( c.bedCm ) - c.centreCm.z;
	if ( b.shape.kind == Geometry::Sphere ) {
		const double r = h.x;
		const double total = 4.e-4 * std::numbers::pi * r * r;
		const double wet =
			liquid ? total * .5 * ( std::clamp( level / r, -1., 1. ) - std::clamp( bed / r, -1., 1. ) ) : 0.;
		const double top = .25 * total;
		// Mean of squared grain-direction cosines over a sphere.
		const double rate = ( double( p.endKgM2RootS ) + 2. * p.sideKgM2RootS ) / 3.;
		return { wet, total - wet, top, wet * rate, top * rate };
	}
	const V4 q = rigid::rotate( b.rotation, b.angularRadS * ( .5f * SimulationTick ) );
	const auto up =
		simd_abs( simd_act( simd_conjugate( simd_quaternion( q ) ), liquid ? V3{ 0, 0, 1 } : skyNormal ) );
	const auto widths = h * up;
	// Longest local dimension supplies the longitudinal construction
	// direction of a sawn member. Ties use a stable local axis.
	const int grain = h.x >= h.y && h.x >= h.z ? 0 : h.y >= h.z ? 1 : 2;
	Areas area;
	double totalRate = 0;
	for ( int j = 0; j < 3; ++j ) {
		const int u = ( j + 1 ) % 3, v = ( j + 2 ) % 3;
		const double face = 4.e-4 * double( h[u] ) * h[v];
		const double rate = j == grain ? p.endKgM2RootS : p.sideKgM2RootS;
		double pair = 0;
		if ( liquid )
			for ( int side : { -1, 1 } ) {
				const double z = side * double( widths[j] );
				// A face exactly on the bed contacts the water above that bed.
				if ( widths[u] == 0 && widths[v] == 0 )
					pair += double( bed <= z && z <= level );
				else
					pair += below( level - z, widths[u], widths[v] ) - below( bed - z, widths[u], widths[v] );
			}
		area.wetM2 += face * pair;
		area.airM2 += face * ( 2. - pair );
		area.rainM2 += face * up[j];
		area.wetKgRootS += face * pair * rate;
		area.rainKgRootS += face * up[j] * rate;
		totalRate += 2. * face * rate;
	}
	// A fast crossing can sample only interior fluid at its mean
	// position. Use the path average for this unresolved band.
	if ( liquid && !( area.wetM2 > 0. ) ) {
		area.wetM2 = area.airM2 * c.fraction;
		area.airM2 -= area.wetM2;
		area.wetKgRootS = totalRate * c.fraction;
	}
	return area;
}

// Advance an equivalent-age square-root front, expressed in mass
// coordinates. No clock advances when the source is exhausted.
inline double absorbed( double stored, double rateKgRootS, double seconds ) {
	const double increment = rateKgRootS * rateKgRootS * seconds;
	return increment > 0. ? increment / ( std::sqrt( stored * stored + increment ) + stored ) : 0.;
}
// Constant drying above the knee, then proportional to sqrt(m/knee).
// The integrated second stage reaches dry mass in finite time.
inline double dried( double stored, double knee, double budgetKg ) {
	if ( budgetKg <= 0. || stored <= 0. )
		return 0.;
	const double free = std::max( 0., stored - knee );
	if ( budgetKg <= free )
		return budgetKg;
	const double remainder = budgetKg - free;
	const double tail = std::min( stored, knee );
	if ( remainder >= 2. * std::sqrt( tail * knee ) )
		return stored;
	return free + remainder * ( std::sqrt( tail / knee ) - .25 * remainder / knee );
}

// Exact accepted increase including binary64 rounding near a nearly
// empty reservoir. Never claim a rounded-up withdrawal.
inline double accepted( double stored, double room, double requested, double available ) {
	const double amount = std::min( { room, requested, available } );
	if ( !( amount > 0. ) )
		return 0.;
	double next = stored + amount;
	if ( next - stored > available || next - stored > room )
		next = std::nextafter( next, stored );
	return next - stored;
}
inline void mix( const Body& b, double nextKg, V3 sourceMps, V3 armM, MassExchange& result ) {
	const double mass = double( massKg( b.shape, b.densityKgM3 ) ) + b.poreKg;
	const double dm = nextKg - b.poreKg;
	if ( !( dm > 0. ) )
		return;
	const float fraction = float( dm / ( mass + dm ) );
	const auto relative = sourceMps - b.velocityMps;
	result.velocityMps += fraction * relative;
	result.angularRadS -= fraction * b.angularRadS;
	// A point intake at an extreme corner can carry more spin than
	// uniform redistribution permits. Contract its arm to the radius
	// of gyration in that direction to prevent creation of kinetic work.
	const auto moment = simd_cross( armM, relative );
	if ( simd_any( moment != V3{} ) ) {
		Body wet = b;
		wet.poreKg = nextKg;
		const V3 w = inverseInertia( wet, moment );
		const float cost = float( mass ) * simd_dot( moment, w );
		const float energy = simd_length_squared( relative );
		const float share = cost > energy ? std::sqrt( energy / cost ) : 1.f;
		result.angularRadS += float( mass ) * fraction * share * w;
	}
}

// The entity carries only the immutable material binding. The single
// copy of retained kilograms lives on the solver body and its snapshot.
struct History {
	uint64_t reach{};
	float rain{};
	bool running{};
	double dryKgS{};
};
struct Environment {
	const weather::Exposure& air;
	V3 gravity;
	bool sheltered;
	History previous{};
	uint64_t missed{};
};
struct Change {
	MassExchange receipt{};
	double poreKg{};
	History history{};
};
inline V3 drops( const Environment& env ) {
	const auto& air = env.air;
	const float rho = airDensityKgM3( air.airC, air.relativeHumidity );
	const float g = simd_length( env.gravity );
	if ( g == 0.f )
		return air.windMps;
	const auto& showers = fall::sample;
	const float radiusCm = .05f * ( showers.minimumRadiusMm + showers.maximumRadiusMm );
	const float speed = aerosol::resistance( Material::Water, radiusCm, rho )
							.speed( g * ( 1.f - rho / substance( Material::Water ).densityKgM3 ) );
	return air.windMps + env.gravity * ( speed / g );
}
inline Change plan( const Property& p, const Body& b, const water::Contact& c, const Environment& env ) {
	Change out{ { b.velocityMps, b.angularRadS }, b.poreKg };
	const float rain =
		env.sheltered || c.reach || !( simd_length_squared( env.gravity ) > 1.e-10f ) ? 0.f : env.air.rain;
	const double past = double( env.missed ) / SimulationHz;
	const double raining = rain * double( SimulationTick ) + env.previous.rain * past;
	if ( !c.reach && !( b.poreKg > 0. || raining > 0. ) )
		return out;
	const double volume = double( volumeM3( b.shape ) ) * referenceKgM3;
	const double cap = volume * p.capillaryFraction;
	const double full = volume * p.connectedFraction;
	const auto sky = rain > 0 ? -simd_normalize( env.gravity ) : V3{ 0, 0, 1 };
	const auto areas = exposed( b, p, c, sky );
	const float kPa = !c.reach && !rain ? float( FOrraVapour::SaturationKPa( env.air.airC ) ) : 0.f;
	const auto boundary = graph::PoreExposure::evaluate( { p.connectedFraction, p.capillaryFraction, c.fraction,
														   env.air.relativeHumidity, kPa, p.dryingKgM2SKPa } );
	if ( !( boundary.storageFraction >= 0 && boundary.storageFraction <= 1 && boundary.freeDryingKgM2S >= 0 &&
			std::isfinite( boundary.freeDryingKgM2S ) ) )
		throw std::domain_error( "Invalid pore boundary graph" );
	auto& result = out.receipt;
	const auto evaporate = [&]( double budget ) {
		const double old = out.poreKg;
		out.poreKg -= dried( old, cap * p.fallingFraction, budget );
		result.evaporatedKg += old - out.poreKg;
	};
	const auto take = [&]( double amount, V3 source, V3 arm ) {
		Body start = b;
		start.poreKg = out.poreKg;
		start.velocityMps = result.velocityMps;
		start.angularRadS = result.angularRadS;
		out.poreKg += amount;
		mix( start, out.poreKg, source, arm, result );
		return out.poreKg - start.poreKg;
	};
	// Only the previously observed exposure is eligible for elapsed
	// time at rest. A rain onset cannot retroactively fill a sleeper.
	if ( past > 0. && env.previous.dryKgS > 0. )
		evaporate( past * env.previous.dryKgS );
	if ( raining > 0. ) {
		const double supply = areas.rainM2 * FOrraPrecipitation::LiquidKgM2S( 1.f ) * raining;
		const double duration =
			( rain > 0 ? double( SimulationTick ) : 0. ) + ( env.previous.rain > 0 ? past : 0. );
		const double acceptedRain = accepted( out.poreKg, cap - out.poreKg,
											  absorbed( out.poreKg, areas.rainKgRootS, duration ), supply );
		if ( acceptedRain > 0. )
			result.rainKg = take( acceptedRain, drops( env ), {} );
	}
	if ( c.reach ) {
		const double target = std::clamp( volume * boundary.storageFraction, cap, full );
		const double wetSeconds = double( c.wetTime ) + ( env.previous.reach == c.reach ? past : 0. );
		const double supply = c.availableM3 * c.densityKgM3;
		// Flooded pores above capillary retention drain back into the
		// contacted column, carrying the removed share of the body's motion.
		const double net = out.poreKg > target
							   ? -std::min( out.poreKg - target, wetSeconds * ( full - cap ) / p.drainSeconds )
							   : accepted( out.poreKg, target - out.poreKg,
										   absorbed( out.poreKg, areas.wetKgRootS, wetSeconds ), supply );
		result.liquidKg = take( net, c.currentMps, .01f * ( c.pointCm - c.centreCm ) );
		out.history = { c.reach, 0, result.liquidKg != 0. && out.poreKg != target };
	} else if ( rain ) {
		out.history = { 0, rain, out.poreKg < cap };
	} else {
		const double rate = areas.airM2 * boundary.freeDryingKgM2S;
		evaporate( rate * SimulationTick );
		out.history = { 0, 0, out.poreKg > 0. && rate > 0., rate };
	}
	return out;
}
enum class Fault : uint8_t { Identity, Material, Invalid };
struct Layer {
	Instance<Property, uint64_t> member;
	auto receive( const auto& request, const Change& ) const {
		using Result = fx::Result<Change, Fault>;
		return fx::defer<Change, Fault, Environment>(
			[self = member, event = request]( const Environment& env ) {
				const auto& b = event.body;
				const auto& c = event.contact;
				if ( !b.id || self.state != b.id )
					return Result::failure( Fault::Identity );
				if ( self.base != profile( b.material ) || !self.base )
					return Result::failure( Fault::Material );
				if ( !env.air.valid() ||
					 !( b.poreKg >= 0. && b.poreKg <= capacityKg( b.material, volumeM3( b.shape ) ) ) ||
					 ( c.reach &&
					   !( c.availableM3 >= 0. && std::isfinite( c.availableM3 ) && c.fraction > 0.f &&
						  c.fraction <= 1.f && c.wetTime > 0.f && c.wetTime <= SimulationTick &&
						  c.densityKgM3 > 0 && std::isfinite( c.densityKgM3 ) && c.surfaceCm > c.bedCm ) ) )
					return Result::failure( Fault::Invalid );
				return Result::success( plan( self.base->data, b, c, env ) );
			} );
	}
};
struct Exchange {
	using Receivers = Components<Layer>;
	using Services = Environment;
	using Error = Fault;
	using Reply = Change;
	Body body;
	water::Contact contact;
	Reply initial() const { return {}; }
};
} // namespace orra::physics::porous
