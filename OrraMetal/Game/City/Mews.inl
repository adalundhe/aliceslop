// A carriage lane and a narrower cross passage meet in an open rain court.
// The middle house has two gables. Both cross streets pass under the rooms
// above. Keep the four brick openings and the roof cut at every distance.
struct Mews {
	bool open;
	V2 crossing;
	float halfCourt;
	int orielWing, orielFlank;
	Mews( uint32_t seed, bool opened )
		: open( opened ), crossing{ 2450.f + 40 * ( ( seed >> 12 ) % 3 ), 2620.f + 60 * ( ( seed >> 6 ) % 3 ) },
		  halfCourt( 465.f + 30 * ( ( seed >> 20 ) % 5 ) ), orielWing( ( seed & ( 1u << 23 ) ) ? 2 : 0 ),
		  orielFlank( ( seed & ( 1u << 24 ) ) ? 1 : -1 ) {}
};

void mewsPassage( const Mews& plan, int wing, V3 centre, V3 size, V3 wall, int range ) {
	const bool side = wing != 1;
	const V3 up{ 0, 0, 1 };
	const V3 along = side ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 };
	const V3 across = side ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 };
	const float offset = simd_dot( plan.crossing - centre.xy, across.xy );
	const float length = simd_dot( along, size ), width = simd_dot( across, size );
	const V3 lane = centre + across * offset;
	const float radius = side ? 146.f : 191.f;
	constexpr float spring = 286, crown = 108, sill = 424;
	const bool near = range < 2;

	// The floor remains street paving. The occupied storeys are a solid cap
	// for movement, the boom, overhead exposure and the physics boundary.
	box( centre + up * ( .5f * ( size.z + sill ) ), size - up * sill, wall, Brick, near );
	for ( float sign : { -1.f, 1.f } ) {
		const float depth = .5f * width - radius - sign * offset;
		V3 pier = lane + across * ( sign * ( radius + .5f * depth ) );
		V3 base = across * depth + along * length;
		box( pier + up * ( .5f * sill ), base + up * sill, wall, Brick, near );
		if ( !near )
			continue;
		box( pier + up * 58.f, base + along * 54.f + across * 12.f + up * 116.f, soot, Stone, true );

		// Recess the passage behind a limestone arch. Each rib backs into
		// the wall. Its inner curve also defines the stepped boom stops.
		const V3 out = along * sign;
		const V3 lateral = simd_cross( up, out );
		const V3 foot = lane + out * ( .5f * length + 32.f );
		const V3 start = foot + up * spring;
		archRib( start, lateral, radius, crown, 24, 36, ash, Stone, range ? 3 : 6, sill, Reveal::Court );
		for ( float flank : { -1.f, 1.f } ) {
			const V3 jamb = foot + lateral * ( flank * ( radius + 12.f ) ) - out * 18.f;
			box( jamb + up * ( .5f * spring ), across * 24.f + along * 36.f + up * spring, ash, Stone, true );
			if ( range == 0 ) {
				for ( float h : { 38.f, 266.f, spring } )
					box( jamb + up * h, across * 33.f + along * 46.f + up * 8.f, limestone );
				beam( jamb + out * 20.f + up * 42.f, jamb + out * 20.f + up * 262.f, 5, zinc );
			}
		}
		for ( int j = -3; j < 3; ++j ) {
			const V3 a = archPoint( start, lateral, radius, crown, float( j ) / 3 );
			const V3 b = archPoint( start, lateral, radius, crown, float( j + 1 ) / 3 );
			const float height = sill - std::min( a.z, b.z );
			V3 at = ( a + b ) * .5f - out * 18.f;
			at.z = sill - .5f * height;
			solid( at, simd_abs( b - a ) * across + along * 36.f + up * height );
		}
		const V3 joist = lane + along * ( sign * length * .18f ) + up * ( sill - 9.f );
		box( joist, across * ( 2.f * radius ) + along * 21.f + up * 18.f, oak, Wood, true );
		if ( range == 0 ) {
			box( foot + up * ( spring + crown + 11.f ), across * 36.f + along * 16.f + up * 35.f, limestone );
			for ( float edge : { -1.f, 1.f } ) {
				const V3 end = joist + across * ( edge * ( radius - 6.f ) );
				beam( end - up * 78.f, end - across * ( edge * 72.f ), 11, oak, Wood );
			}
		}
	}

	if ( !near || !side )
		return;
	// The two inside elevations have no street windows. A single projecting
	// lamp marks the west way out. The clear centre receives rain directly.
	const V3 out = wing == 0 ? along : -along;
	const V3 court = lane + out * ( .5f * length );
	const V3 axis = simd_cross( up, out );
	for ( int flank : { -1, 1 } ) {
		V3 p = court + across * ( 316.f * flank );
		if ( range == 0 )
			pairWindow( p + up * 126.f + out * 2.f, axis, 73, 121, 78, wing ? teal : gold,
						flank > 0 ? .63f : .18f, true );
		else
			houseWindow( p + up * 126.f, true, int( out.x ), 73, 121, flank > 0, false, range,
						 wing ? teal : gold );
		for ( float z = 460; z + 258 < size.z; z += 327 )
			if ( z == 460 && wing == plan.orielWing && flank == plan.orielFlank )
				oriel( p + up * z, int( out.x ) );
			else
				houseWindow( p + up * z, true, int( out.x ), 65, 145, z == 787 && flank < 0,
							 z == 460 || z == 787, range );
	}
	if ( wing == 0 ) {
		const V3 lamp = court + across * 208.f + up * 234.f + out * 74.f;
		beam( lamp + up * 31.f, lamp + up * 31.f - out * 78.f, 7, zinc );
		beam( lamp + up * 31.f - out * 29.f, lamp - up * 16.f - out * 76.f, 5, copper );
		beam( lamp, lamp + up * 35.f, 4, zinc );
		sconce( lamp, .82f );
	}
}

// A folded sheet shutter stands in its guides above the side delivery.
// The billet across the lower edge is part of the iron contact. Paint,
// battens and scoured edges are applied to the two faces of that sheet.
void deliveryShutter( V3 foot, float top, float width, int range ) {
	const auto key = placement( City::source.uuid, foot ).part( 0x43555453u );
	const auto paint = environment::Stock::choose( key );
	const auto wear = environment::Upkeep::existing( key );
	const unsigned trade = key.pick( 1, 3 );
	const V3 coats[] = { { .043f, .094f, .077f }, { .14f, .047f, .03f }, { .05f, .065f, .094f } };
	const V3 coat = coats[trade] * ( .84f + .36f * paint.warmth );
	const V3 edge = iron * ( 1.6f + paint.burnish );
	constexpr float low = 154, depth = 16;
	box( foot + V3{ 0, 0, .5f * ( top + low ) }, V3{ depth, width, top - low }, coat, Metal, range < 2 );
	if ( range >= 2 )
		return;
	for ( float faceSign : { -1.f, 1.f } ) {
		const V3 out{ faceSign, 0, 0 };
		const Front f{ *this, foot + out * ( depth * .5f ), out };
		f.panel( 0, low + 8, .5f, width, 16, iron, Metal );
		f.panel( 0, low + 2, 1, width, 4, edge, Metal );
		for ( float s : { -1.f, 1.f } )
			f.panel( s * ( width * .5f - 6 ), .5f * ( top + low ) + 8, .5f, 12, top - low - 16, iron, Metal );
		if ( range )
			continue;
		for ( int j = 0; j < 6; ++j )
			f.panel( 0, low + 28.f + j * 22, .45f, width - 24, 2.5f, coat * .47f, Metal );
		// Only the loaded handle has polished the return. A lost handle
		// leaves its dark seat behind.
		const float working = ( paint.mirrored ? -1.f : 1.f ) * faceSign;
		for ( float s : { -1.f, 1.f } ) {
			const float u = s * 61;
			f.panel( u, low + 10, 1, 21, 9, soot, Metal );
			if ( s != working && wear.lost )
				continue;
			f.rail( u, low + 10, 2, 15, 3, 3, s == working ? edge : zinc, Metal );
		}
		const V3 rust = copper * ( .26f + .24f * wear.deposit );
		f.panel( working * 61, low + 18 + 7 * wear.waterline, 1.2f, 4, 4 + 14 * wear.waterline, rust, Metal );
		if ( faceSign > 0 ) {
			const Front mark{ *this, f.p( 0, low + 87, 0 ), out };
			mark.panel( 0, 0, 1, 128, 54, coat * .47f, Metal );
			mark.lettering( trade == 0 ? "TEA" : trade == 1 ? "ALE" : "OIL", 34, 1.5f, limestone * 1.57f );
		}
	}
}

// Access for small goods beneath an otherwise intact residential wing.
// Keep the old street slab and the same occupied rooms at every range.
// No threshold, new support height, rain catchment or fixture.
void goodsPassage( float x, float a, float b, float width, float eaves, V3 brick, int range ) {
	constexpr float half = 120, turn = 96, head = 304;
	const float mid = ( a + b ) * .5f, east = x + width * .5f;
	const bool near = range < 2;
	box( V3{ x, mid, ( eaves + head ) * .5f }, V3{ width, b - a, eaves - head }, brick, Brick, near );

	// Three continuous bearings, with the original six by twenty-seven
	// centimetre external plinth projection. No overlap at any reveal.
	auto pier = [&]( float left, float right, float front, float back ) {
		const float u = ( left + right ) * .5f, v = ( front + back ) * .5f;
		const V3 centre{ u, v, head * .5f }, size{ right - left, back - front, head };
		if ( !near ) {
			box( centre, size, brick, Brick );
			return;
		}
		solid( centre, size );
		const float lo = front == a ? a - 27 : front, hi = back == b ? b + 27 : back;
		const float offset = left < x ? -3.f : 3.f;
		box( V3{ u + offset, ( lo + hi ) * .5f, 58 }, V3{ size.x + 6, hi - lo, 116 }, soot );
		box( V3{ u, v, ( head + 116 ) * .5f }, V3{ size.x, size.y, head - 116 }, brick, Brick );
	};
	pier( x - width * .5f, x - half, a, b );
	pier( x + half, east, a, mid - turn );
	pier( x + half, east, mid + turn, b );
	deliveryShutter( V3{ east - 34, mid, 0 }, head, turn * 2, range );
	// Closed store opposite the receiving bay. A barrow can come
	// straight off the street without turning inside the store.
	if ( near ) {
		const Front store{ *this, V3{ x - half, mid, 0 }, V3{ 1, 0, 0 } };
		store.panel( 0, 118, .5f, 236, 236, iron, Metal );
		for ( float side : { -1.f, 1.f } ) {
			const float u = side * 56;
			store.panel( u, 115, 1, 108, 220, oak * .71f );
			for ( float z : { 44.f, 190.f } )
				store.panel( u, z, 1.5f, 105, 10, zinc, Metal );
			if ( range )
				continue;
			for ( int j = -2; j <= 2; ++j )
				store.panel( u + j * 18, 116, 1.25f, 2, 216, oak * .22f );
			store.panel( side * 11, 112, 1.75f, 10, 24, iron, Metal );
		}
	}
	for ( float s : { -1.f, 1.f } ) {
		const float end = s < 0 ? a : b;
		const V3 out{ 0, s, 0 };
		const Front front{ *this, V3{ x, end, 0 }, out };
		box( front.p( 0, head - 17, -18 ), V3{ half * 2, 36, 34 }, iron, Metal, near );
		if ( range == 3 )
			continue;
		front.panel( 0, head + 3, 2, half * 2 + 58, 40, ash, Stone );
		for ( float side : { -1.f, 1.f } )
			front.panel( side * ( half + 13 ), 194, 2, 26, 156, ash, Stone );
		if ( !near )
			continue;
		const float run = std::abs( end - mid ) - 118;
		for ( float side : { -1.f, 1.f } ) {
			const Front lining{ *this, V3{ x + side * half, end - s * run * .5f, 0 }, V3{ -side, 0, 0 } };
			lining.panel( 0, 62, .75f, run, 16, oak * .7f );
			lining.panel( 0, 65, 1, run, 3, oak * 1.14f );
		}
		// A joist across each room leaves the side turn fully open.
		box( V3{ x, mid + s * ( b - a ) * .19f, head - 10 }, V3{ half * 2, 21, 20 }, oak, Wood, true );
		front.rail( 0, head + 24, 6, half * 2 + 70, 8, 14, limestone, Stone );
		for ( float side : { -1.f, 1.f } ) {
			const float u = side * ( half + 13 );
			front.panel( u, 57, 27.5f, 26, 114, iron, Metal );
			front.panel( u, 84, 28, 24, 7, zinc, Metal );
			if ( range == 0 ) {
				front.rail( u, 260, 6, 33, 20, 16, limestone, Stone );
				front.panel( u - 8 * side, 50, 28.5f, 4, 64, iron * 2.45f, Metal );
			}
		}
	}
}
