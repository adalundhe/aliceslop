// One ORR2 triple per SF01 triple. The authored tag selects the same
// panel as DressStudy::fit, including sleeves, legs and both returns.
struct SeamRead {
	using Study = DressStudy;
	const Registry& world;
	Entity owner;
	File f;
	BiasRead cut;
	const B *control = nullptr, *chart = nullptr;
	unsigned remaining = 0, number = 0;
	uint32_t fitted = 0;
	int part = 0;
	uint64_t last = 0;
	sewing::Fabric* active = nullptr;
	array<optional<sewing::Fabric>, Study::Cuts> panels{};

	SeamRead( const Registry& w, Entity e, const string& dir )
		: world( w ), owner( e ), f( dir + "nell_seams.orra", false, false, "SF01" ), cut( dir ) {
		f.tag( "SF01" );
		const auto& source = resources::ClothFinish::Night;
		check( f.read<Uuid>() == source.uuid, f.name + " stale UUID" );
		fitted = f.read<uint32_t>();
		number = f.read<uint32_t>();
		const auto digest = f.read<uint32_t>();
		check( number == 6 &&
				   digest == crc32( 0, f.data.data() + f.cursor, unsigned( f.data.size() - f.cursor ) ),
			   f.name + " damaged cuts" );
	}

	void start( unsigned index, const B* rows, size_t bytes, unsigned count ) {
		check( remaining == 0 && number && f.read<uint32_t>() == index,
			   f.name + " out of sequence or unfinished garment" );
		const auto source = f.read<uint32_t>();
		check( source == crc32( 0, rows, unsigned( bytes ) ), f.name + " stale ORR2" );
		if ( index == 7 )
			check( cut.original == source, cut.f.name + " stale ORR2" );
		const auto triangles = f.read<uint32_t>();
		check( triangles > 0 && triangles <= count / 3, f.name + " wrong triangle count" );
		remaining = 3 * triangles;
		control = f.take( 4ull * remaining );
		chart = f.take( 8ull * remaining );
		part = int( index );
		--number;
	}

	void select( uint16_t tag ) {
		const uint64_t key = ( uint64_t( part ) << 32 ) | tag;
		if ( last == key )
			return;
		last = key;
		const auto id = Study::piece( part, tag );
		check( id < Study::Cuts && id != Study::Corset, f.name + " unidentified textile" );
		auto& item = panels[id];
		if ( !item ) {
			const bool tape =
				id == Study::StripeL || id == Study::StripeR || id == Study::Tail || id == Study::Border;
			item.emplace( sewing::place( world, owner, resources::ClothFinish::Night, key, tape ) );
		}
		active = &*item;
	}

	float next( bool lace, V2& uv, Row& row ) {
		if ( part == 7 )
			cut.apply( row, last & 65535u );
		if ( !active || !remaining )
			throw runtime_error( f.name + " missing corner" );
		--remaining;
		memcpy( &uv, chart, sizeof uv );
		chart += sizeof uv;
		if ( !( abs( uv.x ) < 64 && abs( uv.y ) < 64 ) )
			throw runtime_error( f.name + " invalid Rest coordinate" );
		const auto word = sewing::pack( *active, control, lace );
		control += 4;
		return word;
	}

	void checkSeat( const Mesh& mesh ) const {
		auto dimensions = sewing::dimensions( resources::ClothFinish::Night.data );
		constexpr char revision[] = "FittedGrain2";
		dimensions = crc32( dimensions, reinterpret_cast<const Bytef*>( revision ), sizeof( revision ) - 1 );
		check( fitted == nellCouching::finishKey( dimensions, cut.crc, mesh ),
			   f.name + " stale stitch version, binding or dimensions" );
	}

	void finish() {
		cut.finish();
		f.end();
		check( !number && !remaining, f.name + " orphaned corner" );
		unsigned total = 0, mask = 0;
		for ( unsigned k = 0; k < panels.size(); ++k ) {
			if ( k == Study::Corset )
				continue;
			const auto& panel = panels[k];
			check( panel && panel->state.corners && ( panel->state.channels & ( 63u << 6 ) ),
				   f.name + " omitted cut or flat crown" );
			mask |= panel->state.channels;
			total += panel->state.corners;
		}
		check( ( mask & 63u ) && ( mask & ( 31u << 12 ) ) && ( mask & ( 31u << 17 ) ),
			   f.name + " omitted cover, cord or wear" );
		fprintf( stderr, "SF01 %u corners, %u garment cuts, packed range %06x\n", total,
				 unsigned( Study::Cuts - 1 ), mask );
	}
};
