// Temporary row offsets in this parcel's construction buffer.
static constexpr unsigned yardPitch = 49;
uint32_t yardFirst[2]{};

// Two wider ends show where the walk fans out into the streets.
float gateSplay( float x ) const {
	const float s = std::max( 0.f, ( std::abs( x - 2500.f ) - 1304.f ) / 370.f );
	return 34.f * s * s;
}

// Mason, in parcel centimetres. The original street panel still bears the
// whole court. Replace its surface once, with no stacked or floating decals.
void burialGround( uint32_t seed, V3 paving ) {
	constexpr float left = 826, right = 4174, middle = 2570, depth = 1320;
	boundary( { span * .5f, ( span + 880 ) * .5f, -12 }, { span, span - 880, 24 }, Paving );
	auto outside = [&]( float x0, float x1, float y0, float y1 ) {
		face( { x0, y0, 0 }, { x1, y0, 0 }, { x1, y1, 0 }, { x0, y1, 0 }, paving, Paving );
	};
	outside( 0, span, 880, middle - depth );
	outside( 0, span, middle + depth, span );
	outside( 0, left, middle - depth, middle + depth );
	outside( right, span, middle - depth, middle + depth );

	// Rolled aggregate, twin dark tracks, flush edging, a broad turf
	// verge and a narrower trampled path between the two burial rows.
	constexpr float band[]{ 0,	 32,  56,  77,	100, 136, 149, 149, 153, 166,  170,	 194,  239, 293,
							395, 487, 550, 603, 643, 682, 743, 818, 975, 1081, 1182, 1260, 1320 };
	constexpr int count = int( yardPitch ) - 1;
	constexpr uint32_t pitch = count + 1;
	const V3 moss{ .033f, .083f, .032f }, hay{ .143f, .113f, .058f };
	const V3 stone{ .178f, .157f, .123f }, umber{ .079f, .054f, .033f };
	for ( int side : { -1, 1 } ) {
		const uint32_t first = uint32_t( mesh.vertices.size() );
		for ( unsigned j = 0; j < std::size( band ); ++j ) {
			if ( band[j] == 170 )
				yardFirst[side > 0] = uint32_t( mesh.vertices.size() );
			for ( int i = 0; i <= count; ++i ) {
				const uint32_t key = hash( int( seed & 65535 ) + side * int( j ), i );
				const uint32_t seam = hash( int( seed >> 16 ) + side, i );
				const float wear = float( key & 255 ) / 255;

				const float shift =
					i && i < count ? float( int( hash( int( seed & 65535 ), i ) % 29 ) - 14 ) : 0.f;
				const float x = left + ( right - left ) * float( i ) / count + shift;
				const float line = float( int( seam % 15 ) - 7 ) + gateSplay( x );
				const float d = band[j];
				const float edge =
					d < 136		? d * ( line / 136.f )
					: d <= 194	? line
					: d < depth ? 16 * ( wear - .5f ) + gateSplay( x ) * std::max( 0.f, ( 487.f - d ) / 293.f )
								: 0.f;
				const V3 p{ x, middle + side * ( d + edge ), 0 };
				V3 c;
				if ( d <= 136 ) {
					const float track = std::max( 0.f, 1.f - std::abs( d - 77.f ) / 35.f );
					c = stone + ( umber - stone ) * ( .08f + .31f * wear + .46f * track );
				} else if ( d <= 170 ) {
					c = d == 149 || d == 170 ? umber * .54f : ash * ( .96f + .049f * ( seam % 9 ) );
				} else {
					const float mow = std::max( 0.f, 1.f - std::abs( d - 643.f ) / 108.f );
					const float cross =
						std::max( 0.f, 1.f - std::abs( std::remainder( x - 1313.5f, 387.f ) ) / 102.f );
					const float lane = std::max( mow, cross * .77f );
					const float dry = .08f + .47f * wear + .33f * lane;
					c = moss + ( hay - moss ) * dry;
					c *= ( .61f + float( ( key >> 16 ) % 11 ) * .071f ) * ( d > 1081 ? .68f : 1.f );
					c += lane * V3{ .042f, .025f, .018f };
				}
				const float dx = .012f * ( int( ( key >> 12 ) % 11 ) - 5 ),
							dy = .012f * ( int( ( key >> 21 ) % 11 ) - 5 );
				// The duplicate row forms a hard finish boundary, sharing
				// world-space metres with the adjacent road surface.
				const bool mineral = d < 149 || ( d == 149 && band[j - 1] != 149 );
				auto v = vertex( origin + p, simd_normalize( V3{ dx, dy, 1 } ), c, mineral ? Stone : District );
				v.uv.w = mineral ? -2.f : -1.f;
				v.n.w = d < 170 ? .79f : .89f;
				mesh.vertices.push_back( v );
				if ( i && j && d != band[j - 1] ) {
					const uint32_t a = first + ( j - 1 ) * pitch + i - 1, b = a + 1, c0 = a + pitch, e = c0 + 1;
					if ( side > 0 )
						mesh.indices.insert( mesh.indices.end(), { a, b, e, a, e, c0 } );
					else
						mesh.indices.insert( mesh.indices.end(), { a, e, b, a, c0, e } );
				}
			}
		}
	}
}

// Small tufts and low planting. Each blade is a closed triangular fold,
// irregularly yawed and bowed. Groups share the same root neighbourhood,
// with a shaded foot and light catching the ridge and dry tips.
void gardenTussock( V3 centre, uint32_t seed, float height, bool broad, bool close ) {
	const V3 up{ 0, 0, 1 };
	const V3 olive{ .052f, .112f, .036f }, rush{ .171f, .125f, .053f };
	const V3 boxleaf{ .028f, .079f, .041f };
	const unsigned blades = close ? 7 : 3;
	const float turn = float( seed % 37 ) * .17f;
	const auto s = planting::season( placement( StaticTile::source.uuid, centre ).part( 0x54555246 ) );
	for ( unsigned i = 0; i < blades; ++i ) {
		const auto h = hash( int( seed & 65535 ), int( i ) );
		const float angle = turn + 2.4f * i + .05f * ( ( h >> 10 ) % 9 );
		const V3 out{ cosf( angle ), sinf( angle ), 0 }, across{ -out.y, out.x, 0 };
		const float rise = height * ( .52f + .053f * ( h % 10 ) ) * planting::lift( s, h, broad );
		const float reach = height * ( .19f + .061f * ( ( h >> 7 ) % 8 ) );
		const V3 root = centre + out * ( 1.5f + float( ( h >> 15 ) % 7 ) );
		const V3 tip = root + out * reach + up * rise;
		const V3 ridge = root + .49f * ( tip - root ) + up * ( height * .13f );
		const V3 axis = simd_normalize( tip - root ), crease = simd_cross( axis, across );
		const float width = height * ( broad ? .162f : .065f );
		const V3 c =
			( broad ? boxleaf : ( h % 5 == 0 ? rush : olive ) ) * ( .68f + .087f * ( ( h >> 19 ) % 10 ) );
		const uint32_t a = uint32_t( mesh.vertices.size() );
		auto put = [&]( V3 p, V3 n, V3 colour ) {
			auto v = vertex( origin + p, n, colour, District );
			v.n.w = broad ? .61f : .78f;
			mesh.vertices.push_back( v );
		};
		put( root, -axis, c * .32f );
		put( ridge + width * across, simd_normalize( across + up * .47f ), c * .78f );
		put( ridge + crease * ( width * .51f ), crease, c * 1.43f );
		put( ridge - width * across, simd_normalize( up * .47f - across ), c );
		put( tip, axis, c * ( broad ? 1.27f : 1.65f ) );
		mesh.indices.insert( mesh.indices.end(), { a, a + 2, a + 1, a, a + 3, a + 2, a, a + 1, a + 3, a + 1,
												   a + 2, a + 4, a + 2, a + 3, a + 4, a + 3, a + 1, a + 4 } );
	}
}

// A rooted double pyramid with a folded section. The crease turns up
// between the side edges. The same topology can catch a chip of shale.
void vergeFold( V3 root, V3 rim, V3 ridge, V3 left, V3 tip, V3 colour, float roughness ) {
	const V3 axis = simd_normalize( tip - root );
	const V3 side = simd_normalize( rim - left );
	const V3 up = simd_normalize( simd_cross( axis, side ) );
	const auto a = uint32_t( mesh.vertices.size() );
	auto put = [&]( V3 p, V3 n, float tint ) {
		auto v = vertex( origin + p, n, colour * tint, District );
		v.n.w = roughness;
		mesh.vertices.push_back( v );
	};
	put( root, -axis, .34f );
	put( rim, simd_normalize( up + 1.25f * side ), .75f );
	put( ridge, up, 1.62f );
	put( left, simd_normalize( up - side ), .92f );
	put( tip, axis, 1.31f );
	mesh.indices.insert( mesh.indices.end(), { a, a + 2, a + 1, a, a + 3, a + 2, a, a + 1, a + 3, a + 1, a + 2,
											   a + 4, a + 2, a + 3, a + 4, a + 3, a + 1, a + 4 } );
}

// The seed spike keeps its projected shoulder at both levels. In the
// nearer clumps a second section carries the warm ring of dried florets.
void vergeSpike( V3 root, V3 drift, uint32_t key, bool close, const graph::LeafYear::Outputs& s ) {
	// Some dry ribwort heads persist above the low rosette after seed set.
	// Thin them with one stable threshold shared by both levels.
	const float rank = float( key & 65535 ) / 65536;
	if ( !s.ribwortBloom && rank >= s.seedLeft )
		return;
	const float lift = s.ribwortBloom ? 1.f : .56f + .31f * s.seedLeft;
	const V3 ray = drift * ( 3.f + key % 8 ) + V3{ 0, 0, ( 19.f + ( key >> 5 ) % 20 ) * lift };
	const V3 axis = simd_normalize( ray );
	const V3 u = simd_normalize( simd_cross( axis, V3{ 1, 0, 0 } ) ), v = simd_cross( axis, u );
	const V3 green = s.ribwortBloom ? V3{ .145f, .217f, .057f } : V3{ .161f, .123f, .066f };
	const V3 amber = s.ribwortBloom ? V3{ .59f, .329f, .073f } : V3{ .245f, .132f, .042f };
	const uint32_t base = uint32_t( mesh.vertices.size() );
	auto put = [&]( V3 p, V3 n, V3 rgb ) {
		auto out = vertex( origin + p, n, rgb, District );
		out.n.w = .72f;
		mesh.vertices.push_back( out );
	};
	put( root, -axis, green * .4f );
	const unsigned bands = close ? 2 : 1;
	for ( unsigned i = 0; i < bands; ++i ) {
		const bool shoulder = close && !i;
		const V3 centre = root + ray * ( shoulder ? .77f : .89f );
		for ( V3 n : { u, -.5f * u + .8660254f * v, -.5f * u - .8660254f * v } )
			put( centre + n * ( shoulder ? .51f : 1.17f ), n, shoulder ? green : amber );
	}
	const uint32_t top = base + 1 + 3 * bands;
	put( root + ray, axis, V3{ .176f, .066f, .025f } );
	for ( unsigned j = 0; j < 3; ++j ) {
		const uint32_t a = base + 1 + j, b = base + 1 + ( j + 1 ) % 3;
		const uint32_t c = a + 3 * ( bands - 1 ), d = b + 3 * ( bands - 1 );
		mesh.indices.insert( mesh.indices.end(), { base, b, a, c, d, top } );
		if ( close )
			mesh.indices.insert( mesh.indices.end(), { a, b, d, a, d, c } );
	}
}

// Two contact corners and a raised crease keep the lamina off the
// underlying plane. The prevailing fall direction belongs to the site.
void vergeFall( V3 root, V3 drift, uint32_t key ) {
	const V3 end = drift * ( 7.f + ( key >> 4 ) % 9 );
	const V3 across{ -.32f * end.y, .32f * end.x, 0 };
	const V3 c = ( key & 1 ? V3{ .347f, .139f, .036f } : V3{ .209f, .093f, .047f } ) *
				 ( .64f + .081f * ( ( key >> 7 ) % 8 ) );
	const V3 mid = root + end * .57f, up{ 0, 0, 1 };
	const auto i = uint32_t( mesh.vertices.size() );
	auto put = [&]( V3 p, V3 n, float tint ) {
		auto v = vertex( origin + p, simd_normalize( n ), c * tint, District );
		v.n.w = .74f;
		mesh.vertices.push_back( v );
	};
	put( root, up, .56f );
	put( mid - across, up - .12f * across, .85f );
	put( root + end + up * ( .75f + .25f * ( key % 9 ) ), up, 1.17f );
	put( mid + across + .62f * up, up + .17f * across, .63f );
	put( mid + 1.47f * up, up, 1.5f );
	mesh.indices.insert( mesh.indices.end(),
						 { i, i + 1, i + 4, i + 1, i + 2, i + 4, i + 2, i + 3, i + 4, i + 3, i, i + 4 } );
}

// Each run follows an increasing-X seam on level ground. The caller supplies
// a clear window for the clump. There are no boundaries or simulation state.
void yardEdge( std::span<const V3> kerb, float side, float low, float high, uint32_t seed, bool close ) {
	if ( kerb.size() < 2 || high - low < 56 || low < kerb.front().x || high > kerb.back().x )
		return;
	const V3 up{ 0, 0, 1 }, turf{ 0, side, 0 };
	auto toe = [&]( float x ) {
		const auto b =
			std::lower_bound( kerb.begin() + 1, kerb.end(), x, []( V3 p, float q ) { return p.x < q; } );
		const V3 a = *( b - 1 ), end = *b;
		return a + ( end - a ) * ( ( x - a.x ) / ( end.x - a.x ) );
	};
	const float centre = .5f * ( low + high );
	const float run = float( ( seed >> 5 ) % 87 ) - 43.f;
	const float lead = std::clamp( centre + run, low + 12, high - 12 );
	const float direction = lead < .5f * ( low + high ) ? 1.f : -1.f;
	const float spread = 18.f + float( ( seed >> 13 ) % 29 );
	const float fall = 2.68f + .08f * float( ( seed >> 21 ) % 9 );
	const V3 drift{ cosf( fall ), sinf( fall ), 0 };
	const float rank = .78f + .071f * ( seed % 8 );
	const auto s = planting::season( placement( StaticTile::source.uuid, toe( lead ) ).part( 0x524942 ) );
	vergeSpike( toe( lead ), drift, seed, close, s );
	for ( int group = 0; group < ( close ? 3 : 1 ); ++group ) {
		const bool broad = !group;
		const float offset = group == 2 ? 1.73f * spread : group * spread;
		const float x = std::clamp( lead + direction * offset, low + 5, high - 5 );
		const float out = group == 2 ? 23.f + ( seed >> 10 ) % 18 : 0;
		const unsigned count = !close ? 3 : broad ? 6 : 4;
		for ( unsigned i = 0; i < count; ++i ) {
			const uint32_t h = hash( int( seed & 65535 ) + 7 * group, int( i ) );
			const float phase = 2.4f * i + .19f * ( ( h >> 11 ) % 9 ) + .38f * ( seed % 19 );
			const V3 root = toe( x + float( i ) * 1.41f - 3.6f ) + turf * out;
			const V3 radial{ cosf( phase ), .68f * sinf( phase ), 0 };
			const V3 reach = radial * ( 10.f + h % 10 ) + drift * ( broad ? 1.f : 4.f ) + turf * 4;
			const V3 lateral = simd_normalize( simd_cross( up, reach ) );
			const float rise = rank * ( broad ? 4.f + ( h >> 8 ) % 7 : 12.f + ( h >> 7 ) % 16 ) *
							   planting::lift( s, h, broad );
			const float half = broad ? 2.47f + .19f * ( ( h >> 5 ) % 9 ) : 1.04f + .12f * ( h % 6 );
			const V3 tip = root + reach + up * rise;
			const V3 mid = root + .57f * reach + up * ( .58f * rise + ( broad ? 3.49f : 2.7f ) );
			const V3 c = broad		  ? V3{ .086f, .193f, .052f }
						 : h % 4 == 1 ? V3{ .276f, .174f, .056f }
									  : V3{ .117f, .158f, .042f };
			vergeFold( root, mid + lateral * half, mid + up * ( half * .56f ), mid - lateral * half, tip,
					   c * ( .63f + .067f * ( ( h >> 15 ) % 10 ) ), .68f );
		}
	}
	if ( !close )
		return;
	for ( int j = 0; j < 4; ++j ) {
		const auto h = hash( int( seed >> 16 ) + 713, j );
		const float angle = fall + .044f * float( int( h % 19 ) - 9 );
		const V3 lean{ cosf( angle ), sinf( angle ), 0 };
		const float x = std::clamp( lead, low + 27, high - 27 ) + ( j - 1.5f ) * 15;
		vergeFall( toe( x ) + turf * float( ( h >> 7 ) % 16 ), lean, h );
		const V3 root = toe( x + 3.4f ) - turf * ( 2.f + ( h >> 18 ) % 8 );
		const V3 chip = lean * ( 2.36f + .39f * ( h % 8 ) );
		const V3 lateral{ -.32f * chip.y, .32f * chip.x, 0 };
		const V3 mid = root + chip * .45f + up * .25f;
		vergeFold( root, mid + lateral, mid + up * ( .61f + .11f * ( h % 8 ) ), mid - lateral, root + chip,
				   h % 3 ? V3{ .132f, .114f, .093f } : V3{ .242f, .206f, .169f }, .82f );
	}
}

void gardenMargins( float side, uint32_t key, bool close ) {
	const uint32_t base = yardFirst[side > 0];
	std::array<V3, yardPitch> kerb;
	for ( unsigned i = 0; i < yardPitch; ++i )
		kerb[i] = mesh.vertices.at( base + i ).p.xyz - origin;
	const float lamp = 2500 + 1472 * side;
	for ( int i = 0; i < 8; ++i ) {
		const float centre = 1120.f + 387.f * i;
		const float low = std::max( centre - 65.f, lamp < centre ? lamp + 59.f : kerb.front().x + 22.f );
		const float high = std::min( centre + 65.f, lamp > centre ? lamp - 59.f : kerb.back().x - 22.f );
		const auto h = hash( int( key & 65535 ) + ( side > 0 ? 1367 : -109 ), i + int( key >> 16 ) );
		yardEdge( kerb, side, low, high, h, close );
	}
}

// The trunk stays in its original wood contact. A dense, uneven low
// collar of evergreen leaves sits in the sheltered turf at the roots.
void yewFoot( V3 foot, uint32_t key, bool close ) {
	for ( int i = 0; i < 10; i += close ? 1 : 2 ) {
		const uint32_t h = hash( int( key & 65535 ), i );
		const float angle = .62831853f * i + .031f * ( key % 19 );
		const V3 out{ cosf( angle ), sinf( angle ), 0 };
		gardenTussock( foot + out * ( 41.f + float( h % 9 ) ), h, 24.f + float( ( h >> 11 ) % 23 ), true,
					   close );
	}
}

// Five folded sepals around a warm throat in a maintained bed. The
// outer tips leave the flower within a 30 cm clump.
void winterRose( V3 foot, V3 front, uint32_t key ) {
	const V3 up{ 0, 0, 1 }, right = simd_cross( up, front );
	const auto site = placement( StaticTile::source.uuid, foot ).part( 0x524f5345 );
	const auto s = planting::season( site );
	if ( !s.roseBloom && !s.roseFruit )
		return;
	const float length = ( 19.f + key % 7 ) * ( s.roseFruit ? 1.f : .82f );
	const V3 bloom = foot + up * length + front * ( 3.f + float( ( key >> 8 ) % 4 ) );
	beam( foot, bloom, .86f, { .067f, .114f, .036f }, District );
	const V3 n = simd_normalize( up + front * ( s.roseFruit ? .4f : .82f ) );
	const V3 vertical = simd_cross( n, right );
	const V3 fresh = key % 3 ? V3{ .702f, .643f, .523f } : V3{ .636f, .407f, .341f };
	const V3 petal = s.roseFruit ? V3{ .162f, .241f, .061f } * ( .8f + .32f * site.unit( 1 ) ) : fresh;
	const V3 centre = s.roseFruit ? V3{ .116f, .197f, .041f } : V3{ .52f, .31f, .063f };
	const uint32_t start = uint32_t( mesh.vertices.size() );
	mesh.vertices.push_back( vertex( origin + bloom, n, centre, District ) );
	for ( unsigned i = 0; i < 10; ++i ) {
		const float angle = .2f * ( key % 19 ) + pi * i * .2f;
		const V3 radial = cosf( angle ) * right + sinf( angle ) * vertical;
		const float radius = ( i % 2 ? 2.5f : 4.f ) * ( s.roseFruit ? 1.17f : 1.f );
		const V3 p = bloom + radial * radius + n * ( i % 2 ? 1.f : 2.2f ) * ( s.roseFruit ? .21f : 1.f );
		mesh.vertices.push_back( vertex( origin + p, simd_normalize( n - .5f * radial ),
										 petal * ( i % 2 ? .68f : 1.f ), District ) );
		mesh.indices.insert( mesh.indices.end(), { start, start + 1 + i, start + 1 + ( i + 1 ) % 10 } );
	}
	if ( !s.roseFruit )
		return;
	// The green, spread sepals persist around a small head of follicles.
	// Each emerges at the old flower centre and ends in its own beak.
	for ( unsigned i = 0; i < 3; ++i ) {
		const float a = site.unit( 2 ) * 2 * pi + i * ( 2 * pi / 3 );
		const V3 ray = cosf( a ) * right + sinf( a ) * vertical;
		const V3 side = simd_cross( n, ray );
		const V3 tip = bloom + ray * 1.18f + n * ( 3.f + 1.83f * site.unit( 3, i ) );
		const V3 mid = bloom + .49f * ( tip - bloom ) + .16f * ray;
		const V3 rim = .43f * side;
		vergeFold( bloom, mid - rim, mid + .51f * ray, mid + rim, tip, centre * 1.13f, .651f );
	}
}

// A continuous sloping reveal seals the old box. The ledger or planting
// medium finishes at the same 30 cm height as every votive and cut stem.
void ledger( V3 foot, V3 front, V3 mass, V3 trim, uint32_t key, bool planted, bool close ) {
	const V3 up{ 0, 0, 1 };
	const auto base = mesh.vertices.size();
	box( foot + 14 * up, { 138, 253, 28 }, mass * .66f );
	for ( size_t i = base; i < mesh.vertices.size(); ++i ) {
		auto& v = mesh.vertices[i];
		if ( v.p.z < 1.f )
			v.c.xyz *= V3{ .39f, .49f, .37f };
	}
	const V3 centre = foot + 30 * up + front * 16;
	const V3 fill = planted ? V3{ .057f, .036f, .019f } : mass * ( .63f + .075f * ( ( key >> 19 ) % 6 ) );
	auto corner = []( int i ) { return V3{ i == 0 || i == 3 ? -1.f : 1.f, i < 2 ? -1.f : 1.f, 0 }; };
	for ( int i = 0; i < 4; ++i ) {
		const V3 a = corner( i ), b = corner( ( i + 1 ) % 4 );
		const V3 outer = foot + 30 * up;
		const V3 low = foot + 27.5f * up;
		const V3 a0 = outer + a * V3{ 65, 122, 0 }, b0 = outer + b * V3{ 65, 122, 0 };
		const V3 a1 = centre + a * V3{ 52, 81, 0 }, b1 = centre + b * V3{ 52, 81, 0 };
		const float wear = .54f + .07f * ( ( key >> ( i * 4 ) ) % 6 );
		face( low + a * V3{ 68, 125, 0 }, low + b * V3{ 68, 125, 0 }, b0, a0, trim * wear, District );
		face( a0, b0, b1, a1, planted ? trim * wear : mass * wear, District );
	}
	face( centre + V3{ -52, -81, 0 }, centre + V3{ 52, -81, 0 }, centre + V3{ 52, 81, 0 },
		  centre + V3{ -52, 81, 0 }, fill, District );
	if ( !close )
		return;
	// Short exposed iron cramps turn the corners of a few chest tombs.
	if ( !planted && ( key >> 5 ) % 4 == 0 ) {
		const float sign = key & 1 ? 1.f : -1.f;
		const V3 corner = foot + front * 126.5f + V3{ sign * 69, 0, 18 };
		const V3 oxide{ .084f, .047f, .027f };
		box( corner - V3{ sign * 8, 0, 0 }, { 17, 1.6f, 3.5f }, oxide, Metal );
		box( corner - front * 8, { 1.6f, 15, 3.5f }, oxide, Metal );
	}
	if ( ( key & 3 ) != 1 )
		box( foot + 8 * up, { 141, 256, 5 }, trim * .49f, District );
	if ( planted ) {
		for ( float sign : { -1.f, 1.f } )
			box( foot + 30 * up + V3{ sign * 58, 0, 0 }, { 7, 236, 1.6f }, trim * .64f, District );
	} else if ( ( key >> 13 ) % 3 == 0 ) {
		// Shallow inlay on a minority of unplanted stones. Leave a clear
		// strip on the left for the votive and on the right for offerings.
		const V3 stem = centre + up * .3f - V3{ 14, 0, 0 };
		box( stem, { 5, 113, .8f }, trim * .91f, District );
		for ( float sign : { -1.f, 1.f } )
			box( stem - 26 * front + V3{ sign * 12, 0, 0 }, { 19, 6, .8f }, trim * .91f, District );
	}
}

// Overgrown edges, clipped plots with winter roses, occasional unplanted
// and swept kerbs. Leave the central gravel walk and its lamps clear.
void gravePlanting( V3 foot, V3 front, uint32_t key, bool planted, bool close ) {
	const V3 up{ 0, 0, 1 }, right{ 1, 0, 0 };
	if ( planted ) {
		for ( int i = 0; i < 4; ++i ) {
			const auto h = hash( int( key >> 16 ), i );
			const V3 p = foot + 30 * up + ( i * 32.f - 33.f ) * front + right * float( int( h % 41 ) - 20 );
			gardenTussock( p, h, 14.f + float( ( h >> 10 ) % 11 ), true, close );
			if ( i != 1 && ( close || i == 2 ) )
				winterRose( p, front, h );
		}
	} else if ( ( key >> 5 ) % 4 == 0 )
		return;
	const auto site = placement( StaticTile::source.uuid, foot ).part( 0x53574152u );
	planting::sward::ledgerEdge( mesh, foot, front, planted, close, site,
								 [&]( V3 p, V3 n, V3 c ) { return vertex( origin + p, n, c, District ); } );
}

// Read only the geometry just issued for one marker. Darken the protected
// undersides and the damp band by the foot without painting the fresh cut.
void gravePatina( size_t first, float height, uint32_t key ) {
	const float intensity = .47f + .046f * ( ( key >> 22 ) % 11 );
	for ( size_t i = first; i < mesh.vertices.size(); ++i ) {
		auto& v = mesh.vertices[i];
		const float foot = std::clamp( ( 68.f - v.p.z ) / 36.f, 0.f, 1.f );
		const float drip = std::clamp( 1.f - std::abs( v.p.z - height ) / 11.f, 0.f, 1.f );
		const float crust = std::clamp( -v.n.z, 0.f, 1.f );
		v.c.xyz *= V3{ 1, 1, 1 } - intensity * ( foot * V3{ .48f, .31f, .45f } + drip * V3{ .21f, .21f, .18f } +
												 crust * V3{ .25f, .23f, .19f } );
	}
}
