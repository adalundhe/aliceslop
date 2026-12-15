#pragma once
#include <cstring>
#include <fstream>
#include <zlib.h>

namespace orra::finishChecks {
struct LowerProof {
	struct Corner {
		uint32_t id;
		float p[3], n[3];
	};
	uint32_t crc = 0;
	std::vector<Corner> samples;
	unsigned cursor = 0, read = 0, wool = 0, lining = 0;
	LowerProof() {
		std::ifstream file( "AliceSlop/Content/Orra/nell_bias.orra", std::ios::binary );
		uint32_t size = 0;
		file.read( (char*)&size, 4 );
		if ( !file || size < 33 || size > 24000000 )
			throw std::runtime_error( "Missing lower skirt proof" );
		std::vector<unsigned char> saved( std::istreambuf_iterator<char>( file ), {} ), bytes( size );
		uLongf capacity = size;
		if ( uncompress( bytes.data(), &capacity, saved.data(), saved.size() ) != Z_OK || capacity != size ||
			 memcmp( bytes.data(), "NB02", 4 ) || ( size - 32 ) % sizeof( Corner ) )
			throw std::runtime_error( "Malformed lower skirt proof" );
		crc = crc32( 0, bytes.data() + 32, size - 32 );
		samples.resize( ( size - 32 ) / sizeof( Corner ) );
		memcpy( samples.data(), bytes.data() + 32, size - 32 );
	}
	void sample( const Vertex& v, unsigned panel ) {
		unsigned id = cursor++;
		if ( read >= samples.size() || id != samples[read].id )
			return;
		auto& c = samples[read++];
		if ( panel != DressStudy::Skirt && panel != DressStudy::Under )
			return;
		if ( panel == DressStudy::Skirt )
			++wool;
		else
			++lining;
		for ( int i = 0; i < 3; ++i )
			if ( c.p[i] != v.p[i] || c.n[i] != v.n[i] )
				throw std::runtime_error( "Lost fitted lower corner" );
	}
};
} // namespace orra::finishChecks
