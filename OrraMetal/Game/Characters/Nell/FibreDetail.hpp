#pragma once
#include "Game/Characters/Nell/Groom.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace orra {
// Fit geometry once, after the still-air solve. Control cuts remain exact.
// Quarter stations use the actual pair of ND01 transforms in every pass.
struct FibreDetail {
	struct Point {
		V3 p;
		float radius;
		uint32_t link;
	};
	struct Fit {
		unsigned first, count;
	};
	struct Bend {
		V3 start, tangent, quadratic, cubic;
		V3 point( float u ) const { return start + u * ( tangent + u * ( quadratic + u * cubic ) ); }
		V3 axis( float u ) const { return tangent + u * ( 2.f * quadratic + 3.f * u * cubic ); }
	};
	static float variation( uint32_t key ) {
		key ^= key >> 16;
		key *= 0x7feb352du;
		key ^= key >> 15;
		key *= 0x846ca68bu;
		key ^= key >> 16;
		return float( key >> 8 ) * ( 1.f / 16777216.f );
	}
	static V3 direction( V3 a ) {
		const float n = simd_length_squared( a );
		if ( !( n > 1.e-15f ) || !std::isfinite( n ) )
			throw std::runtime_error( "Collapsed fine hair" );
		return a / std::sqrt( n );
	}
	static V3 heading( V3 before, V3 after ) {
		const auto sum = direction( before ) + direction( after );
		return simd_length_squared( sum ) > 1.e-9f ? direction( sum ) : direction( after );
	}
	static Bend fit( V3 a, V3 b, V3 c, V3 d ) {
		// Chord-limited endpoint derivatives prevent a long arc
		// overshooting a short neighbour. The G1 direction is shared.
		auto delta = c - b;
		const float length = simd_length( delta );
		const V3 first = heading( b - a, delta ) * std::min( length, simd_distance( a, b ) );
		const V3 last = heading( delta, d - c ) * std::min( length, simd_distance( c, d ) );
		return { b, first, 3.f * delta - 2.f * first - last, first + last - 2.f * delta };
	}
	static Fit append( Groom& out, std::span<const Point> points, V4 dye, float errorCm ) {
		if ( points.size() < 3 || !( errorCm > 0.f ) )
			throw std::invalid_argument( "Incomplete fine hair" );
		const unsigned first = unsigned( out.knots.size() ), end = unsigned( points.size() ) - 1;
		auto emit = [&]( V3 p, V3 axis, float radius, float along, uint32_t link ) {
			if ( !std::isfinite( simd_length_squared( p ) ) || radius < 0.f || !std::isfinite( radius ) )
				throw std::invalid_argument( "Broken fine hair gauge" );
			out.knots.push_back(
				{ simd_make_float4( p, radius ), simd_make_float4( direction( axis ), along / end ), dye } );
			out.links.push_back( link );
		};
		for ( unsigned j = 0; j < end; ++j ) {
			const Point& base = points[j];
			const Point& next = points[j + 1];
			const V3 b = base.p, c = next.p;
			const V3 a = j ? points[j - 1].p : b - ( c - b );
			const V3 d = j + 1 < end ? points[j + 2].p : c + ( c - b );
			const auto curve = fit( a, b, c, d );
			emit( b, curve.tangent, base.radius, float( j ), base.link );
			const V3 delta = c - b;
			const V3 firstCurve = curve.quadratic, lastCurve = firstCurve + 3.f * curve.cubic;
			// Linear interpolation error <= max |P''| h^2 / 8.
			// Restrict to representable quarters of the original binding.
			const float error = .25f * std::max( simd_length( firstCurve ), simd_length( lastCurve ) );
			const unsigned steps = error > 4.f * errorCm ? 4u : error > errorCm ? 2u : 1u;
			for ( unsigned k = 1; k < steps; ++k ) {
				float t = float( k ) / steps;
				const auto id = interiorGuide( base.link, next.link, 4 * k / steps );
				emit( curve.point( t ), curve.axis( t ), std::lerp( base.radius, next.radius, t ), j + t, id );
			}
			if ( j + 1 == end )
				emit( c, delta, next.radius, float( end ), next.link );
		}
		return { first, unsigned( out.knots.size() ) - first };
	}
};

struct FlyawayFit {
	enum class Region : uint8_t { Edge, Length, Crown };
	struct Shape {
		V3 axis;
		float riseCm, spreadCm, curlCm, radiusCm;
	};
	struct Record {
		std::vector<FibreDetail::Point> points;
		V4 dye;
		uint8_t bank;
		Region region;
	};
	std::vector<Record> additions;

	// The native guide carries the new shaft too. No camera-facing offset,
	// separate motion, animation noise, or extra render population.
	template <class Profile>
	void follow( Region region, unsigned id, std::span<const FibreDetail::Point> path, V4 dye, unsigned bank ) {
		if ( bank == 7 || path.size() < 3 || path.front().link )
			return;
		const unsigned key = ( id + 1u ) * 0x9e3779b9u + unsigned( region ) * 0x7ae33083u + Profile::seed;
		const auto random = [&]( unsigned channel ) { return FibreDetail::variation( key + channel ); };
		const V3 origin = path.front().p;
		if ( random( 0 ) >= Profile::fraction( region, origin ) )
			return;
		const auto style = Profile::shape( region, origin, random( 1 ), random( 2 ), random( 3 ), random( 4 ) );
		const float phase = 6.28318531f * random( 5 );
		const float frequency = .83f + 1.16f * random( 6 );
		const float bend = ( 2.f * random( 7 ) - 1.f ) * style.spreadCm;
		const float tone = .68f + 1.36f * random( 8 );
		const float wave = .38f + .62f * random( 9 );
		const unsigned last = unsigned( path.size() - 1 );
		const unsigned stop =
			std::max( 2u, unsigned( float( last ) * Profile::length( region, random( 10 ) ) ) );
		if ( stop > last )
			throw std::invalid_argument( "Missing split shaft attachment" );
		const auto lift = FibreDetail::direction( style.axis );
		const auto across = FibreDetail::direction( simd_cross( lift, Profile::up ) );
		const float side = ( random( 11 ) > .5f ? 1.f : -1.f );
		const V3 fall = simd_cross( lift, across );
		Record q{ {}, simd_make_float4( dye.xyz * tone, 1.f ), uint8_t( bank ), region };
		q.points.reserve( stop + 1 );
		float length = 0.f;
		const unsigned lane = templeGuide( bank, origin, false );
		for ( unsigned i = 0; i <= stop; ++i ) {
			const auto& sample = path[i];
			const float u = float( i ) / stop;
			const float roll = u * ( 2.f - u );
			const float turn = 6.28318531f * frequency * u;
			const float kick = std::sin( phase + turn );
			const float peak = 4.f * u * ( 1.f - u );
			// Shoulder to open air, then turn back toward the parent.
			// Short emerging hairs take their own sideways/downward curl.
			const float arch = style.riseCm * ( .16f * roll + .84f * peak * ( .79f + .21f * kick ) );
			const float fan = bend * roll + side * style.curlCm * peak * std::cos( phase + turn );
			const float dip = style.curlCm * wave * ( .32f * peak * kick + u * u );
			auto p = sample.p + arch * lift + fan * across + dip * fall;
			if ( region == Region::Edge ) {
				// A finer hair sharing the same follicle has less reach
				// along the comb and usually turns down at its free end.
				// Keep a long tangent, avoiding repeated waves on a 1 cm hair.
				const float spin = .18f * std::sin( phase + 2.4f * u );
				const float leave = style.riseCm * ( 1.22f * peak + .41f * roll );
				const float curl = side * ( style.spreadCm * u + peak * spin );
				const float drop = ( .48f + .84f * wave ) * style.curlCm * u * u;
				p = origin + .24f * ( sample.p - origin ) + leave * lift + curl * across + drop * fall;
			}
			const float fine = style.radiusCm * ( 1.f - .94f * u * u * u );
			if ( bank == 9 && templeGuide( bank, p, false ) != lane )
				return;
			if ( bank >= 1 && bank <= 6 && p.y * origin.y <= 0.f )
				return;
			if ( i ) {
				const auto delta = p - q.points.back().p;
				const float d = simd_length( delta );
				if ( d < .0005f ||
					 ( i > 1 && simd_dot( delta / d, FibreDetail::direction( q.points[i - 1].p -
																			 q.points[i - 2].p ) ) < -.17f ) )
					return;
				length += d;
			}
			q.points.push_back( { p, fine, sample.link } );
		}
		if ( ( bank == 9 && length > 26.f ) || ( bank > 0 && bank < 7 && length > 31.f ) )
			return;
		additions.push_back( std::move( q ) );
	}
	void attach( Groom& g, float errorCm ) const {
		for ( const auto& q : additions ) {
			const auto fit = FibreDetail::append( g, q.points, q.dye, errorCm );
			const unsigned bank =
				q.bank ? q.bank : TempleRange::identify( g.knots.data() + fit.first, fit.count );
			// New detail can overlap an existing pressure bank but cannot
			// invent an arch with an unattached second pin.
			g.paths.push_back( { uint8_t( !q.bank && bank != 8 ? 0 : bank ), 0, 0 } );
			g.extraKnots += fit.count - unsigned( q.points.size() );
			++g.companions;
		}
	}
};
} // namespace orra
