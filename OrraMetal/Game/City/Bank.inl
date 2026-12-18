// Part of Mason. The centre of a free length of masonry is on the
// water-facing plane at the surveyed water level. Distances are cm.
void bankGrowth( V3 centre, V3 out, float length, bool fern ) {
	const auto site = placement( City::source.uuid, centre ).part( 0x42414e4b );
	const auto age = environment::Upkeep::existing( site );
	const V3 up{ 0, 0, 1 }, along{ out.y, -out.x, 0 };
	const float radius = length * ( .25f + .18f * age.deposit );
	const V3 foot = centre + along * ( ( length - 2 * radius ) * ( site.unit( 1 ) - .5f ) );
	const float crown = 14 + 11 * age.waterline;

	// A short lip of river moss and trapped silt. Both ends and the upper
	// margin enter the wall. The toe sinks below the surface. The coarse
	// mesh keeps alternate stations, both rims and the same central tuft.
	const V3 moss{ .058f, .116f, .049f }, silt{ .135f, .082f, .042f };
	const V3 colour = silt + ( moss - silt ) * ( ( fern ? .57f : .12f ) + .4f * site.unit( 2 ) );
	const int step = detail == 0 ? 1 : 2;
	const uint32_t stride = detail == 0 ? 3 : 2;
	for ( int i = 0; i <= 8; i += step ) {
		const auto joint = site.part( 10 + i );
		const bool end = i == 0 || i == 8;
		const float dx = ( i - 4 ) * .25f + ( i % 4 ? .15f * ( joint.unit( 1 ) - .5f ) : 0.f );
		const V3 axis = foot + along * ( radius * dx );
		const float top = i == 4 ? crown : 4 + ( 4 + 10 * age.waterline ) * joint.unit( 2 );
		const float depth = end ? -.8f : 4 + 5 * age.deposit + 5 * joint.unit( 3 );
		const float stain = .66f + .59f * joint.unit( 4 );
		for ( int j = 0; j <= 2; j += step ) {
			const float t = .5f * j, roll = j == 1 && !end ? .24f : 0.f;
			const float height = top - ( top + 3 ) * t;
			const V3 p = axis + out * ( -.8f + ( depth + .8f ) * ( t + roll ) ) + up * height;
			const V3 n = simd_normalize( out * ( top + 3 ) + up * ( depth + .8f ) * ( 1.6f - 1.2f * t ) );
			const V3 tint = j == 0 ? colour + V3{ .043f, .035f, .019f } : colour * ( j == 1 ? 1.f : .34f );
			auto v = vertex( origin + p, n, tint * stain, District );
			// Keep the same vertical projection across the rounded lip.
			v.uv.xy = .01f * v.p.xz;
			v.uv.w = -1.f;
			v.n.w = .77f;
			const auto d = uint32_t( mesh.vertices.size() );
			mesh.vertices.push_back( v );
			if ( i && j ) {
				const uint32_t a = d - stride - 1, b = d - 1, c = d - stride;
				mesh.indices.insert( mesh.indices.end(), { a, b, d, a, d, c } );
			}
		}
	}

	// Hart's-tongue radiates from a damp joint. In a scoured pocket the
	// folds are instead dead reed strips caught at the foot of the lip.
	const float drift = site.pick( 3, 2 ) ? 1.f : -1.f;
	const unsigned count = detail ? 1 : 5 - ( age.lost != 0 );
	for ( unsigned i = 0; i < count; ++i ) {
		const auto shoot = site.part( 30 + i );
		const float fan = i == 0 ? .13f : ( i % 2 ? 1.f : -1.f ) * ( i < 3 ? .54f : .94f );
		const float twist = drift * ( fan + .09f * ( shoot.unit( 1 ) - .5f ) );
		const float size = .91f + .16f * shoot.unit( 2 );
		V3 root, ray, pigment;
		float bow, width;
		if ( fern ) {
			root = foot + up * ( crown - 1 ) - .6f * out + along * ( 2 * twist );
			ray = size * ( out * ( 34 - 15 * std::abs( twist ) ) + along * ( 25 * twist ) +
						   up * ( i == 0 ? -9.f : -6.f + 22 * shoot.unit( 3 ) ) );
			bow = 6 + 4 * shoot.unit( 4 );
			width = 2.1f + 1.1f * shoot.unit( 5 );
			pigment = V3{ .078f, .211f, .058f } * ( .71f + .5f * shoot.unit( 6 ) );
		} else {
			root = foot + up * 3 + out * 1.2f + along * ( 3 * twist );
			ray = size * ( out * ( 17 + 8 * shoot.unit( 3 ) ) + along * ( 26 * twist ) ) -
				  up * ( 2 + 3 * shoot.unit( 4 ) );
			bow = 1.4f + 3 * shoot.unit( 5 );
			width = .82f + .82f * shoot.unit( 6 );
			pigment = V3{ .324f, .177f, .053f } * ( .47f + .57f * shoot.unit( 7 ) );
		}
		const V3 mid = root + .56f * ray + up * bow;
		const V3 side = simd_normalize( simd_cross( up, ray ) ) * width;
		vergeFold( root, mid + side, mid + .42f * width * up, mid - side, root + ray, pigment,
				   fern ? .46f : .81f );
	}
}

void bankMargins( const City::Reach& reach, float kerb, float surface ) {
	if ( detail >= 2 || reach.right <= reach.left )
		return;
	auto run = [&]( bool south, float a, float b, bool fern ) {
		const float y = south ? 1750 + .5f * kerb : 3320 - .5f * kerb;
		bankGrowth( { ( a + b ) * .5f, y, surface }, { 0, south ? 1.f : -1.f, 0 }, b - a, fern );
	};
	const auto bend = placement( City::source.uuid, { 2500, 2535, surface } ).part( 0x42454e44 );
	// On through reaches, the paired flags turn onto this wall. Use the
	// free spans between pairs two and three, then three and four. In a
	// closed basin the same planting remains around the western corner.
	const bool linked = reach.left == 0;
	run( true, linked ? 1138.f : reach.west + 90, linked ? 1274.f : 1390.f, true );
	run( true, linked ? 1489.f : 1440.f, linked ? 1625.f : 1935.f, bend.pick( 1, 2 ) != 0 );
	// Leave the landing stage, its lines, the ferry and all crossings open.
	run( false, reach.west + 90, 1290, bend.pick( 2, 3 ) != 0 );
	run( true, 2820, 3460, false );
	run( true, 3550, reach.east - 90, bend.pick( 3, 3 ) == 0 );
	const bool fern = bend.pick( 4, 2 ) != 0;
	if ( !reliefServed( reach ) )
		run( false, 3170, reach.east - 90, fern );
	else {
		const float x = environment::StormRelief::seat.x;
		run( false, 3170, x - 96, fern );
		run( false, x + 118, reach.east - 90, fern );
	}
}
