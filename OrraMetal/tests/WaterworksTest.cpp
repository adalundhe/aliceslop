// Read the streamed mesh, including negative parcel origins. No calls to
// the gate or purchase builders and no substitute geometry for tests.
#include "Game/City/City.hpp"
#include "Game/City/Berth.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;

namespace {
struct Audit {
	unsigned near = 0, mid = 0, distant = 0, quays = 0, bays = 0;
	void inspect( const City::Parcel& parcel, const Mesh& mesh ) {
		const auto& v = mesh.vertices;
		const V3 offset = parcel.origin - V3{ parcel.x * City::block, parcel.y * City::block, 0 };
		auto local = [&]( size_t i ) -> V3 { return v.at( i ).p.xyz + offset; };
		// Each backing plate is a single quad of dull tarred iron.
		auto backing = []( const Vertex& a ) {
			return a.p.w == 44 && a.n.w == .672f && a.p.z < -900 &&
				   simd_distance( a.c.xyz, V3{ .016f, .019f, .022f } ) < .00001f;
		};
		std::array<size_t, 2> plate{};
		unsigned n = 0;
		for ( size_t i = 0; i < v.size(); ++i )
			if ( backing( v[i] ) && ( !i || !backing( v[i - 1] ) ) )
				plate.at( n++ ) = i;
		if ( parcel.lod >= 2 ) {
			assert( !n );
			++distant;
			return;
		}
		assert( n == 2 );
		const bool close = parcel.lod == 0;
		const bool quay = City::landUse( parcel.x, parcel.y ) == City::Use::Quay &&
						  environment::Berth::at( parcel.x, parcel.y, City::reach( parcel.x, parcel.y ) ).use ==
							  environment::Berth::Use::Lift;
		const size_t gate = plate[1] - plate[0];
		assert( close ? ( gate == 304 || gate == 320 ) : gate == 72 );
		const float bay = local( plate[1] ).y - 58;
		const int k = int( std::round( ( bay - 3159 ) / 525 ) );
		assert( k >= 0 && k < 3 && std::abs( bay - 3159 - 525 * k ) < .1f );
		bays |= 1u << k;
		assert( v.at( plate[0] ).n.y < -.99f && v.at( plate[1] ).n.x < -.99f );
		const size_t rig = plate[1] + gate;
		const size_t end = rig + ( quay ? ( close ? 504 : 152 ) : 0 );
		assert( end <= v.size() );
		unsigned rust = 0, grease = 0;
		for ( size_t i = plate[0]; i < end; ++i ) {
			const V3 p = local( i );
			assert( v[i].p.w == 40 || v[i].p.w == 43 || v[i].p.w == 44 );
			assert( v[i].c.w == 0 && v[i].uv.w == 0 && std::abs( simd_length( v[i].n.xyz ) - 1 ) < .001f );
			rust += v[i].n.w == .821f;
			grease += v[i].n.w == .216f;
			if ( i < rig ) {
				const bool west = i < plate[1];
				const float depth = west ? 2740 - p.y : 3900 - p.x;
				const float along = west ? p.x - 2519 : p.y - bay;
				// The whole triangle stays on its bank. 61 cm to the
				// wet edge, 150 cm to our held-out walk and 28 cm radius.
				assert( depth >= -.1f && depth <= 7.85f && std::abs( along ) <= 84.1f );
				assert( p.z >= -1018.1f && p.z <= -895.9f );
				assert( 240 - depth > 150 + 28 && 240 - depth > 61 );
			} else {
				// The tackle stays above the case, over the west berth.
				// The east ferry, deck, bridge roads and water stay clear.
				assert( p.x >= 1176 && p.x <= 1244 && p.y >= 2529 && p.y <= 2658 );
				assert( p.z >= 247 && p.z <= 759 );
				assert( p.x > 805 + 28 && p.x < 2297.5f - 28 && p.z > 195.5f );
			}
		}
		assert( rust == ( close ? 16u : 0u ) );
		assert( grease == ( close && quay ? 144u : 0u ) );
		std::array<unsigned, 3> totals{};
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto* t = mesh.indices.data() + i;
			if ( t[0] < plate[0] || t[0] >= end )
				continue;
			const unsigned group = t[0] < plate[1] ? 0 : t[0] < rig ? 1 : 2;
			const size_t low = group == 2 ? rig : plate[group];
			const size_t high = group == 2 ? end : low + gate;
			assert( t[1] >= low && t[1] < high && t[2] >= low && t[2] < high );
			const auto a = local( t[0] ), b = local( t[1] ), c = local( t[2] );
			assert( simd_length_squared( simd_cross( b - a, c - a ) ) > .00001f );
			++totals[group];
		}
		assert( totals[0] == ( close ? 138u : 31u ) && totals[1] == totals[0] );
		assert( totals[2] == ( quay ? ( close ? 216u : 56u ) : 0u ) );
		assert( 2 * totals[0] + totals[2] <= ( close ? 500u : 119u ) );
		quays += quay;
		close ? ++near : ++mid;
	}
};
} // namespace

int main() {
	City city;
	Audit audit;
	auto stream = [&]( V3 p ) {
		city.stream( p,
					 [&]( const City::Parcel& parcel, const Mesh& mesh ) { audit.inspect( parcel, mesh ); } );
	};
	auto walk = [&]( V3 a, V3 b ) {
		assert( simd_distance( city.travel( a, b, 28, 170 ), b ) < .1f );
		assert( simd_distance( city.travel( b, a, 28, 170 ), a ) < .1f );
	};
	stream( V3{ 2300, 2500, -1024 } );
	walk( V3{ 2300, 2150, -1024 }, V3{ 2300, 2500, -1024 } );
	walk( V3{ 2300, 2500, -1024 }, V3{ 3660, 2500, -1024 } );
	walk( V3{ 2340, 2650, -1024 }, V3{ 2700, 2650, -1024 } );
	walk( V3{ 3810, 2870, -1024 }, V3{ 3810, 4380, -1024 } );
	assert( city.exposure( { 2519, 2500, -1024 } ).immersion > 0 );
	assert( city.exposure( { 3660, 3159, -1024 } ).immersion > 0 );
	stream( V3{ 12500, 2535, 0 } );
	walk( V3{ 12500, 1550, 0 }, V3{ 12500, 3490, 0 } );
	assert( city.exposure( { 11210, 2627, -57 } ).surfaceCm == 0 );
	stream( V3{ -994500, -744900, -1024 } );
	assert( audit.near && audit.mid && audit.distant && audit.quays && audit.bays );
	std::printf( "Waterworks near %u mid %u distant %u quays %u return bays %#x\n", audit.near, audit.mid,
				 audit.distant, audit.quays, audit.bays );
}
