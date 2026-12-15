// The grade bed stays at zero. Keep paving receivers outside the walls.
// One untagged slab supports the whole dry room, both open leaves and
// the two thresholds. Each contact belongs to its original signed parcel.
void warehousePaving( V3 paving ) {
	slab( 0, span, 3320, 3583.5f, 0, paving );
	slab( 0, 825, 3583.5f, 4396.5f, 0, paving );
	slab( 4175, span, 3583.5f, 4396.5f, 0, paving );
	slab( 0, span, 4396.5f, span, 0, paving );
	boundary( V3{ 2500, 3990, -12 }, V3{ 3350, 813, 24 }, Stone );
}

// Pack against the rear wall. All wood and strapping belongs to a single
// supported load, with the empty aisle reaching both the front and rear.
void bondedLot( V3 toe, const Variation& mark, int range ) {
	const V3 up{ 0, 0, 1 };
	const float width = 182 + 16.f * mark.pick( 1, 4 );
	const unsigned count = 1 + mark.pick( 2, 3 );
	const V3 board = oak * ( 1.12f + .86f * mark.unit( 3 ) );
	const auto wear = environment::Upkeep::existing( mark );
	const auto start = mesh.indices.size();
	const float h = 9 + 57 * count;
	for ( float s : { -1.f, 1.f } )
		box( toe + V3{ s * width * .36f, 0, 4.5f }, V3{ 13, 103, 9 }, oak * .58f, Wood );
	for ( unsigned j = 0; j < count; ++j ) {
		const V3 p = toe + ( 9 + 57.f * j ) * up;
		const float w = width - 6.f * j;
		const V3 skin = board * ( .74f + .29f * mark.unit( 10 + j ) );
		// Rebate the front member. Do not duplicate a closed lid along
		// the seam between two stacked cases.
		const V3 l = p + V3{ -w * .5f, -51, 0 }, r = l + V3{ w, 0, 0 };
		const V3 lift = up * 57, reach{ 0, 102, 0 };
		face( l, r, r + lift, l + lift, skin, Wood );
		face( l + reach, l, l + lift, l + lift + reach, skin * .8f, Wood );
		face( r, r + reach, r + reach + lift, r + lift, skin, Wood );
		face( r + reach, l + reach, l + reach + lift, r + reach + lift, skin * .78f, Wood );
		face( l + lift, r + lift, r + lift + reach, l + lift + reach, skin * 1.19f, Wood );
		if ( !j )
			face( l + reach, r + reach, r, l, skin * .55f, Wood );
		for ( float s : { -1.f, 1.f } ) {
			const float x = s * ( .5f * w - 23.f - mark.unit( 18 + j ) * 8 );
			const V3 a = p + V3{ x - 3, -52, 0 }, b = a + V3{ 6, 0, 0 };
			const V3 rust = zinc * .64f + copper * ( .04f + .22f * wear.deposit );
			face( a, b, b + lift, a + lift, rust, Metal );
			if ( !range ) {
				const V3 fold{ 0, 1.5f, 0 };
				face( a, a + lift, a + lift + fold, a + fold, iron, Metal );
				face( b + fold, b + lift + fold, b + lift, b, iron, Metal );
				face( a + lift, b + lift, b + lift + fold, a + lift + fold, ash, Metal );
			}
		}
	}
	meshSolid( start, toe + up * ( .5f * h ), V3{ width, 104, h }, 0, Wood );
}

// Leave the engine intake and central brick fire division alone.
float airBay( float pump ) const {
	const float pitch = 3 * resources::Factors::Canal.data.yard;
	const auto lot = placement( City::source.uuid, V3{ 2500, 4396.5f, 0 } );
	const bool eastern = pump ? pump < 2500 : lot.pick( 923, 2 ) != 0;
	return 2500 + ( eastern ? pitch : -pitch );
}

void bondRoom( const StorePlan& plan, V3 brick, float air ) {
	constexpr float a = 3628.5f, b = 4351.5f;
	constexpr float yard = resources::Factors::Canal.data.yard;
	const auto& stone = resources::Factors::Canal.data.stone;
	const V3 up{ 0, 0, 1 };
	const auto order = placement( City::source.uuid, V3{ 2500, 3990, 0 } ).part( 0x424f4e44u );
	// The cross section of either route is unobstructed between the
	// opened leaves at 3649.125 and the nearest iron plinth at 3972.
	face( V3{ 870, a, 342 }, V3{ 870, b, 342 }, V3{ 4130, b, 342 }, V3{ 4130, a, 342 }, oak, Wood );
	auto inner = [&]( V3 l, V3 r ) {
		face( l, r, r + 64 * up, l + 64 * up, stone * .57f, Stone );
		face( l + 64 * up, r + 64 * up, r + 342 * up, l + 342 * up, brick * 1.23f, Brick );
	};
	inner( V3{ 870, a, 0 }, V3{ 870, b, 0 } );
	inner( V3{ 4130, b, 0 }, V3{ 4130, a, 0 } );
	for ( float x : { 847.5f, 4152.5f } )
		solid( V3{ x, 3990, 171 }, V3{ 45, 813, 342 }, 0, Brick );
	inner( V3{ 870, b, 0 }, V3{ air - 76, b, 0 } );
	inner( V3{ air + 76, b, 0 }, V3{ 4130, b, 0 } );
	for ( float side : { -1.f, 1.f } ) {
		const float l = side < 0 ? 870 : air + 76, r = side < 0 ? air - 76 : 4130;
		solid( V3{ .5f * ( l + r ), 4374, 171 }, V3{ r - l, 45, 342 }, 0, Brick );
	}
	const V3 low{ air - 76, b, 0 }, high{ air + 76, b, 0 };
	face( low, high, high + up * 64, low + up * 64, stone * .57f, Stone );
	face( low + up * 64, high + up * 64, high + up * 123, low + up * 123, brick * 1.23f, Brick );
	face( low + up * 181, high + up * 181, high + up * 342, low + up * 342, brick * 1.23f, Brick );
	solid( V3{ air, 4374, 61.5f }, V3{ 152, 45, 123 }, 0, Brick );
	solid( V3{ air, 4374, 261.5f }, V3{ 152, 45, 161 }, 0, Brick );
	box( V3{ 2500, 3990, 302 }, V3{ 3260, 24, 26 }, oak * .76f, Wood, true );

	for ( int i = 0; i < 9; ++i ) {
		const auto local = order.part( 0x100 + i );
		const float centre = 2500 + ( i - 4 ) * yard;
		const float l = !i ? 870 : centre - .5f * yard;
		const float r = i == 8 ? 4130 : centre + .5f * yard;
		const bool freight = plan.bays[i] == BayUse::Freight;
		const bool firstIntake = freight && std::find( plan.bays.begin(), plan.bays.end(), BayUse::Freight ) ==
												plan.bays.begin() + i;
		const V3 dust = stone * ( .51f + .16f * local.unit( 7 ) );
		// The transverse landing flags are in the floor, with neither
		// a second receiver nor a raised obstruction across the route.
		const int rows = detail ? 3 : 9;
		for ( int row = 0; row < rows; ++row ) {
			const float y0 = a + ( b - a ) * row / rows, y1 = a + ( b - a ) * ( row + 1 ) / rows;
			const bool loaded = freight && row < rows / 3;
			const V3 tint = dust * ( .86f + .26f * local.unit( 9, row ) );
			if ( loaded ) {
				wharfFlags( centre, l, r, y0, y1, 3.f * row / rows, 3.f * ( row + 1 ) / rows,
							firstIntake ? 1.f : -1.f, local, tint );
			} else
				slabFace( l, r, y0, y1, 0, tint, Stone );
		}
		if ( centre != air && ( local.pick( 2, 5 ) || plan.bays[i] == BayUse::Vent ) )
			bondedLot( V3{ centre, 4273, 0 }, local, detail );
		if ( i == 8 )
			continue;
		const V3 foot{ r, 3990, 0 };
		const V3 worn = iron * ( 1.f + .51f * local.unit( 3 ) );
		const auto start = mesh.indices.size();
		box( foot + 10 * up, V3{ 36, 36, 20 }, stone * .87f );
		const int sides = detail ? 4 : 6;
		spindle( foot + 20 * up, 17, 11, 15, worn, Metal, sides );
		spindle( foot + 35 * up, 11, 8, 227, zinc * .74f, Metal, sides );
		spindle( foot + 262 * up, 8, 16, 16, worn, Metal, sides );
		box( foot + 283.5f * up, V3{ 36, 34, 11 }, oak * 1.18f, Wood );
		meshSolid( start, foot + 144.5f * up, V3{ 36, 36, 289 }, 0, Metal );
		box( foot + 328.5f * up, V3{ 21, b - a, 27 }, oak * ( .87f + .27f * local.unit( 4 ) ), Wood, true );
		// Only strapped beam ends carry a pattress. The outer pair
		// and one intermediate repair on each side are through-tied.
		if ( i == 0 || i == 7 || i == 1 + int( order.pick( 27, 3 ) ) || i == 4 + int( order.pick( 28, 3 ) ) )
			pattress( V3{ foot.x, 3583.5f, 328.5f }, V3{ 0, -1, 0 }, 13.f, local.part( 0x54494553u ) );
	}
}

// Cut the actual front masonry, preserving the wall between intake bays.
// The old continuous plate and movement box cannot coexist with this room.
void bondFront( const StorePlan& plan, float height, V3 wall, float pump ) {
	constexpr float street = 3583.5f, inner = 3628.5f, centre = .5f * ( street + inner );
	const auto& spec = resources::Factors::Canal.data;
	const V3 inward{ 0, inner - street, 0 };
	face( V3{ 825, street, 342 }, V3{ 4175, street, 342 }, V3{ 4175, street, height },
		  V3{ 825, street, height }, wall, Brick );
	solid( V3{ 2500, 3990, ( height + 342 ) * .5f }, V3{ 3350, 813, height - 342 }, 0, Brick );
	auto panel = [&]( float l, float r, float bottom, float top ) {
		const V3 a{ l, street, bottom }, b{ r, street, bottom }, rise{ 0, 0, top - bottom };
		if ( bottom == 0 )
			wharfFoot( a, b, top, wall );
		else
			face( a, b, b + rise, a + rise, wall, Brick );
		face( b + inward, a + inward, a + inward + rise, b + inward + rise, wall * 1.24f, Brick );
		solid( V3{ .5f * ( l + r ), centre, .5f * ( top + bottom ) }, V3{ r - l, 45, top - bottom }, 0, Brick );
	};
	float cursor = 870;
	for ( int i = 0; i < 9; ++i ) {
		const bool vent = plan.bays[i] == BayUse::Vent;
		if ( !vent && plan.bays[i] != BayUse::Freight )
			continue;
		const float x = 2500 + ( i - 4 ) * spec.yard;
		const float radius = vent ? spec.radius : TakingIn::jamb;
		const float low = vent ? 134 : 0, high = vent ? spec.spring + 13 : 319;
		const float l = x - radius, r = x + radius;
		panel( cursor, l, 0, 342 );
		if ( vent )
			panel( l, r, 0, low );
		panel( l, r, high, 342 );
		const V3 a{ l, street, low }, b{ r, street, low }, rise{ 0, 0, high - low };
		face( a, a + inward, a + inward + rise, a + rise, spec.stone, Stone );
		face( b, b + rise, b + inward + rise, b + inward, spec.stone, Stone );
		face( a + rise, a + rise + inward, b + rise + inward, b + rise, spec.stone, Stone );
		if ( vent )
			face( a, b, b + inward, a + inward, spec.stone * 1.21f, Stone );
		else
			wharfApron( a, b, inward );
		cursor = r;
	}
	panel( cursor, 4130, 0, 342 );
	for ( float l : { 825.f, 4130.f } ) {
		const V3 a{ l, street, 0 }, b{ l + 45, street, 0 }, up{ 0, 0, 342 };
		wharfFoot( a, b, up.z, wall );
	}
	bondRoom( plan, wall, airBay( pump ) );
}
