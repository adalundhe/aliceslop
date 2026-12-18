#pragma once

// A plate stores one material chart. Manufacture and surface geometry use
// centimetres. Light response is authored by Maya, surface displacement by
// this chart's relief span. A chip or a wet film belongs to its instance.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <compression.h>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <vector>
#include <zlib.h>

namespace orra::print {
using Byte = uint8_t;
using Identity = std::array<Byte, 16>;
using Bytes = std::vector<Byte>;
// R,G,B stored with the sRGB transfer. Height MSB/LSB, roughness and
// coverage remain linear. Conversion back to a tangent normal uses the
// physical spacing of this particular plate, and happens at sampling scale.
constexpr int planes = 7;
struct Info {
	Identity id;
	uint32_t width, height;
	float widthCm, heightCm, depthCm;
	bool operator==( const Info& ) const = default;
};
struct Header {
	uint32_t tag, revision;
	Info info;
	uint32_t size, checksum, bodyCRC, headerCRC;
};
static_assert( std::endian::native == std::endian::little && sizeof( Header ) == 60 );
constexpr uint32_t tag = 0x32544e50; // PNT2
constexpr uint32_t revision = 1u;
inline bool valid( const Info& m ) {
	const auto extent = []( uint32_t n ) { return n >= 64 && n <= 8192 && std::has_single_bit( n ); };
	return m.id != Identity{} && extent( m.width ) && extent( m.height ) && m.widthCm > 0.f &&
		   m.heightCm > 0.f && m.depthCm > 0.f && std::max( m.widthCm, m.heightCm ) <= 65536.f &&
		   m.depthCm <= std::max( m.widthCm, m.heightCm ) &&
		   std::isfinite( m.widthCm + m.heightCm + m.depthCm );
}
inline uint32_t checksum( const Byte* p, size_t n ) {
	return uint32_t( crc32( 0u, p, uInt( n ) ) );
}
inline uint32_t guard( const Header& h ) {
	return checksum( reinterpret_cast<const Byte*>( &h ), offsetof( Header, headerCRC ) );
}
inline bool inspect( std::span<const Byte> input, const Identity& expected, Header& h ) {
	if ( input.size() < sizeof( Header ) )
		return false;
	Header r{};
	std::memcpy( &r, input.data(), sizeof( r ) );
	if ( r.tag != tag || r.revision != revision || r.headerCRC != guard( r ) || r.info.id != expected ||
		 !valid( r.info ) )
		return false;
	const size_t n = size_t( r.info.width ) * r.info.height;
	if ( !r.size || r.size > 2 * n * planes || input.size() != sizeof( r ) + r.size ||
		 checksum( input.data() + sizeof( r ), r.size ) != r.bodyCRC )
		return false;
	h = r;
	return true;
}
inline bool unpack( std::span<const Byte> data, const Identity& expected, Info& output, Bytes& pixels ) {
	Header h{};
	if ( !inspect( data, expected, h ) )
		return false;
	const auto& i = h.info;
	const size_t length = size_t( i.width ) * i.height;
	Bytes decoded( length * planes + 1 );
	auto done = compression_decode_buffer( decoded.data(), decoded.size(), data.data() + sizeof( h ), h.size,
										   nullptr, COMPRESSION_LZFSE );
	if ( done != length * planes )
		return false;
	decoded.resize( done );
	for ( size_t start = 0; start < done; start += i.width ) {
		Byte last = 0;
		for ( size_t x = 0; x < i.width; ++x ) {
			last = Byte( last + decoded[start + x] );
			decoded[start + x] = last;
		}
	}
	for ( size_t index = 0; index < length; ++index ) {
		decoded[index] = Byte( decoded[index] + decoded[index + length] );
		decoded[index + 2 * length] = Byte( decoded[index + 2 * length] + decoded[index + length] );
	}
	if ( checksum( decoded.data(), done ) != h.checksum )
		return false;
	output = i;
	pixels.swap( decoded );
	return true;
}
} // namespace orra::print
