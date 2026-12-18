// Each street owns half the shared deck. The channel and the masonry bed
// run to the parcel seam, even where the road hides the water surface.
void bridgeEnd( float curb, float sign, bool close ) {
	const V3 edge{ curb, 2535, 0 };
	const V3 up{ 0, 0, 1 };
	// A projecting girder and two stepped stone piers frame open iron lights.
	contactBox( edge + V3{ -sign * 6, 0, -6 }, { 20, 1570, 52 }, zinc, Metal );
	railCap( edge + up * 104, { 15, 1570, 9 }, iron );
	for ( float hand : { -1.f, 1.f } ) {
		V3 foot = edge + V3{ 0, hand * 762, 0 };
		contactBox( foot + up * 59, { 50, 46, 118 }, ash );
		box( foot + up * 121, { 61, 56, 11 }, limestone );
		spindle( foot + up * 126, 19, 12, 18, zinc, Metal );
		spindle( foot + up * 144, 12, 0, 28, copper, Metal );
		bridgeCleft( foot, sign, hand );
	}
	// The web terminates at the rail. A less ornate casting at distance
	// keeps the same silhouette, solid posts and clear central span.
	constexpr float pitch = 148;
	for ( int j = -5; j <= 5; ++j ) {
		V3 post = edge + V3{ 0, pitch * j, 0 };
		contactBox( post + up * 60, { 9, 9, 80 }, zinc, Metal );
		if ( !close || j == 5 )
			continue;
		const V3 mid = post + V3{ 0, pitch * .5f, 0 };
		box( mid + up * 59, { 6, 6, 82 }, iron, Metal );
		for ( float side : { -1.f, 1.f } ) {
			V3 root = mid + V3{ 0, side * pitch * .25f, 0 };
			for ( float hand : { -1.f, 1.f } ) {
				V3 toe = root + V3{ 0, hand * 33, 53 };
				V3 neck = root + V3{ 0, hand * 23, 80 };
				beam( toe, neck, 5, zinc );
				beam( neck, root + up * 100, 5, zinc );
				beam( toe, root + up * 20, 4, iron );
			}
		}
		if ( j % 2 == 0 ) {
			V3 boss = mid - V3{ 6 * sign, 0, 57 };
			cuboid( boss, { 3, 0, 0 }, { 0, 10, 10 }, { 0, -10, 10 }, copper, Metal );
		}
	}
}

void riverDeck( const City::Reach& reach ) {
	for ( float sign : { -1.f, 1.f } ) {
		const bool west = sign < 0;
		const float a = west ? 0.f : reach.east, b = west ? reach.west : span;
		slab( a, b, 1750, 3320, 0, ash );
		if ( west ? reach.left == 0 : reach.right == span )
			canopy( { a, 1750, -24 }, { b - a, 0, 0 }, { 0, 1570, 0 } );
	}
}
// Register the actual wet wall only. In particular a coping backface
// facing the street and both horizontal ends of a pile remain dry.
// Set when this construction registers its water. The bank, hull and
// wetted sides of posts read the same owner even if a drain runs below.
float bankTag{};
void wetStock( size_t first, V3 toward = V3{ 0, 0, 0 } ) {
	for ( size_t i = first; i < mesh.vertices.size(); ++i ) {
		auto& v = mesh.vertices[i];
		if ( simd_length_squared( toward ) > 0 ? simd_dot( v.n.xyz, toward ) < .999f : std::abs( v.n.z ) > .5f )
			continue;
		const float label = bankTag;
		if ( !shore::marked( v.p.w, label ) || shore::stock( v.p.w, label ) != v.uv.w )
			throw std::logic_error( "Incompatible stock on a shoreline face" );
		v.uv.w = label;
	}
}
void bankWall( V3 c, V3 size, V3 toward ) {
	const auto first = mesh.vertices.size();
	contactBox( c, size, ash );
	// The cut around an aperture belongs to the same masonry
	// courses as the wall. Segment dimensions alone cannot classify
	// a lintel or an interrupted piece of the retaining face.
	for ( auto i = first; i < mesh.vertices.size(); ++i ) {
		auto& v = mesh.vertices[i];
		if ( v.p.w == float( Stone ) && v.uv.w == 0.f && simd_dot( v.n.xyz, toward ) > .999f )
			v.uv.w = 8.f;
	}
	wetStock( first, toward );
}

// The chart of a wetted object has a stable signed plot and construction
// number. A normal points from exposed masonry or wood into the liquid.
// The bed is a receiver, the deck above it casts a rain shadow. Neither
// is a vertical water stop.
void waterFace( V3 a, V3 b, V3 topA, V3 topB, City::Matter material, unsigned member ) {
	if ( detail >= 2 )
		return;
	const int x = int( origin.x / span ), y = int( origin.y / span );
	const uint64_t plot = uint64_t( ( y + 150 ) * 400 + x + 200 );
	City::WaterEdge edge{ a + origin, b + origin, topA + origin,		  topB + origin,
						  {},		  material,	  ( plot << 32 ) | member };
	const V2 dir = edge.atB( City::Reach::datumCm ) - edge.atA( City::Reach::datumCm );
	if ( !( topA.z > a.z && topB.z > b.z && simd_length_squared( dir ) > 1.e-6f && member ) )
		throw std::logic_error( "Invalid hydraulic edge" );
	edge.intoWater = simd_normalize( V2{ dir.y, -dir.x } );
	record.waterEdges.push_back( edge );
}
void waterPiling( V3 low, V3 half, float height, unsigned member ) {
	const V3 lift{ 0, 0, height };
	const V3 x{ half.x, 0, 0 }, y{ 0, half.y, 0 };
	const V3 rim[] = { low - x - y, low + x - y, low + x + y, low - x + y };
	for ( unsigned k = 0; k < 4; k++ ) {
		V3 a = rim[k], b = rim[( k + 1 ) % 4];
		waterFace( a, b, a + lift, b + lift, City::Matter::Wood, member );
	}
}
void wetFaces( const City::Reach& r, float kerb, float top, float base ) {
	const float h = kerb * .5f;
	const float left = r.left + ( r.left > 0 ? h : 0 ), right = r.right - ( r.right < span ? h : 0 );
	const V3 sw{ left, 1750 + h, base }, se{ right, sw.y, base }, ne{ right, 3320 - h, base },
		nw{ left, ne.y, base };
	const V3 rise{ 0, 0, top - base };
	auto edge = [&]( V3 a, V3 b, unsigned key ) {
		waterFace( a, b, a + rise, b + rise, City::Matter::Stone, key );
	};
	// The interrupted wall runs share geometry with their end returns.
	// The abutments here are continuous.
	if ( r.left > 0 )
		edge( sw, nw, 3 );
	if ( r.right < span )
		edge( ne, se, 4 );
}

// A single immutable indexed surface. The long-wave solver displaces the
// vertices at submission. Banks under the same bridge share every sample
// regardless of the neighbour's distance level. Round in local centimetres
// so the same grid survives rebases at both ends of the city.
template <class Sample> void reachGrid( int columns, int rows, Sample&& at ) {
	const auto first = uint32_t( mesh.vertices.size() );
	const auto stride = uint32_t( rows + 1 );
	const auto size = size_t( columns + 1 ) * stride;
	if ( mesh.vertices.capacity() < mesh.vertices.size() + size )
		mesh.vertices.reserve( std::max( mesh.vertices.size() + size, mesh.vertices.capacity() * 2 ) );
	const auto indices = size_t( columns ) * rows * 6;
	if ( mesh.indices.capacity() < mesh.indices.size() + indices )
		mesh.indices.reserve( std::max( mesh.indices.size() + indices, mesh.indices.capacity() * 2 ) );
	for ( int i = 0; i <= columns; ++i )
		for ( int j = 0; j <= rows; ++j ) {
			mesh.vertices.push_back( at( i, j ) );
			if ( !i || !j )
				continue;
			const uint32_t a = first + ( i - 1 ) * stride + j - 1, b = a + stride, c = b + 1, d = a + 1;
			if ( ( i + j ) & 1 )
				mesh.indices.insert( mesh.indices.end(), { a, b, c, a, c, d } );
			else
				mesh.indices.insert( mesh.indices.end(), { a, b, d, b, c, d } );
		}
}
// The upper interface is the only water primitive in the optical mesh.
// Store the full volume separately, including its real depth at rest.
// A buried shell was producing cross walls at every open channel mouth.
template <class Plan>
unsigned liquidSkin( V3 top, V2 spanCm, float depthCm, V3 colour, int columns, int rows, Plan&& plan ) {
	// The liquid ordinal is stable across solid-detail changes. Keep
	// XY for the chart and W for the bed depth. One-based Z matches
	// the ordinal used by physics::liquidId on this same boundary.
	const auto ordinal = 1 + std::count_if( record.bounds.begin(), record.bounds.end(),
											[]( const auto& b ) { return b.matter == City::Matter::Water; } );
	reachGrid( columns, rows, [&]( int i, int j ) {
		auto v = vertex( origin + simd_make_float3( plan( i, j ), top.z ), V3{ 0, 0, 1 }, colour, Water );
		v.uv.z = float( ordinal );
		v.uv.w = depthCm;
		return v;
	} );
	boundary( top - V3{ 0, 0, depthCm * .5f }, simd_make_float3( spanCm, depthCm ), Water );
	return unsigned( ordinal );
}

void channel( V3 top, V2 spanCm, float depthCm, V3 colour ) {
	// Equal open widths use identical cuts, even at a junction between
	// long and short branches. The half-centimetre lattice keeps junctions
	// and opposite sides of signed page seams exact at the world limits.
	auto cuts = []( float cm ) { return std::max( 1, int( std::lround( cm / 30.f ) ) ); };
	const int columns = cuts( spanCm.x ), rows = cuts( spanCm.y );
	const V2 low = top.xy - .5f * spanCm;
	liquidSkin( top, spanCm, depthCm, colour, columns, rows, [&]( int i, int j ) -> V2 {
		return low + V2{ .5f * std::round( 2 * spanCm.x * i / columns ),
						 .5f * std::round( 2 * spanCm.y * j / rows ) };
	} );
}

void soundings( const City::Reach& reach, V3 centre, float length ) {
	const bool distant = detail >= 2;
	constexpr int stepCm = 24, rows = ( 1570 + stepCm - 1 ) / stepCm;
	const int columns = distant ? 3 : int( std::ceil( length / stepCm ) );
	const auto owner =
		liquidSkin( centre, V2{ length, 1570 }, basinDepth, V3{ .038f, .075f, .092f }, columns, rows,
					[&]( int i, int j ) -> V2 {
						const float x =
							distant ? ( i < 2 ? reach.left + stepCm * i : reach.right - stepCm * ( 3 - i ) )
									: reach.left + std::round( length * i / columns );
						const float y = 1750 + std::round( 1570.f * j / rows );
						return { x, y };
					} );

	record.bounds.back().spillDepthCm = City::Reach::copingCm - centre.z + basinDepth;
	bankTag = shore::attached( centre.z, owner );
	if ( !shore::marked( 43.f, bankTag ) || shore::owner( bankTag ) != owner ||
		 shore::level( bankTag ) != centre.z ) {
		throw std::logic_error( "Shore tag cannot represent hydraulic surface" );
	}
	// The sediment surface is the actual top of the contact bed. Use the
	// authored estuarine medium as the albedo reference. Darker silt near
	// the quay and mixed gravel along the run are art direction. Their
	// abscissae are absolute so two adjoining reaches agree under a deck.
	constexpr int bands = 10;
	const int cuts = distant ? 1 : int( std::ceil( length / 240.f ) );
	const auto& bed = resources::OpticalMedia::District;
	reachGrid( cuts, bands, [&]( int i, int j ) {
		const float x = reach.left + std::round( length * i / cuts );
		const V3 point = origin + V3{ x, 1750.f + 157.f * j, centre.z - basinDepth };
		const uint64_t key = uint64_t( uint32_t( int( point.x ) ) ) << 32 | uint32_t( int( point.y ) );
		const auto grain = Variation::at( bed.uuid, City::source.data.seed, key, 0x53494c54 );
		const float middle = std::min( 1.f, float( std::min( j, bands - j ) ) * .5f );
		const float gravel = middle * ( .35f + .65f * grain.unit( 1 ) );
		const V3 tint = bed.data.bedAlbedo * ( V3{ .52f, .58f, .63f } + V3{ .91f, .81f, .68f } * gravel ) *
						( .86f + grain.unit( 2 ) * .28f );
		return vertex( point, V3{ 0, 0, 1 }, tint, Stone );
	} );
}

void watercourse( const City::Reach& reach ) {
	const V3 centre{ .5f * ( reach.left + reach.right ), 2535, City::Reach::datumCm };
	const float length = reach.right - reach.left;
	soundings( reach, centre, length );
	boundary( centre - V3{ 0, 0, basinDepth + 12 }, { length, 1570, 24 }, Stone );
	record.bounds.back().liquidBed = true;
}

// The fixed waterside rail spans the coping between the two crossings.
// All dimensions are local cm. A north and a south run share a gap and
// an ironwork order, but exposure and repairs belong to individual feet.
struct QuaySpace {
	float cx, gap;
	QuaySpace( float curb, float side ) {
		const float deck = 2500 + side * 202.5f;
		cx = .5f * ( curb + deck );
		gap = std::abs( curb - deck );
	}
	float pitch() const { return ( gap - 17.f ) / 9.f; }
	V3 foot( int i, float y ) const { return V3{ cx + ( i - 4.5f ) * pitch(), y, 0 }; }
};

// The upper arrises are rubbed down to two narrow, bright shoulders.
// Keep the box envelope for a falling body, the real mitres for light.
void quayPalm( V3 top, V3 size, V3 tint, int range ) {
	if ( range >= 2 ) {
		box( top, size, tint, Metal );
		return;
	}
	const V3 a = top - V3{ .5f * size.x, 0, 0 }, b = top + V3{ .5f * size.x, 0, 0 };
	const V3 edge[] = { { 0, -7, -5.5f }, { 0, 7, -5.5f }, { 0, 7, 3 },
						{ 0, 4, 5.5f },	  { 0, -4, 5.5f }, { 0, -7, 3 } };
	const size_t first = mesh.indices.size();
	for ( int i = 0; i < 6; ++i ) {
		const V3 p = edge[i], q = edge[( i + 1 ) % 6];
		const bool bright = i == 2 || i == 4;
		const V3 paint = bright ? tint * 1.22f + ash * .58f : tint * ( i == 0 ? .43f : 1.f );
		serviceFace( a + p, a + q, b + q, b + p, paint, Metal, bright ? .24f : .44f );
	}
	for ( int i : { 1, 3 } ) {
		face( b + edge[0], b + edge[i], b + edge[i + 1], b + edge[i + 2], tint, Metal );
		face( a + edge[0], a + edge[i + 2], a + edge[i + 1], a + edge[i], tint, Metal );
	}
	boundary( top, size, Metal );
	auto& rail = record.bounds.back();
	rail.opticalFirst = uint32_t( first );
	rail.opticalCount = uint32_t( mesh.indices.size() - first );
}

// A lower iron sweep passes through the pins of adjacent castings. Its
// continuous folded arrises replace the unsupported V at half pitch.
void quaySweep( V3 a, V3 b, float dip, V3 tint ) {
	constexpr int count = 4;
	const V3 ledge{ 0, 2.7f, 2 }, heel{ 0, -2.7f, 2 }, keel{ 0, 0, -3.5f };
	V3 p = a + V3{ 0, 0, 62 };
	for ( int i = 1; i <= count; ++i ) {
		const float t = float( i ) / count;
		const V3 q = a + ( b - a ) * t + V3{ 0, 0, 62 - dip * ( 4 * t * ( 1 - t ) ) };
		face( p + heel, q + heel, q + ledge, p + ledge, tint * 1.32f, Metal );
		face( p + ledge, q + ledge, q + keel, p + keel, tint * .83f, Metal );
		face( p + keel, q + keel, q + heel, p + heel, tint, Metal );
		p = q;
	}
}

void quayCasting( V3 foot, int range, bool principal, bool joined, bool round, const Variation& site ) {
	const auto age = environment::Upkeep::existing( site );
	const V3 enamel = ( iron + zinc * .38f ) * ( .78f + .38f * site.unit( 1 ) );
	const V3 bloom = iron * .46f + copper * ( .12f + .23f * age.deposit );
	const V3 rub = ash * .77f + copper * ( .08f + .22f * site.unit( 2 ) );
	const bool repaired = age.lost != 0 && !joined;
	const bool urn = principal && !repaired;
	const float high = urn ? ( round ? 131.f : 126.f ) : repaired ? 106.f : 110.f;

	// One closed upper profile. Its lower ring starts one cm into the
	// coping. The shoulder encloses the handrail and covers the mitre.
	using Ring = std::array<V3, 4>;
	auto bed = [&]( float z, float r ) {
		return Ring{ foot + V3{ -r, -r, z }, foot + V3{ r, -r, z }, foot + V3{ r, r, z },
					 foot + V3{ -r, r, z } };
	};
	Ring row = bed( 12, range < 2 ? 11.5f : 8.5f );
	auto course = [&]( float z, float r, V3 paint ) {
		const Ring next = bed( z, r );
		for ( int i = 0; i < 4; ++i )
			face( row[i], row[( i + 1 ) % 4], next[( i + 1 ) % 4], next[i], paint, Metal );
		row = next;
	};
	if ( range == 0 )
		course( 19, 11.5f, bloom );
	if ( range < 2 ) {
		course( 25, 7.5f, rub * .67f );
		course( 84, 7.5f, repaired ? enamel * 1.47f : enamel );
		if ( !range )
			course( 90, 11, bloom * .69f );
	}
	course( 104, range < 2 ? 11.f : 8.5f, enamel );
	if ( urn && range < 2 ) {
		if ( !range )
			course( 108, 7, rub );
		course( 113, 5, enamel * .67f );
		course( round ? 120 : 117, round ? 9 : 7, zinc );
		if ( !range )
			course( high - 4, 5, rub * .86f );
	}
	const V3 peak = foot + V3{ 0, 0, high };
	if ( range < 2 )
		guard( peak - V3{ 0, 0, 2 }, { 17, 17, 4 } );
	for ( int i = 0; i < 4; ++i )
		face( row[i], row[( i + 1 ) % 4], peak, peak, repaired ? bloom : rub, Metal );
	if ( range )
		return;

	// Both faces show the pin. One new nut stands out against a corroded
	// plate. The eye never disappears with a lost or replaced head.
	for ( float sign : { -1.f, 1.f } ) {
		const V3 centre = foot + V3{ 0, sign * 7, 62 };
		const V3 u{ 6 * sign, 0, 0 }, v{ 0, 0, 8 };
		// A tapered rib runs from the flared shoe into the pin plate.
		// Its edge keeps a brighter line where ropes rub the casting.
		const V3 l = foot + V3{ 5 * sign, sign * 7, 19 };
		const V3 r = foot + V3{ -5 * sign, sign * 7, 19 };
		const V3 toe = foot + V3{ 0, sign * 11.5f, 19 };
		const V3 tip = centre + V3{ 0, sign * 1.5f, -4 };
		const V3 joint = centre + V3{ 0, 0, -4 };
		face( l, toe, tip, joint, enamel * 1.34f, Metal );
		face( toe, r, joint, tip, enamel * .84f, Metal );
		const V3 rim[] = { u, -v, -u, v };
		const V3 head = centre + V3{ 0, sign * 4, 0 };
		const V3 cap = repaired && sign > 0 ? rub : zinc;
		for ( int j = 0; j < 4; ++j )
			face( centre + rim[j], centre + rim[( j + 1 ) % 4], head, head, j < 2 ? cap : cap * .73f, Metal );
	}
}

void quayRail( const QuaySpace& space, float y, float side, bool linked, int range ) {
	const V3 top{ space.cx, y, 97 }, size{ space.gap + 4, 14, 11 };
	const auto order = placement( City::source.uuid, V3{ space.cx, 2535, 97 } ).part( 0x5241494cu );
	const int chief = 3 + int( order.pick( 1, 4 ) );
	const bool round = order.pick( 2, 2 ) != 0;
	const V3 rail = zinc * ( .81f + .32f * order.unit( 3 ) );
	quayPalm( top, size, rail, range );
	if ( range < 2 )
		guard( top, size );
	for ( int i = 0; i < 10; ++i ) {
		const V3 foot = space.foot( i, y );
		const auto site = placement( City::source.uuid, foot ).part( 0x53484f45u );
		const bool end = i == 0 || i == 9;
		const bool joined = linked && i == ( side < 0 ? 0 : 9 );
		const auto first = mesh.indices.size(), start = mesh.vertices.size();
		quayCasting( foot, range, ( end && !joined ) || i == chief, joined, round, site );
		if ( range < 2 && i != 9 )
			quaySweep( foot, space.foot( i + 1, y ), 15 + 7 * site.unit( 4 ), rail );

		// Keep the old physical identity, including the embedded length.
		// The optical path sees this casting and its outgoing sweep once.
		// A movement wall here would clip the camera above open water.
		if ( range < 2 ) {
			boundary( foot + V3{ 0, 0, 50 }, V3{ 15, 15, 100 }, Metal );
			auto& post = record.bounds.back();
			post.opticalFirst = uint32_t( first );
			post.opticalCount = uint32_t( mesh.indices.size() - first );
		}
		const float stain = .26f + .59f * site.unit( 5 );
		for ( size_t j = start; j < mesh.vertices.size(); ++j ) {
			auto& v = mesh.vertices[j];
			const float age = v.p.z <= 25 ? stain : v.p.z > 104 ? .14f : .37f;
			v.n.w = .28f + .44f * age;
			v.uv.w = -4.f - age;
		}
	}
}

void quayRailDistance( const City::Reach& reach, int range ) {
	for ( float hand : { -1.f, 1.f } ) {
		const float y = 2535 + hand * 785;
		// The distant deck and water omit the submerged contact volume.
		// Retain its coping and expose the same 70 cm above the water.
		retainingWall( reach, hand, 31, -61, false );
		for ( float side : { -1.f, 1.f } ) {
			const bool linked = side < 0 ? reach.left == 0 : reach.right == span;
			const QuaySpace space( side < 0 ? reach.west : reach.east, side );
			quayRail( space, y, side, linked, range );
		}
	}
}
