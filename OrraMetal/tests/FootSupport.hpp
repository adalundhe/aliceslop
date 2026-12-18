#pragma once
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "tests/TreadPath.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace orra::test {
// World coordinates in cm at the authored lower envelope of a final rigid boot.
// Provide the physical grade under this side separately on stairs. For a moving
// platform take samples relative to that platform, in the same local frame.
using Tread = std::array<V3, std::size( boot::tread )>;
inline Tread tread( const Rig& rig, int side ) {
	if ( side < 0 || side > 1 )
		throw std::out_of_range( "Tread side" );
	Tread p{};
	const float c = std::cos( rig.yaw ), s = std::sin( rig.yaw );
	for ( size_t i = 0; i < p.size(); ++i ) {
		const auto& site = boot::tread[i];
		const auto q = simd_mul( rig.bones[11 + 3 * side],
								 V4{ float( site.x ), side ? site.right : site.left, float( site.z ), 1.f } );
		p[i] = rig.position + V3{ c * q.x - s * q.y, s * q.x + c * q.y, q.z };
	}
	return p;
}

// Geometric evidence only. Loading intent and the requirement to keep support
// belong to each action. A root at rest may have either foot in recovery.
struct FootSupport {
	struct Sample {
		size_t lowest{};
		float gapCm{}, previousGapCm{}, driftCm{}, pathCm{}, transferGapCm{}, travelCm{}, bridgeGapCm{};
		bool down{}, lift{}, plant{}, continuous{}, linked{};
	};
	Sample last{};
	Tread prior{};
	float grade{};
	bool valid = false;
	float reachCm = .16f;
	Sample observe( const Tread& points, float ground ) {
		if ( !std::isfinite( ground ) || !( std::isfinite( reachCm ) && reachCm > 0.f ) )
			throw std::domain_error( "Invalid tread support" );
		Sample s{};
		for ( size_t i = 0; i < points.size(); ++i ) {
			if ( !std::isfinite( simd_length_squared( points[i] ) ) )
				throw std::domain_error( "Invalid sole position" );
			if ( points[i].z < points[s.lowest].z )
				s.lowest = i;
		}
		s.gapCm = points[s.lowest].z - ground;
		s.previousGapCm = valid ? last.gapCm : s.gapCm;
		s.down = s.gapCm < reachCm;
		s.plant = s.down && ( !valid || !last.down );
		s.lift = valid && last.down && !s.down;
		s.continuous = valid && s.down && last.down;
		// Always retain the two pad movements, even on a free step.
		// Never compare different bind addresses to each other.
		if ( valid ) {
			float distance = 0.f;
			for ( auto i : { last.lowest, s.lowest } ) {
				const float d = simd_distance( points[i].xy, prior[i].xy );
				s.travelCm = std::max( s.travelCm, d );
				distance += .5f * d;
				s.transferGapCm = std::max(
					{ s.transferGapCm, std::abs( prior[i].z - grade ), std::abs( points[i].z - ground ) } );
			}
			if ( s.continuous ) {
				s.bridgeGapCm = treadGap( prior, grade, points, ground, s.transferGapCm, reachCm );
				s.linked = s.bridgeGapCm < reachCm;
				s.driftCm = s.travelCm;
				s.pathCm = last.pathCm + distance;
			}
		}
		grade = ground;
		prior = points;
		last = s;
		valid = true;
		return s;
	}
	Sample observe( const Rig& rig, int side, float ground ) { return observe( tread( rig, side ), ground ); }
};
} // namespace orra::test
