// One reach in local centimetres. The caller still owns the flat 32 cm
// stone support, the water surface and all of the fixtures and contacts.
void interceptor( bool alongX, float a, float b, float mid, bool close, const auto& at ) {
	auto panel = [&]( V3 p, V3 q, V3 r, V3 s, bool reverse, V3 colour, int mat, float rough ) {
		if ( reverse )
			serviceFace( p, s, r, q, colour, mat, rough );
		else
			serviceFace( p, q, r, s, colour, mat, rough );
	};
	// The old slab has one replacement top, never a film over a street.
	// Retain its buried bottom, sides and both end closures.
	const V3 l = at( a, -240, 0 ), r = at( a, 240, 0 );
	const V3 u = at( b, -240, 0 ), v = at( b, 240, 0 );
	const V3 down{ 0, 0, -32 };
	panel( l + down, r + down, v + down, u + down, !alongX, slate, Paving, .64f );
	panel( l + down, u + down, u, l, !alongX, slate, Paving, .64f );
	panel( v + down, r + down, r, v, !alongX, slate, Paving, .64f );
	panel( r + down, l + down, l, r, !alongX, slate, Paving, .64f );
	panel( u + down, v + down, v, u, !alongX, slate, Paving, .64f );
	panel( at( a, -66.5f, 0 ), at( b, -66.5f, 0 ), at( b, 66.5f, 0 ), at( a, 66.5f, 0 ), !alongX,
		   V3{ .033f, .045f, .052f }, Paving, .249f );

	for ( float side : { -1.f, 1.f } ) {
		const bool reverse = alongX != ( side > 0 );
		auto p = [&]( float t, float out, float z ) { return at( t, side * out, z ); };
		const auto bench = environment::Bench::at( origin, alongX, a, b, mid, side );
		const auto& bank = bench.bank();
		// Saturated trough, a rubbed walk and a dirty wall foot. Adjacent
		// strips reuse exact edge vertices. The entire tread stays at z=0.
		const int bays = int( std::lround( ( b - a ) / 1200.f ) );
		struct BenchPoint {
			V3 point, tone;
			float rough;
		};
		auto walk = [&]( int i, int edge ) -> BenchPoint {
			const bool end = i == 0 || i == bays;
			const float t = i == bays ? b : a + ( b - a ) * i / bays;
			const float wet = end ? .5f : bank.unit( 0x11, i );
			const float track = end ? .5f : bank.unit( 0x12, i );
			switch ( edge ) {
				case 0:
					return { p( t, 66.5f, 0 ), V3{ .022f, .031f, .037f }, .185f };
				case 1:
					return { p( t, 81 + wet * 34, 0 ), slate * ( .87f - .31f * wet ), .42f - .16f * wet };
				case 2:
					return { p( t, 141 + track * 37, 0 ), slate * ( 1.18f + .27f * track ), .49f };
				default:
					return { p( t, 240, 0 ), V3{ .029f, .024f, .021f }, .73f };
			}
		};
		for ( int i = 0; i < bays; ++i )
			for ( int edge = 0; edge < 3; ++edge ) {
				const BenchPoint x = walk( i, edge ), y = walk( i + 1, edge );
				const BenchPoint z = walk( i + 1, edge + 1 ), w = walk( i, edge + 1 );
				const size_t first = mesh.vertices.size();
				panel( x.point, y.point, z.point, w.point, reverse, x.tone, Paving, x.rough );
				const BenchPoint strip[] = { x, reverse ? w : y, z, reverse ? y : w };
				for ( int k = 0; k < 4; ++k ) {
					Vertex& out = mesh.vertices[first + k];
					out.c.xyz = strip[k].tone;
					out.n.w = strip[k].rough;
				}
			}

		// A raked water-facing arris, surviving glaze and a scoured heel.
		// The two tips are fixed across pages. A broken joint widens the
		// exposed shoulder and locally lowers its lip inside the old kerb.
		// Hydraulic section and visible rim agree at both inhabited distances.
		const int stones = bench.stones(), cuts = stones;
		auto section = [&]( int i ) {
			auto result = bench.section( i );
			for ( auto& q : result )
				q = p( q.x, q.y, q.z );
			return result;
		};
		const V3 fired = bank.pick( 0x16, 3 ) == 0 ? V3{ .118f, .142f, .15f } : V3{ .137f, .116f, .091f };
		const int mend = int( bank.pick( 0x17, uint32_t( stones + 4 ) ) );
		auto left = section( 0 );
		for ( int i = 0; i < cuts; ++i ) {
			const auto right = section( i + 1 );
			const bool renewed = close && i == mend;
			const V3 top = renewed ? V3{ .199f, .205f, .184f } : fired * ( .72f + .47f * bank.unit( 0x18, i ) );
			// A chip changes the facet normal at just one end. Keep the
			// crease across the lip but carry the twist down its length.
			auto course = [&]( int k, V3 tint, float rough ) {
				const size_t first = mesh.vertices.size();
				panel( left[k], right[k], right[k + 1], left[k + 1], reverse, tint, District, rough );
				if ( reverse )
					surveyed.face( mesh, first, left[k], left[k + 1], right[k + 1], right[k] );
				else
					surveyed.face( mesh, first, left[k], right[k], right[k + 1], left[k + 1] );
				const V3 axis = alongX ? V3{ side, 0, 0 } : V3{ 0, -side, 0 };
				const V3 n = simd_normalize( simd_cross( axis, left[k + 1] - left[k] ) );
				const V3 m = simd_normalize( simd_cross( axis, right[k + 1] - right[k] ) );
				mesh.vertices[first].n.xyz = n;
				mesh.vertices[first + 1].n.xyz = reverse ? n : m;
				mesh.vertices[first + 2].n.xyz = m;
				mesh.vertices[first + 3].n.xyz = reverse ? m : n;
			};
			course( 0, top * .47f, .194f );
			course( 1, top, renewed ? .433f : .289f );
			course( 2, top * .58f, .556f );
			left = right;
		}
		const auto tip = section( a > 0 ? 0 : cuts );
		panel( tip[0], tip[1], tip[2], tip[3], reverse != ( a == 0 ), fired * .55f, District, .613f );

		// Leave the stair mouth clear. The existing lamp pockets and their
		// stays remain intact. No lateral main existed at middle distance.
		if ( !close || ( alongX && side < 0 && a == 0 ) )
			continue;
		const auto run = placement( StaticTile::source.uuid, p( a, 215, 147 ) ).part( 0x732 );
		const V3 enamel = run.pick( 0x21, 3 ) == 0 ? V3{ .09f, .073f, .052f } : zinc;
		const float history = run.unit( 0x22 );
		constexpr float h = .8660254f;
		constexpr V2 rim[] = { { 1, 0 }, { .5f, h }, { -.5f, h }, { -1, 0 }, { -.5f, -h }, { .5f, -h } };
		auto ironAt = [&]( float t, int j, float radius ) {
			const V2 d = rim[j % 6] * radius;
			return p( t, 215 + d.x, 147 + d.y );
		};
		auto shell = [&]( float t, float radius, float end, float outer, V3 colour, float rough, float age,
						  bool tube ) {
			for ( int j = 0; j < 6; ++j ) {
				const size_t first = mesh.vertices.size();
				panel( ironAt( t, j, radius ), ironAt( t, j + 1, radius ), ironAt( end, j + 1, outer ),
					   ironAt( end, j, outer ), reverse, colour, Metal, rough );
				for ( int k = 0; k < 4; ++k ) {
					Vertex& out = mesh.vertices[first + k];
					out.uv.w = -4.f - age;
					if ( tube ) {
						const int next = k == 2 || k == ( reverse ? 3 : 1 );
						const V2 n = rim[( j + next ) % 6];
						out.n.xyz = alongX ? V3{ 0, side * n.x, n.y } : V3{ side * n.x, 0, n.y };
					}
				}
			}
		};
		// A cast bell between service take-offs. Its heels cut 5 mm
		// into the tube. A replacement carries a cleaner caulking seam.
		shell( a, 6, b, 6, enamel, .358f, history, true );
		int joint = 0;
		for ( float lamp = a + 313; lamp < b; lamp += 525, ++joint ) {
			const float t = lamp - 262.5f + 12.f * ( run.unit( 0x23, joint ) - .5f );
			const bool fresh = run.pick( 0x24, 6, joint ) == 0;
			const float age = fresh ? .06f : .58f + .39f * run.unit( 0x25, joint );
			const V3 caulk = fresh ? V3{ .24f, .213f, .161f } : V3{ .085f, .075f, .061f };
			shell( t - 8, 5.5f, t + 3, 7.875f, fresh ? zinc : iron, fresh ? .327f : .58f, age, false );
			shell( t + 3, 7.875f, t + 4, 5.5f, caulk, .273f, age, false );
		}
		// At a shared page edge continuous mains have no duplicate lids.
		auto stop = [&]( float t, bool start ) {
			for ( int j : { 0, 3 } )
				panel( ironAt( t, j, 6 ), ironAt( t, j + 1, 6 ), ironAt( t, j + 2, 6 ), ironAt( t, j + 3, 6 ),
					   reverse != start, iron, Metal, .482f );
		};
		stop( a > 0 ? a : b, a > 0 );
		if ( alongX && side < 0 )
			stop( b, false );
	}
}

// A disused side inlet in a complete bay on the way to the crossing.
// Cut one blind pocket into the existing 20 cm wall. Both distances
// preserve its full back, sill, spring, vertical bars and axial depth.
void inletWall( bool alongX, float first, float last, float bay, bool close, const auto& at ) {
	const auto history = placement( StaticTile::source.uuid, at( bay, -240, 0 ) ).part( 0x741u );
	const float centre = bay + 44.f * ( history.unit( 1 ) - .5f );
	const float lo = alongX ? centre - last : first - centre;
	const float hi = alongX ? centre - first : last - centre;
	auto p = [&]( float x, float depth, float z ) {
		return at( centre + ( alongX ? -x : x ), -240 - depth, z );
	};
	const V3 up{ 0, 0, 164 };
	const V3 l = p( lo, 0, 0 ), r = p( hi, 0, 0 ), a = p( lo, 20, 0 ), b = p( hi, 20, 0 );
	face( a, l, l + up, a + up, soot, Brick );
	face( r, b, b + up, r + up, soot, Brick );
	face( b, a, a + up, b + up, soot, Brick );
	face( l, a, b, r, soot, Brick );
	face( l + up, r + up, b + up, a + up, soot, Brick );
	constexpr float sill = 6, spring = 59;
	auto front = [&]( float x, float y, float h ) {
		face( p( x, 0, 0 ), p( y, 0, 0 ), p( y, 0, h ), p( x, 0, h ), soot, Brick );
	};
	front( lo, -60, 164 );
	front( -60, 60, sill );
	front( 60, hi, 164 );

	// Three concentric profiles. The masonry reaches the arris and
	// returns 21 cm to a bricked-up branch behind the recessed screen.
	const int cuts = close ? 8 : 4;
	auto edge = [&]( int j, float w, float d, float z ) {
		if ( j <= 1 )
			return p( j ? w : -w, d, z );
		if ( j == 2 || j == cuts + 2 )
			return p( j == 2 ? w : -w, d, spring );
		const float t = ( j - 2 ) * pi / cuts;
		return p( w * cosf( t ), d, spring + .72f * w * sinf( t ) );
	};
	const V3 seat = p( 0, 17, spring );
	const V3 fired = history.pick( 2, 3 ) ? V3{ .141f, .08f, .051f } : V3{ .086f, .102f, .114f };
	for ( int j = 0; j < cuts + 3; ++j ) {
		const int k = ( j + 1 ) % ( cuts + 3 );
		const V3 a = edge( j, 60, 0, sill ), b = edge( k, 60, 0, sill );
		const V3 c = edge( j, 42, -4, 17 ), d = edge( k, 42, -4, 17 );
		const V3 e = edge( j, 42, 17, 17 ), f = edge( k, 42, 17, 17 );
		if ( j >= 2 && j < cuts + 2 ) {
			V3 topA = a, topB = b;
			topA.z = topB.z = lower + 164;
			face( b, a, topA, topB, soot, Brick );
		}
		const float stain = .69f + .44f * history.unit( 3, j );
		serviceFace( a, b, d, c, j ? fired * stain : ash * .65f, Stone, j ? .604f : .225f );
		serviceFace( c, d, f, e, j ? fired * .48f : slate * .67f, Stone, j ? .514f : .218f );
		face( seat, e, f, seat, soot * .71f, Brick );
	}

	// Embedded triangular bars. A replacement has lost less paint.
	// The lower section of the bent member has a heavier oxide scale.
	const int repair = int( history.pick( 4, 6 ) );
	for ( int i = 0; i < 3; ++i ) {
		const bool fresh = repair == i;
		const float offset = ( i - 1 ) * 22.f;
		const float bend = fresh ? 0.f : 6.f * ( history.unit( 5, i ) - .5f );
		auto bar = [&]( float z, float shift, float next, float end ) {
			const bool wet = close && z < 20 && !fresh;
			const float age = fresh ? .12f : ( wet ? .92f : .55f );
			const V3 tint = fresh ? zinc : ( wet ? V3{ .106f, .044f, .023f } : iron );
			auto point = [&]( int j, float h, float u ) {
				return p( offset + u + ( j - 1 ) * 2.6f, j == 1 ? 4.f : 10.f, h );
			};
			const size_t start = mesh.vertices.size();
			for ( int j = 0; j < 3; ++j ) {
				const int k = ( j + 1 ) % 3;
				serviceFace( point( j, z, shift ), point( k, z, shift ), point( k, next, end ),
							 point( j, next, end ), tint, Metal, wet ? .633f : .417f );
			}
			for ( auto k = start; k < mesh.vertices.size(); ++k )
				mesh.vertices[k].uv.w = -4.f - age;
		};
		if ( close ) {
			bar( 16, 0, 37, bend );
			bar( 37, bend, 92, 0 );
		} else
			bar( 16, 0, 92, 0 );
	}
}

// Continuous radial joints replace the intersecting ends of box beams.
// Stop the unsupported leg above the opening to the stair. At street
// distance the end rib on each reach dies directly into the barrel.
void collectorRib( bool alongX, float x, bool close, bool door, const auto& curve ) {
	const auto stone = placement( StaticTile::source.uuid, curve( x, 6, 240 ) ).part( 0x742u );
	const int stop = door ? 11 : 12;
	const int patch = int( stone.pick( 1, 19 ) );
	const V3 base = stone.pick( 2, 3 ) ? ash : V3{ .146f, .111f, .085f };
	auto section = [&]( int j ) -> std::array<V3, 4> {
		const float shoulder = !close && ( j == 0 || j == 12 ) ? 240.25f : 224.f;
		const float heel = j == patch ? 5.f : 8.f;
		return { curve( x - 11, j, 241 ), curve( x - heel, j, shoulder ), curve( x + 8, j, shoulder ),
				 curve( x + 11, j, 241 ) };
	};
	auto a = section( 0 );
	for ( int j = 0; j < stop; ++j ) {
		const auto b = section( j + 1 );
		const V3 tone = j == patch ? limestone * .78f : base * ( .71f + .34f * stone.unit( 3, j ) );
		for ( int i = 0; i < 3; ++i ) {
			const V3 colour = i == 1 ? tone * .66f : tone;
			const float rough = i == 1 ? .493f : .687f;
			if ( alongX )
				serviceFace( a[i], a[i + 1], b[i + 1], b[i], colour, Stone, rough );
			else
				serviceFace( a[i], b[i], b[i + 1], a[i + 1], colour, Stone, rough );
		}
		a = b;
	}
	if ( door )
		face( a[0], a[1], a[2], a[3], base * .72f, Stone );
}

// Five belts remain inside the original 26 by 20 cm contact, except
// for the hidden heels which bed into the wall behind the 1 cm gap.
void collectorPier( bool alongX, float x, float side, const auto& at ) {
	const auto cut = placement( StaticTile::source.uuid, at( x, side * 229, 0 ) ).part( 0x743u );
	const float sign = alongX ? side : -side;
	const float wet = 13 + cut.pick( 1, 11 );
	const V3 body = ash * ( .78f + .28f * cut.unit( 2 ) );
	auto bed = [&]( float h, float width, float radius ) -> std::array<V3, 4> {
		auto p = [&]( float t, float r ) { return at( x + sign * t, side * r, h ); };
		// End flush at the spring so the cap never overlaps the wall top.
		const float heel = h == 164 ? 240.f : 241.f;
		return { p( -width, heel ), p( -width, radius ), p( width, radius ), p( width, heel ) };
	};
	auto a = bed( 0, 13, 219 );
	auto band = [&]( float h, float width, float r, V3 colour, float rough ) {
		const auto b = bed( h, width, r );
		for ( int j = 0; j < 3; ++j )
			serviceFace( a[j], a[j + 1], b[j + 1], b[j], j == 1 ? colour : colour * .78f, Stone, rough );
		a = b;
	};
	band( wet, 13, 219, slate * .63f, .241f );
	band( wet + 7, 10, 222, body * .79f, .373f );
	band( 118, 10, 222, body, .667f );
	band( 133, 13, 219, ash * 1.06f, .566f );
	band( 164, 13, 219, body * .75f, .649f );
	face( a[0], a[1], a[2], a[3], body, Stone );
}
