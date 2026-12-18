#pragma once
#include "Game/City/StaticTile.hpp"
#include "Game/City/Phenology.hpp"
#include "Resources/Generated/Yew.hpp"
#include <algorithm>
#include <array>
#include <optional>

namespace orra::yew {

// Root address, authored stock and four movable outer buds. Irish yew
// remains the default planting for new and existing churchyards.
struct Tree {
	V3 world;
	StaticTile tile;
	const Resource<resources::Yew::Data>* base = &resources::Yew::Churchyard;
	bool plane() const { return base == &resources::Yew::StreetPlane; }
	static std::optional<Tree> avenue( V3 parcel, const auto& court ) {
		if ( !court.side )
			return {};
		const V3 foot = parcel + court.centre();
		const Tree tree{ foot, StaticTile::at( foot.xy ), &resources::Yew::StreetPlane };
		if ( tree.traits().pick( 0x504954, 4 ) == 0 )
			return {};
		return tree;
	}
	static V3 foot( float side, float row ) { return { 2500 + side * 1510, 2570 + row * 1138, 0 }; }
	static Tree at( V3 world ) { return { world, StaticTile::at( world.xy ) }; }

	// Root ownership survives a page replacement. Use centimetres within
	// the square as a subkey so neighbours in the same square remain distinct.
	uint64_t rootKey() const {
		const V2 cm = world.xy - tile.lowCm();
		return ( uint64_t( std::lround( cm.x * 10 ) ) << 32 ) | uint32_t( std::lround( cm.y * 10 ) );
	}
	Variation traits() const {
		return Variation::at( base->uuid, StaticTile::source.data.seed, tile.index(), rootKey() );
	}
	struct Habit {
		float flexibility;
		static Habit choose( const Variation& v ) { return { .79f + .21f * v.unit( 0x7101 ) }; }
	};
	struct Winter {
		unsigned wornLeader;
		float bronze;
		static Winter prior( const Variation& v ) { return { v.pick( 0x7102, 4 ), v.unit( 0x7103 ) }; }
	};
	V3 tipColour( unsigned k ) const {
		const auto state = Winter::prior( traits() );
		const float bronze = k == state.wornLeader ? state.bronze : 0.f;
		return leaf * V3{ 1 + 1.85f * bronze, 1 - .19f * bronze, 1 - .35f * bronze };
	}

private:
	float variation( uint32_t feature ) const { return traits().unit( feature ); }
	struct Bough {
		V3 radial, elbow, top;
	};
	Bough bough( unsigned i ) const {
		const float a = variation( 0 ) * 6.2831853f + .78539816f * i + .2f * variation( 10 + i );
		const V3 radial{ cosf( a ), sinf( a ), 0 };
		const V3 elbow = radial * ( 30 + 5 * variation( 20 + i ) ) + V3{ 0, 0, 207 };
		const float h = 584 + 161 * variation( 30 + i ) + ( i % 3 == 1 ? 47 : 0 );
		return { radial, elbow, radial * ( 65 + 27 * variation( 40 + i ) ) + V3{ 0, 0, h } };
	}
	static constexpr V3 heart{ .015f, .034f, .023f }, leaf{ .032f, .064f, .037f };
	static constexpr V3 bark{ .106f, .048f, .031f };

	// Tapered volumes with two irregular rings. The bases of shoots nest
	// inside their parent wood. Crease the margins of the green sprays by
	// alternating radial reach and tint, leaving real gaps between forks.
	template <class Paint>
	static void shoot( Mesh& out, Paint paint, V3 base, V3 tip, float radius, float width, V3 colour, int count,
					   bool wood = false ) {
		const V3 axis = simd_normalize( tip - base );
		const V3 u =
			simd_normalize( simd_cross( axis, std::abs( axis.z ) > .8f ? V3{ 1, 0, 0 } : V3{ 0, 0, 1 } ) );
		const V3 v = simd_cross( axis, u );
		const auto start = uint32_t( out.vertices.size() );
		out.vertices.push_back( paint( base, -axis, colour * .65f, wood ) );
		for ( int ring = 0; ring < 2; ++ring ) {
			const float f = wood ? ( ring ? .91f : .04f ) : ( ring ? .73f : .24f );
			for ( int i = 0; i < count; ++i ) {
				const float a = 6.2831853f * i / count;
				const V3 d = u * cosf( a ) + v * sinf( a );
				const float ridge = ( i & 1 ) ? .76f : 1.f;
				const float t = f + ( wood ? 0.f : ( ridge - .87f ) * .32f );
				V3 p = base + ( tip - base ) * t +
					   ( d + u * ( ( width - 1 ) * simd_dot( d, u ) ) ) *
						   ( radius * ridge * ( ring ? .69f : 1.f ) );
				if ( wood && !ring )
					p.z = base.z;
				const V3 n = simd_normalize( d + axis * ( ring ? .32f : -.13f ) );
				out.vertices.push_back( paint( p, n, colour * ( ridge * ( ring ? 1.19f : .92f ) ), wood ) );
			}
		}
		out.vertices.push_back( paint( tip, axis, colour * ( wood ? 1.f : 1.61f ), wood ) );
		const uint32_t end = uint32_t( out.vertices.size() - 1 );
		for ( int i = 0; i < count; ++i ) {
			const uint32_t a = start + 1 + i, b = start + 1 + ( i + 1 ) % count;
			const uint32_t c = a + count, d = b + count;
			out.indices.insert( out.indices.end(), { start, b, a, a, b, c, b, d, c, c, d, end } );
		}
	}

public:
	struct Bud {
		V3 pivot, reach, across;
	};
#include "Game/City/Plane.inl"
	Bud bud( unsigned k ) const {
		if ( plane() )
			return planeBud( k );
		const Bough b = bough( 2 * k );
		const V3 pivot = b.elbow + .79f * ( b.top - b.elbow ) + 13.f * b.radial;
		return { pivot,
				 b.radial * 32.f + V3{ 0, 0, 57 + 17 * variation( 52 + k ) },
				 { -b.radial.y, b.radial.x, 0 } };
	}

	template <class Paint> void append( Mesh& out, bool near, Paint paint ) const {
		if ( plane() ) {
			appendPlane( out, near ? 0 : 1, paint );
			return;
		}
		const int n = near ? 8 : 5;
		// Deep vertical bark grooves and a visible split foot inside the
		// original 114 cm trunk contact. Lowest lateral forks clear the wall.
		shoot( out, paint, V3{}, V3{ 0, 0, 402 }, 46, 1, bark, near ? 14 : 8, true );
		const V3 high{ 17 * ( variation( 1 ) - .5f ), 21 * ( variation( 2 ) - .5f ),
					   806 + 48 * variation( 3 ) };
		shoot( out, paint, V3{ 0, 0, 186 }, high, 63, 1, heart, n );
		for ( unsigned i = 0; i < 8; ++i ) {
			const Bough b = bough( i );
			const V3 fork = b.elbow + .22f * ( b.top - b.elbow );
			shoot( out, paint, b.radial * 38.f, fork, 11, .91f, bark * ( .61f + .62f * variation( 60 + i ) ),
				   near ? 6 : 4, true );
			const V3 green = leaf * ( .71f + .47f * variation( 70 + i ) );
			shoot( out, paint, b.elbow, b.top, 43, .95f, green * .78f, n );
			const V3 tangent{ -b.radial.y, b.radial.x, 0 };
			// Short shoots break through the dark furrows on the sheltered foot.
			if ( near && i % 2 == 1 ) {
				const float h = 33 + 94 * variation( 80 + i );
				const V3 knot = b.radial * 35.f + V3{ 0, 0, h };
				const V3 end = b.radial * 52.f + V3{ 0, 0, h + 31 };
				shoot( out, paint, knot, end, 7, .78f, green, 6 );
				shoot( out, paint, knot, end + tangent * 15.f - V3{ 0, 0, 8 }, 5, .77f, green * 1.28f, 4 );
			}
			// Opposite pairs would read as repeated horizontal whorls.
			for ( unsigned j = 0; j < ( near ? 7u : 3u ); ++j ) {
				const unsigned key = 100 + 8 * i + j;
				const float t = .025f + ( ( 3 * j ) % 7 ) * .136f + .055f * variation( key );
				const V3 root = b.elbow + ( b.top - b.elbow ) * t;
				const V3 tip = root + b.radial * ( 39 + 13 * variation( 70 + key ) ) +
							   tangent * ( 41 * variation( 140 + key ) - 20 ) +
							   V3{ 0, 0, 53 + 44 * variation( 210 + key ) };
				shoot( out, paint, root, tip, 21, .8f, green, near ? 6 : 4 );
				if ( near ) {
					const V3 spur = root + .47f * ( tip - root );
					const V3 split = tip + tangent * ( j & 1 ? 21.f : -23.f ) - V3{ 0, 0, 19 };
					shoot( out, paint, spur, split, 10, .73f, green * 1.15f, 4 );
				}
			}
		}
		if ( !near )
			for ( unsigned k = 0; k < 4; ++k ) {
				const Bud b = bud( k );
				shoot( out, paint, b.pivot, b.pivot + b.reach, 13, .8f, tipColour( k ), 4 );
			}
	}
	// One mesh per near tree. All four groups share one index range.
	Mesh sprays( const planting::Date& date = planting::story ) const {
		if ( plane() )
			return planeSprays( date );
		Mesh out;
		for ( unsigned k = 0; k < 4; ++k ) {
			const auto paint = [k]( V3 p, V3 n, V3 c, bool ) {
				return Vertex{ simd_make_float4( p, 34.f ),
							   simd_make_float4( n, .58f ),
							   simd_make_float4( c, 0 ),
							   { 0, 0, 0, float( k + 1 ) } };
			};
			const Bud b = bud( k );
			const V3 green = tipColour( k ) * ( .86f + .29f * variation( 170 + k ) );
			shoot( out, paint, b.pivot, b.pivot + b.reach, 12, .73f, green, 6 );
			for ( int i = 0; i < 6; ++i ) {
				const V3 root = b.pivot + b.reach * ( .15f + .104f * i );
				const V3 tip = root + b.reach * .32f + b.across * ( i & 1 ? 14.f : -13.f );
				shoot( out, paint, root, tip, 5, .57f, green * 1.25f, 4 );
			}
		}
		return out;
	}
};
} // namespace orra::yew
