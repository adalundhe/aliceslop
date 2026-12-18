// Stream west through zero. The eastern pair recede behind the gallery.
// The control frontage and signed estates enter from the opposite side.
#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>

using namespace orra;
namespace {
struct Range {
	float lo = 5000, hi = 0;
	void add( float x ) {
		lo = std::min( lo, x );
		hi = std::max( hi, x );
	}
};

float crown( const Mesh& m, V3 offset ) {
	float ledge = 0, peak = 0;
	for ( const auto& v : m.vertices ) {
		const V3 q = v.p.xyz + offset;
		if ( v.p.w == 42 && v.n.z > .99f )
			ledge = std::max( ledge, q.z );
		peak = std::max( peak, q.z );
	}
	assert( ledge >= 2996 && ledge < 4266 );
	const float half = ( ledge - 986 ) * .095f;
	const float rise = ( peak - ledge - 16 ) / half;
	assert( std::abs( rise - 1.01f ) < .001f || std::abs( rise - 1.79f ) < .001f ||
			std::abs( rise - 1.54f ) < .001f );
	for ( const auto& v : m.vertices ) {
		const V3 q = v.p.xyz + offset;
		if ( q.z <= ledge + 16 )
			continue;
		assert( v.p.w == 44 && std::abs( q.x - 1200 ) <= half + .1f && std::abs( q.y - 1761 ) <= half + .1f );
	}
	return peak;
}

// Read the vertices actually issued for the two western corners.
// This fails on inverted panels, an uncovered relocation or lost sashes.
Range corners( const Mesh& m, V3 offset, bool ordinary, float& width ) {
	Range wall, facing;
	unsigned corners = 0, courses = 0, panes = 0;
	for ( const auto& v : m.vertices ) {
		const V3 q = v.p.xyz + offset;
		if ( v.p.w == 42 && v.n.x < -.99f && std::abs( q.x - 700 ) < .1f && q.z == 0 )
			wall.add( q.y );
		if ( v.p.w == 43 && v.n.x < -.99f && std::abs( q.x - 695 ) < .1f && q.z == 116 ) {
			++corners;
			facing.add( q.y );
		}
		if ( v.p.w == 43 && v.n.x < -.5f && std::abs( q.x - 676 ) < .1f && q.z >= 421 && q.z <= 446 )
			++courses;
		if ( v.p.w == 45 && v.uv.z <= -65536 && v.n.x < -.99f && q.x == 698 && q.z == 133 )
			++panes;
	}
	if ( !ordinary ) {
		assert( !corners && !courses );
		return {};
	}
	assert( corners == 4 && courses >= 2 && panes >= 8 );
	assert( facing.lo == wall.lo - 21 && facing.hi == wall.hi + 21 );
	width = 0;
	for ( const auto& v : m.vertices ) {
		const V3 q = v.p.xyz + offset;
		if ( v.p.w == 43 && v.n.x < -.99f && std::abs( q.x - 695 ) < .1f && q.z == 116 && q.y > wall.lo &&
			 q.y < wall.lo + 150 )
			width = q.y - wall.lo;
	}
	assert( width == 82 || width == 111 || width == 98 );
	return wall;
}

void gallery( City& city, int y, Range wall ) {
	const float fy = y ? wall.hi - 5000 : wall.lo;
	const float inside = y ? -1.f : 1.f;
	const V3 target{ 5695, fy + inside * 30, 185 };
	const V3 eye{ 2200, 0, 180 };
	assert( simd_distance( city.camera( eye, target, 0 ), target ) < .1f );
	const V3 hit = city.travel( { 5600, target.y, 0 }, { 5800, target.y, 0 }, 28, 170 );
	assert( std::abs( hit.x - 5672 ) < .2f && hit.y == target.y );
	assert( city.shelteredAt( { 5690, target.y, 180 } ) );
	assert( !city.shelteredAt( { 5590, target.y, 180 } ) );
	std::printf( "Gallery to (%.0f, %.0f, %.0f), %.1f m\n", target.x, target.y, target.z,
				 simd_distance( eye, target ) / 100 );
}
} // namespace

int main() {
	City city;
	std::array<float, 2> heights{};
	std::array<Range, 2> walls{};
	std::map<std::pair<int, int>, float> groups;
	bool west = false, control = false, grouped = false;
	for ( int level = 0; level < 4; ++level ) {
		unsigned east = 0;
		city.stream( V3{ 7500.f - level * City::block, 0, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
			const V3 base{ p.x * City::block, p.y * City::block, 0 };
			const V3 offset = p.origin - base;
			const bool pair = p.x == 1 && ( p.y == 0 || p.y == -1 );
			if ( pair ) {
				assert( p.lod == level && City::landUse( p.x, p.y ) == City::Use::Terrace );
				const float top = crown( m, offset );
				if ( !level ) {
					Mesh skyline;
					City::appendSkyline( skyline, p.x, p.y );
					heights.at( -p.y ) = top;
					assert( crown( skyline, -base ) == top );
				}
				assert( heights.at( -p.y ) == top );
				++east;
			}
			if ( p.lod >= 3 )
				return;
			const bool custom = ( p.x == -1 && ( p.y == 0 || p.y == -1 ) ) || ( !p.x && p.y == -1 );
			const auto use = City::landUse( p.x, p.y );
			float width = 0;
			if ( custom || use == City::Use::Court ) {
				corners( m, offset, false, width );
				control |= custom;
				return;
			}
			if ( use != City::Use::Terrace )
				return;
			const auto wall = corners( m, offset, true, width );
			if ( pair )
				walls.at( -p.y ) = wall;
			west |= p.x < 0 && p.y < 0;
			const auto key = std::pair{ int( std::floor( p.x / 4. ) ), int( std::floor( ( p.y + 2 ) / 4. ) ) };
			auto [it, fresh] = groups.emplace( key, width );
			assert( it->second == width );
			grouped |= !fresh && !level;
		} );
		assert( east == 2 );
		if ( !level )
			for ( int y : { 0, -1 } )
				gallery( city, y, walls.at( -y ) );
		if ( level < 2 )
			for ( const auto& p : city.parcels() ) {
				if ( p.x != 1 || ( p.y != 0 && p.y != -1 ) )
					continue;
				unsigned slopes = 0;
				for ( const auto& drip : city.drips( p ) ) {
					const auto key = ( drip.id - 1 ) % 256;
					if ( key < 64 || key > 69 )
						continue;
					assert( drip.areaM2 > 0 && drip.uphill.z > 0 );
					slopes |= 1u << ( key - 64 );
				}
				assert( slopes == 63 );
			}
	}
	assert( west && control && grouped && groups.size() > 1 );
	assert( std::any_of( groups.begin(), groups.end(),
						 [&]( auto item ) { return item.second != groups.begin()->second; } ) );
	std::printf( "%zu development groups, east crowns %.2f / %.2f m\n", groups.size(), heights[0] / 100,
				 heights[1] / 100 );
}
