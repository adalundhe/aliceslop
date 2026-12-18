// North wall of the Widow's gallery. Built once with the chapel parcel.
// The stair and the floor under it both remain open to the wall. Keep
// the relief below 25 cm and out of the rail.
void choirDetail() {
	const V3 across{ 1, 0, 0 }, up{ 0, 0, 1 };
	const V3 walnut{ .209f, .093f, .046f }, brass{ .56f, .301f, .102f };
	const V3 madder{ .151f, .035f, .027f }, holly{ .025f, .077f, .073f };

	// A raised edge and a gouged centre catch light from opposite sides.
	// The same three-leaf cut is repeated in the sill brackets.
	auto flower = [&]( V3 c, float r, int petals, V3 rim, int material, float slope = 0 ) {
		const int cuts = 6 * petals;
		const V3 relief{ 0, -.13f * r, 0 };
		auto leaf = [&]( int i ) {
			const float a = 2 * pi * i / cuts;
			const V3 axis{ 0, slope, 1 };
			return ( axis * cosf( a ) - across * sinf( a ) ) * ( r * ( .79f + .21f * cosf( petals * a ) ) );
		};
		for ( int i = 0; i < cuts; ++i ) {
			const V3 a = leaf( i ), b = leaf( i + 1 );
			const V3 p = c + relief + a * .77f, q = c + relief + b * .77f;
			face( c + a, c + b, q, p, rim, material );
			face( p, q, c, c, rim * .58f, material );
		}
	};

	// Eight blind choir stalls below the three west lights. The crest
	// continues level along the gallery, like a single carved stringcourse.
	box( { 1724, 3745, 252 }, { 1200, 11, 284 }, oak, Wood );
	for ( float h : { 120.f, 382.f } ) {
		box( { 1724, 3740, h }, { 1200, 19, 18 }, walnut, Wood );
		box( { 1724, 3729, h + 2 }, { 1200, 4, 3 }, brass, Metal );
	}
	box( { 2474, 3744, 403 }, { 2700, 13, 23 }, oak, Wood );
	box( { 2474, 3741, 416 }, { 2700, 20, 7 }, limestone );
	box( { 2474, 3732, 404 }, { 2700, 6, 4 }, copper, Metal );
	for ( int bay = 0; bay < 8; ++bay ) {
		const float x = 1199.f + 150 * bay;
		const V3 field = bay % 3 == 1 ? holly : madder;
		box( { x, 3739, 251 }, { 135, 6, 243 }, field, Wood );
		archRib( { x, 3730, 255 }, across, 54, 103, 9, 7, walnut, Wood, 6 );
		archRib( { x, 3732, 255 }, across, 51, 100, 3, 5, brass, Metal, 6 );
		for ( float side : { -1.f, 1.f } ) {
			const float jamb = x + side * 58.5f;
			box( { jamb, 3733, 192 }, { 9, 8, 126 }, walnut, Wood );
			box( { x + side * 52.5f, 3734, 192 }, { 3, 5, 126 }, brass, Metal );
			box( { jamb, 3732, 253 }, { 17, 12, 7 }, copper, Metal );
			box( { jamb, 3733, 141 }, { 14, 10, 20 }, oak, Wood );
		}
		flower( V3{ x, 3736.25f, 284 }, 42, 3, walnut * 1.5f, Wood );
		flower( V3{ x, 3732, 284 }, 16, 6, brass, Metal );

		// Split iron straps curl up into a bell with a gilt drop below.
		box( { x, 3734, 252 }, { 5, 5, 19 }, zinc, Metal );
		for ( float side : { -1.f, 1.f } ) {
			const V3 neck{ x + side * 9, 3733, 232 }, lip{ x + side * 28, 3733, 189 };
			beam( { x, 3733, 245 }, neck, 4, copper );
			beam( neck, { x + side * 16, 3733, 203 }, 5, zinc );
			beam( { x + side * 16, 3733, 203 }, lip, 5, zinc );
			beam( lip, { x + side * 34, 3733, 195 }, 4, copper );
		}
		box( { x, 3732, 188 }, { 58, 6, 5 }, brass, Metal );
		box( { x, 3734, 182 }, { 4, 5, 10 }, zinc, Metal );
		flower( V3{ x, 3736.25f, 173 }, 12, 6, brass, Metal );
	}

	// Follow the original lancets, including the real projecting light
	// at the east end. Preserve the existing panes behind the lead cames.
	const float sill = City::choirWindow.sill.z, height = City::choirWindow.height;
	const float r = City::choirWindow.radius;
	for ( int bay = 0; bay < 6; ++bay ) {
		const float x = 1340.f + 462 * bay;
		const V3 spring{ x, 3734, sill + height };
		archRib( spring, across, r + 8, 1.5f * r + 10, 14, 17, ash, Stone, 7 );
		archRib( spring - V3{ 0, 4, 0 }, across, r + 19, 1.5f * r + 21, 5, 6, limestone, Stone, 7 );
		box( { x, 3740, sill - 10 }, { 250, 23, 13 }, ash );
		box( { x, 3736, sill - 17 }, { 241, 19, 5 }, limestone );
		for ( float side : { -1.f, 1.f } ) {
			const float jamb = x + side * ( r + 15 );
			box( { jamb, 3742, sill + .5f * height }, { 14, 17, height }, ash );
			box( { jamb + side * 6.5f, 3733, sill + .5f * height }, { 5, 7, height }, limestone );
			box( { jamb, 3738, spring.z }, { 26, 25, 11 }, limestone );
			// A splayed return from the pale arris to the old mullion.
			const V3 a{ x + side * ( r + 4 ), 3742, sill }, b{ jamb - side * 7, 3733, sill };
			const V3 h = up * height;
			if ( side > 0 )
				face( a, b, b + h, a + h, limestone, Stone );
			else
				face( b, a, a + h, b + h, limestone, Stone );

			const float bracket = x + side * 83;
			const V3 foot{ bracket, 3741, 421 }, lip{ bracket, 3728, sill - 19 };
			const V3 l = foot - across * 7.f, m = foot + across * 7.f;
			const V3 p = lip - across * 20.f, q = lip + across * 20.f;
			face( l, m, q, p, limestone, Stone );
			face( l, p, { p.x, 3750, p.z }, { l.x, 3750, l.z }, ash, Stone );
			face( q, m, { m.x, 3750, m.z }, { q.x, 3750, q.z }, ash, Stone );
			box( { bracket, 3742, 423 }, { 21, 15, 7 }, ash );
			box( { bracket, 3736, 462 }, { 44, 21, 7 }, limestone );
			const float slope = ( lip.y - foot.y ) / ( lip.z - foot.z );
			flower( V3{ bracket, foot.y + 24 * slope + .25f, 445 }, 13, 3, copper, Metal, slope );
		}

		// The two lead runs cross on separate planes. Clip whole runs
		// at the jambs so the diamond lattice needs only 32 triangles.
		const float dx = .25f * r, dz = .10f * height;
		for ( float side : { -1.f, 1.f } ) {
			const V3 along{ side * dx, 0, dz };
			const V3 edge = simd_normalize( V3{ -dz, 0, side * dx } ) * 1.08f;
			for ( int k = -4; k < 4; ++k ) {
				const V3 start{ x + side * ( 2 * k * dx - r ), 3746.5f + .25f * side, sill };
				const V3 a = start + along * float( std::max( 0, -2 * k ) );
				const V3 b = start + along * float( std::min( 10, 8 - 2 * k ) );
				face( a - edge, b - edge, b + edge, a + edge, iron, Metal );
			}
			for ( int row : { 1, 4, 6, 9 } ) {
				const V3 c{ x + side * ( row == 1 || row == 9 ? 2 : 1 ) * dx, 3747.5f, sill + dz * row };
				const V3 u = across * dx, v = up * dz;
				face( c - u, c - v, c + u, c + v, row < 5 ? teal * .68f : madder, Glass );
			}
		}
	}
}

// Two high ranks either side of the quiet centre of the mourning screen.
// The front plane is the existing x=3832 case boundary. Build only the
// exposed halves of the display pipes where they enter the sounding board.
void organProspect() {
	const V3 across{ 0, -1, 0 }, up{ 0, 0, 1 };
	const V3 ebonized{ .024f, .014f, .019f }, heartwood{ .213f, .091f, .037f };
	const V3 leaf{ .65f, .336f, .093f }, tin{ .36f, .389f, .394f };
	const V3 enamel{ .022f, .088f, .081f };

	// Pierced cusps with a bevelled inner arris. Open spaces show the
	// panel or the pipes behind. Use a wider opening in the crown.
	auto rose = [&]( V3 c, float radius, int petals ) {
		const int n = 6 * petals;
		auto petal = [&]( int i, float inset ) {
			const float a = 2 * pi * i / n;
			const V3 ray = up * cosf( a ) - across * sinf( a );
			return c + ray * ( radius * ( .81f + .19f * cosf( petals * a ) - inset ) );
		};
		for ( int i = 0; i < n; ++i ) {
			const V3 a = petal( i, 0 ), b = petal( i + 1, 0 );
			const V3 p = petal( i, .14f ), q = petal( i + 1, .14f );
			const V3 back{ 3, 0, 0 };
			face( a, b, q, p, heartwood, Wood );
			face( p, q, petal( i + 1, .23f ) + back, petal( i, .23f ) + back, leaf, Metal );
			face( a, a + back, b + back, b, oak, Wood );
		}
	};

	for ( float side : { -1.f, 1.f } ) {
		const float tower = 3364 + side * 201;
		box( { 3845, tower, 687 }, { 9, 133, 336 }, ebonized, Wood );
		for ( int i = -3; i <= 3; ++i ) {
			const float y = tower + 17 * i;
			const float crown = 839.f - 32 * std::abs( i );
			const V3 alloy = i == 0 ? leaf : i % 2 ? tin * .72f : copper;
			// Tapered toe, languid, lip, resonator and rolled upper rim.
			auto section = [&]( float low, float high, float r0, float r1, V3 tint, bool mouth = false ) {
				auto point = [&]( int j, float r, float z ) {
					const float a = pi * ( j / 8.f - .5f );
					return V3{ 3841 - r * cosf( a ), y + r * sinf( a ), z };
				};
				for ( int j = 0; j < 8; ++j ) {
					const bool opening = mouth && j >= 2 && j <= 5;
					face( point( j, r0, low ), point( j, r1, high ), point( j + 1, r1, high ),
						  point( j + 1, r0, low ), opening ? ebonized : tint, opening ? Wood : Metal );
				}
			};
			const float lip = 565.f + 5 * std::abs( i );
			section( 526, lip, 2, 7.2f, alloy );
			section( lip, lip + 4, 7.2f, 8.5f, leaf );
			section( lip + 4, lip + 13, 8.5f, 6.8f, alloy, true );
			section( lip + 13, lip + 17, 6.8f, 7.5f, tin );
			section( lip + 17, crown - 8, 7.5f, 7.5f, alloy );
			section( crown - 8, crown - 4, 7.5f, 8.5f, leaf );
			section( crown - 4, crown, 8.5f, 7.5f, copper );
		}
		// Narrow crocketed canopies sit over the ranks. Return the
		// uprights into the original stepped plinth under the pipes.
		for ( float edge : { -1.f, 1.f } ) {
			const float y = tower + edge * 66;
			box( { 3839, y, 621 }, { 12, 11, 207 }, heartwood, Wood );
			box( { 3834, y, 621 }, { 4, 3, 199 }, leaf, Metal );
			for ( float h : { 533.f, 718.f } )
				box( { 3839, y, h }, { 14, 19, 10 }, copper, Metal );
			for ( int i = 0; i < 4; ++i ) {
				const V3 bud = archPoint( { 3838, tower, 721 }, across, 72, 155, edge * ( .23f + i * .19f ) );
				spindle( bud, 5, 1, 21, oak, Wood, 6 );
				spindle( bud + up * 15.f, 3, 1, 10, leaf, Metal, 6 );
			}
		}
		archRib( { 3833, tower, 721 }, across, 60, 143, 12, 12, heartwood, Wood, 9 );
		archRib( { 3832, tower, 721 }, across, 68, 151, 3, 4, leaf, Metal, 9 );
		box( { 3836, tower, 846 }, { 6, 6, 40 }, heartwood, Wood );
		rose( V3{ 3832, tower, 791 }, 38, 5 );
	}

	// A low dark recess directly behind the face. Keep the brass and
	// the pierced crest above her bonnet as the camera climbs.
	box( { 3842, 3364, 572 }, { 8, 253, 103 }, ebonized, Wood );
	box( { 3838, 3364, 574 }, { 4, 224, 96 }, enamel * .46f, Wood );
	archRib( { 3834, 3364, 619 }, across, 114, 178, 12, 11, heartwood, Wood, 10 );
	archRib( { 3832, 3364, 619 }, across, 114, 178, 3, 5, leaf, Metal, 10 );
	box( { 3837, 3364, 784 }, { 8, 8, 28 }, heartwood, Wood );
	box( { 3837, 3364, 641 }, { 8, 10, 48 }, heartwood, Wood );
	rose( V3{ 3832, 3364, 717 }, 55, 6 );
	for ( float side : { -1.f, 1.f } ) {
		const float y = 3364 + side * 120;
		box( { 3839, y, 569 }, { 11, 12, 101 }, heartwood, Wood );
		box( { 3834, y, 569 }, { 4, 4, 101 }, leaf, Metal );
		box( { 3840, y, 619 }, { 16, 18, 12 }, copper, Metal );
		archRib( { 3834, 3364 + side * 57, 619 }, across, 53, 71, 5, 7, oak, Wood, 6 );
	}

	// The lower bays fill the ascent view before the upper crown
	// appears. Frame the recesses with paired fretwork and brass pins.
	for ( int i = 0; i < 4; ++i ) {
		const float y = 3076.f + i * 192;
		box( { 3853, y, 462 }, { 10, 162, 61 }, oak, Wood );
		box( { 3846, y, 462 }, { 6, 150, 51 }, i % 2 ? enamel : ebonized, Wood );
		for ( float side : { -1.f, 1.f } ) {
			const float end = y + side * 73;
			box( { 3842, y, 462 + side * 25 }, { 6, 150, 4 }, copper, Metal );
			box( { 3842, end, 462 }, { 6, 4, 49 }, copper, Metal );
			for ( float z : { 442.f, 482.f } )
				beam( { 3845, end - side * 12, z }, { 3835, end - side * 12, z }, 5, leaf );
			for ( float z : { 445.f, 479.f } )
				beam( { 3840, end, 462 }, { 3840, y + side * 21, z }, 4, heartwood, Wood );
		}
		rose( V3{ 3838, y, 462 }, 25, 4 );
	}
}
