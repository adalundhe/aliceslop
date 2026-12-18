// Mason, parcel cm. Catching edge on flat grade, out points towards
// the swept road. Use the same bearing plane as the masonry pockets.
enum class Trap { Channel, Rail, Kerb };
void wrack( V3 foot, V3 out, float extent, Trap trap, bool petals = false ) {
	if ( detail >= 2 )
		return;
	const auto site = placement( StaticTile::source.uuid, foot ).part( 0x57524143u );
	const auto age = environment::Upkeep::existing( site );
	const V3 up{ 0, 0, 1 }, along{ out.y, -out.x, 0 };
	const bool flip = site.pick( 1, 2 );
	const V3 axis = flip ? -along : along;
	const V3 normal = simd_normalize( up + .018f * out );
	const auto bed = [&]( float x, float d ) { return foot + x * axis + d * out + siltHeight( d ) * up; };

	// One broken comb of fines. A narrow tongue leads to a packed
	// shoulder. All four free edges die below the existing paving.
	const float toe = extent * ( .8f + .19f * site.unit( 2 ) );
	const float end = extent * ( .72f + .15f * site.unit( 3 ) );
	const float u[] = { -toe, -.5f * ( toe + 38 ), -38, -28, -15, -6, 5, 15, 27, 38, end };
	const V3 mulch{ .037f, .023f, .014f }, grit{ .088f, .071f, .048f };
	const V3 core = grit + ( mulch - grit ) * ( .41f + .52f * age.deposit );
	for ( unsigned i = 0; i < std::size( u ); ++i ) {
		const bool buried = !i || i + 1 == std::size( u );
		const auto cut = site.part( 16 + i );
		// Keep the folded organs on a single uninterrupted bearing plane.
		const float width = buried			   ? 3.f + 5 * cut.unit( 1 )
							: i == 1		   ? 9.f + 11 * cut.unit( 1 )
							: i == 2 || i == 9 ? 15.f + 11 * cut.unit( 1 )
											   : 36.f + 6 * cut.unit( 1 );
		const float broken = cut.pick( 2, 3 ) ? 1.8f + 4.5f * cut.unit( 3 ) : 8 + 6 * cut.unit( 3 );
		const float back = buried ? .4f : .15f + .63f * cut.unit( 4 );
		const float d[]{ 0, back, width, width + broken };
		const V3 tones[]{ mulch, core * ( .53f + .41f * cut.unit( 5 ) ), core * ( .77f + .64f * cut.unit( 6 ) ),
						  grit * .8f };
		for ( unsigned j = 0; j < 4; ++j ) {
			V3 p = bed( u[i], d[j] );
			if ( buried || j == 0 || j == 3 )
				p.z = -.12f;
			const V3 n = simd_normalize( normal + ( j < 2 ? -.39f : .16f ) * out +
										 ( .22f * cut.unit( 7, j ) - .11f ) * axis );
			auto v = vertex( origin + p, n, tones[j], District );
			v.uv.xy = .01f * v.p.xy;
			v.uv.w = -2;
			v.n.w = .885f;
			const auto b = uint32_t( mesh.vertices.size() );
			mesh.vertices.push_back( v );
			if ( i && j ) {
				const auto a = b - 5;
				const auto q = flip ? b - 4 : b - 1, r = flip ? b - 1 : b - 4;
				mesh.indices.insert( mesh.indices.end(), { a, q, b, a, b, r } );
			}
		}
	}

	// The same rib, turn and loss as fallen leaves beside walls. A pressed
	// leaf keeps a thin curled rim. Only the main fold survives at range.
	const auto leaf = [&]( unsigned slot, float x, float d, float size, bool torn ) {
		const auto stock = site.part( 40 + slot );
		const float angle = ( stock.pick( 11, 2 ) ? pi : 0.f ) + ( stock.unit( 12 ) - .5f ) * 1.8f;
		planeLeaf( bed( x, d ), out, stock, size, angle, torn, true );
	};
	leaf( 0, 0, 15 + 2 * site.unit( 4 ), 16.5f + 2 * site.unit( 5 ), age.lost > 4 );
	if ( !detail && !age.lost )
		leaf( 1, -22, 16 + site.unit( 6 ), 11 + 1.6f * site.unit( 7 ), true );
	if ( trap == Trap::Kerb ) {
		if ( !detail )
			leaf( 2, 23, 11 + 6 * site.unit( 8 ), 13, true );
		return;
	}

	// Retain the folded sweepings in the cast channels. Their lower ridge
	// bites into the silt. Use a tangent frame even for the smallest seeds.
	const V3 fall = simd_normalize( out - .018f * up );
	const auto fold = [&]( float x, float d, float angle, float half, float width, V3 tint ) {
		const V3 aim = cosf( angle ) * axis + sinf( angle ) * fall;
		const V3 flank = simd_cross( normal, aim );
		const V3 c = bed( x, d ) + ( .17f * width - .054f ) * normal;
		blade( c - half * aim, c + half * aim, flank, width, .035f, tint );
	};
	const V3 bark{ .127f, .066f, .022f }, husk{ .235f, .126f, .032f };
	const bool key = site.pick( 9, 3 ) == 0;
	// An occasional windborne Acer pair. Plane trees shed tufted achenes.
	for ( int j = 0; j < 2; ++j ) {
		const float sign = j ? 1.f : -1.f;
		const auto stock = site.part( 50 + j );
		if ( key ) {
			const float a = sign * ( .61f + .29f * stock.unit( 1 ) );
			const float r = 1.86f + .35f * stock.unit( 2 );
			fold( 20 + r * cosf( a ), 16 + sign * .32f + r * sinf( a ), a, r, .61f,
				  husk * ( .63f + .34f * stock.unit( 3 ) ) );
		} else {
			fold( 24 + sign * 2, 16 + sign * 5, .93f * stock.unit( 1 ) - .27f, 4 + stock.unit( 2 ),
				  1.2f + .33f * stock.unit( 3 ), j ? bark : husk * .56f );
		}
	}
	constexpr V2 strand[]{ { -20, 30 }, { 0, 32.4f }, { -33, 7 }, { 30, 6 }, { -10, 31 }, { 15, 31 } };
	const unsigned shreds = trap == Trap::Channel ? 2 : std::size( strand );
	for ( unsigned j = 0; j < shreds; ++j ) {
		const auto stock = site.part( 60 + j );
		const V2 p = strand[j];
		const float half = 2.5f + 1.1f * stock.unit( 1 );
		const V3 hue = petals && j % 3 == 0 ? V3{ .331f, .132f, .069f } : j % 2 ? bark : husk;
		fold( p.x, p.y + .44f * stock.unit( 2 ), ( stock.unit( 3 ) - .5f ) * .91f, half,
			  .99f + .52f * stock.unit( 4 ), hue * ( .49f + .53f * stock.unit( 5 ) ) );
	}
}
