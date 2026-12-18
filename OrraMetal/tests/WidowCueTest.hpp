#pragma once
// Included by CastTest.cpp to reuse its freshly loaded, unmodified cast.
#include "Game/Enemies/Cast.hpp"
#include "Game/Characters/Nell/TissueSite.hpp"
#include "Game/City/City.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>

namespace {
void checkWidowCue( orra::Cast& cast, orra::City& city ) {
	using namespace orra;
	const auto before = cast.digest();
	cast.setReview( true );
	const V3 gallery = Cast::sight( Cast::bellWidow );
	city.stream( gallery );
	cast.step( 0, gallery, city );

	// The neighbour to the west can use the same name and mesh.
	const V2 stage = gallery.xy + V2{ 520, 0 };
	auto widow = [&]() -> const Actor& {
		auto it = std::find_if( cast.visible.begin(), cast.visible.end(),
								[&]( const Actor& a ) { return simd_all( a.pos.xy == stage ); } );
		assert( it != cast.visible.end() && it->name == "Bell Widow" && it->bellCue );
		return *it;
	};
	const auto start = widow().start, count = widow().count;
	assert( widow().glow == 0 );

	// Independent ORR1 inventory. Check normalized dye ranges on the left arm,
	// including the two mixed colours, without calling the importer predicate.
	// These measured counts and bounds apply to the current chorus.orra.
	unsigned marked = 0;
	constexpr unsigned archive = 93196 * 3;
	constexpr unsigned originalTrim = archive + 77416 * 3;
	unsigned jaw = 0, left = 0, right = 0;
	assert( count == originalTrim + 248664 * 3 );
	for ( unsigned i = 0; i < archive; ++i ) {
		const auto& v = cast.mesh.vertices.at( cast.mesh.indices.at( start + i ) );
		if ( v.p.w == 39 && ( v.uv.w == 3 || v.uv.w == 4 ) ) {
			assert( v.uv.z == 0 && v.c.w == 0 && v.n.w >= .46f && v.n.w <= .5f );
			if ( v.uv.w == 3 )
				++left;
			else
				++right;
		}
		const bool shell = v.uv.w == 3 && v.p.z >= 89 && v.p.z <= 124 && v.c.y > .34f * v.c.x &&
						   v.c.y < .55f * v.c.x && v.c.z > .10f * v.c.x && v.c.z < .16f * v.c.x;
		if ( v.uv.w == 2 && v.uv.z > 0 ) {
			++jaw;
			assert( v.uv.z <= 1 && v.p.x > 21.7f && v.p.x < 33.41f && v.p.z > 156.77f && v.p.z < 175.26f &&
					std::abs( v.p.y ) < 12.75f );
		} else
			assert( v.uv.z == ( shell ? 1.f : 0.f ) );
		if ( shell ) {
			assert( v.p.x > 17 && v.p.x < 56 && v.p.y > -46 && v.p.y < -8 && v.c.w == 0 );
			++marked;
		}
	}
	assert( left == 672 * 3 && right == 1820 * 3 );
	assert( jaw == 2310 && marked == 3776 * 3 );
	unsigned coat[3]{}, lower = 0, lids = 0, cords = 0, capillaries = 0, lashes = 0;
	for ( unsigned i = originalTrim; i < count; ++i ) {
		const auto& v = cast.mesh.vertices.at( cast.mesh.indices.at( start + i ) );
		if ( v.c.w == siteEmission( TissueSite::Tendon ) ) {
			assert( v.p.w == 39 && v.n.w == .37f );
			++cords;
		} else if ( v.c.w == siteEmission( TissueSite::Vessel ) ) {
			assert( v.p.w == 40 && v.n.w == .254f );
			++capillaries;
		} else if ( v.c.w == siteEmission( TissueSite::Protected ) ) {
			assert( v.p.w == 39 && v.uv.y >= 99 && v.uv.y <= 101 );
			++lashes;
		} else
			assert( v.c.w == 0 );
		assert( v.p.w >= 38 && v.p.w <= 40 && v.uv.w == ( i - originalTrim < 222248 * 3 ? 2 : 1 ) );
		assert( std::abs( simd_length_squared( v.n.xyz ) - 1 ) < .005f && v.uv.z >= 0 && v.uv.z <= 1 );
		++coat[int( v.p.w ) - 38];
		if ( v.uv.y >= 99 && v.uv.y <= 101 )
			++lids;
		if ( v.p.w == 38 && v.uv.z == 1 )
			++lower;
	}
	assert( lids == 16704 * 3 && cords && capillaries && lashes );
	assert( coat[0] == 11400 * 3 && coat[1] == 192012 * 3 && coat[2] == 45252 * 3 && lower == 7 * 760 * 3 );
	unsigned links[5]{}, trim = 0;
	for ( unsigned i = archive; i < originalTrim; ++i ) {
		const auto& v = cast.mesh.vertices.at( cast.mesh.indices.at( start + i ) );
		assert( simd_length_squared( v.p.xyz ) < 100000 &&
				std::abs( simd_length_squared( v.n.xyz ) - 1 ) < .005f );
		assert( v.uv.w >= 0 && v.uv.w <= 4 && v.uv.w == int( v.uv.w ) );
		++links[int( v.uv.w )];
		assert( v.uv.z == cast.mesh.vertices.at( cast.mesh.indices.at( start + i - i % 3 ) ).uv.z );
		if ( v.uv.z ) {
			assert( v.uv.z == 1 && v.uv.w == 3 && v.p.w == 33 && v.c.w == 0 && v.p.z > 88 && v.p.z < 125 );
			assert( simd_distance( v.p.xy, V2{ 36.2f, -29.1f } ) < 22 );
			++trim;
		}
	}
	assert( trim == 7452 * 3 );
	constexpr unsigned triangles[] = { 19776, 12648, 20288, 20968, 3736 };
	for ( int i = 0; i < 5; ++i )
		assert( links[i] == triangles[i] * 3 );

	// The shader gets the same ramp and binary reply interval as the audio.
	cast.step( .55f, gallery, city );
	assert( std::abs( widow().glow - .25f ) < 1e-5f );
	cast.step( .54f, gallery, city );
	assert( widow().glow < .5f && !cast.awaitingReply( Cast::bellWidow ) && !cast.interact( gallery ) );
	cast.step( .02f, gallery, city );
	assert( widow().glow == 1 && cast.status().find( "Answer" ) != std::string::npos );
	assert( cast.awaitingReply( Cast::bellWidow ) && !cast.awaitingReply( Cast::provost ) );
	cast.step( .66f, gallery, city );
	assert( widow().glow == 1 );
	cast.step( .02f, gallery, city );
	assert( widow().glow < .01f && !cast.awaitingReply( Cast::bellWidow ) && !cast.interact( gallery ) );

	// The Provost reuses the vertex range but keeps his own whole-figure cue.
	const V3 other = Cast::sight( Cast::provost );
	city.stream( other );
	cast.step( 1, other, city );
	cast.step( .92f, other, city );
	auto it = std::find_if( cast.visible.begin(), cast.visible.end(),
							[]( const Actor& a ) { return a.name == Cast::title( Cast::provost ); } );
	assert( it != cast.visible.end() && !it->bellCue && it->start == start && it->count == count );
	assert( it->glow == 0 && cast.awaitingReply( Cast::provost ) && !cast.replyCue().eligible &&
			!cast.interact( other ) );
	cast.step( 1.f / 120, other - V3{ 0, 80, 0 }, city );
	it = std::find_if( cast.visible.begin(), cast.visible.end(),
					   []( const Actor& a ) { return a.name == Cast::title( Cast::provost ); } );
	assert( it != cast.visible.end() && it->glow == 1 && cast.replyCue().eligible );
	cast.setReview( false );
	assert( cast.digest() == before && !cast.dirty() && !cast.awaitingReply( Cast::provost ) );
}
} // namespace
