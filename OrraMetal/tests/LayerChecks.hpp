#pragma once
#include "ClothSurface.h"
#include "LayerContact.hpp"
#include "SimulationTime.hpp"

namespace orra::layerChecks {
// Flat, offset and rotated charts independent of the player's cut. Exercise
// pinned and free fibres, world velocity, a discontinuity and full release.
inline void exercise() {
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
