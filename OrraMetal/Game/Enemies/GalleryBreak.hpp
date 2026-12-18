#pragma once
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Enemies/GalleryRig.hpp"
#include "Game/Combat/Impact.hpp"

namespace orra::fall {
// Two silver arcs are the existing drawn bracelet. The local origin
// is the centre of each half. Keep both transforms in GalleryHistory
// so a second shadow pass never integrates them again.
class Bracelet {
	struct Half {
		V3 centre{}, speed{}, spin{};
		simd_quatf rot{};
	};
	Half arcs[2];
	V3 old{}, incoming{};
	float age = 0;
	bool known = false, loose = false;
	static constexpr V3 ring{ 0, -39, 243.19f };
	static V3 rest( int i ) { return ring + V3{ 0, i ? 3.84f : -3.84f, 0 }; }
	void publish( GalleryLocks& pose ) const {
		const float size = 1.f - ease( ( age - 1.08f ) / .24f );
		for ( int i = 0; i < 2; ++i ) {
			const auto& a = arcs[i];
			pose.silver[i] = { a.rot.vector, simd_make_float4( a.centre - simd_act( a.rot, rest( i ) ), 0 ),
							   simd_make_float4( rest( i ), size ) };
		}
	}

public:
	void sample( const FingerLink& forearm, float dt ) {
		const auto centre = moveLink( ring, forearm, false );
		incoming = known ? ( centre - old ) / dt : V3{};
		old = centre;
		known = true;
	}
	void split( const FingerLink& forearm, V3 force, GalleryLocks& pose ) {
		if ( loose || !known )
			throw std::logic_error( "Invalid Balcony clasp release" );
		loose = true;
		age = 0;
		const auto kick = force * ( 12.f / std::max( 1.f, simd_length( force ) / 15.f ) );
		const auto v = incoming / std::max( 1.f, simd_length( incoming ) / 612.f );
		for ( int i = 0; i < 2; ++i ) {
			auto& a = arcs[i];
			a.centre = moveLink( rest( i ), forearm, false );
			a.rot = simd_quaternion( forearm.rotation );
			const auto side = moveLink( V3{ 0, i ? 1.f : -1.f, 0 }, forearm, true );
			a.speed = v + kick + side * ( i ? 159.f : 142.f );
			a.spin = simd_cross( side, kick + .31f * v ) * .061f + side * ( i ? 6.7f : -8.1f );
		}
		publish( pose );
	}
	void advance( GalleryLocks& pose, float dt, V3 wind, float water ) {
		if ( !loose )
			return;
		age += dt;
		if ( age >= 1.32f ) {
			loose = false;
			pose.silver[0] = pose.silver[1] = {};
			return;
		}
		for ( int i = 0; i < 2; ++i ) {
			auto& a = arcs[i];
			const float sign = i ? 1.f : -1.f;
			const float angle = simd_length( a.spin );
			if ( angle > .0001f )
				a.rot = simd_normalize( simd_mul( simd_quaternion( angle * dt, a.spin / angle ), a.rot ) );
			a.speed += dt * ( V3{ 0, 0, -physics::gravityCmS2 } + .23f * ( 100.f * wind - a.speed ) );
			a.centre += a.speed * dt;
			// Lower support of a half ellipse after rotation. A roll onto the
			// rim can lift the centre again without injecting a second bounce.
			const auto up = simd_act( simd_conjugate( a.rot ), V3{ 0, 0, 1 } );
			const float end = 7.52f * std::abs( up.x );
			const float radial = std::hypot( 7.52f * up.x, 6.25f * up.y );
			const float depth =
				( up.y * sign < 0.f ? radial : end ) + sign * 3.84f * up.y + 1.96f * std::abs( up.z );
			if ( a.centre.z < depth ) {
				a.centre.z = depth;
				if ( a.speed.z < 0 )
					a.speed.z = a.speed.z < -58.f ? -.33f * a.speed.z : 0.f;
				a.speed.xy *= 1.f / ( 1.f + ( 10.6f - 4.4f * water ) * dt );
				a.spin *= 1.f / ( 1.f + 8.9f * dt );
			}
		}
		publish( pose );
	}
	uint64_t digest() const {
		uint64_t key = unsigned( known ) + 2u * loose;
		auto add = [&]( float x ) { key = ( key ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull; };
		auto vec = [&]( V3 p ) {
			add( p.x );
			add( p.y );
			add( p.z );
		};
		if ( known ) {
			vec( old );
			vec( incoming );
		}
		if ( loose ) {
			add( age );
			for ( const auto& a : arcs ) {
				vec( a.centre );
				vec( a.speed );
				vec( a.spin );
				vec( a.rot.vector.xyz );
				add( a.rot.vector.w );
			}
		}
		return key;
	}
};
} // namespace orra::fall
