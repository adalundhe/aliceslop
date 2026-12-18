// Link as RiverTest. Read submitted faces and the public catchment receipts.
#include "Game/City/City.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
namespace {
struct Loft {
	float deck = 0, west = 5000, east = 0, hoodLeft = 5000, hoodRight = 0, crown = 0;
	bool vent = false;
	int form() const { return hoodRight ? 1 : vent ? 2 : 0; }
	bool operator==( const Loft& ) const = default;
};

Loft readLoft( const Mesh& mesh, V3 offset, int level ) {
	Loft f;
	for ( const auto& v : mesh.vertices ) {
		const V3 p = v.p.xyz + offset;
		if ( v.p.w == 46 && v.n.z > .99f && p.y == 3558.5f && p.x == 800 )
			f.deck = p.z;
	}
	assert( f.deck >= 837.5f && f.deck <= 1163.5f );
	for ( const auto& v : mesh.vertices ) {
		const V3 p = v.p.xyz + offset;
		if ( v.n.z < .5f || v.n.z > .99f || p.z < f.deck || p.z > f.deck + 520 )
			continue;
		if ( v.p.w == 44 && ( p.y == 3912 || p.y == 4068 ) )
			f.vent = true;
		if ( v.p.w != 46 )
			continue;
		f.west = std::min( f.west, p.x );
		f.east = std::max( f.east, p.x );
		if ( p.y == 3990 )
			f.crown = std::max( f.crown, p.z );
		if ( p.y == 3380 ) {
			f.hoodLeft = std::min( f.hoodLeft, p.x );
			f.hoodRight = std::max( f.hoodRight, p.x );
		}
	}
	assert( f.east > f.west && f.crown > f.deck + 240 && !( f.vent && f.hoodRight ) );
	// All added work sits between the two coped ends, above the original
	// eaves. Exclude the original deck corners and the detached engine.
	unsigned count = 0;
	for ( size_t j = 0; j < mesh.indices.size(); j += 3 ) {
		bool inside = true;
		for ( size_t k = 0; k < 3; ++k ) {
			const V3 p = mesh.vertices.at( mesh.indices[j + k] ).p.xyz + offset;
			inside &= p.x >= f.west - 44 && p.x <= f.east + 44 && p.z >= f.deck - 9 && p.z < f.deck + 525;
		}
		count += inside;
	}
	assert( count >= 38 && count < ( level == 0 ? 500u : level == 1 ? 200u : 60u ) );
	return f;
}

void runoff( const City& city, const City::Parcel& page, const Loft& f ) {
	struct Rect {
		V2 low, high;
	};
	std::array<Rect, 8> plans{};
	unsigned count = 0;
	double water = 0;
	for ( const auto& lip : city.drips( page ) ) {
		const unsigned key = ( lip.id - 1 ) % 256;
		if ( key < 128 || key > 191 )
			continue;
		const V3 a = lip.top, b = a + lip.spanCm + lip.uphill;
		const Rect r{ simd_min( a.xy, b.xy ), simd_max( a.xy, b.xy ) };
		for ( unsigned j = 0; j < count; ++j ) {
			const V2 overlap = simd_min( plans[j].high, r.high ) - simd_max( plans[j].low, r.low );
			assert( overlap.x < .05f || overlap.y < .05f );
		}
		plans.at( count++ ) = r;
		const V3 q = page.origin + ( a + b ) * .5f, dz{ 0, 0, .25f };
		assert( city.shelteredAt( q - dz ) && !city.shelteredAt( q + dz ) );
		water += lip.areaM2;
	}
	const double hood = f.hoodRight ? 140. * ( f.hoodRight - f.hoodLeft ) : 0;
	const double plan = ( 940. * ( f.east - f.west ) + hood ) * .0001;
	assert( count == ( f.vent ? 8u : f.hoodRight ? 5u : 2u ) );
	assert( std::abs( water - plan ) < .002 );
	for ( const auto& item : city.outlets( page ) )
		if ( item.source == City::Source::Boiler )
			assert( !city.shelteredAt( page.origin + item.centre ) );
	std::printf( "Wharf (%d,%d), LOD%d, form %d, %u lips, %.3f m2\n", page.x, page.y, page.lod, f.form(), count,
				 water );
}
} // namespace

int main() {
	// Choose examples by actual far geometry. No duplicate random stream.
	std::array<bool, 3> seen{};
	Mesh far;
	for ( int x = 2; x < 200; ++x ) {
		const V3 base{ x * City::block, 0, 0 };
		far.indices.clear();
		far.vertices.clear();
		City::appendSkyline( far, x, 0 );
		const auto f = readLoft( far, -base, 3 );
		if ( seen[f.form()] )
			continue;
		seen[f.form()] = true;
		City city;
		for ( int lod : { 0, 1, 2 } ) {
			bool found = false;
			const float sign = x < 195 ? 1.f : -1.f;
			city.stream( base + V3{ 2500 + sign * lod * City::block, 2500, 0 },
						 [&]( const City::Parcel& page, const Mesh& mesh ) {
							 if ( page.x == x && page.y == 0 ) {
								 found = true;
								 assert( page.lod == lod && readLoft( mesh, page.origin - base, lod ) == f );
							 }
						 } );
			assert( found );
			for ( const auto& p : city.parcels() )
				if ( p.x == x && p.y == 0 ) {
					if ( lod < 2 )
						runoff( city, p, f );
					else
						assert( city.drips( p ).empty() );
				}
		}
		if ( seen[0] && seen[1] && seen[2] )
			return 0;
	}
	assert( false && "One of the three roof forms is missing" );
}
