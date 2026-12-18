#include "Game/City/YewWind.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace orra;
using namespace orra::yew;

namespace {
struct Site {
	int x, y;
	V3 origin() const { return { x * City::block, y * City::block, 0 }; }
	City::Forecourt court() const { return City::forecourt( x, y ); }
	auto plant() const { return Tree::avenue( origin(), court() ); }
};

Mesh timber( const Tree& t, int lod ) {
	Mesh m;
	t.appendPlane( m, lod, []( V3 p, V3 n, V3 c, bool wood ) {
		return Vertex{ simd_make_float4( p, wood ? 47.f : 40.f ),
					   simd_make_float4( n, wood ? .76f : .58f ),
					   simd_make_float4( c, 0 ),
					   {} };
	} );
	return m;
}

void quality( const Mesh& m, unsigned points, unsigned triangles ) {
	assert( m.vertices.size() == points && m.indices.size() == 3 * triangles );
	for ( const auto& v : m.vertices ) {
		assert( std::isfinite( simd_length( v.p ) ) && std::isfinite( simd_length( v.c ) ) && v.c.w == 0 );
		assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .001f && simd_length( v.p.xy ) < 300 );
	}
	for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
		auto point = [&]( size_t j ) { return V3( m.vertices.at( m.indices.at( i + j ) ).p.xyz ); };
		assert( simd_length( simd_cross( point( 1 ) - point( 0 ), point( 2 ) - point( 0 ) ) ) > .001f );
	}
}

void wind( const Tree& t ) {
	const auto m = t.sprays();
	quality( m, 260, 408 );
	Registry world;
	const Entity e = world.create();
	assert( world.attach<Crown>( e, Crown( t ) ) );
	const auto& site = world.get<Crown>( e )->site;
	assert( site.base == &resources::Yew::StreetPlane );
	assert( site.state.airAt.z > 770 && site.state.airAt.z < 1060 );
	assert( site.mutation.wornLeader == Tree::Winter::prior( t.traits() ).wornLeader );
	const auto request = e.send( Wind{} );
	weather::Sky sky{};
	sky.trial = true;
	const Context<weather::Sky> scene{ world, sky };
	for ( V3 air : { V3{}, V3{ 90, 0, 0 }, V3{ -90, 0, 0 }, V3{ 0, 90, 0 }, V3{ 0, -90, 0 } } ) {
		sky.airMps = air;
		const auto links = request.run( scene );
		assert( links );
		unsigned moved = 0, hinges = 0;
		for ( const auto& v : m.vertices ) {
			assert( v.p.w == 34 && v.uv.z == 0 && v.uv.w >= 1 && v.uv.w <= 4 );
			const unsigned k = unsigned( v.uv.w ) - 1;
			assert( v.uv.w == float( k + 1 ) );
			const V3 pivot = site.state.buds.at( k ).pivot, p = v.p.xyz;
			if ( simd_equal( pivot, p ) )
				hinges |= 1u << k;
			// Cover every axis and the full angle allowed by any admitted resource.
			const float arm = simd_distance( p, pivot ), margin = .25f * arm;
			assert( simd_length( p.xy ) + margin < 300 && p.z - margin > 590 && p.z + margin < 1250 );
			const V3 q = simd_mul( links.value()[k], simd_make_float4( p, 1 ) ).xyz;
			assert( std::abs( simd_distance( q, pivot ) - arm ) < .002f );
			assert( simd_distance( p, q ) <= arm * site.base->data.maxBendRadians + .002f );
			if ( simd_distance( p, q ) > 1 )
				moved |= 1u << k;
		}
		assert( hinges == 15 && moved == ( simd_length( air ) ? 15u : 0u ) );
	}
	sky.airMps.x = std::numeric_limits<float>::infinity();
	const auto invalid = request.run( scene );
	assert( !invalid && std::get<Wind::Error>( invalid.error() ) == Wind::Error::InvalidAir );
	assert( world.destroy( e ) );
	const auto stale = request.run( scene );
	assert( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale );
}

void geometry( const Site& s ) {
	const auto t = s.plant().value();
	assert( t.plane() && t.tile == StaticTile::at( t.world.xy ) );
	assert( !Tree::at( t.world ).plane() &&
			Crown( Tree::at( t.world ) ).site.base == &resources::Yew::Churchyard );
	constexpr unsigned vertices[]{ 1184, 428, 92, 92 }, faces[]{ 1744, 656, 124, 124 };
	for ( int lod = 0; lod < 4; ++lod ) {
		const auto m = timber( t, lod );
		quality( m, vertices[lod], faces[lod] );
		unsigned pivots = 0, roots = 0;
		float high = 0;
		for ( const auto& v : m.vertices ) {
			if ( v.p.z < 300 )
				assert( v.p.w == 47 && simd_length( v.p.xy ) <= 42.01f );
			if ( v.p.z <= 1 && simd_length( v.p.xy ) > 20 )
				++roots;
			if ( v.p.w == 40 ) {
				assert( v.p.z > 400 );
				high = std::max( high, v.p.z );
			} else
				for ( unsigned k = 0; k < 4; ++k )
					if ( simd_equal( v.p.xyz, t.bud( k ).pivot ) )
						pivots |= 1u << k;
		}
		assert( roots >= 4 && high > 970 && pivots == 15 );
	}
	wind( t );
}

// Match all the authored points in order, including the skyline with no
// optical record. Dropping a leader or painting it on a different material
// must fail even when the trunk collision shape remains present.
void compare( const Mesh& world, V3 offset, const Tree& tree, int lod ) {
	const auto expected = timber( tree, lod );
	size_t j = 0;
	for ( const auto& actual : world.vertices ) {
		const auto& v = expected.vertices.at( j );
		if ( v.p.w != actual.p.w || simd_distance( actual.p.xyz + offset, v.p.xyz ) > .11f ||
			 !simd_equal( v.c, actual.c ) )
			continue;
		assert( simd_distance( actual.n, v.n ) < .001f );
		if ( ++j == expected.vertices.size() )
			break;
	}
	assert( j == expected.vertices.size() );
}

void district( Site s ) {
	const auto f = s.court();
	const V3 base = s.origin(), local = f.centre(), foot = base + local;
	const auto tree = s.plant();
	City city;
	Registry world;
	Grove<unsigned> grove;
	unsigned uploads = 0;
	auto stream = [&]( int level, bool fresh ) {
		unsigned pages = 0;
		city.stream( base + V3{ 2500 + level * City::block, 2500, 0 }, [&]( const City::Parcel& p,
																			const Mesh& m ) {
			if ( p.x != s.x || p.y != s.y )
				return;
			assert( p.lod == level );
			++pages;
			if ( tree ) {
				compare( m, p.origin - foot, *tree, level );
				unsigned earth = 0;
				for ( const auto& v : m.vertices ) {
					const V3 q = v.p.xyz + p.origin - foot;
					if ( q.z > 0 && q.z <= 2 && simd_length( q.xy ) < 81 && ( v.uv.w == -1 || v.uv.w == -2 ) &&
						 v.n.w == .87f )
						++earth;
				}
				assert( earth == ( level < 2 ? 25u : 0u ) );
			}
			unsigned trunks = 0;
			for ( const auto& b : city.boundaries( p ) ) {
				if ( !simd_equal( b.centre, local + V3{ 0, 0, 200 } ) )
					continue;
				++trunks;
				assert( b.matter == City::Matter::Wood && simd_equal( b.half, V3{ 42, 42, 200 } ) );
				const auto source = timber( tree.value(), level );
				const auto rootIndices = 3 * ( level == 0 ? 128u : 56u );
				assert( level < 2 && b.opticalCount == source.indices.size() + rootIndices );
				for ( size_t i = 0; i < b.opticalCount; ++i ) {
					const auto& v = m.vertices.at( m.indices.at( b.opticalFirst + i ) );
					if ( i >= source.indices.size() ) {
						const V3 q = v.p.xyz + ( p.origin - foot );
						assert( v.p.w == 47 && v.uv.w == 0 && v.c.w == 0 );
						assert( q.z > 0 && q.z <= 24 && simd_length( q.xy ) < 65 );
						assert( q.z <= 2 || simd_reduce_max( simd_abs( q.xy ) ) < 42 );
						continue;
					}
					const auto& ref = source.vertices.at( source.indices.at( i ) );
					assert( simd_distance( v.p.xyz + p.origin - foot, ref.p.xyz ) < .11f && v.p.w == ref.p.w );
				}
			}
			assert( trunks == unsigned( tree && level < 2 ) );
		} );
		assert( pages == unsigned( fresh ) );
		grove.stream( world, city, [&]( const Tree& t ) {
			if ( simd_equal( t.world, foot ) ) {
				assert( tree && t.plane() && t.tile == tree->tile && t.rootKey() == tree->rootKey() );
				++uploads;
			}
			return unsigned( t.sprays().indices.size() );
		} );
		if ( level < 2 ) {
			const V3 lane = base + V3{ f.side < 0 ? 1650.f : 3350.f, local.y, 0 };
			const V3 run{ 0, 220, 0 };
			for ( float h : { 131.f, 170.f } ) {
				assert( simd_equal( city.travel( lane - run, lane + run, 28, h ), lane + run ) );
				const V3 start = foot + V3{ 145, 0, 0 }, end = foot + V3{ tree ? 70.f : 0.f, 0, 0 };
				assert( simd_equal( city.travel( start, foot, 28, h ), end ) );
				assert( city.room( foot, 28, h ) == !tree );
			}
		}
	};
	auto draw = [&]( bool prior, unsigned expected ) {
		grove.prepare( world, city, base, false );
		unsigned seen = 0;
		grove.submit( Visibility( matrix_identity_float4x4 ), true, true,
					  [&]( const Object& o, unsigned indices ) {
						  if ( !simd_equal( o.model.columns[3].xyz, local ) )
							  return;
						  assert( indices == 408 * 3 && o.joints.info.x == 4 && o.state.z == float( prior ) );
						  ++seen;
					  } );
		assert( seen == expected );
	};
	stream( 0, true );
	draw( false, unsigned( bool( tree ) ) );
	if ( !tree ) {
		assert( !uploads );
		return;
	}
	city.startWeather( 170 );
	draw( true, 1 );
	stream( 1, true );
	draw( false, 0 );
	stream( 0, false );
	draw( false, 1 );
	assert( uploads == 1 );
	stream( 2, true );
	stream( 3, true );
	Mesh sky;
	City::appendSkyline( sky, s.x, s.y );
	compare( sky, -foot, *tree, 3 );
	std::printf( "Street plane at (%d,%d) root (%g,%g) cm\n", s.x, s.y, double( foot.x ), double( foot.y ) );
}
} // namespace

int main() {
	static_assert( &resources::Yew::StreetPlane == resources::Yew::find( resources::Yew::StreetPlane.uuid ) );
	assert( !Site{}.plant() );
	unsigned corners = 0, worn = 0, count = 0;
	std::optional<Site> open;
	for ( int y = -10; y < 10; ++y )
		for ( int x = -10; x < 10; ++x ) {
			const Site s{ x, y };
			const auto f = s.court();
			if ( !f.side )
				continue;
			if ( const auto tree = s.plant() ) {
				const unsigned bit = 1u << ( 2 * ( f.side > 0 ) + ( f.end > 0 ) );
				if ( !( corners & bit ) && ( x < 0 || y < 0 ) && ( x > 0 || y > 0 ) ) {
					district( s );
					corners |= bit;
				}
				worn |= 1u << Tree::Winter::prior( tree->traits() ).wornLeader;
				if ( count++ < 32 )
					geometry( s );
			} else if ( !open )
				open = s;
		}
	assert( corners == 15 && worn == 15 && open && count >= 32 );
	district( *open );
}
