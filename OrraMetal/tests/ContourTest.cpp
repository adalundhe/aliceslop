#include "Game/Characters/Nell/Temple.h"
#include "Game/Characters/Garments/FibreSweep.hpp"
#include <cstdio>

namespace {
using namespace orra;
void check( bool ok, const char* label ) {
	if ( !ok )
		throw std::logic_error( label );
}

void contour() {
	static_assert( sizeof( TemplePose ) == 4096 );
	const V4 marker{ 1, .25f, 0, .35f }, pad{ 1, 0, 0, .55f }, axis{ -1, 0, 0, -.62f };
	for ( unsigned i = 0; i < 2; i++ )
		for ( unsigned j = 0; j < 5; j++ ) {
			const auto m = nail::marker( 1 + i, j, marker );
			const auto& profile = nail::shapes[i][j];
			check( nail::valid( profile ) && nail::extent( m ) == profile.extentCm && ( m.w < 0 ) == bool( i ),
				   "bad plate side or extent" );
			const auto p = nail::plate( j, m, pad, axis );
			for ( auto part : { p.bed, p.rim } ) {
				check( part.start.w > 0 && part.start.w == -part.span.w && simd_length( part.span.xyz ) > .01f,
					   "broken plate" );
				for ( auto point : { V3( part.start.xyz ), V3( part.start.xyz + part.span.xyz ) } )
					check( simd_distance( point, m.xyz ) + part.start.w <= nail::extent( m ),
						   "nail escapes broad phase" );
			}
			auto invalid = profile;
			invalid.rimRadiusCm = 0;
			check( !nail::valid( invalid ), "missing rim" );
			invalid = profile;
			invalid.bedEndCm.x = INFINITY;
			check( !nail::valid( invalid ), "infinite data" );
			invalid = profile;
			invalid.extentCm = .01f;
			check( !nail::valid( invalid ), "underbound" );
		}
	for ( unsigned owner : { 0u, 3u } ) {
		bool threw = false;
		try {
			(void)nail::marker( owner, 4, marker );
		} catch ( const std::invalid_argument& ) {
			threw = true;
		}
		check( threw, "invalid plate owner" );
	}
	const auto right = nail::marker( 2, 4, marker );
	const auto thumb = nail::plate( 4, right, pad, axis );
	check( !nail::plate( 4, {}, pad, axis ).bed.start.w && !nail::plate( 4, right, pad, {} ).rim.start.w &&
			   !nail::plate( 5, right, pad, axis ).bed.start.w && !nail::plate( 4, pad, pad, axis ).bed.start.w,
		   "invalid basis" );
	TemplePose pose{};
	pose.finger[4] = pad;
	pose.axis[4] = axis;
	pose.nail[4] = right;
	const V3 start = thumb.rim.start.xyz + .44f * thumb.rim.span.xyz + V3{ 0, .06f, .01f };
	V3 p = start, u{ 0, 0, 1 }, reference = start, v = u;
	const auto shape = nellContactShape();
	mobileHand( pose, p, u, -1.f, shape );
	mobilePad( reference, v, pad, axis, -1.f, shape );
	// Here the synthetic rim is wholly inside the primary pad. The
	// larger contact already clears the surface. BandTest separately
	// checks all ten exposed rims against their real bind transforms.
	check( simd_distance( start, pad.xyz ) - pad.w < -.19f && simd_distance( p, reference ) < .0001f &&
			   simd_distance( u, v ) < .0001f,
		   "Buried thumb rim counted the same clearance twice" );
	pose.nail[4] = {};
	V3 q = start, t{ 0, 0, 1 };
	mobileHand( pose, q, t, -1.f, shape );
	check( simd_all( q == reference ) && simd_all( t == v ), "disabled plate changed pad" );
	pose.nail[4] = right;
	q = { 10, 0, 1 };
	t = { 1, 1, 1 };
	mobileHand( pose, q, t, -1.f, shape );
	check( simd_all( q == V3{ 10, 0, 1 } ) && simd_all( t == V3{ 1, 1, 1 } ), "distant fibre disturbed" );
}
void sweep() {
	using namespace fibre;
	Touch set;
	static_assert( Touch::capacity == 50 );
	for ( unsigned i = 0; i < Touch::capacity; i++ ) {
		const auto x = float( i );
		set.add( i, { x, 0, 0 }, { x, .25f, 0 }, .11f );
	}
	check( set.mask() == ( ( uint64_t( 1 ) << 50 ) - 1 ), "truncated addresses" );
	unsigned n = 0;
	set.each( [&]( unsigned i, const auto& segment ) {
		check( n++ == i && segment.a.x == i, "incorrect address" );
	} );
	check( n == 50, "missing address" );
	bool threw = false;
	try {
		set.add( 50, {}, {}, 1 );
	} catch ( const std::invalid_argument& ) {
		threw = true;
	}
	check( threw && !set.contains( 50 ), "accepted oversized index" );
	const Sweep first( set, {} );
	check( first.count == 50, "incomplete first sweep" );
	for ( auto link : first.links )
		check( !simd_length_squared( link.da ) && !simd_length_squared( link.db ), "invented first motion" );
	Touch prior, now;
	prior.add( 49, { 0, -.32f, 0 }, { 0, -.32f, .1f }, .12f );
	now.add( 49, { 0, .32f, 0 }, { 0, .32f, .1f }, .12f );
	now.add( 0, { 8, 0, 0 }, { 8, .1f, 0 }, .12f );
	const Sweep moved( now, prior ), reset( now, {} );
	check( moved.count == 2 && moved.links[1].key == 49 && moved.links[1].da.y == .64f, "rim stole history" );
	Sweep::Contact hit{};
	const V3 a{ -.2f, 0, 0 }, b{ .2f, 0, 0 };
	check( moved.links[1].contact( a, b, a, b, .01f, hit ) && !reset.links[1].contact( a, b, a, b, .01f, hit ),
		   "bad reset" );
}
} // namespace
int main() {
	try {
		contour();
		sweep();
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "%s\n", ex.what() );
		return 1;
	}
	std::puts( "10 contours, bounded, disabled and alternate profiles, 50 mask and history controls passed" );
}
