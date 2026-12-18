#include "Game/City/StreetIron.hpp"
#include "Game/City/WorldVariation.hpp"
#include "Game/Characters/Garments/Fittings.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>

using namespace orra;
using namespace orra::environment;
namespace {
using Cover = StreetIron;
constexpr float pitch = City::block;
struct Site {
	int x = 0, y = 0;
	Cover iron{};
	V3 low() const { return { x * pitch, y * pitch, 0 }; }
	unsigned absent() const {
		const auto a = Address::local( low(), iron.centre );
		const auto key = Variation::at( resources::Fittings::OperculumNear.uuid, StaticTile::source.data.seed,
										a.owner, a.key );
		return Upkeep::existing( key ).lost;
	}
};
double area( V3 a, V3 b, V3 c ) {
	const V2 e = b.xy - a.xy, f = c.xy - a.xy;
	return ( double( e.x ) * f.y - double( e.y ) * f.x ) * .5;
}
void observe( Site seat, bool control = false ) {
	const auto& disk = seat.iron;
	const auto m = seat.low();
	const auto c = disk.centre;
	const float s = disk.scale;
	const auto part = seat.absent();
	City city;
	for ( int lod : { 0, 1, 2 } ) {
		bool found = false;
		city.stream( m + V3{ 2500 + lod * pitch, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& mesh ) {
			if ( p.x != seat.x || p.y != seat.y )
				return;
			assert( p.lod == lod && !found );
			found = true;
			const bool fitted = !control && lod < 2;
			const auto local = [&]( size_t i ) -> V3 {
				return mesh.vertices.at( mesh.indices.at( i ) ).p.xyz + ( p.origin - m );
			};
			// First inspect the actual indexed bed. Its cut-out must have
			// the exact footprint of the collar. No buried paving, daylight
			// between the two meshes or metal deposited on the coal hatch.
			double bed = 0;
			auto first = mesh.indices.size();
			for ( size_t j = 0; j < mesh.indices.size(); j += 3 ) {
				const auto a = local( j ), b = local( j + 1 ), d = local( j + 2 );
				const auto& start = mesh.vertices.at( mesh.indices[j] );
				if ( start.p.w == 41 && start.uv.w == -3 && a.z == 0 && b.z == 0 && d.z == 0 && a.y <= 560 &&
					 b.y <= 560 && d.y <= 560 )
					bed += area( a, b, d );
				if ( start.p.w == 40 && std::abs( a.z + .62f * s ) < 1.e-4f &&
					 simd_distance( a.xy, c.xy ) < .08f )
					first = std::min( first, j );
			}
			if ( lod < 2 ) {
				const float cut = fitted ? 2 * Cover::surround * s : 0;
				assert( std::abs( bed - ( pitch * 560. - double( cut ) * cut ) ) < .05 );
			}
			assert( fitted == ( first != mesh.indices.size() ) );
			if ( !fitted )
				return;
			unsigned slabs = 0;
			for ( const auto& b : city.boundaries( p ) )
				if ( b.streetReceiver && b.centre.x == .5f * pitch && b.centre.y == 280 && b.half.y == 280 &&
					 b.half.x == .5f * pitch ) {
					assert( b.centre.z + b.half.z == 0 );
					++slabs;
				}
			assert( slabs == 1 );
			const auto& id = lod ? resources::Fittings::OperculumStreet : resources::Fittings::OperculumNear;
			const auto& ref = foundry::library().lookup( id );
			auto k = first;
			float peak = -1, low = 0, bright = 1, dull = 0;
			std::set<int> corners, heads;
			double projected = 0;
			for ( size_t j = 0; j < ref.indices.size(); j += 3 ) {
				const auto& v = ref.vertices.at( ref.indices[j] );
				const unsigned group = unsigned( v.uv.z );
				if ( group && group == part )
					continue;
				if ( group )
					heads.insert( group );
				const auto a = local( k ), b = local( k + 1 ), d = local( k + 2 );
				double signedArea = area( a, b, d );
				if ( v.uv.z == 0 && v.p.z > -.61f && v.p.w == 43 )
					assert( signedArea >= -.001 );
				assert( simd_length_squared( simd_cross( b - a, d - a ) ) > 1.e-10f );
				for ( size_t i = 0; i < 3; ++i ) {
					const auto& src = ref.vertices.at( ref.indices.at( j + i ) );
					const auto& actual = mesh.vertices.at( mesh.indices.at( k ) );
					const auto delta = local( k++ ) - c;
					assert( simd_reduce_max( simd_abs( delta - src.p.xyz * s ) ) < .066f );
					assert( actual.p.w == src.p.w && actual.c.w == 0 );
					assert( simd_dot( actual.n.xyz, src.n.xyz ) > .99999f );
					peak = std::max( peak, float( delta.z ) );
					low = std::min( low, float( delta.z ) );
					if ( actual.p.w == 44 ) {
						assert( actual.uv.w <= -4 );
						bright = std::min( bright, float( actual.n.w ) );
						dull = std::max( dull, float( actual.n.w ) );
					}
					if ( std::abs( delta.x ) == s * 28 && std::abs( delta.y ) == s * 28 && delta.z == 0 )
						corners.insert( ( delta.x > 0 ) + 2 * ( delta.y > 0 ) );
				}
				if ( v.p.w == 43 || v.p.w == 40 || v.p.w == 44 )
					projected += signedArea;
			}
			assert( peak < .12f && low >= -.94f && std::abs( low + .62f * s ) < 1.e-4f );
			assert( corners.size() == 4 && heads.size() == ( part ? 7 : 8 ) && !heads.count( part ) );
			assert( dull - bright > .24f );
			assert( projected > 3135. * s * s && projected < 4300. * s * s );
			printf( "Street plate (%d,%d) lod%d %.2f cm door, %zu triangles, empty seat %u, relief %.3f..%.3f, "
					"roughness %.2f..%.2f\n",
					seat.x, seat.y, lod, 2 * Cover::lid * s, ( k - first ) / 3, part, low, peak, bright, dull );
		} );
		assert( found );
	}
	if ( control )
		return;
	const auto foot = m + c;
	city.stream( foot );
	assert( city.floor( foot ) == 0 && city.canStand( foot ) );
	const V3 east{ 71, 0, 0 }, north{ 0, 71, 0 };
	for ( auto step : { east, north, -east, -north } )
		assert( simd_equal( city.travel( foot - step, foot + step, 28, 170 ), foot + step ) );
}
} // namespace
int main() {
	unsigned kinds[3]{};
	std::array<unsigned, 9> parts{};
	Site cellar, drain, plain;
	for ( int x = -200; x < 200; ++x )
		for ( int y = -150; y < 150; ++y ) {
			const auto iron = Cover::seat( x, y );
			if ( !iron ) {
				if ( !plain.x && x < -172 && y < -111 )
					plain = Site{ x, y, { V3{ 219, 189, 0 }, 1.5f, Cover::Use::Meridian } };
				continue;
			}
			const auto& plate = *iron;
			const Site site{ x, y, plate };
			++kinds[int( plate.use )];
			++parts.at( site.absent() );
			const float pad = Cover::surround * plate.scale;
			assert( plate.centre.x > pad && plate.centre.x < pitch - pad && plate.centre.y > pad &&
					plate.centre.y < 560 - pad );
			assert( std::abs( plate.centre.y - 361 ) > pad + 10 );
			if ( plate.use == Cover::Use::Cellar && !cellar.x && x < -170 && y > 15 && site.absent() )
				cellar = site;
			if ( plate.use == Cover::Use::Collector && !drain.x && x > 145 && x < 190 && y < -120 &&
				 !site.absent() )
				drain = site;
		}
	assert( cellar.x && drain.x && plain.x && kinds[0] && kinds[1] && kinds[2] );
	for ( unsigned count : parts )
		assert( count > 0 );
	printf( "300 km2, ward plates %u, drains %u, cellar lids %u, all 9 states\n", kinds[0], kinds[1],
			kinds[2] );
	const auto ward = Cover::seat( 0, 0 );
	assert( ward );
	observe( Site{ 0, 0, *ward } );
	observe( cellar );
	observe( drain );
	observe( plain, true );
}
