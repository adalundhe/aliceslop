// The short run serves a terrace or court. The paired run joins the two
// original Bell Street sumps and stops before the broken gallery.
void gutterRun( float first, float side, uint32_t seed, bool paired ) {
	const int count = paired ? 25 : 7;
	const auto cuts = placement( StaticTile::source.uuid, V3{ first, side * 387, .72f } ).part( 0x47524954u );
	const int firstCut = int( cuts.pick( 1, 2 ) ), secondCut = 4 + int( cuts.pick( 2, 2 ) );
	const int thirdCut = 15 + int( cuts.pick( 3, 2 ) ), lastCut = 18 + int( cuts.pick( 4, 3 ) );
	for ( int j = 0; j < count; ++j ) {
		const float x = first + 92 * j;
		const auto h = hash( int( seed & 0x7fffffff ), j );
		const bool inlet = j == 3 || ( paired && j == 17 );
		auto p = [&]( float u, float v, float z ) { return V3{ x + side * u, side * ( 411 + v ), z }; };
		auto invert = [&]( float u ) {
			const float station = j + side * u / 92;
			const float d = std::min( std::abs( station - 3 ), std::abs( station - 17 ) );
			return .24f + .045f * ( d - .5f );
		};
		const V3 stone = ash * ( .72f + .047f * ( h % 12 ) );
		// Dressed arrises and two shallow falls toward the darker invert.
		// Adjoining courses meet exactly. No hidden bottoms on the paving.
		for ( float s : { -1.f, 1.f } ) {
			auto course = [&]( float a, float b, float za, float zb, V3 colour ) {
				face( p( -46 * s, a * s, za ), p( 46 * s, a * s, za ), p( 46 * s, b * s, zb ),
					  p( -46 * s, b * s, zb ), colour, Stone );
			};
			course( 24, 30, .72f, .83f, stone * 1.22f );
			course( 30, 32, .83f, 0, stone * .74f );
			if ( !inlet ) {
				const float u = 46 * s;
				face( p( -u, 8 * s, invert( -u ) ), p( u, 8 * s, invert( u ) ), p( u, 24 * s, .72f ),
					  p( -u, 24 * s, .72f ), stone * ( s > 0 ? .83f : .68f ), Stone );
			}
		}
		auto flat = [&]( float u, float v, float z, V3 colour, int mat ) {
			face( p( -u, -v, z ), p( u, -v, z ), p( u, v, z ), p( -u, v, z ), colour, mat );
		};
		if ( !inlet ) {
			face( p( -46, -8, invert( -46 ) ), p( 46, -8, invert( 46 ) ), p( 46, 8, invert( 46 ) ),
				  p( -46, 8, invert( -46 ) ), stone * ( .29f + .04f * ( ( h >> 7 ) % 7 ) ), Stone );
			// Armoured side of the channel, outside the active slots.
			// Use the exact corners of the fall just issued above.
			if ( j == firstCut || j == secondCut || j == thirdCut || j == lastCut )
				edgeWash( p( 0, -24, .72f ), V3{ 0, side, 0 }, false, invert( -46 ), invert( 46 ) );
			if ( j == 0 || j == count - 1 ) {
				const float end = j == 0 ? -side : side;
				auto cap = [&]( float v, float z ) { return p( 46 * end, end * v, z ); };
				const float z = invert( 46 * end );
				const float edge[] = { -32, -30, -24, -8, 8, 24, 30, 32 };
				const float rise[] = { 0, .83f, .72f, z, z, .72f, .83f, 0 };
				face( cap( -32, 0 ), cap( -30, 0 ), cap( -30, .83f ), cap( -32, 0 ), stone, Stone );
				for ( int k = 1; k < 7; ++k ) {
					const float a = edge[k], b = edge[k + 1];
					face( cap( a, rise[k] ), cap( a, 0 ), cap( b, 0 ), cap( b, rise[k + 1] ), stone, Stone );
				}
			}
			continue;
		}

		// Black bed only beneath the slots. Each slanted cast rib rises
		// from it to a worn crown. Two banks meet at the centre spine.
		const auto& hardware = resources::StreetGrate::TwinBank;
		const auto& grate = hardware.data;
		const float half = .5f * grate.spanCm, depth = .5f * grate.depthCm, spine = .5f * grate.spineCm;
		const float taper = .5f * grate.sweepCm, foot = .5f * grate.footCm, crown = .5f * grate.crownCm;
		const float pitch = grate.spanCm / float( grate.ribsPerBank );
		flat( half, depth, .22f, soot * .12f, District );
		flat( half, spine, .72f, zinc, Metal );
		// Gas and liquid share a casting, but they use separate apertures.
		const float vent = .5f * ( depth + spine );
		outlet( p( 0, vent, .72f ), 2, City::Source::Drain, { &hardware, { 0, -side * vent }, { side, 0 } } );
		for ( float s : { -1.f, 1.f } ) {
			auto rim = [&]( float u, float v ) { return p( s * u, s * v, .72f ); };
			const V3 edge = iron * 1.6f;
			const V3 a = p( 46 * s, -8 * s, .24f ), b = p( 46 * s, 8 * s, .24f );
			face( rim( half, -24 ), rim( 46, -24 ), a, rim( half, -8 ), edge, Metal );
			face( rim( half, -8 ), a, b, rim( half, 8 ), edge, Metal );
			face( rim( half, 8 ), b, rim( 46, 24 ), rim( half, 24 ), edge, Metal );
			face( rim( -half, depth ), rim( half, depth ), rim( half, 24 ), rim( -half, 24 ), zinc, Metal );
			const V3 drop{ 0, 0, .5f };
			face( rim( half, -depth ), rim( half, depth ), rim( half, depth ) - drop,
				  rim( half, -depth ) - drop, iron, Metal );
			face( rim( half, depth ), rim( -half, depth ), rim( -half, depth ) - drop,
				  rim( half, depth ) - drop, iron, Metal );
			face( rim( -half, spine ), rim( half, spine ), rim( half, spine ) - drop,
				  rim( -half, spine ) - drop, iron, Metal );
			for ( unsigned rib = 0; rib < grate.ribsPerBank; ++rib ) {
				const float u = ( float( rib ) + .5f ) * pitch - half;
				auto bar = [&]( float a, float b, float za, float zb, V3 colour ) {
					face( p( u + a - taper, s * spine, za ), p( u + b - taper, s * spine, zb ),
						  p( u + b + taper, s * depth, zb ), p( u + a + taper, s * depth, za ), colour, Metal );
				};
				bar( -foot * s, -crown * s, .22f, .72f, iron * .6f );
				bar( -crown * s, crown * s, .72f, .72f, ( h >> rib ) & 1 ? zinc : iron * 2 );
				bar( crown * s, foot * s, .72f, .22f, iron * .89f );
			}
			const V3 leaf = p( 59 * s, s * ( 2.f + ( h >> 20 ) % 4 ), .38f );
			blade( leaf - V3{ 6, 1, 0 }, leaf + V3{ 6, 1, 0 }, { -1, 6, 0 }, 1.45f, .03f, oak * 1.47f );
		}
		// The casting starts at 379 cm. Where rails exist their ties
		// start at 355 cm. Catch the litter immediately before that edge.
		wrack( { x, side * ( paired ? 354.75f : 378.75f ), 0 }, { 0, -side, 0 }, 97, Trap::Channel );
	}
	if ( paired ) {
		// Between the whole range of crossing plinths and the first
		// grate. Leave a separate interrupted run at the shop threshold.
		wrack( { first + 91 + side * 3, side * 354.75f, 0 }, { 0, -side, 0 }, 60, Trap::Rail );
		wrack( { first + 912 + side * 133, side * 354.75f, 0 }, { 0, -side, 0 }, 143, Trap::Rail, side < 0 );
	}
}
