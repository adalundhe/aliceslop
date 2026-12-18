// A socket in the upper glass. The perimeter follows the same arch as
// the masonry. No hidden sheet spans the mixed glazing or doubles its light.
template <typename Pane> void tracery( V3 spring, V3 across, float radius, float rise, V3 silk, Pane&& pane ) {
	const auto& design = resources::Came::Vesper;
	const auto& d = design.data;
	const auto ticket = placement( design.uuid, spring );
	const auto service = environment::Upkeep::existing( ticket );
	constexpr V3 up{ 0, 0, 1 };
	const V3 out = simd_cross( across, up );
	const V3 eye = spring + up * ( rise * .61f );
	const float eyeRadius = rise * .231f;
	const unsigned leaves = ticket.pick( 1, 2 ) ? 3 : 4;
	const bool winter = ticket.pick( 2, 2 ) != 0;
	const int n = 24;
	const float step = 2 * pi / n;
	const int blade = n / int( leaves );
	const int hinge = ticket.pick( 3, n );
	const V2 phase{ float( ticket.pick( 4, 6 ) ) + .5f, float( ticket.pick( 5, 6 ) ) + .5f };
	std::array<V3, n> ray;
	std::array<float, n> shoulder;
	for ( int j = 0; j < n; ++j ) {
		const float t = j * step;
		ray[j] = across * cosf( t ) + up * sinf( t );
		const float phase = 2.f * pi * float( ( j + hinge ) % blade ) / float( blade );
		shoulder[j] = eyeRadius * ( .59f - .224f * cosf( phase ) );
	}
	auto ring = [&]( int k, float r, float off = 0.f ) -> V3 { return eye + ray[k % n] * r + out * off; };
	// Each straight edge on the stone arch owns the nearest vertex of
	// the inner loop. Close the gap between two assignments at their
	// common spring point. This keeps all 13 outside edges intact.
	auto outside = [&]( int j ) -> V3 {
		return archPoint( spring, across, radius, rise, float( ( j % 13 ) - 6 ) / 6.f );
	};
	auto sector = [&]( int j ) {
		const auto q = ( outside( j ) + outside( j + 1 ) ) * .5f - eye;
		return ( n + int( std::lround( std::atan2( q.z, simd_dot( q, across ) ) / step ) ) ) % n;
	};
	for ( int j = 0; j < 13; ++j ) {
		const V3 a = outside( j ), b = outside( j + 1 );
		const int first = sector( j ), count = ( sector( j + 1 ) - first + n ) % n;
		pane( a, b, ring( first, eyeRadius ), ring( first, eyeRadius ) );
		for ( int k = first; k < first + count; ++k ) {
			const V3 p = ring( k + 1, eyeRadius ), q = ring( k, eyeRadius );
			pane( b, p, q, q );
		}
	}
	// Keep the optical pane code and independent emission. Individual
	// pieces occupy a single light inside the lead grid. The real cames
	// below bound the coloured pieces, including in the reflection rays.
	auto glass = [&]( V3 a, V3 b, V3 c, V3 f, V3 pigment, float age ) {
		const auto first = mesh.vertices.size();
		pane( a, b, c, f );
		for ( size_t k = first; k < mesh.vertices.size(); ++k ) {
			auto& v = mesh.vertices[k];
			const V3 delta = v.p.xyz - origin - eye;
			const V2 q{ simd_dot( delta, across ), delta.z };
			v.uv.xy = ( phase + q * ( .405f / eyeRadius ) ) / V2{ 2.2f, 2.6f };
			const float line = std::clamp( 1.f + delta.z / eyeRadius, 0.f, 1.f );
			v.c.xyz = simd_min( V3{ 1, 1, 1 }, pigment * ( age * ( .84f + .16f * line ) ) );
			v.n.w = .19f + .14f * service.deposit + .07f * ( 1.f - line );
		}
	};
	// A formed bead has two slopes. Terminals lap under the iron channel
	// in the perimeter, so that glancing light can catch one face at a time.
	auto bead = [&]( V3 a, V3 b, float width, V3 colour ) {
		const V3 side = simd_normalize( simd_cross( out, b - a ) ) * ( width * .5f );
		const V3 bed = out * .22f, crown = out * ( .22f + d.dropCm );
		face( a - side + bed, b - side + bed, b + crown, a + crown, colour, Metal );
		face( a + crown, b + crown, b + side + bed, a + side + bed, colour * .74f, Metal );
	};
	const V3 lead = d.solder * ( .94f - .48f * service.deposit );
	const V3 light = d.flint * .68f + silk * .32f;
	const V3 dark = winter ? d.cobalt : d.vine;
	const float hub = eyeRadius * .18f;
	const auto firstIron = mesh.vertices.size();
	for ( int j = 0; j < n; ++j ) {
		const int k = ( j + 1 ) % n;
		const int l = ( j + hinge ) % n;
		const int bladeIndex = l / blade;
		const V3 a = ring( j, eyeRadius ), b = ring( k, eyeRadius );
		const V3 c = ring( k, shoulder[k] ), f = ring( j, shoulder[j] );
		const V3 h = ring( j, hub ), g = ring( k, hub );
		const bool mended = service.lost && bladeIndex == int( service.lost - 1 ) % int( leaves );
		const float oxide = .8f + .17f * ticket.unit( 30 + bladeIndex );
		const V3 fleur = mended ? light : ( bladeIndex % 2 ? d.silver : dark );
		const V3 border = l % blade < blade / 2 ? d.ruby : light;
		glass( f, a, b, c, border, oxide );
		glass( h, f, c, g, fleur, oxide );
		glass( eye, h, g, g, winter ? d.ruby : d.silver, .96f );
		bead( f, c, d.beadCm, lead );
		bead( h, g, d.beadCm, lead * .81f );
		if ( l % blade == 0 )
			bead( h, a, d.vergeCm, lead * 1.21f );
		if ( l % blade == blade / 2 )
			bead( f, a, d.beadCm, lead );
		const float ringWidth = rise * .047f;
		const float outer = eyeRadius + ringWidth;
		const float depth = 4.65f + ringWidth * .4f;
		const auto channel = [&]( float u, float z, float v, float w, V3 tint ) {
			face( ring( j, u, z ), ring( j, v, w ), ring( k, v, w ), ring( k, u, z ), tint, Metal );
		};
		const V3 casting = copper * ( .68f + .29f * ticket.unit( 70 + j / 3 ) );
		channel( eyeRadius - d.vergeCm * .36f, .08f, eyeRadius - d.vergeCm * .36f, depth, lead );
		channel( eyeRadius - d.vergeCm * .36f, depth, eyeRadius + .25f * ringWidth, depth + .69f, casting );
		channel( eyeRadius + .25f * ringWidth, depth + .69f, outer, depth - 1.f, casting * .76f );
		channel( outer, depth - 1.f, outer, .08f, lead * .62f );
	}
	for ( size_t k = firstIron; k < mesh.vertices.size(); ++k ) {
		auto& v = mesh.vertices[k];
		if ( v.p.w != float( Metal ) )
			continue;
		const float heel = std::clamp( ( eye.z + origin.z - v.p.z ) / eyeRadius, 0.f, 1.f );
		v.uv.w = -4.f - service.deposit * ( .34f + .47f * heel );
		v.n.w = .42f + .21f * heel + .09f * service.deposit;
	}
}
