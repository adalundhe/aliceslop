// A hulk rebuilt as a piled unloading stage. The rain receiver and all
// contact piles keep their true dimensions. Its working deck is now inset
// into a curved shell. Each station is shared by both levels of detail.
void lighterStage( uint32_t seed, bool close ) {
	const auto& resource = resources::Lighter::Hulk;
	const auto& d = resource.data;
	const V3 c{ 1725, 3000, -19 }, up{ 0, 0, 1 };
	const auto berth = placement( resource.uuid, c );
	const auto wear = environment::Upkeep::existing( berth );
	const V3 rim = d.wale * ( .77f + .51f * berth.unit( 41 ) );
	const V3 tar = d.tar * ( 1.17f - .4f * wear.deposit );
	const V3 railing = berth.pick( 49, 3 ) ? d.tidePaint : rim;
	const float sheer = std::lerp( d.sheerMinCm, d.sheerMaxCm, berth.unit( 14 ) );
	const float w = .5f * d.wellBeamCm, l = .5f * d.wellLengthCm;
	const V3 top = c + up * 15.5f;
	rainPanel( c + up * 4, V3{ 2 * l, 2 * w, 23 }, tar, Wood );
	struct Frame {
		V3 heel, gunwale, well;
		float run;
		V3 strake( float t ) const { return heel + ( gunwale - heel ) * t; }
		V3 atHeight( float z ) const { return strake( ( z - heel.z ) / ( gunwale.z - heel.z ) ); }
	};
	constexpr int quarter = 8, count = quarter * 4;
	std::array<Frame, count + 1> frame{};
	// South side heads east. The swim tapers sideways and rakes sharply
	// under the foredeck. The end of the upper course is never a flat box.
	auto loft = [&]( int i ) {
		const int k = std::abs( ( i + quarter ) % ( 2 * quarter ) - quarter );
		const float fore = i < 2 * quarter ? 1.f : -1.f;
		const float side = i < quarter || i >= 3 * quarter ? -1.f : 1.f;
		const float plankX[]{ 0, 95, 178, 258, 306.5f, 338, 377, 401, 408 };
		const float plankY[]{ 211, 211, 211, 209, 204, 184, 145, 76, 0 };
		const float rise[]{ 0, .01f, .06f, .16f, .28f, .49f, .75f, .945f, 1 };
		const float inside[]{ 174, 174, 174, 174, 174, 130, 82, 39, 0 };
		const float end = rise[k];
		const V3 rail =
			c + V3{ fore * ( plankX[k] + ( fore > 0 ? 7.f : 0.f ) * end ),
					side * ( plankY[k] + ( 211 - plankY[k] ) * .02f * ( 1 - end ) ), 50.f + end * sheer };
		const V3 chine =
			c + V3{ fore * ( plankX[k] - end * 111.f ), side * ( plankY[k] * .925f ), -98 + 45 * end };
		const V3 coaming = top + V3{ fore * std::min( l, plankX[k] ), side * std::min( w, inside[k] ), 0 };
		const float run = i ? frame[i - 1].run + simd_distance( frame[i - 1].gunwale, rail ) : 0;
		frame[i] = { chine, rail, coaming, run };
	};
	for ( int i = 0; i <= count; ++i )
		loft( i );
	// Keep the continuous grain of a board as it turns the stem.
	auto plank = [&]( int i, float low, float high, V3 wood, unsigned row ) {
		const Frame& a = frame[i];
		const Frame& b = frame[i + 1];
		const float tide = City::Reach::datumCm + 2.5f + 9.f * wear.waterline;
		const auto level = [&]( const Frame& s, float fraction ) {
			if ( fraction == -2.f ) {
				V3 p = s.atHeight( City::Reach::datumCm );
				p.z = City::Reach::datumCm;
				return p;
			}
			return fraction < 0.f ? s.atHeight( tide ) : s.strake( fraction );
		};
		const V3 x = level( a, low ), y = level( b, low ), z = level( b, high ), t = level( a, high );
		const size_t first = mesh.vertices.size();
		face( x, y, z, t, wood, Wood );
		const float phase = berth.unit( 0x5550u + row );
		const V3 axis = simd_normalize( y - x );
		const V3 across = simd_normalize( simd_cross( simd_cross( y - x, t - x ), y - x ) );
		const float length = resources::Quarry::Stock.data.heightCm;
		const float slice = ( 150.f + 157.6f * berth.pick( 0x4c4fu + row, 13 ) ) / 2048.f;
		const float stretch = std::max( length, simd_distance( t, x ) / .055f );
		for ( size_t k = first; k < mesh.vertices.size(); ++k ) {
			auto& v = mesh.vertices[k];
			const V3 delta = v.p.xyz - origin - x;
			// Carry height with respect to the two actual reference lines. The
			// shoulder follows the sheer, whereas the historic tide line is level.
			const auto vertex = k - first;
			const float atZ = vertex == 0 ? x.z : vertex == 1 ? y.z : vertex == 2 ? z.z : t.z;
			const Frame& section = ( vertex == 1 || vertex == 2 ) ? b : a;
			if ( v.uv.w != 10.f )
				throw std::logic_error( "Uncharted hull member" );
			v.uv.w = bankTag;
			v.uv.z = joiner::strake( atZ - tide, atZ - section.strake( .78f ).z );
			v.uv.xy = V2{ phase + ( a.run + simd_dot( delta, axis ) ) / length,
						  slice + ( simd_dot( delta, across ) - .5f * simd_dot( t - x, across ) ) / stretch };
		}
	};
	for ( int i = 0; i < count; ++i ) {
		const Frame& a = frame[i];
		const Frame& b = frame[i + 1];
		waterFace( a.heel, b.heel, a.gunwale, b.gunwale, City::Matter::Wood, 10 );
		const auto part = berth.part( 0x4800 + i );
		const V3 stain = tar * ( .79f + part.unit( 2 ) * .29f );
		// Submerged shoe. The band above it remains much darker than the
		// scrubbed top boards. A single replaced plank can interrupt it.
		constexpr float tide = -1.f;
		// A raked bow is not planar. Split the submerged timber at
		// the reference immersion so the solver and emitted hull meet
		// along a single segment at every station and level of detail.
		constexpr float immersed = -2.f;
		plank( i, 0, immersed, stain * .59f, 0 );
		plank( i, immersed, tide, stain * .59f, 0 );
		plank( i, tide, .59f, stain, 1 );
		if ( close ) {
			plank( i, .59f, .72f, part.pick( 1, 31 ) == 0 ? rim * .79f : tar * 1.35f, 2 );
			plank( i, .72f, .87f, rim * .81f, 3 );
		} else
			plank( i, .59f, .87f, rim * .64f, 3 );
		plank( i, .87f, 1, railing, 4 );
		const V3 p = a.gunwale, q = b.gunwale;
		const V3 left = a.well + up * d.coamingCm, right = b.well + up * d.coamingCm;
		// A raised shelf joins the open rectangular well to the finer
		// ends. Publish exactly the same two triangles for shelter.
		face( p, q, right, right, stain * 1.35f, Wood );
		face( p, right, left, left, stain * 1.35f, Wood );
		canopy( p, q - p, right - p, true );
		canopy( p, right - p, left - p, true );
		face( left, right, b.well, a.well, rim * .66f, Wood );
		const V3 outward = simd_normalize( simd_cross( q - p, up ) );
		auto rail = [&]( V3 start, V3 end, float width, float height, V3 colour ) {
			const V3 proj = simd_normalize( end - start );
			const V3 thick = outward * ( width * .5f );
			cuboid( ( start + end ) * .5f, ( end - start ) * .5f, thick,
					simd_cross( proj, outward ) * ( height * .5f ), colour, Wood );
		};
		// Sacrificial rubbing strake near the water. Intermittent upper
		// gunwale planks allow deck water to run off between their ends.
		rail( a.strake( .78f ), b.strake( .78f ), 6.6f, 6.2f, tar * .72f );
		const float gap = part.pick( 5, 3 ) ? 1.f : 8.f;
		const V3 edge = simd_normalize( q - p );
		rail( p + edge * gap, q - edge * 1.f, d.railCm, 6.f, d.bright * ( .36f + .23f * part.unit( 7 ) ) );
		if ( !close )
			continue;
		// The small bright line belongs to the top arris. On a broken
		// board the worn strip stops short and exposes the dark return.
		const V3 toe = p + up * 3.f + outward * ( d.railCm * .46f );
		const V3 tip = q + up * 3.f + outward * ( d.railCm * .46f );
		if ( part.pick( 17, 7 ) )
			rail( toe + edge * ( gap + .5f ), tip - edge * ( 1.5f + part.unit( 8 ) * 11.f ), 2.6f, 1.85f,
				  d.bright * .89f );
		const V3 low = a.strake( .565f ), high = p - up * 4.f;

		// A batten, then two clenched fasteners seated on the face.
		if ( ( i & 1 ) == 0 ) {
			const std::array<V3, 2> upright{ low + outward * 1.5f, high + outward * 1.5f };
			beam( upright[0], upright[1], 5.f, iron * .82f );
			for ( int j : { 0, 1 } ) {
				const V3 centre =
					upright[j] + simd_normalize( upright[1 - j] - upright[j] ) * 5.f + outward * 2.6f;
				const V3 across = simd_normalize( simd_cross( up, outward ) );
				const V3 patina = part.pick( 0x891u + j, 12 ) ? copper : soot * .19f;
				cuboid( centre, across * 1.33f, up * 1.33f, outward * .47f, patina, Metal );
			}
		}
	}
	// Join each end of the rake and both flanks on the underside.
	for ( int i = 0; i < count; ++i ) {
		const V3 x = frame[i].heel, y = frame[i + 1].heel, o = c - up * 98.f;
		face( o, y, x, x, tar, Wood );
	}
	// Four knees clamp each hulk to its piles. A slack hemp strop hangs
	// from each seat, easing into a throat under the iron head.
	for ( int j : { 3, 13, 19, 29 } ) {
		const auto& station = frame[j];
		const float s = ( j == 3 || j == 29 ) ? -1.f : 1.f;
		const V3 foot = c + V3{ station.well.x - c.x, 234 * s, -238 };
		const V3 head = foot + up * 298;
		waterPiling( foot, V3{ 12, 12.5f, 0 }, 298, 100 + unsigned( j ) );
		const V3 anchor = station.gunwale + up * 3;
		const size_t pileFirst = mesh.vertices.size();
		contactBox( foot + up * 149, V3{ 24, 25, 298 }, oak, Wood );
		wetStock( pileFirst );
		spindle( foot + up * 275, 19, 19, 12, iron, Metal );
		spindle( foot + up * 287, 19, 16, 2, iron, Metal );
		const V3 bed = station.well + up * d.coamingCm;
		beam( head - up * 8, anchor, 8.5f, iron );
		beam( anchor, bed, 9.5f, rim, Wood );
		const auto tag = berth.part( 0x8000 + j );
		const V3 hemp = d.bright * ( .74f + .57f * tag.unit( 27 ) );
		if ( close ) {
			const V3 outward{ 0, s, 0 };
			for ( float sign : { -1.f, 1.f } ) {
				const V3 shift{ 8.f * sign, 0, 0 };
				const V3 hook = bed + shift + up * 6, loose = head + shift - outward * 10 - up * 14;
				const V3 guide = anchor + shift + up * 6;
				beam( hook - up * 7, hook, 4.f, iron );
				beam( guide - up * 8, guide, 4.f, iron );
				V3 prev = hook;
				for ( int i = 1; i <= 6; ++i ) {
					const float t = ( i <= 3 ? i : i - 3 ) / 3.f;
					const V3 a = i <= 3 ? hook : guide, b = i <= 3 ? guide : loose;
					const V3 q = a + ( b - a ) * t - up * ( t * ( 1.f - t ) * ( 9 + tag.unit( 31 ) * 4 ) );
					beam( prev, q, 2.85f, hemp, Wood );
					prev = q;
				}
			}
			box( head + up * 1, V3{ 26, 27, 3 }, iron, Metal );
			box( head + up * 3, V3{ 19, 20, 2 }, rim, Wood );
		}
	}
	// End timbers breathe above the hatch. Seat a pair of lifting bitts
	// through the apron, winding a line around only one of each pair.
	for ( int j : { 8, 24 } ) {
		const auto& st = frame[j];
		const V3 pos = st.well + up * d.coamingCm;
		const V3 run = st.gunwale - pos;
		const V3 end = pos + .54f * run;
		const V3 tangent = simd_normalize( run );
		const V3 lateral = simd_cross( up, tangent );
		const float sign = tangent.x > 0 ? 1.f : -1.f;
		const V3 normal = simd_normalize( simd_cross( tangent, lateral ) );
		const auto block = berth.part( 0x8be0 + j );
		cuboid( end + normal * 2, tangent * 29.f, lateral * 52.f, normal * 5.f, rim, Wood );
		for ( float side : { -1.f, 1.f } ) {
			const auto step = end + lateral * ( 36.f * side ) - up * 10;
			spindle( step, 9.f, 7.5f, 43, iron, Metal );
			spindle( step + up * 41.f, 10.2f, 9.f, 5, iron, Metal );
			spindle( step + up * 46.f, 9.f, 0, .8f, copper * .82f, Metal );
			if ( close && side == sign ) {
				const V3 stock = d.bright * ( 1.04f + .42f * block.unit( 18 ) );
				for ( int h = 0; h < 4; ++h )
					spindle( step + up * ( 23 + h * 3.4f ), 11.5f, 10.2f, 3.42f, stock, Wood, 10 );
			}
		}
	}
	const int barrels = 3 + int( seed % 4 );
	for ( int j = 0; j < barrels; ++j ) {
		V3 foot = c + V3{ -173.f + 159.f * ( j % 3 ), -61.f + 124.f * ( j / 3 ), 15.5f };
		float scale = .78f + .06f * ( ( seed >> ( 2 * j ) ) & 3 );
		const V3 wood = rim * ( .76f + .11f * ( j % 4 ) );
		spindle( foot, 36 * scale, 42 * scale, 49 * scale, wood, Wood, 12 );
		spindle( foot + up * ( 49 * scale ), 42 * scale, 36 * scale, 49 * scale, wood, Wood, 12 );
		spindle( foot + up * ( 97 * scale ), 36 * scale, 0, scale, oak, Wood, 12 );
		if ( !close )
			continue;
		for ( float v : { 5.f, 29.f, 68.f, 90.f } ) {
			float r = ( 38.f + std::min( v, 96.f - v ) * .125f ) * scale;
			spindle( foot + up * ( v * scale ), r, r, 5 * scale, iron, Metal, 12 );
		}
		spindle( foot + up * ( 98 * scale ), 5, 5, 2, tar, Wood, 6 );
	}
}
