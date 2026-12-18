#include "Game/Lighting/Rays/LiquidRoutes.hpp"
#include "Game/City/TideMark.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace orra;
namespace l = orra::lighting;
namespace q = orra::physics::liquids;
namespace {
void check( bool good, const char* why ) {
	if ( !good )
		throw std::runtime_error( why );
}
size_t timber{}, masonry{}, submerged{};
struct Witness {
	uint64_t id{};
	unsigned ordinal{};
	V3 lower{}, upper{};
	float expected{};
	size_t triangles{};
};
struct ParcelRead {
	int x{}, y{}, level{};
	std::vector<Witness> wet;
};
bool aligned( const Vertex& a, V3 offset, const Witness& w ) {
	const V3 p = a.p.xyz + offset;
	return a.p.w == 48 && a.uv.z == float( w.ordinal ) && a.n.z > .99f &&
		   std::abs( a.uv.w - ( w.upper.z - w.lower.z ) ) < .002f && std::abs( p.z - w.upper.z ) < .001f &&
		   simd_all( p.xy >= w.lower.xy - .01f ) && simd_all( p.xy <= w.upper.xy + .01f );
}
void inspect( const City& city, const City::Parcel& p, const Mesh& m, ParcelRead& recorded ) {
	recorded = { p.x, p.y, p.lod, {} };
	auto& wet = recorded.wet;
	const auto plan = city.boundaries( p );
	for ( size_t k = 0; k < plan.size(); ++k ) {
		const auto& b = plan[k];
		if ( b.matter != City::Matter::Water )
			continue;
		const auto condition = q::Condition::from( b.liquid.fromWater() );
		const auto* src = resources::LiquidMaterial::find( condition.material );
		check( src, "Unknown material in submitted geometry" );
		const auto& profile = q::fromAsset( *src );
		const auto prop = q::evaluate( profile, condition.kelvin, condition.surfacePa );
		wet.push_back( { physics::liquidId( city, p, uint32_t( k ) ), unsigned( wet.size() + 1 ),
						 b.centre - b.half, b.centre + b.half,
						 float( l::refraction::resolve( profile, prop ).inAir ) } );
	}
	const V3 offset = p.origin - V3{ p.x * City::block, p.y * City::block, 0 };
	for ( size_t k = 0; k < m.indices.size(); k += 3 ) {
		const auto& a = m.vertices.at( m.indices.at( k ) );
		if ( shore::marked( a.p.w, a.uv.w ) ) {
			const auto id = shore::owner( a.uv.w );
			check( id && id <= wet.size(), "Shoreline has no hydraulic owner" );
			const auto& w = wet.at( id - 1 );
			check( shore::level( a.uv.w ) == w.upper.z, "Shoreline height is not water datum" );
			check( !shore::owner( shore::centre + w.upper.z ), "Unbound survey is not a hydraulic label" );
			if ( a.p.w == 47 )
				++timber;
			else
				++masonry;
			for ( unsigned j = 0; j != 3; ++j ) {
				const auto& v = m.vertices.at( m.indices.at( k + j ) );
				check( a.p.w == v.p.w && a.uv.w == v.uv.w, "Shoreline changes inside triangle" );
				submerged += v.p.z + offset.z < w.upper.z;
			}
			continue;
		}
		if ( a.p.w != 48.f )
			continue;
		check( a.uv.z >= 1.f && a.uv.z <= float( wet.size() ), "Missing optical address" );
		auto& w = wet.at( size_t( a.uv.z ) - 1 );
		for ( size_t j = 0; j < 3; ++j ) {
			auto v = m.vertices.at( m.indices.at( k + j ) );
			check( aligned( v, offset, w ), "Crossed optical address or missing chart" );
			if ( !w.triangles ) {
				v.uv.z = 0.f;
				check( !aligned( v, offset, w ), "Removed chart was ignored" );
				v.uv.z = w.ordinal + 1;
				check( !aligned( v, offset, w ), "Sibling override was ignored" );
			}
		}
		++w.triangles;
	}
	for ( auto& w : wet )
		check( w.triangles > 0, "Liquid without a visible skin" );
}
void run() {
	City city;
	auto bank = std::make_unique<l::MediumBank>();
	const auto outside = l::medium();
	l::LiquidPublisher pub;
	l::LiquidRoutes routes;
	std::array<ParcelRead, City::capacity> observations;
	size_t shells = 0, loaded = 0, quads = 0, thick = 0, thin = 0, negative = 0, returns = 0;
	std::array<size_t, 4> levels{};
	for ( auto eye :
		  { V3{ 10545, 2470, 0 }, V3{ 30545, 2470, 0 }, V3{ 10545, 2470, 0 }, V3{ 2300, 2500, -1020 },
			V3{ -27500, -7500, 0 }, V3{ 197500, 347500, 0 }, V3{ 992500, 2500, 0 } } ) {
		const V3 origin = V3{ std::round( eye.x / 2500.f ), std::round( eye.y / 2500.f ), 0 } * 2500.f;
		std::array<bool, City::capacity> uploaded{};
		city.stream( eye, [&]( const City::Parcel& p, const Mesh& m ) {
			inspect( city, p, m, observations.at( p.slot ) );
			uploaded.at( p.slot ) = true;
		} );
		routes.stream( city, origin, pub, outside );
		std::vector<q::LiquidSurface> live;
		std::vector<float> refs;
		std::vector<bool> active;
		for ( const auto& p : city.parcels() ) {
			auto& r = observations.at( p.slot );
			check( r.x == p.x && r.y == p.y && r.level == p.lod, "Stale optical page" );
			check( routes.start( p ) == refs.size(), "Wrong parcel base" );
			const V3 delta = V3{ p.x * City::block, p.y * City::block, 0 } - origin;
			for ( auto& w : r.wet ) {
				if ( !uploaded[p.slot] )
					++returns;
				++levels.at( p.lod );
				++shells;
				quads += w.triangles;
				if ( p.x < 0 || p.y < 0 )
					++negative;
				if ( w.upper.z - w.lower.z > 1 )
					++thick;
				else
					++thin;
				const bool selected = live.size() < 64 && ( ( refs.size() + p.lod ) % 3 == 1 );
				active.push_back( selected );
				if ( selected ) {
					// Distinct temperatures test joins across adjacent bodies with the
					// same initial fill. The order is deliberately reversed below.
					const auto& src = q::fresh;
					const double t = 300. + double( live.size() % 12 );
					auto prop = q::evaluate( src, t, q::atmospherePa );
					live.push_back( { w.id, w.lower + delta, w.upper + delta, &src, prop } );
					refs.push_back( float( l::refraction::resolve( src, prop ).inAir ) );
					++loaded;
				} else
					refs.push_back( w.expected );
			}
		}
		check( refs.size() == routes.count(), "Inconsistent liquid route inventory" );
		auto verify = [&]() {
			pub.publish( *bank, outside, live );
			routes.bind( *bank, live );
			check( size_t( bank->count.w ) == live.size(), "Missing current body" );
			check( l::liquidIndex( *bank, -1 ) == 0 && l::liquidIndex( *bank, 0 ) == 0 &&
					   l::liquidIndex( *bank, 1.5f ) == 0 &&
					   l::liquidIndex( *bank, float( refs.size() + 1 ) ) == 0 &&
					   l::liquidIndex( *bank, NAN ) == 0,
				   "Invalid address was accepted" );
			for ( size_t a = 0; a < refs.size(); a++ ) {
				const auto i = l::liquidIndex( *bank, float( a + 1 ) );
				check( i > 0 && ( i < l::LiquidFillFirst ) == active[a], "Unexpected surface source" );
				check( bank->records[i].scatterIor.w == refs[a], "Liquid source mismatch" );
			}
			check( simd_equal( outside.glassIor, bank->records[0].glassIor ) &&
					   simd_equal( outside.scatterIor, bank->records[0].scatterIor ),
				   "Exterior was changed" );
		};
		verify();
		std::reverse( live.begin(), live.end() );
		verify();
		if ( !live.empty() ) {
			auto old = live.front().lowerCm.x;
			live.front().lowerCm.x += 1.f;
			bool denied = false;
			try {
				routes.bind( *bank, live );
			} catch ( const std::logic_error& ) {
				denied = true;
			}
			check( denied, "Displaced same-identity volume went unnoticed" );
			live.front().lowerCm.x = old;
		}
		pub.publish( *bank, outside, {} );
		routes.bind( *bank, {} );
		for ( size_t a = 0; a < refs.size(); a++ )
			check( l::liquidIndex( *bank, float( a + 1 ) ) >= l::LiquidFillFirst,
				   "Stale post-departure state" );
		std::printf( "Survey %.0f,%.0f reaches %zu live %zu origins %.0f,%.0f\n", eye.x, eye.y, refs.size(),
					 live.size(), origin.x, origin.y );
	}
	check( timber && masonry && submerged, "Missing real waterway contacts" );
	std::printf( "Loaded wet faces timber %zu masonry %zu, submerged corners %zu\n", timber, masonry,
				 submerged );
	for ( auto datum : { -4096.f, -115.625f, 0.f, 16.125f, 4096.f } )
		for ( unsigned i = 1; i <= 16; ++i ) {
			const float label = shore::attached( datum, i );
			check( shore::marked( 43.f, label ) && shore::marked( 47.f, label ) &&
					   !shore::marked( 45.f, label ),
				   "Shore label leaks across materials" );
			check( shore::owner( label ) == i && shore::level( label ) == datum, "Lost liquid tag" );
		}
	check( loaded > 0 && thick && thin && negative && returns, "Missing comparative district" );
	for ( auto v : levels )
		check( v > 0, "Untested detail level" );
	std::printf( "Visible surfaces %zu, %zu triangles in visits, active %zu, deep %zu, shallow %zu, signed "
				 "%zu, reused %zu. Levels %zu/%zu/%zu/%zu\n",
				 shells, quads, loaded, thick, thin, negative, returns, levels[0], levels[1], levels[2],
				 levels[3] );
}
} // namespace
int main() {
	try {
		run();
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "Liquid routing failed: %s\n", e.what() );
		return 1;
	}
}
