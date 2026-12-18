#pragma once
#include "Game/City/Phenology.hpp"
#include "Game/City/WorldVariation.hpp"
#include <algorithm>
#include <array>
#include <cstddef>

namespace orra::environment::rhizome {
// Same planted shelf and planting date as the older fan. out points
// over water. The outer member of a pair can colonise the vacant span.
struct Shoot {
	V3 root, out;
	int wing;
	unsigned years;
};
using Colony = Instance<resources::Phenology::Data, Shoot, Variation, Upkeep>;

// One closed keel swept through a curved centreline, in parcel cm.
// Compute frames on the same curve at both levels, even for the two
// coarse sections. No resident blade state or per-frame work.
template <class VertexAt>
void append( Mesh& mesh, const Colony& plant, const graph::LeafYear::Outputs& s, bool close, VertexAt vertex ) {
	const auto& bed = plant.state;
	const auto site = plant.variant.part( 0x434c4f4eu );
	const auto& age = plant.mutation;
	const V3 up{ 0, 0, 1 }, out = bed.out, along{ -out.y, out.x, 0 };
	const float side = bed.wing ? float( bed.wing ) : site.pick( 1, 2 ) ? 1.f : -1.f;
	const V3 run = side * along;
	const auto at = [&]( float u, float d, float z ) { return bed.root + run * u + out * d + up * z; };
	auto put = [&]( V3 p, V3 n, V3 c, float finish ) {
		auto v = vertex( p, simd_normalize( n ), c );
		v.uv.xy = v.p.xy * .01f;
		v.uv.w = -1;
		v.n.w = finish;
		const auto id = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( v );
		return id;
	};
	const V3 bark{ .144f, .052f, .025f }, straw{ .251f, .139f, .038f };
	auto trace = [&]<std::size_t N>( const std::array<V3, N>& path, V3 span, V3 tint, float width, float turn,
									 float finish, float dry ) {
		constexpr bool node = N == 6, sheath = N == 4;
		auto prior = put( path[0], path[0] - path[1], bark * .49f, finish );
		const auto root = prior;
		for ( std::size_t i = 1; i + 1 < N; ++i ) {
			if ( !close && i != 2 && i != ( node ? 3u : 4u ) )
				continue;
			const float t = float( i ) / float( N - 1 );
			const V3 ray = simd_normalize( simd_normalize( path[i] - path[i - 1] ) +
										   simd_normalize( path[i + 1] - path[i] ) );
			const V3 face = simd_normalize( simd_cross( ray, span ) );
			const V3 across = simd_cross( face, ray );
			const float k = turn * ( t - .42f );
			const V3 normal = simd_normalize( face - k * across );
			const V3 axis = simd_cross( normal, ray );
			const float w = width * ( node	   ? ( i == 2 ? .81f : 1.f )
									  : sheath ? 1.f
									  : i == 1 ? .65f
									  : i == 5 ? .56f + .28f * dry
									  : i == 4 ? .85f
											   : 1.f );
			const float rise = node ? 1.15f : sheath ? .38f : .26f;
			const V3 p = path[i] - ( node ? .51f : .09f ) * w * normal;
			const float fraction = node ? 0.f : dry * t * t;
			const auto dye =
				( tint + ( straw - tint ) * fraction ) * ( node ? ( i == 2 ? .66f : 1.f ) : .48f + .66f * t );
			const auto a = put( p + w * axis, axis - .63f * normal, dye * .83f, finish );
			put( p + w * rise * normal, normal, dye * 1.28f, finish );
			put( p - w * axis, -axis - .41f * normal, dye * .63f, finish );
			for ( uint32_t j = 0; j < 3; ++j ) {
				const auto l = ( j + 1 ) % 3;
				if ( prior == root )
					mesh.indices.insert( mesh.indices.end(), { root, a + l, a + j } );
				else
					mesh.indices.insert( mesh.indices.end(),
										 { prior + j, prior + l, a + l, prior + j, a + l, a + j } );
			}
			prior = a;
		}
		const auto tail = put( path.back(), path.back() - path[N - 2], tint + ( straw - tint ) * dry, finish );
		for ( uint32_t j = 0; j < 3; ++j )
			mesh.indices.insert( mesh.indices.end(), { prior + j, prior + ( j + 1 ) % 3, tail } );
	};

	// A buried parent, dark constriction and thickened growing tip. Both
	// ends lie under the flat crown of the actual muddy apron (5–6 cm).
	const float exposure = 6.7f + 1.5f * age.waterline;
	const std::array<V3, 6> runner{ at( -10, .4f, 3.3f ),
									at( -6.5f, .12f, 6.3f ),
									at( -2, .52f, exposure - .64f ),
									at( 3.1f, .65f, exposure + .39f ),
									at( 7.9f, .24f, 6.8f ),
									at( 11.5f, .55f, 3.8f ) };
	trace( runner, -side * out, bark * ( .97f + .49f * site.unit( 2 ) ), 1.56f, .29f, .784f, 0 );

	// The south return has short gaps at bridge lights, fern pockets
	// and adjacent crowns. Only the perpendicular long bank has room
	// for a fully extended lateral leaf. Neither enters the bird lane.
	const float room = out.x > 0 ? 65.f + 15 * site.unit( 3 ) : 24.f;
	const float live = s.irisGrowth * ( 1 - s.irisLoss );
	const float reserve = std::min( 1.f, .2f * bed.years );
	const float strength = .55f * reserve + .45f * age.deposit;
	const unsigned count = !close ? 3u : 5u + ( bed.years > 2 ) + ( strength > .64f && !age.lost );
	const float vigour = 91 + 11 * strength + 8 * site.unit( 4 );
	const float reach = .36f + .64f * live;
	const V3 mature{ .071f, .151f, .055f }, newLeaf{ .136f, .233f, .056f };
	const V3 old{ .189f, .114f, .041f };
	for ( unsigned i = 0; i < count; ++i ) {
		const auto key = site.part( 20 + i );
		const bool folded = i == 1 || i == 3, drowned = i == 4;
		const float foot = 2.2f + 1.49f * i;
		const float shelf = .58f + .72f * key.unit( 1 );
		const float autumn = i == 3 ? 1.f : i == 1 ? .44f + .52f * age.waterline : .07f;
		const float dry = std::max( autumn, 1 - live );
		const float spread[] = { .47f, .98f, .22f, .74f, .81f, .54f, .36f };
		const float length[] = { 1.08f, .96f, .87f, .83f, .29f, 1.f, .73f };
		const float sense = i == 5 ? -1.f : 1.f;
		const float rest = 15.f + 13.f * key.unit( 2 );
		const float nominal = vigour * length[i] * ( .94f + .13f * key.unit( 3 ) );
		const float h = drowned ? nominal : rest + ( nominal - rest ) * live;
		const float radial = ( ( i == 1 || i == 4 ) ? 33.f : 13.f + 13.f * key.unit( 4 ) );
		const float depth = radial * ( drowned ? 1.f : reach ) + 2.3f * key.unit( 5 );
		const float u = ( i == 5 ? 17.f : room ) * spread[i] * ( .88f + .12f * key.unit( 6 ) );
		const float end = sense * u * ( drowned ? 1.f : reach );
		const float lift = folded ? .48f + .28f * key.unit( 7 ) : i == 0 ? .85f : 1.f;
		const float wet = 1.4f + age.waterline;
		auto p = [&]( float q, float d, float z ) {
			return at( foot + q * ( end - foot ), shelf + d * ( depth - shelf ), z );
		};
		const bool open = folded || drowned || !i;
		const float bow = open ? .28f + .11f * key.unit( 8 ) : .43f;
		const float hold = open ? .90f : .76f;
		const std::array<V3, 7> path{ at( foot, shelf, 3.2f ),
									  p( .03f, .08f, h * .29f ),
									  p( .11f, .24f, h * .61f ),
									  p( bow, .45f, h * hold ),
									  p( .58f, .68f, h * ( open ? 1.f : .89f ) ),
									  p( .84f, .87f, h * ( drowned ? .62f : .58f + .40f * lift ) ),
									  p( 1, 1, drowned ? wet : h * lift ) };
		const V3 green = mature + ( newLeaf - mature ) * ( i == 2 ? .93f : .24f * key.unit( 9 ) );
		const V3 tissue = drowned ? old * .63f : green + ( old - green ) * ( .74f * dry );
		// Keep the span oblique to the plane of the arc as it folds down.
		const V3 blade = run - sense * out * ( .44f + .73f * key.unit( 10 ) );
		trace( path, blade, tissue * ( .76f + .35f * key.unit( 11 ) ),
			   ( 1.48f + .51f * key.unit( 12 ) ) * ( drowned ? .73f : .73f + .27f * live ),
			   ( key.unit( 13 ) - .5f ) * 2.6f, drowned ? .838f : .696f, drowned ? .71f : dry );
	}
	if ( !close )
		return;

	// Two overlapping lengths of spent sheath, caught by the growing
	// point. One end remains pressed into the bank. Torn ends submerge.
	for ( unsigned i = 0; i < 2; ++i ) {
		const float u = i ? -6.f : 7.f;
		const float drift = ( i ? -1.f : 1.f ) * ( 7.f + 8.f * site.unit( 60, i ) );
		const float stem = 11 + 9 * site.unit( 61, i );
		const std::array<V3, 4> trail{
			at( u, .39f, 3.42f ), at( u + .38f * drift, 3.7f, stem ), at( u + .61f * drift, 14, 7.1f ),
			at( u + drift, 22 + 11 * site.unit( 62, i ), 1 + 1.8f * site.unit( 63, i ) ) };
		trace( trail, run, straw * ( .31f + .29f * site.unit( 64, i ) ), .94f + site.unit( 65, i ), 1.07f,
			   .759f, .57f );
	}
}
} // namespace orra::environment::rhizome
