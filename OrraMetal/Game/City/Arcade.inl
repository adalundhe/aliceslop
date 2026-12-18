// Inside Mason. The authoring frame is in local centimetres. The original
// intrados and soffit are the lowest extents, including after stone loss.
// No geometry emitted here creates a lamp, catchment or travel mark.
enum class Reveal { Plain, Court, Gallery };

// A cut stone or bearing block seated against an existing backing face.
// Four independent arrises. A broken corner moves inwards, leaving an
// inclined fracture face instead of a hole through the wall. No rear cap.
void bearing( V3 a, V3 b, V3 c, V3 d, V3 lift, V3 stone, const Variation& wear ) {
	const V3 middle = ( a + b + c + d ) * .25f;
	const V3 seat[] = { a, b, c, d };
	const unsigned spall = wear.pick( 1, 4 ) == 0 ? wear.pick( 2, 4 ) : 4u;
	V3 nose[4];
	for ( unsigned i = 0; i < 4; ++i ) {
		const float cut = .043f + .047f * wear.unit( 3, i ) + ( i == spall ? .29f : 0.f );
		nose[i] = seat[i] + lift + ( middle - seat[i] ) * cut;
	}
	dressed( nose[0], nose[1], nose[2], nose[3], stone, District );
	for ( unsigned i = 0; i < 4; ++i ) {
		const unsigned next = ( i + 1 ) % 4;
		const bool split = i == spall || next == spall;
		dressed( seat[i], seat[next], nose[next], nose[i], stone * ( split ? 1.09f : .78f ), District );
	}
}

// Iron pattress against the brick spandrel. Rolled perimeter and a forged
// central head, paler on the replaced pair. The inner rod is concealed.
void pattress( V3 c, V3 out, float width, const Variation& repair ) {
	const V3 up{ 0, 0, 1 }, side = simd_cross( up, out );
	const bool renewed = repair.pick( 1, 5 ) == 0;
	const V3 ironwork = renewed ? zinc : iron + ( copper - iron ) * ( .12f * repair.unit( 2 ) );
	const V3 rim[] = { side * width, up * ( 1.23f * width ), -side * width, -up * ( 1.23f * width ) };
	const V3 head = c + out * ( .79f * width );
	for ( int i = 0; i < 4; ++i ) {
		const V3 a = rim[i], b = rim[( i + 1 ) % 4];
		const V3 u = c + a * .61f + out * 1.8f, v = c + b * .61f + out * 1.8f;
		face( c + a, c + b, v, u, ironwork, Metal );
		face( u, v, head, u, renewed ? copper : ironwork * 1.53f, Metal );
	}
}

// A custom lining uses the actual archPoint cuts on both sides of each
// recess. Shared arrises keep adjacent pieces watertight at the crown.
void arcadeReveal( Reveal reveal, V3 spring, V3 across, float radius, float rise, float depth, int cuts ) {
	const V3 up{ 0, 0, 1 }, forward = simd_cross( up, across );
	const bool gallery = reveal == Reveal::Gallery, close = detail == 0;
	const auto placeKey = placement( City::source.uuid, spring ).part( 0x41524348u );
	const int district = region( int( origin.x / span ), int( origin.y / span ) );
	// Local quarry colour, shop dressing and later repairs vary separately.
	const float mix = .16f + .055f * district + .19f * placeKey.unit( 1 );
	const V3 stock = ash + ( limestone - ash ) * mix;
	const float cut = gallery ? 3.8f : 1.8f;
	// The existing outer rolls return 3 cm behind each gallery face.
	const float land = gallery ? 3.f : 0.f;
	for ( int j = -cuts; j < cuts; ++j ) {
		const auto wear = placeKey.part( unsigned( j + cuts ) + 1u );
		auto p = [&]( int i, float offset ) {
			return archPoint( spring, across, radius + offset, rise + offset, float( i ) / cuts );
		};
		auto band = [&]( float x, float r, float next, float s, V3 colour ) {
			dressed( p( j, r ) + forward * x, p( j + 1, r ) + forward * x, p( j + 1, s ) + forward * next,
					 p( j, s ) + forward * next, colour, District );
		};
		const V3 stone = stock * ( .8f + .23f * wear.unit( 1 ) );
		if ( close ) {
			const float roll = gallery ? 19.f : 0.f;
			const float lip = gallery ? 26.f : 5.f;
			if ( gallery )
				band( land, 0, roll, 0, stone );
			band( roll, 0, lip, cut, stone * .61f );
			band( lip, cut, depth - lip, cut, stone * .75f );
			band( depth - lip, cut, depth - roll, 0, stone * .56f );
			if ( gallery )
				band( depth - roll, 0, depth - land, 0, stone );
		} else
			band( land, 0, depth - land, 0, stone * .77f );

		if ( !gallery )
			continue;
		// Leave the spring caps, projecting key and both dressed rolls free.
		// Six longer stones survive the transition to the street mesh.
		const int station = j < 0 ? -j - 1 : j;
		const bool binder = station % 4 == 1;
		if ( station == cuts - 1 || ( !close && !binder ) )
			continue;
		for ( int side = 0; side < 2; ++side ) {
			const auto joint = wear.part( unsigned( side ) + 1u );
			const V3 out = side ? forward : -forward;
			const float gap = .012f + .022f * joint.unit( 1 );
			const float lo = !side && j == 0 ? .47f : gap;
			const float hi = !side && j == -1 ? .53f : 1.f - gap;
			auto at = [&]( float t, float r ) {
				const V3 a = p( j, r ), b = p( j + 1, r );
				return a + ( b - a ) * t + forward * ( side ? depth : 0.f );
			};
			const V3 a = at( lo, 18 ), b = at( lo, 50 ), c = at( hi, 50 ), d = at( hi, 18 );
			const V3 lift = out * ( ( binder ? 10.f : 4.f ) + 2.f * joint.unit( 2 ) );
			const V3 colour = joint.pick( 3, 13 ) == 0 ? limestone * .91f : stone;
			bearing( a, side ? d : b, c, side ? b : d, lift, colour, joint.part( 4 ) );
		}
	}
	// Reserve tie plates for the wide, shallow openings. The narrower
	// cross-lane carries just the cut stone return.
	if ( close && radius > 1.5f * rise ) {
		for ( int side = 0; side < ( gallery ? 2 : 1 ); ++side )
			for ( int flank : { -1, 1 } ) {
				const V3 base = spring + forward * ( side ? depth : 0.f );
				const V3 c = base + across * ( flank * radius * ( gallery ? .993f : .91f ) ) +
							 up * ( rise * ( gallery ? .66f : .87f ) );
				pattress( c, side ? forward : -forward, gallery ? 10.f : 8.f,
						  placeKey.part( 0x100u + unsigned( 2 * side + ( flank > 0 ) ) ) );
			}
	}
}

// Horizontal crossing. Keep the same four edges, top, minimum headroom,
// material and single structural contact. Recess only the exposed soffit.
template <class Bay> void crossingBed( V3 c, V3 size, int range, const Bay& bay ) {
	const V3 up{ 0, 0, 1 }, x{ 1, 0, 0 }, y{ 0, 1, 0 };
	const V3 half = size * .5f;
	const V3 floor = c - up * half.z;
	const auto shop = placement( City::source.uuid, c ).part( 0x42454453u );
	if ( range != 0 ) {
		box( c, size, limestone, Stone, range < 2 );
		if ( range >= 2 )
			return;
	} else {
		const V3 u = x * half.x, v = y * half.y, h = up * size.z;
		// Clockwise from above. The panels subdivide the lower face only.
		const V3 rim[] = { floor - u - v, floor - u + v, floor + u + v, floor + u - v };
		face( rim[0] + h, rim[3] + h, rim[2] + h, rim[1] + h, limestone, Stone );
		for ( int i = 0; i < 4; ++i ) {
			const V3 a = rim[i], b = rim[( i + 1 ) % 4];
			face( a, a + h, b + h, b, limestone, Stone );
		}
		for ( int j = 0; j < 7; ++j ) {
			const float a = j == 0 ? c.y - half.y : .5f * ( bay( j - 1 ) + bay( j ) );
			const float b = j == 6 ? c.y + half.y : .5f * ( bay( j ) + bay( j + 1 ) );
			const V3 left = V3{ c.x, a, floor.z } - u, right = V3{ c.x, b, floor.z } - u;
			const V3 outer[] = { left, right, right + 2.f * u, left + 2.f * u };
			const float depth = 2.7f + 1.6f * shop.unit( 1, j );
			const V3 lip = y * ( 13.f + 4.f * shop.unit( 2 ) );
			const V3 shoulder = x * 29.f;
			const V3 inner[] = { outer[0] + shoulder + lip + up * depth, outer[1] + shoulder - lip + up * depth,
								 outer[2] - shoulder - lip + up * depth,
								 outer[3] - shoulder + lip + up * depth };
			for ( int i = 0; i < 4; ++i ) {
				const int next = ( i + 1 ) % 4;
				dressed( outer[i], outer[next], inner[next], inner[i], limestone * .71f, District );
			}
			dressed( inner[0], inner[1], inner[2], inner[3], ash * ( .8f + .3f * shop.unit( 3, j ) ),
					 District );
		}
		solid( c, size, 0.f, Stone );
	}
	// The drip's outer arris is under the existing roof projection. Exposed
	// bearings fall exactly under alternating mullion piers, clear of glass.
	for ( float side : { -1.f, 1.f } ) {
		const V3 out = x * side, along = y * side, start = c + out * half.x;
		const V3 end = along * ( half.y - 122.f );
		const V3 profile[] = { start + up * 14.f, start + up * 11.f + out * 7.f, start + up * 3.f + out * 7.f,
							   start - up };
		for ( int i = 0; i < 3; ++i )
			dressed( profile[i] - end, profile[i + 1] - end, profile[i + 1] + end, profile[i] + end,
					 i == 2 ? soot : ash, District );
		dressed( profile[0] + end, profile[1] + end, profile[2] + end, profile[3] + end, ash, District );
		dressed( profile[3] - end, profile[2] - end, profile[1] - end, profile[0] - end, ash, District );
		for ( int k = -1; k <= 1; ++k ) {
			if ( range && k )
				continue;
			const int j = 3 + int( shop.pick( 4, 2 ) ) + 2 * k;
			V3 seat = start - up * 8.f;
			seat.y = .5f * ( bay( j - 1 ) + bay( j ) );
			const V3 w = along * 22.f, h = up * 6.f;
			bearing( seat - w - h, seat + w - h, seat + w + h, seat - w + h, out * 6.5f, ash,
					 shop.part( 0x200u + 2u * unsigned( j ) + unsigned( side > 0 ) ) );
		}
	}
}

// One half of a paired rib. The heel is let into the shoe. The upper
// arris meets the deepest recess of the existing floor, even over a bed joint.
void viaductRib( V3 foot, V3 along, float run, int range, const Variation& pattern ) {
	constexpr float height = 234, half = 10, lip = 8;
	const V3 up{ 0, 0, 1 }, out = simd_cross( along, up );
	const auto repair = placement( City::source.uuid, foot ).part( 0x50494e53u );
	const float wash = repair.unit( 1 );
	const V3 skin = pattern.pick( 1, 3 ) ? V3{ .044f, .084f, .079f } : V3{ .114f, .054f, .039f };
	const float post = .094f + pattern.unit( 2 ) * .036f;
	const float spring = .54f + .15f * pattern.unit( 3 );
	const float gauge = .85f + pattern.unit( 4 ) * .042f;
	const V3 depth = out * half, flange = depth * 1.34f;
	const int pieces = range >= 2 ? 4 : 6;
	const int eyes = pieces - 2;
	const V3 step = along * run;
	auto lower = [&]( float t ) { return foot + step * t + up * ( height * gauge * t * ( 2 - t ) ); };
	auto top = [&]( float t ) { return foot + step * t + up * height; };
	const auto start = mesh.vertices.size();
	for ( int i = 0; i < pieces; ++i ) {
		const float t = float( i ) / pieces, u = float( i + 1 ) / pieces;
		const V3 a = lower( t ), b = lower( u ), c = top( u ), d = top( t );
		const V3 left = a - up * lip, right = b - up * lip;
		const V3 paint = skin * ( .88f + .17f * repair.unit( 2, i ) );
		if ( i < eyes ) {
			const V3 rim[] = { a, b, c, ( c + d ) * .5f, d };
			auto p = [&]( float x, float y ) {
				const V3 low = a + ( b - a ) * x;
				return low + ( d + ( c - d ) * x - low ) * y;
			};
			const V3 eye[] = { p( post, .19f ), p( 1 - post, .19f ), p( 1 - post, spring ), p( .5f, .87f ),
							   p( post, spring ) };
			for ( int j = 0; j < 5; ++j ) {
				const int k = ( j + 1 ) % 5;
				const V3 colour = j == 0 ? paint * 1.34f : paint;
				face( rim[j] + depth, rim[k] + depth, eye[k] + depth, eye[j] + depth, colour, Metal );
				face( rim[k] - depth, rim[j] - depth, eye[j] - depth, eye[k] - depth, colour, Metal );
				const V3 edge = j ? iron * .72f : V3{ .16f, .068f, .026f } * ( .54f + .47f * wash );
				serviceFace( eye[j] + depth, eye[k] + depth, eye[k] - depth, eye[j] - depth, edge, Metal,
							 j ? .508f : .714f );
			}
		} else {
			face( a + depth, b + depth, c + depth, d + depth, paint, Metal );
			face( b - depth, a - depth, d - depth, c - depth, paint, Metal );
		}
		// Exposed lower arrises take water from the web. The overhang
		// and its shaded return remain visible from the approach below.
		const V3 worn = ( ash * .82f + copper * .23f ) * ( .81f + .34f * wash );
		serviceFace( a + depth, left + flange, right + flange, b + depth, worn, Metal, .371f );
		serviceFace( b - depth, right - flange, left - flange, a - depth, worn, Metal, .371f );
		face( left + flange, left - flange, right - flange, right + flange, iron, Metal );
	}
	const auto end = mesh.vertices.size();
	for ( auto i = start; i < end; ++i ) {
		auto& vertex = mesh.vertices[i];
		const float age = vertex.n.w == .714f ? .86f : .16f + .3f * wash;
		vertex.uv.w = -4.f - age;
	}
	if ( range < 2 ) {
		// Riveted end connections sit in the solid part of the first post.
		for ( float sign : { -1.f, 1.f } ) {
			const V3 pin = foot + depth * sign + along * 7.2f + up * 62;
			pattress( pin, out * sign, 5.5f, repair.part( sign > 0 ? 3 : 4 ) );
		}
	}
}

// The ashlar receiver and the two iron shoes occupy the existing pier
// of masonry, between the outermost sill and the edge of the cornice.
// Distances measured from the bare wall. The rear returns enter by 2 cm.
void crossingPier( V3 wall, V3 out, int range, float run, const Variation& cast ) {
	const V3 up{ 0, 0, 1 }, side = simd_cross( up, out );
	const auto stone = placement( City::source.uuid, wall ).part( 0x50524553u );
	const auto wear = environment::Upkeep::existing( stone );
	const V3 hard = soot * ( .83f + .32f * stone.unit( 1 ) );
	const V3 shaft = ash * ( .96f - .19f * wear.deposit );
	const V3 cap = limestone * ( .73f + .19f * stone.unit( 3 ) );
	using Rim = std::array<V3, 6>;
	auto section = [&]( float z, float half, float reach ) {
		const V3 a = wall + up * z;
		const V3 h = side * half, v = out * reach;
		const V3 heel = a - out * 2, toe = a + v;
		return Rim{ heel - h,			toe - h - out * 9, toe - h + side * 9,
					toe + h - side * 9, toe + h - out * 9, heel + h };
	};
	const bool active = range < 2;
	Rim bottom = section( 0, 72, 80 );
	auto course = [&]( float z, float half, float reach, V3 colour ) {
		const Rim top = section( z, half, reach );
		for ( int j = 0; j < 5; ++j )
			face( bottom[j], bottom[j + 1], top[j + 1], top[j], colour * ( ( j == 1 || j == 3 ) ? 1.24f : 1.f ),
				  Stone );
		bottom = top;
	};
	size_t first = mesh.indices.size();
	if ( range == 0 )
		course( 9 + 17 * wear.waterline, 72, 80, hard * .47f );
	course( 39, 72, 80, hard );
	course( 48, 65, 70, cap );
	if ( !range ) {
		// One worn bed survives low down, where wheels rubbed the foot.
		course( 96, 65, 70, shaft * .74f );
		course( 99, 63, 68, hard );
		course( 103, 65, 70, shaft );
	}
	course( 221, 65, 70, shaft );
	if ( active ) {
		meshSolid( first, wall + out * 40 + up * 110.5f, { 144, 80, 221 }, 0, Stone );
		first = mesh.indices.size();
	}
	course( 243, 72, 95, shaft * .75f );
	if ( active )
		course( 248, 72, 95, hard );
	course( 258, 72, 95, cap );
	face( bottom[0], bottom[1], bottom[4], bottom[5], cap, Stone );
	face( bottom[1], bottom[2], bottom[3], bottom[4], cap, Stone );
	for ( float hand : { -1.f, 1.f } ) {
		const V3 axis = wall + side * ( hand * 48 );
		// A flat sole carries the inclined flange and a vertical end post.
		// Both overlap the shoe by a centimetre. The post closes the web.
		box( axis + out * 47 + up * 263.5f, { 40, 60, 13 }, iron, Metal );
		box( axis + out * 41 + up * 390, { 24, 32, 242 }, zinc * .77f, Metal );
		viaductRib( axis + out * 57 + up * 277, out, run, range, cast );
	}
	if ( active )
		meshSolid( first, wall + out * 47.5f + up * 239.5f, { 144, 95, 37 }, 0, Stone );
}

// The middle terrace owns the masonry at either end of this street.
// Use exactly the same setbacks as the building, even when the lower
// neighbour has another detail level or has not streamed in yet.
static float terraceOffset( uint32_t spec, bool back ) {
	return back ? float( ( spec >> 7 ) % 4 ) * 22 : float( spec % 4 ) * 41;
}

template <class Bay> void crossingFrame( V3 bed, int range, const Bay& bay ) {
	const int x = int( origin.x / City::block ) * 3 + 1;
	const int y = int( origin.y / City::block );
	const float south = 4280 - City::block - terraceOffset( hash( x, y - 1 ), true );
	const float north = 1080 + terraceOffset( hash( x, y ), false );
	const float run = .5f * ( north - south ) - 57;
	const auto cast = placement( City::source.uuid, bed ).part( 0x5350414eu );
	const float spine = bed.x + 25;
	crossingPier( { spine, south, 0 }, { 0, 1, 0 }, range, run, cast );
	crossingPier( { spine, north, 0 }, { 0, -1, 0 }, range, run, cast );
	if ( range >= 2 )
		return;
	// The occupied walls stand wider than the ribs. Seat each window
	// pier on a short transverse iron beneath the overhanging edge.
	for ( float hand : { -1.f, 1.f } ) {
		const float heel = spine + 57 * hand, edge = bed.x + 178 * hand;
		for ( int j = 1; j < 7; ++j ) {
			const float at = .5f * ( bay( j - 1 ) + bay( j ) );
			box( { .5f * ( heel + edge ), at, 503 }, { std::abs( edge - heel ), 22, 16 },
				 iron * ( .87f + .41f * cast.unit( 6, j ) ), Metal );
		}
	}
}

// The north page owns the complete pair, including both returns. No
// dependency on the other draw job or its detail level. The line is
// visual ironwork, above all street and gameplay surfaces in this run.
void subscribers( int x, int y, City::Use north, int range ) {
	using Use = City::Use;
	constexpr int nx = StaticTile::halfWidth / City::source.data.parcelMetres;
	constexpr int ny = StaticTile::halfDepth / City::source.data.parcelMetres;
	if ( range > 2 || y <= -ny || !ordinaryFrontage( x, y ) || !ordinaryFrontage( x, y - 1 ) )
		return;
	const bool dock = north == Use::Quay;
	// A basin office, a trade court or the start of the quay district.
	// Never run a second service through a rear warehouse or a church.
	if ( !dock && north != Use::Court &&
		 !( north == Use::Terrace && x + 1 < nx && City::hasBasin( x + 1, y ) ) )
		return;
	const auto south = City::landUse( x, y - 1 );
	if ( south != Use::Terrace && !( dock && south == Use::Court ) )
		return;
	const auto released = [&]( int row, int end ) {
		const auto court = City::forecourt( x, row );
		return court.side > 0 && court.end == end;
	};
	if ( released( y - 1, 1 ) || ( !dock && released( y, -1 ) ) )
		return;

	// Same outer wing, pier and wall plane as housing and warehouseWalls.
	// A raised bracket occupies the solid pier halfway between two sashes.
	constexpr float width = 3580.f / 3;
	const V3 anchor{ 700.f + 2.5f * width, 0, 0 };
	const auto lot = placement( City::source.uuid, anchor ).part( 0x4c494e45u );
	if ( north == Use::Court && lot.pick( 1, 3 ) != 0 )
		return;
	const auto wing = [&]( int row, bool back ) {
		const float d = terraceOffset( hash( 3 * x + 2, row ), back );
		const float side = lot.pick( back ? 2 : 3, 2 ) ? -1.f : 1.f;
		return V3{ anchor.x + side * width * .148f, back ? 4280 - City::block - d : 1080 + d, 0 };
	};
	const float end = 2500 + 3.5f * resources::Factors::Canal.data.yard;
	const V3 rear = wing( y - 1, true ), front = dock ? V3{ end, 3583.5f, 0 } : wing( y, false );
	const V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
	const V3 across = lot.pick( 4, 2 ) ? X : -X;
	const float level = ( dock ? 610.f : 554.f ) + 6 * lot.pick( 5, 4 );
	const float reach = 64, pitch = 44;
	const V3 tar = iron * ( .37f + .21f * lot.unit( 6 ) );
	// A solid intervening tenancy takes its own paired shoes. Both
	// spans terminate at the outer cheeks. No wire crosses the building.
	auto connect = [&]( V3 a, V3 b, unsigned run ) {
		const float length = simd_length( b.xy - a.xy - V2{ 0, 2 * reach } );
		// q = half span / catenary constant. Both pins are level. A cosh
		// evaluated with this small q has a sag close to q / 4 of the span.
		const float q = .050f + .026f * lot.unit( 7, run );
		const float scale = length / ( 2 * q ), endCosh = std::cosh( q );
		const auto pin = [&]( V3 p, float sign, int k ) {
			return p + across * ( k ? 16.f : -16.f ) + sign * Y * reach + Z * ( level + k * pitch );
		};

		// Triangular section in the XZ plane. Every segment advances in Y,
		// including the two tails, so all three faces retain outward winding.
		const V3 corners[] = { 2 * Z, -1.73f * X - Z, 1.73f * X - Z };
		const auto wire = [&]( V3 left, V3 right ) {
			for ( int i = 0; i < 3; ++i ) {
				const V3 u = corners[i], v = corners[( i + 1 ) % 3];
				face( left + u, right + u, right + v, left + v, tar, Metal );
			}
		};
		for ( int k = 0; k < 2; ++k ) {
			const V3 start = pin( a, 1, k ), stop = pin( b, -1, k );
			const int cuts = range == 0 ? ( dock ? 12 : 8 ) : range == 1 ? 6 : 4;
			V3 prev = start;
			for ( int i = 1; i <= cuts; ++i ) {
				const float t = float( i ) / cuts;
				const float fall = scale * ( endCosh - std::cosh( q * ( 2 * t - 1 ) ) );
				const V3 next = i == cuts ? stop : start + ( stop - start ) * t - Z * fall;
				wire( prev, next );
				prev = next;
			}
		}

		for ( float sign : { 1.f, -1.f } ) {
			const V3 foot = sign > 0 ? a : b, out = sign * Y;
			const auto history = environment::Upkeep::existing( lot.part( ( sign > 0 ? 8 : 9 ) + 4 * run ) );
			const V3 oxide = iron + copper * ( .12f + .23f * history.deposit );
			const V3 white = V3{ .52f, .54f, .46f } * ( 1.f - .31f * history.deposit );
			// Backplate extends two centimetres into solid brick. A pair of
			// stepped arms bear on the same plate and have separate sleeves.
			box( foot + Z * level + out * 2, V3{ 54, 8, 112 }, oxide, Metal );
			for ( int k = 0; k < 2; ++k ) {
				const V3 p = pin( foot, sign, k );
				const V3 hand = across * ( k ? 1.f : -1.f );
				// Keep the line against the outer cheek of the neck. It
				// never passes through the centre of the insulating head.
				const V3 seat = p - hand * 5.5f, bed = seat - Z * 15;
				box( bed - out * 26, V3{ 12, 68, 8 }, iron, Metal );
				if ( range < 2 ) {
					// Solid triangular gusset bears between the underside of
					// the spindle arm and the plate. The original bolts remain
					// visible on the opposite corners of the plate.
					const V3 h = X * ( sign * 2.5f );
					const V3 l = bed - out * 60 - Z * 2, r = bed - out * 6 - Z * 2, d = l - Z * 34;
					face( l + h, d + h, r + h, l + h, oxide, Metal );
					face( l - h, r - h, d - h, l - h, oxide, Metal );
					face( d - h, d + h, l + h, l - h, iron, Metal );
					face( r - h, r + h, d + h, d - h, oxide * .72f, Metal );
					if ( !range )
						box( l + out * 3 - Z * 27 - hand * 11, V3{ 7, 6, 7 }, zinc, Metal );
				}
				// Glazed skirt, neck, and a rounded cap. Use the existing
				// light-coloured solid material without a glass fixture.
				const int n = range == 0 ? 6 : 4;
				auto skirt = [&]( float z, float lo, float top, float hi, V3 tint ) {
					const auto ring = [&]( int j ) {
						const float t = 2 * pi * float( j % n ) / n;
						return X * cosf( t ) + Y * sinf( t );
					};
					for ( int j = 0; j < n; ++j ) {
						const V3 u = ring( j ), v = ring( j + 1 );
						face( seat + u * lo + Z * z, seat + v * lo + Z * z, seat + v * hi + Z * top,
							  seat + u * hi + Z * top, tint, Stone );
					}
				};
				if ( range == 0 ) {
					skirt( -12, 5, -8, 9, white * .65f );
					skirt( -8, 9, -3, 5, white );
					skirt( -3, 5, 3, 6, white * .75f );
				} else
					skirt( -12, 6, 3, 5, white );
				skirt( 3, range ? 5 : 6, 8, 0, white );
				const V3 socket = p - out * ( reach + 2 ) + Z * 3;
				if ( range == 0 )
					box( socket + out * 10 - Z * 2 + hand * 5, V3{ 10, 6, 10 }, white * .68f, Stone );
				const V3 bend = p - out * 30 + hand * 18 - Z * ( 13 + history.waterline * 8 );
				if ( sign > 0 ) {
					wire( socket, bend );
					wire( bend, p );
				} else {
					wire( p, bend );
					wire( bend, socket );
				}
			}
		}
	};
	if ( !dock ) {
		connect( rear, front, 0 );
		return;
	}
	const auto wharf = environment::Wharf::at( origin, City::reach( x, y ) );
	const auto& office = wharf.range[1];
	const auto& plot = office.state;
	// Keep the take-off over brick halfway between the last two full
	// jambs. The 17 cm stand leaves both porcelain heads clear of the
	// soffits. Even in the far mesh the new plate has a masonry backing.
	const float pier = plot.right - 2 * plot.width() / office.variant.bays;
	auto plinth = [&]( float base, float side ) {
		box( { pier, base + 8 * side, level }, { 67, 18, 125 }, office.base->data.trim * .66f, Brick );
		return V3{ pier, base + 17 * side, 0 };
	};
	connect( rear, plinth( plot.street, -1 ), 1 );
	connect( plinth( plot.water, 1 ), front, 2 );
}
