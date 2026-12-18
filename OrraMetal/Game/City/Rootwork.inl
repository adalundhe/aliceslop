// Within Mason. A low granite surround with a single pressure joint.
// All dimensions in centimetres relative to the planted tree.
struct Rootwork {
	static constexpr V3 up{ 0, 0, 1 };
	static constexpr unsigned sides = 8;
	Mesh& m;
	const V3 base, bark;
	const Variation key;
	const bool close;
	const unsigned pressure;
	const float age;
	std::array<V3, sides> inner{}, outer{};

	Rootwork( Mesh& mesh, const yew::Tree& tree, V3 heart, bool near )
		: m( mesh ), base( tree.world ), bark( 2.34f * heart ), key( tree.traits().part( 0x45415254 ) ),
		  close( near ), pressure( key.pick( 5, sides ) ), age( tree.traits().unit( 401 ) ) {
		// Long sides on the paving axes, shorter returns across the corners.
		const float phase = .12f * ( key.unit( 6 ) - .5f ) - pi / sides;
		for ( unsigned i = 0; i < sides; ++i ) {
			const float a =
				phase + 2 * pi * i / sides + ( i & 1 ? .082f : -.082f ) + .062f * ( key.unit( 7, i ) - .5f );
			const V3 d{ cosf( a ), sinf( a ), 0 };
			inner[i] = d * ( 58 + 4 * key.unit( 1, i ) );
			outer[i] = d * ( 75 + 4 * key.unit( 2, i ) );
		}
	}

	unsigned put( V3 p, V3 c, int mat ) {
		auto v = vertex( base + p, up, c, mat );
		if ( mat == District ) {
			v.uv.w = -1;
			v.n.w = .87f;
		}
		v.n.xyz = V3{};
		m.vertices.push_back( v );
		return unsigned( m.vertices.size() - 1 );
	}
	void triangle( unsigned a, unsigned b, unsigned c ) {
		const V3 p = m.vertices[a].p.xyz;
		const V3 n = simd_normalize( simd_cross( m.vertices[b].p.xyz - p, m.vertices[c].p.xyz - p ) );
		for ( unsigned i : { a, b, c } )
			m.vertices[i].n.xyz += n;
		m.indices.insert( m.indices.end(), { a, b, c } );
	}
	void strip( unsigned a, unsigned b, unsigned c, unsigned d ) {
		triangle( a, b, c );
		triangle( a, c, d );
	}
	void finish( size_t first ) {
		for ( size_t i = first; i < m.vertices.size(); ++i )
			m.vertices[i].n.xyz = simd_normalize( m.vertices[i].n.xyz );
	}

	// Root sides enter the soil. The first transverse row is buried
	// in the bole. The raised run terminates inside its collision box.
	void buttress( unsigned k ) {
		const auto v = key.part( 20 + k );
		const unsigned i = ( pressure + k ) % sides, j = ( i + 1 ) % sides;
		const V3 target = .5f * ( inner[i] + inner[j] );
		const float end = simd_length( target );
		const V3 d = target / end, left{ -d.y, d.x, 0 };
		const float bend = 3.2f * ( 2 * v.unit( 1 ) - 1 );
		const float strength = k ? .62f + .22f * v.unit( 2 ) : .92f + .08f * age;
		const bool scar = !k && age > .36f;
		constexpr float buried = .08f;
		const float radius[]{ 13, 29, 36, 39, end - 4, end + .72f };
		const float high[]{ 24, 18 * strength, 8.4f * strength, 1.82f, 1.47f * strength, buried };
		const float half[]{ 6, 12 * strength, 9 * strength, 5.2f * strength, 3.3f, 1.83f };
		const float sweep[]{ 0, bend * .82f, bend, bend * .85f, bend * .23f, 0 };
		const unsigned count = close ? 5 : 3;
		unsigned prior = 0;
		for ( unsigned r = 0; r < std::size( radius ); ++r ) {
			if ( !close && r == 4 )
				continue;
			const auto first = unsigned( m.vertices.size() );
			for ( unsigned h = 0; h < count; ++h ) {
				const float t = 2.f * h / ( count - 1 ) - 1;
				const bool cut = scar && ( r == 1 || r == 2 );
				const float roll = t == 0				? ( cut && close ? .68f : 1.f )
								   : std::abs( t ) == 1 ? 0.f
														: ( cut ? .98f : .68f ) + .11f * t;
				const float z = buried + ( high[r] - buried ) * roll;
				const float side = sweep[r] + t * half[r];
				const V3 p = radius[r] * d + left * side + z * up;
				// A bruised trough between two higher rolls of callus.
				const V3 wood = cut && t == 0 ? V3{ .129f, .069f, .027f } : bark;
				const float grime = r > 2 ? .58f : .84f;
				const auto id = put(
					p, wood * ( grime + .24f * v.unit( 3 + r, close ? h : 2 * h ) ) * ( .48f + .76f * roll ),
					Wood );
				m.vertices[id].uv.xy = .01f * V2{ radius[r], side };
				if ( prior && h )
					strip( prior + h - 1, id - 1, id, prior + h );
			}
			prior = first;
		}
		if ( k )
			return;

		// The smaller lateral emerges from the interior of the parent fold,
		// then crosses the last hand's breadth of soil toward one joint.
		const float hand = v.pick( 12, 2 ) ? 1.f : -1.f;
		const V3 start = 37 * d + bend * left;
		const V3 toe = target + .31f * hand * ( inner[j] - inner[i] );
		const V3 span = toe - start;
		const V3 across = simd_normalize( simd_cross( up, span ) );
		const V3 points[]{ start, start + .43f * span + hand * .83f * across, toe };
		const unsigned first = unsigned( m.vertices.size() );
		for ( unsigned r = 0; r < 3; ++r )
			for ( int h = -1; h <= 1; ++h ) {
				const float z = h ? buried : r == 0 ? 1.2f : r == 1 ? 1.51f : buried;
				const V3 p = points[r] + across * ( h * ( 2.2f - .57f * r ) ) + up * z;
				const auto id = put( p, bark * ( h ? .37f : .95f ), Wood );
				if ( id >= first + 3 && h > -1 )
					strip( id - 4, id - 1, id, id - 3 );
			}
	}
	void roots() {
		const auto first = m.vertices.size();
		buttress( 0 );
		buttress( 2 + key.pick( 8, 2 ) );
		buttress( 5 + key.pick( 9, 2 ) );
		finish( first );
	}

	// Every stone has a buried foot, open mortar joints, a worn arris
	// and a separate cut top at close range. The break runs obliquely
	// through the thickness. A reset piece pitches back toward the slab.
	void sett( unsigned i, V2 low, V2 high, float lift, bool reset = false ) {
		const unsigned j = ( i + 1 ) % sides;
		auto point = [&]( float r, float s, float height ) {
			const float a = low.x + r * ( low.y - low.x ), b = high.x + r * ( high.y - high.x );
			const float u = a + s * ( b - a );
			const V3 p = inner[i] + u * ( inner[j] - inner[i] );
			const V3 q = outer[i] + u * ( outer[j] - outer[i] );
			return p + ( .931f * r ) * ( q - p ) + height * up;
		};
		const auto v = key.part( 50 + i );
		const V3 granite = reset			? V3{ .233f, .203f, .181f }
						   : v.pick( 0, 5 ) ? V3{ .128f, .138f, .152f }
											: V3{ .172f, .119f, .105f };
		const V3 tone = granite * ( .76f + .37f * v.unit( 1 ) );
		const float foot = .067f;
		const unsigned a = put( point( 0, 0, foot ), tone * .41f, Stone );
		put( point( 1, 0, foot ), tone * .64f, Stone );
		put( point( 1, 1, foot ), tone * .64f, Stone );
		put( point( 0, 1, foot ), tone * .41f, Stone );
		const float top = ( reset ? 1.08f : .82f + .23f * v.unit( 2 ) ) + lift;
		const float bevel = reset ? .061f : .078f + .055f * v.unit( 3 );
		if ( !close ) {
			put( point( .31f, bevel, top ), tone, Stone );
			put( point( .31f, 1 - bevel, top - .07f ), tone * .82f, Stone );
			triangle( a, a + 1, a + 4 );
			strip( a + 1, a + 2, a + 5, a + 4 );
			triangle( a + 2, a + 3, a + 5 );
			strip( a + 3, a, a + 4, a + 5 );
			return;
		}
		const V3 cap[]{ point( .08f, bevel, top ), point( .92f, bevel, .77f ), point( .92f, 1 - bevel, .82f ),
						point( .1f, 1 - bevel, top - .07f ) };
		for ( unsigned h = 0; h < 4; ++h )
			put( cap[h], tone * ( h == 0 || h == 3 ? 1.08f : .83f ), Stone );
		for ( unsigned h = 0; h < 4; ++h ) {
			const auto b = a + h, c = a + ( h + 1 ) % 4;
			strip( b, c, c + 4, b + 4 );
		}
		for ( unsigned h = 0; h < 4; ++h )
			put( cap[h], tone * ( .86f + .25f * v.unit( 4, h ) ), Stone );
		strip( a + 8, a + 9, a + 10, a + 11 );
	}

	void surround() {
		const auto first = m.vertices.size();
		const V3 soil{ .055f, .037f, .021f };
		const unsigned centre = put( up * 1.07f, soil * .57f, District );
		for ( unsigned i = 0; i < sides; ++i )
			put( outer[i] + .27f * up, soil * ( .63f + .48f * key.unit( 3, i ) ), District );
		for ( unsigned i = 0; i < sides; ++i ) {
			const unsigned j = ( i + 1 ) % sides;
			triangle( centre, centre + 1 + i, centre + 1 + j );
			// Turn the lip below the true paving grade. Never hover at the
			// water film and never introduce another pavement receiver.
			const auto a = put( outer[i] - up * .41f, soil, District );
			put( outer[j] - up * .41f, soil, District );
			put( outer[j] + up * .27f, soil, District );
			put( outer[i] + up * .27f, soil, District );
			strip( a, a + 1, a + 2, a + 3 );
			const V2 low{ .021f, .016f }, high{ .979f, .984f };
			if ( pressure != i || age < .22f )
				sett( i, low, high, pressure == i ? .24f : 0.f );
			else if ( key.pick( 11, 3 ) ) {
				sett( i, low, V2{ .468f, .577f }, .79f );
				sett( i, V2{ .532f, .612f }, high, .44f );
			} else {
				sett( i, low, V2{ .342f, .388f }, .32f );
				sett( i, V2{ .389f, .421f }, V2{ .604f, .674f }, 0, true );
				sett( i, V2{ .65f, .716f }, high, .17f );
			}
		}
		finish( first );
	}
};
