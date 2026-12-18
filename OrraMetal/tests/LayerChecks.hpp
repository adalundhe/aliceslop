#pragma once
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/Characters/Garments/LayerContact.hpp"
#include "Game/Characters/Garments/FoldFit.hpp"
#include "Game/Characters/Garments/Dress.hpp"
#include "Engine/Core/SimulationTime.hpp"

namespace orra::layerChecks {
// Flat, offset and rotated charts independent of the player's cut. Exercise
// pinned and free fibres, world velocity, a discontinuity and full release.
inline void turn() {
	using namespace weave;
	Mesh mesh;
	mesh.vertices.resize( 3 );
	mesh.vertices[0].p = V4{ 0.f, -2.f, -1.f, 0.f };
	mesh.vertices[1].p = V4{ 0.f, 2.f, -1.f, 0.f };
	mesh.vertices[2].p = V4{ 0.f, 0.f, 1.f, 0.f };
	mesh.indices = { 0, 1, 2 };
	tailoring::FacingBacking reverse( mesh, mesh.indices );
	std::array<Guide, 6> guides{};
	for ( auto& g : guides )
		g.freeM = .012f;
	Layers layers;
	layers.passes = 2;
	layers.clearanceCm = .075f;
	Fold fold;
	tailoring::FoldFit fit( fold, guides, 2.f, layers );
	auto pin = []( unsigned k, unsigned high, unsigned x ) {
		return DressPin{ 0, k | ( high << 16 ), k | ( high << 16 ), x };
	};
	fit.join( pin( 2, 2, 0 ), pin( 3, 3, 0 ) );
	const auto face = pin( 0, 1, 8192 );
	auto inside = [&]( unsigned i ) { return pin( 0, 1, i == 2 ? 57344 : 40960 ); };
	fit.support( reverse, V3{ .25f, 0, 0 }, face, inside, false, false, tailoring::FoldFit::Surface::Same );
	fit.finish();
	if ( fold.stops.size() != 1 || fold.stops.front().moving != 2 )
		throw std::runtime_error( "Missing same-cut facing support" );
	FoldState active;
	std::array<unsigned, 6> paired{ 4, 5, ~0u, ~0u, 0, 1 };
	for ( unsigned broken : { ~0u, 0u, 1u, 2u, 5u } ) {
		auto bad = paired;
		bad[0] = broken;
		bool caught = false;
		try {
			active.prepare( fold, bad );
		} catch ( const std::invalid_argument& ) {
			caught = true;
		}
		if ( !caught )
			throw std::runtime_error( "Severed fold backing accepted" );
	}
	active.prepare( fold, paired );
	const auto rotation = simd_matrix4x4( simd_quaternion( .72f, V3{ 0.f, 0.f, 1.f } ) );
	const V3 normal = rotation.columns[0].xyz;
	std::array<V4, 6> field{};
	std::array<Support, 6> supports{};
	std::array<uint8_t, 6> flags{};
	auto at = [&]( const DressPin& p ) -> V3 { return p.read( field ).xyz; };
	auto gap = [&]() {
		return .25f + simd_dot( at( face ) - .25f * at( inside( 0 ) ) - .25f * at( inside( 1 ) ) -
									.5f * at( inside( 2 ) ),
								normal );
	};
	auto project = [&]() {
		active.project(
			fold, guides, []( V3 p ) { return ClothSurface{ p, V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, 0, 1 } }; },
			rotation, supports, -10.f, field, flags );
	};
	field[0] = simd_make_float4( -.5f * normal, .12f );
	field[1] = simd_make_float4( .3f * normal, .24f );
	field[4] = V4{ 0.f, .04f, .03f, .11f };
	field[5] = V4{ .01f, -.06f, .04f, .13f };
	const auto input = field;
	const auto erased = gap();
	project();
	if ( erased >= -.1f || std::abs( gap() - layers.clearanceCm ) > .0001f || !flags[0] || !flags[1] ||
		 field[0].w != .12f || field[1].w != .24f )
		throw std::runtime_error( "Reversed facing cut its own panel" );
	for ( unsigned id : { 0u, 1u } ) {
		const auto j = paired[id];
		const V3 shear = ( field[j].xyz - input[j].xyz ) - ( field[id].xyz - input[id].xyz );
		if ( !flags[j] || field[j].w != input[j].w || simd_length( shear ) > .00001f )
			throw std::runtime_error( "Backing slipped at a loaded turn" );
	}
	field = input;
	flags = {};
	guides[4].freeM = 0.f;
	guides[5].freeM = .001f;
	project();
	if ( flags[4] || !simd_equal( field[4], input[4] ) || !flags[5] || simd_length( field[5].xyz ) > .10001f )
		throw std::runtime_error( "Fold overrode a pin or passive allowance" );
	field[0] = simd_make_float4( .1f * normal, 0.f );
	field[1] = field[0];
	flags = {};
	const auto open = field;
	project();
	if ( flags[0] || flags[1] || flags[4] || flags[5] || !simd_equal( field[0], open[0] ) ||
		 !simd_equal( field[1], open[1] ) )
		throw std::runtime_error( "Clear return acquired contact" );
	guides[0].pressCm = 3.5f;
	if ( std::abs( simd_length( correctLayer( guides[0], 2.f * normal, .3f * normal ) ) - 2.f ) > .0001f ||
		 std::abs( simd_length( correctLayer( guides[0], V3{}, 2.f * normal ) ) - 1.2f ) > .0001f )
		throw std::runtime_error( "Fold lost or granted pressure" );
}
// The nominal backing pin and the true corners straddle a chart seam.
// A compressed panel must separate on the finite surface, retain
// tangential motion and leave a remote projection entirely untouched.
inline void loadedFacet() {
	using namespace weave;
	std::array<Guide, 8> guides{};
	guides[0].freeM = .0004f;
	guides[0].pressCm = .6f;
	for ( auto j : { 4, 5, 6, 7 } )
		guides[j].freeM = .002f;
	LayerSite outer{ { 0, 1, 2, 3 }, { 1, 0, 0, 0 } }, back{ { 4, 5, 6, 7 }, { 0, 0, 0, 1 } };
	Layers layers;
	layers.clearanceCm = .075f;
	layers.passes = 4;
	layers.contacts.push_back( { outer, back, { .2f, 0, 0 }, { 1, 0, 0 }, {}, {}, 0, .2f, 1.f / .0024f, 0 } );
	layers.facets.reserve( 2 );
	auto& face = layers.facets.emplace_back();
	face.point = { V3{ 0, -2, -1 }, V3{ 0, 2, -1 }, V3{ 0, 0, 1 } };
	face.site[0] = { { 4, 5, 6, 7 }, { 1.f, 0, 0, 0 } };
	face.site[1] = { { 4, 5, 6, 7 }, { 0, 1.f, 0, 0 } };
	face.site[2] = { { 4, 5, 6, 7 }, { .25f, .25f, .5f, 0 } };
	layers.validate( guides );
	auto rejects = [&]( auto edit ) {
		auto copy = layers;
		edit( copy );
		try {
			copy.validate( guides );
		} catch ( const std::invalid_argument& ) {
			return;
		}
		throw std::runtime_error( "Accepted incomplete backing triangle" );
	};
	rejects( []( auto& l ) { l.facets.clear(); } );
	rejects( []( auto& l ) { l.facets[0].site[2].index[3] = 8; } );
	rejects( []( auto& l ) { l.facets[0].point[2] = l.facets[0].point[0]; } );
	rejects( []( auto& l ) { l.facets[0].site[0].weight = {}; } );
	LayerState state;
	state.prepare( layers, guides.size() );
	std::array<V4, 8> field{};
	const auto carrier = simd_matrix4x4( simd_quaternion( .72f, V3{ 0, 0, 1 } ) );
	const V3 n = carrier.columns[0].xyz;
	const V3 shear = carrier.columns[1].xyz;
	auto surface = []( V3 p ) { return ClothSurface{ p, V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, 0, 1 } }; };
	field[0] = simd_make_float4( -.165f * n, .18f );
	for ( unsigned id : { 4u, 5u, 6u } )
		field[id] = simd_make_float4( .08f * n, -.12f );
	field[7] = simd_make_float4( -.09f * n, .2f );
	const auto start = field;
	const auto gap = [&]() {
		return .2f +
			   simd_dot( n, field[0].xyz - .25f * face.site[0].sample( field ) -
								.25f * face.site[1].sample( field ) - .5f * face.site[2].sample( field ) );
	};
	if ( gap() >= 0 || .2f + simd_dot( n, outer.sample( field ) - back.sample( field ) ) <= layers.clearanceCm )
		throw std::runtime_error( "Facet control did not distinguish the sampled and virtual surfaces" );
	state.project( layers, guides, surface, carrier, field );
	if ( std::abs( gap() - layers.clearanceCm ) > .0001f || !state.changed[0] || !state.changed[4] ||
		 !state.changed[5] || !state.changed[6] || state.changed[7] || !simd_equal( start[7], field[7] ) ||
		 field[0].w != .18f || field[4].w != -.12f || std::abs( simd_dot( shear, field[0].xyz ) ) > .0001f )
		throw std::runtime_error( "Loaded layer missed the finite backing or changed its shear" );
	field = start;
	layers.contacts[0].point.y = 6.f;
	state.project( layers, guides, surface, carrier, field );
	for ( unsigned j = 0; j < field.size(); ++j )
		if ( !simd_equal( field[j], start[j] ) || state.changed[j] )
			throw std::runtime_error( "An unrelated rim exerted pressure" );
	// The projection starts over a shared edge and crosses onto the
	// second material face. Removing that face must reproduce the miss.
	Mesh mesh;
	mesh.vertices.resize( 6 );
	auto& other = layers.facets.emplace_back();
	other.point = { face.point[1], face.point[0], V3{ 0, 0, -3 } };
	other.site = { face.site[1], face.site[0], face.site[2] };
	for ( unsigned j = 0; j < 3; ++j ) {
		mesh.vertices[j].p = simd_make_float4( face.point[j], 0.f );
		mesh.vertices[j + 3].p = simd_make_float4( other.point[j], 0.f );
	}
	mesh.indices = { 0, 1, 2, 3, 4, 5 };
	tailoring::FacingBacking patch( mesh, mesh.indices );
	const tailoring::ClosestLayer hit( patch, V3{ .2f, 0, -1 }, 1.f, 1.f, true );
	if ( !hit.found || hit.adjacent == SIZE_MAX || hit.adjacent == hit.corner )
		throw std::runtime_error( "Lost the other side of a split edge" );
	layers.contacts[0].point = V3{ .2f, 0, -2 };
	field = start;
	state.project( layers, guides, surface, carrier, field );
	if ( state.changed[0] )
		throw std::runtime_error( "Unrelated plane blocked the free edge" );
	layers.contacts[0].across = 1;
	layers.validate( guides );
	rejects( []( auto& x ) { x.facets[1].point[0].y += .1f; } );
	rejects( []( auto& x ) { x.contacts[0].across = ~0u - 1; } );
	state.prepare( layers, guides.size() );
	state.project( layers, guides, surface, carrier, field );
	if ( !state.changed[0] || std::abs( gap() - layers.clearanceCm ) > .0001f )
		throw std::runtime_error( "Lost contact across the fold edge" );
	layers.contacts[0].point = V3{ .2f, 0, 0 };
	field = {};
	state.project( layers, guides, surface, carrier, field );
	if ( !state.loaded.empty() )
		throw std::runtime_error( "Retained a previous facet after release" );
}
inline void exercise() {
	loadedFacet();
	turn();
	using namespace weave;
	auto check = []( bool ok, const char* why ) {
		if ( !ok )
			throw std::runtime_error( why );
	};
	std::array<Guide, 8> guides{};
	std::array<Mark, 8> marks{};
	std::array<Support, 8> support{};
	std::array<V4, 8> field{};
	guides[0].freeM = .01f;
	guides[4].freeM = .02f;
	LayerSite a{ { 0, 1, 2, 3 }, { 1.f, 0, 0, 0 } }, b{ { 4, 5, 6, 7 }, { 1.f, 0, 0, 0 } };
	Layers layers;
	layers.passes = 2;
	layers.clearanceCm = .06f;
	layers.contacts.push_back( { a, b, { 4, 0, 92 }, { 1, 0, 0 }, {}, {}, 0, .20f, 1.f / .03f } );
	layers.validate( guides );
	auto rejects = [&]( auto breakIt ) {
		auto rejected = layers;
		breakIt( rejected );
		try {
			rejected.validate( guides );
		} catch ( const std::invalid_argument& ) {
			return;
		}
		throw std::runtime_error( "Broken layer bindings survived validation" );
	};
	rejects( []( auto& s ) { s.contacts.clear(); } );
	rejects( []( auto& s ) { s.contacts[0].front.index[2] = 8; } );
	rejects( []( auto& s ) { s.contacts[0].back.index[0] = 0; } );
	rejects( []( auto& s ) { s.contacts[0].normal = {}; } );
	rejects( []( auto& s ) { s.contacts[0].front.weight.x = 0; } );
	rejects( []( auto& s ) { s.contacts[0].roomCm = NAN; } );
	LayerState state;
	state.prepare( layers, marks.size() );
	const auto yaw = simd_quaternion( .62f, V3{ 0, 0, 1 } );
	const auto orientation = simd_matrix4x4( simd_quaternion( .9f, V3{ 0, 0, 1 } ) );
	const V3 normal = orientation.columns[0].xyz;
	const V3 shear = orientation.columns[1].xyz;
	std::array<V4, 48> drape{};
	auto plane = [&]( V3 p ) { return clothSurface( drape.data(), p ); };
	auto gap = [&]() { return .2f + simd_dot( a.sample( field ) - b.sample( field ), normal ); };
	field[0] = simd_make_float4( -.4f * normal + .07f * shear, .1f );
	field[4] = simd_make_float4( .18f * normal + .03f * shear, -.2f );
	support[0].cm = { 7, 13, 95 };
	marks[0].displacement = { .003f, .002f, 0 };
	marks[6].speed = { .01f, .02f, .03f };
	check( gap() < 0, "Unbound example did not pierce" );
	state.begin( marks );
	auto past = marks[0].displacement;
	state.project( layers, guides, plane, orientation, field );
	const auto final = simd_act( yaw, V3( field[0].xyz ) ) * .01f;
	check( std::abs( gap() - layers.clearanceCm ) < .00001f &&
			   std::abs( simd_dot( shear, field[0].xyz ) - .07f ) < .00001f &&
			   std::abs( simd_dot( shear, field[4].xyz ) - .03f ) < .00001f && field[0].w == .1f &&
			   field[4].w == -.2f,
		   "Unilateral layer projection lost clearance, shear or strain" );
	state.commit( marks, support, field, yaw, false, SimulationTick );
	check( simd_distance( marks[0].point, support[0].cm * .01f + final ) < .000001f &&
			   simd_distance( marks[0].displacement, final ) < .000001f &&
			   simd_distance( marks[0].speed, ( final - past ) / SimulationTick ) < .00001f &&
			   simd_equal( marks[6].speed, V3{ .01f, .02f, .03f } ),
		   "Layer state and carried displacement disagree" );
	field[0] = simd_make_float4( .2f * normal, .23f );
	auto clear = field;
	state.begin( marks );
	state.project( layers, guides, plane, orientation, field );
	for ( unsigned i = 0; i < field.size(); ++i )
		check( !state.changed[i] && simd_equal( clear[i], field[i] ), "Separation remained stuck on release" );
	guides[0].freeM = 0;
	field[0] = {};
	field[4] = simd_make_float4( .5f * normal, -.2f );
	layers.contacts[0].compliance = 1.f / .02f;
	state.begin( marks );
	state.project( layers, guides, plane, orientation, field );
	state.commit( marks, support, field, yaw, true, SimulationTick );
	check( !state.changed[0] && simd_equal( field[0], V4{} ) && simd_equal( marks[4].speed, V3{} ) &&
			   std::abs( gap() - layers.clearanceCm ) < .00001f,
		   "Rebinding lifted a stitch or injected speed" );
}
} // namespace orra::layerChecks
