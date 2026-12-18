#include "Game/City/YewWind.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace orra;
using namespace orra::yew;

namespace {
void response() {
	const auto& data = resources::Yew::Churchyard.data;
	static_assert( &resources::Yew::Churchyard == resources::Yew::find( resources::Yew::Churchyard.uuid ) );
	const float limit = data.stillAirMps, large = std::numeric_limits<float>::max();
	for ( float gain : { data.inverseGustSpeedSecondsPerMetre, 1.f, large } ) {
		for ( float speed : { 0.f, std::nextafter( limit, 0.f ), limit, std::nextafter( limit, 1.f ), .015624f,
							  .015625f, .015626f, 1.f, 5.f, 9.999f, 10.f, 10.001f, 90.f, large } ) {
			for ( float maximum : { 0.f, data.maxBendRadians } ) {
				graph::Canopy::Trace trace;
				const graph::Canopy::Inputs input{ speed, maximum, gain, limit };
				const auto angle = graph::Canopy::inspect( input, trace ).angleRadians;
				const double reference = speed <= limit ? 0 : maximum * std::tanh( double( speed ) * gain );
				assert( std::abs( angle - reference ) < 1.e-7 &&
						angle == graph::Canopy::evaluate( input ).angleRadians );
				assert( trace.argument >= 0 && trace.argument <= 10 && angle >= 0 && angle <= maximum );
			}
		}
	}
}
void quality( const Mesh& mesh ) {
	assert( !mesh.vertices.empty() && mesh.indices.size() % 3 == 0 );
	for ( const Vertex& v : mesh.vertices ) {
		assert( std::isfinite( simd_length( v.p ) ) && std::isfinite( simd_length( v.c ) ) );
		assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .001f );
		assert( v.c.w == 0 && simd_length( v.p.xy ) < 160 && v.p.z >= 0 && v.p.z < 860 );
		if ( v.p.z <= 197 )
			assert( simd_length( v.p.xy ) < 57 );
	}
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		auto point = [&]( size_t j ) { return V3( mesh.vertices.at( mesh.indices[i + j] ).p.xyz ); };
		assert( simd_length( simd_cross( point( 1 ) - point( 0 ), point( 2 ) - point( 0 ) ) ) > .01f );
	}
}

void geometry( Tree tree ) {
	for ( bool detail : { false, true } ) {
		Mesh mesh;
		tree.append( mesh, detail, []( V3 p, V3 n, V3 rgb, bool wood ) {
			return Vertex{ simd_make_float4( p, wood ? 47.f : 40.f ),
						   simd_make_float4( n, .58f ),
						   simd_make_float4( rgb, 0 ),
						   {} };
		} );
		quality( mesh );
		assert( mesh.vertices.size() < ( detail ? 1800u : 500u ) );
		unsigned rooted = 0, spires = 0;
		for ( const auto& v : mesh.vertices ) {
			if ( v.p.w == 47 && v.p.z == 0 && simd_length( v.p.xy ) > 20 )
				++rooted;
			if ( v.p.w == 40 && v.p.z > 570 && simd_length( v.p.xy ) > 60 )
				++spires;
		}
		assert( rooted > 12 && spires >= 8 );
	}

	const Mesh moving = tree.sprays();
	quality( moving );
	assert( moving.vertices.size() < 320 );
	Registry world;
	Entity e = world.create();
	weather::Sky sky{};
	sky.trial = true;
	const Context<weather::Sky> scene{ world, sky };
	const auto message = e.send( Wind{} );
	auto empty = message.run( scene );
	assert( !empty && std::get<Delivery>( empty.error() ) == Delivery::Unhandled );
	assert( world.attach<Crown>( e, Crown( tree ) ) );
	const auto calm = message.run( scene );
	assert( calm );
	sky.airMps = { 0, 90, 0 };
	const auto gale = message.run( scene );
	sky.airMps = { 0, -90, 0 };
	const auto reversed = message.run( scene );
	assert( reversed );
	assert( gale );
	unsigned groups = 0;
	for ( const auto& v : moving.vertices ) {
		assert( v.p.w == 34 && v.uv.w >= 1 && v.uv.w <= 4 && v.uv.z == 0 );
		const unsigned k = unsigned( v.uv.w ) - 1;
		const auto bud = tree.bud( k );
		const V4 pivot = simd_make_float4( bud.pivot, 1 );
		const V4 rest = simd_make_float4( v.p.xyz, 1 );
		const V4 blown = simd_mul( gale.value()[k], rest );
		assert( simd_distance( simd_mul( calm.value()[k], rest ), rest ) < .001f );
		assert( simd_distance( simd_mul( gale.value()[k], pivot ), pivot ) < .001f );
		assert( std::abs( simd_distance( blown, pivot ) - simd_distance( rest, pivot ) ) < .001f );
		assert( blown.z > 400 && blown.z < 880 && simd_length( blown.xy ) < 185 );
		const float limit = resources::Yew::Churchyard.data.maxBendRadians;
		assert( simd_distance( rest, blown ) <= simd_distance( rest, pivot ) * limit + .002f );
		if ( blown.y - rest.y > 2 && simd_mul( reversed.value()[k], rest ).y < rest.y - 2 )
			groups |= 1u << k;
	}
	assert( groups == 15 );
	sky.airMps.z = std::numeric_limits<float>::infinity();
	const auto invalid = message.run( scene );
	assert( !invalid && std::get<Wind::Error>( invalid.error() ) == Wind::Error::InvalidAir );
	assert( world.destroy( e ) );
	const auto stale = message.run( scene );
	assert( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale );
}

// Count tree tops in the actual material stream and independently probe
// the 114 cm contact before and after dropping the active spray groups.
void garden( int x, int y ) {
	assert( City::landUse( x, y ) == City::Use::Cemetery );
	const V3 base{ x * City::block, y * City::block, 0 };
	City city;
	Registry world;
	Grove<unsigned> grove;
	unsigned uploads = 0;
	std::array<float, 32> heights{};
	bool measured = false;
	auto stream = [&]( float dx, int lod ) {
		unsigned high = 0;
		city.stream( base + V3{ dx, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x != x || p.y != y )
				return;
			assert( p.lod == lod );
			unsigned markers = 0;
			for ( const auto& wall : city.boundaries( p ) ) {
				if ( wall.half.x != 45.5f || wall.half.y != 17.f )
					continue;
				assert( wall.matter == City::Matter::Stone && wall.opticalCount > 0 );
				const size_t end = wall.opticalFirst + wall.opticalCount;
				float maxZ = 0;
				for ( size_t i = wall.opticalFirst; i < end; ++i ) {
					const V3 point = m.vertices.at( m.indices.at( i ) ).p.xyz + p.origin - base;
					assert( simd_all( simd_abs( point.xy - wall.centre.xy ) <= wall.half.xy + .1f ) );
					maxZ = std::max( maxZ, point.z );
				}
				assert( std::abs( maxZ - ( wall.centre.z + wall.half.z ) ) < 4 );
				if ( measured )
					assert( std::abs( heights.at( markers ) - maxZ ) < .1f );
				heights.at( markers++ ) = maxZ;
			}
			assert( markers == 32 );
			measured = true;
			for ( const auto& v : m.vertices )
				if ( v.p.w == 40 && v.p.z >= 805 && v.p.z < 860 && v.c.y > v.c.x )
					++high;
		} );
		if ( dx != 2500 || !uploads )
			assert( high >= 4 );
		grove.stream( world, city, [&]( const Tree& t ) {
			++uploads;
			return unsigned( t.sprays().indices.size() );
		} );
		const V3 west = base + V3{ 735, 2570, 0 }, east = base + V3{ 4250, 2570, 0 };
		assert( simd_equal( city.travel( west, east, 28, 170 ), east ) );
		assert( simd_equal( city.travel( east, west, 28, 131 ), west ) );
		for ( float side : { -1.f, 1.f } )
			for ( float row : { -1.f, 1.f } ) {
				const V3 local{ 2500 + side * 1510, 2570 + row * 1138, 0 };
				const V3 foot = base + local;
				const auto key = StaticTile::at( foot.xy );
				unsigned count = 0;
				city.forEachBoundary( key, [&]( const City::Parcel& p, auto, const City::Boundary& b ) {
					if ( p.x != x || p.y != y || !simd_equal( b.centre, local + V3{ 0, 0, 240 } ) )
						return;
					assert( simd_equal( b.half, V3{ 57, 57, 240 } ) && b.matter == City::Matter::Wood );
					assert( b.opticalCount > 0 && b.opticalCount % 3 == 0 );
					++count;
				} );
				assert( count == 1 );
				for ( float height : { 131.f, 170.f } ) {
					const V3 approach = foot + V3{ side * 160, 0, 0 };
					const V3 edge = city.travel( approach, foot, 28, height );
					assert( simd_equal( edge, foot + V3{ side * 85, 0, 0 } ) );
					assert( city.room( edge, 28, height ) &&
							!city.room( edge - V3{ side, 0, 0 }, 28, height ) );
				}
				if ( !lod )
					geometry( Tree::at( foot ) );
			}
	};

	stream( 2500, 0 );
	assert( uploads == 4 );
	const Visibility nowhere( matrix_identity_float4x4 );
	auto draw = [&]( bool full, bool colour, bool prior, float delta ) {
		unsigned submitted = 0;
		grove.submit( nowhere, full, colour, [&]( const Object& o, unsigned indices ) {
			assert( indices && o.joints.info.x == 4 && o.joints.info.y == -1 && o.state.x == 2 );
			assert( o.state.z == float( prior ) );
			assert( o.prior.columns[3].x - o.model.columns[3].x == delta );
			++submitted;
		} );
		assert( submitted == ( full ? 4u : 0u ) );
	};
	grove.prepare( world, city, base, true );
	draw( false, true, false, 0 );
	draw( true, false, false, 0 );
	grove.prepare( world, city, base, false );
	draw( true, true, false, 0 );
	city.startWeather( 170 );
	grove.prepare( world, city, base + V3{ 2500, 0, 0 }, false );
	draw( true, true, true, 2500 );
	grove.prepare( world, city, base, true );
	draw( true, true, false, 0 );
	stream( 7500, 1 );
	const auto before = uploads;
	stream( 2500, 0 );
	assert( uploads == before );
	grove.prepare( world, city, base, false );
	draw( true, true, false, 0 );
}
} // namespace

int main() {
	response();
	garden( -199, 3 );
	for ( int x = -3; x >= -15; --x )
		for ( int y = 1; y <= 12; ++y )
			if ( City::landUse( x, y ) == City::Use::Cemetery ) {
				garden( x, y );
				std::printf( "Irish yew geometry, wind, history and routes in (-199,3), (%d,%d)\n", x, y );
				return 0;
			}
	throw std::logic_error( "No second cemetery" );
}
