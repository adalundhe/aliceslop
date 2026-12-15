// The two semicircular castings trap a leaded light. The centre stays
// open above the sill. Dimensions in cm, with the arch normal along X.
void fanlight( V3 hub ) {
	constexpr int sectors = 32;
	constexpr float clear = 29, eye = 39, pane = 433, depth = .45f;
	constexpr float rim = 458;
	const V3 axis{ 1, 0, 0 };
	auto point = [&]( int i, float r ) {
		const float a = i * pi / sectors;
		if ( i == 0 || i == sectors )
			return hub + V3{ 0, i ? -r : r, 0 };
		return hub + V3{ 0, r * cosf( a ), r * sinf( a ) };
	};
	for ( int i = 0; i < sectors; ++i ) {
		const V3 ruby{ .43f, .042f, .055f };
		const V3 hue = i % 4 == 1 ? teal : i % 4 == 3 ? ruby : gold;
		// Two reveals can be seen from the street. Carry each rebate
		// through the frame, including its thickness at the open eye.
		auto casting = [&]( float lo, float hi, float half, V3 tint ) {
			const V3 d = axis * half;
			const auto a = point( i, lo ), b = point( i, hi );
			const auto c = point( i + 1, hi ), e = point( i + 1, lo );
			face( a + d, b + d, c + d, e + d, tint, Metal );
			face( a - d, e - d, c - d, b - d, tint, Metal );
			face( a - d, a + d, e + d, e - d, iron, Metal );
			face( b + d, b - d, c - d, c + d, iron, Metal );
		};
		casting( clear, 43, 7, copper );
		casting( 426, rim, 9, i % 4 ? zinc : copper );
		// Inset lozenges share their edges with the coloured pieces.
		// Separate the two skins so opposing normals never share depth.
		for ( float sign : { -1.f, 1.f } ) {
			const int j = sign > 0 ? i : i + 1, k = sign > 0 ? i + 1 : i;
			auto p = [&]( int t, float radius ) { return point( t, radius ) + axis * ( sign * depth ); };
			const V3 a = p( j, 265 ), b = p( j, 412 ), c = p( k, 412 ), d = p( k, 265 );
			face( p( j, eye ), a, d, p( k, eye ), hue, Glass, .85f );
			face( b, p( j, pane ), p( k, pane ), c, hue, Glass, .85f );
			const V3 l = .5f * ( a + b ), r = .5f * ( c + d );
			const V3 head = .5f * ( b + c ), foot = .5f * ( a + d );
			face( a, l, foot, a, hue * .72f, Glass, .64f );
			face( b, head, l, b, hue * .72f, Glass, .64f );
			face( c, r, head, c, hue * .72f, Glass, .64f );
			face( d, foot, r, d, hue * .72f, Glass, .64f );
			face( foot, l, head, r, i % 2 ? gold : teal, Glass, .92f );
		}
		beam( point( i, eye ), point( i, pane ), i % 4 == 0 ? 10 : 5, zinc );
		for ( float r : { 52.f, 265.f, 412.f, 439.f } )
			beam( point( i, r ), point( i + 1, r ), r == 439 ? 21 : 8, r == 439 ? copper : iron );
	}

	// Thin transverse glass contacts admit light and stop oblique drops.
	// Each band uses the larger half-width of its two chords. At the
	// shoulder the furthest corner is <= 433 sqrt(1 + sin(pi/32)) < 458.
	auto band = [&]( float lo, float hi, float outside, float inside = 0.f ) {
		const V3 centre = hub + V3{ 0, 0, .5f * ( lo + hi ) };
		if ( !inside ) {
			boundary( centre, { 2 * depth, 2 * outside, hi - lo }, Glass );
			return;
		}
		for ( float sign : { -1.f, 1.f } )
			boundary( centre + V3{ 0, sign * .5f * ( inside + outside ), 0 },
					  { 2 * depth, outside - inside, hi - lo }, Glass );
	};
	// Two steps around each half of the eye. Their corners fall inside
	// its bronze ring since 29 sqrt(1 + sin(pi/4)) < 39.
	const float knee = clear * std::sqrt( .5f );
	band( 0, knee, pane, clear );
	band( knee, clear, pane, knee );
	float lo = clear;
	for ( int i = 0; i < sectors / 2; ++i ) {
		const float hi = point( i + 1, pane ).z - hub.z;
		band( lo, hi, point( i, pane ).y - hub.y );
		lo = hi;
	}
	contactBox( hub + V3{ 1, 0, -1 }, { 22, 871, 16 }, copper, Metal );
}
