#pragma once
#include "Game/Physics/FluidLoad.hpp"

namespace orra::physics::water {
// One value per active physics interval, passed to both the primary
// entry release and post-bulk wall drain. No frame clock is retained.
struct AdmissionBudget {
	static constexpr unsigned maxOffers = 64, maxTrials = 128;
	unsigned offers{}, trials{};
};
// A physical plate can be a closed or inclined cut through a cell.
// sample.supportCm addresses the wet donor. surfaceCm remains the
// geometric point on the plate. Both use the solver's current origin
// in centimetres, never coordinates relative to a fluid page.
struct WallAnchor {
	V3 supportCm{};
	int site = -1;
};
// One disjoint portion of incident water at a sampled face. All
// velocities are in one inertial frame. The normal points into liquid.
// incomingKg is measured before transmission. availableJ is measured
// in the wall frame after reflection, transmission and run-up work.
struct WallImpact {
	uint64_t receiver{}, reach{}, event{};
	V3 surfaceCm{}, normal{}, wallMps{}, incidentMps{};
	float widthM{}, wetM{}, riseM{}, permeability{}, fraction{};
	double incomingKg{}, availableJ{};
	// Optional instantaneous twist about surfaceCm. A prescribed
	// receiver has zero inverse mass. A finite receiver supplies an
	// upper bound on point inverse mass over the launch footprint.
	V3 wallRadS{};
	float inverseKg{};
	WallAnchor anchor{};
};

// Accepted transfers only. The receiver's impulse is the difference
// between the admitted incoming momentum and the outgoing drops.
// The moment is about surfaceCm, including the paid run-up arm.
// wallWorkJ is signed work delivered to the receiver at its input twist.
struct WallReceipt {
	uint64_t receiver{}, reach{}, event{};
	V3 surfaceCm{}, particleNs{}, wallNs{}, wallNms{};
	float fraction{};
	unsigned drops{};
	double kg{}, spentJ{}, wallWorkJ{};
};

namespace wall {
inline double square( double v ) {
	return v * v;
}
inline double norm2( V3 v ) {
	return square( v.x ) + square( v.y ) + square( v.z );
}
inline bool finite( const WallImpact& x ) {
	return x.anchor.site >= -1 && ( x.anchor.site < 0 || norm2( x.anchor.supportCm ) < 1.e14 ) && x.event &&
		   x.reach && x.receiver && norm2( x.surfaceCm ) < 1.e14 &&
		   std::abs( norm2( x.normal ) - 1. ) < 1.e-3 && norm2( x.wallMps ) <= 1.e8 &&
		   norm2( x.incidentMps ) <= 1.e8 && norm2( x.wallRadS ) <= 1.e8 && x.widthM > 0 && x.wetM > 0 &&
		   x.riseM >= 0 && x.permeability >= 0 && x.permeability < 1 && x.fraction >= 0 && x.fraction <= 1 &&
		   x.incomingKg > 0 && x.availableJ > 0 && x.inverseKg >= 0 &&
		   std::isfinite( double( x.widthM ) + x.wetM + x.riseM + x.inverseKg ) &&
		   std::isfinite( x.incomingKg + x.availableJ );
}
// The wet geometry keeps one packed face chart for the whole page.
// Query its actual tapered skin rather than the projected static
// cut used to transport hydraulic volume. All arguments in this
// kernel are local to the wet page, in centimetres.
inline float edgeSquared( V3 p, V3 a, V3 b ) {
	const V3 d = b - a;
	const float n = simd_length_squared( d );
	return simd_length_squared(
		p - ( a + d * ( n > 0 ? std::clamp( simd_dot( p - a, d ) / n, 0.f, 1.f ) : 0.f ) ) );
}
inline float triangleSquared( V3 p, V3 a, V3 b, V3 c ) {
	const V3 u = b - a, v = c - a, n = simd_cross( u, v );
	const float area = simd_length_squared( n );
	if ( area > 0 && simd_dot( n, simd_cross( u, p - a ) ) >= 0 &&
		 simd_dot( n, simd_cross( c - b, p - b ) ) >= 0 && simd_dot( n, simd_cross( a - c, p - c ) ) >= 0 ) {
		const float dist = simd_dot( p - a, n ) / std::sqrt( area );
		return dist * dist;
	}
	return std::min( { edgeSquared( p, a, b ), edgeSquared( p, b, c ), edgeSquared( p, c, a ) } );
}
template <class Bank> inline bool touches( const Bank& bank, V3 p, float r, int nx, int ny, V2 pitch ) {
	const auto& table = bank.packet;
	if ( !bank.faces )
		return false;
	const V2 last{ float( nx - 1 ), float( ny - 1 ) };
	const V2 low = simd_clamp( ( V2( p.xy ) - r ) / pitch, V2{}, last );
	const V2 high = simd_clamp( ( V2( p.xy ) + r ) / pitch, V2{}, last );
	for ( int y = int( low.y ); y <= int( high.y ); ++y )
		for ( int x = int( low.x ); x <= int( high.x ); ++x ) {
			const unsigned cell = unsigned( y * nx + x );
			const auto range = unsigned( table[cell >> 2][cell & 3] );
			const unsigned first = range >> 8;
			for ( unsigned i = first; i < first + ( range & 255 ); ++i ) {
				const unsigned face = unsigned( table[bank.table + ( i >> 2 )][i & 3] );
				const auto* packet = table.data() + bank.record + 4 * face;
				const auto foot = packet[0], rise = packet[1], z = packet[2];
				const V3 a{ foot.x, foot.y, z.x }, b{ foot.z, foot.w, z.y };
				const V3 c = b + V3{ rise.z, rise.w, 1.f / z.w };
				const V3 d = a + V3{ rise.x, rise.y, 1.f / z.z };
				if ( triangleSquared( p, a, b, c ) < r * r || triangleSquared( p, a, c, d ) < r * r )
					return true;
			}
		}
	return false;
}
struct Jet {
	WallImpact impact;
	Sheet spray;
	V3 up{}, side{}, crestCm{};
	float radiusCm{}, slip{};
	double massKg{}, workJ{};
	explicit operator bool() const { return spray.count != 0; }
	// Watanabe & Ingram, eqs. 3.12–3.14. Use the initial spread
	// of log diameter. Centre at unit mean before applying the
	// already authored size scale and the finite resolved range.
	static float relativeSize( float u, float v ) {
		constexpr double sigma = .73;
		const double z = std::sqrt( -2. * std::log( double( u ) ) ) * std::cos( 2. * std::numbers::pi * v );
		return float( std::exp( sigma * ( z - .5 * sigma ) ) );
	}
	V3 pointVelocity( V3 p ) const {
		return impact.wallMps + simd_cross( impact.wallRadS, ( p - impact.surfaceCm ) * .01f );
	}
	// Span and rise are tangential. The only normal offset is the
	// resolved sphere's radius and a floating-point clearance.
	V3 launchSite( float r, float across, float clearance ) const {
		const float half = 50.f * impact.widthM;
		return crestCm + side * ( ( half - r ) * across ) + impact.normal * ( r + clearance );
	}
	V3 velocity( V3 point, float vertical, float phase, const Response& d ) const {
		const V3 carrier = pointVelocity( point );
		const float spread = std::sqrt( std::max( 0.f, 1.f - vertical * vertical ) );
		const auto tangent = std::sin( phase ) * spread + d.sprayTangentRatio * slip;
		const auto away = std::max( .02f, std::abs( std::cos( phase ) ) * spread );
		const auto direction = up * vertical + side * tangent + impact.normal * away;
		return carrier + spray.speedMps * simd_normalize( direction );
	}
};

// A moving boundary is evaluated at the event fraction. Its climb has
// already been paid. The new impulse can spend only the residual normal
// work of the intercepted flux. No hydrostatic head creates a strike.
inline Jet resolve( WallImpact x, float depthM, float down, float rho, const Response& d ) {
	if ( !finite( x ) ||
		 !( depthM > 0 && rho > 0 && d.sprayMassFraction > 0 && d.sprayWorkFraction > 0 && d.sprayYield > 0 ) )
		return {};
	x.normal = simd_normalize( x.normal );
	const V3 relative = x.incidentMps - x.wallMps;
	const float normal = -simd_dot( relative, x.normal );
	if ( !( normal > 0 ) )
		return {};
	const V3 cross = simd_cross( V3{ 0, 0, 1 }, x.normal );
	if ( simd_length_squared( cross ) <= 1.e-10f )
		return {};
	const auto side = simd_normalize( cross );
	const auto up = simd_cross( x.normal, side );
	const auto wet = std::min( depthM, x.wetM );
	const double intercepted = double( rho ) * wet * x.widthM * normal * SimulationTick;
	const double kg = ( 1. - x.permeability ) * std::min( intercepted, x.incomingKg );
	const double work = std::min( .5 * kg * square( normal ), x.availableJ );
	if ( !( work > 0 && kg > 0 ) )
		return {};
	// The jet has a finite path up the plate. The local half-Poiseuille
	// profile gives dU/dt = -3 nu U/h^2. With ds/dt = U its loss per
	// metre is constant, including one turning thickness at the lip.
	const double span = std::min( x.widthM, wet );
	const double radius = .5 * span;
	double thick = std::min( double( wet ), d.sheetRadiusRatio * radius );
	if ( down > 0 )
		thick = std::min( thick, std::sqrt( double( d.tensionNm ) / ( rho * down ) ) );
	if ( !( thick > 0 && radius * 100. >= d.sprayMinRadiusCm ) )
		return {};
	const double path = double( x.riseM ) / up.z;
	const double speed =
		std::sqrt( 2. * work / kg ) - 3. * d.viscosityPaS * ( path + thick ) / ( rho * thick * thick );
	// Surface-energy criterion for a free sheet. The excess vanishes
	// continuously at the Taylor–Culick speed, even for a fast current
	// that runs nearly parallel to the face.
	const double threshold = 2. * d.tensionNm / ( rho * thick );
	if ( !( speed > 0 && square( speed ) > threshold ) )
		return {};
	const double free = square( speed ) - threshold;
	const double ramp = free / square( speed );
	const double fourth = std::sqrt( std::sqrt( rho * span * square( speed ) / d.tensionNm ) );
	const unsigned count = unsigned( std::min( 16., d.sprayYield * ramp * fourth * fourth * fourth ) );
	if ( !count )
		return {};
	const auto crest = x.surfaceCm + up * float( 100. * path );
	if ( !( norm2( crest ) < 1.e14 ) )
		return {};
	const auto transverse = simd_dot( side, relative ) / simd_length( relative );
	const Sheet sheet{ float( std::sqrt( free ) ), float( 100. * d.spraySizeRatio * radius / fourth ), count };
	return {
		x, sheet, up, side, crest, float( 100. * radius ), transverse, kg, std::min( work, .5 * kg * free ) };
}

struct Queue {
	static constexpr unsigned capacity = 64;
	uint64_t last{};
	unsigned count{}, accepted{};
	std::vector<WallImpact> staged = std::vector<WallImpact>( capacity );
	std::vector<WallReceipt> receipts = std::vector<WallReceipt>( capacity );
	void shift( V3 delta ) {
		for ( unsigned i = 0; i < count; ++i ) {
			staged[i].surfaceCm += delta;
			if ( staged[i].anchor.site >= 0 )
				staged[i].anchor.supportCm += delta;
		}
		for ( unsigned i = 0; i < accepted; ++i )
			receipts[i].surfaceCm += delta;
	}
	// Feed named values only. SIMD fourth lanes contain padding.
	template <class Add, class V, class F> void digest( Add add, V vector, F real ) const {
		if ( !last )
			return;
		const auto wide = [&]( double v ) { add( std::bit_cast<uint64_t>( v ) ); };
		add( last );
		add( count );
		add( accepted );
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& a = staged[i];
			add( a.receiver );
			add( a.reach );
			add( a.event );
			vector( a.surfaceCm );
			vector( a.normal );
			vector( a.wallMps );
			vector( a.incidentMps );
			real( a.widthM );
			real( a.wetM );
			real( a.riseM );
			real( a.permeability );
			real( a.fraction );
			wide( a.incomingKg );
			wide( a.availableJ );
			vector( a.wallRadS );
			real( a.inverseKg );
			if ( a.anchor.site >= 0 ) {
				add( uint64_t( a.anchor.site ) + 1 );
				vector( a.anchor.supportCm );
			}
		}
		for ( unsigned i = 0; i < accepted; ++i ) {
			const auto& a = receipts[i];
			add( a.receiver );
			add( a.reach );
			add( a.event );
			vector( a.surfaceCm );
			vector( a.particleNs );
			vector( a.wallNs );
			vector( a.wallNms );
			real( a.fraction );
			add( a.drops );
			wide( a.kg );
			wide( a.spentJ );
			wide( a.wallWorkJ );
		}
	}
};
} // namespace wall
} // namespace orra::physics::water
