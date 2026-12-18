#pragma once
#include "Game/Physics/Driven.hpp"
#include "Game/Physics/World.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

// Optional offline observation of the same contacts, pose witnesses
// and opaque visibility that production submitted. No state here enters
// the solver, the timeline, the command tape, or a gameplay digest.
namespace orra::physics::trace {
struct ContactPoint {
	double instant;
	uint64_t serial;
	uint32_t source, receiver;
	unsigned part;
	V3 pointCm, normal, relativeMps, impulseNs, feetCm;
	float joules;
};
struct Station {
	uint64_t key;
	uint32_t owner;
	V3 worldCm;
	float radiusCm;
	bool palm;
	unsigned group;
	V2 pixel;
	bool onScreen;
};

struct Recorder {
	std::vector<ContactPoint> contacts;
	std::vector<Station> last;
	uint64_t renderedTime{};
	void take( const impact::Event& event, uint64_t boundary, bool delayed, V3 feetCm ) {
		const auto& h = event.hit;
		const auto& c = h.contact;
		const auto& t = event.response.transfer;
		contacts.push_back( { double( boundary ) - ( delayed ? 1. : 0. ) + c.fraction, h.serial, h.source,
							  h.recipient, unsigned( h.site.part ), c.pointCm, c.normal, c.velocityMps,
							  t.impulseNs, feetCm, t.energyJ } );
	}
	const Station* previous( uint64_t key ) const {
		const auto it = std::lower_bound( last.begin(), last.end(), key,
										  []( const auto& a, uint64_t id ) { return a.key < id; } );
		return it != last.end() && it->key == key ? &*it : nullptr;
	}
};
struct Projected {
	V2 pixel;
	float axialCm;
	float frontCm;
	float radiusPx;
	bool visible;
};
inline constexpr float absent = std::numeric_limits<float>::quiet_NaN();
// Match the finite reversed-Z projection of the submitted camera.
struct ClipRange {
	float nearCm, farCm;
	constexpr ClipRange( float n, float f ) : nearCm( n ), farCm( f ) {}
	float depthCm( float z ) const { return nearCm * farCm / ( nearCm + ( farCm - nearCm ) * z ); }
};
struct Lens {
	M4 clip;
	V3 eye;
	V2 extent;
	float magnification;
	ClipRange range;
	bool onScreen( V2 p ) const { return simd_all( p >= 0.f ) && simd_all( p < extent ); }
	Projected project( V3 local, float radiusCm = 0 ) const {
		const V4 c = simd_mul( clip, simd_make_float4( local, 1.f ) );
		if ( !( c.w >= range.nearCm && c.w <= range.farCm ) )
			return { V2{} + absent, c.w, absent, 0.f, false };
		const V2 pixel = ( .5f + V2{ .5f, -.5f } * c.xy / c.w ) * extent;
		const float cosZ = c.w / std::max( c.w, simd_length( local - eye ) );
		// Axial depth to the sphere along its *centre* ray. The footprint
		// radius is a local linearization used only to select sample rays.
		return { pixel, c.w, c.w - radiusCm * cosZ, radiusCm * magnification / c.w, onScreen( pixel ) };
	}
	V2 relativePxS( V3 local, V3 velocityMps ) const {
		const auto c = simd_mul( clip, simd_make_float4( local, 1.f ) );
		if ( c.w < range.nearCm || c.w > range.farCm )
			return V2{} + absent;
		const auto v = simd_mul( clip, simd_make_float4( velocityMps * 100.f, 0.f ) );
		return ( v.xy - c.xy * ( v.w / c.w ) ) * ( extent * V2{ .5f, -.5f } / c.w );
	}
};
// A conservative off-axis crop followed by an exact ray/sphere
// interval. Each pixel has one classification against the opaque
// depth resolve. Never infer visible radiance from envelope coverage.
struct SphereWindow {
	int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	bool empty() const { return x0 >= x1 || y0 >= y1; }
};
inline SphereWindow projection( const Lens& lens, V3 centre, float radius ) {
	if ( !( radius > 0 && radius <= 1.e5f && simd_length_squared( centre ) < 1.e14f ) )
		return {};
	const auto point = simd_mul( lens.clip, simd_make_float4( centre, 1.f ) );
	const auto t = simd_transpose( lens.clip );
	const float dz = radius * simd_length( t.columns[3].xyz );
	if ( point.w + dz < lens.range.nearCm || point.w - dz > lens.range.farCm )
		return {};
	SphereWindow out{ 0, 0, int( lens.extent.x ), int( lens.extent.y ) };
	if ( point.w <= dz + lens.range.nearCm )
		return out;
	for ( int k : { 0, 1 } ) {
		const float ratio = point[k] / point.w;
		const float half = .5f * lens.extent[k];
		const float pixel = half * ( 1.f + ( k ? -ratio : ratio ) );
		// dot(dx-ratio*dw,offset)/(w+dw) bounds the rational displacement.
		const auto slope = t.columns[k].xyz - ratio * t.columns[3].xyz;
		const float bound = 1.f + half * radius * simd_length( slope ) / ( point.w - dz );
		const int lo = int( std::floor( std::clamp( pixel - bound, 0.f, lens.extent[k] ) ) );
		const int hi = int( std::ceil( std::clamp( pixel + bound, 0.f, lens.extent[k] ) ) );
		if ( k == 0 ) {
			out.x0 = lo;
			out.x1 = hi;
		} else {
			out.y0 = lo;
			out.y1 = hi;
		}
	}
	return out;
}
struct DepthSplit {
	ClipRange range;
	explicit DepthSplit( ClipRange clip ) : range( clip ) {}
	unsigned blocked = 0, cut = 0, clear = 0;
	double fullChord = 0, visibleChord = 0;
	float minimumGapCm = std::numeric_limits<float>::infinity();
	unsigned total() const { return blocked + cut + clear; }
	// ray is world displacement per cm of camera-axis depth.
	void add( V3 centreFromEye, float radius, V3 ray, float opaqueCm ) {
		if ( !( opaqueCm > 0 && radius > 0 ) )
			return;
		const simd_double3 m = simd_make_double3( centreFromEye.x, centreFromEye.y, centreFromEye.z );
		const simd_double3 d = simd_make_double3( ray.x, ray.y, ray.z );
		const double dd = simd_length_squared( d );
		if ( !( dd > 0 ) )
			return;
		const double along = simd_dot( m, d ) / dd;
		const double remain = double( radius ) * radius - simd_length_squared( m - along * d );
		if ( !( remain > 0. ) )
			return;
		const double half = std::sqrt( remain / dd );
		const double a = std::max( double( range.nearCm ), along - half );
		const double b = std::min( double( range.farCm ), along + half );
		if ( !( a < b ) )
			return;
		if ( opaqueCm <= a )
			++blocked;
		else if ( opaqueCm < b )
			++cut;
		else
			++clear;
		minimumGapCm = std::min( minimumGapCm, float( a - opaqueCm ) );
		const double length = std::sqrt( dd );
		fullChord += length * ( b - a );
		visibleChord += length * ( std::clamp( double( opaqueCm ), a, b ) - a );
	}
};
// One centre and six offset rays test the actual submitted ellipsoid
// or oriented box against opaque Z. A positive result is only potential
// visibility. It cannot measure shading, transparency, or temporal loss.
inline float nearSurface( const ParticleInstance& q, V3 eye, V3 ray, ClipRange range ) {
	const auto ext = q.extent.xyz;
	if ( simd_any( ext <= 0.f ) )
		return absent;
	const auto inv = simd_conjugate( simd_quaternion( q.rotation ) );
	const V3 o = simd_act( inv, eye - q.centre.xyz ) / ext;
	const V3 d = simd_act( inv, ray ) / ext;
	if ( q.former.w > 0 ) {
		float lo = range.nearCm, hi = range.farCm;
		for ( unsigned j = 0; j < 3; ++j ) {
			if ( std::abs( d[j] ) < 1.e-12f ) {
				if ( std::abs( o[j] ) > 1.f )
					return absent;
			} else {
				const float a = ( -1.f - o[j] ) / d[j], b = ( 1.f - o[j] ) / d[j];
				lo = std::max( lo, std::min( a, b ) );
				hi = std::min( hi, std::max( a, b ) );
			}
		}
		return hi >= lo ? lo : absent;
	}
	const float dd = simd_length_squared( d );
	const float t = -simd_dot( o, d ) / dd;
	const float delta = 1.f - simd_length_squared( o + d * t );
	if ( delta < 0.f )
		return absent;
	const float span = std::sqrt( delta / dd );
	const float front = std::max( range.nearCm, t - span );
	return t + span >= front && front <= range.farCm ? front : absent;
}
} // namespace orra::physics::trace
