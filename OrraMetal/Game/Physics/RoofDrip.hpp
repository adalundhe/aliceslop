#pragma once
#include "Game/Physics/RoofRelease.hpp"
#include "Game/Physics/Boundary.hpp"
#include "Game/Physics/RoofInventory.hpp"
#include "Game/Physics/LiquidFlux.hpp"
#include "Game/City/City.hpp"
#include "Game/City/StaticTile.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/RoofRunoff.hpp"
#include "Resources/Generated/FluidResponse.hpp"
#include "Game/Graphs/Generated/LipFlow.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <numbers>
#include <span>
#include <vector>

namespace orra::physics::roof {
using Data = resources::RoofRunoff::Data;
using Profile = Resource<Data>;
inline constexpr auto& standard = resources::RoofRunoff::Pitch;
inline constexpr double periodS = 1. / 15.;
inline constexpr double rho = surface_flux::density;
inline constexpr double tension = resources::FluidResponse::QuayWater.data.tensionNm;
inline constexpr double pi = std::numbers::pi;
constexpr bool valid( const Data& d ) {
	return d.captureMm >= 0 && d.captureMm <= 10 && d.captureSpreadMm >= 0 &&
		   d.captureSpreadMm <= d.captureMm && d.roughnessN >= .001f && d.roughnessN <= .5f &&
		   d.edgeDiameterMm >= .1f && d.edgeDiameterMm <= 10 && d.wettedDiameterMm >= d.edgeDiameterMm &&
		   d.wettedDiameterMm <= 20 && d.edgeSpread >= 0 && d.edgeSpread <= .5f && d.groupSpacing >= 1 &&
		   d.groupSpacing <= 100 && d.recedeRatio > 0 && d.recedeRatio <= 1 && d.dryingScale >= 0 &&
		   d.dryingScale <= 1000;
}
static_assert( valid( standard.data ) && rho > 0 && tension > 0 );

// All points are in world cm. span and uphill are vectors. Both the
// untrimmed panel and its lower receiving edge are needed. Only the
// published sky-visible horizontal area can collect direct precipitation.
struct Lip {
	V3 a{}, b{}, uphill{}, top{}, span{}, rainCm{};
	float areaM2{};
	uint32_t id{};
	// A genuine channel constrains exit direction. This is the predicted
	// reach at rest. Only a subsequent sweep can grant a delivery.
	uint64_t projectedReach{};
	V3 outlet{};
	bool operator==( const Lip& l ) const {
		return id == l.id && areaM2 == l.areaM2 && simd_all( a == l.a ) && simd_all( b == l.b ) &&
			   simd_all( uphill == l.uphill ) && simd_all( top == l.top ) && simd_all( span == l.span ) &&
			   simd_all( rainCm == l.rainCm ) && projectedReach == l.projectedReach &&
			   simd_all( outlet == l.outlet );
	}
};
inline float det( V2 a, V2 b ) {
	return a.x * b.y - a.y * b.x;
}
inline double planM2( const Lip& l ) {
	return std::abs( double( det( l.span.xy, l.uphill.xy ) ) ) * .0001;
}
inline bool valid( const Lip& l ) {
	const auto point = []( V3 p ) { return simd_length_squared( p ) < 1.e14f; };
	const auto gross = planM2( l );
	if ( l.projectedReach ) {
		if ( !( l.outlet.z < 0 && std::abs( simd_length_squared( l.outlet ) - 1.f ) < 1.e-4f ) )
			return false;
	} else if ( simd_any( l.outlet != V3{} ) )
		return false;
	return l.id && l.areaM2 > 0 && l.areaM2 <= gross * 1.00001 && gross <= 1.e5 && point( l.a ) &&
		   point( l.b ) && point( l.rainCm ) && point( l.top ) && l.a.z == l.b.z && l.a.z <= l.top.z &&
		   l.span.z == 0 && l.uphill.z > 0 && l.uphill.z <= 20000 && simd_length_squared( l.uphill.xy ) >= 1 &&
		   simd_length_squared( l.uphill.xy ) <= 1.e10f && simd_length_squared( l.b - l.a ) >= 1 &&
		   simd_length_squared( l.b - l.a ) <= 1.e10f;
}
inline Lip place( const City::Drip& d, V3 origin ) {
	return { d.a + origin, d.b + origin,	  d.uphill, d.top + origin,
			 d.spanCm,	   d.rainCm + origin, d.areaM2, d.id };
}
// Join in the published local frame before adding the large world
// offset. The collector gives the true launch segment half a cm
// clearance outwards and downwards from the physical mouth.
template <class Site>
inline void appendCatchments( std::vector<Lip>& markers, const Site& city, const City::Parcel& p ) {
	const auto initial = markers.size();
	for ( const auto& d : city.drips( p ) )
		markers.push_back( place( d, p.origin ) );
	if constexpr ( requires { city.falls( p ); } ) {
		const auto list = city.drips( p );
		for ( const auto& f : city.falls( p ) ) {
			const auto found =
				std::find_if( list.begin(), list.end(), [&]( const auto& d ) { return d.id == f.dripId; } );
			if ( found == list.end() )
				throw std::invalid_argument( "Orphaned outlet" );
			auto& lip = markers[initial + size_t( found - list.begin() )];
			const auto direction = simd_make_float3( simd_normalize( found->uphill.xy ), 1.f );
			const auto mouth = .5f * ( found->a + found->b + direction );
			if ( lip.projectedReach || !( simd_distance( f.mouth, mouth ) < .13f ) )
				throw std::invalid_argument( "Detached or duplicate outlet" );
			lip.projectedReach = liquidId( city, p, f.waterBoundary );
			lip.outlet = f.tangent;
			if ( !valid( lip ) )
				throw std::invalid_argument( "Invalid outlet" );
		}
	}
}
struct Panel {
	double areaM2{}, outletWidthM{}, fallM{};
};
inline Panel panel( const Lip& l ) {
	return { planM2( l ), .01 * simd_length( l.b - l.a ), .01 * std::max( 0.f, l.top.z - l.a.z ) };
}
struct Traits {
	Variation key;
	double retentionM3{}, edgeM{}, phaseS{};
	float anchor{};
	Panel skin{};
};
inline Traits traits( const Variation& key, const Lip& l, const Data& d ) {
	const double hold = d.captureMm + d.captureSpreadMm * ( 2. * key.unit( 0x686f6c64 ) - 1. );
	const double scale = 1. + d.edgeSpread * ( 2. * key.unit( 0x65646765 ) - 1. );
	const double phase = ( .5 + double( key.word( 0x74696d65 ) ) ) / 4294967296.;
	return { key,
			 .001 * hold * planM2( l ),
			 .001 * d.edgeDiameterMm * scale,
			 phase * periodS,
			 key.unit( 0x6c6f6369 ),
			 panel( l ) };
}
struct Storage {
	double roofM3{}, lipM3{}, remainingS{}, elapsedS{};
	uint64_t version{}, issued{};
	bool seeded{}, running{};
	Release delayed{};
	Reservoirs thermal{};
	liquids::Charge inventory() const {
		auto q = thermal.panel.held;
		q += thermal.lip.held;
		q += delayed.water.held;
		return q;
	}
	double iceKg() const { return thermal.panel.phase.iceKg + thermal.lip.phase.iceKg; }
	double total() const { return roofM3 + lipM3 + delayed.volumeM3; }
};
using Roof = Instance<Data, Lip, Traits, Storage>;
struct Conditions {
	surface_flux::Flux flux{};
	V3 gravity{};
	float wetness{};
	Interface sky{};
};
inline Conditions exposure( const weather::Climate& sky, V3 gravity, const Data& d,
							const liquids::storage::Source& source = {}, std::optional<double> rainK = {},
							std::optional<surface_flux::Rain> measured = {} ) {
	if ( !( sky.wetness >= 0 && sky.wetness <= 1 ) || sky.sheltered )
		throw std::invalid_argument( "Expected upstream exterior weather" );
	Conditions c{ surface_flux::supply( sky.liquid(), sky.airC, sky.relativeHumidity, sky.windMps, gravity,
										d.dryingScale, measured ),
				  gravity, sky.wetness };
	if ( source ) {
		c.sky.air = gas::ambient( sky.airC, sky.relativeHumidity, source.pressurePa );
		c.sky.windMps = sky.windMps;
		if ( c.flux.rainMps > 0. ) {
			const auto drop = rainfall::temperature( sky.airC, sky.relativeHumidity, source.pressurePa, rainK );
			c.sky.perM3 = liquids::charge( liquids::fresh, drop.kelvin, source.pressurePa, rho );
		}
	}
	return c;
}

// The SWMM reservoir uses plan area and plan grade in SI. Scale the
// grade by the actual acceleration along the pitched panel. Drainage
// into this lip is disabled if gravity points away from its support.
struct Flow {
	double areaM2{}, outletWidthM{}, fallM{}, head{}, gain{}, normal{}, sheetWidthM{};
};
inline Flow geometry( const Lip& l, V3 g, const Data& d ) {
	const auto skin = panel( l );
	const double down = std::max( 0., -double( g.z ) );
	// Use the representative plan flow length up to channelization.
	// The downslope rise enters the driving grade and available head.
	// On a rectangular panel A/L simplifies to the untrimmed span.
	const double runCm = simd_length( l.uphill.xy );
	const double sheetWidthM = simd_dot( l.span.xy, l.uphill.xy ) == 0.f ? .01 * simd_length( l.span.xy )
																		 : skin.areaM2 / ( .01 * runCm );
	const double grade = std::max( 0., -double( simd_dot( g, l.uphill ) ) / runCm );
	const double head = std::max( 0., -.01 * double( simd_dot( g, l.uphill ) ) );
	const double gain =
		down > 0 ? sheetWidthM * std::sqrt( grade / 9.81 ) / ( skin.areaM2 * d.roughnessN ) : 0.;
	return { skin.areaM2, skin.outletWidthM, skin.fallM, head, gain, down, sheetWidthM };
}
inline double equilibrium( double projectedM3s, const Flow& f ) {
	return projectedM3s > 0 && f.gain > 0 ? std::pow( projectedM3s / ( f.areaM2 * f.gain ), .6 ) * f.areaM2
										  : 0.;
}
// Integrate dh/dt = -K h^(5/3) over the drain interval. The rational
// form is stable when outflow is much smaller than the available film.
inline double drain( double mobileM3, double seconds, const Flow& f ) {
	if ( !( mobileM3 > 0 && seconds > 0 && f.gain > 0 ) )
		return 0.;
	const double root = std::cbrt( mobileM3 / f.areaM2 );
	const double x = ( 2. / 3. ) * f.gain * seconds * root * root;
	const double a = std::sqrt( 1. + x );
	return mobileM3 * ( ( x * ( a + 1. / ( 1. + a ) ) ) / ( ( 1. + x ) * a ) );
}
// Yildirim, Xu & Basaran's low-rate fit. The outer radius describes
// pinning. The inner radius controls the initial flowing cross section.
inline double dropVolume( double outerRadiusM, double gravity, double density = rho, double sigma = tension ) {
	if ( !( gravity > 0 && outerRadiusM > 0 ) )
		return std::numeric_limits<double>::infinity();
	const double bond = density * gravity * outerRadiusM * outerRadiusM / sigma;
	const double hold = outerRadiusM * outerRadiusM * outerRadiusM * std::pow( 3.60 / bond, 3. / 2.81 );
	return std::min( hold, 2. * pi * outerRadiusM * sigma / ( density * gravity ) );
}
struct Detachment {
	double volumeM3{}, heightM{}, speedMps{}, diameterM{};
	unsigned columns{};
	graph::LipFlow::Outputs regime{};
};
inline Detachment detach( const Roof& lip, const Flow& f, double outM3, double wetDepthM, double seconds,
						  double tipM3, bool continuing, double density = rho, double sigma = tension ) {
	const auto& d = lip.base->data;
	const double ratio = double( d.wettedDiameterMm ) / d.edgeDiameterMm;
	const double diameter = lip.variant.edgeM;
	const double volume = dropVolume( .5 * ratio * diameter, f.normal, density, sigma );
	if ( !( f.normal > 0 && seconds > 0 ) )
		return { volume };
	// The unstable wavelength of an ideal hanging sheet supplies a
	// spacing scale. Width and construction determine the number of
	// unresolved feed paths, independently of transport strand count.
	const double spacing = 2. * pi * std::sqrt( 2. * sigma / ( density * f.normal ) ) * d.groupSpacing;
	const auto count = std::max( 1u, unsigned( std::ceil( f.outletWidthM / spacing ) ) );
	const double supply = outM3 / seconds, q = supply / count;
	const double u = wetDepthM > 0 ? supply / ( f.sheetWidthM * wetDepthM ) : 0.;
	const double limit = std::sqrt( std::min( u * u, 2. * f.head ) + 2. * f.normal * f.fallM );
	const double speed = std::min( limit, 4. * q / ( pi * diameter * diameter ) );
	const double actual = speed > 0 ? std::sqrt( 4. * q / ( pi * speed ) ) : diameter;
	const double weber = density * speed * speed * actual / sigma;
	const double bondProduct = density * f.normal * actual * actual * ratio / ( 2. * sigma );
	const auto regime = graph::LipFlow::evaluate( { float( weber ), float( bondProduct ), float( ratio ),
													continuing, d.recedeRatio, float( tipM3 / volume ) } );
	return { volume, wetDepthM, speed, actual, count, regime };
}

// A segment may include at most one service deadline. The ledger also
// accounts for the (usually short) fraction after that deadline.
struct Plan {
	Storage next{};
	double initialM3{}, incidentM3{}, evaporatedM3{};
	bool offer{}, active{};
	Transfer transfer{};
};
inline void wet( Plan& plan, const Lip& l, const auto& f, const Conditions& c, double dt,
				 const Traits& shape ) {
	if ( !( dt > 0 ) )
		return;
	auto& s = plan.next;
	const double rain = dt * c.flux.rainMps * l.areaM2;
	plan.incidentM3 += rain;
	auto& t = s.thermal;
	if ( t.source ) {
		// Cool only the inventory present before this receipt. Use the
		// physical panel for heat transfer and its projection for rain.
		const double area = .0001 * simd_length( simd_cross( l.span, l.uphill ) );
		const double run = .01 * simd_length( l.uphill );
		const double width = f.outletWidthM;
		const double hem = std::max( f.fallM, shape.edgeM );
		const auto areaFor = [&]( const liquids::storage::Pool& pool, double areaM2, double retainedM3 ) {
			const double covered = pool.held.massKg / rho;
			return areaM2 * ( retainedM3 > 0. ? std::min( 1., covered / retainedM3 ) : 1. );
		};
		const double wind = simd_length( c.sky.windMps ) * std::min( 1., l.areaM2 / f.areaM2 );
		const double panel = areaFor( t.panel, area, shape.retentionM3 );
		const double lip = areaFor( t.lip, width * hem, width * hem * shape.edgeM );
		cool( t.panel, t.source, c.sky, { run, panel, wind, gas::Geometry::Film }, dt, plan.transfer );
		cool( t.lip, t.source, c.sky, { hem, lip, wind, gas::Geometry::Film }, dt, plan.transfer );
		if ( rain > 0. ) {
			if ( !( c.sky.perM3.massKg > 0. ) )
				throw std::invalid_argument( "Missing precipitation charge" );
			const auto q = liquids::storage::scaled( c.sky.perM3, rain );
			receiveLiquid( t.panel, t.source, q, plan.transfer );
			plan.transfer.incident += q;
		}
		s.roofM3 = t.panel.volume();
		s.lipM3 = t.lip.volume();
		plan.evaporatedM3 = plan.transfer.vaporKg / rho;
	} else {
		s.roofM3 += rain;
		// Exposed area shrinks to the wetted lip after the panel dries.
		// Keep refused packets intact for a later exactly-once handoff.
		const double potential = dt * c.flux.dryMps;
		const double dryPanel = std::min( s.roofM3, potential * f.areaM2 );
		const double dryLip = std::min(
			s.lipM3, std::min( potential * f.outletWidthM * f.fallM, potential * f.areaM2 - dryPanel ) );
		s.roofM3 -= dryPanel;
		s.lipM3 -= dryLip;
		plan.evaporatedM3 += dryPanel + dryLip;
	}
	s.elapsedS += dt;
	s.remainingS = std::max( 0., s.remainingS - dt );
}

inline void serve( Plan& plan, const Roof& lip, const Flow& f, double ageS ) {
	auto& s = plan.next;
	const auto& l = lip.state;
	const auto& key = lip.variant.key;
	const double dt = s.elapsedS;
	s.elapsedS = 0;
	s.remainingS = periodS;
	const double mobile = std::max( 0., s.roofM3 - lip.variant.retentionM3 );
	double out = drain( mobile, dt, f );
	auto& t = s.thermal;
	if ( t.source ) {
		const double run = .01 * simd_length( l.uphill );
		const double surface = .0001 * simd_length( simd_cross( l.span, l.uphill ) );
		const auto limit = filmLimit( mobile, dt, surface, f.sheetWidthM, f.head / run, t.panel );
		const auto density = t.panel.densityKgM3;
		const auto q = t.panel.extract( std::min( out, limit ) );
		out = q.massKg > 0. ? q.massKg / density : 0.;
		receiveLiquid( t.lip, t.source, q, plan.transfer );
		plan.transfer.changed |= q.massKg > 0.;
		s.roofM3 = t.panel.volume();
		s.lipM3 = t.lip.volume();
		plan.evaporatedM3 = plan.transfer.vaporKg / rho;
	} else {
		s.roofM3 -= out;
		s.lipM3 += out;
	}
	if ( !( f.normal > 0 && s.lipM3 + s.delayed.volumeM3 > 0 ) ) {
		s.running = false;
		return;
	}
	if ( s.delayed.volumeM3 > 0 ) {
		s.delayed.ageS = ageS;
		plan.offer = true;
		return;
	}
	const auto q = detach( lip, f, out, mobile / f.areaM2, dt, s.lipM3, s.running,
						   t.source ? t.lip.densityKgM3 : rho, t.source ? t.lip.tensionNm : tension );
	s.running = q.regime.runnel && out > 0;
	const double count =
		std::min( std::floor( s.lipM3 / q.volumeM3 ), double( std::numeric_limits<uint32_t>::max() ) );
	if ( !s.running && count < 1 )
		return;
	auto& r = s.delayed;
	r.source = l.id;
	r.serial = s.issued + 1;
	r.runnel = s.running;
	r.drops = r.runnel ? 0u : uint32_t( count );
	r.volumeM3 = r.runnel ? s.lipM3 : std::min( s.lipM3, count * q.volumeM3 );
	if ( t.source ) {
		const double density = t.lip.densityKgM3;
		r.water.tensionNm = float( t.lip.tensionNm );
		r.water.viscosityPaS = float( t.lip.viscosityPaS );
		r.water.held = t.lip.extract( r.volumeM3 );
		if ( !r.water.bound() ) {
			r = {};
			s.running = false;
			return;
		}
		r.volumeM3 = r.water.held.massKg / density;
		s.lipM3 = t.lip.volume();
	} else
		s.lipM3 -= r.volumeM3;
	r.strands = r.runnel ? std::min( q.columns, 1u + q.regime.second + q.regime.third ) : 1u;
	r.seed = key.word( 0x73686564, r.serial );
	r.along = r.runnel ? lip.variant.anchor : key.unit( 0x74697073, r.serial );
	r.aCm = l.a;
	r.bCm = l.b;
	r.worldCm = r.aCm + ( r.bCm - r.aCm ) * r.along;
	r.ageS = ageS;
	r.durationS = dt;
	r.radiusCm = float( r.runnel ? 50. * q.diameterM : 100. * std::cbrt( .75 * q.volumeM3 / pi ) );
	// The outlet turns a sheet down the pitch and over the lower hem.
	// Available energy bounds the combined launch speed. Gravity after
	// the lip belongs exclusively to the receiver of this packet.
	const double u = q.heightM > 0 && dt > 0
						 ? std::min( std::sqrt( 2. * f.head ), out / ( dt * f.sheetWidthM * q.heightM ) )
						 : 0.;
	const V3 initial = -simd_normalize( l.uphill ) * float( u );
	const float down = -float( std::sqrt( initial.z * initial.z + 2. * f.normal * f.fallM ) );
	const V3 tangent{ initial.x, initial.y, down };
	r.projectedReach = l.projectedReach;
	if ( l.projectedReach )
		r.velocityMps = simd_normalize( l.outlet ) * float( q.speedMps );
	else
		r.velocityMps = tangent * float( q.speedMps / std::max( 1.e-10f, simd_length( tangent ) ) );
	plan.offer = true;
}
inline Plan route( const Roof& lip, const Conditions& c, double seconds, double laterS ) {
	Plan result{};
	auto& s = result.next;
	s = lip.mutation;
	const auto& l = lip.state;
	// Fold exact rain and evaporation into the chamber between emptying
	// events. Reuse the fixed panel area, skip slope, capacity and jet work.
	if ( s.seeded && s.remainingS - seconds > 1.e-12 && c.flux.rainMps > 0 ) {
		wet( result, l, lip.variant.skin, c, seconds, lip.variant );
		++s.version;
		result.active = true;
		return result;
	}
	// Even a dry weather edge observes a local service phase. There is
	// no vapor budget to spend on an empty panel and no launch to make.
	if ( s.seeded && c.flux.rainMps == 0 && s.total() == 0 && s.thermal.empty() ) {
		const auto leading = std::min( seconds, s.remainingS );
		s.remainingS = std::max( 0., s.remainingS - leading );
		s.elapsedS += leading;
		if ( seconds > 0 && s.remainingS <= 1.e-12 ) {
			s.elapsedS = seconds - leading;
			s.remainingS = std::max( 0., periodS - s.elapsedS );
			s.running = false;
		}
		++s.version;
		return result;
	}
	const auto f = geometry( l, c.gravity, lip.base->data );
	if ( !s.seeded ) {
		const double supply = c.flux.rainMps * l.areaM2 - c.flux.dryMps * f.areaM2;
		// Model pre-existing stock only on first placement. An existing
		// event's in-flight mass can never become a second initial stock.
		result.initialM3 =
			c.wetness * ( lip.variant.retentionM3 * l.areaM2 / f.areaM2 + equilibrium( supply, f ) );
		if ( s.thermal.source ) {
			const auto& src = s.thermal.source;
			if ( result.initialM3 > 0. ) {
				const double density = liquids::evaluate( *src.solvent, src.seedK, src.pressurePa ).densityKgM3;
				result.transfer.initial =
					liquids::charge( *src.solvent, src.seedK, src.pressurePa, density * result.initialM3 );
				receiveLiquid( s.thermal.panel, src, result.transfer.initial, result.transfer );
				s.roofM3 = s.thermal.panel.volume();
				result.evaporatedM3 = result.transfer.vaporKg / rho;
			}
		} else
			s.roofM3 += result.initialM3;
		s.remainingS = lip.variant.phaseS;
		s.seeded = true;
	}
	const double leading = std::min( seconds, s.remainingS );
	wet( result, l, f, c, leading, lip.variant );
	const double trailing = seconds - leading;
	if ( seconds > 0 && s.remainingS <= 1.e-12 ) {
		serve( result, lip, f, laterS + trailing );
		wet( result, l, f, c, trailing, lip.variant );
	}
	++s.version;
	// No per-frame visit for a dry, gravity-blocked, saturated or
	// subcritical resting inventory. Forcing and delivery wake it.
	const double outer =
		.5 * lip.variant.edgeM * lip.base->data.wettedDiameterMm / lip.base->data.edgeDiameterMm;
	result.active =
		c.flux.rainMps > 0 ||
		( s.thermal.source ? ( !s.thermal.empty() && ( seconds == 0. || result.transfer.changed ) )
						   : ( c.flux.dryMps > 0 && ( s.roofM3 > 0 || ( s.lipM3 > 0 && f.fallM > 0 ) ) ) ) ||
		( f.gain > 0 && s.roofM3 > lip.variant.retentionM3 ) ||
		( f.normal > 0 &&
		  ( result.offer || s.delayed.volumeM3 > 0 ||
			( s.lipM3 > 0 &&
			  s.lipM3 >= dropVolume( outer, f.normal, s.thermal.source ? s.thermal.lip.densityKgM3 : rho,
									 s.thermal.source ? s.thermal.lip.tensionNm : tension ) ) ) );
	return result;
}

struct Drip;
struct Supply {
	using Receivers = Components<Drip>;
	using Services = Conditions;
	using Reply = Plan;
	enum class Error { Stale, Invalid };
	uint32_t source;
	uint64_t version;
	double seconds, laterS;
	Reply initial() const { return {}; }
};
struct Receipt {
	Storage stock;
	Transfer transfer;
};
struct Inflow {
	using Receivers = Components<Drip>;
	using Services = fx::Unit;
	using Reply = Receipt;
	using Error = Supply::Error;
	uint32_t source;
	uint64_t version;
	double volumeM3;
	liquids::Charge water{};
	Reply initial() const { return {}; }
};
struct Drip {
	Roof lip;
	auto receive( const Supply& event, const Plan& ) const {
		using R = fx::Result<Plan, Supply::Error>;
		return fx::defer<Plan, Supply::Error, Conditions>( [instance = lip, event]( const Conditions& c ) {
			if ( event.source != instance.state.id || event.version != instance.mutation.version )
				return R::failure( Supply::Error::Stale );
			if ( !( event.seconds >= 0 && event.seconds <= periodS && event.laterS >= 0 && event.laterS <= 1. &&
					c.flux.rainMps >= 0 && std::isfinite( c.flux.rainMps ) && c.flux.dryMps >= 0 &&
					std::isfinite( c.flux.dryMps ) && c.wetness >= 0 && c.wetness <= 1 &&
					simd_length_squared( c.gravity ) <= 10000.f ) )
				return R::failure( Supply::Error::Invalid );
			return R::success( route( instance, c, event.seconds, event.laterS ) );
		} );
	}
	auto receive( const Inflow& event, const Receipt& ) const {
		using R = fx::Result<Receipt, Inflow::Error>;
		return fx::defer<Receipt, Inflow::Error, fx::Unit>( [instance = lip, event]( const fx::Unit& ) {
			if ( event.source != instance.state.id || event.version != instance.mutation.version )
				return R::failure( Inflow::Error::Stale );
			if ( !( event.volumeM3 > 0 && event.volumeM3 <= 1.e4 ) )
				return R::failure( Inflow::Error::Invalid );
			Receipt reply{ instance.mutation, {} };
			auto& s = reply.stock;
			const auto& q = event.water;
			if ( s.thermal.source ) {
				if ( !( q.massKg > 0. && std::isfinite( q.massKg ) && q.saltKg >= 0. &&
						q.saltKg <= ( liquids::enthalpy::maxSalt + 1.e-13 ) * q.massKg &&
						std::isfinite( q.enthalpyJ ) ) )
					return R::failure( Inflow::Error::Invalid );
				reply.transfer.received = q;
				receiveLiquid( s.thermal.panel, s.thermal.source, q, reply.transfer );
				s.roofM3 = s.thermal.panel.volume();
			} else {
				if ( q.massKg || q.saltKg || q.enthalpyJ )
					return R::failure( Inflow::Error::Invalid );
				s.roofM3 += event.volumeM3;
			}
			++s.version;
			return R::success( reply );
		} );
	}
};

// Project connected, weather-shielded faces onto the same sheet as
// each published drain. This chart is for swept impacts only. Direct
// precipitation, delay, storage and outlet width keep their own areas.
namespace receiving {
struct Face {
	V3 at{}, along{}, up{};
	bool triangle{};
	float high{};
	V2 remainder{};
	V3 relative( V3 origin ) const {
		auto p = at - origin;
		p.xy += remainder;
		return p;
	}
};
template <class Site> std::vector<Face> faces( const Site& city ) {
	std::vector<Face> out;
	const auto box = []( V2, V2, float, float, bool = false ) {};
	const auto plane = [&]( V3 at, V2 u, V2 v, V2 rise, bool triangle, V2 remainder = {} ) {
		// The shelter index stores its inverse plan basis. Recover the
		// endpoints once, retaining the original heights at every seam.
		if ( simd_all( rise == V2{} ) )
			return;
		const double d = double( u.x ) * v.y - double( u.y ) * v.x;
		if ( !( std::abs( d ) > 1.e-20 ) )
			throw std::invalid_argument( "Invalid runoff screen" );
		const V3 e{ float( v.y / d ), float( -v.x / d ), rise.x };
		const V3 f{ float( -u.y / d ), float( u.x / d ), rise.y };
		const float peak =
			triangle ? std::max( { 0.f, e.z, f.z } ) : std::max( 0.f, e.z ) + std::max( 0.f, f.z );
		out.push_back( { at, e, f, triangle, at.z + peak, remainder } );
	};
	if constexpr ( requires { city.forEachShelter( box, plane ); } )
		city.forEachShelter( box, plane );
	return out;
}

// Height on a span interval. Coordinates along the eave run from
// zero to one. Z stays in centimetres, independently of page origin.
struct Line {
	double a{}, b{}, za{}, zb{};
	double z( double x ) const { return x == b ? zb : za + ( zb - za ) * ( ( x - a ) / ( b - a ) ); }
	bool operator==( const Line& ) const = default;
};
struct Band {
	double lo{}, hi{};
	Line low{}, high{};
};
struct Edge {
	uint16_t slot{};
	Line top{};
	bool operator==( const Edge& ) const = default;
};
struct Chart {
	std::vector<Band> bands;
	std::vector<double> cuts;
	std::vector<Edge> limits;

	void project( const Lip& l, const Face& face ) {
		const float top = l.top.z + l.uphill.z;
		if ( face.high <= top )
			return;
		const double determinant = double( l.span.x ) * l.uphill.y - double( l.span.y ) * l.uphill.x;
		const auto along = [&]( V3 d ) {
			return ( double( d.x ) * l.uphill.y - double( d.y ) * l.uphill.x ) / determinant;
		};
		const auto rise = [&]( V3 d ) {
			return ( double( l.span.x ) * d.y - double( l.span.y ) * d.x ) * l.uphill.z / determinant;
		};
		const auto matches = [&]( V3 d ) {
			// Only accept arithmetic noise in a reconstructed basis.
			// Neither the flight radius nor the hit tolerance may weld
			// two nearby planes. Check the tilt and intercept separately.
			const double predicted = rise( d );
			const double tolerance = 8. * std::numeric_limits<float>::epsilon() *
									 std::max( { 1., std::abs( double( d.z ) ), std::abs( predicted ) } );
			return std::abs( predicted - d.z ) <= tolerance;
		};
		const V3 d = face.at - l.top;
		if ( !matches( d ) || !matches( face.along ) || !matches( face.up ) )
			return;
		const auto& e = face.along;
		const auto& f = face.up;
		struct Corner {
			double x, z;
		};
		// Round each endpoint in the same world frame as its adjacent
		// panel. Inverting a 104 cm float span can lose one local ULP.
		const auto at = [&]( V3 q ) { return Corner{ along( q - l.top ), q.z }; };
		std::array<Corner, 4> p{
			{ at( face.at ), at( face.at + e ), at( face.at + e + f ), at( face.at + f ) } };
		if ( face.triangle )
			p[2] = p[3];
		// A convex face intersects a constant-span ray between two
		// edges. Pair only edges overlapping over a positive width.
		std::array<Line, 4> edge;
		int n = 0;
		for ( int k = 0; k < 4; ++k ) {
			auto a = p[k], b = p[( k + 1 ) & 3];
			if ( a.x == b.x )
				continue;
			if ( a.x > b.x )
				std::swap( a, b );
			if ( a.x >= 1. || b.x <= 0. )
				continue;
			edge[n++] = { a.x, b.x, a.z, b.z };
		}
		for ( int i = 0; i < n; ++i )
			for ( int j = 0; j < i; ++j ) {
				auto a = edge[i], b = edge[j];
				const double lo = std::max( { 0., a.a, b.a } ), hi = std::min( { 1., a.b, b.b } );
				if ( !( lo < hi ) )
					continue;
				const double mid = .5 * ( lo + hi );
				if ( a.z( mid ) > b.z( mid ) )
					std::swap( a, b );
				if ( std::max( b.z( lo ), b.z( hi ) ) <= top )
					continue;
				bands.push_back( { lo, hi, a, b } );
			}
	}
	// On each open span, endpoint ordering changes only where two
	// edges cross. A shared point at a corner has no transfer width.
	void crossing( double lo, double hi, const Line& a, const Line& b ) {
		if ( lo >= hi )
			return;
		const double u = a.z( lo ) - b.z( lo ), v = a.z( hi ) - b.z( hi );
		if ( ( u < 0 && v > 0 ) || ( u > 0 && v < 0 ) )
			cuts.push_back( lo + ( hi - lo ) * u / ( u - v ) );
	}
	void build( uint16_t slot, const Lip& l, std::span<const Face> skin ) {
		bands.clear();
		cuts.clear();
		for ( const Face& face : skin )
			project( l, face );
		if ( bands.empty() )
			return;
		const double top = l.top.z + l.uphill.z;
		const Line seam{ 0., 1., top, top };
		for ( size_t i = 0; i < bands.size(); ++i ) {
			const auto& a = bands[i];
			cuts.push_back( a.lo );
			cuts.push_back( a.hi );
			crossing( a.lo, a.hi, a.low, seam );
			crossing( a.lo, a.hi, a.high, seam );
			for ( size_t j = 0; j < i; ++j ) {
				const auto& b = bands[j];
				const double lo = std::max( a.lo, b.lo ), hi = std::min( a.hi, b.hi );
				crossing( lo, hi, a.high, b.high );
				crossing( lo, hi, a.low, b.high );
				crossing( lo, hi, a.high, b.low );
			}
		}
		std::sort( cuts.begin(), cuts.end() );
		for ( size_t k = 1; k < cuts.size(); ++k ) {
			const double a = cuts[k - 1], b = cuts[k], x = .5 * ( a + b );
			if ( !( a < x && x < b ) )
				continue;
			const Line* end = &seam;
			// Extend only along a continuously supported downslope
			// path. A single uncovered interval disconnects higher deck.
			bool moved;
			do {
				moved = false;
				for ( const auto& band : bands ) {
					if ( x <= band.lo || x >= band.hi || band.low.z( x ) > end->z( x ) ||
						 band.high.z( x ) <= end->z( x ) )
						continue;
					end = &band.high;
					moved = true;
				}
			} while ( moved );
			if ( end != &seam )
				limits.push_back( { slot, { a, b, end->z( a ), end->z( b ) } } );
		}
	}
};
// A real outlet may lie below and beyond the eave. Its skin is a
// collision target only where an authored downhill path of positive
// width links that eave to that particular opening. The catchment's
// rain area, storage and discharge law remain those of its owner.
struct Outlet {
	uint16_t slot{};
	Face face{};
	auto key() const {
		const auto a = face.at, e = face.along, f = face.up;
		return std::array<float, 12>{ a.x,
									  a.y,
									  a.z,
									  e.x,
									  e.y,
									  e.z,
									  f.x,
									  f.y,
									  f.z,
									  float( face.triangle ),
									  face.remainder.x,
									  face.remainder.y };
	}
	bool operator==( const Outlet& other ) const { return slot == other.slot && key() == other.key(); }
	bool receives( V3 point, V3 origin, V3 normal, float& distance ) const {
		const auto p = point - face.relative( origin );
		const auto u = face.along, v = face.up;
		const double area = double( u.x ) * v.y - double( u.y ) * v.x;
		if ( !area )
			return false;
		const double x = ( double( p.x ) * v.y - double( p.y ) * v.x ) / area;
		const double y = ( double( p.y ) * u.x - double( p.x ) * u.y ) / area;
		constexpr float guard = 8.f * std::numeric_limits<float>::epsilon();
		if ( x < -guard || x > 1. + guard || y < -guard || y > 1. + guard ||
			 ( face.triangle && x + y > 1. + guard ) )
			return false;
		const double error = std::abs( p.z - x * u.z - y * v.z );
		if ( error > distance || error > guard * std::max( 1.f, std::abs( point.z ) + std::abs( p.z ) ) )
			return false;
		if ( std::abs( simd_dot( normal, u ) ) > guard * simd_length( u ) ||
			 std::abs( simd_dot( normal, v ) ) > guard * simd_length( v ) )
			return false;
		distance = float( error );
		return true;
	}
};
struct Downstream {
	struct Side {
		V3 a, b;
		float from, to;
		bool inlet{};
		V3 at( float x ) const {
			if ( x == from )
				return a;
			if ( x == to )
				return b;
			return a + ( b - a ) * ( ( x - from ) / ( to - from ) );
		}
		bool joins( const Side& s ) const {
			const auto lo = std::max( from, s.from ), hi = std::min( to, s.to );
			if ( !( hi > lo ) )
				return false;
			const auto coincident = []( V3 x, V3 y ) {
				const auto local = simd_max( simd_max( simd_abs( x ), simd_abs( y ) ), V3{ 1, 1, 1 } );
				return simd_all( simd_abs( x - y ) <= 8.f * std::numeric_limits<float>::epsilon() * local );
			};
			return coincident( at( lo ), s.at( lo ) ) && coincident( at( hi ), s.at( hi ) );
		}
	};
	struct Panel {
		std::array<Side, 4> sides{};
		const Face* face{};
		unsigned count{};
		bool fed{}, drains{};
		bool sends( const Panel& to ) const {
			for ( unsigned j = 0; j < count; ++j )
				if ( !sides[j].inlet )
					for ( unsigned k = 0; k < to.count; ++k )
						if ( to.sides[k].inlet && sides[j].joins( to.sides[k] ) )
							return true;
			return false;
		}
	};
	std::vector<Outlet> result;
	std::vector<Panel> work;
	std::vector<size_t> ready;
	void build( uint16_t slot, const Lip& l, std::span<const Face> skin ) {
		if ( !( l.a.z < l.top.z ) )
			return;
		const V2 axis = simd_normalize( l.span.xy );
		V2 down{ -axis.y, axis.x };
		if ( simd_dot( down, l.uphill.xy ) > 0 )
			down = -down;
		const auto local = [&]( V3 p ) { return V3{ simd_dot( p.xy, axis ), simd_dot( p.xy, down ), p.z }; };
		const auto left = local( l.a - l.top ), right = local( l.b - l.top );
		if ( !( left.y > 0.f && right.y > 0.f && left.x < right.x ) )
			return;
		const auto span = simd_length( l.span.xy );
		const Side eave{ V3{}, V3{ span, 0, 0 }, 0.f, span }, exit{ left, right, left.x, right.x };
		const auto run = std::max( left.y, right.y );
		const auto margin = 8.f * std::numeric_limits<float>::epsilon();
		work.clear();
		for ( const auto& f : skin ) {
			if ( f.high <= l.a.z || f.high > l.top.z )
				continue;
			const auto n = simd_cross( f.along, f.up );
			if ( !( n.z * simd_dot( n.xy, down ) > 0.f ) )
				continue;
			const auto flow = n.z > 0.f ? n.xy : -n.xy;
			// Round common endpoints in the same geometry frame as the
			// source. Direction and seam checks then stay eave-relative.
			const auto at = f.relative( l.top ), e = at + f.along, h = at + f.up;
			const unsigned count = f.triangle ? 3 : 4;
			const V3 q[] = { local( at ), local( e ), local( f.triangle ? h : e + f.up ), local( h ) };
			V3 centre{};
			bool inside = true;
			for ( unsigned i = 0; i < count; ++i ) {
				const auto p = q[i];
				if ( p.x < -span * margin || p.x > span * ( 1.f + margin ) || p.y < -run * margin ||
					 p.y > run * ( 1.f + margin ) || p.z < left.z * ( 1.f + margin ) ||
					 p.z > -left.z * margin ) {
					inside = false;
					break;
				}
				centre += p;
			}
			if ( !inside )
				continue;
			centre /= float( count );
			const V2 direction{ simd_dot( flow, axis ), simd_dot( flow, down ) };
			Panel panel;
			panel.face = &f;
			for ( unsigned i = 0; i < count; ++i ) {
				auto a = q[i], b = q[( i + 1 ) % count];
				if ( a.x > b.x )
					std::swap( a, b );
				if ( !( b.x > a.x ) )
					continue;
				const V2 normal{ a.y - b.y, b.x - a.x };
				const auto rate = simd_dot( normal, direction );
				if ( std::abs( rate ) <= margin * simd_length( normal ) * simd_length( direction ) )
					continue;
				const bool inlet = rate * simd_dot( normal, V2( centre.xy - a.xy ) ) > 0;
				Side side{ a, b, a.x, b.x, inlet };
				panel.sides[panel.count++] = side;
				if ( inlet )
					panel.fed |= side.joins( eave );
				else
					panel.drains |= side.joins( exit );
			}
			if ( panel.count )
				work.push_back( panel );
		}
		if ( work.empty() )
			return;
		// At publication only, intersect the forward and reverse reachable
		// sets. A dead end and an isolated outlet are both excluded.
		const auto walk = [&]( bool forward ) {
			ready.clear();
			for ( size_t i = 0; i < work.size(); ++i )
				if ( forward ? work[i].fed : work[i].drains )
					ready.push_back( i );
			for ( size_t k = 0; k < ready.size(); ++k ) {
				const auto& a = work[ready[k]];
				for ( size_t i = 0; i < work.size(); ++i ) {
					auto& b = work[i];
					bool& seen = forward ? b.fed : b.drains;
					if ( seen || !( forward ? a.sends( b ) : b.sends( a ) ) )
						continue;
					seen = true;
					ready.push_back( i );
				}
			}
		};
		walk( true );
		walk( false );
		const auto begin = result.size();
		for ( const auto& p : work )
			if ( p.fed && p.drains )
				result.push_back( { slot, *p.face } );
		const auto first = result.begin() + begin;
		std::sort( first, result.end(), []( const auto& a, const auto& b ) { return a.key() < b.key(); } );
		result.erase( std::unique( first, result.end() ), result.end() );
	}
};
} // namespace receiving

// Immutable reads and disjoint plans precede one stable commit. The registry
// stores the active instances. A bounded off-screen cache keeps actual stock
// and rejected packets through short returns, with explicit export on eviction.
class Catchments {
	struct Handle {
		Entity e;
		uint32_t id;
		Conditions air{};
		bool awake{ true };
		int x0{}, x1{};
		size_t first{}, end{}, firstOutlet{}, endOutlet{};
	};
	struct Work {
		Plan plan{};
		Conditions air{};
	};
	struct Parked {
		uint32_t id;
		Storage stock;
	};
	static constexpr size_t capacity = 512;
	std::vector<Handle> active;
	// A roof spanning thousands of square metres needs one entry per
	// affected row. Rows carry only indices into the active sources.
	// Equal-height ties are resolved by source identity.
	struct RoofRow {
		int y;
		uint16_t slot;
	};
	std::vector<RoofRow> rows;
	std::vector<uint16_t> wide;
	std::vector<receiving::Edge> limits;
	std::vector<receiving::Outlet> outlets;
	bool connected( const Handle& h, float along, float z ) const {
		for ( size_t i = h.first; i < h.end; ++i ) {
			const auto& e = limits[i].top;
			// Compare the same representable seam that the incoming
			// single-precision projection can produce at either edge.
			if ( along >= float( e.a ) && along <= float( e.b ) &&
				 z <= float( e.z( std::clamp( double( along ), e.a, e.b ) ) ) )
				return true;
		}
		return false;
	}
	void indexSkins( const Registry& world ) {
		rows.clear();
		wide.clear();
		size_t edge = 0, mouth = 0;
		for ( uint16_t slot = 0; slot < active.size(); ++slot ) {
			auto& h = active[slot];
			const auto& l = current( world, h ).state;
			h.first = edge;
			double extent = 1.;
			while ( edge < limits.size() && limits[edge].slot == slot ) {
				const auto& q = limits[edge++].top;
				extent = std::max( extent, ( std::max( q.za, q.zb ) - l.top.z ) / l.uphill.z );
			}
			h.end = edge;
			const V2 a = l.top.xy, b = l.span.xy, c = l.uphill.xy * float( extent );
			V2 size = simd_abs( b ) + simd_abs( c );
			V2 low = a + simd_min( b, V2{} ) + simd_min( c, V2{} ),
			   high = a + simd_max( b, V2{} ) + simd_max( c, V2{} );
			h.firstOutlet = mouth;
			while ( mouth < outlets.size() && outlets[mouth].slot == slot ) {
				const auto& face = outlets[mouth++].face;
				const auto bound = [&]( V3 p ) {
					low = simd_min( low, V2( p.xy ) );
					high = simd_max( high, V2( p.xy ) );
				};
				bound( face.at );
				bound( face.at + face.along );
				bound( face.at + face.up );
				if ( !face.triangle )
					bound( face.at + face.along + face.up );
			}
			h.endOutlet = mouth;
			if ( h.firstOutlet != mouth )
				size = simd_max( size, high - low );
			// The broad phase alone has a small floating-point guard. The
			// signed narrow-phase projection remains exact at both shared edges.
			const auto pad = 8.f * std::numeric_limits<float>::epsilon() * ( simd_abs( a ) + size + 1.f );
			if ( !( size.y <= 1.e5f && size.x < 1.e7f ) ) {
				wide.push_back( slot );
				continue;
			}
			const StaticTile lo = StaticTile::at( low - pad );
			const StaticTile hi = StaticTile::at( high + pad );
			h.x0 = lo.x;
			h.x1 = hi.x;
			for ( int y = lo.y; y <= hi.y; ++y )
				rows.push_back( { y, slot } );
		}
		std::sort( rows.begin(), rows.end(), []( const auto& l, const auto& r ) {
			return l.y < r.y || ( l.y == r.y && l.slot < r.slot );
		} );
	}
	std::vector<Parked> parked;
	std::vector<Work> work;
	std::vector<size_t> queue;
	Balance ledger{};
	liquids::storage::Source supply{};
	std::optional<double> thermometer{};
	std::optional<surface_flux::Rain> previousRain{};

	ThermalAccount charges{};
	uint64_t weather{}, birth{}, history{ 1469598103934665603ull };
	V3 previousGravity{};
	bool dirty{}, awake{};
	static Placement placement( uint32_t id ) { return { City::source.data.seed, 0x64726970u, id }; }
	template <class Row> static auto lower( auto& rows, Row id ) {
		return std::lower_bound( rows.begin(), rows.end(), id,
								 []( const auto& a, uint32_t key ) { return a.id < key; } );
	}
	static const Roof& current( const Registry& world, const Handle& h ) {
		const auto* source = world.get<Drip>( h.e );
		if ( !source || source->lip.state.id != h.id )
			throw std::logic_error( "Roof component lost" );
		return source->lip;
	}
	void mix( uint64_t bits ) { history = ( history ^ bits ) * 1099511628211ull; }
	void scalar( double x ) { mix( std::bit_cast<uint64_t>( x ) ); }
	void account( const Storage& old, const Storage& s, uint32_t id ) {
		ledger.storedM3 += s.total() - old.total();
		if ( s.thermal.source || old.thermal.source ) {
			charges.stored += s.inventory();
			charges.stored += liquids::storage::scaled( old.inventory(), -1. );
			charges.iceKg += s.iceKg() - old.iceKg();
			for ( const auto& q : { s.thermal.panel.held, s.thermal.lip.held, s.delayed.water.held } ) {
				scalar( q.massKg );
				scalar( q.saltKg );
				scalar( q.enthalpyJ );
			}
		}
		ledger.delayedM3 += s.delayed.volumeM3 - old.delayed.volumeM3;
		ledger.lipM3 += s.lipM3 - old.lipM3;
		mix( id );
		mix( s.version );
		mix( s.issued );
		scalar( s.roofM3 );
		scalar( s.lipM3 );
		scalar( s.delayed.volumeM3 );
		scalar( s.remainingS );
		scalar( s.elapsedS );
		mix( s.running );
	}
	void replace( Registry& world, const Handle& h, const Storage& s ) {
		auto updated = current( world, h );
		if ( updated.mutation.version + 1 != s.version )
			throw std::logic_error( "Repeated runoff receipt" );
		account( updated.mutation, s, h.id );
		updated.mutation = s;
		if ( !world.replace( h.e, Drip{ updated } ) )
			throw std::logic_error( "Retired roof" );
	}
	void retire( Registry& world, const Handle& h ) {
		parked.push_back( { h.id, current( world, h ).mutation } );
		if ( !world.destroy( h.e ) )
			throw std::logic_error( "Missing roof at unload" );
	}
	Handle create( Registry& world, const Lip& l, const Profile& profile ) {
		const auto e = world.create();
		if ( !world.attach( e, placement( l.id ) ) )
			throw std::logic_error( "Duplicate roof identity" );
		const auto variation = variationFor( e, profile.uuid ).run( Context<fx::Unit>{ world, {} } );
		if ( !variation )
			throw std::logic_error( "Missing roof placement" );
		Storage s{};
		const auto it =
			std::find_if( parked.begin(), parked.end(), [&]( const auto& p ) { return p.id == l.id; } );
		if ( it != parked.end() ) {
			s = it->stock;
			parked.erase( it );
		} else {
			// Disjoint serial ranges survive even a long eviction and return.
			s.issued = ( birth++ ) << 32u;
			s.thermal.source = supply;
		}
		const auto variant = traits( variation.value(), l, profile.data );
		if ( !world.attach( e, Drip{ { &profile, l, variant, s } } ) )
			throw std::logic_error( "Failed to activate roof" );
		return { e, l.id };
	}
	template <class Site, class Admit>
	void pass( Registry& world, const Site& city, double dt, double later, V3 gravity, const Admit& consume,
			   std::optional<surface_flux::Rain> measuredRain ) {
		if ( active.empty() )
			return;
		const auto revision = city.weatherRevision();
		const bool refresh = dirty || revision != weather || previousRain != measuredRain ||
							 simd_any( gravity != previousGravity );
		if ( !refresh && ( !awake || dt == 0 ) )
			return;
		queue.clear();
		for ( size_t i = 0; i < active.size(); ++i )
			if ( refresh || active[i].awake )
				queue.push_back( i );
		const Registry& stable = world;
		const auto sample = [&]( size_t j ) {
			const size_t i = queue[j];
			const auto& handle = active[i];
			const auto& instance = current( stable, handle );
			auto& out = work[i];
			if ( refresh ) {
				const auto pt = instance.state.rainCm;
				out.air = exposure( city.climate( pt, false ), gravity, instance.base->data, supply,
									thermometer, measuredRain );
			} else
				out.air = handle.air;

			const auto effect = handle.e.send( Supply{ handle.id, instance.mutation.version, dt, later } );
			const auto result = effect.run( Context<Conditions>{ stable, out.air } );
			if ( !result )
				throw std::domain_error( "Invalid roof supply" );
			out.plan = result.value();
		};
		if ( queue.size() >= 128 ) {
			if ( !jobs::parallelFor( queue.size(), 32, sample ) )
				throw std::runtime_error( "Interrupted roof supply" );
		} else
			for ( size_t j = 0; j < queue.size(); ++j )
				sample( j );
		bool ongoing = false;
		for ( size_t i : queue ) {
			auto& h = active[i];
			const auto& p = work[i].plan;
			auto s = p.next;
			if ( s.thermal.source ) {
				charges.accept( p.transfer );
				ledger.changeM3 += s.total() - current( world, h ).mutation.total() - p.initialM3 -
								   p.incidentM3 + p.evaporatedM3;
			}
			if ( p.offer ) {
				if ( consume( std::as_const( s.delayed ) ) ) {
					ledger.shedM3 += s.delayed.volumeM3;
					charges.shed += s.delayed.water.held;
					s.issued = s.delayed.serial;
					s.delayed = {};
					++ledger.accepted;
				} else
					++ledger.denied;
			}
			ledger.initialM3 += p.initialM3;
			ledger.incidentM3 += p.incidentM3;
			ledger.evaporatedM3 += p.evaporatedM3;
			replace( world, h, s );
			h.air = work[i].air;
			h.awake = p.active;
			ongoing |= p.active;
		}
		previousGravity = gravity;
		weather = revision;
		if ( previousRain != measuredRain ) {
			mix( measuredRain ? 0x7261696eu : 0x6175746fu );
			if ( measuredRain )
				scalar( measuredRain->liquidMmPerHour );
			previousRain = measuredRain;
		}

		awake = ongoing;
		dirty = false;
	}

public:
	size_t size() const { return active.size(); }
	bool needsStep() const { return dirty || awake; }
	Balance balance() const { return ledger; }
	const ThermalAccount& thermalAccount() const { return charges; }
	void thermal( liquids::Placement from, std::optional<double> rainKelvin = {} ) {
		liquids::storage::Source request;
		request.bind( from );
		if ( !request || ( rainKelvin && !( *rainKelvin > 0. && std::isfinite( *rainKelvin ) ) ) )
			throw std::invalid_argument( "Invalid roof supply material" );
		if ( supply.fill == request.fill && thermometer == rainKelvin )
			return;
		if ( !active.empty() || !parked.empty() || birth )
			throw std::logic_error( "Roof material changed without reset" );
		supply = request;
		thermometer = rainKelvin;
		for ( auto b : supply.fill->uuid.bytes )
			mix( b );
		if ( thermometer )
			scalar( *thermometer );
	}
	uint64_t digest() const { return history; }
	void clear( Registry& world ) {
		for ( const auto& h : active )
			if ( !world.destroy( h.e ) )
				throw std::logic_error( "Missing roof at clear" );
		*this = {};
	}
	void publish( Registry& world, std::span<const Lip> lips, const Profile& profile = standard ) {
		publish( world, lips, profile, {} );
	}

private:
	void publish( Registry& world, std::span<const Lip> lips, const Profile& profile,
				  std::span<const receiving::Face> skin ) {
		if ( lips.size() > capacity )
			throw std::length_error( "Roof residency exceeded" );
		if ( !valid( profile.data ) || !profile.uuid )
			throw std::domain_error( "Invalid runoff profile" );
		std::vector<Lip> ordered( lips.begin(), lips.end() );
		std::sort( ordered.begin(), ordered.end(), []( const Lip& a, const Lip& b ) { return a.id < b.id; } );
		uint32_t last = 0;
		for ( const auto& l : ordered ) {
			if ( !valid( l ) )
				throw std::domain_error( "Invalid roof geometry" );
			if ( l.id == last )
				throw std::logic_error( "Duplicate roof identity" );
			last = l.id;
		}
		for ( const auto& h : active )
			if ( current( world, h ).base != &profile )
				throw std::domain_error( "Roof resource changed without reset" );
		world.reserve<Drip>( capacity );
		world.reserve<Placement>( capacity );
		std::vector<Handle> next;
		next.reserve( ordered.size() );
		queue.reserve( ordered.size() );
		work.resize( ordered.size() );
		size_t old = 0;
		double exposed = 0.;
		bool changed = ordered.size() != active.size();
		for ( const auto& l : ordered ) {
			exposed += l.areaM2;
			while ( old < active.size() && active[old].id < l.id )
				retire( world, active[old++] );
			if ( old < active.size() && active[old].id == l.id ) {
				const auto h = active[old++];
				const auto& instance = current( world, h );
				if ( !( instance.state == l ) ) {
					auto revised = instance;
					revised.state = l;
					revised.variant = traits( instance.variant.key, l, profile.data );
					if ( !world.replace( h.e, Drip{ revised } ) )
						throw std::logic_error( "Roof moved during stream" );
					changed = true;
				}
				next.push_back( h );
			} else {
				next.push_back( create( world, l, profile ) );
				changed = true;
			}
		}
		while ( old < active.size() )
			retire( world, active[old++] );
		const size_t retired = parked.size() > capacity ? parked.size() - capacity : 0;
		for ( size_t i = 0; i < retired; ++i ) {
			const auto& p = parked[i];
			ledger.departedM3 += p.stock.total();
			charges.departed += p.stock.inventory();
			account( p.stock, {}, p.id );
		}
		parked.erase( parked.begin(), parked.begin() + retired );
		active.swap( next );
		ledger.exposedM2 = exposed;
		// Aperture changes can leave the exposed shape and all storage
		// intact. Rebuild only the immutable impact map in that case.
		receiving::Chart chart;
		receiving::Downstream ducts;
		if ( !skin.empty() )
			for ( uint16_t i = 0; i < ordered.size(); ++i ) {
				chart.build( i, ordered[i], skin );
				ducts.build( i, ordered[i], skin );
			}
		const bool revised = limits != chart.limits;
		if ( revised ) {
			limits.swap( chart.limits );
			mix( limits.size() );
			for ( const auto& e : limits ) {
				mix( e.slot );
				scalar( e.top.a );
				scalar( e.top.b );
				scalar( e.top.za );
				scalar( e.top.zb );
			}
		}
		const bool adjusted = outlets != ducts.result;
		if ( adjusted ) {
			outlets.swap( ducts.result );
			mix( outlets.size() );
			for ( const auto& outlet : outlets ) {
				mix( outlet.slot );
				for ( const auto coordinate : outlet.key() )
					scalar( coordinate );
			}
		}
		if ( changed || revised || adjusted )
			indexSkins( world );
		if ( changed ) {
			mix( active.size() );
			for ( const auto& h : active ) {
				mix( h.id );
				scalar( current( world, h ).state.areaM2 );
			}
			dirty = awake = !active.empty();
		}
	}

public:
	template <class Site> void stream( Registry& world, const Site& city ) {
		std::vector<Lip> markers;
		for ( const auto& p : city.parcels() )
			appendCatchments( markers, city, p );
		publish( world, markers, standard, receiving::faces( city ) );
	}
	// An empty normal denotes a one-sided canopy crossing. Solid hits
	// additionally require a matching upward tangent plane at contact.
	// Subtract the origin before projection to preserve local precision.
	uint32_t receiver( const Registry& world, V3 hitCm, uint32_t from, float toleranceCm = 1.f, V3 normal = {},
					   V3 originCm = {} ) const {
		const V3 hitWorldCm = hitCm + originCm;
		const bool solid = simd_any( normal != V3{} );
		if ( solid && !( normal.z > 0 && std::abs( simd_length_squared( normal ) - 1.f ) < 1.e-3f ) )
			return 0;
		if ( !( toleranceCm >= 0 && toleranceCm <= 100.f && simd_length_squared( hitWorldCm ) < 1.e14f ) )
			return 0;
		uint32_t match = 0;
		float best = toleranceCm;
		const auto visit = [&]( const Handle& h ) {
			if ( h.id == from )
				return;
			for ( auto i = h.firstOutlet; i < h.endOutlet; ++i ) {
				auto distance = best;
				if ( outlets[i].receives( hitCm, originCm, normal, distance ) &&
					 ( !match || distance < best || h.id < match ) ) {
					match = h.id;
					best = distance;
				}
			}
			const auto& l = current( world, h ).state;
			const auto d = hitCm - ( l.top - originCm );
			const float area = det( l.span.xy, l.uphill.xy );
			const float s = det( d.xy, l.uphill.xy ) / area;
			const float t = det( l.span.xy, d.xy ) / area;
			if ( s < 0 || s > 1 || t < 0 )
				return;
			const float dist = std::abs( d.z - t * l.uphill.z );
			if ( dist > best )
				return;
			if ( t > 1 && !connected( h, s, l.top.z + t * l.uphill.z ) )
				return;
			if ( solid ) {
				// A neighbouring ledge just above the roof or a wall
				// through the skin is a terminal solid, not a new source.
				const float guard = 8.f * std::numeric_limits<float>::epsilon();
				const float tolerance = guard * std::max( 1.f, std::abs( d.z ) + std::abs( hitCm.z ) );
				if ( dist > tolerance ||
					 std::abs( simd_dot( normal, l.span ) ) > guard * simd_length( l.span ) ||
					 std::abs( simd_dot( normal, l.uphill ) ) > guard * simd_length( l.uphill ) )
					return;
			}
			if ( !match || dist < best || h.id < match ) {
				match = h.id;
				best = dist;
			}
		};
		const StaticTile tile = StaticTile::at( hitWorldCm.xy );
		auto at = std::lower_bound( rows.begin(), rows.end(), tile.y,
									[]( const RoofRow& row, int y ) { return row.y < y; } );
		for ( ; at != rows.end() && at->y == tile.y; ++at ) {
			const auto& h = active[at->slot];
			if ( tile.x >= h.x0 && tile.x <= h.x1 )
				visit( h );
		}
		for ( uint16_t i : wide )
			visit( active[i] );
		return match;
	}
	bool deposit( Registry& world, uint32_t receivingLip, double volumeM3, const liquids::Charge& water = {} ) {
		auto i = lower( active, receivingLip );
		if ( i == active.end() || i->id != receivingLip )
			return false;
		const auto& old = current( world, *i ).mutation;
		auto event = i->e.send( Inflow{ receivingLip, old.version, volumeM3, water } );
		const auto receipt = event.run( Context<fx::Unit>{ world, {} } );
		if ( !receipt )
			return false;
		const auto& result = receipt.value();
		if ( supply ) {
			charges.accept( result.transfer );
			const auto vaporM3 = result.transfer.vaporKg / rho;
			ledger.evaporatedM3 += vaporM3;
			ledger.changeM3 += result.stock.total() - old.total() - volumeM3 + vaporM3;
		}
		replace( world, *i, result.stock );
		ledger.receivedM3 += volumeM3;
		i->awake = awake = true;
		return true;
	}
	// consume(r) is a non-reentrant admission. A false receipt defers
	// that exact packet. Any downstream deposit follows this ordered pass.
	template <class Site, class Admit>
	void advance( Registry& world, const Site& city, double seconds, V3 gravityMps2, const Admit& consume,
				  std::optional<surface_flux::Rain> measuredRain = {} ) {
		if ( measuredRain )
			(void)surface_flux::liquidKgM2S( 0.f, measuredRain );
		if ( !( seconds >= 0 && seconds <= 1 && simd_length_squared( gravityMps2 ) <= 10000.f ) )
			throw std::domain_error( "Invalid roof interval" );
		do {
			const double dt = std::min( seconds, periodS );
			seconds -= dt;
			pass( world, city, dt, seconds, gravityMps2, consume, measuredRain );
		} while ( seconds > 1.e-12 );
	}
};

} // namespace orra::physics::roof
