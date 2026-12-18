// Inside Mason. A bed is the intersection of the vertical face and a
// returning surface. Local y runs away from that return, z out of the wall.
struct Cleft {
	Mason& mason;
	V3 foot, along, spread, out;
	Variation site;
	environment::Upkeep age;
	bool close;
	static constexpr V3 front{ 0, 0, 1 };

	Cleft( Mason& m, V3 seam, V3 normal, bool overhead, Variation key )
		: mason( m ), foot( seam ), along( V3{ -normal.y, normal.x, 0 } * ( overhead ? -1.f : 1.f ) ),
		  spread{ 0, 0, overhead ? -1.f : 1.f }, out( normal ), site( key ),
		  age( environment::Upkeep::existing( key ) ), close( m.detail == 0 ) {}
	V3 turn( V3 v ) const { return v.x * along + v.y * spread + v.z * out; }
	uint32_t point( V3 local, V3 n, V3 dye, float rough, bool humus = false ) const {
		auto v = vertex( mason.origin + ( foot + turn( local ) ), simd_normalize( turn( n ) ), dye, District );
		if ( humus ) {
			v.uv.xy = .01f * V2{ out.x ? v.p.y : v.p.x, v.p.z };
			v.uv.w = -1;
		}
		v.n.w = rough;
		const auto first = uint32_t( mason.mesh.vertices.size() );
		mason.mesh.vertices.push_back( v );
		return first;
	}
	void face( uint32_t a, uint32_t b, uint32_t c ) const {
		mason.mesh.indices.insert( mason.mesh.indices.end(), { a, b, c } );
	}
	void span( uint32_t a, uint32_t b ) const {
		face( a, a + 1, b + 1 );
		face( a, b + 1, b );
	}
	// Existing deposit means a potential soil reservoir. Aspect is a weak
	// modifier. A dry, clean joint remains bare even on the shaded side.
	float available( float overhang, bool canal ) const {
		const float shade = .5f + .5f * out.y;
		return .46f * age.deposit + .32f * age.waterline + .065f * shade +
			   .075f * std::min( overhang / 10, 1.f ) + ( canal ? .085f : 0.f );
	}
	// Two buried edges. The projecting lip and the upright intersect
	// this sloping pocket. Its centre always covers the plant's origin.
	void soil() const {
		const int step = close ? 1 : 2;
		const float half = 6.4f + 4 * age.deposit;
		uint32_t prior = 0;
		for ( int j = -4; j <= 4; j += step ) {
			const auto v = site.part( 30 + j );
			const float u = j * .25f, x = half * u;
			const float bulge = 1 - u * u;
			const V3 green{ .053f, .113f, .031f }, earth{ .128f, .074f, .028f };
			const V3 pigment = earth + ( green - earth ) * ( .24f + .58f * v.unit( 1 ) );
			const float height = 1.2f + bulge * ( 4.2f + 2 * v.unit( 2 ) );
			const float depth = -.55f + bulge * ( 4.2f + .9f * v.unit( 3 ) );
			const auto a = point( V3{ x, -.62f, depth }, V3{ u * .4f, .46f, 1 }, pigment, .84f, true );
			point( V3{ x, height, -.69f }, V3{ u * .6f, 1, .34f }, pigment * .54f, .84f, true );
			if ( j != -4 )
				span( a, prior );
			prior = a;
		}
	}

	// Alternating juvenile ivy blades. Six contour points survive into
	// the next level. The secondary lobes fold back around a raised vein.
	void blade( V3 seat, float side, float size, const Variation& key, bool worn ) const {
		const float a = side * ( .36f + .87f * key.unit( 1 ) );
		const V3 axis{ sinf( a ), cosf( a ), 0 }, cross{ -axis.y, axis.x, 0 };
		const V3 pale{ .094f, .181f, .059f }, green{ .031f, .092f, .045f }, autumn{ .206f, .105f, .029f };
		const V3 tone =
			( worn ? autumn : green + ( pale - green ) * key.unit( 2 ) ) * ( .81f + .43f * key.unit( 3 ) );
		const V3 petiole = axis * ( .32f * size ) + front * ( 1.55f + key.unit( 4 ) );
		const V3 start = seat + petiole;
		const auto stalk = point( seat, front, tone * .48f, .67f );
		point( seat + petiole * .55f - .34f * cross, front - .35f * cross, tone, .67f );
		point( start, front, tone * .92f, .67f );
		point( seat + petiole * .46f + .35f * cross, front + .35f * cross, tone * 1.29f, .67f );
		face( stalk, stalk + 1, stalk + 2 );
		face( stalk, stalk + 2, stalk + 3 );
		constexpr V2 shape[]{ { 0, 0 }, { .04f, -.38f }, { .24f, -.26f }, { .44f, -.57f }, { .57f, -.22f },
							  { 1, 0 }, { .56f, .23f },	 { .42f, .52f },  { .24f, .24f },  { .015f, .34f } };
		const float roll = key.unit( 5 ) - .5f;
		const auto rib =
			point( start + size * .39f * axis + 1.38f * front, front - axis * .17f, tone * 1.62f, .43f );
		unsigned count = 0;
		for ( unsigned i = 0; i < 10; ++i ) {
			if ( !close && ( i == 1 || i == 2 || i == 8 || i == 9 ) )
				continue;
			const V2 q = shape[i];
			const float x = q.x * ( worn && i == 5 ? .67f : 1.f );
			const float y = q.y * ( .88f + .25f * key.unit( 6, i ) );
			const float twist = y * roll * 2.7f + x * ( .94f * key.unit( 7, i ) - .39f );
			const V3 p = start + size * ( axis * x + cross * y ) + front * twist;
			point( p, front + cross * ( 1.13f * y - roll * .33f ) + axis * ( x - .34f ),
				   tone * ( .73f + .47f * key.unit( 8, i ) ), .43f );
			++count;
		}
		for ( unsigned i = 0; i < count; ++i )
			face( rib, rib + 1 + i, rib + 1 + ( i + 1 ) % count );
	}

	// A narrow woody ridge with two rows of attachment against the wall.
	// Secondary shoots start on real nodes of the primary, even at LOD 1.
	void ivy() const {
		soil();
		const float drift = site.pick( 81, 2 ) ? 1.f : -1.f;
		const float height = 115 + 42 * site.unit( 82 );
		const float lean = drift * ( 16 + 29 * site.unit( 83 ) );
		auto main = [&]( int i ) {
			const float t = i / 12.f;
			const float x = t * lean + 12 * sinf( 5 * t ) + ( i ? 4 * site.unit( 84, i ) - 2 : 0 );
			return V3{ x, -.52f + height * t, 1.24f - .49f * t };
		};
		const V3 bark{ .094f, .058f, .026f };
		const int step = close ? 1 : 2;
		for ( int j = 0; j < 4; ++j ) {
			const auto branch = site.part( 100 + j );
			const float sign = j & 1 ? drift : -drift;
			const V3 base = main( 2 * j + 2 );
			const int last = j ? 6 : 12;
			const float reach = 41 + 24 * branch.unit( 1 );
			const float rise = 16 + 14 * branch.unit( 2 );
			uint32_t prior = 0;
			for ( int i = 0; i <= last; i += step ) {
				const float t = float( i ) / last;
				const auto v = branch.part( 20 + i );
				const V3 p =
					j ? base + V3{ sign * reach * t, rise * t + 7 * sinf( 4.3f * t ), -.24f * t } : main( i );
				const float width = ( j ? .66f : 1.04f ) * ( 1 - .37f * t );
				const V3 widthAxis = j ? V3{ .25f, -sign, 0 } : V3{ 1, 0, 0 };
				const V3 back{ p.x, p.y, -.39f };
				const auto a = point( back - widthAxis * width, front - widthAxis, bark * .6f, .67f );
				point( p, front, bark * ( .94f + .58f * v.unit( 1 ) ), .67f );
				point( back + widthAxis * width, front + widthAxis, bark * .73f, .67f );
				if ( i ) {
					span( prior, a );
					span( prior + 1, a + 1 );
				}
				prior = a;
				if ( !i || ( i == 3 && j && age.lost == unsigned( j ) ) )
					continue;
				const float hand = ( i + i / 2 + j ) & 1 ? -1.f : 1.f;
				const float size = ( 8.1f + 3.5f * v.unit( 2 ) ) * ( 1 - .23f * t );
				blade( p, hand, size, v.part( 10 ), age.lost && ( i + 3 * j ) % 8 == int( age.lost - 1 ) );
				if ( close && !j && i % 2 == 0 )
					blade( p, -hand, .68f * size, v.part( 11 ), false );
			}
		}
	}

	// A simple heart-based, entire blade with rolled edges. The tear
	// changes the end of the same frond at both resolutions.
	void tongue( V3 seat, float angle, float size, const Variation& v, bool torn ) const {
		const V3 axis{ sinf( angle ), cosf( angle ), 0 }, across{ axis.y, -axis.x, 0 };
		const V3 fresh{ .069f, .202f, .045f }, old{ .205f, .144f, .047f };
		const V3 green = ( torn ? old : fresh ) * ( .68f + .51f * v.unit( 1 ) );
		const float width = 1.64f + .76f * v.unit( 2 );
		const float lean = 2.5f * ( v.unit( 3 ) - .5f );
		auto line = [&]( float t ) {
			return seat + t * size * axis + across * ( lean * t * t ) + front * ( t * ( 10.4f - 5.8f * t ) );
		};
		auto prior = point( seat, front, green * .37f, .53f );
		for ( int j = close ? 1 : 2; j < 6; j += close ? 1 : 2 ) {
			const float t = j / 6.f;
			const V3 mid = line( t );
			const float w = width * ( 1.04f - .64f * t * t ) * ( .81f + .24f * v.unit( 4, j ) );
			const float wave = .57f * sinf( 10.f * t + v.unit( 5 ) * 3 );
			const V3 base = mid - axis * ( j == 1 ? 1.62f : 0.f );
			const auto a = point( base - w * across + wave * front, front - .48f * across, green * .88f, .53f );
			point( mid + front * .73f, front - axis * .21f, green * 1.35f, .53f );
			point( base + w * across - wave * front, front + .56f * across, green, .53f );
			if ( j <= ( close ? 1 : 2 ) ) {
				face( prior, a + 1, a );
				face( prior, a + 2, a + 1 );
			} else {
				span( prior, a );
				span( prior + 1, a + 1 );
			}
			prior = a;
		}
		const auto tip = point( line( torn ? .91f : 1.f ) + ( torn ? across * .85f : V3{} ),
								front + .35f * axis, green * .72f, .53f );
		face( prior, prior + 1, tip );
		face( prior + 1, prior + 2, tip );
	}

	// A much smaller spray with a dark rachis and paired blunt groups
	// of pinnae. Missing groups expose the shaft instead of a cutout.
	void spleenwort( V3 seat, float sign, const Variation& v ) const {
		const float length = 9 + 5 * v.unit( 1 );
		const V3 axis{ sign * .81f, .586f, 0 }, across{ axis.y, -axis.x, 0 };
		auto line = [&]( float t ) {
			return seat + axis * ( length * t ) + across * ( 1.29f * t * t ) + front * ( 5 * t - 2 * t * t );
		};
		const V3 dark{ .046f, .022f, .013f }, green{ .097f, .195f, .069f };
		uint32_t prior = 0;
		for ( int j = 0; j <= 4; ++j ) {
			const V3 base = line( .25f * j );
			const auto first = point( base - .15f * across, front, dark, .64f );
			point( base + .15f * across, front, dark * 1.62f, .64f );
			if ( j )
				span( prior, first );
			prior = first;
			if ( !j )
				continue;
			for ( int side : { -1, 1 } ) {
				if ( j == 2 && side < 0 && age.lost )
					continue;
				const V3 d = side * across;
				const float w = .66f + .42f * v.unit( 7 + side, j );
				const V3 leaf = base + .15f * d;
				const auto b = point( leaf, front, green * .67f, .64f );
				point( leaf + w * d - axis * .31f, front + .64f * d, green, .64f );
				point( leaf + w * d + axis * .32f + front * .23f, front + .32f * d, green * 1.36f, .64f );
				point( leaf + axis * .43f, front, green * .81f, .64f );
				face( b, side > 0 ? b + 1 : b + 3, b + 2 );
				face( b, b + 2, side > 0 ? b + 3 : b + 1 );
			}
		}
	}
	void fan( bool canal ) const {
		soil();
		const V3 heart{ 0, 1, 1.12f };
		const unsigned total = close ? 5 - ( age.lost != 0 ) : 3;
		constexpr float angle[]{ .06f, -.77f, .96f, -.33f, .62f };
		for ( unsigned i = 0; i < total; ++i ) {
			const auto v = site.part( 300 + i );
			const float tilt = ( angle[i] + .18f * ( v.unit( 1 ) - .5f ) ) * ( canal ? .63f : 1.f );
			const float size = ( 22 + 5 * v.unit( 2 ) - 1.64f * i ) * ( canal ? .74f : 1.f );
			tongue( heart, tilt, size, v, age.lost && i == age.lost % 3 );
		}
		if ( close ) {
			spleenwort( heart, 1, site.part( 410 ) );
			if ( age.waterline > .42f )
				spleenwort( heart, -1, site.part( 411 ) );
		}
	}
};

void churchyardClefts( float side ) {
	if ( detail > 1 )
		return;
	const V3 into{ 0, -side, 0 };
	const auto wall = placement( resources::Quarry::Stock.uuid, V3{ 2500, 2570, 0 } ).part( 0x4645524e );
	const bool east = wall.pick( 1, 2 );
	const float y = 2570 + side * ( 1320 - 24 );
	auto joint = [&]( bool upper ) {
		const V3 seam{ ( upper == east ? 2730.f : 1400.f ) + 780 * wall.unit( upper ? 2 : 3 ), y,
					   upper ? 183.f : 0.f };
		const auto key = placement( resources::Quarry::Stock.uuid, seam ).part( 0x495659u );
		return Cleft( *this, seam, into, upper, key );
	};
	if ( side == ( wall.pick( 4, 3 ) ? -1.f : 1.f ) ) {
		const auto bed = joint( false );
		if ( bed.available( 0, false ) > .26f )
			bed.ivy();
	}
	const auto lip = joint( true );
	if ( lip.age.deposit > .24f && lip.available( 13.5f, false ) > .51f )
		lip.fan( false );
}

void bridgeCleft( V3 foot, float sign, float hand ) {
	if ( detail > 1 )
		return;
	const auto source = resources::Quarry::Dressed.uuid;
	const auto bank = placement( source, V3{ foot.x, 2535, 0 } ).part( 0x53504c45u );
	if ( hand != ( bank.pick( 1, 2 ) ? 1.f : -1.f ) )
		return;
	const V3 normal{ -sign, 0, 0 };
	const V3 seam = foot + 25 * normal + V3{ 0, -hand * 3, 115.5f };
	const Cleft lip( *this, seam, normal, true, placement( source, seam ).part( 0x42524944u ) );
	if ( lip.age.deposit > .24f && lip.available( 5.5f, true ) > .48f )
		lip.fan( true );
}
