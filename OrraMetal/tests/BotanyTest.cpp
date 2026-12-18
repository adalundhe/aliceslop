// Run from the project root with the standard City.o under the project lock.
#include "Game/City/City.hpp"
#include "Game/Characters/Garments/Fittings.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Game/City/WorldVariation.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace orra;

namespace {
// Inspect the indexed mesh delivered by the real streamer. Stalks and
// containers have a separate finish. Collect only the folded green tissue
// and tepals, without using the generator to calculate expected positions.
using Point = std::array<float, 3>;
struct Plants {
	Mesh mesh;
	std::set<Point> heads, roses;

	// The street litter uses folded organs. Vale's display has independent
	// Blender topology and split normals, checked on the delivered faces below.
	enum class Bed { All, Gutter };
	void take( const Mesh& m, V3 offset, Bed bed = Bed::All ) {
		std::vector<int> index( m.vertices.size(), -1 );
		std::map<Point, int> shared;
		// In early June the same ten sepal faces are spread around
		// three rooted follicles. Reject old open winter flowers here.
		const V3 throat{ .116f, .197f, .041f }, open{ .52f, .31f, .063f };
		std::map<Point, int> fans;
		std::map<Point, std::map<uint32_t, unsigned>> follicles;
		for ( auto i : m.indices ) {
			const auto& v = m.vertices.at( i );
			if ( v.p.w != 40 )
				continue;
			assert( !simd_equal( v.c.xyz, open ) );
			const V3 p = v.p.xyz + offset;
			if ( simd_equal( v.c.xyz, throat ) )
				++fans[{ p.x, p.y, p.z }];
			if ( v.n.w == .651f )
				++follicles[{ p.x, p.y, p.z }][i];
		}
		for ( auto [p, facets] : fans ) {
			assert( facets == 10 );
			const auto& attached = follicles.at( p );
			assert( attached.size() == 3 );
			for ( auto [i, count] : attached ) {
				const auto& root = m.vertices.at( i );
				const auto& tip = m.vertices.at( i + 4 );
				const auto length = simd_distance( root.p.xyz, tip.p.xyz );
				assert( count == 3 && tip.n.w == .651f && length > 3 && length < 5 );
				assert( tip.p.z > root.p.z && simd_dot( root.n.xyz, tip.n.xyz ) < -.999f );
			}
			roses.insert( p );
		}
		for ( size_t i = 0; i < m.vertices.size(); ++i ) {
			auto v = m.vertices[i];
			if ( v.p.w != 40 || v.n.w != .54f )
				continue;
			v.p.xyz += offset;
			if ( bed == Bed::Gutter )
				assert( v.p.z > -.1f && v.p.z < 2.f );
			index[i] = int( mesh.vertices.size() );
			mesh.vertices.push_back( v );
			++shared[{ v.p.x, v.p.y, v.p.z }];
		}
		for ( const auto& [p, n] : shared )
			if ( n >= 6 )
				heads.insert( p );
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			int a = index.at( m.indices[i] ), b = index.at( m.indices[i + 1] ),
				c = index.at( m.indices[i + 2] );
			if ( a < 0 && b < 0 && c < 0 )
				continue;
			assert( a >= 0 && b >= 0 && c >= 0 );
			mesh.indices.insert( mesh.indices.end(), { uint32_t( a ), uint32_t( b ), uint32_t( c ) } );
		}
	}

	bool complete() const {
		if ( mesh.vertices.empty() || mesh.vertices.size() > 2200 || mesh.indices.empty() ||
			 mesh.indices.size() % 3 || mesh.indices.size() > 11000 )
			return false;
		std::set<std::pair<uint32_t, uint32_t>> edges;
		for ( const auto& v : mesh.vertices )
			if ( !std::isfinite( simd_reduce_add( v.p + v.n + v.c + v.uv ) ) ||
				 std::abs( simd_length( v.n.xyz ) - 1.f ) > 1.e-4f || v.c.w || v.uv.w )
				return false;
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			auto a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
			const V3 p = mesh.vertices.at( a ).p.xyz, q = mesh.vertices.at( b ).p.xyz,
					 r = mesh.vertices.at( c ).p.xyz;
			if ( simd_length_squared( simd_cross( q - p, r - p ) ) < 1.e-8f || !edges.emplace( a, b ).second ||
				 !edges.emplace( b, c ).second || !edges.emplace( c, a ).second )
				return false;
		}
		for ( auto [a, b] : edges )
			if ( !edges.contains( { b, a } ) )
				return false;
		return true;
	}
};

// Across hard metal folds normals split. Weld coincident positions before
// checking the winding of every seam, including the two bottom surfaces.
bool sealed( const Mesh& m, float x, bool omitFloor = false ) {
	std::set<std::pair<Point, Point>> edges;
	bool foot = false, lining = false, lip = false;
	const V2 centre{ x, -492 };
	auto inside = [&]( const Vertex& v ) {
		return v.p.w == 44 && v.p.z >= 77 && v.p.z <= 110 && simd_distance( v.p.xy, centre ) < 15.01f;
	};
	for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
		const auto& a = m.vertices.at( m.indices[i] );
		if ( !inside( a ) )
			continue;
		const auto& b = m.vertices.at( m.indices[i + 1] );
		const auto& c = m.vertices.at( m.indices[i + 2] );
		if ( !inside( b ) || !inside( c ) )
			return false;
		const V3 n = simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz );
		if ( omitFloor && a.p.z == 78.5f && b.p.z == 78.5f && c.p.z == 78.5f )
			continue;
		foot |= a.p.z == 77 && b.p.z == 77 && c.p.z == 77 && n.z < 0;
		lining |= c.p.z == 78.5f && simd_dot( n.xy, c.p.xy - centre ) < 0;
		lip |= a.p.z >= 98 && n.z > 0;
		for ( int j = 0; j < 3; ++j ) {
			const auto& v = m.vertices.at( m.indices[i + j] );
			const auto& w = m.vertices.at( m.indices[i + ( j + 1 ) % 3] );
			if ( simd_dot( n, v.n.xyz ) <= 0 || v.c.w || v.uv.w ||
				 !edges.emplace( Point{ v.p.x, v.p.y, v.p.z }, Point{ w.p.x, w.p.y, w.p.z } ).second )
				return false;
		}
	}
	for ( const auto& [a, b] : edges )
		if ( !edges.contains( { b, a } ) )
			return false;
	return foot && lining && lip;
}

// Work from rendered triangles, including the back of each tepal. A corner
// can split at material or shading boundaries. Weld by exact delivered position.
struct Display {
	using Face = std::array<Vertex, 3>;
	std::vector<Face> faces;
	void take( const Mesh& m, float x, int turn, bool mirrored ) {
		const float angle = turn * ( 3.141592654f / 30.f );
		const float c = std::cos( angle ), s = std::sin( angle );
		auto inside = [&]( const Vertex& v ) {
			// Exclude the stock metal window bars and the plain shop fascia.
			return ( ( v.p.w == 40 && v.n.w != .58f ) || ( v.p.w == 44 && v.n.w != .34f ) ) &&
				   std::abs( v.p.x - x ) < 41 && v.p.y > -526 && v.p.y < -462 && v.p.z >= 77 && v.p.z < 180;
		};
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			if ( !inside( m.vertices.at( m.indices[i] ) ) )
				continue;
			auto& f = faces.emplace_back();
			for ( size_t j = 0; j < 3; ++j ) {
				auto& v = f[j];
				v = m.vertices.at( m.indices[i + j] );
				assert( inside( v ) );
				const V3 d = v.p.xyz - V3{ x, -492, 77 };
				const float flip = mirrored ? -1.f : 1.f;
				v.p.xyz = V3{ flip * ( c * d.x + s * d.y ), c * d.y - s * d.x, d.z };
				const V3 n = v.n.xyz;
				v.n.xyz = V3{ flip * ( c * n.x + s * n.y ), c * n.y - s * n.x, n.z };
			}
			if ( mirrored )
				std::swap( f[1], f[2] );
		}
	}
	bool closed() const {
		std::set<std::pair<Point, Point>> edges;
		for ( const auto& f : faces ) {
			const V3 n = simd_cross( f[1].p.xyz - f[0].p.xyz, f[2].p.xyz - f[0].p.xyz );
			if ( simd_length_squared( n ) < 1.e-8f )
				return false;
			for ( size_t j = 0; j < 3; ++j ) {
				const auto& v = f[j];
				const auto& w = f[( j + 1 ) % 3];
				if ( !std::isfinite( simd_reduce_add( v.p + v.n + v.c + v.uv ) ) ||
					 std::abs( simd_length( v.n.xyz ) - 1.f ) > 1.e-4f || v.c.w || v.uv.w || v.n.w <= 0 ||
					 v.n.w >= 1 || simd_reduce_min( v.c.xyz ) <= 0 || simd_reduce_max( v.c.xyz ) > 1 ||
					 !edges.emplace( Point{ v.p.x, v.p.y, v.p.z }, Point{ w.p.x, w.p.y, w.p.z } ).second )
					return false;
			}
		}
		for ( const auto& [a, b] : edges )
			if ( !edges.contains( { b, a } ) )
				return false;
		return !edges.empty();
	}
	// Verify the actual mouth in six directions and the roots at the calyx.
	// Baked visibility scales every colour channel together. Use its hue ratio.
	bool trumpet( int lod, V3 root, V3 aim, float phase, float size, bool pink, bool removed ) const {
		const V3 axis = simd_normalize( aim );
		const V3 u = simd_normalize( simd_cross( axis, V3{ 0, 0, 1 } ) ), w = simd_cross( axis, u );
		std::set<Point> roots;
		unsigned tips = 0, pollen = 0;
		for ( const auto& f : faces ) {
			for ( const auto& v : f ) {
				if ( v.p.w != 40 )
					continue;
				const V3 q = ( v.p.xyz - root ) / size;
				const float z = simd_dot( q, axis ), r = simd_length( q - axis * z );
				if ( std::abs( z ) < .01f && ( lod ? r < .01f : r > .115f && r < .142f && v.n.w == .4f ) )
					roots.insert( { v.p.x, v.p.y, v.p.z } );
				if ( r < 3.5f && z > 7 && z < 14 && ( v.n.w == .66f || v.n.w == .63f ) )
					++pollen;
				if ( r < 7 || r > 10.25f || z < 9.5f || z > 13 ||
					 ( pink ? v.c.x < 1.65f * v.c.y : v.c.y < .71f * v.c.x ) )
					continue;
				const float a = std::atan2( simd_dot( q, w ), simd_dot( q, u ) ) - phase;
				const int sector = int( std::round( a * ( 3.f / 3.141592654f ) ) );
				tips |= 1u << ( ( sector + 6 ) % 6 );
			}
		}
		if ( removed )
			return roots.empty() && !pollen;
		return roots.size() == ( lod ? 1u : 6u ) && tips == 63 && pollen == ( lod ? 24u : 144u );
	}
	bool flowers( int lod, unsigned absent ) const {
		return trumpet( lod, V3{ -18.3f, 3.3f, 49.8f }, V3{ -.59f, .83f, .089f }, .13f, 1.02f, true,
						absent & 2u ) &&
			   trumpet( lod, V3{ 1.51f, 1.46f, 67.6f }, V3{ .11f, .897f, .749f }, -.43f, 1.09f, false,
						false ) &&
			   trumpet( lod, V3{ 16.68f, 3.19f, 54.15f }, V3{ .659f, .774f, -.135f }, .78f, 1.f, false,
						absent & 4u );
	}
	static constexpr unsigned cost[2][9] = { { 1694, 630, 630, 100, 180, 24, 24, 44, 44 },
											 { 154, 68, 68, 16, 36, 8, 8, 8, 8 } };
	bool complete( int lod, unsigned absent ) const {
		size_t expected = 0;
		for ( unsigned id = 0; id < 9; ++id )
			if ( !( absent & ( 1u << id ) ) )
				expected += cost[lod][id];
		if ( faces.size() != expected )
			return false;
		const V3 lower = lod ? V3{ -11.4533f, 9.3037f, 34.62f } : V3{ -10.5f, 7, 34.62f };
		const V3 upper = lod ? V3{ 9.4417f, -6.0385f, 64 } : V3{ 11.1f, -10.2f, 64 };
		unsigned present = 0, pearls = 0;
		for ( const auto& f : faces )
			for ( const auto& v : f ) {
				if ( v.p.w != 40 )
					continue;
				if ( v.p.x < -17 && v.p.z > 69 )
					present |= 1u << 3;
				if ( v.p.x > 23 && v.p.z < 6 && v.c.y > v.c.x )
					present |= 1u << 4;
				if ( simd_distance( v.p.xyz, lower ) < .01f )
					present |= 1u << 5;
				if ( simd_distance( v.p.xyz, upper ) < .01f )
					present |= 1u << 6;
				if ( v.p.y > 11 && v.p.z < 15 && v.n.w == .45f && v.c.x > v.c.y * 5.f )
					present |= 1u << ( v.p.x < 0 ? 7 : 8 );
				pearls += v.n.w == .23f;
			}
		return present == ( 0x1f8u & ~absent ) && pearls == ( lod ? 0u : 144u ) && closed() &&
			   flowers( lod, absent );
	}
};

// Exercise every optional group even if the six current addresses do not
// happen to lose it. An intact, independently closed core is mandatory.
struct Bundle {
	Display parts[9];
	explicit Bundle( int lod ) {
		using namespace resources::Fittings;
		const auto& src = foundry::library().lookup( lod ? BouquetStreet : BouquetNear );
		for ( size_t i = 0; i < src.indices.size(); i += 3 ) {
			const auto& a = src.vertices.at( src.indices.at( i ) );
			const auto tag = unsigned( a.uv.z );
			assert( tag <= 8 && a.uv.z == float( tag ) );
			auto& face = parts[tag].faces.emplace_back();
			for ( size_t j = 0; j < 3; ++j ) {
				face[j] = src.vertices.at( src.indices.at( i + j ) );
				assert( face[j].uv.z == a.uv.z && !face[j].c.w && ( !tag || face[j].p.w == 40 ) );
			}
		}
		for ( unsigned k = 0; k < 9; ++k )
			assert( parts[k].faces.size() == Display::cost[lod][k] && parts[k].closed() );
		assert( parts[0].complete( lod, 0x1feu ) );
		for ( unsigned k = 0; k < 9; ++k ) {
			const unsigned mask = k ? 1u << k : 0;
			assert( without( mask ).complete( lod, mask ) );
		}
	}
	Display without( unsigned mask ) const {
		Display d;
		for ( unsigned i = 0; i < 9; ++i )
			if ( !( mask & ( 1u << i ) ) ) {
				const auto& p = parts[i].faces;
				d.faces.insert( d.faces.end(), p.begin(), p.end() );
			}
		return d;
	}
};

void display( const Mesh& m, int lod ) {
	constexpr float positions[]{ 1012, 1096, 1180, 1364, 1448, 1532 };
	if ( lod == 2 ) {
		for ( float x : positions ) {
			Display far;
			far.take( m, x, 0, false );
			assert( far.faces.empty() );
		}
		return;
	}
	const Bundle bundle( lod );
	unsigned lost = 0, blooms = 18, mirrored = 0;
	for ( int j = 0; j < 6; ++j ) {
		const auto address = environment::Address::local( V3{}, V3{ positions[j], -492, 77 } );
		const auto v = Variation::at( resources::Fittings::BouquetNear.uuid, StaticTile::source.data.seed,
									  address.owner, address.key );
		const auto missing = environment::Upkeep::existing( v ).lost;
		const bool reflect = environment::Stock::choose( v ).mirrored;
		assert( missing <= 8 );
		const unsigned mask = missing ? 1u << missing : 0;
		lost += missing != 0;
		mirrored += reflect;
		blooms -= missing == 1 || missing == 2;
		Display item;
		item.take( m, positions[j], j % 3 - 1, reflect );
		assert( sealed( m, positions[j] ) && item.complete( lod, mask ) );
		const Display expected = bundle.without( mask );
		assert( expected.faces.size() == item.faces.size() );
		// Reversal and yaw must leave the actual indexed positions and
		// normals in source order, even beside the omitted index range.
		for ( size_t i = 0; i < item.faces.size(); ++i )
			for ( size_t k = 0; k < 3; ++k ) {
				const auto& a = item.faces[i][k];
				const auto& b = expected.faces[i][k];
				assert( a.p.w == b.p.w && a.n.w == b.n.w );
				assert( simd_distance( a.p.xyz, b.p.xyz ) < .001f &&
						simd_distance( a.n.xyz, b.n.xyz ) < .0001f );
			}
		if ( j )
			continue;
		assert( !sealed( m, positions[j], true ) );
		Display stripped = item;
		item.faces.pop_back();
		assert( !item.closed() );
		// Removing all pollen leaves closed shells. The flower check must
		// still reject the stripped display even if its triangle budget passes.
		std::erase_if( stripped.faces, []( const Display::Face& f ) {
			return f[0].p.w == 40 && ( f[0].n.w == .63f || f[0].n.w == .66f );
		} );
		assert( stripped.closed() && !stripped.flowers( lod, mask ) && !stripped.complete( lod, mask ) );
	}
	printf( "Vale, level %d, 6 vessels, %u reversed, %u omitted parts, %u trumpets\n", lod, mirrored, lost,
			blooms );
}

// Require a continuous path from each root through a compact, rendered
// shelf into a deep kerb. A bridge girder cannot provide this support.
bool seated( const Mesh& m, const Plants& plants, std::span<const City::Boundary> bounds ) {
	unsigned shelves = 0;
	for ( const auto& b : bounds ) {
		if ( b.matter != City::Matter::Stone || b.half.x > 20 || b.half.y > 20 )
			continue;
		unsigned roots = 0;
		for ( const auto& v : plants.mesh.vertices )
			if ( v.p.z == -61 && simd_all( simd_abs( v.p.xyz - b.centre ) < b.half ) )
				++roots;
		if ( !roots )
			continue;
		const V3 lo = b.centre - b.half, hi = b.centre + b.half;
		if ( roots != 9 || hi.z <= -57 || hi.z >= -54 || hi.x >= 2260 || ( hi.x > 1000 && hi.y > 1780 ) )
			return false;
		bool bank = false, soil = false;
		for ( const auto& wall : bounds )
			if ( wall.matter == City::Matter::Stone && wall.half.z > 100 &&
				 simd_all( simd_abs( wall.centre - b.centre ) < wall.half + b.half ) )
				bank = true;
		for ( const auto& v : m.vertices )
			if ( v.p.w == 40 && v.n.z > .999f && v.p.z == hi.z && simd_all( v.p.xy >= lo.xy ) &&
				 simd_all( v.p.xy <= hi.xy ) )
				soil = true;
		if ( !bank || !soil )
			return false;
		++shelves;
	}
	return shelves == 11;
}

Plants parcel( int x, int y, int lod ) {
	City city;
	Plants plants;
	const V3 base{ City::block * x, City::block * y, 0 };
	const V3 centre = base + V3{ ( .5f + ( x > 0 ? -lod : lod ) ) * City::block, City::block / 2.f, 0 };
	bool found = false;
	city.stream( centre, [&]( const City::Parcel& p, const Mesh& m ) {
		if ( p.x != x || p.y != y )
			return;
		assert( !found && p.lod == lod );
		found = true;
		if ( lod < 2 && x == 0 && y == 0 ) {
			Plants sweepings;
			sweepings.take( m, p.origin - base, Plants::Bed::Gutter );
			assert( sweepings.complete() && sweepings.heads.empty() );
			// Each bank has two six-leaf inlets and two eight-leaf drifts.
			const auto& gutter = sweepings.mesh;
			assert( gutter.vertices.size() == 560 && gutter.indices.size() == 2688 );
			unsigned north = 0;
			for ( const auto& v : gutter.vertices )
				north += v.p.y > 0;
			assert( north == 280 );
			sweepings.mesh.indices.resize( sweepings.mesh.indices.size() - 3 );
			assert( !sweepings.complete() );
		} else
			plants.take( m, p.origin - base );
		if ( x == 0 && y == 0 )
			display( m, lod );
		if ( lod < 2 && City::hasBasin( x, y ) ) {
			const auto bounds = city.boundaries( p );
			assert( seated( m, plants, bounds ) );
			assert( !seated( m, plants, {} ) );
		}
	} );
	assert( found );
	if ( lod == 0 && City::hasBasin( x, y ) ) {
		const V3 from = base + V3{ 2500, 1500, 0 }, to = base + V3{ 2500, 3460, 0 };
		assert( simd_all( city.collide( from, to, 28 ) == to ) && city.canStand( base + V3{ 2500, 2535, 0 } ) );
	}
	return plants;
}

Plants nearAndFar( int x, int y ) {
	auto near = parcel( x, y, 0 ), far = parcel( x, y, 1 );
	assert( near.complete() && far.complete() && !near.heads.empty() && near.heads == far.heads );
	assert( parcel( x, y, 2 ).mesh.vertices.empty() );
	if ( City::landUse( x, y ) == City::Use::Cemetery ) {
		assert( !far.roses.empty() && near.roses.size() == far.roses.size() * 3 );
		for ( const auto& centre : far.roses ) {
			assert( near.roses.contains( centre ) );
			unsigned onBed = 0;
			for ( const auto& p : near.roses ) {
				assert( p[2] >= 49.f && p[2] <= 55.f );
				if ( std::abs( p[0] - centre[0] ) <= 42.f && std::abs( p[1] - centre[1] ) < 70.f )
					++onBed;
			}
			assert( onBed == 3 );
		}
	}
	printf( "Parcel %d %d, %zu flower centres, %zu/%zu near/far organ vertices\n", x, y, near.heads.size(),
			near.mesh.vertices.size(), far.mesh.vertices.size() );
	return near;
}
} // namespace

int main() {
	for ( int lod : { 0, 1, 2 } )
		assert( parcel( 0, 0, lod ).mesh.vertices.empty() );
	auto banks = nearAndFar( 2, 0 );
	auto remote = nearAndFar( 199, 0 );
	assert( banks.heads != remote.heads );
	for ( const auto* patch : { &banks, &remote } ) {
		const auto reach = City::reach( patch == &banks ? 2 : 199, 0 );
		int roots = 0;
		for ( const auto& v : patch->mesh.vertices ) {
			assert( v.p.x < 2260 && v.p.z < 92 );
			if ( v.p.z == -61 ) {
				assert( ( reach.left > 0 && v.p.x == reach.west + 20 ) || v.p.y == 1770 );
				++roots;
			}
		}
		assert( roots == 11 * 9 );
	}
	auto garden = nearAndFar( -199, 3 );
	assert( garden.heads.size() >= 4 && garden.heads.size() <= 8 );
	for ( const auto& v : garden.mesh.vertices ) {
		float offset = std::abs( v.p.y - 2570 );
		assert( std::abs( std::remainder( v.p.x - 1120, 387.f ) ) < 70.5f );
		assert( std::min( std::abs( offset - 411 ), std::abs( offset - 885 ) ) < 128 );
		assert( v.p.z >= 30 && v.p.z < 64 );
	}
	assert( parcel( City::choirX, City::choirY, 0 ).mesh.vertices.empty() );
	assert( !Plants{}.complete() );
}
