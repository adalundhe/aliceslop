#include "../../Art/Foundry/Press/Encode.hpp"
#include <iostream>
#include <cstdlib>
using namespace orra::print;
namespace {
void require( bool check, const char* reason ) {
	if ( !check ) {
		std::cerr << reason << '\n';
		std::exit( 1 );
	}
}
void trial( uint32_t w, uint32_t h ) {
	Info test{ { 17, 19, 14, 12, 18, 20 }, w, h, 3.84f, 2.65f, .310f };
	Bytes src( size_t( w ) * h * planes ), packed;
	for ( size_t j = 0; j < src.size(); ++j )
		src[j] = Byte( ( j * 24491u ) ^ ( j >> 4 ) ^ ( j / ( w + 1 ) ) );
	require( encode( test, src, packed ), "valid imprint encode" );
	Info actual{};
	Bytes check;
	require( unpack( packed, test.id, actual, check ) && test == actual && check == src, "plate round trip" );
	// Reject corrupt or misdirected plates without overwriting either destination.
	auto rejects = [&]( const Bytes& b, const Identity& id ) {
		const Info before = { { 4, 7, 1 }, 2, 2, 1, 1, 1 };
		Info untouched = before;
		Bytes retained{ 41, 13, 99 };
		require( !unpack( b, id, untouched, retained ) && untouched == before &&
					 retained == Bytes{ 41, 13, 99 },
				 "incorrect result on damaged plate" );
	};
	auto uid = test.id;
	uid[4] ^= 1;
	rejects( packed, uid );
	for ( size_t j : { size_t( 0 ), size_t( 4 ), offsetof( Header, info ), offsetof( Header, checksum ),
					   sizeof( Header ), packed.size() - 1 } ) {
		packed[j] ^= 4;
		rejects( packed, test.id );
		packed[j] ^= 4;
	}
	Header hdr{};
	require( inspect( packed, test.id, hdr ), "header" );
	auto forge = [&]( const Header& modified ) {
		auto q = modified;
		q.headerCRC = guard( q );
		Bytes lost = packed;
		std::memcpy( lost.data(), &q, sizeof( Header ) );
		rejects( lost, test.id );
	};
	auto q = hdr;
	q.info.width = 16384;
	forge( q );
	q = hdr;
	q.info.width = 0;
	forge( q );
	q = hdr;
	q.info.height = h - 1;
	forge( q );
	q = hdr;
	q.info.depthCm = NAN;
	forge( q );
	q = hdr;
	q.checksum ^= 1;
	forge( q );
	q = hdr;
	q.info.height *= 2;
	forge( q );
	packed.pop_back();
	rejects( packed, test.id );
	src.pop_back();
	require( !encode( test, src, packed ), "incomplete texture" );
	test.id.fill( 0 );
	require( !valid( test ), "anonymous plate" );
}
} // namespace
int main() {
	trial( 64, 64 );
	trial( 128, 64 );
	trial( 128, 256 );
	std::cout
		<< "Maya sheet encode and decode, three aspect ratios, damaged data and wrong identity rejected\n";
}
