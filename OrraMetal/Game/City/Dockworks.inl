// The machinery house shares its brick foundation with the warehouse.
// A chimney sits against the octagonal cylinder casing. Keep both forms
// in the skyline so that a traveller can identify a powered quay at range.
float pumpBay( uint32_t seed ) const {
	const uint32_t district = uint32_t( origin.x / span );
	if ( district % 5 != 2 || origin.y != 0 )
		return 0;
	return ( seed & 1 ) ? 1540.f : 3430.f;
}
void pumpHouse( uint32_t seed, float roof, int lod, float bay ) {
	if ( !bay )
		return;
	const V3 foot{ bay, 3970, roof };
	const V3 up{ 0, 0, 1 }, shaft = foot + V3{ 0, 288, 0 };
	const float height = 1040.f + float( ( seed >> 7 ) % 7 ) * 78;
	const V3 red{ .174f, .066f, .045f };
	spindle( foot, 274, 263, height, red, Brick );
	spindle( foot + up * height, 292, 295, 38, ash, Stone );
	spindle( foot + up * ( height + 38 ), 266, 14, 153, slate, Slate );
	spindle( foot + up * ( height + 191 ), 16, 2, 89, zinc, Metal );
	spindle( shaft, 100, 77, height + 620, red, Brick );
	const V3 collar = shaft + up * ( height + 582 );
	constexpr float rise = 42;
	spindle( collar, 99, 104, rise, ash, Stone );
	if ( lod > 1 )
		return;
	outlet( collar + up * rise, 65, City::Source::Boiler );
	for ( float z : { height - 509.f, height - 476.f, height - 66.f } )
		spindle( foot + up * z, 278, 278, 15, limestone, Stone );
	for ( int i = 0; i < 8; ++i ) {
		const float a = ( 2 * i + 1 ) * pi / 8;
		V3 n{ cosf( a ), sinf( a ), 0 }, t{ -n.y, n.x, 0 };
		V3 sill = foot + n * 249.f + up * ( height - 423 );
		cuboid( sill + up * 140, t * 51.f, -n * 8.f, up * 140, soot, Stone );
		cuboid( sill + n * 9.f + up * 144, t * 40.f, -n * 2.f, up * 125, gold, Glass, i % 3 ? .07f : .72f );
		if ( lod )
			continue;
		for ( float side : { -1.f, 1.f } ) {
			V3 base = sill + t * ( side * 53 ) + n * 9;
			beam( base, base + up * 291, 11, ash, Stone );
			beam( base + up * 291, sill + n * 9 + up * 363, 13, limestone, Stone );
		}
		beam( sill + n * 13, sill + n * 13 + up * 276, 6, iron );
		beam( sill + n * 11 + up * 169 - t * 45, sill + n * 11 + up * 169 + t * 45, 6, iron );
		beam( sill - t * 83, sill + t * 83, 32, limestone, Stone );
	}
}

#include "Game/City/Lighter.inl"

// A slotted skid and its sling are a pair. The boards are trim over one
// closed rain receiver. No extra contact boxes or simulated moving load.
void slungCase( V3 c, bool close ) {
	const auto lot = placement( City::source.uuid, c ).part( 0x43415345u );
	const auto wear = environment::Upkeep::existing( lot );
	const V3 pine{ .375f, .219f, .105f }, tar{ .034f, .026f, .02f };
	const V3 stock = oak * ( 1.12f + .68f * lot.unit( 1 ) );
	const V3 sling = V3{ .315f, .216f, .115f } * ( 1.f - .28f * wear.deposit );
	const V3 rail = lot.pick( 2, 3 ) ? pine * .81f : V3{ .195f, .071f, .033f };
	const float spacing = 54.f + 3.f * float( lot.pick( 3, 3 ) );
	const unsigned seal = lot.pick( 4, 3 );
	const unsigned splice = lot.pick( 5, 12 );
	if ( detail >= 2 ) {
		// With the shoes omitted, seat the falls directly on the lid.
		box( c, { 168, 170, 137 }, stock, Wood );
		box( c + V3{ 0, 0, 122.5f }, { 23, 15, 10 }, iron, Metal );
		for ( float s : { -1.f, 1.f } )
			for ( float t : { -1.f, 1.f } )
				beam( c + V3{ 7 * t, 3 * s, 123 }, c + V3{ 82 * t, spacing * s, 68 }, 5, sling, District );
		return;
	}
	rainPanel( c, { 168, 170, 137 }, close ? stock * .47f : stock, Wood );
	// The moving block's existing cross pin is at z 253. Keep a socket
	// beneath it at both distances, including when the pin is simplified.
	box( c + V3{ 0, 0, 122.5f }, { 23, 15, 10 }, iron, Metal );
	for ( float s : { -1.f, 1.f } ) {
		const float seat = spacing * s;
		// Each fall turns over two edge guards and closes under the skid.
		beam( c + V3{ -92, seat, -73.25f }, c + V3{ 92, seat, -73.25f }, 5, sling, District );
		for ( float t : { -1.f, 1.f } ) {
			const V3 crown = c + V3{ 92 * t, seat, 72 };
			beam( c + V3{ 7 * t, 3 * s, 123 }, crown, 5, sling, District );
			beam( c + V3{ 92 * t, seat, -76 }, crown, 5, sling, District );
			if ( close ) {
				for ( float end : { -1.f, 1.f } )
					box( c + V3{ 86 * t, seat, 65 * end }, { 9, 18, 13 }, zinc, Metal );
				// Rubbed shoulders where the sling bends on the shoes.
				const V3 q = c + V3{ t * 94.75f, seat, 0 };
				const V3 u{ 0, t * 2, 0 }, h{ 0, 0, 1 };
				serviceFace( q - u + h * 55, q + u + h * 63, q + u + h * 71, q - u + h * 71, pine * 1.27f,
							 District, .47f );
			}
		}
		// Deep runners stand proud of the slotted centre. A metal hoop
		// over each one binds the lid and both long sides.
		box( c + V3{ s * 54, 0, 0 }, { 9, 176, 142 }, iron, Metal );
		if ( close ) {
			box( c + V3{ s * 54, 0, -74 }, { 16, 2 * spacing - 9, 10 }, pine * .62f, Wood );
			for ( float t : { -1.f, 1.f } )
				box( c + V3{ s * 54, t * ( 47 + .5f * spacing ), -74 }, { 16, 85 - spacing, 10 }, rail, Wood );
		}
		// Work in the local end plane. Increasing u crossed with up is
		// outward on both sides. The shipper's broken stencil reads from
		// either bank and never floats above a projecting diagonal.
		auto p = [&]( float u, float h, float depth ) { return c + V3{ s * depth, s * u, h }; };
		for ( float edge : { -1.f, 1.f } )
			box( p( 0, edge * 61, 85 ), { close ? 7.f : 10.f, 177, 14.5f }, rail, Wood );
		// The coat lives on the seven plank faces. The slits, clips and
		// replacement timber do not inherit a magically continuous stencil.
		for ( unsigned i = 0; i < 7; ++i ) {
			const float u = 22.f * ( float( i ) - 3.f );
			const V3 plank = splice == i ? pine : stock * ( .74f + .49f * lot.unit( 6, i ) );
			const V3 a = p( u - 10, -55, 86.5f ), b = p( u + 10, -55, 86.5f ), h{ 0, 0, 110 };
			const size_t first = mesh.vertices.size();
			face( a, b, b + h, a + h, plank, Wood );
			for ( unsigned j = 0; j < 4; ++j )
				mesh.vertices[first + j].uv.z =
					joiner::caseEnd( j, i, seal, splice == i, wear.deposit, spacing, wear.waterline );
			if ( !close )
				continue;
			const V3 bevel{ -2.5f * s, .88f * s, 0 };
			face( b, b + bevel, b + bevel + h, b + h, splice == i ? pine * 1.36f : plank * .62f, Wood );
			const V3 e = c + V3{ -s * ( u - 10.5f ), s * 86.5f, -67 }, w{ -s * 21, 0, 0 };
			face( e, e + w, e + w + V3{ 0, 0, 134 }, e + V3{ 0, 0, 134 }, plank * .81f, Wood );
		}
		if ( !close )
			continue;
		const float hand = lot.pick( 7, 2 ) ? 1.f : -1.f;
		beam( c + V3{ -42 * hand, s * 89, -58 }, c + V3{ 42 * hand, s * 89, 58 }, 9, rail, Wood );
		for ( float edge : { -1.f, 1.f } ) {
			box( p( edge * 79, 0, 85 ), { 9, 13, 136 }, zinc, Metal );
			// The timber chart now carries run-off below both exposed shoes.
			for ( float h : { -61.f, 61.f } ) {
				const unsigned key = 1u + 4u * ( s > 0 ) + 2u * ( edge > 0 ) + unsigned( h > 0 );
				const bool missing = wear.lost == key;
				const V3 a = p( edge * 79, h, 89.875f );
				const V3 v{ 0, s * 3.7f, 0 }, z{ 0, 0, 4 }, tip{ s * ( missing ? 0.f : 2.5f ), 0, 0 };
				const V3 finish = missing ? tar : V3{ .41f, .257f, .13f };
				for ( float t : { -1.f, 1.f } ) {
					const V3 q = a + v * t;
					face( a - z * t, q, a + tip, a + tip, finish, missing ? District : Metal );
					face( q, a + z * t, a + tip, a + tip, finish, missing ? District : Metal );
				}
			}
		}
	}
}

// One working side to the windlass. The return runs clear of the post,
// turns at its cap and disappears into the closed head of the jib. The
// existing purchase owns the sheaves below that head and the second fall.
void quayDerrick( bool close ) {
	const V3 mast{ 1210, 1600, 360 }, drum{ 1210, 1502, 312 }, guide{ 1210, 1573, 769 };
	const auto stock = placement( City::source.uuid, mast ).part( 0x57494e44u );
	const auto age = environment::Upkeep::existing( stock );
	const float hand = stock.pick( 1, 2 ) ? -1.f : 1.f;
	const V3 oxide{ .192f, .064f, .023f }, polish{ .315f, .225f, .129f }, grease{ .017f, .022f, .019f };
	const V3 paint = stock.pick( 2, 2 ) ? V3{ .081f, .136f, .132f } : V3{ .151f, .076f, .038f };
	box( mast, { 64, 64, 720 }, oak, Wood, detail < 2 );
	beam( { 1210, 1600, 554 }, { 1210, 2670, 754 }, 47, oak, Wood );
	beam( { 1210, 1600, 337 }, { 1210, 2240, 667 }, 37, iron );
	beam( { 1210, 1600, 720 }, { 1210, 2670, 754 }, 9, zinc );
	beam( { 1210, 2650, 731 }, { 1210, 2650, 253 }, 5, iron );
	// Clevis and cap stay above the public path. There is still just
	// one walk-blocking post. No duplicate volume around an open gear.
	if ( detail < 2 )
		box( { 1210, 1550, 309 }, { 55, 93, 25 }, iron, Metal );
	box( { 1210, 1590, 722 }, { 70, 86, 42 }, paint, Metal );
	if ( detail < 2 ) {
		beam( { 1210, 1485.5f, 312 }, { 1210, 1529, 769 }, 4, iron );
		beam( { 1210, 1573, 813 }, { 1210, 2604, 753 }, 4, iron );
	}
	auto roller = [&]( V3 center, float width, float radius, V3 rim, int count ) {
		auto point = [&]( int i, float s ) {
			const float a = 2 * pi * ( i % count ) / count;
			return center + V3{ s * width * .5f, radius * cosf( a ), radius * sinf( a ) };
		};
		for ( int i = 0; i < count; ++i ) {
			face( point( i, -1 ), point( i + 1, -1 ), point( i + 1, 1 ), point( i, 1 ), rim, Metal );
			for ( float s : { -1.f, 1.f } ) {
				const V3 a = point( i + ( s < 0 ), s ), b = point( i + ( s > 0 ), s );
				const V3 h = center + V3{ s * ( width * .5f + 3 ), 0, 0 };
				serviceFace( a, b, h, h, paint, Metal, .468f );
			}
		}
	};
	if ( detail >= 2 ) {
		// The sheave still touches the shoe. Drop the winding drum and
		// return wires at the same distance as the lower transmission.
		roller( guide, 38, 44, iron, 4 );
		slungCase( { 1210, 2650, 127 }, false );
		return;
	}
	roller( guide, 38, 44, iron, close ? 12 : 8 );
	roller( drum, 81, 16.5f, grease, close ? 8 : 4 );
	box( drum, { 109, 15, 15 }, polish, Metal );
	if ( close ) {
		box( guide, { 62, 17, 17 }, polish, Metal );
		const V3 start{ 1210, 2420, 707.3f }, stop{ 1210, 2490, 720.4f };
		beam( start, stop, 57, paint );
		for ( float s : { -1.f, 1.f } ) {
			auto cheek = [&]( float y, float z, float x = 29.5f ) {
				return V3{ 1210 + s * x, 1502 + s * y, 312 + z };
			};
			const V3 a = cheek( -12 * s, -10 ), b = cheek( 77 * s, -63 );
			const V3 d = cheek( -12 * s, 10 ), e = cheek( 77 * s, 34 );
			if ( s > 0 )
				face( a, b, e, d, paint, Metal );
			else
				face( d, e, b, a, paint, Metal );
			beam( a, b, 6, paint );
			beam( d, e, 6, paint );
			const float dy = 24 * s, wet = 18.f + age.deposit * 8.f;
			serviceFace( cheek( dy - 2, -wet, 30 ), cheek( dy + 2, -wet + 6, 30 ), cheek( dy + 8, 12, 30 ),
						 cheek( dy - 6, 16, 30 ), grease, District, .24f );
		}
	}
	const V3 hub = drum + V3{ hand * 46, 0, 0 };
	const int count = close ? 12 : 8;
	auto at = [&]( int i, float r, float x ) {
		const float a = 2 * pi * ( i % count ) / count;
		return hub + V3{ x, r * cosf( a ), r * sinf( a ) };
	};
	for ( int i = 0; i < count; ++i ) {
		const bool weathered = i >= count / 2 && age.deposit * count > i - count / 2;
		face( at( i, 61, -5 ), at( i + 1, 61, -5 ), at( i + 1, 61, 5 ), at( i, 61, 5 ), polish, Metal );
		if ( close )
			face( at( i, 49, 5 ), at( i + 1, 49, 5 ), at( i + 1, 49, -5 ), at( i, 49, -5 ), iron, Metal );
		for ( float s : { -1.f, 1.f } ) {
			const int a = i + ( s < 0 ), b = i + ( s > 0 );
			serviceFace( at( a, 61, 5 * s ), at( b, 61, 5 * s ), at( b, 49, 6 * s ), at( a, 49, 6 * s ),
						 weathered ? oxide : paint, weathered ? District : Metal, weathered ? .794f : .362f );
		}
	}
	// Six swept webs, deep at the root. Front and back stay separated
	// even at street distance. Never fill the openings with a dark disk.
	const float clocking = stock.unit( 3 ) * pi / 3;
	for ( int i = 0; i < 6; ++i ) {
		const float a = i * pi / 3 + clocking;
		const V3 ray{ 0, cosf( a ), sinf( a ) }, tangent{ 0, -sinf( a ), cosf( a ) };
		const V3 l = hub + 4 * ray - 4.f * tangent, r = l + 8.f * tangent;
		const V3 tip = hub + 52.f * ray + hand * 4.f * tangent, x{ 3, 0, 0 };
		const V3 t = tip - 2.5f * tangent, u = tip + 2.5f * tangent;
		face( l + x, t + x, u + x, r + x, paint, Metal );
		face( r - x, u - x, t - x, l - x, paint, Metal );
		if ( close ) {
			face( l - x, t - x, t + x, l + x, iron, Metal );
			face( r + x, u + x, u - x, r - x, iron, Metal );
		}
	}
	slungCase( { 1210, 2650, 127 }, close );
}

#include "Game/Characters/Nell/TakingIn.inl"

void loadingBay( float x, int range, unsigned address ) {
	const V3 foot{ x, 3536, 0 };
	const auto make = placement( City::source.uuid, foot ).part( 0x424159 );
	const V3 paint[] = { { .062f, .094f, .103f }, { .137f, .041f, .029f }, oak, { .039f, .070f, .061f } };
	const V3 coat = paint[make.pick( 131, 4 )] * ( .78f + .38f * make.unit( 134 ) );
	const float seat = 23.f + 2.f * make.pick( 300, 3 );
	const TakingIn bay{ *this, foot, V3{ 0, 1, 0 }, make, range, seat, coat };
	bay.frame();
	for ( unsigned slot : { 0u, 1u } ) {
		const auto leaf = bay.hanging( slot );
		const size_t first = mesh.indices.size();
		bay.leaf( leaf );
		if ( range < 2 ) {
			bay.reverse( leaf );
			const V3 centre = bay.at( leaf.hand * 45.0625f, seat + 1.f, 161.5f );
			constexpr V3 size{ 88.875f, 5, 311 };
			const auto wall = uint32_t( record.walls.size() ), boundary = uint32_t( record.bounds.size() );
			meshSolid( first, centre,
					   simd_abs( bay.across() ) * size.x + simd_abs( bay.into ) * size.y + V3{ 0, 0, size.z },
					   0, Wood );
			const auto& piece = record.bounds[boundary];
			constexpr auto hx = StaticTile::halfWidth / City::source.data.parcelMetres;
			constexpr auto hy = StaticTile::halfDepth / City::source.data.parcelMetres;
			// The high word identifies the signed lot. Family and address
			// within the building occupy the low word. Adding another window
			// or reordering generated leaves cannot renumber this pair.
			const auto lot = uint32_t( ( int( origin.y / span ) + hy ) * 2 * hx + int( origin.x / span ) + hx );
			const uint64_t id = ( uint64_t( lot ) << 32 ) | ( 1u << 16 ) | ( address << 4 ) | ( slot + 1 );
			const auto swing = -leaf.hand * pi * .5f;
			const bool pull = slot == bay.stock.pick( 421, 2 );
			const V3 grip = pull ? bay.at( leaf.hand * 8.25f, seat - 9.f, 125.5f )
								 : bay.at( leaf.hand * 8.25f, seat - 1.5f, 125.5f );
			record.hinges.push_back( { id,
									   centre + origin,
									   size * .5f,
									   bay.across(),
									   bay.into,
									   leaf.axis + origin,
									   { 0, 0, 1 },
									   std::min( 0.f, swing ),
									   std::max( 0.f, swing ),
									   piece.matter,
									   piece.opticalFirst,
									   piece.opticalCount,
									   boundary,
									   1,
									   wall,
									   1,
									   grip + origin,
									   pull } );
		}
	}
}

// A boarded taking-in hatch and a stationary sheave. The beam projects
// beyond the bay, clear of the timber shutters and their hinge irons.
void lucamFront( V3 foot, float width, float rise, float pitch, V3 boards, int range ) {
	auto pt = [&]( float x, float h, float projection ) { return foot + V3{ x, -projection, h }; };
	auto board = [&]( float x, float z, float w, float h, float projection, V3 tint, int mat ) {
		const V3 a = pt( x, z, projection ), u{ w, 0, 0 }, v{ 0, 0, h };
		face( a, a + u, a + u + v, a + v, tint, mat );
	};
	const float lintel = .83f * rise;
	board( -100, 4, 200, lintel, 1, soot * .36f, Wood );
	for ( float hand : { -1.f, 1.f } ) {
		const float pier = width - 10;
		board( hand * pier - 9, 2, 18, rise - 4, 4, oak, Wood );
		board( hand * 101 - 7, 2, 14, lintel, 7, oak * .75f, Wood );
		board( hand * 48 - 45, 8, 90, lintel - 12, 2, boards * .5f, Wood );
		const V3 a = pt( hand * width, rise, 6 ), b = pt( 0, rise + pitch, 6 );
		const V3 down{ 0, 0, -14 };
		if ( hand < 0 )
			face( a + down, b + down, b, a, zinc, Metal );
		else
			face( b + down, a + down, a, b, zinc, Metal );
		if ( range )
			continue;
		for ( int j = 0; j < 5; ++j )
			board( hand * ( 12 + j * 18 ) - 8.4f, 9, 16.8f, lintel - 14, 3,
				   boards * ( .59f + .041f * ( ( j + 1 ) % 3 ) ), Wood );
		for ( float h : { 38.f, lintel - 39.f } )
			board( hand * 64 - 32, h, 64, 7, 8, iron, Metal );
		// A raking brace fits the exposed cheek above the valley.
		const V3 brace = pt( hand * ( width + 2 ), 18, -14 );
		const V3 run{ 0, 326, rise - 47 }, section{ 0, -12, 14 };
		if ( hand > 0 )
			face( brace, brace + run, brace + run + section, brace + section, oak, Wood );
		else
			face( brace, brace + section, brace + run + section, brace + run, oak, Wood );
	}
	board( -117, lintel, 234, 19, 9, oak * .8f, Wood );
	const float bearing = rise + pitch * .55f;
	cladding( pt( 0, bearing, 49 ), { 22, 118, 20 }, oak, Wood );
	if ( range )
		return;
	const V3 hub = pt( 0, bearing - 38, 82 );
	const V3 axis{ 6, 0, 0 };
	for ( float hand : { -1.f, 1.f } )
		box( hub + V3{ hand * 9, 0, 17 }, { 4, 14, 44 }, iron, Metal );
	auto rim = [&]( int j ) {
		const float t = ( j % 10 ) * pi * .2f;
		return hub + V3{ 0, cosf( t ) * 20, sinf( t ) * 20 };
	};
	for ( int j = 0; j < 10; ++j ) {
		const V3 a = rim( j ), b = rim( j + 1 );
		face( hub + axis, a + axis, b + axis, hub + axis, zinc, Metal );
		face( hub - axis, b - axis, a - axis, hub - axis, zinc, Metal );
		face( a - axis, b - axis, b + axis, a + axis, soot, Metal );
	}
	box( hub, { 28, 8, 8 }, copper * .72f, Metal );
}

// A loft rests on the existing quay deck. Stop the gable at the fire
// division before an engine well. Slates, end walls and housing share the
// same section at all distances. Dimensions in centimetres.
#include "Game/City/Factors.inl"
void warehouseLoft( V3 deck, float pump, int range, const StorePlan& plan ) {
	const bool near = range < 2;
	const auto& design = plan.loft;
	const auto upkeep = environment::Upkeep::existing( design );
	const unsigned type = design.pick( 1, 6 );
	const bool lucam = type < 3, lantern = type == 3 || type == 4;
	const bool westEngine = pump > 0 && pump<deck.x, eastEngine = pump> deck.x;
	const float west = westEngine ? 1952.5f : 825.f, east = eastEngine ? 3047.5f : 4175.f;
	const float centre = deck.x + resources::Factors::Canal.data.yard * plan.principal;
	const float width = lucam ? 142.f + 8 * design.pick( 3, 5 ) : 196.f + 24 * design.pick( 3, 4 );
	const float left = centre - width, right = centre + width;
	const float rise = 246.f + 18 * design.pick( 4, 6 );
	constexpr float run = 470, coping = 32, throat = 78, outstand = 140;
	const float crest = deck.z + rise;
	const V3 up{ 0, 0, 1 };
	const V3 tiles = slate * ( .78f + .38f * design.unit( 5 ) );
	const V3 brick = V3{ .135f, .062f, .038f } * ( 1.1f - .29f * upkeep.deposit );
	const V3 boards =
		( design.pick( 6, 2 ) ? V3{ .258f, .226f, .175f } : oak ) * ( .97f - .24f * upkeep.deposit );
	// The span goes to the right when facing uphill. Only exposed plan
	// areas drain. Each cap stone sheds locally and has no second emitter.
	auto sheet = [&]( V3 a, V3 b, V3 uphill, V3 tint, int mat ) {
		if ( mat == Slate )
			slateFace( a, b, b + uphill, a + uphill, tint );
		else
			face( a, b, b + uphill, a + uphill, tint, mat );
		if ( near )
			canopy( a, b - a, uphill );
	};
	auto trim = [&]( V3 a, V3 b, V3 axis, float half, V3 colour, int mat ) {
		face( a - half * axis, b - half * axis, b + half * axis, a + half * axis, colour, mat );
	};
	// A coped masonry gable carries the purlin ends at each division.
	for ( float hand : { -1.f, 1.f } ) {
		const V3 foot{ hand < 0 ? west : east, deck.y, deck.z };
		const V3 n{ hand, 0, 0 }, across{ 0, hand, 0 };
		const V3 knee = foot + up * coping, peak = knee + up * rise;
		face( foot - run * across, foot + run * across, knee + run * across, knee - run * across, brick,
			  Brick );
		face( knee - run * across, knee + run * across, peak, knee - run * across, brick, Brick );
		for ( float side : { -1.f, 1.f } ) {
			const V3 a = foot + across * ( side * run ), b = a - n * coping;
			const V3 u = peak - a - up * coping, cap = up * coping;
			const V3 p = side > 0 ? a : b, q = side > 0 ? b : a;
			face( p, q, q + cap, p + cap, brick, Brick );
			sheet( p + cap, q + cap, u, ash, Stone );
			if ( side > 0 )
				face( b, b + u, b + u + cap, b + cap, brick * .72f, Brick );
			else
				face( b, b + cap, b + cap + u, b + u, brick * .72f, Brick );
			if ( !near )
				continue;
			const V3 e = a + n * 2 + up * ( coping - 7 );
			const V3 r = e + u;
			trim( side < 0 ? e : r, side < 0 ? r : e, up, 7, limestone * .86f, Stone );
			// Cast pattress plates at the two intermediate timber bearings.
			const V3 bearing = foot + across * ( side * 195 ) + up * ( .40f * rise ) + n * 4;
			if ( range == 0 ) {
				auto edge = [&]( int j ) {
					const float t = float( j % 8 ) * pi * .25f;
					return bearing + ( across * cosf( t ) + up * sinf( t ) ) * 23;
				};
				for ( int j = 0; j < 8; ++j ) {
					V3 f = edge( j ), g = edge( j + 1 );
					face( bearing, f, g, bearing, iron, Metal );
					face( f, f - n * 4, g - n * 4, g, soot, Metal );
				}
				box( bearing + n * 2, { 7, 10, 10 }, zinc, Metal );
			} else
				trim( bearing - 18 * across, bearing + 18 * across, up, 18, iron, Metal );
		}
		if ( near ) {
			const V3 m = foot + up * 130 + n * 1.5f;
			trim( m - 64 * across, m + 64 * across, up, 55, soot * .4f, Wood );
			trim( m - 73 * across + n * 3 - up * 58, m + 73 * across + n * 3 - up * 58, up, 6, ash, Stone );
			for ( int j = -2; j <= 2; ++j ) {
				const V3 slat = m + up * ( 20.f * j ) + n * 6;
				trim( slat - 62 * across, slat + 62 * across, up - .5f * n, 6, boards * .56f, Wood );
			}
		}
	}

	for ( float side : { -1.f, 1.f } ) {
		const V3 u{ 0, -side * run, rise };
		const float y = deck.y + side * run;
		auto end = [&]( float x ) { return V3{ x, y, deck.z }; };
		auto drain = [&]( float lo, float hi, float length, unsigned key ) {
			const V3 a = end( side < 0 ? lo : hi ), b = end( side < 0 ? hi : lo );
			if ( near )
				catchment( a, b, u * ( length / run ), key );
		};
		auto wing = [&]( float lo, float hi ) {
			const V3 a = end( side < 0 ? lo : hi ), b = end( side < 0 ? hi : lo );
			sheet( a, b, u, tiles, Slate );
		};
		auto soffit = [&]( float lo, float hi ) {
			const V3 a = end( side < 0 ? lo : hi ), b = end( side < 0 ? hi : lo );
			const V3 lip{ 0, -side * 38.5f, 0 };
			face( a, a + lip, b + lip, b, soot, Wood );
			if ( near ) {
				const V3 hem = up * 9;
				face( a - hem, b - hem, b, a, zinc, Metal );
				face( a - hem, a - hem + .27f * lip, b - hem + .27f * lip, b - hem, iron, Metal );
			}
		};
		const unsigned key = side < 0 ? 128 : 131;
		const float lo = west + coping, hi = east - coping;
		if ( lucam && side < 0 ) {
			wing( lo, left );
			wing( right, hi );
			soffit( west, left );
			soffit( right, east );
			drain( lo, left, run, key );
			drain( right, hi, run, key + 2 );
		} else {
			wing( lo, hi );
			soffit( west, east );
			if ( lantern ) {
				drain( lo, left, run, key );
				drain( left, right, run - throat, key + 1 );
				drain( right, hi, run, key + 2 );
			} else
				drain( lo, hi, run, key );
		}
	}
	if ( lucam ) {
		// The timber hoist projects over one loading opening. Each cheek
		// follows the intersection with the slate. No doubled pitch below.
		const float y = deck.y - run - outstand, high = 119.f + 13 * design.pick( 7, 5 );
		const V3 front{ centre, y, deck.z }, l = front - V3{ width, 0, 0 }, r = front + V3{ width, 0, 0 };
		const V3 tall = up * rise, reach{ 0, run + outstand, 0 }, sill{ 0, outstand, 0 };
		const V3 floor{ 0, outstand + 38.5f, 0 }, ridge = front + up * ( rise + high );
		face( l, l + floor, r + floor, r, soot, Wood );
		face( l, r, r + tall, l + tall, boards, Wood );
		face( l + tall, r + tall, ridge, l + tall, boards, Wood );
		face( r + tall + reach, l + tall + reach, ridge + reach, r + tall + reach, boards, Wood );
		face( l, l + tall, l + tall + reach, l + sill, boards * .72f, Wood );
		face( r, r + sill, r + tall + reach, r + tall, boards * .72f, Wood );
		sheet( l + tall + reach, l + tall, ridge - l - tall, tiles, Slate );
		sheet( r + tall, r + tall + reach, ridge - r - tall, tiles, Slate );
		if ( near ) {
			catchment( l + tall + reach, l + tall, ridge - l - tall, 134 );
			catchment( r + tall, r + tall + reach, ridge - r - tall, 135 );
			lucamFront( front, width, rise, high, boards, range );
		}
	} else if ( lantern ) {
		const float height = 72.f + 16 * design.pick( 7, 4 );
		const float base = crest - rise * throat / run;
		const V3 cap = up * ( crest + height - base );
		for ( float side : { -1.f, 1.f } ) {
			const float y = deck.y + side * throat;
			const V3 a{ side < 0 ? left : right, y, base }, b{ side < 0 ? right : left, y, base };
			const V3 u{ 0, -side * throat, 57 }, cross{ 0, -side * 2 * throat, 0 };
			face( a, b, b + cap, a + cap, soot, Wood );
			face( b, b + cross, b + cross + cap, b + cap, boards, Wood );
			face( b + cap, b + cross + cap, b + cap + u, b + cap, boards, Wood );
			sheet( a + cap, b + cap, u, zinc, Metal );
			if ( near ) {
				catchment( a + cap, b + cap, u, side < 0 ? 134 : 135 );
				for ( int j = 1; j <= 4; ++j ) {
					const V3 offset{ 0, 5 * side, cap.z * ( .2f * j ) };
					trim( a + offset, b + offset, V3{ 0, -.4f * side, 1 }, cap.z * .064f, boards, Wood );
				}
				if ( range == 0 )
					for ( int j = 0; j <= 4; ++j )
						box( a + ( b - a ) * ( .25f * j ) + cap * .5f, { 12, 22, cap.z }, oak, Wood );
			}
		}
	}
}

// Closed storage behind a blind ventilation wall. Cut the recesses from
// the outside in so that the stone feet and corners retain the original
// contact plane. Every leaf has a back, even in the distant shell.
void warehouseReturn( V3 foot, V3 out, float half, float height, float pump, bool orielSide, V3 wall,
					  int range ) {
	const V3 up{ 0, 0, 1 }, along = simd_cross( up, out );
	const bool rear = out.y > 0, close = range == 0, active = range < 2;
	const auto stock = placement( City::source.uuid, foot ).part( 0x51554159u );
	const auto age = environment::Upkeep::existing( stock );
	const V3 stone = ash * ( .89f - .26f * age.deposit );
	const V3 jamb = ( stock.pick( 1, 3 ) ? limestone : ash ) * .68f;
	const V3 hard = V3{ .044f, .052f, .066f } * ( .83f + .38f * stock.unit( 2 ) );
	auto p = [&]( float x, float z, float recess = 0 ) { return foot + along * x + up * z - out * recess; };
	auto panel = [&]( float l, float r, float low, float high, V3 colour, int mat, float depth = 0 ) {
		face( p( l, low, depth ), p( r, low, depth ), p( r, high, depth ), p( l, high, depth ), colour, mat );
	};
	// Water retained in the bottom fold strips the paint. Keep the
	// metallic roughness and age independent of the adjacent stone.
	auto strap = [&]( V3 a, V3 b, V3 c, V3 d, V3 colour, float oxide ) {
		const size_t start = mesh.vertices.size();
		serviceFace( a, b, c, d, colour, Metal, .29f + .43f * oxide );
		for ( size_t i = start; i < mesh.vertices.size(); ++i )
			mesh.vertices[i].uv.w = -4.f - oxide;
	};
	// A dark wet foot and a higher line of splash vary by stone. Carry
	// the end of each cut forward to avoid cracks between neighbours.
	constexpr float base = 62, belt = 339, storey = 364;
	const int stones = close ? ( rear ? 19 : 6 ) : 1;
	float tide = 11 + 23 * age.waterline;
	for ( int i = 0; i < stones; ++i ) {
		const float l = -half + 2 * half * i / stones, r = -half + 2 * half * ( i + 1 ) / stones;
		const V3 piece = stone * ( .76f + .38f * stock.unit( 3, i ) );
		if ( !active ) {
			panel( l, r, 0, base, stone * .72f, Stone );
			continue;
		}
		const float end = 8 + 21 * age.waterline + 14 * stock.unit( 4, i );
		face( p( l, 0 ), p( r, 0 ), p( r, end ), p( l, tide ), piece * .47f, Stone );
		const float edge = close ? 53.f : base;
		face( p( l, tide ), p( r, end ), p( r, edge ), p( l, edge ), piece, Stone );
		tide = end;
	}
	if ( close ) {
		// A recessed bed between the protecting stones and the sill.
		// Close the chisel cuts at both corners in the wall plane.
		const V3 a = p( -half + 7, 59, 4 ), b = p( half - 7, 59, 4 );
		face( p( -half, 53 ), p( half, 53 ), b, a, jamb, Stone );
		face( a, b, p( half, base ), p( -half, base ), hard, Stone );
		face( p( -half, 53 ), a, p( -half, base ), p( -half, 53 ), stone, Stone );
		face( p( half, 53 ), p( half, base ), b, p( half, 53 ), stone, Stone );
	}
	if ( range < 3 )
		panel( -half, half, belt, storey, stone * 1.28f, Stone );
	else
		panel( -half, half, belt, height, wall, Brick );

	// The rear has three fire divisions on the 365 cm loading grid.
	// A pump takes air through its own bay. Elsewhere a former hatch
	// can have a brick infill or a closed iron shutter behind a grille.
	const float pitch = 3.f * resources::Factors::Canal.data.yard;
	const int end = rear ? 1 : 0;
	for ( int i = -end; i <= end; ++i ) {
		const float axis = i * pitch;
		const float left = i == -end ? -half : axis - .5f * pitch;
		const float right = i == end ? half : axis + .5f * pitch;
		const auto lot = stock.part( 0x100u + unsigned( i + 1 ) );
		const bool engine = pump && ( rear ? std::abs( p( axis, 0 ).x - pump ) < .5f * pitch
										   : std::abs( foot.x - pump ) < 970 );
		const bool closed = !engine && ( rear ? i == 0 : lot.pick( 1, 3 ) == 0 );
		const float middle = rear ? axis : -out.x * ( 52.f + 32 * lot.pick( 2, 3 ) );
		const float radius = engine ? 192.f : 128.f + 13 * lot.pick( 3, 4 );
		const float spring = engine ? 243.f : 201.f + 13 * lot.pick( 4, 4 );
		const float rise = 55.f + 6 * lot.pick( 5, 3 );
		const float depth = engine ? 30.f : closed ? 16.f : 24.f;
		const V3 fill = closed ? wall * .64f : hard * ( engine ? .31f : .6f );
		const int backing = closed ? Brick : Metal;
		const float lo = middle - radius, hi = middle + radius;
		const float lip = active ? 22.f : 0.f, setback = range == 3 ? 0.f : depth;
		const V3 flank = wall * ( .91f + .16f * lot.unit( 6 ) );
		panel( left, lo - lip, base, belt, flank, Brick );
		panel( hi + lip, right, base, belt, flank, Brick );
		if ( active ) {
			panel( lo - lip, lo, base, spring, stone, Stone );
			panel( hi, hi + lip, base, spring, stone, Stone );
		}
		const V3 a = p( lo, base ), b = p( hi, base ), back = -out * setback;
		const V3 u = p( lo, spring ), v = p( hi, spring );
		if ( range < 3 ) {
			face( a, a + back, u + back, u, stone * .64f, Stone );
			face( b, v, v + back, b + back, stone * .59f, Stone );
			face( a, b, b + back, a + back, jamb, Stone );
		}
		// One redundant shutter has been taken out behind the ironwork.
		const bool through = active && rear && !engine && !closed && p( axis, 0 ).x == airBay( pump );
		if ( through ) {
			const float l = axis - 76, r = axis + 76;
			panel( lo, l, base, spring - 12, fill, backing, setback );
			panel( r, hi, base, spring - 12, fill, backing, setback );
			panel( l, r, base, 123, fill, backing, setback );
			panel( l, r, 181, spring - 12, fill, backing, setback );
			const V3 left = p( l, 123, setback ), right = p( r, 123, setback );
			const V3 tall = up * 58, reveal = out * ( setback - 45 );
			face( left, right, right + reveal, left + reveal, jamb, Stone );
			face( left + tall, left + tall + reveal, right + tall + reveal, right + tall, hard, Stone );
			face( left, left + reveal, left + tall + reveal, left + tall, jamb, Stone );
			face( right, right + tall, right + tall + reveal, right + reveal, jamb, Stone );
		} else
			panel( lo, hi, base, spring - 12, fill, backing, setback );
		const int cuts = close ? 6 : active ? 4 : 2;
		auto arch = [&]( int j, float band ) {
			const float t = 2.f * j / cuts - 1;
			return p( middle + t * ( radius + band ), spring + ( 1 - t * t ) * ( rise + band ) );
		};
		for ( int j = 0; j < cuts; ++j ) {
			const V3 l = arch( j, 0 ), r = arch( j + 1, 0 );
			const V3 x = arch( j, lip ), y = arch( j + 1, lip );
			auto level = []( V3 q, float z ) {
				q.z = z;
				return q;
			};
			face( x, y, level( y, belt ), level( x, belt ), flank, Brick );
			if ( active ) {
				const bool repaired = unsigned( j ) == lot.pick( 7, 11 );
				face( l, r, y, x, repaired ? jamb : stone * ( .9f + .27f * lot.unit( 8, j ) ), Stone );
			}
			if ( range < 3 )
				face( l, l + back, r + back, r, hard, Stone );
			face( level( l, spring - 12 ) + back, level( r, spring - 12 ) + back, r + back, l + back,
				  fill * .82f, backing );
		}
		if ( range == 3 )
			continue;

		// A former opening retains the packed iron lintel and a short
		// tie after it is filled. The live grille has folded vertical
		// bars and a rusted lower rail recessed behind its stone sill.
		if ( active ) {
			const V3 tint = lot.pick( 9, 3 ) ? zinc * .74f : iron * 1.34f;
			const float rail = closed ? spring - 12 : 90;
			strap( p( lo, rail, 5 ), p( hi, rail, 5 ), p( hi, rail + 13, 5 ), p( lo, rail + 13, 5 ),
				   copper * .39f, .71f + .25f * age.deposit );
			if ( close ) {
				const V3 fold = -out * ( depth - 5.f );
				const V3 l = p( lo, rail + 13, 5 ), r = p( hi, rail + 13, 5 );
				strap( l, r, r + fold, l + fold, tint, .14f );
			}
			if ( closed ) {
				if ( close )
					pattress( p( middle, rail + 6.5f, 5 ), out, 4.5f, lot.part( 10 ) );
			} else {
				const V3 l = p( lo, spring - 10, 5 ), r = p( hi, spring - 10, 5 );
				strap( l, r, p( hi, spring, 5 ), p( lo, spring, 5 ), tint * 1.36f, .19f );
				strap( l, l - out * 5, r - out * 5, r, iron, .38f );
				const int bars = engine ? 7 : 5;
				for ( int k = 1; k <= bars; ++k ) {
					const float x = lo + ( hi - lo ) * k / ( bars + 1 );
					const V3 bottom = p( x, base, 9 ), high = p( x, spring, 9 );
					const V3 edge = along * 4.f, fold = -out * ( depth - 9.f );
					const bool weld = unsigned( k ) == lot.pick( 11, 14 );
					strap( bottom - edge, bottom + edge, high + edge, high - edge, weld ? ash : tint,
						   weld ? .08f : .23f + .31f * lot.unit( 12, k ) );
					if ( through && k >= 2 && k <= 4 ) {
						const V3 a = p( x, 123, depth ), b = p( x, 181, depth );
						face( a + edge, a - edge, b - edge, b + edge, tint, Metal );
						solid( p( x, 152, ( depth + 9 ) * .5f ), V3{ 8, depth - 9, 58 }, 0, Metal );
					}
					if ( close || through ) {
						strap( bottom + edge, bottom + edge + fold, high + edge + fold, high + edge, iron,
							   .52f );
						strap( bottom - edge, high - edge, high - edge + fold, bottom - edge + fold, iron * .8f,
							   .63f );
					}
				}
			}
		}
		// Leave uninterrupted brick for the carved oriel and its two
		// lower brackets. On the rear, keep one solid fire division.
		if ( orielSide || ( rear && i == 0 ) ) {
			panel( left, right, storey, height, flank, Brick );
			continue;
		}
		const float top = height - 157;
		const float bottom = top - ( engine ? 143.f : 88.f );
		const float w = engine ? 214.f : 132.f;
		const float l = axis - w, r = axis + w;
		panel( left, l, storey, height, flank, Brick );
		panel( r, right, storey, height, flank, Brick );
		panel( l, r, storey, bottom, flank, Brick );
		panel( l, r, top, height, flank, Brick );
		panel( l, r, bottom, top, hard * .29f, Metal, active ? 21.f : 0.f );
		if ( !active )
			continue;
		const V3 cut = -out * 21.f;
		const V3 rim[] = { p( l, bottom ), p( r, bottom ), p( r, top ), p( l, top ) };
		for ( int j = 0; j < 4; ++j ) {
			const V3 x = rim[j], y = rim[( j + 1 ) % 4];
			face( x, y, y + cut, x + cut, j ? stone : jamb, Stone );
		}
		const int slats = close ? 4 : 2;
		for ( int j = 0; j < slats; ++j ) {
			const float z = bottom + ( top - bottom ) * ( j + .26f ) / slats;
			const V3 x = p( l, z, 2 ), y = p( r, z, 2 ), turn = up * 9 - out * 13;
			strap( x, y, y + turn, x + turn, zinc, .23f + .12f * lot.unit( 14, j ) );
		}
	}
}

#include "Game/City/Bond.inl"

void warehouseWalls( float height, float pump, int watch, int range, const StorePlan& plan ) {
	const V3 wall{ .131f, .061f, .047f };
	const V3 west{ 825, 3583.5f, 0 }, east{ 4175, 3583.5f, 0 };
	const V3 up{ 0, 0, height }, back{ 0, 813, 0 };
	if ( range < 2 )
		bondFront( plan, height, wall, pump );
	else {
		face( west, east, east + up, west + up, wall, Brick );
		face( west, west + back, east + back, east, wall, Brick );
	}
	face( west + up, east + up, east + back + up, west + back + up, wall, Brick );
	for ( int side : { -1, 1 } ) {
		const V3 out{ float( side ), 0, 0 };
		const V3 foot = ( side > 0 ? east : west ) + .5f * back;
		warehouseReturn( foot, out, 406.5f, height, pump, side == watch, wall, range );
	}
	warehouseReturn( ( west + east ) * .5f + back, { 0, 1, 0 }, 1675, height, pump, false, wall, range );
}
