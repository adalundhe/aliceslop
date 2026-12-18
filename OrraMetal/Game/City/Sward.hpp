#pragma once
#include "Game/City/Phenology.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::planting {
namespace sward {
// A rank of rhizomatous grass at an obstruction to the scythe. All
// measurements in cm. The low thatch runs to the supporting plane on
// both edges. Every living fold begins exactly on a point of its crest.
template <class Surface>
void fringe( Mesh& mesh, V3 centre, V3 out, float half, bool clipped, bool close, const Variation& site,
			 const Date& date, Surface surface ) {
	const V3 up{ 0, 0, 1 }, along{ out.y, -out.x, 0 };
	const auto s = season( site, date );
	const float scale = ( clipped ? .56f : 1.f ) * ( .76f + .24f * site.unit( 1 ) );
	const float sweep = site.pick( 2, 2 ) ? 1.f : -1.f;
	const V3 gold{ .22f, .138f, .051f }, olive{ .069f, .145f, .042f };
	const V3 stem = olive + ( gold - olive ) * ( .12f + .48f * site.unit( 3 ) );
	auto point = [&]( V3 p, V3 n, V3 c, float rough ) {
		auto v = surface( p, simd_normalize( n ), c );
		v.n.w = rough;
		const auto k = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( v );
		return k;
	};
	constexpr float dry = .836f, green = .719f;
	const auto start = point( centre - along * half + out * 2.6f, up - .43f * along, stem * .46f, dry );
	// The middle level retains the exact endpoints, centre section and
	// the leading plume, all with the same keyed bending and wear.
	uint32_t prior = 0;
	for ( unsigned j = close ? 0 : 1; j < ( close ? 3u : 2u ); ++j ) {
		const auto tuft = site.part( 0x100 + j );
		const float x = ( int( j ) - 1 ) * ( .52f + .09f * tuft.unit( 1 ) );
		const float shoulder = j == 1 ? 1.f : .52f + .43f * tuft.unit( 2 );
		const float span = ( 10.f + 5.f * tuft.unit( 3 ) ) * ( clipped ? .76f : 1.f );
		const V3 bed = centre + x * half * along;
		const V3 crown = bed + span * ( .33f + .11f * tuft.unit( 4 ) ) * out +
						 shoulder * scale * ( 4.1f + 2.25f * tuft.unit( 5 ) ) * up;
		const auto k = point( bed, up - .9f * out, stem * .25f, dry );
		point( crown, up + .3f * out + x * along, stem * ( .59f + .55f * tuft.unit( 6 ) ), dry );
		point( bed + out * span, up + .65f * out, stem * .44f, dry );
		if ( !prior )
			mesh.indices.insert( mesh.indices.end(), { start, k, k + 1, start, k + 1, k + 2 } );
		else
			for ( unsigned t = 0; t < 2; ++t ) {
				const auto a = prior + t, b = k + t;
				mesh.indices.insert( mesh.indices.end(), { a, b, b + 1, a, b + 1, a + 1 } );
			}
		prior = k;
		// Each swept fold resolves a narrow group of blades. Keep the
		// dry, broken tips low in the grass, and vary live blade lodging
		// with the same local season used by the adjacent path verges.
		const unsigned folds = close ? ( clipped && j != 1 ? 1 : 2 ) : 1;
		for ( unsigned i = 0; i < folds; ++i ) {
			const auto leaf = tuft.part( 0x200 + i );
			const bool spent = i && leaf.pick( 1, 3 ) == 0;
			const float sign = i ? -sweep : sweep;
			const float upright = spent ? .31f : lift( s, leaf.word( 2 ), false );
			const float h = ( 7.6f + 5.8f * leaf.unit( 3 ) ) * scale * shoulder;
			const float width = .83f + .68f * leaf.unit( 4 );
			const V3 drift =
				sign * ( 5.f + 6.f * leaf.unit( 5 ) ) * along + ( 1.f + 4.f * leaf.unit( 6 ) ) * out;
			const V3 ray = drift + h * upright * up;
			const V3 side = simd_normalize( simd_cross( up, ray ) );
			const V3 ridge = simd_normalize( simd_cross( ray, side ) );
			const V3 mid = crown + .53f * ray + up * ( .8f + .18f * h );
			const V3 tone = ( spent ? gold : olive ) * ( .79f + .56f * leaf.unit( 7 ) );
			const auto a = point( crown, -ray, stem * .41f, green );
			point( mid + width * side, side + .52f * up, tone * .72f, green );
			point( mid + .72f * width * ridge, ridge, tone * 1.53f, green );
			point( mid - width * side, .45f * up - side, tone, green );
			const bool cut = clipped && !i;
			for ( unsigned t = 0; t < 3; ++t ) {
				const auto b = a + 1 + t, c = a + 1 + ( t + 1 ) % 3;
				mesh.indices.insert( mesh.indices.end(), { a, c, b } );
			}
			if ( cut ) {
				// A staggered bevel on the shortened handful. Some later
				// regrowth still carries its full point beside the cut.
				const V3 bevel = .52f * width * side;
				const V3 straw = .68f * tone + .72f * gold;
				point( crown + ray + bevel, ray + up, straw * 1.37f, green );
				point( crown + ( .8f + .16f * leaf.unit( 8 ) ) * ray - bevel, ray + up, straw, green );
				mesh.indices.insert( mesh.indices.end(),
									 { a + 1, a + 2, a + 4, a + 2, a + 3, a + 5, a + 2, a + 5, a + 4, a + 3,
									   a + 1, a + 4, a + 3, a + 4, a + 5 } );
			} else {
				point( crown + ray, ray, tone * ( spent ? 1.18f : 1.83f ), green );
				mesh.indices.insert( mesh.indices.end(),
									 { a + 1, a + 2, a + 4, a + 2, a + 3, a + 4, a + 3, a + 1, a + 4 } );
			}
		}
	}
	const auto tip = point( centre + along * half + out * 4.8f, up + .48f * along, stem * .59f, dry );
	mesh.indices.insert( mesh.indices.end(), { prior, tip, prior + 1, prior + 1, tip, prior + 2 } );
}

// Bounds are those of the ledger's widest projecting trim. Keep the
// transverse transfer at mid-side clear and leave a gap at each corner.
template <class Surface>
void ledgerEdge( Mesh& mesh, V3 foot, V3 front, bool clipped, bool close, const Variation& site,
				 Surface surface, const Date& date = story ) {
	const V3 across{ front.y, -front.x, 0 };
	const float trim = clipped ? .74f : 1.f;
	const float hand = site.pick( 1, 2 ) ? 1.f : -1.f;
	const V3 toe = foot + front * 128.75f + across * ( 42 * site.unit( 2 ) - 21 );
	fringe( mesh, toe, front, ( 26 + 16 * site.unit( 3 ) ) * trim, clipped, close, site.part( 11 ), date,
			surface );
	const unsigned flanks = clipped || site.pick( 4, 4 ) == 0 ? 1 : 2;
	for ( unsigned j = 0; j < flanks; ++j ) {
		const auto row = site.part( 12 + j );
		const V3 out = ( j ? -hand : hand ) * across;
		const float run = ( j && row.pick( 15, 3 ) ? -1.f : 1.f ) * ( 72.f + 4.f * row.unit( 16 ) );
		fringe( mesh, foot + 71.25f * out + run * front, out, ( 20 + 12 * row.unit( 17 ) ) * trim, clipped,
				close, row, date, surface );
	}
}
} // namespace sward
} // namespace orra::planting
