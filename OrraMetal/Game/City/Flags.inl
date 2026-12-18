// Mason, centimetres. The bed is authored in the bank frame. Positive
// depth points over water and the leaf ranks run along the wall.
void flagShelf( V3 root, V3 out, V3 along, uint32_t key, const Variation& bed, bool close ) {
	const V3 up{ 0, 0, 1 };
	const float half = 14.f + key % 4;
	const float crest = 5.f + .25f * ( ( key >> 5 ) % 5 );
	const V3 width = 2.f * half * simd_abs( along ) + 12.f * simd_abs( out );
	// The same projecting course, packed core and physical envelope.
	box( root - 9 * up, width + 10 * up, ash * .57f, Stone );
	boundary( root + .5f * ( crest - 14 ) * up, width + ( crest + 14 ) * up, Stone );
	auto p = [&]( float u, float d, float h ) { return root + u * along + d * out + h * up; };
	const V3 mud = V3{ .081f, .058f, .027f } * ( .61f + .55f * bed.unit( 1 ) );
	// A wet ledge with a narrow level crown under the roots. The apron
	// turns down into the submerged stone. Both ends enter its top face.
	const float u[]{ -half, 1 - half, 0, half - 1, half };
	for ( unsigned i = 0; i < std::size( u ); ++i ) {
		const auto cut = bed.part( 10 + i );
		const bool edge = i == 0 || i == 4;
		const float d[]{ -6, -1, 1.7f, edge ? 5.f : 7.f + 2 * cut.unit( 1 ), 4.4f };
		const float z[]{ crest - 1, crest, crest, 1.f + 2.7f * cut.unit( 2 ), -5.3f };
		for ( unsigned j = 0; j < std::size( d ); ++j ) {
			const V3 point = p( u[i], d[j], edge ? -4.5f : z[j] );
			const V3 n = simd_normalize( up +
										 out * ( j < 3	  ? 0.f
												 : j == 3 ? .86f
														  : 3.f ) +
										 along * ( edge ? float( int( i ) - 2 ) : 0.f ) );
			const float stain = ( j == 3 ? .47f : .8f ) + .34f * cut.unit( 3, j );
			auto v = vertex( origin + point, n, mud * stain, District );
			v.uv.xy = .01f * v.p.xy;
			v.uv.w = -2;
			v.n.w = .873f;
			const auto b = uint32_t( mesh.vertices.size() );
			mesh.vertices.push_back( v );
			if ( i && j ) {
				const auto a = b - 6;
				mesh.indices.insert( mesh.indices.end(), { a, b - 5, b, a, b, b - 1 } );
			}
		}
	}
	if ( !close )
		return;
	const float hand = bed.pick( 2, 2 ) ? 1.f : -1.f;
	// Erosion exposes a russet shoulder of the creeping rhizome and a
	// lodged broken clast. The cut ends are inside the packed mud.
	const V3 knot = p( -3 * hand, 2.9f, crest - .46f );
	vergeFold( p( -11, 2, crest - 2.8f ), knot - 1.54f * out, knot + 1.72f * up, knot + 1.54f * out,
			   p( 10, 1.4f, crest - 1.9f ), V3{ .156f, .055f, .028f }, .697f );
	const V3 rock = p( 8 * hand, 4.6f, crest - 1.1f );
	vergeFold( rock - along * 3 - up * 2.4f, rock - out * 2.1f, rock + up * ( 2.7f + bed.unit( 3 ) ),
			   rock + out * 2.9f, rock + along * 2.3f - up * 1.9f, ash * .92f, .797f );
}

#include "Game/Characters/Nell/Iris.inl"

// Three broad reflexed falls, narrow standards and a hood over the dark
// throat. One open flower per cyme. Closed blades share the insertion.
void flagFlower( V3 base, V3 out, V3 along, const Variation& stock, bool close ) {
	const V3 up{ 0, 0, 1 };
	const V3 gold = V3{ .92f, .57f + .18f * stock.unit( 1 ), .039f } * ( .78f + .16f * stock.unit( 2 ) );
	const float phase = stock.unit( 3 ) * 2 * pi;
	for ( int i = 0; i < 3; ++i ) {
		const float a = phase + i * ( 2 * pi / 3 );
		const V3 ray = cosf( a ) * out + sinf( a ) * along;
		const V3 side = simd_cross( up, ray );
		// Individual falls open at different angles. The three standards
		// keep their narrow profile. Both persist in the middle mesh.
		const float curl = stock.unit( 4, i );
		const float radius = 5.48f - 1.18f * curl;
		const float drop = 3.16f + 1.74f * curl;
		const float width = 1.65f + .38f * stock.unit( 5, i );
		blade( base, base + radius * ray - drop * up, side, width, 1.56f + .51f * curl, gold );
		blade( base, base - ray + up * ( 2.21f + .87f * stock.unit( 6, i ) ), -side, .39f, .41f, gold * .91f );
		if ( close ) {
			const V3 hood = base + 1.9f * ray + up * 1.25f;
			vergeFold( base, hood + .82f * side, hood + .62f * up, hood - .82f * side,
					   base + ray * 3.7f + .9f * up, V3{ .588f, .37f, .046f }, .493f );
		}
	}
}

// Paired fans expand away from each other. An unpaired fan has a
// smaller bilateral crown. The supplied out vector faces the open water.
void yellowFlags( V3 root, V3 out, uint32_t key, bool close, int wing = 0 ) {
	const V3 along{ -out.y, out.x, 0 }, up{ 0, 0, 1 };
	const auto site = placement( StaticTile::source.uuid, root ).part( 0x49524953u );
	const auto age = environment::Upkeep::existing( site );
	flagShelf( root, out, along, key, site.part( 1 ), close );
	// Years since the fan established. Young divisions invest in the
	// rhizome before carrying a scape. The nine sheaths stay rooted.
	const unsigned years = key % 3 ? 3 + site.pick( 0x59454152, 6 ) : 1 + site.pick( 0x59454152, 2 );
	const environment::rhizome::Colony colony{ &planting::story, { root, out, wing, years }, site, age };
	const auto s = planting::season( site, *colony.base );
	const bool open = years >= 3 && s.irisBloom;
	const bool fruit = years >= 3 && s.irisPod;
	const float stature = ( years >= 3 ? 109.f + years : 96.f + 3 * years ) + 17 * site.unit( 2 );
	const float wax = site.unit( 5 );
	const V3 green = V3{ .076f, .224f, .063f } + wax * V3{ .035f, .039f, .081f };
	irisRank( root, out, along, wing, site, age, s, stature, green, close );
	environment::rhizome::append( mesh, colony, s, close, [&]( V3 p, V3 normal, V3 colour ) {
		return vertex( origin + p, normal, colour, District );
	} );

	// Water-darkened tissue still caught in the old sheaths crosses the
	// waterline, with a broken end below it. No loose floating geometry.
	const float hand = site.pick( 6, 2 ) ? 1.f : -1.f;
	if ( close ) {
		const V3 from = root + hand * along * 8 + out * 2 + up * 2;
		const float deep = 18 + 11 * age.waterline;
		auto fold = [&]( float x, float t, float z ) {
			return from + hand * x * along + t * deep * out + z * up;
		};
		flagBlade( { from, fold( 2, .17f, 11 ), fold( 4, .55f, 9 ), fold( 7, .81f, 4 ), fold( 9, 1, .6f ) },
				   along, .93f, -.25f, V3{ .153f, .088f, .027f }, true, true, true );
	}
	if ( !open && !fruit )
		return;
	const auto crop = site.part( 80 );
	const float rise = 121.f + 21 * crop.unit( 1 );
	const V3 neck =
		root + up * rise + out * ( 11 + 9 * crop.unit( 2 ) ) + hand * along * ( 2 + 5 * crop.unit( 3 ) );
	const V3 fork = root + ( .76f + .1f * crop.unit( 4 ) ) * ( neck - root );
	const V3 second = neck - hand * along * ( 11 + 3 * crop.unit( 5 ) ) - up * ( 5 + 7 * crop.unit( 6 ) );
	auto scape = [&]( V3 a, V3 b, float radius ) {
		const V3 axis = simd_normalize( b - a ), span = simd_normalize( simd_cross( axis, out ) );
		const V3 front = simd_cross( axis, span );
		const auto first = uint32_t( mesh.vertices.size() );
		auto put = [&]( V3 p, V3 n, float tone ) {
			auto v = vertex( origin + p, n, green * tone, District );
			v.n.w = .607f;
			mesh.vertices.push_back( v );
		};
		put( a, -axis, .52f );
		for ( int j = 0; j < 2; ++j )
			for ( int i = 0; i < 3; ++i ) {
				const float t = 2 * pi * i / 3;
				const V3 n = cosf( t ) * span + sinf( t ) * front;
				put( ( j ? b - .62f * axis : a + .52f * axis ) + n * ( j ? .80f * radius : radius ), n,
					 j ? 1.03f : .62f );
			}
		put( b, axis, 1.05f );
		for ( uint32_t i = 0; i < 3; ++i ) {
			const auto l = first + i + 1, r = first + ( i + 1 ) % 3 + 1;
			mesh.indices.insert( mesh.indices.end(),
								 { first, r, l, l, r, r + 3, l, r + 3, l + 3, l + 3, r + 3, first + 7 } );
		}
	};
	scape( root, neck, .81f );
	scape( fork, second, .53f );
	auto sheath = [&]( V3 from, V3 ray, float w, V3 tint ) {
		const V3 side = along * w, mid = from + .56f * ray;
		vergeFold( from, mid + side, mid - out * ( .81f * w ), mid - side, from + ray, tint, .643f );
	};
	if ( open )
		flagFlower( neck, out, along, crop.part( 1 ), close );
	else
		// A green, three-sided ovary on the same stem as the flower.
		sheath( neck, up * ( 5.f + crop.unit( 6 ) ) + .9f * out, 1.34f, V3{ .148f, .203f, .051f } );
	sheath( second, up * 5.45f - along * hand, fruit ? 1.21f : .94f,
			open ? V3{ .418f, .354f, .068f } : V3{ .197f, .192f, .044f } );
	if ( close ) {
		sheath( fork, up * 15 - 4 * out, 1.13f, green );
		sheath( neck - up * 7, up * 8 + 2 * along, .96f, green * 1.15f );
		sheath( second - .27f * ( second - fork ), up * 7 - 2 * out, .88f, green );
	}
}
