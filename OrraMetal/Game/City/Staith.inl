// Short working stage and a stop-plank pen built against the southern
// wall at the closed head of a pound. All faces below high water come
// from the survey. Sky masks cover the deck, never the air gap under it.
void staith( const City::Reach& reach ) {
	using Plan = environment::Backwater;
	if ( !Plan::present( reach ) )
		return;
	const bool physical = detail < 2;
	constexpr float bed = City::Reach::datumCm - basinDepth;
	const V3 up{ 0, 0, 1 };
	const auto anchor = placement( resources::Factors::Canal.uuid,
								   { Plan::landing.centre().x, Plan::landing.centre().y, Plan::landing.top } )
							.part( 0x534c4950u );
	const V3 creosote = oak * ( .30f + .27f * anchor.unit( 77 ) );
	const V3 abrasion = oak * ( .89f + .30f * anchor.unit( 78 ) );
	auto lift = []( V2 p, float z ) -> V3 { return { p.x, p.y, z }; };
	// Close the top and bottom of each prism. The shared corner of
	// the return has no internal sidewall. Uprights stop at deck level.
	auto block = [&]( const Plan::Solid& shape, float low, V3 cap, bool roof ) {
		const V3 c = lift( shape.centre(), ( low + shape.top ) * .5f );
		const V3 size = lift( shape.span(), shape.top - low );
		const auto ring = shape.outline();
		face( lift( ring[0], shape.top ), lift( ring[1], shape.top ), lift( ring[2], shape.top ),
			  lift( ring[3], shape.top ), cap, Wood );
		if ( !physical )
			return;
		face( lift( ring[3], low ), lift( ring[2], low ), lift( ring[1], low ), lift( ring[0], low ), creosote,
			  Wood );
		boundary( c, size, Wood );
		if ( roof )
			weatherCap( c, size );
	};
	Plan::sections( [&]( unsigned member, const auto& rim, float top ) {
		const bool boards = member >= Plan::first + Plan::piles.size();
		const auto repair = anchor.part( member );
		const auto trace = environment::Upkeep::existing( repair );
		for ( size_t k = 0; k < rim.size(); ++k ) {
			const V2 a = rim[k], b = rim[( k + 1 ) % rim.size()];
			const V3 x = lift( a, bed ), y = lift( b, bed ), u = lift( a, top ), v = lift( b, top );
			if ( physical )
				waterFace( x, y, u, v, City::Matter::Wood, member );
			// Frame uprights have vertical grain. Stops show the ends
			// and changes of colour of separate horizontal courses.
			auto strake = [&]( float z, float h, V3 tint, bool wet ) {
				const auto first = mesh.vertices.size();
				face( lift( a, z ), lift( b, z ), lift( b, h ), lift( a, h ), tint, Wood );
				if ( wet && physical )
					wetStock( first );
			};
			if ( !physical || !boards ) {
				strake( bed, top, creosote * ( .86f + .33f * repair.unit( 5 ) ), true );
				continue;
			}
			strake( bed, -90, creosote * .62f, false );
			strake( -90, -29, creosote * ( .81f + .23f * trace.waterline ), true );
			strake( -29, -12, abrasion * ( .63f - .24f * trace.deposit ), false );
			strake( -12, top, creosote * 1.3f, false );
			if ( detail || simd_distance( a, b ) < 80 )
				continue;
			const V3 axis = simd_normalize( v - u ), out = simd_cross( axis, up );
			// Worn straps clamp the upper courses. Leave the square
			// backing plate and rust halo when a pin is absent.
			int n = int( std::ceil( simd_distance( a, b ) / 105.f ) );
			for ( int j = 0; j < n; ++j ) {
				const auto part = repair.part( 32 + 13 * k + j );
				const V3 toe = u + ( v - u ) * ( ( j + .28f + .44f * part.unit( 1 ) ) / n );
				const V3 stain = copper * ( .51f + .37f * part.unit( 2 ) );
				cuboid( toe - up * 15 + out * .59f, axis * 3, out * ( -.63f ), up * 14.85f, iron * .69f,
						Metal );
				for ( unsigned slot : { 0u, 1u } ) {
					const V3 mid = toe - up * ( 6.f + slot * 18.f ) + out * 1.36f;
					cuboid( mid, axis * 2.1f, -out * .19f, up * 2.1f, stain, Metal );
					if ( trace.lost != 1u + ( ( j * 2 + slot ) % 8 ) )
						cuboid( mid + out * .53f, axis * 1.22f, -out * .51f, up * 1.22f, zinc, Metal );
				}
			}
		}
	} );
	for ( size_t k = 0; k < Plan::piles.size(); ++k ) {
		const auto& post = Plan::piles[k];
		const bool visible = post.top > Plan::underside;
		block( post, bed, abrasion, visible );
		if ( !visible || !physical )
			continue;
		const V3 end = lift( post.centre(), post.top );
		// Two recessed bands on the above-water section. Only the end
		// cap catches rain. Keep all metal clear of the water contour.
		for ( float fall : { 7.f, 35.f } ) {
			const V3 c = end - up * fall;
			for ( float side : { -1.f, 1.f } ) {
				box( c + V3{ side * 30.35f, 0, 0 }, { .94f, 61.65f, 4.8f }, iron, Metal );
				box( c + V3{ 0, side * 30.36f, 0 }, { 60, 1, 4.8f }, iron, Metal );
				if ( !detail )
					for ( float pin : { -18.f, 18.f } )
						box( c + V3{ pin, side * 31.25f, 0 }, { 2.47f, 1, 2.47f }, copper, Metal );
			}
		}
	}
	for ( const auto& limb : { Plan::west, Plan::north, Plan::east } )
		block( limb, bed, abrasion, true );
	// A caulked deck with an unbroken substrate. Board reveals expose
	// the darker layer. The projected plan stays constant in both LODs.
	const auto& deck = Plan::landing;
	const V2 width = deck.span();
	const V3 full = lift( width, deck.top - Plan::underside );
	const V3 mid = lift( deck.centre(), ( deck.top + Plan::underside ) * .5f );
	if ( physical ) {
		boundary( mid, full, Wood );
		weatherCap( mid, full );
	}
	if ( !physical ) {
		box( mid, full, creosote, Wood );
		return;
	}
	constexpr float board = 5;
	box( mid - up * ( board * .5f ), full - up * board, creosote * .65f, Wood );
	const auto wear = environment::Upkeep::existing( anchor );
	constexpr int ways = 22;
	const float pitch = width.x / ways;
	for ( int j = 0; j < ways; ++j ) {
		const auto cut = anchor.part( 0x53415700 + j );
		const float x = deck.lo.x + ( j + .5f ) * pitch;
		const V3 tone = cut.pick( 5, 9 ) == 0 ? abrasion : oak * ( .61f + .30f * cut.unit( 2 ) );
		box( { x, deck.centre().y, deck.top - board * .5f }, { pitch - .46f, width.y, board }, tone, Wood );
		if ( detail )
			continue;
		for ( float y : { 1801.f, 2027.f } ) {
			const V3 eye{ x + ( cut.unit( 1 ) - .5f ) * 4, y, deck.top };
			spindle( eye, 1.95f, 1.8f, .36f, creosote * .45f, Wood, 6 );
			const bool missing = ( j % 8 + 1 ) == int( wear.lost ) && y > 2000 && cut.pick( 8, 2 ) == 0;
			box( eye + up * .24f, { 1.82f, 1.82f, missing ? .22f : .96f }, missing ? soot : iron, Metal );
		}
	}
}
