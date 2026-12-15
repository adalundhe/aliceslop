// A framed pair on a weathered stone threshold. Origin at the outside
// face of the opening. u follows the lintel, d is positive into the bay.
// Keep the jamb and each leaf separate until the static page is emitted.
struct TakingIn {
	Mason& mason;
	V3 foot, into;
	Variation stock;
	int range;
	float seat;
	V3 coat;

	static constexpr float jamb = 97, shaft = 90, outer = 89.5f, seam = .625f;
	static_assert( shaft + 3.25f + 3.5f < jamb );
	static constexpr float stile = 15.25f, top = 317, bottom = 6, head = top - stile;
	static constexpr float first = seam + stile, last = outer - stile;
	static constexpr float bands[] = { 22, 133, 309 };

	V3 across() const { return V3{ into.y, -into.x, 0 }; }
	V3 at( float u, float d, float z ) const { return foot + across() * u + into * d + V3{ 0, 0, z }; }
	struct Leaf {
		unsigned slot;
		float hand;
		V3 axis;
	};
	Leaf hanging( unsigned slot ) const {
		const float hand = slot ? 1.f : -1.f;
		return { slot, hand, at( hand * shaft, seat - 3.25f, bottom ) };
	}

	void front( float u, float v, float lo, float hi, float d, V3 tint, int mat ) const {
		if ( u > v )
			std::swap( u, v );
		mason.face( at( u, d, lo ), at( v, d, lo ), at( v, d, hi ), at( u, d, hi ), tint, mat );
	}
	// The arris between the two limits can run at an angle to the face.
	void edge( float x, float y, float a, float b, float lo, float hi, V3 tint, int mat ) const {
		mason.face( at( x, a, lo ), at( y, b, lo ), at( y, b, hi ), at( x, a, hi ), tint, mat );
	}
	void sill( float lo, float hi, float a, float b, float z, float rise, V3 tint, int mat ) const {
		mason.face( at( lo, a, z ), at( hi, a, z ), at( hi, b, z + rise ), at( lo, b, z + rise ), tint, mat );
	}

	void frame() const {
		const auto& kit = resources::Factors::Canal.data;
		const bool solid = range < 2;
		const float back = solid ? 47.5f : seat + 6;
		const size_t lintel = mason.mesh.indices.size();
		const V3 stone = kit.stone * ( .67f + .28f * stock.unit( 303 ) );
		front( -113, 113, 319, 342, 0, stone * 1.1f, Stone );
		edge( -113, -113, 47.5f, 0, solid ? 319.f : 0.f, 342, stone * .73f, Stone );
		edge( 113, 113, 0, 47.5f, solid ? 319.f : 0.f, 342, stone * .73f, Stone );
		sill( -113, 113, 0, 47.5f, 342, 0, stone, Stone );
		sill( jamb, -jamb, 0, back, 319, 0, stone * .51f, Stone );
		if ( solid )
			mason.meshSolid( lintel, at( 0, 23.75f, 330.5f ), V3{ 226, 47.5f, 23 }, 0, Stone );
		else
			front( -jamb, jamb, 0, 319, back, kit.pitch, Wood );
		const size_t apron = mason.mesh.indices.size();
		front( -jamb, jamb, 0, 3, 0, stone * .46f, Stone );
		sill( -jamb, jamb, 0, back, 3, 2, stone * 1.13f, Stone );
		if ( solid ) {
			// A swept cart lip on the grade bed, passable at walking height.
			mason.boundary( at( 0, 23.75f, 2.5f ), V3{ 194, 47.5f, 5 }, Stone );
			auto& lip = mason.record.bounds.back();
			lip.opticalFirst = uint32_t( apron );
			lip.opticalCount = uint32_t( mason.mesh.indices.size() - apron );
		}
		for ( float s : { -1.f, 1.f } ) {
			const V3 hue = stone * ( .81f + .17f * stock.unit( s < 0 ? 76 : 77 ) );
			const size_t stonework = mason.mesh.indices.size();
			const float x = s * jamb;
			if ( solid )
				edge( s * 113, s * 113, s < 0 ? back : 0.f, s < 0 ? 0.f : back, 0, 319, stone * .73f, Stone );
			edge( x, x, s > 0 ? back : 0.f, s > 0 ? 0.f : back, 0, 319, hue * .69f, Stone );
			if ( !solid )
				front( s * outer, x, 5, 319, seat + 4, kit.pitch * 1.6f, Wood );
			if ( range ) {
				front( x, 113 * s, 0, 319, 0, hue, Stone );
			} else {
				// A low replacement stone and inward-sloping rubbed joints.
				constexpr float course[] = { 0, 38, 102, 172, 249, 319 };
				for ( unsigned j = 0; j < 5; ++j ) {
					const float a = course[j], b = course[j + 1];
					const float joint = j == 4 ? 0.f : 1.5f;
					front( x, 113 * s, a, b - joint, 0,
						   hue * ( j ? .88f + .26f * stock.unit( 310 + j ) : .55f ), Stone );
					if ( !joint )
						continue;
					const float l = s < 0 ? -113.f : jamb, r = s < 0 ? -jamb : 113.f;
					sill( l, r, 0, .85f, b - joint, .75f, hue * .69f, Stone );
					sill( l, r, .85f, 0, b - .75f, .75f, hue * .44f, Stone );
				}
			}
			if ( range > 1 )
				continue;
			// The fixed lug bears directly under the pin. The old vertical
			// shutter stop behind the knuckle would obstruct an inward turn.
			const float l = s < 0 ? -jamb : 87.f, r = s < 0 ? -87.f : jamb;
			const float axis = seat - 3.25f;
			for ( float z : bands ) {
				front( l, r, z - 12, z - 7, axis - 4.5f, iron * 1.29f, Metal );
				sill( l, r, axis - 4.5f, axis, z - 7, 0, copper * .67f, Metal );
				sill( r, l, axis - 4.5f, axis, z - 12, 0, iron, Metal );
				if ( !range ) {
					edge( 87 * s, 87 * s, s < 0 ? axis - 4.5f : axis, s < 0 ? axis : axis - 4.5f, z - 12, z - 7,
						  zinc, Metal );
					mason.face( at( l, axis, z - 12 ), at( l, axis, z - 7 ), at( r, axis, z - 7 ),
								at( r, axis, z - 12 ), iron, Metal );
				}
			}
			mason.meshSolid( stonework, at( s * 105, 23.75f, 159.5f ), V3{ 16, 47.5f, 319 }, 0, Stone );
		}
	}

	// The face boards fit the groove between the stiles. Water clears
	// the bottom ledge behind them. A replaced board has a fresh lower end.
	void boarding( const Leaf& leaf, V3 paint ) const {
		const float s = leaf.hand;
		const auto age = environment::Upkeep::existing( stock );
		const unsigned count = 4 + stock.pick( 302, 2 );
		const float pitch = ( last - first ) / count;
		const unsigned renewed = stock.pick( 65, 25 );
		const float furrow = seat + 2.25f;
		for ( unsigned j = 0; j < count; ++j ) {
			const unsigned slot = 6 * leaf.slot + j;
			const auto board = stock.part( 0x100 + slot );
			const float lo = first + j * pitch, hi = first + ( j + 1 ) * pitch;
			const bool newWood = renewed == slot;
			const float half = newWood ? .92f : .67f;
			const float centre = s * ( lo + hi ) * .5f, radius = pitch * .5f - half;
			const float left = centre - radius, right = centre + radius;
			const float d = seat + .25f + .35f * board.unit( 2 );
			const V3 tint = ( newWood ? oak * 1.64f : paint ) * ( .77f + .39f * board.unit( 3 ) );
			// One board uses a single uninterrupted Stock chart. The lower
			// arris can lose wood without dividing or darkening the face.
			const float loss = range || newWood ? 0.f : 3.6f * board.unit( 7 ) * age.deposit;
			const V3 toe = at( left, d, bottom + loss ), crown = at( left, d, head );
			mason.face( toe, at( right, d, bottom ), at( right, d, head ), crown, tint, Wood );
			mason.face( at( left - half, furrow, bottom ), toe, crown, at( left - half, furrow, head ),
						tint * .56f, Wood );
			edge( right, right + half, d, furrow, bottom, head, tint * 1.18f, Wood );
		}
	}

	void band( const Leaf& leaf, float height, unsigned i ) const {
		const float s = leaf.hand;
		const V3 patina = iron * ( .84f + .5f * stock.unit( 600 + 2 * i + leaf.slot ) );
		const float tip = ( i == 1 ? 42.f : 20.f ) + 8 * stock.unit( 91 + leaf.slot );
		const float d = seat - 4.5f;
		const V3 a = at( s * ( range > 1 ? jamb : shaft ), d, height ), b = at( s * tip, d, height );
		const V3 broad{ 0, 0, 5.5f }, narrow{ 0, 0, 1.9f };
		const V3 l = s < 0 ? a : b, r = s < 0 ? b : a;
		const V3 left = s < 0 ? broad : narrow, right = s < 0 ? narrow : broad;
		mason.face( l - left, r - right, r + right, l + left, patina, Metal );
		const V3 turn = into * 5.25f;
		mason.face( l + left, r + right, r + right + turn, l + left + turn, ash * .91f + copper * .36f, Metal );
		if ( range > 1 )
			return;
		if ( range ) {
			const float x = s * shaft;
			edge( x - 3.5f, x, d + 3, d - 2, height - 7, height + 7, zinc * 1.62f, Metal );
			edge( x, x + 3.5f, d - 2, d + 3, height - 7, height + 7, patina, Metal );
			return;
		}
		mason.face( r - right, l - left, l - left + turn, r - right + turn, patina * .72f, Metal );
		edge( s * tip, s * tip, s > 0 ? d + 5.25f : d, s > 0 ? d : d + 5.25f, height - 1.9f, height + 1.9f,
			  patina, Metal );
		const V3 axis = leaf.axis + V3{ 0, 0, height - bottom };
		mason.spindle( axis - V3{ 0, 0, 7 }, 3.5f, 3.5f, 14, patina * 1.6f, Metal, 6 );
		mason.spindle( axis + V3{ 0, 0, 7 }, 3.5f, 0, 1.5f, zinc * 1.7f, Metal, 6 );
		const V3 low = axis - V3{ 0, 0, 7 };
		auto heel = [&]( int j ) {
			const float t = 2 * pi * j / 6;
			return low + V3{ 3.5f * cosf( t ), 3.5f * sinf( t ), 0 };
		};
		for ( int j = 1; j <= 4; ++j )
			mason.face( heel( 0 ), heel( j + 1 ), heel( j ), heel( j ), iron, Metal );
		const auto age = environment::Upkeep::existing( stock );
		for ( unsigned k = 0; k < 2; ++k ) {
			const bool missing = i != 1 && age.lost == 1 + 4 * leaf.slot + i + k;
			const float x = s * ( k ? 81.f : tip + 9.f );
			const V3 c = at( x, d - .35f, height );
			const V3 u = across() * 1.48f, h{ 0, 0, 1.48f };
			const V3 p = c - into * ( missing ? 0.f : .95f );
			const V3 rim[] = { -u, -h, u, h };
			for ( int j = 0; j < 4; ++j )
				mason.face( c + rim[j] + into * .45f, c + rim[( j + 1 ) % 4] + into * .45f, p, p,
							missing ? soot * .21f : copper * ( j > 1 ? .65f : .31f ), Metal );
		}
	}

	// The cavity belongs to the room. These faces leave with the flap.
	// Keep all rear wood within the 5 cm thickness of the existing stiles.
	void reverse( const Leaf& item ) const {
		const float s = item.hand;
		const float l = s < 0 ? -outer : seam, r = s < 0 ? -seam : outer;
		const float a = s < 0 ? -last : first, b = s < 0 ? -first : last;
		const float back = seat + 3.5f, bed = back - 1;
		const auto age = environment::Upkeep::existing( stock );
		const V3 oakBack = oak * ( .75f + .36f * stock.unit( 72 + item.slot ) );
		const V3 rail = oakBack * ( 1.3f - .23f * age.deposit );
		auto wood = [&]( float u, float v, float lo, float hi, float d, V3 tint ) {
			mason.face( at( u, d, lo ), at( u, d, hi ), at( v, d, hi ), at( v, d, lo ), tint, Wood );
		};
		wood( l, a, bottom, top, back, rail );
		wood( b, r, bottom, top, back, rail * .85f );
		wood( a, b, head, top, back, rail * 1.15f );
		wood( a, b, bottom, 31.4f, back, rail * .72f );
		wood( a, b, 121.5f, 144.5f, back, rail );
		// Close the toes. At a damaged arris the dark bottom rail is
		// visible behind the board. Keep the original meeting bevel.
		const float face = seat - 1.5f;
		const V3 edge = oakBack * .48f;
		front( a, b, bottom, 10, bed, edge, Wood );
		sill( b, a, bed, back, bottom, 0, edge, Wood );
		sill( s < 0 ? a : r, s < 0 ? l : b, face, back, bottom, 0, edge, Wood );
		const float bead = s * ( seam + 2.5f );
		sill( s < 0 ? bead : a, s < 0 ? b : bead, face, back, bottom, 0, edge, Wood );
		const float bevelL = s < 0 ? bead : l, bevelR = s < 0 ? r : bead;
		mason.face( at( bevelR, s < 0 ? face + 2.5f : face, bottom ),
					at( bevelL, s < 0 ? face : face + 2.5f, bottom ), at( bevelL, back, bottom ),
					at( bevelR, back, bottom ), edge, Wood );
		auto panel = [&]( float low, float high ) {
			const unsigned n = range ? 1 : 4 + stock.pick( 302, 2 );
			for ( unsigned j = 0; j < n; ++j ) {
				const float u = a + ( b - a ) * j / n;
				const float v = a + ( b - a ) * ( j + 1 ) / n;
				const unsigned index = 6 * item.slot + ( s > 0 ? j : n - j - 1 );
				const bool renewed = !range && stock.pick( 65, 25 ) == index;
				wood( u, v, low, high, bed,
					  oakBack * ( renewed ? 1.45f : .73f + .26f * stock.unit( 610 + index ) ) );
			}
			// Compression runs uphill from the hanging stile to the meeting stile.
			const float run = 10.25f;
			const float from = s < 0 ? a : b - run, to = s < 0 ? b - run : a;
			const V3 p = at( from, back, low ), q = at( to, back, high ), u = across() * run;
			mason.face( p, q, q + u, p + u, rail * 1.23f, Wood );
			if ( !range ) {
				sill( a, b, bed, back, low, 0, rail * 1.32f, Wood );
				sill( b, a, bed, back, high, 0, oakBack * .6f, Wood );
				mason.face( p - into, q - into, q, p, rail * .7f, Wood );
				mason.face( p + u, q + u, q + u - into, p + u - into, rail * .86f, Wood );
			}
		};
		panel( 31.4f, 121.5f );
		panel( 144.5f, head );
	}

	void leaf( const Leaf& item ) const {
		const float s = item.hand;
		const float face = seat - 1.5f, back = seat + 3.5f;
		const V3 tone = coat * ( .88f + .22f * stock.unit( 72 + item.slot ) );
		const V3 bright = tone * 1.37f;
		const float bead = seam + 2.5f;
		front( s * bead, s * first, bottom, top, face, bright, Wood );
		if ( s < 0 )
			edge( -bead, -seam, face, face + 2.5f, bottom, top, tone * .51f, Wood );
		else
			edge( seam, bead, face + 2.5f, face, bottom, top, bright * 1.32f, Wood );
		front( s * last, s * outer, bottom, top, face, bright * .86f, Wood );
		front( s * first, s * last, head, top, face, bright * 1.12f, Wood );
		if ( range < 2 ) {
			const float l = s < 0 ? -outer : seam, r = s < 0 ? -seam : outer;
			const float a = s < 0 ? -last : first, b = s < 0 ? -first : last;
			edge( l, l, back, s > 0 ? face + 2.5f : face, bottom, top, tone * .67f, Wood );
			edge( r, r, s < 0 ? face + 2.5f : face, back, bottom, top, tone * .67f, Wood );
			edge( a, a, face, back, bottom, head, bright * .71f, Wood );
			edge( b, b, back, face, bottom, head, bright * .56f, Wood );
			sill( b, a, face, back, head, 0, tone * .56f, Wood );
			const float left = s < 0 ? l : bead, right = s < 0 ? -bead : r;
			sill( left, right, face, back, top, 0, tone, Wood );
			if ( s < 0 )
				mason.face( at( right, face, top ), at( r, face + 2.5f, top ), at( r, back, top ),
							at( right, back, top ), bright, Wood );
			else
				mason.face( at( l, face + 2.5f, top ), at( left, face, top ), at( left, back, top ),
							at( l, back, top ), bright, Wood );
			boarding( item, tone );
		} else
			front( s * first, s * last, bottom, head, seat + .5f, tone * .85f, Wood );
		for ( unsigned i = 0; i < 3; ++i )
			band( item, bands[i], i );
		if ( range || item.slot != stock.pick( 421, 2 ) )
			return;
		// Palm-wide drop handle. The two feet enter the meeting stile.
		const float pull = s * 8.25f;
		const V3 bar = across() * 1.6f, depth = into * 1.7f;
		for ( float h : { 115.f, 136.f } )
			mason.cuboid( at( pull, seat - 5, h ), bar, into * 4.5f, V3{ 0, 0, 1.8f }, iron, Metal );
		mason.cuboid( at( pull, seat - 9, 125.5f ), bar * 1.3f, depth, V3{ 0, 0, 11.25f }, copper * .72f,
					  Metal );
	}
};
