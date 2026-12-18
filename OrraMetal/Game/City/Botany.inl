// Part of Mason. Work in parcel cm until the final write. The folded leaf
// has a ridge, shaded underside and two narrowing sections. A torn tip
// divides at the last ridge. Both forms enclose a volume, even edge-on.
void blade( V3 root, V3 tip, V3 across, float halfWidth, float arch, V3 pigment, bool torn = false ) {
	const V3 ray = tip - root;
	const V3 axis = simd_normalize( ray );
	const V3 crest = simd_normalize( simd_cross( axis, across ) );
	const V3 side = simd_cross( crest, axis );
	const uint32_t start = uint32_t( mesh.vertices.size() );
	auto put = [&]( V3 p, V3 n, float light ) {
		Vertex v = vertex( origin + p, n, pigment * light, District );
		v.n.w = .54f;
		mesh.vertices.push_back( v );
	};
	put( root, -axis, .33f );
	auto section = [&]( float t, float width ) {
		V3 middle = root + t * ray + crest * ( 4 * arch * t * ( 1 - t ) );
		V3 normal = simd_normalize( simd_cross( ray + 4 * arch * ( 1 - 2 * t ) * crest, side ) );
		put( middle + side * width, side, .75f + .24f * t );
		put( middle + normal * ( width * .34f ), normal, 1.15f );
		put( middle - side * width, -side, .83f + .12f * t );
		put( middle - normal * ( width * .18f ), -normal, .63f );
	};
	section( .36f, halfWidth * .86f );
	section( .72f, halfWidth );
	if ( torn ) {
		put( tip + side * halfWidth * .62f, axis, .83f );
		put( tip - side * halfWidth * .82f - ray * .099f, axis, .55f );
	} else
		put( tip, axis, .95f );

	auto tri = [&]( int a, int b, int c ) {
		mesh.indices.insert( mesh.indices.end(), { start + a, start + b, start + c } );
	};
	for ( int i = 0; i < 4; i++ ) {
		int a = 1 + i, b = 1 + ( i + 1 ) % 4;
		tri( 0, b, a );
		tri( a, b, b + 4 );
		tri( a, b + 4, a + 4 );
		tri( a + 4, b + 4, torn && ( i == 1 || i == 2 ) ? 10 : 9 );
	}
	if ( torn ) {
		tri( 9, 6, 8 );
		tri( 10, 8, 6 );
	}
}

// Six ascending segments of the cut flower laid on a grave.
void blossom( V3 base, V3 aim, float phase, V3 pigment, bool close ) {
	const V3 axis = simd_normalize( aim );
	const V3 right = simd_normalize( simd_cross( axis, V3{ 1, 0, 0 } ) );
	const V3 up = simd_cross( axis, right );
	for ( int j = 0; j < 6; ++j ) {
		const float a = phase + j * pi / 3;
		const V3 spread = right * cosf( a ) + up * sinf( a );
		const V3 tangent = simd_cross( axis, spread );
		const bool inner = j % 2;
		float height = inner ? 12.f : 9.f;
		float flare = inner ? 7.f : 9.f;
		float halfWidth = inner ? 3.6f : 4.2f;
		const V3 end = base + spread * flare + axis * height;
		blade( base, end, tangent, halfWidth, 2.3f, pigment * ( inner ? .85f : 1.f ) );
		if ( close && !inner ) {
			const V3 pollen = base + axis * 11.f + spread * 1.8f;
			blade( base, pollen, tangent, .54f, .31f, { .56f, .257f, .041f } );
		}
	}
}

// A sprig lies along the grave slab, away from the candle and the aisle.
// The cut end rests on stone. Older offerings curl down toward the slab.
void tribute( V3 slab, float side, uint32_t seed, bool close ) {
	const bool dry = seed & 1;
	const V3 foot = slab + V3{ 35, -68 * side, .6f };
	const V3 head = slab + V3{ 19.f + seed % 17, 9 * side, 12 };
	beam( foot, head, 1.4f, { .078f, .106f, .037f }, District );
	for ( float s : { -1.f, 1.f } ) {
		V3 root = foot + ( .64f + .13f * s ) * ( head - foot );
		blade( root, root + V3{ 14 * s, 15 * side, dry ? -3.f : 6.f }, { -side, s, 0 }, 3, 2.4f,
			   dry ? V3{ .16f, .087f, .043f } : V3{ .045f, .115f, .053f }, dry );
	}
	blossom( head, { .26f, side, dry ? -.12f : .54f }, float( seed % 19 ) * .28f,
			 dry ? V3{ .377f, .211f, .124f } : V3{ .693f, .598f, .514f }, close );
}

#include "Game/City/Flags.inl"
