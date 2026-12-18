#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
namespace orra::physics::cloth {
// Convex support of a taut hanging thread in a vertical material
// section. Walk the common exterior tangents and rounded transitions,
// spending the signed rest spans once. A hanging tail has no lateral
// spring towards a body that it never touches.
template <unsigned Capacity> class HangingSection {
	static constexpr float halfPi = 1.570796326795f;
	struct Disk {
		V2 center;
		float radius;
	};
	std::array<Disk, Capacity> obstacles{};
	unsigned count = 0;

public:
	void add( V2 center, float radius ) {
		if ( count == Capacity || !( radius > 0.f && std::isfinite( center.x + center.y + radius ) ) )
			throw std::invalid_argument( "Invalid hanging support" );
		obstacles[count++] = { center, radius };
	}
	template <size_t N> std::array<V2, N> map( V2 anchor, const std::array<float, N>& marks ) const {
		static_assert( N > 0 );
		float last = 0.f;
		for ( const float mark : marks ) {
			if ( !( std::isfinite( mark ) && mark > last ) )
				throw std::invalid_argument( "Unordered hanging support marks" );
			last = mark;
		}
		std::array<V2, N> sites{};
		Disk current{ anchor, 0.f };
		float travelled = 0.f, incoming = halfPi;
		size_t sample = 0;
		for ( unsigned turn = 0; turn <= count; ++turn ) {
			const Disk* next = nullptr;
			float theta = -halfPi;
			for ( unsigned i = 0; i < count; ++i ) {
				const auto& b = obstacles[i];
				const V2 delta = b.center - current.center;
				const float dr = b.radius - current.radius;
				if ( delta.x <= 0.f || delta.x + dr <= 0.f )
					continue;
				const float distance = simd_length( delta );
				const float angle =
					std::atan2( delta.y, delta.x ) + std::asin( std::clamp( dr / distance, -1.f, 1.f ) );
				if ( angle > theta ) {
					theta = angle;
					next = &b;
				}
			}
			theta = std::min( theta, incoming );
			const float knot = travelled + ( incoming - theta ) * current.radius;
			while ( sample < N && marks[sample] < knot ) {
				const float angle = incoming - ( marks[sample] - travelled ) / current.radius;
				sites[sample++] = current.center + current.radius * V2{ -std::sin( angle ), std::cos( angle ) };
			}
			if ( sample == N )
				return sites;
			const V2 direction = next ? V2{ std::cos( theta ), std::sin( theta ) } : V2{ 0, -1 };
			const V2 start = current.center + current.radius * V2{ -direction.y, direction.x };
			const float end = next
								  ? knot + std::max( 0.f, simd_dot( next->center - current.center, direction ) )
								  : marks.back();
			while ( sample < N && marks[sample] <= end ) {
				sites[sample] = start + direction * ( marks[sample] - knot );
				++sample;
			}
			if ( sample == N )
				return sites;
			if ( !next )
				break;
			current = *next;
			incoming = theta;
			travelled = end;
		}
		throw std::invalid_argument( "Hanging support failed to advance" );
	}
};
} // namespace orra::physics::cloth
