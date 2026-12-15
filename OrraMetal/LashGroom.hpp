#pragma once
#include "Nell.hpp"
#include <array>
#include <algorithm>
#include <stdexcept>

namespace orra {
// Dress the original Blender curves once. Each follower has its own
// fixed follicle, span, roll and taper between adjacent live guides.
// The bias is in the head frame, signed outward from the canthus.
inline std::vector<LashSeed> dressLashes( const Nell& nell ) {
	using List = std::vector<unsigned>;
	std::array<List, 4> margin;
	auto centre = [&]( unsigned shaft, int row ) {
		V3 p{};
		for ( unsigned id : nell.lashes.at( shaft ).row[row] ) {
			const auto& v = nell.mesh.vertices.at( id );
			if ( v.p.w != 14 || v.c.w != -2 )
				throw std::logic_error( "Missing posed lash section" );
			p += .25f * v.p.xyz;
		}
		return p;
	};
	for ( unsigned i = 0; i < nell.lashes.size(); ++i ) {
		const auto at = centre( i, 0 ), tip = centre( i, 4 );
		margin[2 * ( at.y < 0 ) + ( at.z > tip.z )].push_back( i );
	}
	std::vector<LashSeed> seeds;
	seeds.reserve( 404 );
	for ( unsigned row = 0; row < 4; ++row ) {
		auto& line = margin[row];
		const bool low = row & 1;
		const float sign = row >= 2 ? -1.f : 1.f;
		const float up = low ? -1.f : 1.f;
		if ( line.size() != ( low ? 27u : 54u ) )
			throw std::logic_error( "Incomplete lash margin" );
		std::sort( line.begin(), line.end(), [&]( unsigned a, unsigned b ) {
			return sign * centre( a, 0 ).y < sign * centre( b, 0 ).y;
		} );
		// Per-margin deterministic sampling. A camera cut, pose or
		// draw frequency must never reseed the distribution.
		unsigned state = 0x66ab419u + row * 0x91e0da5u;
		auto sample = [&]() {
			state ^= state << 13;
			state ^= state >> 17;
			state ^= state << 5;
			return float( state >> 8 ) * ( 1.f / 16777216.f );
		};
		// A cubic eyelid is far from uniform in parameter space. A dozen
		// upper follicles share the last millimetre in projection. Give
		// new hairs to the longest remaining gaps in measured arc length.
		std::array<float, 54> gap{};
		std::array<unsigned, 54> fill{};
		for ( unsigned i = 0; i + 1 < line.size(); ++i )
			gap[i] = simd_distance( centre( line[i], 0 ), centre( line[i + 1], 0 ) );
		for ( unsigned f = 0; f < ( low ? 49u : 72u ); ++f ) {
			unsigned largest = 0;
			for ( unsigned i = 1; i + 1 < line.size(); ++i )
				if ( gap[i] * ( 1 + fill[largest] ) > gap[largest] * ( 1 + fill[i] ) )
					largest = i;
			++fill[largest];
		}
		// Occasionally isolate a shaft, otherwise share its direction with
		// a few adjacent follicles. Span, density, tilt and tip profile
		// persist when a moving lid reveals the back of this row.
		unsigned end = 0, leader = 0;
		float gather = 0, lean = 0, lift = 0;
		for ( unsigned i = 0; i < line.size(); ++i ) {
			if ( i == end ) {
				const unsigned span = sample() < .23f ? 1u : 2u + unsigned( sample() * ( low ? 2.f : 4.f ) );
				end = std::min( unsigned( line.size() ), i + span );
				leader = line[i + unsigned( sample() * ( end - i ) )];
				gather = ( end - i > 1 ) ? .52f + .39f * sample() : 0.f;
				lean = ( sample() - .35f ) * ( low ? .066f : .098f );
				lift = ( sample() - .48f ) * ( low ? .032f : .079f );
			}
			const auto source = line[i];
			const float u = ( i + .5f ) / line.size();
			const float fan = sinf( u * 2.65f );
			const auto at = centre( source, 0 );
			const float reach = simd_distance( centre( source, 4 ), at );
			// Preserve every primary shaft. The thin companions converge
			// in small groups with occasional longer, separated tips.
			auto append = [&]( LashSeed s, bool primary ) {
				// Live guides remain intact. Their unmodified positions
				// supply collision, shadow and the follicle's direction.
				s.leader = leader;
				s.gathering = ( source == leader ? 0.f : gather * ( primary ? .72f : .96f ) );
				const float sweep = low ? .028f : .10f;
				s.spread = sign * ( lean + reach * ( sweep * u * u + .055f * ( sample() - .45f ) ) );
				s.lift = up * ( lift + reach * ( low ? .025f : .046f ) * sample() );
				// Fine, shorter lateral follicles leave the corner open.
				const float outer = std::clamp( ( u - .73f ) / .27f, 0.f, 1.f );
				s.style.x *= 1.f - outer * outer * ( .17f + .34f * sample() );
				s.width = std::max( .417f, s.width * ( 1.f - .43f * outer ) );
				s.uptake *= low ? .61f : .88f;
				s.lift += up * ( low ? .047f : .024f ) * reach * ( 1.f - outer );
				seeds.push_back( s );
			};
			append( { source, source, 1.f, .34f + .25f * sample(), { 1, 0, 0, 0 }, {}, 0, 0, 0, 0 }, true );
			for ( unsigned j = 0; j < fill[i]; ++j ) {
				const bool shortHair = sample() < ( low ? .45f : .26f );
				const auto other = line[i + 1];
				const float adjacent = ( j + .76f + .48f * sample() ) / ( float( fill[i] ) + 1.f );
				const float tip = shortHair ? .59f + .35f * sample() : .80f + .31f * sample();
				const float radius = ( shortHair ? .48f : .65f ) + .21f * sample();
				const float curl = up * reach * ( .025f + fan * ( .26f * sample() - .093f ) );
				const float skew = sign * reach * ( .14f * sample() - .042f + .053f * u );
				// Offsets in cm across the upper or lower section.
				const float seat = up * ( shortHair ? -.013f : .011f ) * ( low ? .72f : 1.f );
				const V4 root = { .008f + sample() * .012f, sign * ( .009f * sample() - .0045f ),
								  seat * ( .7f + .61f * sample() ), 0.f };
				append( { source,
						  other,
						  radius,
						  .24f + .33f * sample(),
						  { tip, adjacent, curl, skew },
						  root,
						  0,
						  0,
						  0,
						  0 },
						false );
			}
		}
	}
	if ( seeds.size() != 404 )
		throw std::logic_error( "Incomplete eyelash population" );
	return seeds;
}
} // namespace orra
