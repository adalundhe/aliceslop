#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
namespace orra::physics::cloth {
// The different radii define a convex hull of two balls. The closest
// point on the axis alone would miss a changing radius at the flank.
struct PressureShell {
	struct Hit {
		V3 direction{};
		float amountCm = 0;
		unsigned source = ~0u;
	};
	struct Segment {
		V3 base, along, low, high;
		float length, radius, slope, tangent;
		void fit( V3 a, V3 b, float ra, float rb ) {
			if ( !( ra > 0 && rb > 0 &&
					std::isfinite( ra + rb + simd_length_squared( a ) + simd_length_squared( b ) ) ) )
				throw std::invalid_argument( "Invalid pressure segment" );
			base = a;
			const auto axis = b - a;
			length = simd_length( axis );
			if ( length <= std::abs( rb - ra ) + .00001f ) {
				if ( rb > ra )
					base = b;
				radius = std::max( ra, rb );
				along = V3{};
				length = slope = tangent = 0.f;
			} else {
				along = axis / length;
				radius = ra;
				slope = ( rb - ra ) / length;
				tangent = slope / std::sqrt( std::max( .000001f, 1.f - slope * slope ) );
			}
			low = simd_min( a - ra, b - rb );
			high = simd_max( a + ra, b + rb );
		}
		void touch( V3 p, V3 fallback, float clearance, unsigned key, Hit& out ) const {
			if ( simd_any( p < low - clearance ) || simd_any( p > high + clearance ) )
				return;
			const V3 d = p - base;
			const float z = simd_dot( d, along );
			const float radial = simd_length( d - z * along );
			const float h = std::clamp( z + tangent * radial, 0.f, length );
			const V3 r = d - h * along;
			const float reach = radius + h * slope + clearance;
			float n2 = simd_length_squared( r );
			if ( n2 >= reach * reach )
				return;
			float n = std::sqrt( n2 );
			if ( reach - n > out.amountCm )
				out = { n > .00001f ? r / n : fallback, reach - n, key };
		}
		// Exit the convex hull of two balls along a unit direction.
		// The conical flank meets each cap at its tangent circle.
		// Used only after the signed-distance test found a contact.
		float exitCm( V3 p, V3 axis, float clearance ) const {
			const V3 d = p - base;
			const float r = radius + clearance;
			auto cap = [&]( V3 q, float rr ) {
				const float s = simd_dot( q, axis );
				const float det = rr * rr - simd_length_squared( q - s * axis );
				return det >= 0.f ? std::max( 0.f, std::sqrt( det ) - s ) : 0.f;
			};
			float far = cap( d, r );
			if ( length == 0 )
				return far;
			far = std::max( far, cap( d - length * along, r + length * slope ) );
			const float z = simd_dot( d, along ), b = simd_dot( axis, along ), m = 1.f - slope * slope;
			const float aa = m - b * b;
			const float bb = m * simd_dot( d, axis ) - b * ( z + slope * r );
			const float cc = m * simd_length_squared( d ) - z * z - r * ( r + 2.f * z * slope );
			auto take = [&]( float t ) {
				const float u = z + b * t + slope * r;
				if ( t > far && u >= 0.f && u <= length * m )
					far = t;
			};
			const float det = bb * bb - aa * cc;
			if ( det >= 0.f ) {
				// Product form also remains stable on a nearly parallel ray.
				const float k = -bb - std::copysign( std::sqrt( det ), bb );
				if ( std::abs( aa ) > 1.e-8f )
					take( k / aa );
				if ( std::abs( k ) > 1.e-8f )
					take( cc / k );
			}
			return far;
		}
		// A continuous panel hangs between the approaching arm and its
		// backing. The far side of a finger cannot pull a fold through
		// the axis if the nearest surface switches during a step.
		Hit backing( Hit h, V3 p, V3 in, float gap ) const {
			const float toward = simd_dot( h.direction, in );
			if ( toward >= .6f || h.amountCm <= 0.f )
				return h;
			const float x = std::clamp( ( .6f - toward ) / .6f, 0.f, 1.f );
			const float blend = x * x * ( 3.f - 2.f * x );
			const V3 axis = simd_normalize( h.direction + blend * ( in - h.direction ) );
			const float travel = exitCm( p, axis, gap );
			if ( !( travel > 0.f ) )
				return h;
			const float f = std::clamp( h.amountCm / std::max( .0001f, gap ), 0.f, 1.f );
			return { axis, h.amountCm + ( travel - h.amountCm ) * f * f * ( 3.f - 2.f * f ), h.source };
		}
	};
	struct Disk {
		V3 centre, axis;
		float radius, halfHeight;
		void touch( V3 point, V3 fallback, float clearance, unsigned key, Hit& out ) const {
			if ( !radius )
				return;
			const V3 d = point - centre;
			const float z = simd_dot( d, axis );
			const float height = std::abs( z ) - halfHeight;
			if ( height >= clearance )
				return;
			const V3 side = d - z * axis;
			const float d2 = simd_length_squared( side );
			if ( d2 >= ( radius + clearance ) * ( radius + clearance ) )
				return;
			const float r = std::sqrt( d2 );
			const V3 x = r > .00001f ? side / r : fallback;
			const V3 y = z < 0.f ? -axis : axis;
			const float width = r - radius;
			V3 normal = width > height ? x : y;
			float gap = std::max( width, height );
			if ( width > 0.f && height > 0.f ) {
				gap = std::sqrt( width * width + height * height );
				normal = ( x * width + y * height ) / gap;
			}
			if ( clearance - gap > out.amountCm )
				out = { normal, clearance - gap, key };
		}
	};
};
template <unsigned Capacity> struct MovingBoundary {
	using Hit = PressureShell::Hit;
	using Mask = uint32_t;
	static_assert( Capacity < 31 );
	static constexpr Mask rim = Mask( 1 ) << Capacity;
	V3 lo{}, hi{};
	unsigned size = 0;
	std::array<PressureShell::Segment, Capacity> parts{};
	PressureShell::Disk disk{};
	void fit( const auto& in ) {
		const auto span = in.parts();
		if ( span.empty() || span.size() > Capacity || simd_any( in.lo > in.hi ) )
			throw std::invalid_argument( "Missing pressure boundary" );
		lo = in.lo;
		hi = in.hi;
		size = 0;
		for ( const auto& q : span )
			parts[size++].fit( q.a, q.b, q.ra, q.rb );
		const auto& d = in.mount;
		if ( d.radius && !( d.radius > 0 && d.halfHeight > 0 &&
							std::abs( simd_length_squared( d.normal ) - 1.f ) < .001f ) )
			throw std::invalid_argument( "Invalid rigid pressure rim" );
		disk = { d.centre, d.normal, d.radius, d.halfHeight };
	}
	Mask near( V3 p, float distanceCm ) const {
		if ( simd_any( p < lo - distanceCm ) || simd_any( p > hi + distanceCm ) )
			return 0;
		Mask selected = 0;
		for ( unsigned j = 0; j < size; ++j ) {
			const auto& q = parts[j];
			if ( !simd_any( p < q.low - distanceCm ) && !simd_any( p > q.high + distanceCm ) )
				selected |= ( Mask( 1 ) << j );
		}
		if ( disk.radius ) {
			Hit hit{};
			disk.touch( p, V3{ 0, 0, 1 }, distanceCm, Capacity, hit );
			if ( hit.amountCm > 0 )
				selected |= rim;
		}
		return selected;
	}
	// Capsule intersections have a kink where the dominant primitive
	// changes. Blend the normals from overlapping contact patches,
	// leaving the measured maximum depth and ownership intact. Opposing
	// pressures diminish continuously instead of choosing an arbitrary
	// escape direction when a fold is wedged between two surfaces.
	struct Pressure {
		V3 traction{};
		float weight = 0;
		Hit peak{};
		unsigned owner = 0;
		void include( const Hit& h, unsigned group ) {
			if ( h.amountCm <= 0.f )
				return;
			const float w = h.amountCm * h.amountCm;
			weight += w;
			traction += w * h.direction;
			if ( h.amountCm > peak.amountCm ) {
				peak = h;
				owner = group;
			}
		}
		Hit result() const {
			if ( !( weight > 0.f ) )
				return {};
			const float normal = simd_length( traction );
			return { traction / std::max( normal, .45f * weight ), peak.amountCm, peak.source };
		}
	};
	void gather( V3 p, V3 fallback, Mask selected, float clearance, Pressure& field, unsigned owner,
				 V3 inward = {} ) const {
		if ( selected & rim ) {
			Hit h{};
			disk.touch( p, fallback, clearance, Capacity, h );
			field.include( h, owner );
		}
		selected &= ~rim;
		while ( selected ) {
			const unsigned j = unsigned( __builtin_ctz( selected ) );
			Hit h{};
			parts[j].touch( p, fallback, clearance, j, h );
			if ( h.amountCm > 0.f && simd_length_squared( inward ) > .5f )
				h = parts[j].backing( h, p, inward, clearance );
			field.include( h, owner );
			selected &= selected - 1;
		}
	}
	Hit hit( V3 p, V3 fallback, Mask selected, float clearance ) const {
		Pressure field{};
		gather( p, fallback, selected, clearance, field, 0 );
		return field.result();
	}
};
} // namespace orra::physics::cloth
