#include "Game/City/City.hpp"
#include "Game/Characters/Garments/Fittings.hpp"
#include <cassert>
#include <sstream>
#include <cstdio>
using namespace orra;
int main() {
	std::ifstream file( foundry::Library::path, std::ios::binary );
	std::string blob( ( std::istreambuf_iterator<char>( file ) ), {} );
	assert( !blob.empty() );
	auto reject = []( std::string wrong ) {
		std::istringstream data( wrong );
		try {
			foundry::Library forged( data );
		} catch ( const std::runtime_error& ) {
			return true;
		}
		return false;
	};
	assert( reject( {} ) );
	assert( reject( blob.substr( 0, blob.size() - 2 ) ) );
	auto wrong = blob;
	wrong.at( 10 ) ^= 1;
	assert( reject( wrong ) );
	wrong = blob;
	wrong.at( blob.size() - 7 ) ^= 2;
	assert( reject( wrong ) );
	assert( reject( blob + "missed" ) );
	auto& assets = foundry::library();
	for ( const auto& piece : resources::Fittings::all ) {
		const Mesh& m = assets.lookup( piece );
		std::vector<bool> used( m.vertices.size() );
		for ( auto j : m.indices )
			used.at( j ) = true;
		assert( std::find( used.begin(), used.end(), false ) == used.end() );
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto& a = m.vertices.at( m.indices[i] );
			const auto& b = m.vertices.at( m.indices[i + 1] );
			const auto& c = m.vertices.at( m.indices[i + 2] );
			const auto normal = simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz );
			assert( simd_length_squared( normal ) > 1.e-12f );
			assert( a.p.w == b.p.w && a.p.w == c.p.w );
		}
	}
	City city;
	auto stream = [&]( V3 c ) {
		size_t verts = 0, indices = 0;
		city.stream( c, [&]( const City::Parcel&, const Mesh& m ) {
			verts += m.vertices.size();
			indices += m.indices.size();
		} );
		printf( "initial %zu %zu %zu\n", verts, indices, city.lights.size() );
	};
	stream( V3{} );
	assert( city.lights.size() == city.fixtures.size() );
	for ( auto* light : city.fixtures )
		assert( light && resources::Fixture::find( light->uuid ) == light );
	unsigned count = 0;
	for ( auto& p : city.parcels() )
		for ( const auto& o : city.outlets( p ) ) {
			if ( o.source != City::Source::Brazier )
				continue;
			++count;
			const V3 pos = p.origin + o.centre;
			assert( pos.z == 73 && !city.room( pos - V3{ 0, 0, 73 }, 24, 166 ) );
			assert( !city.shelteredAt( pos ) );
		}
	assert( count >= 2 );
}
