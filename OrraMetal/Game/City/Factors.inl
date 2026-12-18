// The intake below the lucam and its opposite loading pair remain full
// height. The clerk and storage rooms share the same projecting frame.
// Coordinates are on one signed frontage in order west to east.
enum class BayUse : uint8_t { Freight, Office, Grille, Blind, Vent };
struct StorePlan {
	Variation loft;
	std::array<BayUse, 9> bays;
	int principal;
};
StorePlan arrangeStore( V3 deck, float pump ) const {
	const auto attic = placement( City::source.uuid, deck ).part( 0x4c4f4654u );
	const auto deed = placement( resources::Factors::Canal.uuid, deck );
	const int first = pump > 0 && pump < deck.x ? 0 : -3;
	const int principal = first + int( attic.pick( 2, pump ? 4 : 7 ) );
	const int hand = principal == 0 ? ( deed.pick( 710, 2 ) ? 1 : -1 ) : ( principal < 0 ? 1 : -1 );
	const int opposite = hand * ( 2 + int( deed.pick( 711, 3 ) ) );
	const int clerk = principal ? 0 : ( deed.pick( 712, 2 ) ? 1 : -1 );
	StorePlan plan{ attic, {}, principal };
	plan.bays.fill( BayUse::Grille );
	plan.bays[principal + 4] = plan.bays[opposite + 4] = BayUse::Freight;
	plan.bays[clerk + 4] = BayUse::Office;
	// Blocking an opening leaves its arch intact. Put a ventilator
	// beside the engine, or beside a shutter on an unpowered frontage.
	auto convert = [&]( int from, int step, BayUse use ) {
		for ( int k = 0; k < 9; ++k ) {
			auto& place = plan.bays[( from + 4 + k * step + 9 ) % 9];
			if ( place == BayUse::Grille ) {
				place = use;
				return;
			}
		}
	};
	convert( pump > 0 ? ( pump < deck.x ? -3 : 3 ) : opposite - hand, -hand, BayUse::Vent );
	convert( int( deed.pick( 715, 9 ) ) - 4, hand, BayUse::Blind );
	if ( deed.pick( 717, 4 ) == 0 )
		convert( int( deed.pick( 716, 9 ) ) - 4, -hand, BayUse::Blind );
	if ( deed.pick( 718, 2 ) )
		convert( principal + hand, hand, BayUse::Vent );
	return plan;
}
#include "Game/City/Sill.inl"

void factorsBay( float x, int range, BayUse use, unsigned address ) {
	if ( use == BayUse::Freight ) {
		loadingBay( x, range, address );
		return;
	}
	const auto& kit = resources::Factors::Canal;
	const auto& d = kit.data;
	const V3 foot{ x, 3536, 0 }, depth{ 0, 1, 0 }, up{ 0, 0, 1 }, width{ 1, 0, 0 };
	const auto stock = placement( kit.uuid, foot );
	const auto condition = environment::Upkeep::existing( stock );
	const bool close = !range, solid = range < 2, office = use == BayUse::Office;
	const bool vent = use == BayUse::Vent, blind = use == BayUse::Blind;
	const auto start = mesh.indices.size();
	const V3 pier = d.blue * ( .9f + .4f * stock.unit( 13 ) );
	const V3 ring = stock.pick( 14, 3 ) ? d.clay : d.blue;
	const V3 paint =
		( stock.pick( 15, 2 ) ? d.board : V3{ .047f, .106f, .085f } ) * ( 1.f - .31f * condition.deposit );
	const V3 dressed = d.stone * ( .7f + .2f * stock.unit( 16 ) );
	const float spring = d.spring + ( vent ? 20.f : 0.f ), r = d.radius;
	const float sill = office ? 0.f : ( vent ? 134.f : 68.f );
	const float stop = blind ? 20.f : 42.f;
	auto at = [&]( float u, float y, float z ) { return foot + V3{ u, y, z }; };
	auto panel = [&]( float l, float h, float bottom, float top, float y, V3 color, int mat ) {
		face( at( l, y, bottom ), at( h, y, bottom ), at( h, y, top ), at( l, y, top ), color, mat );
	};
	// The extrados sweeps a compressed ellipse. Each order shares
	// the springing and curvature across viewing distances.
	auto curve = [&]( float t, float y, float offset ) {
		const float a = ( t - .5f ) * pi;
		return at( ( r + offset ) * sinf( a ), y, spring + ( d.lift + offset ) * std::max( 0.f, cosf( a ) ) );
	};
	const int count = close ? 13 : range == 1 ? 9 : range == 2 ? 5 : 3;
	const V3 stopColour = blind ? d.clay * ( .6f + .32f * stock.unit( 19 ) ) : d.pitch * .36f;
	const int stopMatter = blind ? Brick : Wood;
	{
		const auto a = at( -113, 0, 0 ), b = at( 113, 0, 0 );
		const V3 rise = up * 342, back = depth * 47.5f, joint = depth * 3, cap = up * spring;
		face( a, a + cap, a + cap + back, a + back, pier, Brick );
		face( b, b + back, b + cap + back, b + cap, pier, Brick );
		face( a + cap + joint, a + rise + joint, a + rise + back, a + cap + back, pier, Brick );
		face( b + cap + joint, b + cap + back, b + rise + back, b + rise + joint, pier, Brick );
		face( a + rise + joint, b + rise + joint, b + rise + back, a + rise + back, dressed, Stone );
	}
	// The joint line at the head ends below the sill of the upper storey.
	for ( int j = 0; j < count; ++j ) {
		const float t = float( j ) / count, u = float( j + 1 ) / count;
		const bool key = j == count / 2;
		const V3 a = curve( t, 3, 0 ), b = curve( u, 3, 0 );
		const V3 l = curve( t, 3, d.ring ), h = curve( u, 3, d.ring );
		const V3 topLeft{ l.x, l.y, 342 }, topRight{ h.x, h.y, 342 };
		const V3 block = key ? dressed : ring * ( .72f + .48f * stock.unit( 31 + j ) );
		face( l, h, topRight, topLeft, pier, Brick );
		face( a, curve( t, stop, 0 ), curve( u, stop, 0 ), b, pier * .63f, Brick );
		face( a, b, h, l, block, key ? Stone : Brick );
		face( at( 0, stop, spring ), curve( u, stop, 0 ), curve( t, stop, 0 ), curve( t, stop, 0 ), stopColour,
			  stopMatter );
		if ( !close )
			continue;
		const float lip = key ? 3.f : ( 1.45f + .94f * stock.unit( 80 + j ) );
		const float gap = .031f / count;
		const auto a0 = curve( t + gap, 3 - lip, 0 ), b0 = curve( u - gap, 3 - lip, 0 );
		const auto l0 = curve( t + gap, 3 - lip, d.ring ), h0 = curve( u - gap, 3 - lip, d.ring );
		face( a0, b0, h0, l0, block * ( 1.08f + .12f * stock.unit( 404 + j ) ), key ? Stone : Brick );
		face( a0, a0 + lip * depth, b0 + lip * depth, b0, pier, Brick );
		face( l0, h0, h0 + lip * depth, l0 + lip * depth, dressed * .55f, Stone );
		face( a0, l0, l0 + lip * depth, a0 + lip * depth, pier, Brick );
		face( b0, b0 + lip * depth, h0 + lip * depth, h0, pier, Brick );
	}
	for ( float side : { -1.f, 1.f } ) {
		float lo = side < 0 ? -113.f : r, hi = side < 0 ? -r : 113.f;
		panel( lo, hi, 0, spring - 14, 0, pier, Brick );
		panel( lo, hi, spring - 14, spring - 4, 0, dressed, Stone );
		panel( lo, hi, spring - 4, spring, 0, pier, Brick );
		panel( side < 0 ? -113.f : r + d.ring, side < 0 ? -r - d.ring : 113.f, spring, 342, 3, pier, Brick );
		const auto outer = at( side * r, 0, sill ), inner = at( side * r, 0, spring );
		{
			if ( !office ) {
				const auto l = at( side * r, 0, 0 ), h = at( side * r, 0, sill - 14 );
				if ( side < 0 )
					face( l, l + 3 * depth, h + 3 * depth, h, pier, Brick );
				else
					face( l, h, h + 3 * depth, l + 3 * depth, pier, Brick );
			}
			const auto shift = depth * stop;
			if ( side < 0 )
				face( outer, outer + shift, inner + shift, inner, pier * .68f, Brick );
			else
				face( outer, inner, inner + shift, outer + shift, pier * .68f, Brick );

			if ( side < 0 )
				face( inner, inner + 3 * depth, at( -113, 3, spring ), at( -113, 0, spring ), pier, Brick );
			else
				face( inner, at( 113, 0, spring ), at( 113, 3, spring ), inner + 3 * depth, pier, Brick );
		}
	}
	if ( vent && solid ) {
		const float crown = spring - 7;
		panel( -r, r, crown, spring, stop, stopColour, stopMatter );
		const V3 a = at( -r, stop, sill ), b = at( r, stop, sill ), high = up * ( crown - sill );
		const V3 cheek = depth * ( 47.5f - stop );
		face( a, b, b + cheek, a + cheek, dressed, Stone );
		face( a + high, a + high + cheek, b + high + cheek, b + high, dressed, Stone );
		face( a, a + cheek, a + cheek + high, a + high, dressed, Stone );
		face( b, b + high, b + high + cheek, b + cheek, dressed, Stone );
	} else
		panel( -r, r, sill, spring, stop, stopColour, stopMatter );
	// The kick rail and damp course run the full width of the closed
	// storage openings. The bottom grille is seated behind the sill.
	if ( !office ) {
		panel( -r, r, 0, sill - 14, 3, blind ? stopColour : pier * .91f, Brick );
		panel( -r, r, sill - 14, sill, 0, dressed * .82f, Stone );
		face( at( -r, 0, sill - 14 ), at( -r, 3, sill - 14 ), at( r, 3, sill - 14 ), at( r, 0, sill - 14 ),
			  pier, Brick );
		face( at( -r, 0, sill ), at( r, 0, sill ), at( r, stop, sill ), at( -r, stop, sill ), dressed, Stone );
		if ( solid && !blind ) {
			panel( -r, r, 10, 27, 1.f, oak * .67f, Wood );
			for ( float sign : { -1.f, 1.f } )
				panel( sign * 74 - 3, sign * 74 + 3, 8, 29, 0, iron, Metal );
		}
	}
	if ( office ) {
		const float base = 12.f, door = 55.f, head = 208.f;
		panel( -r, -door, 0, spring, 19, pier, Brick );
		panel( door, r, 0, spring, 19, pier, Brick );
		panel( -door, door, base, head, 24, paint, Wood );
		panel( -door, door, 0, base, 0, dressed, Stone );
		panel( -door, door, head, spring, 15, oak * .48f, Wood );
		face( at( -door, 0, base ), at( door, 0, base ), at( door, 24, base ), at( -door, 24, base ), dressed,
			  Stone );
		for ( float side : { -1.f, 1.f } ) {
			const auto toe = at( side * door, 0, 0 ), threshold = toe + base * up;
			if ( side < 0 )
				face( toe, threshold, threshold + 19 * depth, toe + 19 * depth, dressed, Stone );
			else
				face( toe, toe + 19 * depth, threshold + 19 * depth, threshold, dressed, Stone );
		}
		if ( solid ) {
			for ( float side : { -1.f, 1.f } ) {
				box( at( side * door, 20, 110 ), V3{ 9, 11, 196 }, oak, Wood );
				for ( float z : { 62.f, 155.f } ) {
					const V3 c = at( side * 23, 23, z );
					const float half = z > 120 ? 34 : 30;
					panel( side * 23 - 18, side * 23 + 18, z - half, z + half, 23, paint * .52f, Wood );
					if ( !close )
						continue;
					for ( float s : { -1.f, 1.f } ) {
						box( c + width * s * 18 - depth * 2, V3{ 2.5, 3, 2 * half }, paint * 1.3f, Wood );
						box( c + up * s * half - depth * 2, V3{ 38, 3, 2.5 }, paint * 1.12f, Wood );
					}
				}
			}
			const float side = stock.pick( 77, 2 ) ? -1.f : 1.f;
			box( at( side * 40, 19.5f, 115 ), V3{ 8, 9, 23 }, iron, Metal );
			spindle( at( side * 40, 12.7f, 116 ), 3.6f, 3.f, 7, copper, Metal );
		}
	}
	if ( !blind ) {
		// Independent vertical bars catch side light through the full
		// fan opening. A broken spoke retains its rivet at the spring.
		if ( solid ) {
			const V3 a = at( -r, 12, spring - 7 ), b = at( r, 12, spring - 7 );
			const V3 back = depth * 14, rise = up * 7, c = office ? dressed : iron;
			const int mat = office ? Stone : Metal;
			face( a, b, b + rise, a + rise, c, mat );
			face( b + back, a + back, a + back + rise, b + back + rise, c, mat );
			face( a + rise, b + rise, b + rise + back, a + rise + back, c, mat );
			face( b, a, a + back, b + back, c, mat );
		} else
			panel( -r, r, spring - 7, spring, 4.f, office ? dressed : iron, office ? Stone : Metal );
		if ( solid ) {
			for ( int j = 1; j < 8; ++j ) {
				const V3 start = at( 0, 20, spring );
				const V3 end = curve( j / 8.f, 20, 0 );
				const bool damaged = condition.lost == unsigned( j );
				const V3 span = end - start;
				beam( start + .04f * span, start + ( damaged ? .36f : 1.f ) * span, office ? 4.f : 2.66f,
					  office ? copper * .55f : iron );
			}
			box( at( 0, 20, spring ), V3{ 20, 8, 11 }, office ? copper : dressed, Metal );
		}
		if ( !office ) {
			const int bars = vent ? 4 : 6;
			const float dz = ( spring - 7 - sill ) / bars;
			for ( int j = 1; j <= bars; ++j ) {
				const float z = sill + dz * ( j - ( vent ? .56f : 0.f ) );
				if ( vent ) {
					const V3 a = at( -r, 27, z ), b = at( r, 27, z ), v = V3{ 0, 13, dz * .34f };
					const V3 drop = dz * ( solid ? .32f : .435f ) * up;
					face( a - drop, b - drop, b, a, paint * .67f, Wood );
					if ( solid )
						face( a, b, b + v, a + v, paint, Wood );
				} else if ( j < bars && ( solid || j % 2 == 1 ) ) {
					panel( -r, r, z - 1.9f, z + 1.9f, 19, iron * 1.3f, Metal );
				}
			}
			const int poles = vent ? 2 : ( close ? 7 : 3 );
			for ( int j = 1; j <= poles; ++j ) {
				const float u = r * ( 2.f * j / ( poles + 1 ) - 1 );
				const float rail = vent ? 26.f : 18.f;
				const V3 a = at( u, rail, sill ), b = at( u, rail, spring - 6 );
				if ( solid )
					beam( a, b, j == ( poles + 1 ) / 2 ? 5 : 3.5f, vent ? iron : dressed * .5f );
				else
					panel( u - 3, u + 3, sill, spring - 7, 17, dressed * .5f, Metal );
			}
		}
	} else if ( range < 3 )
		stoppedBay( foot, stop, stock, range );
	if ( solid )
		meshSolid( start, foot + V3{ 0, 23.75f, 171 }, { 226, 47.5f, 342 }, 0, Wood );
}
