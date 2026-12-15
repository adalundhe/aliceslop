#pragma once
#include "RoofRelease.hpp"
#include "LiquidFlux.hpp"
#include "City.hpp"
#include "StaticTile.hpp"
#include "VariationEffects.hpp"
#include "Jobs.hpp"
#include "Resources/Generated/RoofRunoff.hpp"
#include "Resources/Generated/FluidResponse.hpp"
#include "Graph/Generated/LipFlow.hpp"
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
	bool operator==( const Lip& l ) const {
		return id == l.id && areaM2 == l.areaM2 && simd_all( a == l.a ) && simd_all( b == l.b ) &&
			   simd_all( uphill == l.uphill ) && simd_all( top == l.top ) && simd_all( span == l.span ) &&
			   simd_all( rainCm == l.rainCm );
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
	return l.id && l.areaM2 > 0 && l.areaM2 <= gross * 1.00001 && gross <= 1.e5 && point( l.a ) &&
		   point( l.b ) && point( l.rainCm ) && point( l.top ) && l.a.z == l.b.z && l.a.z <= l.top.z &&
		   l.span.z == 0 && l.uphill.z > 0 && l.uphill.z <= 20000 && simd_length_squared( l.uphill.xy ) >= 1 &&
		   simd_length_squared( l.uphill.xy ) <= 1.e10f && simd_length_squared( l.b - l.a ) >= 1 &&
		   simd_length_squared( l.b - l.a ) <= 1.e10f;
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
	double total() const { return roofM3 + lipM3 + delayed.volumeM3; }
};
using Roof = Instance<Data, Lip, Traits, Storage>;
struct Conditions {
	surface_flux::Flux flux{};
	V3 gravity{};
	float wetness{};
};
inline Conditions exposure( const weather::Climate& sky, V3 gravity, const Data& d ) {
	if ( !( sky.wetness >= 0 && sky.wetness <= 1 ) || sky.sheltered )
		throw std::invalid_argument( "Expected upstream exterior weather" );
	return { surface_flux::supply( sky.liquid(), sky.airC, sky.relativeHumidity, sky.windMps, gravity,
								   d.dryingScale ),
			 gravity, sky.wetness };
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
inline double dropVolume( double outerRadiusM, double gravity ) {
	if ( !( gravity > 0 && outerRadiusM > 0 ) )
		return std::numeric_limits<double>::infinity();
	const double bond = rho * gravity * outerRadiusM * outerRadiusM / tension;
	const double hold = outerRadiusM * outerRadiusM * outerRadiusM * std::pow( 3.60 / bond, 3. / 2.81 );
	return std::min( hold, 2. * pi * outerRadiusM * tension / ( rho * gravity ) );
}
struct Detachment {
	double volumeM3{}, heightM{}, speedMps{}, diameterM{};
	unsigned columns{};
	graph::LipFlow::Outputs regime{};
};
inline Detachment detach( const Roof& lip, const Flow& f, double outM3, double wetDepthM, double seconds,
						  double tipM3, bool continuing ) {
	const auto& d = lip.base->data;
	const double ratio = double( d.wettedDiameterMm ) / d.edgeDiameterMm;
	const double diameter = lip.variant.edgeM;
	const double volume = dropVolume( .5 * ratio * diameter, f.normal );
	if ( !( f.normal > 0 && seconds > 0 ) )
		return { volume };
	// The unstable wavelength of an ideal hanging sheet supplies a
	// spacing scale. Width and construction determine the number of
	// unresolved feed paths, independently of transport strand count.
	const double spacing = 2. * pi * std::sqrt( 2. * tension / ( rho * f.normal ) ) * d.groupSpacing;
	const auto count = std::max( 1u, unsigned( std::ceil( f.outletWidthM / spacing ) ) );
	const double supply = outM3 / seconds, q = supply / count;
	const double u = wetDepthM > 0 ? supply / ( f.sheetWidthM * wetDepthM ) : 0.;
	const double limit = std::sqrt( std::min( u * u, 2. * f.head ) + 2. * f.normal * f.fallM );
	const double speed = std::min( limit, 4. * q / ( pi * diameter * diameter ) );
	const double actual = speed > 0 ? std::sqrt( 4. * q / ( pi * speed ) ) : diameter;
	const double weber = rho * speed * speed * actual / tension;
	const double bondProduct = rho * f.normal * actual * actual * ratio / ( 2. * tension );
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
};
inline void wet( Plan& plan, const Lip& l, const auto& f, const Conditions& c, double dt ) {
	if ( !( dt > 0 ) )
		return;
	auto& s = plan.next;
	const double rain = dt * c.flux.rainMps * l.areaM2;
	s.roofM3 += rain;
	plan.incidentM3 += rain;
	// Exposed area shrinks to the wetted lip after the panel dries.
	// Keep refused packets intact for a later exactly-once handoff.
	const double potential = dt * c.flux.dryMps;
	const double dryPanel = std::min( s.roofM3, potential * f.areaM2 );
	const double dryLip =
		std::min( s.lipM3, std::min( potential * f.outletWidthM * f.fallM, potential * f.areaM2 - dryPanel ) );
	s.roofM3 -= dryPanel;
	s.lipM3 -= dryLip;
	plan.evaporatedM3 += dryPanel + dryLip;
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
	const double out = drain( mobile, dt, f );
	s.roofM3 -= out;
	s.lipM3 += out;
	if ( !( f.normal > 0 && s.lipM3 + s.delayed.volumeM3 > 0 ) ) {
		s.running = false;
		return;
	}
	if ( s.delayed.volumeM3 > 0 ) {
		s.delayed.ageS = ageS;
		plan.offer = true;
		return;
	}
	const auto q = detach( lip, f, out, mobile / f.areaM2, dt, s.lipM3, s.running );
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
		wet( result, l, lip.variant.skin, c, seconds );
		++s.version;
		result.active = true;
		return result;
	}
	// Even a dry weather edge observes a local service phase. There is
	// no vapor budget to spend on an empty panel and no launch to make.
	if ( s.seeded && c.flux.rainMps == 0 && s.total() == 0 ) {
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
		s.roofM3 += result.initialM3;
		s.remainingS = lip.variant.phaseS;
		s.seeded = true;
	}
	const double leading = std::min( seconds, s.remainingS );
	wet( result, l, f, c, leading );
	const double trailing = seconds - leading;
	if ( seconds > 0 && s.remainingS <= 1.e-12 ) {
		serve( result, lip, f, laterS + trailing );
		wet( result, l, f, c, trailing );
	}
	++s.version;
	// No per-frame visit for a dry, gravity-blocked, saturated or
	// subcritical resting inventory. Forcing and delivery wake it.
	const double outer =
		.5 * lip.variant.edgeM * lip.base->data.wettedDiameterMm / lip.base->data.edgeDiameterMm;
	result.active = c.flux.rainMps > 0 ||
					( c.flux.dryMps > 0 && ( s.roofM3 > 0 || ( s.lipM3 > 0 && f.fallM > 0 ) ) ) ||
					( f.gain > 0 && s.roofM3 > lip.variant.retentionM3 ) ||
					( f.normal > 0 && ( result.offer || s.delayed.volumeM3 > 0 ||
										( s.lipM3 > 0 && s.lipM3 >= dropVolume( outer, f.normal ) ) ) );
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
struct Inflow {
	using Receivers = Components<Drip>;
	using Services = fx::Unit;
	using Reply = Storage;
	using Error = Supply::Error;
	uint32_t source;
	uint64_t version;
	double volumeM3;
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
	auto receive( const Inflow& event, const Storage& ) const {
		using R = fx::Result<Storage, Inflow::Error>;
		return fx::defer<Storage, Inflow::Error, fx::Unit>( [instance = lip, event]( const fx::Unit& ) {
			if ( event.source != instance.state.id || event.version != instance.mutation.version )
				return R::failure( Inflow::Error::Stale );
			if ( !( event.volumeM3 > 0 && event.volumeM3 <= 1.e4 ) )
				return R::failure( Inflow::Error::Invalid );
			auto s = instance.mutation;
			s.roofM3 += event.volumeM3;
			++s.version;
			return R::success( s );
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
};
template <class Site> std::vector<Face> faces( const Site& city ) {
	std::vector<Face> out;
	const auto box = []( V2, V2, float, float ) {};
	const auto plane = [&]( V3 at, V2 u, V2 v, V2 rise, bool triangle ) {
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
		out.push_back( { at, e, f, triangle, at.z + peak } );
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
		size_t first{}, end{};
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
		size_t edge = 0;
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
			const V2 size = simd_abs( b ) + simd_abs( c );
			// The broad phase alone has a small floating-point guard. The
			// signed narrow-phase projection remains exact at both shared edges.
			const auto pad = 8.f * std::numeric_limits<float>::epsilon() * ( simd_abs( a ) + size + 1.f );
			if ( !( size.y <= 1.e5f && size.x < 1.e7f ) ) {
				wide.push_back( slot );
				continue;
			}
			const StaticTile lo = StaticTile::at( a + simd_min( b, V2{} ) + simd_min( c, V2{} ) - pad );
			const StaticTile hi = StaticTile::at( a + simd_max( b, V2{} ) + simd_max( c, V2{} ) + pad );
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
		}
		const auto variant = traits( variation.value(), l, profile.data );
		if ( !world.attach( e, Drip{ { &profile, l, variant, s } } ) )
			throw std::logic_error( "Failed to activate roof" );
		return { e, l.id };
	}
	template <class Site, class Admit>
	void pass( Registry& world, const Site& city, double dt, double later, V3 gravity, const Admit& consume ) {
		if ( active.empty() )
			return;
		const auto revision = city.weatherRevision();
		const bool refresh = dirty || revision != weather || simd_any( gravity != previousGravity );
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
			out.air =
				refresh ? exposure( city.climate( instance.state.rainCm, false ), gravity, instance.base->data )
						: handle.air;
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
			if ( p.offer ) {
				if ( consume( std::as_const( s.delayed ) ) ) {
					ledger.shedM3 += s.delayed.volumeM3;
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
		awake = ongoing;
		dirty = false;
	}

public:
	size_t size() const { return active.size(); }
	bool needsStep() const { return dirty || awake; }
	Balance balance() const { return ledger; }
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
			account( p.stock, {}, p.id );
		}
		parked.erase( parked.begin(), parked.begin() + retired );
		active.swap( next );
		ledger.exposedM2 = exposed;
		// Aperture changes can leave the exposed shape and all storage
		// intact. Rebuild only the immutable impact map in that case.
		receiving::Chart chart;
		if ( !skin.empty() )
			for ( uint16_t i = 0; i < ordered.size(); ++i )
				chart.build( i, ordered[i], skin );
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
		if ( changed || revised )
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
			for ( const auto& d : city.drips( p ) ) {
				const auto rain = d.rainCm;
				markers.push_back( { d.a + p.origin, d.b + p.origin, d.uphill, d.top + p.origin, d.spanCm,
									 rain + p.origin, d.areaM2, d.id } );
			}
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
	bool deposit( Registry& world, uint32_t receivingLip, double volumeM3 ) {
		auto i = lower( active, receivingLip );
		if ( i == active.end() || i->id != receivingLip )
			return false;
		auto event = i->e.send( Inflow{ receivingLip, current( world, *i ).mutation.version, volumeM3 } );
		const auto receipt = event.run( Context<fx::Unit>{ world, {} } );
		if ( !receipt )
			return false;
		replace( world, *i, receipt.value() );
		ledger.receivedM3 += volumeM3;
		i->awake = awake = true;
		return true;
	}
	// consume(r) is a non-reentrant admission. A false receipt defers
	// that exact packet. Any downstream deposit follows this ordered pass.
	template <class Site, class Admit>
	void advance( Registry& world, const Site& city, double seconds, V3 gravityMps2, const Admit& consume ) {
		if ( !( seconds >= 0 && seconds <= 1 && simd_length_squared( gravityMps2 ) <= 10000.f ) )
			throw std::domain_error( "Invalid roof interval" );
		do {
			const double dt = std::min( seconds, periodS );
			seconds -= dt;
			pass( world, city, dt, seconds, gravityMps2, consume );
		} while ( seconds > 1.e-12 );
	}
};
} // namespace orra::physics::roof
