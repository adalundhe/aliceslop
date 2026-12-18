// Offline source adapter. Reads only the original Night cloth corners and
// fitted bind positions. No game dependency on either this tool or its cache.
#include "Game/Characters/Garments/CouchingKey.hpp"
#include <iostream>
namespace {
using namespace orra;
template <typename T> T read() {
	T value{};
	if ( !std::cin.read( reinterpret_cast<char*>( &value ), sizeof( T ) ) )
		throw std::invalid_argument( "Truncated bind input" );
	return value;
}
void write( const auto& value ) {
	if ( !std::cout.write( reinterpret_cast<const char*>( &value ), sizeof( value ) ) )
		throw std::runtime_error( "Cannot save fit" );
}
struct Site {
	float xyz[3], normal[3];
	uint16_t owner, tag;
	int32_t row;
};
struct Delta {
	int16_t x, y, z;
};
static_assert( sizeof( Site ) == 32 && sizeof( Delta ) == 6 );

void bake() {
	const auto magic = read<std::array<char, 4>>();
	const auto count = read<uint32_t>();
	const auto samples = read<uint32_t>();
	if ( magic != std::array<char, 4>{ 'N', 'C', 'T', '4' } || count != 754932 || samples != 66883 )
		throw std::invalid_argument( "Unexpected ORR2 cut or NY01/OF01 count" );
	std::vector<Delta> fitted( samples );
	if ( !std::cin.read( reinterpret_cast<char*>( fitted.data() ), sizeof( Delta ) * samples ) )
		throw std::invalid_argument( "Missing NY01/OF01 data" );
	Mesh mesh;
	std::vector<uint16_t> tags( count );
	mesh.vertices.resize( count );
	mesh.indices.resize( count );
	for ( unsigned i = 0; i < count; ++i ) {
		const Site site = read<Site>();
		if ( site.owner < 1 || ( site.owner > 3 && site.owner != 7 ) || site.row < -1 ||
			 site.row >= int( samples ) )
			throw std::invalid_argument( "Missing fitted row" );
		tags[i] = site.tag;
		auto& v = mesh.vertices[i];
		v.p = { site.xyz[0], site.xyz[1], site.xyz[2], float( site.tag & 255 ) };
		v.n = { site.normal[0], site.normal[1], site.normal[2], 0 };
		v.uv = { 0, 0, float( site.row ), float( site.owner ) };
		mesh.indices[i] = i;
	}
	if ( std::cin.peek() != EOF )
		throw std::invalid_argument( "Trailing fit data" );
	tailoring::TrimTies ties;
	auto changed = nellCouching::attach(
		mesh, tags,
		[&]( unsigned id ) {
			const auto d = fitted.at( id );
			return .001f * V3{ float( d.x ), float( d.y ), float( d.z ) };
		},
		ties );
	std::cerr << "Skirt sewing " << ties.rows.size() << " ties " << ties.copies.size() << " moved points\n";
	write( magic );
	write( nellCouching::fingerprint( mesh ) );
	write( uint32_t( changed.size() ) );
	for ( auto id : changed ) {
		auto& v = mesh.vertices[id];
		write( id );
		write( std::array<float, 6>{ v.p.x, v.p.y, v.p.z, v.n.x, v.n.y, v.n.z } );
	}
	write( uint32_t( ties.rows.size() ) );
	write( uint32_t( ties.copies.size() ) );
	for ( const auto& row : ties.rows )
		write( row );
	for ( unsigned id : ties.copies )
		write( id );
}
} // namespace
int main() {
	try {
		bake();
	} catch ( const std::exception& e ) {
		std::cerr << "Couching export failed: " << e.what() << "\n";
		return 1;
	}
}
