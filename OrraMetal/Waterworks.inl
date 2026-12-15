// Exposed metal, greasy bearing faces and opaque corrosion have distinct
// reflection widths. Keep the shared world projection and geometric normal.
void serviceFace( V3 a, V3 b, V3 c, V3 d, V3 colour, int mat, float roughness ) {
	const size_t start = mesh.vertices.size();
	face( a, b, c, d, colour, mat );
	for ( size_t i = start; i < mesh.vertices.size(); ++i )
		mesh.vertices[i].n.w = roughness;
}

// A shut lateral below a gas main. The face of the wall stays continuous.
// Depth is positive into the gallery. All relief fits behind the inner
// edges of the rib feet and clears the pipe, its stay and the stair mouth.
void branchFlap( V3 foot, V3 along, const auto& variation, bool close ) {
	const V3 up{ 0, 0, 1 }, forward = simd_cross( along, up );
	const V3 tar{ .016f, .019f, .022f }, heel{ .054f, .038f, .029f };
	const V3 wear{ .29f, .206f, .119f }, red{ .196f, .058f, .024f };
	// Cast geometry, coating, repairs, missing hardware and run-off have
	// separate feature addresses. Emit the same structural traits at both LODs.
	constexpr V3 enamel[] = { { .062f, .114f, .109f }, { .097f, .083f, .072f }, { .112f, .049f, .037f } };
	const auto pattern = variation.pick( 0x501u, 3 );
	const V3 body = enamel[variation.pick( 0x502u, 3 )];
	const float rise = .39f + .055f * float( variation.pick( 0x503u, 3 ) );
	const bool chipRight = ( variation.word( 0x504u ) & 1u ) != 0;
	const bool replacement = variation.pick( 0x505u, 5 ) == 0;
	const bool missing = variation.pick( 0x506u, 7 ) == 0;
	const float footSpread = pattern == 0 ? 24.f : pattern == 1 ? 30.f : 35.f;
	const float shoulder = pattern == 0 ? 36.f : pattern == 1 ? 30.f : 23.f;
	const V3 newIron{ .195f, .186f, .163f };
	auto p = [&]( float u, float h, float d ) { return foot + along * u + up * h + forward * d; };
	auto panel = [&]( float l, float r, float b, float t, float d, V3 colour, int mat ) {
		face( p( l, b, d ), p( r, b, d ), p( r, t, d ), p( l, t, d ), colour, mat );
	};
	auto course = [&]( float l, float r, float b, float t, float d, V3 colour, int mat ) {
		if ( mat == Metal )
			serviceFace( p( l, b, d ), p( r, b, d ), p( r, t, d ), p( l, t, d ), colour, mat, .521f );
		else
			panel( l, r, b, t, d, colour, mat );
		if ( !close )
			return;
		const V3 corner[] = { p( l, b, d ), p( r, b, d ), p( r, t, d ), p( l, t, d ) };
		const V3 back = forward * d;
		for ( int i = 0; i < 4; ++i ) {
			const auto a = corner[i], c = corner[( i + 1 ) % 4];
			face( a - back, c - back, c, a, colour * ( i == 2 ? 1.14f : .66f ), mat );
		}
	};
	serviceFace( p( -58, 16, .75f ), p( 58, 16, .75f ), p( 58, 85, .75f ), p( -58, 85, .75f ), tar, Metal,
				 .672f );
	course( -84, 84, 6, 16, 7.25f, ash, Stone );
	course( -79, -58, 16.5f, 84.5f, 4.5f, ash, Stone );
	course( 58, 79, 16.5f, 84.5f, 4.5f, ash * .87f, Stone );
	course( -54, 54, 19, 83, 2.5f, body, Metal );

	const int n = close ? 7 : 5;
	auto arc = [&]( int k, float radius, float d ) {
		const float a = pi * k / n;
		return p( -radius * cosf( a ), 85.f + rise * radius * sinf( a ), d );
	};
	// The key stands proud. The other voussoirs share their edge
	// vertices exactly. Spalling takes a corner off the projecting key.
	for ( int i = 0; i < n; ++i ) {
		const bool key = i == n / 2;
		const float r = key ? 86.f : 79.f, d = key ? 6.25f : 4.5f;
		const V3 a = arc( i, 58, d ), b = arc( i + 1, 58, d );
		const V3 c = arc( i + 1, key && chipRight ? 81.f : r, d );
		const V3 e = arc( i, key && !chipRight ? 81.f : r, d );
		const float stain = .68f + .12f * float( variation.pick( 0x507u, 4, i ) );
		face( a, b, c, e, key ? limestone : ash * stain, Stone );
		const V3 left = arc( i, 58, .75f ), right = arc( i + 1, 58, .75f );
		face( p( 0, 85, .75f ), right, left, left, tar, Metal );
		if ( close ) {
			const V3 back = forward * d;
			face( left, right, b, a, heel, Stone );
			face( c - back, e - back, e, c, ash, Stone );
			if ( key ) {
				face( e - back, a - back, a, e, ash, Stone );
				face( b - back, c - back, c, b, ash, Stone );
			}
		}
	}
	if ( !close ) {
		panel( -61, 61, 80, 90, 5, wear, Metal );
		for ( float s : { -1.f, 1.f } )
			face( p( footSpread * s - 5, 26, 4 ), p( footSpread * s + 5, 26, 4 ), p( shoulder * s + 5, 80, 4 ),
				  p( shoulder * s - 5, 80, 4 ), replacement && s > 0 ? newIron : iron, Metal );
		return;
	}

	// A worn hinge knuckle above the sloping cast straps.
	for ( float s : { -1.f, 1.f } ) {
		const V3 a = p( -61 * s, 85 + 5 * s, 2 ), b = p( 61 * s, 85 + 5 * s, 2 );
		const V3 c = p( 61 * s, 85, 7.75f ), d = p( -61 * s, 85, 7.75f );
		serviceFace( b, a, d, c, s > 0 ? wear : heel, Metal, s > 0 ? .235f : .581f );
		const V3 end = p( 61 * s, 85 - 5 * s, 2 );
		face( end, b, c, c, iron, Metal );
		const bool renewed = replacement && s > 0;
		const float width = renewed ? 7.25f : 6.f;
		auto strap = [&]( float h, float offset, float depth ) {
			return p( ( footSpread + ( h - 26 ) * ( shoulder - footSpread ) / 55.f ) * s + offset, h, depth );
		};
		for ( float edge : { -1.f, 1.f } ) {
			const float h = edge < 0 ? 26 : 81, top = 107 - h;
			face( strap( h, edge * width, 2.25f ), strap( h, 0, 5.75f ), strap( top, 0, 5.75f ),
				  strap( top, edge * width, 2.25f ), renewed ? newIron : ( edge > 0 ? iron : ash ), Metal );
			const V3 tip = strap( h, 0, 5.75f );
			face( strap( h, width * edge, 2.25f ), strap( h, -width * edge, 2.25f ), tip, tip, heel, Metal );
		}
		for ( float h : { 33.f, 72.f } ) {
			// A missing stud leaves a dark socket in the old strap.
			const bool empty = missing && s < 0 && h == 33.f;
			const float cap = empty ? 6.125f : 7.f;
			const float shoulderDepth = empty ? 4.125f : 3.5f;
			const V3 lo = strap( h - 3, 0, cap ), hi = strap( h + 3, 0, cap );
			const V3 l = strap( h, -3.5f, shoulderDepth ), r = strap( h, 3.5f, shoulderDepth );
			const V3 finish = empty ? tar : ( renewed ? newIron : wear );
			serviceFace( lo, r, hi, hi, finish, empty ? District : Metal, empty ? .79f : .29f );
			serviceFace( lo, hi, l, l, finish, empty ? District : Metal, empty ? .79f : .29f );
		}
		const float toe = renewed ? 71.f : 27.f + 31.f * float( variation.unit( 0x508u, s < 0 ? 0 : 1 ) );
		serviceFace( p( 46 * s - 1, toe, 3 ), p( 46 * s + 1, toe + 4, 3 ), p( 46 * s + 5, 81, 3 ),
					 p( 46 * s - 3, 81, 3 ), renewed ? heel : red, District, .821f );
		for ( float h : { 38.f, 62.f } )
			panel( 68.5f * s - 10.5f, 68.5f * s + 10.5f, h, h + 1.25f, 5, heel, Stone );
	}
	face( p( -54, 19, 3 ), p( 54, 19, 3 ), p( 54, 22, 3 ), p( -54, 25, 3 ), heel, Metal );
	face( p( -81, 6, 7.75f ), p( 66, 6, 7.75f ), p( 66, 8, 7.75f ), p( -81, 11, 7.75f ), heel, Stone );
	const V3 chip = p( 74, 11, 7.75f );
	face( chip, p( 83, 15, 7.75f ), p( 70, 15, 7.75f ), p( 70, 15, 7.75f ), limestone, Stone );
}

// The original fall is at Y 2650. Its return rises at Y 2604. Keep
// the moving block attached to the two sling legs above the case.
void quayPurchase( bool close, const auto& variation ) {
	const V3 grease{ .018f, .024f, .023f }, bright{ .32f, .19f, .073f };
	const bool renewed = variation.pick( 0x601u, 5 ) == 0;
	const float blade = 10.f + float( variation.pick( 0x602u, 4 ) );
	const float trail = 20.f + 19.f * float( variation.unit( 0x603u ) );
	const float land = .67f + .12f * float( variation.unit( 0x604u ) );
	const V3 rust = ( variation.word( 0x605u ) & 8u ) ? V3{ .223f, .071f, .029f } : V3{ .132f, .056f, .031f };
	beam( { 1210, 2604, 294 }, { 1210, 2604, 707 }, 4, V3{ .084f, .068f, .043f }, Metal );
	for ( bool head : { false, true } ) {
		const V3 centre = head ? V3{ 1210, 2604, 707 } : V3{ 1210, 2627, 294 };
		const float r = head ? 46.f : 23.f, half = head ? 25.5f : 9.f;
		const int count = close ? ( head ? 8 : 10 ) : 5;
		auto at = [&]( float d, float u, float h ) { return centre + V3{ d, u, h }; };
		auto rim = [&]( int k, float d, float radius ) {
			const float angle = ( 2 * pi / count ) * ( k % count );
			return at( d, radius * cosf( angle ), radius * sinf( angle ) );
		};
		for ( int i = 0; i < count; ++i ) {
			face( rim( i, -half, r ), rim( i + 1, -half, r ), rim( i + 1, half, r ), rim( i, half, r ), iron,
				  Metal );
			for ( float side : { -1.f, 1.f } ) {
				const int a = side > 0 ? i : i + 1, b = side > 0 ? i + 1 : i;
				const float d = side * half, axle = side * ( half + ( close ? 3 : 0 ) );
				const V3 l = rim( a, axle, close ? r * land : r ), h = rim( b, axle, close ? r * land : r );
				serviceFace( at( axle, 0, 0 ), l, h, h, close ? grease : iron, close ? District : Metal,
							 close ? .216f : .432f );
				if ( close ) {
					const bool oxide = ( head || !renewed ) && i > count / 2;
					serviceFace( rim( a, d, r ), rim( b, d, r ), h, l, oxide ? rust : bright,
								 oxide ? District : Metal, oxide ? .763f : .279f );
				}
			}
		}
		if ( head && !close )
			continue;
		for ( float sign : { -1.f, 1.f } ) {
			const float d = sign * ( half + ( close ? 4.f : 1.f ) );
			auto web = [&]( V3 a, V3 b, V3 c, V3 e, V3 colour ) {
				if ( sign > 0 )
					face( a, b, c, e, colour, Metal );
				else
					face( a, e, c, b, colour, Metal );
			};
			if ( head )
				web( at( d, -73, 19 ), at( d, 7, -11 ), at( d, 8, 11 ), at( d, -73, 44 ), zinc );
			else
				web( at( d, 11, -44 ), at( d, 30, -44 ), at( d, blade, 9 ), at( d, -blade, 9 ),
					 renewed ? bright : zinc );
			if ( close && !head ) {
				web( at( d + sign, .39f * trail, -trail ), at( d + sign, .39f * trail + 3, -trail ),
					 at( d + sign, 5, -6 ), at( d + sign, -4, -6 ), grease );
			}
		}
		if ( close ) {
			box( centre, { 2 * half + 16, 13, 13 }, bright, Metal );
			if ( head )
				box( { 1210, 2538, 730 }, { 66, 16, 56 }, rust, Metal );
			else
				box( { 1210, 2650, 253 }, { 31, 12, 11 }, renewed ? bright : rust, Metal );
		}
	}
}

void waterworks( int range, bool loadedDerrick ) {
	if ( range > 1 )
		return;
	// The return has a stable authored anchor even when it moves to
	// another rib bay. Use the same resource identity at both distances.
	const V3 west{ 2519, 2740, lower }, north{ 3900, 3159, lower };
	const auto branch = placement( StaticTile::source.uuid, west );
	const auto lateral = placement( StaticTile::source.uuid, north );
	branchFlap( west, V3{ 1, 0, 0 }, branch, range == 0 );
	const V3 moved = north + V3{ 0, 525.f * float( lateral.pick( 0x509u, 3 ) ), 0 };
	branchFlap( moved, V3{ 0, -1, 0 }, lateral, range == 0 );
	if ( loadedDerrick ) {
		const auto purchase = placement( StaticTile::source.uuid, V3{ 1210, 2604, 707 } );
		quayPurchase( range == 0, purchase );
	}
}
