#pragma once
#include "Game/Physics/BenchSkin.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace orra::physics::water::bench {
namespace skin = bench_skin;
using Survey = environment::Bench;
inline constexpr double cm = .01;
inline constexpr double pitch = cm * double( skin::laneCm() );
inline constexpr int lanes = skin::lanes();
// Three-point quadrature in the longitudinal direction. Transverse
// hydrostatic volume and wetted width are exact on each linear cut.
inline constexpr std::array<double, 3> nodes{ .11270166537925831, .5, .8872983346207417 };
inline constexpr std::array<double, 3> weights{ 5. / 18., 4. / 9., 5. / 18. };
struct Waterline {
	double levelM{};
	double fraction{};
};
struct Piece {
	double planM2{}, low{}, high{};
};
struct Integral {
	double volumeM3{}, areaM2{};
};
struct Curve {
	std::vector<Piece> raised;
	double planM2{}, flatM2{}, solidM3{}, top{};
	void add( double area, double l, double h ) {
		if ( !( area > 0. && h >= l && l >= 0. ) )
			return;
		if ( !h )
			return;
		raised.push_back( { area, l, h } );
		flatM2 -= area;
		solidM3 += .5 * area * ( l + h );
		top = std::max( top, h );
	}
	// The outer walk is reached from its wall side. Below the ridge,
	// an isolated hollow on the inner side cannot fill the shelf. The
	// core retains its own ribbon stock all the way to its surveyed cut.
	void addSlice( const Survey::Slice& cut, double lengthCm ) {
		double rim = 0.;
		const double inside = skin::innerCm(), outside = inside + skin::laneCm();
		for ( size_t k = cut.count - 1; k > 0; --k ) {
			const auto a = cut.points[k], b = cut.points[k - 1];
			const double lo = std::max<double>( inside, b.x ), hi = std::min<double>( outside, a.x );
			if ( !( hi > lo ) )
				continue;
			const auto z = [&]( double p ) {
				return std::lerp( double( b.y ), double( a.y ),
								  ( p - double( b.x ) ) / ( double( a.x ) - b.x ) );
			};
			const double first = z( hi ), last = z( lo );
			rim = std::max( rim, first );
			const double area = cm * cm * ( hi - lo ) * lengthCm;
			if ( last <= rim ) {
				add( area, cm * rim, cm * rim );
			} else {
				const double f = std::clamp( ( rim - first ) / ( last - first ), 0., 1. );
				add( area * f, cm * rim, cm * rim );
				add( area * ( 1. - f ), cm * rim, cm * last );
				rim = last;
			}
		}
	}
	Curve( const Survey& s, double startCm, double endCm ) {
		flatM2 = planM2 = cm * ( endCm - startCm ) * pitch;
		for ( size_t k = 0; k < nodes.size(); ++k ) {
			const float at = float( std::lerp( startCm, endCm, nodes[k] ) );
			addSlice( s.atCm( at ), ( endCm - startCm ) * weights[k] );
		}
		if ( !( flatM2 > 0. && flatM2 <= planM2 && top > 0. ) )
			throw std::logic_error( "Invalid surveyed bench cross section" );
	}
	Integral below( double h ) const {
		if ( !( h > 0. ) )
			return {};
		if ( h > top )
			return { h * planM2 - solidM3, planM2 };
		double v = h * flatM2, a = flatM2;
		for ( const auto& p : raised ) {
			if ( h <= p.low )
				continue;
			if ( h >= p.high ) {
				v += p.planM2 * ( h - .5 * ( p.low + p.high ) );
				a += p.planM2;
			} else {
				const double d = h - p.low;
				const double wet = p.planM2 * d / ( p.high - p.low );
				v += .5 * wet * d;
				a += wet;
			}
		}
		return { v, a };
	}

	// Elevation of the centroid of an actual swept storage slice.
	// Integrate z*A(z) alongside A(z) in local coordinates. The
	// differences of two nearly equal whole-cell energies are avoided.
	double between( double low, double high ) const {
		if ( !( high > low ) )
			return low;
		if ( low >= top )
			return .5 * ( low + high );
		double volume = 0., moment = 0.;
		const auto add = [&]( double a, double b, double A, double B ) {
			const double dz = b - a;
			if ( !( dz > 0. ) )
				return;
			const double layer = .5 * dz * ( A + B );
			volume += layer;
			moment += a * layer + ( dz * dz / 6. ) * ( A + 2. * B );
		};
		add( low, high, flatM2, flatM2 );
		for ( const auto& p : raised ) {
			if ( p.low >= high )
				continue;
			const auto a = std::max( low, p.low ), b = std::min( high, p.high );
			if ( b > a ) {
				const double slope = p.planM2 / ( p.high - p.low );
				add( a, b, ( a - p.low ) * slope, ( b - p.low ) * slope );
			}
			add( std::max( low, p.high ), high, p.planM2, p.planM2 );
		}
		return volume > 0. ? std::clamp( moment / volume, low, high ) : low;
	}
	Waterline level( double volumeM3 ) const {
		if ( !( volumeM3 > 0. ) )
			return {};
		const double full = ( volumeM3 + solidM3 ) / planM2;
		if ( full > top )
			return { full, 1. };
		// Convex volume curve with positive wetted width on the outer
		// tread. Start above the root to cross any knot monotonically.
		double h = volumeM3 / flatM2;
		for ( int i = 0; i < 8; ++i ) {
			const auto v = below( h );
			const double next = h + ( volumeM3 - v.volumeM3 ) / v.areaM2;
			if ( std::abs( next - h ) <= 8. * std::numeric_limits<double>::epsilon() * h )
				return { next, std::min( 1., v.areaM2 / planM2 ) };
			h = next;
		}
		const auto q = below( h );
		return { h, std::min( 1., q.areaM2 / planM2 ) };
	}
};

struct Crest {
	std::array<float, 3> z{};
	float floor{};
	static Crest survey( const Survey& arm, double leftCm, double rightCm ) {
		Crest c;
		for ( size_t i = 0; i < nodes.size(); ++i ) {
			const auto t = float( std::lerp( leftCm, rightCm, nodes[i] ) );
			c.z[i] = .01f * arm.atCm( t ).crestCm;
		}
		c.floor = std::min( { c.z[0], c.z[1], c.z[2] } );
		return c;
	}
	// Use the same depth-integrated pressure difference as the carrier.
	// At a wet pair (A, B), rhoA*A*A - rhoB*B*B decomposes into the
	// ordinary head times the dual mass and (rhoA-rhoB)*A*B. Integrate
	// before division so a sloping, partly dry aperture sees its actual
	// shared water, rather than the product of two averaged depths.
	double densityHead( double a, double b, double rhoA, double rhoB,
						double mobileA = std::numeric_limits<double>::infinity(),
						double mobileB = std::numeric_limits<double>::infinity() ) const {
		if ( !( a > floor && b > floor && mobileA > 0. && mobileB > 0. && rhoA > 0. && rhoB > 0. ) )
			return 0.;
		const double jump = rhoA - rhoB;
		// Splitting identical parcels in different proportions need not
		// leave their mass/volume quotients bitwise identical.
		if ( !( std::abs( jump ) > 64. * std::numeric_limits<double>::epsilon() * std::max( rhoA, rhoB ) ) )
			return 0.;
		if ( !floor ) {
			const double x = std::min( mobileA, a ), y = std::min( mobileB, b );
			return jump * x * y / ( rhoA * x + rhoB * y );
		}
		double area = 0., shared = 0.;
		for ( size_t i = 0; i < nodes.size(); ++i ) {
			const double x = std::clamp( a - z[i], 0., mobileA ), y = std::clamp( b - z[i], 0., mobileB );
			area += weights[i] * ( rhoA * x + rhoB * y );
			shared += weights[i] * x * y;
		}
		return area > 0. ? jump * shared / area : 0.;
	}
	// Mean flow depth at the three actual crest stations. The junction
	// has no stone. A dry gate has exactly zero hydraulic aperture.
	float depth( float level ) const {
		if ( !floor )
			return level;
		const auto d = [&]( float a ) { return std::max( 0.f, level - a ); };
		return ( 5.f * ( d( z[0] ) + d( z[2] ) ) + 8.f * d( z[1] ) ) / 18.f;
	}
};

// The historical head fall includes the changing occupied section on
// both sides. The surviving drive at the end of the interval is a
// conservative authorization for the inward impulse.
struct ReturnBudget {
	double availableJ{}, liftJ{}, normalJ{}, limitJ{}, limitNs{};
};
inline ReturnBudget budget( const Crest& sill, double massKg, double speedMps, double gravity,
							double donorCentroidM, double donorEndM, double tailCentroidM, double tailEndM ) {
	const double difference = massKg * gravity * ( donorCentroidM - tailCentroidM );
	const double released = std::max( 0., difference );
	const double residual =
		massKg * gravity *
		std::max( 0., double( sill.depth( float( donorEndM ) ) ) - sill.depth( float( tailEndM ) ) );
	const double normalJ = .5 * massKg * speedMps * speedMps;
	const double bound = std::min( { released, residual, normalJ } );
	return { released, std::max( 0., -difference ), normalJ, bound, std::sqrt( 2. * massKg * bound ) };
}
} // namespace orra::physics::water::bench
