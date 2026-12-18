#pragma once
#include "Game/Wildlife/RatModel.hpp"
#include "Game/Runtime/Visibility.hpp"

namespace orra::rats {

struct Pose {
	M4 model{};
	std::array<M4, Model::joints> link{};
	V3 centre{};
	V4 colour{};
	static M4 frame( V3 t, V3 x, V3 y, float s ) {
		return simd_matrix( simd_make_float4( x * s, 0 ), simd_make_float4( y * s, 0 ),
							simd_make_float4( simd_cross( x, y ) * s, 0 ), simd_make_float4( t, 1 ) );
	}
	static M4 pitch( V3 t, float yaw, float lean, float size ) {
		const float x = cosf( yaw ), y = sinf( yaw ), r = cosf( lean );
		return frame( t, V3{ x * r, y * r, sinf( lean ) }, V3{ -y, x, 0 }, size );
	}
	static V3 point( M4 m, V3 v ) { return simd_mul( m, simd_make_float4( v, 1 ) ).xyz; }
	static M4 segment( V3 from, V3 to, V3 side, float s ) {
		const V3 axis = simd_normalize( to - from );
		return frame( from, axis, simd_normalize( side - simd_dot( side, axis ) * axis ), s );
	}
	// An elbow folds caudally and a knee cranially. Swing flexion can
	// carry the bend outwards. Solve on the joint circle to keep both
	// link lengths fixed when a very low elbow would touch the floor.
	static V3 joint( V3 from, V3 to, V3 bend, V3 outward, float a, float b, float minimum ) {
		const float d = simd_distance( from, to );
		if ( !( d > std::abs( a - b ) && d < a + b ) )
			throw std::logic_error( "Rat step outside anatomical reach" );
		const V3 chord = ( to - from ) / d;
		const float x = ( d * d + a * a - b * b ) / ( 2 * d );
		const float r = sqrtf( std::max( 0.f, a * a - x * x ) );
		const V3 c = from + chord * x;
		const V3 v = simd_normalize( bend - simd_dot( bend, chord ) * chord );
		if ( c.z + r * v.z >= minimum )
			return c + r * v;
		const V3 up = simd_normalize( V3{ 0, 0, 1 } - chord.z * chord );
		const V3 across = simd_cross( chord, up );
		const float h = std::clamp( ( minimum - c.z ) / ( r * up.z ), -1.f, 1.f );
		const float side = simd_dot( across, outward ) < 0 ? -1.f : 1.f;
		return c + r * ( h * up + side * sqrtf( 1 - h * h ) * across );
	}
	static Pose at( const Animal& animal, V3 origin ) {
		Pose p;
		const auto& b = animal.state;
		const auto& v = animal.variant;
		const float s = v.size;
		const auto root = b.root();
		const float arc = b.arc();
		const V3 offset = b.track.food - origin;
		p.model = pitch( offset, 0, 0, 1 );
		p.centre = offset + root.point + V3{ 0, 0, 6 };
		const float dark = 1.f - .27f * animal.mutation.damp;
		p.colour = { v.umber * dark, ( .88f + .12f * v.umber ) * dark, ( .93f + .07f * v.umber ) * dark, 0 };
		const float seconds = b.clock * SimulationTick;
		const float nose = 2 * pi * 7.5f * seconds + v.nose;
		const float scan = sinf( 2 * pi * .71f * seconds + v.nose );
		const float listen = weather::ramp( -.22f, .85f, scan );
		const float idle = 1 - b.drive;
		const float sniff = idle * ( .39f + .61f * listen );
		const float rock = sinf( pi * b.phase ) * b.drive;
		const float bob = .123f * sinf( 2 * pi * b.phase ) * b.drive - b.lowCm;
		const float hipZ = s * ( 5.16f + bob );
		const float chestZ = s * ( 4.91f - .77f * b.lowCm - .072f * rock );
		const V3 hip = root.at( -4.35f * s, .15f * rock, hipZ );
		const V3 ribs = root.at( 4.f * s, -.119f * rock, chestZ );
		p.link[0] = pitch( hip, root.yaw + .064f * rock, -.016f + .023f * rock, s );
		p.link[1] = pitch( ribs, root.yaw - .071f * rock, .026f * sinf( nose - .93f ) * sniff, s );
		const float lead = std::remainder( b.track.sample( arc + 7.5f ).yaw - root.yaw, 2 * pi );
		const float look = root.yaw + .21f * idle * scan + .63f * lead * b.drive;
		// Orient the muzzle toward the feeding surface only while settled
		// at the food. Carry the search out of the dip before accelerating.
		const float investigate = idle * weather::ramp( .6f, .95f, listen ) *
								  ( 1.f - weather::ramp( 0, 12, simd_length( root.point.xy ) ) );
		const float dip = -.16f - .238f * sniff + .024f * sinf( nose - 1.47f ) * sniff - .377f * investigate;
		const V3 neck = point( p.link[1], V3{ 2.02f, 0, .066f } );
		p.link[2] = pitch( neck, look, dip, s );
		p.link[3] = pitch( point( p.link[2], V3{ 3.42f, 0, 0 } ), look + .061f * sniff * cosf( nose ),
						   dip + .043f * sniff * sinf( nose ), s );
		for ( int i = 0; i < 4; ++i ) {
			const bool front = i < 2;
			const V3 lateral = root.left() * ( i & 1 ? 1.f : -1.f );
			const V3 from = front ? ribs + s * ( lateral * 1.7f - V3{ 0, 0, .86f } ) : hip + s * lateral * 2.1f;
			const auto paw = b.paw( i, s );
			const V3 sole = paw.floor.point + V3{ 0, 0, paw.rise };
			const V3 ankle = sole + V3{ 0, 0, s * ( front ? .87f : 1.19f ) };
			const float a = s * ( front ? Model::foreArm : Model::thigh );
			const float c = s * ( front ? Model::foreShank : Model::calf );
			const V3 hint = root.forward() * ( front ? -1.f : 1.f ) + .36f * lateral;
			const V3 knuckle = joint( from, ankle, hint, lateral, a, c, 1.43f * s );
			p.link[4 + i * 3] = segment( from, knuckle, root.left(), s );
			p.link[5 + i * 3] = segment( knuckle, ankle, root.left(), s );
			p.link[6 + i * 3] = pitch( sole, paw.floor.yaw, 0, s );
		}
		// Trail the tangent of the actual route. Preserve the length of
		// each tapered section as its height eases down from the rump.
		constexpr float z[] = { 3.41f, 1.87f, .89f, .64f, .54f, .47f, .36f, .269f };
		V3 tail = point( p.link[0], V3{ -3.75f, 0, -.48f } );
		for ( int i = 0; i < 8; ++i ) {
			const float behind = s * ( 8.1f + ( i + .5f ) * Model::caudal );
			const float yaw = b.track.sample( arc - behind ).yaw + pi +
							  .069f * sinf( 2 * pi * .49f * seconds - i * .48f + v.nose );
			const float dz = ( s * z[i] - tail.z ) / ( s * Model::caudal );
			p.link[16 + i] = pitch( tail, yaw, asinf( std::clamp( dz, -1.f, 1.f ) ), s );
			tail = point( p.link[16 + i], V3{ Model::caudal, 0, 0 } );
		}
		return p;
	}
};

struct History {
	Entity owner{};
	Pose now{}, prior{};
	bool seen = false, valid = false;
	void prepare( const Registry& world, const Runway& runway, V3 origin, bool cut ) {
		valid = seen && !cut && owner && owner == runway.owner;
		owner = runway.owner;
		seen = false;
		if ( !owner )
			return;
		if ( valid )
			prior = now;
		now = Pose::at( runway.state( world ), origin );
		if ( !valid )
			prior = now;
	}
	template <class Draw>
	void submit( const Visibility& volume, bool full, bool colour, const Model& mesh, Draw draw ) {
		if ( !owner || ( !full && !volume.intersects( now.centre - 36.f, now.centre + 36.f ) ) )
			return;
		for ( unsigned i = 0; i < Model::packets; ++i ) {
			const auto first = mesh.offsets[i], end = mesh.offsets[i + 1];
			if ( first >= end || end % 3 != 0 )
				throw std::logic_error( "Invalid rat packet" );
			Object object{ now.model, prior.model, V4{ 2, 0, float( valid ), 0 }, {} };
			object.joints.info = { 4, -1, 0, 0 };
			object.joints.response = now.colour;
			for ( unsigned j = 0; j < 4; ++j ) {
				object.joints.now[j] = now.link[i * 4 + j];
				object.joints.prev[j] = prior.link[i * 4 + j];
			}
			draw( object, first, end - first );
		}
		if ( colour )
			seen = true;
	}
};
} // namespace orra::rats
