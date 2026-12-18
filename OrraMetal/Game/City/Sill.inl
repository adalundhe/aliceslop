// The dock grade is unchanged. Continue the 62 cm course of the return
// across the unbroken panels between the entrances and stop at a reveal.
void wharfFoot( V3 west, V3 east, float height, V3 brick ) {
	const V3 up{ 0, 0, 1 };
	const auto& d = resources::Factors::Canal.data;
	const auto lot = placement( resources::Factors::Canal.uuid, west ).part( 0x534f434cu );
	const auto age = environment::Upkeep::existing( lot );
	const V3 bed = ash * ( .89f - .26f * age.deposit );
	face( west + 62 * up, east + 62 * up, east + height * up, west + height * up, brick, Brick );
	if ( detail ) {
		face( west, east, east + 62 * up, west + 62 * up, bed, Stone );
		return;
	}
	const int count = std::max( 1, int( .5f + ( east.x - west.x ) / 155.f ) );
	const int letIn = int( lot.pick( 3, count + 2 ) );
	V3 a = west;
	float tide = 11.f + 23 * age.waterline;
	for ( int j = 0; j < count; ++j ) {
		const float t = ( j + .86f + .27f * lot.unit( 4, j ) ) / count;
		const V3 b = j + 1 == count ? east : west + ( east - west ) * t;
		const V3 block = j == letIn ? d.stone * .8f : bed * ( .73f + .41f * lot.unit( 5, j ) );
		const float end = 8 + 21 * age.waterline + 14 * lot.unit( 6, j );
		face( a, b, b + end * up, a + tide * up, block * .47f, Stone );
		face( a + tide * up, b + end * up, b + 53 * up, a + 53 * up, block, Stone );
		a = b;
		tide = end;
	}
	// A raked joint retreats inside the original wall. It pinches
	// out at both ends so that the jamb returns have no open edges.
	const V3 l = west + V3{ 7, 4, 59 }, r = east + V3{ -7, 4, 59 };
	face( west + up * 53, east + up * 53, r, l, bed * 1.3f, Stone );
	face( l, r, east + up * 62, west + up * 62, d.blue * .7f, Stone );
	face( west + up * 53, l, west + up * 62, west + up * 53, bed, Stone );
	face( east + up * 53, east + up * 62, r, east + up * 53, bed, Stone );
}

float wharfGauge( float centre ) const {
	const V3 sill{ centre, 3536, 0 };
	const auto load = placement( resources::Factors::Canal.uuid, sill ).part( 0x54525543u );
	return 46.f + 11.f * load.unit( 2 );
}

// Incoming trucks start over the two wheel hollows. Their path widens
// as the loads fan out into the central aisle. Divide the original
// stone fabric at grade instead of floating a second surface over it.
void wharfFlags( float x, float l, float r, float y0, float y1, float t0, float t1, float hand,
				 const Variation& lot, V3 dust ) {
	const float gauge = wharfGauge( x );
	const auto worn = environment::Upkeep::existing( lot );
	const float bend = hand * ( 19.f + 17.f * lot.unit( 15 ) );
	auto flag = [&]( float side, float edge, float t, float y ) {
		const float width = 5 + t * ( 5 + 4 * worn.deposit );
		return V3{ x + bend * t * t + side * gauge + width * edge, y, 0 };
	};
	V3 a{ l, y0, 0 }, b{ l, y1, 0 };
	const V3 grit = ash * .75f + dust * .45f;
	const V3 rubbed = ash * ( 1.45f - .29f * t0 - .12f * worn.deposit );
	for ( float s : { -1.f, 1.f } ) {
		const V3 u = flag( s, -1, t0, y0 ), v = flag( s, -1, t1, y1 );
		const V3 f = flag( s, 1, t0, y0 ), g = flag( s, 1, t1, y1 );
		face( a, u, v, b, s < 0 ? grit : ash * 1.04f, Stone );
		face( u, f, g, v, rubbed, Stone );
		a = f;
		b = g;
	}
	face( a, V3{ r, y0, 0 }, V3{ r, y1, 0 }, b, grit, Stone );
}

// Two narrow wheel paths on the inner stone apron. Keep the sill height
// and floor edge exact. Only the middle of the stone can lose material.
void wharfApron( V3 l, V3 r, V3 run ) {
	const auto lot = placement( resources::Factors::Canal.uuid, l ).part( 0x4150524eu );
	const auto age = environment::Upkeep::existing( lot );
	const auto& stone = resources::Factors::Canal.data.stone;
	const V3 base = .5f * ( l + r );
	const float gauge = wharfGauge( base.x );
	const float depth = .18f + .52f * age.deposit;
	const float half = .5f * ( r.x - l.x );
	const float cut[] = { -half,	 -gauge - 9, -gauge - 5, -gauge + 5, -gauge + 9,
						  gauge - 9, gauge - 5,	 gauge + 5,	 gauge + 9,	 half };
	auto at = [&]( int i, float t ) {
		const bool worn = i == 2 || i == 3 || i == 6 || i == 7;
		const float sink = worn && t == .5f ? depth : 0;
		return base + V3{ cut[i], 0, 5 * ( 1 - t ) - sink } + t * run;
	};
	for ( int k = 0; k < 9; ++k ) {
		const bool track = k == 2 || k == 6;
		const float wear = track ? 1.37f : k == 4 ? 1.14f : .88f + .24f * lot.unit( 4, k );
		const V3 tint = stone * wear;
		if ( detail ) {
			face( at( k, 0 ), at( k + 1, 0 ), at( k + 1, 1 ), at( k, 1 ), tint, Stone );
		} else {
			face( at( k, 0 ), at( k + 1, 0 ), at( k + 1, .5f ), at( k, .5f ), tint, Stone );
			face( at( k, .5f ), at( k + 1, .5f ), at( k + 1, 1 ), at( k, 1 ), tint * .89f, Stone );
		}
	}
}

// A pair of sheet shutters is pinned back only above the active hoist.
// Keep the point, the original full casement and its light unobstructed.
void wharfShutters( float x, const Variation& lot, int range ) {
	const auto& d = resources::Factors::Canal.data;
	const V3 up{ 0, 0, 1 };
	for ( float hand : { -1.f, 1.f } ) {
		const auto pane = lot.part( hand < 0 ? 0x10u : 0x20u );
		const auto age = environment::Upkeep::existing( pane );
		const V3 sheet = iron * ( 1.16f + .64f * pane.unit( 3 ) ) + d.rust * ( .03f + .16f * age.deposit );
		const V3 a{ x + hand * 118, 3571, 380 };
		const V3 b = a + V3{ hand * 99, 4 + 2 * pane.unit( 2 ), 0 };
		const V3 rise = up * 209;
		auto strip = [&]( V3 l, V3 r, V3 c, V3 e, V3 tint ) {
			if ( hand > 0 )
				face( l, r, c, e, tint, Metal );
			else
				face( r, l, e, c, tint, Metal );
		};
		const V3 l{ a.x, 3583.5f, a.z }, r{ b.x, 3583.5f, b.z };
		strip( a, b, b + rise, a + rise, sheet );
		strip( l, a, a + rise, l + rise, iron );
		strip( b, r, r + rise, b + rise, zinc * .67f );
		strip( b, a, l, r, sheet * .53f );
		strip( a + rise, b + rise, r + rise, l + rise, zinc );
		if ( range > 1 )
			continue;
		for ( int j : { 0, 1 } ) {
			const V3 step = up * ( j ? 169 : 27 );
			const float reach = j == 0 ? .72f : .86f;
			const V3 fold{ 0, 2, 0 };
			const V3 heel = a + step - fold, end = heel + ( b - a ) * reach;
			const V3 blade = j ? zinc * .68f : iron + d.rust * ( .21f + .25f * age.deposit );
			strip( heel, end, end + 5 * up, heel + 9 * up, blade );
			strip( heel + 9 * up, end + 5 * up, end + 5 * up + fold, heel + 9 * up + fold, zinc );
			if ( range )
				continue;
			strip( end, heel, heel + fold, end + fold, iron );
			strip( end, end + fold, end + 5 * up + fold, end + 5 * up, iron );
			// The knuckle bears against the reveal and extends to the
			// leaf. A short return strap ends in the standing brickwork.
			const V3 axis = heel + V3{ -1.5f * hand, 2, -2 };
			spindle( axis, 3.25f, 3.25f, 14, iron, Metal, 5 );
			spindle( axis + up * 14, 3.25f, 0, 1.5f, zinc, Metal, 5 );
			const V3 centre{ x + hand * 116, 3578, axis.z + 6 };
			box( centre, V3{ 4, 11, 6 }, blade, Metal );
		}
	}
}

// Carry the projecting head into the window seat. The top block is
// already there at LOD0. Neither the glass nor its UV payload moves.
void wharfSeat( float x, int j, const StorePlan& plan, int range ) {
	if ( range >= 3 )
		return;
	const auto& kit = resources::Factors::Canal;
	const auto lot = placement( kit.uuid, V3{ x, 3536, 0 } ).part( 0x53454154u );
	const V3 up{ 0, 0, 1 };
	const V3 dress = kit.data.stone * ( .67f + .23f * lot.unit( 1 ) );
	if ( range ) {
		const V3 a{ x - 119, 3559.5f, 359 }, b{ x + 119, 3559.5f, 359 }, back{ 0, 24, 0 }, rise = 14 * up;
		face( a, b, b + rise, a + rise, limestone * .87f, Stone );
		face( a + rise, b + rise, b + back + rise, a + back + rise, limestone, Stone );
		face( a + back, a, a + rise, a + back + rise, dress, Stone );
		face( b, b + back, b + back + rise, b + rise, dress, Stone );
	}
	const V3 p{ x - 113, 3539, 342 }, q{ x + 113, 3539, 342 };
	const V3 a{ x - 119, 3565, 359 }, b{ x + 119, 3565, 359 };
	if ( !range ) {
		const float cut = 2 + 5 * lot.unit( 3 );
		const V3 l = p + V3{ -6, 17, 11 }, r = q + V3{ 6, 17, 11 };
		const V3 hinge{ 0, cut, 2 };
		face( p, q, r, l, dress * 1.13f, Stone );
		face( l, r, r + hinge, l + hinge, kit.data.blue * 1.12f, Stone );
		face( l + hinge, r + hinge, b, a, dress * .71f, Stone );
		for ( float side : { -1.f, 1.f } ) {
			const V3 c = side < 0 ? p : q, d = side < 0 ? l : r, e = side < 0 ? a : b;
			const V3 k{ c.x, 3583.5f, c.z }, m{ e.x, 3583.5f, e.z };
			if ( side < 0 ) {
				face( k, c, d, k, dress, Stone );
				face( k, d, d + hinge, k, dress * .77f, Stone );
				face( k, d + hinge, e, m, dress, Stone );
			} else {
				face( c, k, d, c, dress, Stone );
				face( d, k, d + hinge, d, dress * .77f, Stone );
				face( d + hinge, k, m, e, dress, Stone );
			}
		}
	} else {
		face( p, q, b, a, dress, Stone );
		const V3 l{ p.x, 3583.5f, 342 }, r{ q.x, 3583.5f, 342 };
		face( l, p, a, V3{ a.x, l.y, a.z }, dress * .81f, Stone );
		face( q, r, V3{ b.x, r.y, b.z }, b, dress * .81f, Stone );
		face( V3{ x - 119, 3559.5f, 359 }, a, b, V3{ x + 119, 3559.5f, 359 }, ash, Stone );
	}
	if ( j == plan.principal )
		wharfShutters( x, lot, range );
}

// A shutter was taken off, the opening bricked up, and some of this
// work later cut out from the hinge side. Keep the untouched back and
// fan intact. The make-good occupies real depth within the reveal.
void stoppedBay( V3 foot, float stop, const Variation& original, int range ) {
	const auto& d = resources::Factors::Canal.data;
	const auto lot = original.part( 0x494e464cu );
	const auto age = environment::Upkeep::existing( lot );
	const float s = lot.pick( 1, 2 ) ? 1.f : -1.f;
	const V3 up{ 0, 0, 1 };
	const V3 base = foot + V3{ s * d.radius, stop, 0 };
	const float lift = 2.25f + 2.5f * lot.unit( 2 );
	const float reach = 48 + 12 * lot.pick( 3, 3 );
	const float low = 88.5f + 9 * lot.pick( 4, 3 );
	const V3 repair =
		( lot.pick( 5, 3 ) ? .63f * d.blue + .28f * d.clay : d.clay * 1.22f ) * ( .85f + .29f * lot.unit( 6 ) );
	auto pt = [&]( float x, float z, float pad ) { return base + V3{ -s * x, -pad, z }; };
	auto course = [&]( V3 a, V3 b, V3 c, V3 e, V3 colour, int mat ) {
		if ( s < 0 )
			face( a, b, c, e, colour, mat );
		else
			face( b, a, e, c, colour, mat );
	};
	auto ledge = [&]( float a, float b, float z ) {
		course( pt( a, z, lift ), pt( b, z, lift ), pt( b, z, 0 ), pt( a, z, 0 ), repair * 1.18f, Brick );
	};
	// About sixteen beds in the 144 cm brick scan. Half a stretcher
	// changes the tooth. A group of courses shares each return.
	const float w[] = { reach - 12, reach + 12, reach, reach - 24 };
	const float z[] = { low, low + 18, low + 45, low + 63, low + 72 };
	if ( !range ) {
		ledge( w[0], 0, z[0] );
		for ( int k = 0; k < 4; ++k ) {
			const V3 a = pt( 0, z[k], lift ), b = pt( w[k], z[k], lift );
			const V3 step = up * ( z[k + 1] - z[k] );
			course( a, b, b + step, a + step, repair * ( .87f + .24f * lot.unit( 7, k ) ), Brick );
			const V3 back = pt( w[k], z[k], 0 );
			course( b, back, back + step, b + step, repair * .59f, Brick );
			ledge( k == 3 ? 0.f : w[k + 1], w[k], z[k + 1] );
		}
	} else {
		// Group the short returns, keeping the outer step, high point
		// and full width of the repaired area on the same side.
		const int bands = range == 1 ? 2 : 1;
		for ( int k = 0; k < bands; ++k ) {
			const float width = k ? w[3] : w[1];
			const float lo = k ? z[2] : z[0], hi = k + 1 == bands ? z[4] : z[2];
			const V3 a = pt( 0, lo, lift ), b = pt( width, lo, lift ), rise = ( hi - lo ) * up;
			course( a, b, b + rise, a + rise, repair, Brick );
			const V3 back = pt( width, lo, 0 );
			course( b, back, back + rise, b + rise, repair * .59f, Brick );
			ledge( k + 1 == bands ? 0.f : w[3], width, hi );
		}
		ledge( w[1], 0, z[0] );
	}
	if ( range > 1 )
		return;
	// The upper hinge stone survives. Sometimes the eye has gone,
	// leaving just the cut shank. Its edge sits under the spring.
	const V3 stone = d.stone * ( .56f + .32f * lot.unit( 10 ) );
	const V3 a = pt( 0, 196.5f, 7 ), b = pt( 36, 196.5f, 7 );
	course( a, b, b + 18 * up, a + 18 * up, stone, Stone );
	const V3 back{ 0, 7, 0 };
	course( b, b + back, b + back + 18 * up, b + 18 * up, stone * .68f, Stone );
	course( a + 18 * up, b + 18 * up, b + back + 18 * up, a + back + 18 * up, stone * 1.2f, Stone );
	course( b, a, a + back, b + back, stone * .61f, Stone );
	const float end = age.lost ? 13.f : 27.f;
	const V3 l = pt( 4, 201, 11 ), r = pt( end, 201, 11 );
	const V3 ironwork = iron * .91f + d.rust * ( .15f + .47f * age.deposit );
	course( l, r, r + 8 * up, l + 8 * up, ironwork, Metal );
	if ( !range ) {
		const V3 turn{ 0, 4, 0 };
		course( l + 8 * up, r + 8 * up, r + 8 * up + turn, l + 8 * up + turn, zinc, Metal );
		course( r, l, l + turn, r + turn, iron, Metal );
		course( r, r + turn, r + turn + 8 * up, r + 8 * up, d.rust, Metal );
		course( l + turn, l, l + 8 * up, l + turn + 8 * up, iron, Metal );
		if ( !age.lost ) {
			spindle( pt( 23, 199, 13 ), 3.25f, 3.25f, 12, ironwork * .69f, Metal, 5 );
			spindle( pt( 23, 211, 13 ), 3.25f, 0, 1.8f, zinc, Metal, 5 );
		}
	} else {
		const V3 turn{ 0, 4, 0 };
		course( l + 8 * up, r + 8 * up, r + 8 * up + turn, l + 8 * up + turn, zinc, Metal );
	}
}
