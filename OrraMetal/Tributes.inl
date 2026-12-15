// Mason. Local x follows the rail, y rises, z comes towards the passer-by.
// Cant a suspended piece so the lower edge clears the projecting panels.
struct Tribute {
	Mason& shop;
	V3 centre, u, up, out;
	Variation order;
	bool close;
	static constexpr V3 front{ 0, 0, 1 };
	static constexpr V3 bay{ .056f, .145f, .062f }, straw{ .187f, .122f, .051f };
	static constexpr V3 chalk{ .83f, .731f, .55f }, wine{ .255f, .041f, .074f };

	Tribute( Mason& m, V3 root, V3 normal, float angle, V3 fastening )
		: shop( m ), centre( root ), u{ -normal.y, normal.x, 0 },
		  up( front * cosf( angle ) - normal * sinf( angle ) ),
		  out( normal * cosf( angle ) + front * sinf( angle ) ),
		  order( m.placement( City::source.uuid, fastening ).part( 0x53484541u ) ), close( m.detail == 0 ) {}

	V3 turn( V3 p ) const { return u * p.x + up * p.y + out * p.z; }
	V3 at( V3 p ) const { return centre + turn( p ); }
	uint32_t point( V3 p, V3 normal, V3 dye, float rough ) const {
		auto v = vertex( shop.origin + at( p ), simd_normalize( turn( normal ) ), dye, District );
		v.n.w = rough;
		const auto i = uint32_t( shop.mesh.vertices.size() );
		shop.mesh.vertices.push_back( v );
		return i;
	}
	void tri( uint32_t a, uint32_t b, uint32_t c ) const {
		shop.mesh.indices.insert( shop.mesh.indices.end(), { a, b, c } );
	}
	void join( uint32_t a, uint32_t b, unsigned sides ) const {
		for ( unsigned j = 0; j < sides; ++j ) {
			const unsigned k = ( j + 1 ) % sides;
			tri( a + j, a + k, b + k );
			tri( a + j, b + k, b + j );
		}
	}
	// The hook enters a post at one end and passes through the packed
	// moss at the other. Keep the bronze return over the actual ridge.
	void hang( V3 fastening, V3 eye, float radius ) const {
		const V3 lip = eye + ( radius + .8f ) * front;
		shop.beam( fastening, at( lip ), 2.9f, iron, Metal );
		shop.beam( at( lip ), at( lip + V3{ 0, -4.5f, -.85f } ), 2.2f, copper, Metal );
	}
	// Each moss section has a fixed outer seam. Both levels keep its
	// crown vertex exactly, even where a lost sprig exposes the binding.
	uint32_t binding( V3 heart, V3 side, float radius, const Variation& v ) const {
		const auto first = uint32_t( shop.mesh.vertices.size() );
		const unsigned sides = close ? 4 : 3;
		for ( unsigned j = 0; j < sides; ++j ) {
			const float a = 2 * pi * j / sides;
			const V3 n = cosf( a ) * front + sinf( a ) * side;
			const V3 tint = bay + ( straw - bay ) * ( .18f + .7f * v.unit( 3, j ) );
			point( heart + n * radius, n, tint * ( j ? .42f : .82f ), .81f );
		}
		return first;
	}
	void leaf( V3 p, V3 dir, const Variation& v, bool dry ) const {
		const V3 a = simd_normalize( dir ), b = simd_cross( front, a );
		const float len = 12 + 7 * v.unit( 1 ), width = 2.4f + v.unit( 2 ) * 1.7f;
		const float curl = .75f + 2.45f * v.unit( 3 );
		const V3 tint = ( dry ? straw : bay ) * ( .76f + .62f * v.unit( 4 ) );
		const auto centre = point( p + a * ( .53f * len ) + front * 3.9f, front, tint * 1.36f, .46f );
		point( p, front - .46f * a, tint * .38f, .46f );
		point( p + a * ( .36f * len ) - b * width + front * 1.4f, front - .72f * b, tint, .46f );
		if ( close )
			point( p + a * ( .71f * len ) - b * ( .69f * width ) + front * curl, front - .75f * b, tint * .79f,
				   .46f );
		point( p + a * len + front * curl + b * ( v.unit( 5 ) - .5f ), front + a * .68f,
			   dry ? straw * 1.7f : tint * 1.13f, .46f );
		if ( close )
			point( p + a * ( .68f * len ) + b * ( .72f * width ) + front * 1.1f, front + .78f * b, tint * 1.14f,
				   .46f );
		point( p + a * ( .38f * len ) + b * width + front * 1.9f, front + .77f * b, tint * .84f, .46f );
		const unsigned n = close ? 6 : 4;
		for ( unsigned j = 0; j < n; ++j )
			tri( centre, centre + 1 + j, centre + 1 + ( j + 1 ) % n );
	}
	// A dried flower has a closed, fluted calyx and a raised ochre heart.
	// Tilt individual heads, including their bases, into the current spray.
	void bloom( V3 seat, V3 lean, const Variation& v, bool faded ) const {
		const V3 axis = simd_normalize( front + lean * ( .4f + .46f * v.unit( 1 ) ) );
		const V3 a = simd_normalize( simd_cross( axis, front ) ), b = simd_cross( axis, a );
		const float size = 4.9f + 2.3f * v.unit( 2 );
		const V3 pale = faded ? V3{ .49f, .31f, .18f } : chalk;
		const V3 tint = pale * ( .82f + .22f * v.unit( 3 ) );
		const float start = v.unit( 4 ) * 2 * pi;
		auto cup = [&]( V3 base, float width, float lift, unsigned n, V3 colour, float rough ) {
			const auto first = point( base, -axis, colour * .37f, rough );
			point( base + axis * lift, axis, colour * .72f, rough );
			for ( unsigned i = 0; i < n; ++i ) {
				const float t = start + 2 * pi * ( i + .24f * v.unit( 8, i ) ) / n;
				const V3 ray = a * cosf( t ) + b * sinf( t );
				const float r = ( i & 1 ? .62f : .9f ) + .1f * v.unit( 9, i );
				const V3 p = base + width * r * ray + axis * ( lift * ( i & 1 ? .68f : 1.17f ) );
				point( p, ray + axis * .7f, colour * ( .76f + .38f * v.unit( 10, i ) ), rough );
				const auto j = first + 2 + i, k = first + 2 + ( i + 1 ) % n;
				tri( first, k, j );
				tri( first + 1, j, k );
			}
		};
		cup( seat, size, 5.6f, close ? 10 : 8, tint, .51f );
		if ( close )
			cup( seat + axis * 4.8f, size * .37f, 2.7f, 5, V3{ .495f, .246f, .066f }, .73f );
	}

	// Roll a strip back on itself at the ear and bend each trailing
	// length separately. The lighter ridge persists into the torn hem.
	void knot( V3 root, bool spent ) const {
		const V3 silk = spent ? V3{ .09f, .053f, .076f } : wine;
		auto pleat = [&]( V3 a, V3 b, V3 c, V3 d, V3 dye ) {
			auto panel = [&]( V3 x, V3 y, V3 z ) {
				V3 n = simd_normalize( simd_cross( y - x, z - x ) );
				if ( n.z < 0 ) {
					std::swap( y, z );
					n = -n;
				}
				const auto i = point( x, n, dye, .49f );
				point( y, n, dye, .49f );
				point( z, n, dye * .82f, .49f );
				tri( i, i + 1, i + 2 );
			};
			panel( a, b, c );
			panel( a, c, d );
		};
		for ( int i = 0; i < 2; ++i ) {
			const float side = i ? -1.f : 1.f;
			auto p = [&]( float x, float y, float z ) { return root + V3{ x * side, y, z }; };
			const auto v = order.part( 950 + i );
			const float length = 12 + 7 * v.unit( 1 ), lift = ( i ? 3.f : 7.f ) + 4 * v.unit( 2 );
			const V3 ears[]{ p( 0, 0, 2 ), p( length * .64f, lift, 6 ), p( length, lift + 1, 4.7f ),
							 p( length * .87f, lift - 1, .7f ), p( 0, 0, .2f ) };
			auto strip = [&]( const V3* path, V3 direction, bool tail ) {
				constexpr float widths[]{ 2.4f, 5.1f, 6.2f, 4.7f, 2.6f };
				for ( int j = 0; j < 4; ++j ) {
					const V3 a = path[j], b = path[j + 1];
					const V3 w = direction * widths[j], z = direction * widths[j + 1];
					const V3 end = j == 3 && tail ? V3{ 0, -5, -.4f } : V3{};
					const V3 tone = silk * ( .69f + .48f * v.unit( 3 + tail, j ) );
					const V3 ridge = front * 1.26f;
					pleat( a - w, a + ridge, b + ridge, b - z + end, tone );
					pleat( a + ridge, a + w, b + z + .51f * end, b + ridge, tone * 1.35f );
				}
			};
			strip( ears, V3{ -.1f, side, .12f }, false );
			if ( spent && i )
				continue;
			const float reach = 24 + 12 * v.unit( 6 ) - ( i ? 7.f : 0.f );
			const V3 ribbon[]{ p( 0, 0, 1 ), p( 6, -.26f * reach, 3 ), p( 7, -.55f * reach, 4 ),
							   p( 12, -.76f * reach, 3.3f ), p( 13, -reach, 1 ) };
			strip( ribbon, V3{ side, .16f, .03f }, true );
		}
		const auto start = point( root - front, -front, silk * .58f, .49f );
		point( root + 5.4f * front, front, silk * 1.46f, .49f );
		for ( unsigned i = 0; i < 6; ++i ) {
			const float a = i * pi / 3;
			const V3 n{ cosf( a ), sinf( a ), 0 };
			point( root + 5 * n + 3 * front, n, silk * ( i & 1 ? .81f : 1.23f ), .49f );
			const auto j = start + 2 + i, k = start + 2 + ( i + 1 ) % 6;
			tri( start, k, j );
			tri( start + 1, j, k );
		}
	}

	void wreath( V3 fastening, float radius, bool spent ) const {
		constexpr unsigned count = 24;
		const unsigned shift = 1 + order.pick( 10, 3 );
		const unsigned bow = spent ? 14 : 10;
		const unsigned worn = spent ? 4 + order.pick( 11, 2 ) : 17 + order.pick( 11, 3 );
		uint32_t first = 0, prior = 0;
		for ( unsigned i = 0; i < count; ++i ) {
			const auto v = order.part( 100 + i );
			const float a = .5f * pi + 2 * pi * i / count;
			const V3 radial{ cosf( a ), sinf( a ), 0 }, tangent{ -sinf( a ), cosf( a ), 0 };
			V3 core = radial * ( radius + ( i ? 1.8f * v.unit( 1 ) - .9f : 0.f ) );
			core.x *= spent ? .84f : .94f;
			const float thickness = 4.4f + 1.4f * v.unit( 2 );
			const V3 seat = core + thickness * front;
			const auto seam = binding( core, radial, thickness, v );
			if ( i )
				join( prior, seam, close ? 4 : 3 );
			else {
				first = seam;
				hang( fastening, core, thickness );
			}
			prior = seam;
			if ( i == bow )
				knot( seat, spent );
			if ( i == worn || ( spent && i == worn + 1 ) )
				continue;
			const float s = i & 1 ? -.45f : 1.f;
			const V3 forward = spent ? -tangent : tangent;
			leaf( seat, forward + radial * ( s * ( .62f + .58f * v.unit( 5 ) ) ), v.part( 21 ), i + 1 == worn );
			if ( close && !( i & 1 ) )
				leaf( seat, forward * .28f - radial, v.part( 22 ), i == worn + 2 );
			// Two unequal drifts. The missing stems leave their own gap.
			const unsigned n = ( i + shift + ( spent ? 13 : 0 ) ) % count;
			if ( n < 5 || n == 7 || n == 13 || n == 14 || n == 16 )
				bloom( seat, radial * ( i & 1 ? -.7f : .85f ) + tangent * .38f, v.part( 23 ),
					   i == worn + 2 || n == 16 );
		}
		join( prior, first, close ? 4 : 3 );
	}

	void spray( V3 fastening ) const {
		const unsigned sides = close ? 4 : 3;
		const float lean = 29 + 8 * order.unit( 2 );
		const unsigned gone = 7 + order.pick( 3, 3 );
		uint32_t prior = 0;
		for ( unsigned i = 0; i <= 12; ++i ) {
			const float t = float( i ) / 12;
			const auto v = order.part( 200 + i );
			const V3 centre{ t * lean + 8 * sinf( pi * t ), -63 * t, 2 * t };
			const V3 line = simd_normalize( V3{ lean + 8 * pi * cosf( pi * t ), -63, 0 } );
			const V3 across{ line.y, -line.x, 0 };
			const float width = 2.3f + 2.2f * sinf( t * pi );
			const auto seam = binding( centre, across, width, v );
			if ( i )
				join( prior, seam, sides );
			else
				hang( fastening, centre, width );
			prior = seam;
			if ( !i || i == 12 ) {
				const auto cap = point( centre, i ? line : -line, straw * .54f, .81f );
				for ( unsigned j = 0; j < sides; ++j ) {
					const auto a = seam + j, b = seam + ( j + 1 ) % sides;
					tri( cap, i ? a : b, i ? b : a );
				}
			}
			const V3 seat = centre + width * front;
			if ( i == 1 )
				knot( seat, false );
			if ( i < 2 || i == gone )
				continue;
			const V3 side = i & 1 ? across : -across;
			leaf( seat, line + side * ( .53f + v.unit( 1 ) ), v.part( 4 ), i >= 11 );
			if ( close )
				leaf( seat, line - side * .93f, v.part( 5 ), i == gone + 1 );
			if ( i > 10 || i == 3 || i == 8 )
				continue;
			const V3 bud = seat + side * ( 5 + v.unit( 2 ) * 7 ) + line * 3 + front * 2;
			shop.beam( at( seat ), at( bud ), 1.52f, bay * .68f, District );
			bloom( bud, side * .72f + .42f * line, v.part( 6 ), i == 10 );
		}
	}
};

void memorialOfferings() {
	const V3 south{ 0, -1, 0 }, west{ -1, 0, 0 };
	// Attach inside the full-height newels at the ends of four bays.
	const V3 left{ 760, 549, 146 }, right{ 1264, 549, 146 };
	Tribute( *this, V3{ 760, 515, 108 }, south, .31f, left ).wreath( left, 33.f, false );
	Tribute( *this, V3{ 1264, 530, 138 }, south, .32f, right ).spray( right );
	// The earlier west-facing pair passed through both stone shafts.
	// Keep one hoop in front of the lit shaft, under its metal lamp arm.
	const V3 cleat{ 2549, -551, 157 };
	Tribute( *this, V3{ 2532, -551, 122 }, west, 0.f, cleat ).wreath( cleat, 28.f, true );

	// Condolence cards hang from a short binding on the lower iron band.
	// Keep a black border, one turned corner and a darkened paper stock.
	for ( float x : { 646.f, 949.f, 972.f, 1148.f } ) {
		const V3 eye{ x, 549, 110 };
		const auto stock = placement( City::source.uuid, eye ).part( 0x43415244u );
		const float theta = stock.unit( 1 ) * .53f - .265f;
		const V3 across{ cosf( theta ), 0, sinf( theta ) }, drop{ sinf( theta ), 0, -cosf( theta ) };
		const float w = 5.2f + stock.unit( 2 ) * 2, h = 10 + 4 * stock.unit( 3 );
		const V3 top = eye + V3{ 0, -13, -4 - 4 * stock.unit( 4 ) };
		beam( eye, top, 1.16f, copper * .71f, Metal );
		auto p = [&]( float a, float b, float d ) {
			return top + across * a + b * drop + south * ( d + .16f * b );
		};
		face( p( -w, 0, 0 ), p( -w, h, 0 ), p( w, h, 0 ), p( w, 0, 0 ), soot * .48f, District );
		const V3 rag = V3{ .55f, .44f, .30f } * ( .63f + .36f * stock.unit( 5 ) );
		const float k = w - .8f;
		face( p( -k, .9f, .17f ), p( -k, h - .9f, .17f ), p( k, h - .9f, .17f ), p( k, .9f, .17f ), rag,
			  District );
		if ( detail )
			continue;
		const auto a = p( k - 5, h - .9f, .2f ), b = p( k, h - 5, .2f );
		face( a, b, p( k - 4.9f, h - 4, 1.5f ), a, rag * .67f, District );
	}
}
