// Mason, leaf lengths in cm. Use the same last four vertices for a
// closed taper or two lips divided by an actual longitudinal tear.
// The middle level drops only the lowest section below the coping.
void flagBlade( const std::array<V3, 5>& path, V3 edge, float width, float turn, V3 hue, bool straw,
				bool dryTip, bool close, bool split = false ) {
	const auto base = uint32_t( mesh.vertices.size() );
	auto put = [&]( V3 p, V3 n, V3 tint ) {
		auto v = vertex( origin + p, simd_normalize( n ), tint, District );
		v.n.w = straw ? .731f : .54f;
		mesh.vertices.push_back( v );
	};
	put( path.front(), path[0] - path[1], V3{ .067f, .029f, .044f } );
	const V3 old{ .278f, .156f, .047f }, up{ 0, 0, 1 };
	const V3 inward = simd_cross( up, edge );
	uint32_t prior = base;
	V3 before = close ? simd_normalize( path[1] - path[0] ) : simd_normalize( path[2] - path[1] );
	for ( unsigned i = close ? 1 : 2; i <= 3; ++i ) {
		const auto a = uint32_t( mesh.vertices.size() );
		if ( split && i == 3 ) {
			// ABCD in cyclic order. B and D make a short central seam.
			// A and C overhang that seam at different distances.
			const V3 ray = path.back() - path[2];
			const V3 end = simd_normalize( ray );
			const V3 face = simd_normalize( simd_cross( end, edge + .43f * turn * inward ) );
			const V3 lip = simd_cross( face, end );
			const V3 cut = path[2] + .69f * ray;
			put( path.back() + .61f * width * lip, end + lip, old * .79f );
			put( cut + .29f * width * face, face, hue * .55f + old * .76f );
			put( path[2] + .88f * ray - .83f * width * lip, end - lip, old * 1.18f );
			put( cut - .14f * width * face, -face, old * .65f );
			const auto u = prior, v = u + 1, w = u + 2;
			const auto b = a + 1, c = a + 2, d = a + 3;
			mesh.indices.insert( mesh.indices.end(), { u, v, b, u, b, a, v, w, c, v, c, b, w, u,
													   d, u, a, d, w, d, c, a, b, d, b, c, d } );
			return;
		}
		const V3 after = simd_normalize( path[i + 1] - path[i] );
		const V3 axis = simd_normalize( before + after );
		before = after;
		const V3 span = edge + inward * ( turn * ( i == 1 ? .09f : i == 2 ? .43f : 1.f ) );
		const V3 front = simd_normalize( simd_cross( axis, span ) );
		const V3 side = simd_cross( front, axis );
		const float w = width * ( i == 1 ? .84f : i == 2 ? 1.f : .82f );
		const V3 soft = hue * ( i == 1 ? .65f : i == 2 ? 1.f : 1.13f );
		const V3 pigment = dryTip && i == 3 ? .48f * soft + .52f * old : soft;
		// A raised longitudinal keel, pale and convex towards the bank.
		// The two margins roll away from it at different intensities.
		put( path[i] + w * side, side - .42f * front, pigment * .82f );
		put( path[i] + .37f * w * front, front, pigment * 1.45f );
		put( path[i] - w * side, -side - .62f * front, pigment * .62f );
		for ( uint32_t j = 0; j < 3; ++j ) {
			const auto k = ( j + 1 ) % 3;
			if ( prior == base )
				mesh.indices.insert( mesh.indices.end(), { base, a + k, a + j } );
			else
				mesh.indices.insert( mesh.indices.end(),
									 { prior + j, prior + k, a + k, prior + j, a + k, a + j } );
		}
		prior = a;
	}
	const auto tip = uint32_t( mesh.vertices.size() );
	put( path.back(), path[4] - path[3], dryTip ? old : hue * 1.21f );
	for ( uint32_t j = 0; j < 3; ++j )
		mesh.indices.insert( mesh.indices.end(), { prior + j, prior + ( j + 1 ) % 3, tip } );
}

// Seasonal extension varies across the fan. An exposed outer blade
// gives way before the central spear. The two outside insertions still
// bracket the same safe span, clear of their facing neighbour.
void irisRank( V3 root, V3 out, V3 along, int wing, const Variation& site, const environment::Upkeep& age,
			   const graph::LeafYear::Outputs& s, float stature, V3 green, bool close ) {
	const V3 up{ 0, 0, 1 };
	const int hand = site.pick( 0x544950, 2 ) ? 1 : -1;
	const float positive = !wing ? 26.f : wing > 0 ? 31.f : 19.75f;
	const float negative = !wing ? 26.f : wing < 0 ? 31.f : 19.75f;
	const float set = ( wing ? 6.f * wing : 0.f ) + 18 * ( site.unit( 3 ) - .5f );
	const float face = 8 + 7 * site.unit( 4 );
	const float twist = 1.21f * ( site.unit( 12 ) - .5f );
	const bool weathered = age.deposit > .32f || age.lost;
	const float rake = ( .45f + .55f * age.waterline ) * ( wing ? wing : hand );
	for ( int i = -4; i <= 4; ++i ) {
		const auto v = site.part( 40 + i );
		const float f = .25f * i, edge = std::abs( f );
		const float reach = i < 0 ? negative : positive;
		const float growth = s.irisGrowth * std::max( 0.f, 1 - s.irisLoss * ( 1 + .63f * edge ) );
		const bool recurved = i == 2 * hand || ( i == -3 * hand && v.pick( 15, 3 ) == 0 );
		const bool shortened = !recurved && age.lost && i && i + 4 == int( age.lost );
		const float thinning = 31.f + 14.f * age.waterline - 9.f * f * rake;
		const float length = stature - thinning * edge * edge + ( v.unit( 1 ) - .5f ) * 23;
		const float full = std::max( recurved	   ? 94.f
									 : edge <= .5f ? 85.f
												   : 39.f,
									 length ) *
						   ( shortened ? .58f : 1.f );
		const float basal = 12.f + 14 * v.unit( 9 );
		const float h = basal + ( full - basal ) * growth;
		const bool split = !shortened && growth > .65f && weathered && i == -hand * 2;
		const float roll = recurved ? growth : 0;
		const float spread = .33f + .67f * growth;
		const float u = i * 3.f;
		const float curl = ( v.unit( 3 ) - .5f ) * 17.f - 3.5f * rake;
		const float aim =
			f * reach * ( .84f + .16f * v.unit( 17 ) ) + ( 1 - edge ) * ( set + 22 * ( v.unit( 2 ) - .5f ) );
		const float gap = split ? 2.f : 0.f;
		const float tip = std::clamp( u + ( aim - u ) * spread, gap - negative, positive - gap );
		auto reachAt = [&]( float t, float drift ) {
			return std::clamp( u + ( tip - u ) * t + drift * spread, 2.1f - negative, positive - 2.1f );
		};
		const float turn = twist + .55f * f + 1.35f * ( v.unit( 6 ) - .5f );
		const float width = ( 1.47f + .52f * v.unit( 7 ) ) * ( .54f + .46f * growth );
		const float arch = .838f + .082f * v.unit( 10 ) + .047f * roll;
		const float drop = roll * ( .14f + .06f * v.unit( 11 ) );
		const float depth = ( face + 10 * v.unit( 12 ) + 4 * edge ) * spread;
		const float knuckle = depth * ( .46f + .30f * v.unit( 13 ) );
		const float upright = depth * ( .56f + .64f * v.unit( 14 ) );
		const float end = upright + roll * ( knuckle + 11.5f + 4 * v.unit( 14 ) - upright );
		auto p = [&]( float lateral, float d, float z ) { return root + lateral * along + d * out + z * up; };
		const std::array<V3, 5> path{
			p( u, 0, 0 ), p( reachAt( .12f, .13f * curl ), .11f * depth, h * .49f ),
			p( reachAt( .31f, .44f * curl ), .28f * depth, h * ( .645f + .043f * v.unit( 16 ) ) ),
			p( reachAt( .68f, curl ), knuckle, h * arch ),
			p( tip, end, h * ( 1 - roll + roll * arch - drop ) ) };
		const bool old = growth < .68f * edge || ( edge == 1 && f * rake < 0 && weathered );
		const bool worn = old || shortened || ( edge >= .75f && v.unit( 5 ) < .25f + .4f * age.deposit );
		const V3 tissue = old ? V3{ .157f, .09f, .034f } : green;
		const V3 hue = tissue * ( .66f + .54f * v.unit( 8 ) ) + V3{ .034f, .019f, .002f } * edge;
		flagBlade( path, along, width, turn, hue, false, worn, close, split );
	}
}
