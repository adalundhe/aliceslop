// Associate a real spill edge with the fluid box below it. The fallback
// for an impact intercepted by another solid belongs to the sweep, which
// is still authoritative. Never infer a destination from a draw index.
void drainage( V3 mouth, V3 tangent ) {
	if ( record.catchments.empty() || !std::isfinite( simd_length( tangent ) ) || tangent.z >= 0 ||
		 std::abs( simd_length_squared( tangent ) - 1.f ) > 1.e-5f )
		throw std::logic_error( "Invalid runoff direction" );
	auto& pitch = record.catchments.back();
	const auto middle = ( pitch.lipA - origin + pitch.lipB - origin ) * .5f;
	if ( simd_distance( middle, mouth ) > .125f )
		throw std::logic_error( "Spout is detached from eaves" );
	float top = -INFINITY;
	for ( size_t i = 0; i < record.bounds.size(); ++i ) {
		const auto& box = record.bounds[i];
		if ( box.matter != City::Matter::Water ||
			 simd_any( simd_abs( mouth.xy - box.centre.xy ) >= box.half.xy ) )
			continue;
		const float level = box.centre.z + box.half.z;
		if ( level >= mouth.z || level <= top )
			continue;
		top = level;
		pitch.waterBoundary = uint32_t( i );
	}
	if ( pitch.waterBoundary == UINT32_MAX )
		throw std::logic_error( "Missing receiving water" );
	pitch.tangent = tangent;
}

// A sloping gallery covers the bank-side loading doors. Leave the tall
// hoist above the principal bay free. The second team works under an
// overhang and the flat next door shares that span as a repair shop.
void goodsGallery( const StorePlan& store, int range ) {
	const float pitch = resources::Factors::Canal.data.yard;
	int secondary = 0;
	for ( int i = -4; i <= 4; ++i )
		if ( i != store.principal && store.bays[i + 4] == BayUse::Freight )
			secondary = i;
	if ( std::abs( secondary ) < 2 )
		throw std::logic_error( "Missing waterside loading door" );
	const int count = std::max( 2, 5 - std::abs( secondary ) );
	const float hand = secondary > 0 ? 1.f : -1.f;
	const float gate = 2500 + 4 * hand * pitch;
	const float length = count * pitch - 32.f;
	const float left = gate - ( hand > 0 ? length - 166.5f : 166.5f ), right = left + length;
	const bool near = range < 2, close = range == 0;
	const V3 a{ left, 3211, 306 }, b{ right, a.y, a.z }, run{ 0, 372, 52 };
	const V3 across{ 1, 0, 0 }, up{ 0, 0, 1 };
	const auto works = placement( designs::ScupperNear.uuid, a );
	const auto wear = environment::Upkeep::existing( works );
	const V3 rolled = V3{ .157f, .185f, .176f } * ( .72f + .46f * works.unit( 1 ) - .14f * wear.deposit );
	const V3 paint = works.pick( 2, 3 ) ? V3{ .039f, .088f, .082f } : V3{ .092f, .048f, .029f };
	const V3 sootWood = oak * ( .56f - .28f * wear.deposit );
	const V3 patina{ .069f, .128f, .105f };
	const V3 mouth{ gate, a.y - 38, a.z - 5.7f };
	const V3 timber = up * 6;
	// The hydraulic skin and its underboarding are separate surfaces.
	// Use the top alone in the shelter map and in the collector.
	face( a, b, b + run, a + run, rolled, Metal );
	face( a - timber, a + run - timber, b + run - timber, b - timber, sootWood, Wood );
	face( a, a + run, a + run - timber, a - timber, paint, Wood );
	face( b, b - timber, b + run - timber, b + run, paint, Wood );
	face( a, a - timber, b - timber, b, sootWood, Wood );
	if ( near ) {
		canopy( a, b - a, run );
		// The folded 0.21 cm flanges flare by 1 cm at the top.
		// Project only the metal pan onto the liquid. Never treat its
		// high cheek pieces or its open air gap as a wall.
		const V3 footA = mouth - 6.72f * across, footB = mouth + 6.72f * across;
		const V3 headA{ gate - 7.72f, a.y, a.z }, headB{ gate + 7.72f, a.y, a.z };
		canopy( footA, footB - footA, headA - footA, true );
		canopy( headB, headA - headB, footB - headB, true );
		catchment( a, b, run, 192, mouth - across * 6, mouth + across * 6 );
		drainage( mouth, simd_normalize( V3{ 0, -38, -5.7f } ) );
	}
	// A standing seam is turned into a raised stop on either side of
	// the copper throat. No bar or fascia intersects the open channel.
	for ( float side : { -1.f, 1.f } ) {
		float start = side < 0 ? left : gate + 7.8f, end = side < 0 ? gate - 7.8f : right;
		const float middle = .5f * ( start + end );
		box( { middle, a.y + .75f, a.z + 4.05f }, { end - start, 1.5f, 8.3f }, patina, Metal );
		if ( near ) {
			box( { middle, a.y + .75f, a.z + 8.82f }, { end - start, 2.72f, 1.28f }, rolled, Metal );
			box( { middle, a.y + 3, a.z - 10.21f }, { end - start, 8.f, 11.56f }, paint, Wood );
			box( { middle, a.y + 2.5f, a.z - 16.56f }, { end - start, 9.f, 1.14f }, iron, Metal );
		}
	}
	if ( near )
		fitting( designs::ScupperNear, designs::ScupperStreet, mouth );
	for ( int j = 0; j <= count; ++j ) {
		// The bracket bolts land in piers between arches, never on a leaf.
		// Anchor to the clear shoulder beside each through-rod plate.
		const float pier = left - 16.f + j * pitch;
		const float x = pier + ( 2 * j < count ? 32.f : -32.f );
		const V3 tie{ x, 3568, 339 }, foot{ x, 3578, 244 };
		const V3 knee{ x, 3326, 311.4f }, nose{ x, 3221, 294.2f };
		beam( foot, knee, near ? 7.25f : 10.f, iron );
		beam( tie, nose, 10.f, paint, Wood );
		if ( !near )
			continue;
		box( { x, 3579, 289 }, { 14, 10, 139 }, iron, Metal );
		box( { x, 3234, 292 }, { 13, 8, 16 }, patina, Metal );
		beam( { x, 3506, 263 }, { x, 3506, 329 }, 5.65f, paint );
		if ( !close )
			continue;
		// Riveted side plates, two strap heights and individual shoes.
		// The cast centre is an open scroll. Light passes through its eye.
		auto part = works.part( 130 + j );
		const V3 scale = V3{ .162f, .051f, .016f } * ( .63f + .51f * part.unit( 37 ) );
		for ( int k = 0; k < 3; ++k ) {
			const float z = 229 + 57 * k;
			box( { x, 3572, z }, { 10, 4, 8 }, part.pick( k + 1, 5 ) ? paint : scale, Metal );
			if ( part.pick( 14 + k, 14 ) )
				box( { x, 3569, z }, { 4, 2.5f, 4 }, zinc, Metal );
		}
		V3 curve{ knee.x, 3392, 315 };
		for ( int k = 1; k <= 11; ++k ) {
			const float angle = 2 * pi * k / 11;
			const float r = std::lerp( 12.2f, 3.06f, k / 11.f );
			const V3 end{ x, 3392 + std::sin( angle ) * r, 302.8f + std::cos( angle ) * r };
			beam( curve, end, 1.9f, k == 11 ? scale : iron );
			curve = end;
		}
		box( { x, 3332, 308 }, { 10, 11, 8 }, iron, Metal );
		box( { x, 3475, 323 }, { 11, 5, 14 }, paint, Metal );
	}
	if ( !near )
		return;
	const int sheets = 8 * count;
	for ( int i = 0; i <= sheets; ++i ) {
		const float x = left + 1 + ( length - 2 ) * i / sheets;
		const V3 at{ x, a.y, a.z };
		const V3 top = at + run;
		const auto roll = works.part( 300 + i );
		// Water can reach the valley from every pan. Turn seams down
		// short of the collection edge. One worn cover has been replaced.
		beam( at + .058f * run + .46f * up, top + .46f * up, 1.42f,
			  roll.pick( 10, 13 ) ? rolled * 1.18f : patina, Metal );
		beam( at + run * .038f - 7.8f * up, top - 7.8f * up, 4.1f, sootWood * ( .74f + .52f * roll.unit( 8 ) ),
			  Wood );
		if ( close && i < sheets && roll.pick( 11, 6 ) == 0 ) {
			const V3 start = at + across * 5 + run * ( .12f + .61f * roll.unit( 12 ) ) + .16f * up;
			const V3 flap = across * ( 12 + 18 * roll.unit( 13 ) ), fold = run * .112f;
			face( start, start + flap, start + flap + fold, start + fold, rolled * .58f, Metal );
		}
	}
	for ( float u : { .33f, .67f } ) {
		const V3 centre = .5f * ( a + b ) + u * run - 12.f * up;
		box( centre, { length, 7, 7 }, paint, Wood );
	}
}
