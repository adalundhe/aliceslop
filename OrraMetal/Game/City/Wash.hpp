#pragma once
#include "Game/City/Phenology.hpp"
#include "Game/City/WorldVariation.hpp"
#include <algorithm>
#include <array>

namespace orra::environment::wash {
// Parcel cm. Inner arris to channel invert, or a projecting wall foot
// to flat grade. The direction of fall comes from the two real corners.
struct Shoulder {
	V3 foot, out;
	bool quay;
	float left, right;
	float grade( float u, float d ) const {
		if ( quay )
			return foot.z;
		const float t = ( u + 46 ) / 92, q = d / 16;
		// A diagonal from (-46,0) to (46,16) splits the dressed stone.
		return foot.z + q * ( left - foot.z ) + std::min( t, q ) * ( right - left );
	}
};
using Run = Instance<resources::Phenology::Data, Shoulder, Variation, Upkeep>;

// All parts share one local plane on the compacted core. Its exposed
// limits meet the stone, leaving the parallel wash lane and grate clear.
template <class Surface> void append( Mesh& mesh, const Run& run, bool close, Surface surface ) {
	const auto& bed = run.state;
	const auto site = run.variant;
	const auto& state = run.mutation;
	if ( state.waterline > .81f && state.deposit < .31f )
		return;
	const bool scoured = state.waterline > .69f && state.deposit < .59f;
	const float flow = bed.quay ? ( site.pick( 1, 2 ) ? 1.f : -1.f ) : ( bed.right < bed.left ? 1.f : -1.f );
	const V3 out = bed.out, up{ 0, 0, 1 }, along{ out.y, -out.x, 0 };
	const float breadth = bed.quay ? 1.54f : 1.f;
	const float fall = bed.quay ? 0 : ( .5f * ( bed.left + bed.right ) - bed.foot.z ) / 16;
	const float spread = scoured ? .61f : 1.f;
	const float lift = .42f + .38f * state.deposit;
	const float slope = fall - .012f;
	const V3 normal = simd_normalize( up - slope * out );
	auto point = [&]( float u, float d, float z, V3 n, V3 c, float rough, bool organic = false ) {
		const V3 p = bed.foot + u * along + d * out + ( z - bed.foot.z ) * up;
		auto v = surface( p, simd_normalize( n ), c );
		v.uv.xy = .01f * v.p.xy;
		v.uv.w = organic ? -1 : -2;
		v.n.w = rough;
		const auto i = uint32_t( mesh.vertices.size() );
		mesh.vertices.push_back( v );
		return i;
	};
	auto crest = [&]( float d ) { return bed.foot.z + lift + slope * d; };
	const V3 dark{ .044f, .028f, .018f }, dust{ .115f, .087f, .054f };
	const V3 fine = dark + ( dust - dark ) * ( .37f + .44f * state.waterline );
	constexpr float station[]{ -44, -34, -27, -18, -11, 2, 14, 24, 33, 44 };
	const unsigned step = close ? 1 : 3;
	for ( unsigned i = 0; i < 10; i += step ) {
		const auto grit = site.part( 20 + i );
		const bool end = !i || i == 9;
		const float inset = ( scoured ? 2.f : 0.f ) + 4.f * grit.unit( 1 );
		const float x = station[i] + ( end ? ( i ? -inset : inset ) : 3 * grit.unit( 1 ) - 1.5f );
		const float t = x * flow;
		const float band = i >= 2 && i <= 7 ? 1.f : t < 0 ? .32f : .59f;
		const float width = ( 10.8f + 2.4f * grit.unit( 2 ) ) * band;
		const float db = ( .45f + .62f * grit.unit( 3 ) ) * breadth * spread;
		const float dc = width * breadth * spread;
		const float dd = dc + ( .99f + 1.25f * grit.unit( 4 ) ) * breadth * spread;
		const float d[]{ bed.quay ? -.11f : .02f, db, dc, dd };
		for ( unsigned j = 0; j < 4; ++j ) {
			const bool rim = end || j == 0 || j == 3;
			const float height = rim ? bed.grade( x, d[j] ) - .14f : crest( d[j] );
			const V3 n = normal + ( j < 2 ? -.48f : .4f ) * out + ( grit.unit( 5, j ) - .5f ) * .68f * along;
			const V3 tint = ( j < 2 ? dark : fine ) * ( .58f + .74f * grit.unit( 6, j ) );
			const auto b = point( x, d[j], height, n, tint, .917f );
			if ( i && j ) {
				const auto a = b - 5;
				mesh.indices.insert( mesh.indices.end(), { a, b - 1, b, a, b, b - 4 } );
			}
		}
	}
	if ( !close )
		return;

	const auto season = planting::season( site, *run.base );
	// Old pressed leaf lobes survive the summer in some sheltered cuts.
	// A late flush of fresher debris and winter fruit scales are distinct.
	const float winter = 1 - season.planeFlush;
	const bool blade =
		!scoured && site.unit( 4 ) < .13f + .37f * state.deposit + .48f * season.planeLoss + .12f * winter;
	if ( blade ) {
		const auto stock = site.part( 60 );
		const float skew = stock.unit( 1 ) - .5f;
		const float fold = stock.pick( 2, 2 ) ? 1.f : -1.f;
		const V3 old{ .175f, .082f, .024f }, fresh{ .316f, .141f, .026f };
		const V3 hue = ( old + ( fresh - old ) * season.planeLoss ) * ( .76f + .35f * stock.unit( 3 ) );
		// A crushed central rib with a stem still in the fines. The
		// zig-zag margin carries unequal teeth and a cropped outer lobe.
		constexpr V2 edge[]{ { -7, -.14f },	  { -3, -.48f },   { -2.2f, -3.2f }, { -.4f, -1.9f },
							 { 2.4f, -3.8f }, { 2.1f, -1.1f }, { 6.8f, 0 },		 { 2.5f, 1.04f },
							 { 2.8f, 2.62f }, { .2f, 1.95f },  { -2.5f, 3.72f }, { -3.31f, .48f },
							 { -7, .14f } };
		const float mid = 5.9f * breadth;
		const auto c = point( 0, mid, crest( mid ) - .055f, normal, hue * .61f, .756f, true );
		for ( unsigned i = 0; i < std::size( edge ); ++i ) {
			const V2 e = edge[i];
			const float x = ( e.x + skew * e.y ) * flow, d = mid + e.y * flow;
			const float curl = .21f + std::max( 0.f, fold * e.y ) * .21f + .22f * stock.unit( 4, i );
			const float raise = i == 0 ? .13f : i == 12 ? -.073f : curl;
			const auto n = normal - .09f * e.y * out * flow;
			point( x, d, crest( d ) + raise, n, hue * ( .70f + .76f * stock.unit( 5, i ) ), .756f, true );
		}
		for ( unsigned i = 0; i < std::size( edge ); ++i )
			mesh.indices.insert( mesh.indices.end(), { c, c + i + 1, c + 1 + ( i + 1 ) % 13 } );
	}

	// Each nick occupies its own interval. A slate or grit flake bites
	// below the core along one edge. Split husks curl over their rib.
	constexpr float slots[]{ -23, -17, -11, 11, 17, 23 };
	const auto anchor = site.pick( 83, unsigned( std::size( slots ) ) );
	const float loss = scoured ? .71f : .51f - .29f * state.deposit;
	for ( unsigned i = 0; i < std::size( slots ); ++i ) {
		const auto piece = site.part( 80 + i );
		if ( i != anchor && piece.unit( 1 ) < loss )
			continue;
		const bool husk = !scoured && piece.unit( 2 ) < .15f + .58f * winter;
		const float x = slots[i] + .98f * piece.unit( 3 ) - .49f;
		const float d = ( 3.4f + piece.unit( 4 ) * 4 ) * breadth * spread;
		const float length = ( husk ? 1.64f : .85f ) + .61f * piece.unit( 5 );
		const float width = ( husk ? .58f : .92f ) * spread;
		const V3 amber{ .267f, .148f, .048f }, shale{ .144f, .137f, .12f };
		const V3 tint = ( husk ? amber : shale ) * ( .46f + .78f * piece.unit( 6 ) );
		auto grit = [&]( float u, float v, float h, V3 n, float tone ) {
			const float y = d + v;
			return point( x + u, y, crest( y ) + h, n, tint * tone, husk ? .732f : .886f, husk );
		};
		const float skew = piece.unit( 7 ) * .77f - .39f;
		const float tip = husk ? .37f : -.06f;
		const auto a = grit( -length, -skew, -.09f, -along, .54f );
		grit( .11f, -width, .18f, normal - out, .76f );
		grit( length, skew, tip, normal + along, .83f );
		grit( -.12f, width, -.07f, normal + out, .59f );
		grit( .21f, -.12f, .58f + .42f * piece.unit( 8 ), normal, 1.27f );
		grit( .12f, -.05f, -.14f, -normal, .45f );
		for ( unsigned k = 0; k < 4; ++k ) {
			const auto b = a + k, c = a + ( k + 1 ) % 4;
			mesh.indices.insert( mesh.indices.end(), { b, c, a + 4, c, b, a + 5 } );
		}
	}
}
} // namespace orra::environment::wash
