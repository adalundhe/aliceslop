// A row shares a high party wall under each valley. Its flues rise on
// the solid wing, clear of the centre passage and the open court.
struct HouseRoof {
	float x, front, back, width, eave, ridge;
	V3 wall;
	float run() const { return width * .533f; }
};

void houseStacks( const HouseRoof& roof, int wing, uint32_t spec, int range ) {
	const auto& [x, front, back, width, eave, ridge, wall] = roof;
	const float side = wing == 1 ? ( spec & 16 ? 1.f : -1.f ) : float( 1 - wing );
	const float chase = x + side * ( wing == 1 ? .28f * width : .5f * width - 55 );
	if ( wing != 1 )
		box( { chase + side * 35, ( front + back ) * .5f, eave + 38 }, { 34, back - front - 52, 104 },
			 wall * .82f, Brick );
	const bool pair = ( ( spec >> 17 ) % 3 ) == 0;
	const float y = ( spec & 8192 ) ? back - 203 : front + 203;
	const float high = ridge + 97.f + 32 * ( ( spec >> 23 ) % 5 );
	const float bottom = eave - 8;
	const V3 stain = soot * .66f + wall * .39f;
	const float length = pair ? 68.f : 112.f;
	for ( int i = 0; i < ( pair ? 2 : 1 ); ++i ) {
		const float cy = pair ? y + ( i ? 52.f : -52.f ) : y;
		const float top = high - i * 48;
		box( { chase, cy, ( bottom + top ) * .5f }, { 88, length, top - bottom }, stain, Brick );
		if ( range >= 3 )
			continue;
		box( { chase, cy, top - 17 }, { 104, length + 16, 24 }, ash, Stone );
		if ( range < 2 )
			for ( float dx : { -21.f, 21.f } ) {
				const V3 foot{ chase + dx, cy, top };
				constexpr float rise = 52;
				spindle( foot, 17, 13, rise, wall * 1.22f, Brick, 6 );
				// The clear bore is inscribed inside the hexagonal lip.
				outlet( foot + V3{ 0, 0, rise }, 10, City::Source::Hearth );
			}
	}
}

// Raised masonry at one end of the row. Every tread has a top and two
// returns. The same stepped outline survives on the outer skyline.
void crowSteps( V3 foot, V3 along, V3 out, const HouseRoof& roof, int tiers, int range ) {
	const V3 up{ 0, 0, 1 };
	const V3 back = -44.f * out;
	const float rise = roof.ridge - roof.eave;
	const float step = .49f * roof.width / tiers;
	float low = -8;
	for ( int i = tiers; i > 0; --i ) {
		const float half = i * step, inner = ( i - 1 ) * step;
		const float high = rise * ( 1.f - inner / roof.run() ) + 48;
		const V3 a = foot - along * half + up * low, b = foot + along * half + up * low;
		const V3 d = foot - along * half + up * high, c = foot + along * half + up * high;
		face( a, b, c, d, roof.wall, Brick );
		face( b + back, a + back, d + back, c + back, roof.wall, Brick );
		face( a + back, a, d, d + back, roof.wall * .76f, Brick );
		face( b, b + back, c + back, c, roof.wall * .76f, Brick );
		if ( i == tiers )
			face( a + back, b + back, b, a, soot, Brick );
		auto cap = [&]( V3 l, V3 r ) {
			face( l, r, r + back, l + back, ash, Stone );
			if ( range < 2 )
				box( ( l + r + back ) * .5f - up * 4, { std::abs( r.x - l.x ) + 10, 58, 17 }, ash, Stone );
		};
		if ( i == 1 )
			cap( d, c );
		else {
			cap( d, d + along * step );
			cap( c - along * step, c );
		}
		low = high;
	}
}

void houseEnds( const HouseRoof& roof, int accent, uint32_t spec, int range ) {
	const auto& [x, front, back, width, eave, ridge, wall] = roof;
	const V3 up{ 0, 0, 1 };
	for ( int sign : { -1, 1 } ) {
		const V3 out{ 0, float( sign ), 0 }, along{ -out.y, 0, 0 };
		const V3 foot{ x, sign < 0 ? front - 32 : back + 32, eave };
		if ( sign == accent )
			crowSteps( foot, along, out, roof, 3 + int( ( spec >> 25 ) & 1 ), range );
		else {
			// Stop the brick at the boundary between houses. Slate drips
			// beyond that line. Adjacent gables no longer overlap in X.
			const V3 half = along * ( .5f * width );
			const V3 knee = up * ( ( ridge - eave ) * ( 1.f - .5f * width / roof.run() ) );
			const V3 peak = foot + up * ( ridge - eave );
			face( foot - half, foot + half, foot + half + knee, foot - half + knee, wall, Brick );
			face( foot - half + knee, foot + half + knee, peak, foot - half + knee, wall, Brick );
		}
		if ( range >= 3 )
			continue;
		const V3 sill = foot + up * 47;
		const bool pair = sign == accent || ( spec & 128 );
		if ( pair )
			for ( float dx : { -58.f, 58.f } )
				houseWindow( sill + along * dx, false, sign, 40, 87, false, false, range );
		else
			houseWindow( sill, false, sign, 54, 94, false, false, range );
		if ( range < 2 )
			box( sill - up * 6, { pair ? 232.f : 142.f, 28, 14 }, limestone, Stone );
	}
}

// The tenancy keeps its own glass, light and sill. A vertical stack shares
// a joiner's pattern. Patching, exposed joints and washing vary by opening.
void houseWindow( V3 sill, bool xWall, int sign, float r, float h, bool lit, bool carved, int range,
				  V3 tint = gold ) {
	if ( range >= 3 && !lit )
		return;
	const V3 up{ 0, 0, 1 };
	const V3 out = xWall ? V3{ float( sign ), 0, 0 } : V3{ 0, float( sign ), 0 };
	const V3 across{ -out.y, out.x, 0 };
	auto point = [&]( float x, float z, float depth ) { return sill + across * x + up * z + out * depth; };
	const unsigned slot = unsigned( xWall ) * 2 + unsigned( sign > 0 );
	const auto column = environment::Address::local( origin, V3{ sill.x, sill.y, 0 }, slot );
	const Variation shop = Variation::at( City::source.uuid, City::source.data.seed, column.owner, column.key )
							   .part( 0x53415348u );
	const unsigned family = shop.pick( 1, 4 );
	const unsigned level = range >= 2 ? 2 : ( range == 0 && carved ? 0 : 1 );
	const float crown = h + 1.5f * r;
	const bool farLight = level == 2 && lit;
	const size_t first = mesh.vertices.size();
	if ( level < 2 ) {
		// Keep the six triangles, tint, normal and luminous area unchanged.
		lancet( sill, xWall, sign, r, h, lit, false, tint );
	} else {
		const V3 base = sill + out * 2;
		const V3 half = across * r, high = base + up * ( farLight ? h + r : h );
		face( base - half, base + half, high + half, high - half, lit ? tint : teal * .34f, Glass,
			  lit ? .96f : 0.f );
		if ( !lit )
			face( high - half, high + half, point( 0, crown, 2 ), high - half, teal * .34f, Glass );
	}

	// Negative exact integers mark backed panes for the street material.
	// 1..4 detailed, 5..8 street, 9..12 distant. Keep projected UVs and
	// use positive W only here. Negative W identifies luminous fixtures.
	// U faces right from outside the room.
	const auto opening = environment::Address::local( origin, sill, slot );
	const Variation repair = shop.part( opening.key );
	const float metrics = casement::measurements( 2.f * r, h, repair.word( 0x524f4f4du ) >> 24u );
	const uint32_t tag = ( 1u + family + level * 4u ) << 16;
	const V3 centre = origin + sill;
	const float height = farLight ? h + r : crown;
	auto quantize = []( float s ) { return uint32_t( std::clamp( s, 0.f, 1.f ) * 254.f + .5f ); };
	for ( size_t j = first; j < mesh.vertices.size(); ++j ) {
		auto& v = mesh.vertices[j];
		const V3 d = v.p.xyz - centre;
		// Runtime projects right with up x forward. Looking into this
		// facade forward is -out. Across follows the opposite winding.
		const auto u = quantize( .5f - .5f * simd_dot( d, across ) / r );
		v.uv.z = -float( tag | ( u << 8 ) | quantize( d.z / height ) );
		v.uv.w = metrics;
	}
	if ( level == 2 )
		return;

	const float wash = repair.unit( 3 );
	const unsigned replacement = repair.pick( 8, 13 );
	const float width = std::clamp( .2f * r, 8.f, 15.f );
	const V3 dress = ash + ( limestone - ash ) * ( .12f + .61f * shop.unit( 2 ) );
	const V3 key = V3{ .183f, .076f, .053f } * ( .86f + .23f * wash );
	const V3 joinery = ( iron + ( zinc - iron ) * shop.unit( 4 ) ) * ( .84f + .28f * wash );
	const bool full = level == 0;
	const bool brickHead = family == 1 || family == 3;

	// Each arch band follows the actual pane shoulder, including the two
	// short arcs to the point. The far side of the hood returns to masonry.
	auto profile = [&]( float pad, float depth ) {
		float w = r + pad;
		const float shoulder = h + .95f * w;
		return std::array<V3, 7>{ point( -w, 0, depth ),
								  point( -w, h, depth ),
								  point( -.73f * w, shoulder, depth ),
								  point( 0, h + 1.5f * w, depth ),
								  point( .73f * w, shoulder, depth ),
								  point( w, h, depth ),
								  point( w, 0, depth ) };
	};
	auto edge = profile( -1.5f, full ? 2.4f : 8.f );
	auto band = [&]( float pad, float depth, V3 colour, bool voussoirs = false ) {
		const auto next = profile( pad, depth );
		for ( int k = 0; k < 6; ++k ) {
			V3 tone = colour;
			if ( voussoirs && k > 0 && k < 5 ) {
				if ( brickHead && ( k == 1 || k == 4 ) )
					tone = key;
				tone *= replacement == unsigned( k ) ? 1.12f : ( .93f + .08f * float( k % 2 ) );
			}
			face( edge[k], edge[k + 1], next[k + 1], next[k], tone, Stone );
		}
		edge = next;
	};
	if ( full ) {
		band( .06f * width, 10, soot * ( .74f + .34f * wash ) );
		band( .31f * width, 15, dress * .74f );
		band( .84f * width, 15, dress, true );
		band( width, 11, dress * 1.12f );
		band( width, -.25f, ash * .72f );
	} else
		band( width, -.25f, dress * .88f, true );

	// The transom sits in front of the meeting stiles. Only the visible
	// front and two returns are needed between the occupied mortises.
	auto rail = [&]( float l, float b, float right, float t, bool post, float depth ) {
		const V3 a = point( l, b, depth ), c = point( right, t, depth );
		const V3 e = point( right, b, depth ), g = point( l, t, depth );
		face( a, e, c, g, joinery, Metal );
		if ( !full )
			return;
		const V3 off = out * ( depth - 2.1f );
		if ( post ) {
			face( a - off, a, g, g - off, iron, Metal );
			face( e, e - off, c - off, c, iron, Metal );
		} else {
			face( a, a - off, e - off, e, iron, Metal );
			face( g, c, c - off, g - off, joinery * 1.28f, Metal );
		}
	};
	constexpr float divisions[] = { .43f, .35f, .57f, .78f };
	const float transom = h * divisions[family];
	auto post = [&]( float fraction, float bottom, bool shortPost ) {
		const float x = r * fraction;
		const float top = shortPost ? transom : crown - std::abs( x ) * ( .55f / .73f );
		rail( x - 3.f, bottom, x + 3.f, top, true, 7.f );
	};
	if ( family == 0 || family == 3 ) {
		post( 0, 0, family == 3 );
		rail( -r, transom - 3.f, r, transom + 3.f, false, 9.f );
		if ( full && family == 3 )
			for ( float side : { -1.f, 1.f } )
				post( side * .46f, transom, false );
	} else {
		for ( float side : { -1.f, 1.f } )
			post( side * ( family == 1 ? 1.f / 3 : .53f ), 0, false );
		if ( full )
			rail( -r, transom - 3.f, r, transom + 3.f, false, 9.f );
	}
	if ( !full )
		return;

	// A short fork at the head catches the top light, independent of the
	// lead texture. Pitch is measured from the same spring as the glass.
	for ( float side : { -1.f, 1.f } ) {
		const V3 a = point( side * r, h, 5.f );
		const V3 b = point( 0, h + r * ( family == 2 ? .61f : .29f ), 5.f );
		const V3 delta = up * 4.f;
		if ( side < 0 )
			face( a, b, b + delta, a + delta, zinc, Metal );
		else
			face( b, a, a + delta, b + delta, zinc, Metal );
	}
	const V3 breadth = simd_abs( across ) * ( 2.f * ( r + width + 5.f ) );
	box( sill + out * 10.f - up * 5.f, breadth + simd_abs( out ) * 27.f + up * 14.f,
		 limestone * ( .79f + .16f * wash ), Stone );
	if ( brickHead ) {
		const float f = width * .68f;
		const V3 a = point( -f, crown - 3.f, 19 ), b = point( f, crown - 3.f, 19 );
		const V3 c = point( width, crown + width * 1.4f, 19 ), d = point( -width, crown + width * 1.4f, 19 );
		const V3 back = out * 19.f;
		face( a, b, c, d, limestone, Stone );
		face( a - back, b - back, b, a, ash, Stone );
		face( d, c, c - back, d - back, limestone, Stone );
		face( a, d, d - back, a - back, ash, Stone );
		face( b - back, c - back, c, b, ash, Stone );
	}
}

// Four contiguous rows share a builder's stone order and stair head.
// Work in non-negative parcel indices before taking the remainder.
static unsigned estateOrder( int x, int y ) {
	constexpr int west = StaticTile::halfWidth / City::source.data.parcelMetres;
	constexpr int south = StaticTile::halfDepth / City::source.data.parcelMetres;
	const int u = x - ( x + west ) % 4, v = y - ( y + south ) % 4;
	const auto node = environment::Address::local( { u * City::block, v * City::block, 0 }, {} );
	return 1 + Variation::at( City::source.uuid, City::source.data.seed, node.owner, node.key )
				   .part( 0x45535441u )
				   .pick( 1, 3 );
}

// The square stair head sheds inwards of the existing coping. No
// overhang, second catchment, additional lamp or street obstruction.
void stairHead( V3 base, float s, unsigned order, bool close ) {
	const V3 up{ 0, 0, 1 };
	const float shoulder = order == 1 ? .46f : order == 2 ? 1.02f : .79f;
	const float throat = order == 1 ? .51f : order == 2 ? .29f : .39f;
	const float vent = shoulder + ( order == 3 ? .46f : .26f );
	const float peak = vent + ( order == 2 ? .51f : .29f );
	const V3 patina = order == 2 ? zinc : ( zinc + iron * 2 ) / 3;
	for ( V3 out : { V3{ 1, 0, 0 }, V3{ -1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, -1, 0 } } ) {
		const V3 along = simd_cross( up, out );
		auto point = [&]( float w, float z, float sign ) {
			return base + s * ( ( out + sign * along ) * w + up * z );
		};
		auto fold = [&]( float w, float z, float r, float h, V3 tint ) {
			face( point( w, z, -1 ), point( w, z, 1 ), point( r, h, 1 ), point( r, h, -1 ), tint, Metal );
		};
		fold( 1.f, 0, throat, shoulder, patina );
		fold( throat, shoulder, throat, vent, iron * .53f );
		fold( throat, vent, throat + .06f, vent + .025f, soot );
		fold( throat + .06f, vent + .025f, 0, peak, patina * 1.26f );
		if ( close ) {
			for ( float f : { .24f, .5f, .76f } ) {
				const float z = shoulder + f * ( vent - shoulder );
				fold( throat + .028f, z, throat, z + .042f, patina * 1.35f );
			}
		} else {
			// Distant dark openings align with the detailed twin lancets.
			// Keep them opaque so they cannot enter the light registry.
			for ( float sign : { -1.f, 1.f } ) {
				const V3 foot =
					base + out * ( s + 2 ) + along * ( sign * .44f * s ) - up * ( 16.f + .25f * s / .095f );
				const V3 half = along * ( .29f * s ), rise = up * ( 1.51f * s );
				face( foot - half, foot + half, foot + half + rise, foot - half + rise, soot * .66f, District );
			}
		}
	}
}

// One continuous sill course. Two slopes shed the weather and keep a
// dark soffit below the washed face. End returns close the oriel stops.
void sillCourse( V3 centre, V3 out, float half, V3 dress, int range ) {
	const V3 up{ 0, 0, 1 }, arm = simd_cross( up, out ) * half;
	const V3 a = centre - out, b = centre + out * 24.f + up * 7.f;
	const V3 c = b + up * 13.f, d = a + up * 25.f;
	if ( range >= 2 ) {
		const V3 lip = out * 25.f;
		face( a + lip - arm, a + lip + arm, d + lip + arm, d + lip - arm, dress, Stone );
		return;
	}
	face( a - arm, a + arm, b + arm, b - arm, dress * .48f, Stone );
	if ( range == 0 ) {
		face( b - arm, b + arm, c + arm, c - arm, dress, Stone );
		face( c - arm, c + arm, d + arm, d - arm, dress * 1.15f, Stone );
		face( a - arm, b - arm, c - arm, d - arm, dress * .76f, Stone );
		face( d + arm, c + arm, b + arm, a + arm, dress * .76f, Stone );
	} else {
		face( b - arm, b + arm, d + arm, d - arm, dress, Stone );
		face( a - arm, b - arm, d - arm, a - arm, dress * .76f, Stone );
		face( d + arm, b + arm, a + arm, d + arm, dress * .76f, Stone );
	}
}

void estateFront( const HouseRoof& roof, int wing, unsigned order, int range, float orielY ) {
	const auto& [x, front, back, width, eave, ridge, wall] = roof;
	const V3 up{ 0, 0, 1 };
	const float side = float( wing - 1 ), end = x + side * width * .5f;
	const float pier = order == 1 ? 82.f : order == 2 ? 111.f : 98.f;
	const V3 stone = order == 1 ? limestone * .82f : order == 2 ? limestone : ash * 1.23f;
	const V3 jamb = order == 1 ? V3{ .22f, .085f, .047f } : order == 2 ? stone * .83f : wall * .58f;
	// Piers stay within the original 6 by 27 cm plinth projection.
	// Wrap each exposed corner and recess the two returns.
	if ( side )
		for ( float sign : { -1.f, 1.f } ) {
			const V3 start{ end, sign < 0 ? front : back, 116 };
			auto p = [&]( float u, float v ) { return start + V3{ u * side, v * sign, 0 }; };
			const V3 a = p( -pier, -1 ), b = p( -pier, 21 ), c = p( 5, 21 );
			const V3 d = p( 5, -pier ), f = p( -1, -pier ), rise = up * ( eave - 135 );
			auto panel = [&]( V3 l, V3 r, V3 tint ) {
				if ( sign == side )
					std::swap( l, r );
				face( l, r, r + rise, l + rise, tint, Stone );
			};
			panel( b, c, jamb );
			panel( c, d, jamb );
			if ( range < 2 ) {
				panel( a, b, jamb * .55f );
				panel( d, f, jamb * .55f );
			}
		}
	// Clear the arch crown at 418.8 and the first sill at 448 cm.
	// The second course sits below the highest occupied storey.
	auto run = [&]( float z ) {
		for ( float sign : { -1.f, 1.f } )
			sillCourse( { x, sign < 0 ? front : back, z }, { 0, sign, 0 }, width * .5f - 2, stone, range );
		if ( !side )
			return;
		auto flank = [&]( float a, float b ) {
			sillCourse( { end, ( a + b ) * .5f, z }, { side, 0, 0 }, ( b - a ) * .5f, stone, range );
		};
		if ( orielY && z < 460 ) {
			flank( front, orielY - 115 );
			flank( orielY + 115, back );
		} else
			flank( front, back );
	};
	run( 421 );
	if ( range < 2 && eave >= 144 + 4 * 327 )
		run( eave - 377 );
}
