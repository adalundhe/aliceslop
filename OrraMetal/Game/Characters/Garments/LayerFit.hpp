#pragma once
#include "Engine/Core/FlatHashMap.hpp"
#include "Game/Characters/Garments/FacingBacking.hpp"
#include "Game/Characters/Garments/LayerContact.hpp"

namespace orra::tailoring {
// At a folded edge an outward ray can hit the deep valley while a
// nearer fold grazes the shell from the side. Use true triangle
// distance and the source winding, including walls that turn inward.
struct ClosestLayer {
	V3 point{}, normal{};
	float range{};
	size_t corner = SIZE_MAX, adjacent = SIZE_MAX;
	bool found = false;
	ClosestLayer( const FacingBacking& support, V3 p, float reach, float winding, bool keepEdge = false ) {
		range = reach;
		const V3 low = p - range, high = p + range;
		auto at = [&]( size_t i ) { return V3( support.mesh.vertices[support.corners[i]].p.xyz ); };
		for ( size_t i = 0; i < support.blocks.size(); ++i ) {
			const auto& box = support.blocks[i];
			if ( simd_any( high < box.lo ) || simd_any( low > box.hi ) )
				continue;
			auto begin = i * FacingBacking::blockSize;
			auto end = std::min( begin + FacingBacking::blockSize, support.corners.size() );
			for ( auto j = begin; j < end; j += 3 ) {
				V3 a = at( j ), u = at( j + 1 ) - a, v = at( j + 2 ) - a;
				V3 n = simd_cross( u, v );
				const float square = simd_length_squared( n );
				if ( square < 1.e-14f )
					continue;
				auto test = [&]( V3 q ) {
					const V3 d = p - q;
					const float r2 = simd_length_squared( d );
					// A closest point on an edge belongs to both finite
					// triangles. Under motion the projection can enter either.
					if ( keepEdge && found ) {
						const bool same = simd_distance_squared( q, point ) < 1.e-8f;
						if ( r2 < range * range ) {
							if ( !same )
								adjacent = SIZE_MAX;
							else if ( j != corner )
								adjacent = corner;
						} else if ( j != corner && same )
							adjacent = j;
					}
					if ( r2 >= range * range )
						return;
					found = true;
					corner = j;
					point = q;
					range = std::sqrt( r2 );
					const V3 face = winding * n / std::sqrt( square );
					normal = range < 1.e-6f ? face : ( simd_dot( d, face ) >= 0.f ? d : -d ) / range;
				};
				V3 s = p - a;
				float x = simd_dot( simd_cross( s, v ), n ) / square;
				float y = simd_dot( simd_cross( u, s ), n ) / square;
				if ( x >= 0.f && y >= 0.f && x + y <= 1.f ) {
					test( a + x * u + y * v );
					continue;
				}
				auto edge = [&]( V3 origin, V3 span ) {
					float t =
						std::clamp( simd_dot( p - origin, span ) / simd_length_squared( span ), 0.f, 1.f );
					test( origin + t * span );
				};
				edge( a, u );
				edge( a, v );
				edge( a + u, v - u );
			}
		}
	}
};

class LayerFit {
	::engine::core::FlatHashMap<uint32_t, size_t> occupied;
	const FacingBacking& backing;
	std::span<const weave::Guide> guides;
	weave::Layers& layers;
	float reach, orientation;

public:
	LayerFit( const FacingBacking& surface, std::span<const weave::Guide> guide, weave::Layers& study,
			  float maxReachCm, float winding )
		: backing( surface ), guides( guide ), layers( study ), reach( maxReachCm ), orientation( winding ) {
		if ( !( reach > 0.f && std::abs( orientation ) == 1.f && layers.clearanceCm > 0.f ) )
			throw std::invalid_argument( "Invalid layer range or winding" );
	}
	// Keep the tightest true separation in each eighth of a chart
	// interval. Interior chord witnesses and corners have distinct IDs.
	void site( const auto& bind, V3 a, V3 b, float mix ) {
		const auto p = a + mix * ( b - a );
		const auto pin = bind( false, p );
		const auto top = weave::LayerSite::from( pin );
		const float excursion = top.reachCm( guides );
		const float guard = 2.f * layers.clearanceCm;
		const ClosestLayer nearby( backing, p, excursion + reach + guard, orientation, mix == 0.f );
		if ( !nearby.found )
			return;
		const auto base = weave::LayerSite::from( bind( true, nearby.point ) );
		const float room = simd_dot( p - nearby.point, nearby.normal );
		if ( room > excursion + base.reachCm( guides ) + guard )
			return;
		float mobility = 0.f;
		for ( auto m : { &top, &base } )
			for ( unsigned j = 0; j < 4; ++j )
				mobility += m->weight[j] * m->weight[j] * guides[m->index[j]].freeM;
		if ( mobility <= 1.e-8f )
			return;
		const uint32_t cell = ( mix > 0.f ? 1u << 24 : 0u ) | ( unsigned( top.index[0] ) << 6 ) |
							  ( ( pin.st >> 29 ) << 3 ) | ( ( pin.st >> 13 ) & 7u );
		weave::LayerContact c{ top, base, p, nearby.normal, a, b, mix, room, 1.f / mobility };
		auto [it, first] = occupied.emplace( cell, layers.contacts.size() );
		if ( !first && layers.contacts[it->second].roomCm <= room )
			return;
		if ( mix == 0.f && ( top.pressedCm( guides ) > excursion + 1.e-5f ||
							 base.pressedCm( guides ) > base.reachCm( guides ) + 1.e-5f ) ) {
			auto from = [&]( size_t start ) {
				weave::LayerFacet patch;
				for ( unsigned j = 0; j < 3; ++j ) {
					const auto corner = start + ( orientation < 0.f && j ? 3 - j : j );
					const auto id = backing.corners[corner];
					patch.point[j] = backing.mesh.vertices[id].p.xyz;
					patch.site[j] = weave::LayerSite::from( bind( true, patch.point[j] ) );
				}
				return patch;
			};
			auto retain = [&]( const auto& patch, uint32_t index ) {
				if ( index == ~0u ) {
					index = uint32_t( layers.facets.size() );
					layers.facets.push_back( patch );
				} else
					layers.facets[index] = patch;
				return index;
			};
			auto patch = from( nearby.corner );
			c.facet = retain( patch, first ? ~0u : layers.contacts[it->second].facet );
			if ( nearby.adjacent != SIZE_MAX ) {
				auto other = from( nearby.adjacent );
				if ( patch.joins( other ) )
					c.across = retain( other, first ? ~0u : layers.contacts[it->second].across );
			}
		}
		if ( first )
			layers.contacts.push_back( c );
		else
			layers.contacts[it->second] = c;
	}
};
} // namespace orra::tailoring
