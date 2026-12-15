// Mason, cm. The small strip bearing each leaf falls away from the
// wall on a common plane. Keep the petiole and the midrib seated on it.
static float siltHeight( float d ) {
	return 1.f - .018f * d;
}

void planeLeaf( V3 bed, V3 out, const Variation& stock, float size, float angle, bool broken,
				bool pressed = false ) {
	const V3 along{ out.y, -out.x, 0 }, up{ 0, 0, 1 };
	const V3 axis = cosf( angle ) * along + sinf( angle ) * out;
	const V3 side = simd_cross( up, axis );
	// The centre of the fold is partway along the central vein. A rip
	// removes a side lobe and can take the top off the terminal point.
	constexpr V2 margin[] = { { 0, -.019f },   { .12f, -.40f }, { .30f, -.27f }, { .59f, -.59f },
							  { .62f, -.38f }, { .57f, -.21f }, { 1, 0 },		 { .60f, .19f },
							  { .73f, .38f },  { .52f, .58f },	{ .31f, .28f },	 { .13f, .40f },
							  { 0, .019f } };
	const V3 hues[]{
		{ .39f, .174f, .031f }, { .174f, .052f, .019f }, { .159f, .144f, .033f }, { .46f, .285f, .062f } };
	const V3 ink = hues[stock.pick( 1, 4 )] * ( .68f + .32f * stock.unit( 2 ) );
	const float lift = .94f + 2.8f * stock.unit( 3 );
	const float turn = stock.pick( 4, 2 ) ? -1.f : 1.f;
	const unsigned loss = broken ? stock.pick( 5, 2 ) : 2;
	const auto base = uint32_t( mesh.vertices.size() );
	auto put = [&]( V2 q, float curl, V3 hue, float finish ) {
		const V3 v = size * ( ( q.x - .39f ) * axis + q.y * side );
		const V3 p = bed + v + up * ( .085f + ( pressed ? .42f : 1.f ) * curl - .018f * simd_dot( v, out ) );
		auto leaf = vertex( origin + p, {}, hue, District );
		leaf.n.w = finish;
		if ( pressed ) {
			leaf.c.xyz *= .74f;
			leaf.n.w += .18f;
			leaf.uv.xy = .01f * leaf.p.xy;
			leaf.uv.w = -1;
		}
		mesh.vertices.push_back( leaf );
	};
	auto facet = [&]( uint32_t a, uint32_t b, uint32_t c ) {
		auto pos = [&]( uint32_t i ) { return V3( mesh.vertices[i].p.xyz ); };
		const V3 n = simd_normalize( simd_cross( pos( b ) - pos( a ), pos( c ) - pos( a ) ) );
		for ( uint32_t i : { a, b, c } )
			mesh.vertices[i].n.xyz += n;
		mesh.indices.insert( mesh.indices.end(), { a, b, c } );
	};
	put( V2{ .39f, 0 }, 0, ink * 1.38f, .49f );
	for ( unsigned i = 0; i < std::size( margin ); ++i ) {
		if ( ( loss == 0 && ( i == 3 || i == 4 ) ) || ( loss == 1 && ( i == 8 || i == 9 ) ) )
			continue;
		V2 q = margin[i];
		if ( broken && i == 6 && stock.pick( 13, 2 ) )
			q.x = .74f;
		const float flank = std::max( turn * q.y, 0.f );
		const float curl = lift * ( 2.65f * flank * flank + .43f * q.y * q.y ) +
						   ( i == 6 ? .12f + .98f * stock.unit( 6 ) : 0.f );
		const V3 rim = ink * ( .49f + .44f * stock.unit( 7, i ) ) + V3{ .21f, .143f, .041f } * flank;
		put( q, curl, rim, flank > .2f ? .39f : .57f );
		const auto last = uint32_t( mesh.vertices.size() - 1 );
		if ( last > base + 1 )
			facet( base, last - 1, last );
	}
	const auto tail = uint32_t( mesh.vertices.size() );
	put( V2{ -.26f, .065f * turn }, .14f, ink * .68f, .57f );
	facet( base, tail - 1, base + 1 );
	facet( base + 1, tail - 1, tail );
	for ( auto i = base; i <= tail; ++i ) {
		auto& normal = mesh.vertices[i].n;
		normal.xyz = simd_normalize( normal.xyz );
	}
}

// A narrow root at the back of the wet margin and one skewed flint at
// its foot. Pale facets take the existing street light without emission.
void wallGrass( V3 foot, V3 out, const Variation& site ) {
	const V3 up{ 0, 0, 1 }, along{ out.y, -out.x, 0 };
	const float hand = site.pick( 1, 2 ) ? 1.f : -1.f;
	const V3 root = foot + along * ( hand * ( 11 + 6 * site.unit( 2 ) ) ) + .75f * out + up * .68f;
	const V3 crown = root + up * ( 6 + 7 * site.unit( 3 ) ) + hand * along * 2.f + out * 3.6f;
	const V3 joint = root + .56f * ( crown - root ) + .75f * out;
	vergeFold( root, joint + .28f * along, joint + .22f * out, joint - .28f * along, crown,
			   { .119f, .198f, .045f }, .67f );
	const V3 low = root + 3.7f * out - 3.5f * hand * along + 3.3f * up;
	const V3 width = .41f * ( along + hand * out );
	vergeFold( root, low - width, low + .30f * up, low + width, root + 8 * out - 6 * hand * along + up * 2,
			   { .153f, .207f, .047f }, .67f );
	// The triangular spray is narrowest above the paired side branches.
	auto flake = [&]( V3 a, V3 b, V3 c, V3 hue, float rough ) {
		const V3 n = simd_normalize( simd_cross( b - a, c - a ) );
		const auto first = uint32_t( mesh.vertices.size() );
		for ( auto p : { a, b, c } ) {
			auto v = vertex( origin + p, n, hue, District );
			v.n.w = rough;
			mesh.vertices.push_back( v );
		}
		mesh.indices.insert( mesh.indices.end(), { first, first + 1, first + 2 } );
	};
	const V3 straw{ .47f, .41f, .231f };
	for ( int j = -1; j <= 1; ++j ) {
		const V3 tip = crown + along * ( 1.4f * j ) + up * ( j ? 1.83f : 3.3f ) + out * .52f;
		const V3 mid = .5f * ( crown + tip ) + out * .17f;
		flake( crown, tip, mid + .48f * along, straw * ( 1.f + .21f * j ), .43f );
	}
	const V3 chip = foot - along * ( hand * 14 ) + out * 28 + up * ( siltHeight( 28 ) + .09f );
	const V3 a = chip - 2 * along, b = chip + along * 2.7f, c = chip + out * 2.8f - up * .05f;
	const V3 point = chip + out + along * .7f + up * ( .73f + .7f * site.unit( 4 ) );
	flake( a, b, point, limestone, .36f );
	flake( b, c, point, ash * .84f, .63f );
	flake( c, a, point, soot, .63f );
}

// The centre is the visible foot of a solid wall. Run is the unobstructed
// length available to the deposit, in cm. Keep the margins clear.
V3 streetPocket( V3 centre, V3 out, float run ) {
	if ( detail > 1 || run < 120 )
		return centre;
	const auto site = placement( City::source.uuid, centre ).part( 0x53494c54 );
	const auto age = environment::Upkeep::existing( site );
	const V3 up{ 0, 0, 1 }, along{ out.y, -out.x, 0 };
	const V3 foot = centre + along * ( ( run - 120 ) * ( site.unit( 1 ) - .5f ) );
	const V3 grit{ .114f, .085f, .046f }, damp{ .045f, .036f, .023f };
	const V3 silt = grit + ( damp - grit ) * age.deposit;
	const unsigned stride = detail == 0 ? 4 : 3;
	const float station[]{ -49 - 9 * site.unit( 2 ), -37 - 4 * site.unit( 3 ), 12 * site.unit( 4 ) - 6,
						   37 + 4 * site.unit( 5 ), 49 + 9 * site.unit( 6 ) };
	for ( unsigned i = 0; i < std::size( station ); ++i ) {
		const bool end = !i || i == 4;
		const auto gritKey = site.part( 10 + i );
		const float x = station[i], reach = ( i == 2 ? 38.f : 31.f ) + 4 * gritKey.unit( 1 );
		const float stain = 1.7f + ( 1.6f + 4.f * age.waterline ) * gritKey.unit( 2 );
		const float d[]{ -1.25f, end ? -.85f : 1.85f, end ? -.48f : reach, end ? -.21f : reach + 6 };
		const V3 tones[]{ silt * .71f, damp, silt * ( 1.08f + .48f * gritKey.unit( 3 ) ), ash * .74f };
		for ( unsigned j = 0; j < stride; ++j ) {
			const float z = !j ? stain : j == 3 ? .13f : siltHeight( d[j] );
			const V3 p = foot + along * x + out * d[j] + up * z;
			const V3 n = simd_normalize( up + ( j == 0 ? 1.6f : j == 1 ? .28f : .018f ) * out );
			auto v = vertex( origin + p, n, tones[j], District );
			v.uv.xy = .01f * v.p.xy;
			v.uv.w = -2;
			v.n.w = .83f;
			const auto b = uint32_t( mesh.vertices.size() );
			mesh.vertices.push_back( v );
			if ( i && j ) {
				const auto a = b - stride - 1;
				mesh.indices.insert( mesh.indices.end(), { a, b - 1, b, a, b, b - stride } );
			}
		}
	}

	const unsigned count = detail ? 1 : age.lost ? 2 : 3;
	const float hand = site.pick( 7, 2 ) ? 1.f : -1.f;
	for ( unsigned i = 0; i < count; ++i ) {
		const auto leaf = site.part( 20 + i );
		const float x = hand * ( i == 0 ? 0.f : i == 1 ? -26.f : 26.f ) + 1.8f * ( leaf.unit( 8 ) - .5f );
		const float d = ( i ? 14.f : 17.f ) + 3 * leaf.unit( 9 );
		const float size = ( i ? 12.f : 16.f ) + 2.1f * leaf.unit( 10 );
		const float angle = ( leaf.pick( 11, 2 ) ? pi : 0.f ) + 1.35f * ( leaf.unit( 12 ) - .5f );
		planeLeaf( foot + along * x + out * d + up * siltHeight( d ), out, leaf, size, angle, i != 0 );
	}
	if ( !detail )
		wallGrass( foot, out, site.part( 30 ) );
	return foot;
}

void edgeWash( V3 foot, V3 out, bool quay, float left = 0, float right = 0 ) {
	if ( detail >= 2 )
		return;
	const auto site = placement( StaticTile::source.uuid, foot ).part( 0x57415348u );
	const environment::wash::Run run{
		&planting::story, { foot, out, quay, left, right }, site, environment::Upkeep::existing( site ) };
	environment::wash::append( mesh, run, !detail,
							   [&]( V3 p, V3 n, V3 c ) { return vertex( origin + p, n, c, District ); } );
}
