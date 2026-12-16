#pragma once
#include "Environment/Print.hpp"
namespace orra::print {
inline bool encode( const Info& i, std::span<const Byte> pixels, Bytes& packet ) {
	if ( !valid( i ) )
		return false;
	const size_t n = size_t( i.width ) * i.height;
	if ( pixels.size() != n * planes )
		return false;
	Bytes residual( pixels.begin(), pixels.end() );
	for ( size_t p = 0; p < n; ++p ) {
		residual[p] = Byte( pixels[p] - pixels[p + n] );
		residual[p + 2 * n] = Byte( pixels[p + 2 * n] - pixels[p + n] );
	}
	for ( size_t start = 0; start < residual.size(); start += i.width ) {
		for ( size_t x = i.width - 1; x > 0; --x )
			residual[start + x] = Byte( residual[start + x] - residual[start + x - 1] );
	}
	Header h{ tag, revision, i, 0, checksum( pixels.data(), pixels.size() ), 0, 0 };
	Bytes result( sizeof( h ) + n * planes + std::max( n / 4, size_t( 8192 ) ) );
	auto total = compression_encode_buffer( result.data() + sizeof( h ), result.size() - sizeof( h ),
											residual.data(), residual.size(), nullptr, COMPRESSION_LZFSE );
	if ( !total )
		return false;
	h.size = uint32_t( total );
	h.bodyCRC = checksum( result.data() + sizeof( h ), total );
	h.headerCRC = guard( h );
	result.resize( sizeof( h ) + total );
	std::memcpy( result.data(), &h, sizeof( h ) );
	packet.swap( result );
	return true;
}
} // namespace orra::print
