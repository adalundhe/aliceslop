// NB02 is the fitted lower bell evaluated on the original corners.
// Read before vertex deduplication so both split normals survive. The
// pressure, exposure and wrinkle controls continue to use the Rest chart.
struct BiasRead {
	struct Entry {
		uint32_t corner;
		Point p, n;
	};
	static_assert( sizeof( Entry ) == 28 );
	File f;
	uint32_t original, count, crc;
	unsigned used = 0, corner = 0;
	Entry next{};

	explicit BiasRead( const string& dir ) : f( dir + "nell_bias.orra" ) {
		f.tag( "NB02" );
		constexpr B id[] = { 0xf3, 0x6d, 0xbd, 0x2a, 0x33, 0x91, 0x4d, 0x5a,
							 0xb0, 0x70, 0xac, 0x8b, 0x40, 0xf5, 0x62, 0x06 };
		check( !memcmp( f.take( 16 ), id, 16 ), f.name + " wrong cut identity" );
		original = f.read<uint32_t>();
		count = f.read<uint32_t>();
		crc = f.read<uint32_t>();
		const size_t size = f.data.size() - f.cursor;
		check( count && size == sizeof( Entry ) * count &&
				   crc32( 0, f.data.data() + f.cursor, uInt( size ) ) == crc,
			   f.name + " invalid lower cut" );
		next = f.read<Entry>();
	}
	void apply( Row& row, unsigned tag ) {
		const unsigned id = corner++;
		if ( used == count || id != next.corner )
			return;
		const V3 n = { next.n.x, next.n.y, next.n.z };
		const V3 d = { next.p.x - row.p.x, next.p.y - row.p.y, next.p.z - row.p.z };
		if ( !( ( tag == 514 || tag == 515 || tag == 516 || tag == 1028 ) && simd_length_squared( d ) < 81.f &&
				std::abs( simd_length( n ) - 1.f ) < .001f ) )
			throw runtime_error( f.name + " invalid position, normal or layer" );
		row.p = next.p;
		row.n = next.n;
		if ( ++used < count ) {
			next = f.read<Entry>();
			if ( next.corner <= id )
				throw runtime_error( f.name + " unordered lower chart" );
		}
	}

	void finish() {
		check( used == count, f.name + " lost fitted corners" );
		f.end();
		fprintf( stderr, "NB02 %08x %u fitted lower corners\n", crc, count );
	}
};
