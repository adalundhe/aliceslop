#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>

namespace orra {
// Nell's signed clearance field in actor centimetres. The frame maps
// the evaluated accessory into the same space as its garment guides.
// No mutable pose or clock. The sleeve and the cloth may request
// different clearances against this one surface.
struct FittingContact {
	enum class Patch : uint8_t { None, Seat, Stem, Boss, First, Ring, Last, Lower, Upper, Rim };
	struct Sample {
		Patch patch = Patch::None;
		V3 normal{};
		float depth = 0;
		bool active() const { return patch != Patch::None; }
	};
	M4 frame;
	static Sample local( V3 p, float clearanceCm ) {
		clearanceCm = std::max( 0.f, clearanceCm );
		p.y -= 23.773f;
		Sample hit;
		if ( p.x < -1.5f - clearanceCm || p.x > 89.f + clearanceCm || std::abs( p.y ) > 3.1f + clearanceCm ||
			 p.z < 65.25f - clearanceCm || p.z > 88.1f + clearanceCm )
			return hit;
		auto capsule = [&]( Patch key, V2 a, V2 b, float radius ) {
			const V2 axis = b - a;
			const float span = std::max( 1.e-8f, simd_length_squared( axis ) );
			const float u = std::clamp( simd_dot( p.xz - a, axis ) / span, 0.f, 1.f );
			auto q = p;
			q.xz -= a + u * axis;
			const float room = clearanceCm + radius;
			const float r2 = simd_length_squared( q );
			if ( room <= hit.depth || r2 >= ( room - hit.depth ) * ( room - hit.depth ) )
				return;
			const float len = std::sqrt( r2 );
			hit = { key, len > 1.e-6f ? q / len : V3{ 0, 1, 0 }, room - len };
		};
		auto fillet = [&]( Patch key, V2 c, V3 half, float radius ) {
			auto q = p;
			q.xz -= c;
			const auto d = q - simd_clamp( q, -half, half );
			const float room = clearanceCm + radius;
			const float r2 = simd_length_squared( d );
			if ( r2 < 1.e-12f ) {
				const V3 margin = half - simd_abs( q );
				int k = margin.x < margin.y ? 0 : 1;
				if ( margin.z < margin[k] )
					k = 2;
				if ( room + margin[k] <= hit.depth )
					return;
				V3 n{ 0, 0, 0 };
				n[k] = q[k] < 0 ? -1 : 1;
				hit = { key, n, room + margin[k] };
				return;
			}
			if ( room <= hit.depth || r2 >= ( room - hit.depth ) * ( room - hit.depth ) )
				return;
			const float len = std::sqrt( r2 );
			hit = { key, d / len, room - len };
		};
		// Circumscribed from the evaluated ORR2 surface. Keep the
		// narrow rear and raised trim independent of the broad seat.
		if ( p.x < 24.f + clearanceCm ) {
			capsule( Patch::Seat, V2{ 1.27f, 81.59f }, V2{ 1.27f, 81.59f }, 2.67f );
			capsule( Patch::Stem, V2{ 2.f, 81.55f }, V2{ 15.5f, 79.22f }, 1.96f );
			capsule( Patch::Boss, V2{ 17.79f, 78.69f }, V2{ 17.79f, 78.69f }, 3.09f );
			fillet( Patch::Lower, V2{ 17.94f, 74.3f }, V3{ 2.1f, 1.15f, 4.82f }, .48f );
			fillet( Patch::Upper, V2{ 19.92f, 83.23f }, V3{ 1.82f, 1.12f, 4.22f }, .56f );
		}
		if ( p.x > 19.f - clearanceCm ) {
			fillet( Patch::Rim, V2{ 23.9f, 77.64f }, V3{ 4.3f, .52f, 1.96f }, .45f );
			capsule( Patch::First, V2{ 27.5f, 76.9f }, V2{ 58.5f, 71.54f }, .96f );
			capsule( Patch::Ring, V2{ 58.8f, 71.53f }, V2{ 59.6f, 71.47f }, 1.31f );
			capsule( Patch::Last, V2{ 58.8f, 71.53f }, V2{ 87.85f, 66.43f }, 1.035f );
		}
		return hit;
	}
	// The frame must be a rigid rotation and translation. For guide
	// projection it includes the actor heading, with no world origin.
	Sample operator()( V3 point, float clearanceCm ) const {
		const auto delta = point - frame.columns[3].xyz;
		auto q = local( V3{ simd_dot( frame.columns[0].xyz, delta ), simd_dot( frame.columns[1].xyz, delta ),
							simd_dot( frame.columns[2].xyz, delta ) },
						clearanceCm );
		if ( q.active() )
			q.normal = simd_mul( frame, simd_make_float4( q.normal, 0.f ) ).xyz;
		return q;
	}
	// The cloth solve owns pinning, layer thickness and maximum travel.
	// This correction is in metres for the existing guide displacement.
	V3 correctionM( V3 pointM, float thicknessCm ) const {
		const auto q = ( *this )( pointM * 100.f, thicknessCm );
		return q.normal * ( q.depth * .01f );
	}
};
} // namespace orra
