#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra {
// Immutable bind data. Positions, radii and body contacts use centimetres
// in the groom's own coordinate frame. Adapters resolve bone names, style,
// units and handedness before constructing a study.
struct StrandStudy {
	struct Curve {
		uint32_t first, count, pin, tip; // number fixed at either end
		float memory, shelter;			 // bend gain and fraction carried by adjacent locks
		// Authored neighbour identity survives sorting and draw-level culling.
		// A zero family has no capillary links.
		uint32_t wetFamily = 0;
		uint8_t wetSlot = 0, wetCount = 0;
	};
	struct Sample {
		V3 calm;
		float radius;
	};
	struct Collider {
		uint32_t bone;
		V3 centre, radii;
		// The fitted guide lives in the author's rest frame. A skin joint
		// can use a different pivot and orientation for that same shape.
		V3 bindOffsetCm{};
		V4 bindRotation{ 0, 0, 0, 1 };
		M4 pose( M4 joint ) const {
			auto frame = simd_mul( joint, simd_matrix4x4( simd_quaternion( bindRotation ) ) );
			frame.columns[3] = simd_mul( joint, simd_make_float4( centre + bindOffsetCm, 1.f ) );
			return frame;
		}
	};
	struct Material {
		float drag, curl, gauge, wetMass;
	};

	std::vector<Sample> samples;
	std::vector<Curve> curves;
	std::vector<Collider> contacts;
	Material material{};
	V3 gravity{};
	V3 windMps{};

	void validate() const {
		const auto check = []( bool valid, const char* message ) {
			if ( !valid )
				throw std::invalid_argument( message );
		};
		const auto bounded = []( V3 a ) { return simd_length_squared( a ) < 1.e8f; };
		check( !curves.empty() && samples.size() < ( 1u << 30 ) && bounded( gravity ) && bounded( windMps ),
			   "Invalid strand study" );
		auto m = material;
		check( m.drag >= 0 && m.drag <= 10 && m.curl > 0 && m.curl <= 10 && m.gauge > 0 && m.gauge <= 5 &&
				   m.wetMass > 0 && m.wetMass <= 5,
			   "Invalid fibre response" );
		std::vector<const Curve*> groups;
		uint32_t next = 0;
		for ( const auto& c : curves ) {
			check( c.first == next && c.count >= 3 && c.count <= samples.size() - next && c.pin >= 2 &&
					   c.pin < c.count && c.tip < c.count - c.pin && c.memory > 0 && c.memory <= 16 &&
					   c.shelter >= 0 && c.shelter <= 1,
				   "Broken or unanchored guide" );
			const auto* p = samples.data() + next;
			for ( unsigned j = 0; j < c.count; ++j ) {
				check( bounded( p[j].calm ) && p[j].radius > 0 && p[j].radius < 50, "Invalid guide sample" );
				if ( j )
					check( simd_distance_squared( p[j].calm, p[j - 1].calm ) > 1.e-9f,
						   "Collapsed guide segment" );
				if ( j >= 2 )
					check( simd_distance_squared( p[j].calm, p[j - 2].calm ) > 1.e-9f,
						   "Undefined guide tangent" );
			}
			if ( c.wetFamily ) {
				check( c.wetCount >= 2 && c.wetCount <= 8 && c.wetSlot < c.wetCount, "Invalid strand family" );
				groups.push_back( &c );
			} else
				check( !c.wetCount && !c.wetSlot, "Unassigned strand family" );
			next += c.count;
		}
		check( next == samples.size(), "Unbound strand sample" );
		std::sort( groups.begin(), groups.end(), []( const Curve* a, const Curve* b ) {
			return a->wetFamily == b->wetFamily ? a->wetSlot < b->wetSlot : a->wetFamily < b->wetFamily;
		} );
		for ( size_t i = 0; i < groups.size(); ) {
			const auto& first = *groups[i];
			check( i + first.wetCount <= groups.size() && ( !i || groups[i - 1]->wetFamily != first.wetFamily ),
				   "Incomplete strand family" );
			for ( unsigned j = 0; j < first.wetCount; ++j ) {
				const auto& c = *groups[i + j];
				check( c.wetFamily == first.wetFamily && c.wetCount == first.wetCount && c.wetSlot == j,
					   "Missing or repeated strand family member" );
			}
			i += first.wetCount;
		}
		for ( const auto& t : contacts )
			check( bounded( t.centre ) && bounded( t.radii ) && simd_reduce_min( t.radii ) > 1.e-4f &&
					   bounded( t.centre + t.bindOffsetCm ) &&
					   std::abs( simd_length_squared( t.bindRotation ) - 1.f ) < 1.e-5f,
				   "Invalid hair contact" );
	}
};

// A pin has key zero. For an inserted knot the lower two bits represent
// quarters along the original guide edge. Both neighbours use the same
// attached centreline. Pinned endpoints have an identity pose.
inline uint32_t guideKey( uint32_t station ) {
	return ( station + 1 ) << 2;
}
inline uint32_t interiorGuide( uint32_t a, uint32_t b, unsigned quarter ) {
	if ( a == b )
		return a;
	if ( a == 0 && b >= 8 )
		a = b - 4;
	else if ( b == 0 && a )
		b = a + 4;
	if ( quarter == 0 || quarter >= 4 || !a || b != a + 4 || a % 4 )
		throw std::invalid_argument( "Broken guide interpolation" );
	return a + quarter;
}
} // namespace orra
