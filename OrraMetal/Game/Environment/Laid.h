#pragma once
#ifndef __METAL_VERSION__
#include "Environment/Coursing.h"
#endif
// Placement is independent of drawing and simulation time. The ground,
// dressing, fluid solver and ray query must all describe the same unit.
namespace orra::fabrication {
enum Unit : unsigned {
	Whin,
	Cornish,
	Sett,
	Pennant,
	York,
	Cleft,
	Kiln,
	StockBrick,
	Pine,
	Oak,
	SlateRoof,
	Rag,
	Dust,
	Lime,
	Clay,
	Wort,
	Pointing,
	Sand,
	Grit,
	Silt,
	Asphalt,
	WoodBlock,
	TarBlock,
	Macadam,
	Iron,
	Oxide,
	Flint,
	Engineering,
	BrickDust,
	Ash,
	Grease,
	Stable
};
struct Lot {
	unsigned stock, fines;
	float years, distress, dustMm, polishing, patch;
	unsigned variation;
};
#ifdef __METAL_VERSION__
using namespace metal;
using V2 = float2;
#else
using std::abs;
using std::floor;
using std::max;
using std::min;
#endif
inline int district( int x, int y ) {
	if ( x >= -1 && x <= 1 && y >= -1 && y <= 0 )
		return 0;
	if ( x < 0 )
		return y >= 0 ? 3 : 4;
	if ( x >= 2 && abs( y ) <= 2 && ( x > 2 || y == 0 ) )
		return 1;
	return y >= 1 ? 2 : y < 0 ? 5 : 1;
}
inline float clip( float v ) {
	return max( 0.f, min( 1.f, v ) );
}
inline unsigned ward( int x, int y ) {
	return permute( 0x851bb833u ^ unsigned( x ) * 0x5a43ae93u ^ unsigned( y ) * 0x8209089bu );
}
inline unsigned road( int trade, unsigned bay, float cut, bool repair ) {
	// A relaid trench cuts through the prevailing lot. The spare setts
	// are frequently reclaimed from a neighbouring street.
	if ( repair )
		return cut < .14f ? Engineering : cut < .61f ? Sett : Whin;
	const float campaign = grain( bay, 53 );
	if ( trade == 1 )
		return cut < .68f ? Whin : cut < .92f ? Pennant : Sett;
	if ( trade == 2 && campaign < .64f )
		return Macadam;
	if ( trade == 3 )
		return cut < .32f ? Flint : cut < .91f ? Sett : Whin;
	if ( trade == 4 && campaign < .52f )
		return cut < .84f ? WoodBlock : TarBlock;
	if ( trade == 5 && campaign < .32f )
		return Asphalt;
	if ( trade == 5 && campaign < .76f )
		return cut < .73f ? TarBlock : WoodBlock;
	return cut < .08f ? Cornish : cut < .36f ? Whin : cut < .81f ? Sett : Pennant;
}
// Original losses at commissioning. A missing sett still owns its
// address. It exposes the bedding here and is cut to it by surface().
// Only the course address selects an omission, never a point inside it.
// Apply only to discrete paving, after rejecting continuous surfacing.
inline bool missing( street::course::Stone s ) {
	if ( s.kind != street::course::Setts )
		return false;
	const unsigned col = s.address.first & 0x0fffffffu;
	const unsigned row = s.address.second & 0x0fffffffu;
	// Isolated removals, and less common runs of one to three adjacent
	// units at a break in the foundation. Integer domains keep signed
	// addresses identical in native and fast Metal arithmetic.
	if ( ( permute( s.grain ^ 0xe3394f89u ) & 4095u ) < 19u )
		return true;
	const unsigned group =
		permute( ( s.address.first & 0xfffffff8u ) ^ permute( ( row & 0xfffffffcu ) + 0x2315a4e1u ) );
	if ( ( group & 1023u ) >= 104u )
		return false;
	const unsigned first = ( group >> 10u ) % 6u;
	const unsigned span = 1u + ( ( group >> 17u ) % 3u );
	return ( row & 3u ) == ( group >> 30u ) && ( col & 7u ) - first < span;
}
// Neighbouring units arrive in consignments. Interpolate an integer
// field in laid courses, not floating point fragment space. The low
// address bits are rings, so the unsigned arithmetic crosses zero.
// Half-cell samples avoid assigning a seam to a whole row. Limit the
// exponents to [1,6]. The largest weighted sum fits in 30 bits.
inline unsigned supply( Address a, unsigned along, unsigned across, unsigned salt ) {
	const unsigned u = a.first & 0x0fffffffu, v = a.second & 0x0fffffffu;
	const unsigned nx = 1u << along, ny = 1u << across;
	const unsigned x = u >> along, y = v >> across;
	const unsigned xx = ( x + 1u ) & ( 0x0fffffffu >> along );
	const unsigned yy = ( y + 1u ) & ( 0x0fffffffu >> across );
	const unsigned fx = 2u * ( u & ( nx - 1u ) ) + 1u;
	const unsigned fy = 2u * ( v & ( ny - 1u ) ) + 1u;
	const unsigned phase = ( a.first >> 28 ) ^ salt;
	const unsigned k0 = permute( y ^ phase ), k1 = permute( yy ^ phase );
	const unsigned lo = ( 2u * nx - fx ) * ( permute( k0 ^ x ) >> 16u ) + fx * ( permute( k0 ^ xx ) >> 16u );
	const unsigned hi = ( 2u * nx - fx ) * ( permute( k1 ^ x ) >> 16u ) + fx * ( permute( k1 ^ xx ) >> 16u );
	return ( ( 2u * ny - fy ) * lo + fy * hi ) >> ( along + across + 2u );
}
// Fine material is an initial condition of this placement. Select it
// once per layer address, independently of the point used to query it.
// The mechanical state subsequently owns any addition or loss.
inline unsigned streetSoil( street::course::Stone s, unsigned field, int trade, bool repaired, bool joint,
							bool absent ) {
	const unsigned h = permute( s.grain ^ 0x604231aeu ) >> 16;
	const unsigned weather = supply( s.address, 2, 4, 0xd1b0b3a5u );
	const unsigned local = ( 5u * field + 2u * weather + h ) >> 3;
	if ( absent )
		return local < 27400u ? Clay : local < 36100u ? Grit : ( trade == 1 ? Silt : Ash );
	// Rubble in the filled joints comes from the bedding or the yard.
	// Keep one constituent on both sides of a particular cut.
	if ( joint ) {
		if ( trade == 1 && local < 34700u )
			return Silt;
		if ( repaired && local > 39670u )
			return BrickDust;
		if ( trade == 4 && weather > 40769u )
			return Stable;
		if ( trade == 2 && weather < 23687u )
			return Wort;
		if ( local < 19661u )
			return Grit;
		if ( local < 38666u )
			return Clay;
		if ( weather > 44214u )
			return Ash;
		if ( h < 18612u )
			return Dust;
		return Grit;
	}
	if ( repaired && h < 24400u && local > 29960u )
		return BrickDust;
	if ( trade == 1 && local < 25200u )
		return Silt;
	if ( trade == 2 && local > 46400u )
		return Wort;
	if ( trade == 4 && local > 40100u )
		return Stable;
	if ( local < 17300u )
		return Grit;
	if ( local < 26500u )
		return Clay;
	if ( local < 31400u )
		return h < 12021u ? Grit : Dust;
	if ( local < 39900u )
		return h < 17761u ? Ash : Dust;
	if ( local < 47300u )
		return Stable;
	return Clay;
}

// Fallout and sweeping use the common street frame. Samples on a
// paving seam have exactly the same background supply. This field is
// recorded at installation, before the simulation transfers anything.
// Every period is a power of two centimetres. Signed stations cross
// a parcel edge without a discontinuity or a different random stream.
inline float silt( V2 cm, float invPeriod, unsigned salt ) {
	V2 q = cm * invPeriod;
	const int x = int( floor( q.x ) ), y = int( floor( q.y ) );
	const unsigned ix = unsigned( x ), iy = unsigned( y );
	const auto a = permute( iy ^ salt ), b = permute( ( iy + 1u ) ^ salt );
	const float dx = q.x - float( x ), dy = q.y - float( y );
	const float u = dx * dx * ( 3.f - 2.f * dx ), v = dy * dy * ( 3.f - 2.f * dy );
	const float unit = 1.f / 65536.f;
	const float low =
		( 1.f - u ) * float( permute( a ^ ix ) >> 16u ) + u * float( permute( a ^ ( ix + 1u ) ) >> 16u );
	const float high =
		( 1.f - u ) * float( permute( b ^ ix ) >> 16u ) + u * float( permute( b ^ ( ix + 1u ) ) >> 16u );
	return ( ( 1.f - v ) * low + v * high ) * unit;
}
struct Dressing {
	float heightMm;
	float smear;
	float scavenged;
};
// The cross-pattern is carried by the same path as the groove. Wheel
// crowns clear a narrow strip, while the raised shoulder catches the
// debris and intermittent scuffs occur nearer the centre of the track.
inline Dressing sediment( V2 cm, const street::course::Tracks path, float age, float trap, float bank,
						  float wear, bool absent ) {
	using street::course::ease;
	const float wide = silt( cm, 1.f / 128.f, 0x0d5992b7u );
	const float turn = silt( cm, 1.f / 32.f, 0x37db8dadu );
	const float powder = silt( cm, 1.f / 8.f, 0x85a14e41u );
	const float tip = silt( cm, 1.f / 2.f, 0xf4014425u );
	const float track = path.lateralCm;
	const float lateral = track + ( turn - .5f ) * 5.f + ( powder - .5f ) * 1.6f;
	const float loaded = path.contact * ( .52f + .48f * age );
	const float score = 1.f - ease( 1.1f, 3.9f, abs( lateral ) );
	const float ground = ease( .36f, .74f, .51f * wide + .32f * turn + .17f * powder );
	const float sweep = ease( .18f, .75f, .32f * wide + .28f * turn + .18f * powder + .22f * tip );
	const float streak =
		( .24f + .76f * sweep ) * ( .12f + .88f * ( 1.f - ease( .4f, 3.3f, abs( abs( lateral ) - 5.6f ) ) ) );
	const float scour = clip( loaded * ( .52f + .40f * score + .24f * sweep ) );
	const float margin = max( bank * .74f, path.shoulder * ( .46f + .54f * sweep ) );
	const float fieldMm = ( .002f + ground * .169f + .072f * sweep * sweep ) * ( .25f + .75f * sweep ) *
						  ( .73f + .43f * wear + .56f * margin );
	const float drift = trap * ( .078f + .39f * sweep + .085f * wear + .16f * margin );
	const float scatterMm = .132f * path.contact * streak * ( .16f + .84f * turn );
	const float bottom = absent ? .24f + .63f * powder + .31f * tip : 0.f;
	return { fieldMm * ( 1.f - scour ) + scatterMm + drift + bottom, streak, scour };
}

// The margin is signed from the physical arris, positive inside.
// Mask continuous surfaces and fully absent stones before clipping.
// The projected width of a shaded bevel does not widen this boundary.
inline float beddingMarginCm( street::course::Stone s ) {
	return street::course::margin( s ).distanceCm;
}
inline float openCut() {
	return .53f;
}
inline bool bedding( street::course::Stone s ) {
	return beddingMarginCm( s ) < 0.f || s.fracture > openCut();
}
struct Aperture {
	bool valid;
	float distanceCm;
};
// Survey only. Invert the very same easing as the contact query.
// Return zero for a blind crack with no exposed underlying material.
inline float exposedWidthCm( street::course::Fissure cut ) {
	if ( !( cut.amount > openCut() ) )
		return 0.f;
	float inside = cut.coreCm, outside = cut.lipCm;
	for ( int i = 0; i < 22; ++i ) {
		cut.offsetCm = .5f * ( inside + outside );
		if ( street::course::strength( cut ) > openCut() )
			inside = cut.offsetCm;
		else
			outside = cut.offsetCm;
	}
	return outside;
}
// Signed transverse distance to the exposed union at the current Y.
// Overlapping cuts have no interior lip. Availability and sign are
// separate. Final ownership at a rounding tie stays with bedding().
inline Aperture fracture( street::course::Stone s ) {
	const auto pair = street::course::opening( s.kind, s.id, s.spanCm.x, s.offsetCm.x, s.offsetCm.y );
	const float a = exposedWidthCm( pair.root ), b = exposedWidthCm( pair.branch );
	const float u = pair.root.offsetCm, v = pair.branch.offsetCm;
	if ( !( a > 0.f ) )
		return { b > 0.f, b > 0.f ? abs( v ) - b : 0.f };
	if ( !( b > 0.f ) )
		return { true, abs( u ) - a };
	if ( abs( u - v ) > a + b )
		return { true, min( abs( u ) - a, abs( v ) - b ) };
	const float left = min( u - a, v - b ), right = max( u + a, v + b );
	return { true, max( left, -right ) };
}

struct Packing {
	float looseMm;
	float bedCm;
};
// Initial condition for a joint. Centimetres are a signed difference
// from the dressed bedding plane, including the loose top. The layer's
// millimetres occupy the upper part, never a second displacement. At
// an address limit both adjacent halves return to the same seat.
// A missing stone already has a recessed, slumped support with a toe.
inline Packing packing( V2 cm, street::course::Stone s, street::course::Damage scar, bool absent,
						float traffic ) {
	using street::course::ease;
	const auto side = street::course::margin( s );
	const float crevice = max( side.fill, ease( .24f, .88f, s.fracture ) );
	if ( !absent && !( crevice > 0.f ) )
		return {};
	const float longRun = silt( cm, 1.f / 16.f, 0x5f3a064du );
	const float clump = silt( cm, 1.f / 2.f, 0x94d02368u );
	const float fall = .16f + .56f * longRun + .28f * clump;
	const float mound = ease( .12f, .93f, ( fall - .16f ) * 1.18f );
	if ( absent ) {
		const auto hollow = street::course::socket( s );
		const float silt = .13f + .56f * hollow.bank + .71f * hollow.hollow;
		return { silt * ( 1.f - .91f * hollow.chip ) * mound, 0.f };
	}
	const V2 span = .5f * s.spanCm;
	const float outer = min( span.x - abs( s.offsetCm.x ), span.y - abs( s.offsetCm.y ) );
	const float left = ease( .015f, .49f, outer );
	const float width = ease( .21f, 1.68f, side.halfGapCm );
	const float intact = crevice * ( 1.f - .86f * scar.rubble );
	const float bias = .22f + .78f * width;
	const float clean = traffic * ( .44f + .56f * ( 1.f - longRun ) );
	const float pocket = intact * bias * ( 1.f - .64f * clean );
	const float mm = pocket * ( .11f + 1.63f * mound + .38f * clump );
	const float settled = .55f * ( longRun - .45f ) + .71f * ( clump - .46f ) - .21f * clean;
	return { mm, left * ( intact * bias * settled + .1f * mm ) };
}

// Evaluate this once per laid stone. The height query also uses
// this short path and never evaluates pigment, age or loose stock.
struct Site {
	V2 centre;
	int trade;
	unsigned block, repair;
	float patch;
	bool repaired;
};
inline Site placement( V2 worldCm, street::course::Stone s ) {
	const V2 centre =
		s.kind == street::course::Setts ? s.centreCm : worldCm - ( s.swap ? s.offsetCm.yx : s.offsetCm );
	// The full width of the street shares a supply. Each forecourt can
	// use its own stock and finishing, without a join at a parcel origin.
	const V2 location = centre + ( s.kind < street::course::Kerb ? V2{ 440.f, 440.f } : V2{ 0, 0 } );
	const int ax = street::course::courseIndex( location.x, 5000.f ),
			  ay = street::course::courseIndex( location.y, 5000.f );
	const int trade = district( ax, ay );
	const unsigned block = ward( ax, ay );

	const unsigned lot2 = ward( street::course::courseIndex( ( centre.x + 55.f ), 195.f ),
								street::course::courseIndex( ( centre.y + 74.f ), 181.f ) );
	const float patch = grain( lot2, 14 );
	const bool repaired = patch > .855f;
	return { centre, trade, block, lot2, patch, repaired };
}
inline bool continuous( Site site ) {
	const auto stock = road( site.trade, site.block, .5f, site.repaired );
	return stock == Asphalt || stock == Macadam;
}
struct Order {
	unsigned stock, spoils;
	bool repair;
};
inline Order contract( Site site, street::course::Stone s ) {
	const int trade = site.trade;
	const unsigned block = site.block;
	const bool repaired = site.repaired;
	// The assignment is coherent over both the supplier's parcel and
	// the smaller footprint of a relaid service cutting. Replacement
	// and weather do not share a seed. Keep the survey of flags, drains
	// and kerbs separate from the carriageway.
	const unsigned local = supply( s.address, 3, 4, 0xb989891eu );
	const unsigned spoils = supply( s.address, 3, 3, 0x70681f43u );
	const unsigned quarry = supply( s.address, 2, 2, 0x3409bbd7u );
	const unsigned spare = permute( s.grain ^ 0xa7826c41u ) >> 16;
	const auto campaign = road( trade, block, .5f, false );
	const bool repair = campaign == Asphalt || campaign == Macadam
							? repaired
							: ( ( supply( s.address, 2, 5, 0xf5463eb5u ) * 7u + spare ) >> 3 ) > 49300u;
	const unsigned face = spare < 4100u ? ( permute( s.id ^ 0x5617u ) >> 16 )
										: ( ( local * 10u + quarry * 4u + spare * 2u ) >> 4u );
	const float cut = clip( .50f + 1.27f * ( float( face ) * ( 1.f / 65536.f ) - .5f ) );
	unsigned stock = road( trade, block, cut, repair );
	return { stock, spoils, repair };
}

// A sett is dressed by its maker and then worn across an exposed face.
// Keep the plan cut, fracture, registration and height of the joint.
// This is the initial shape. It spends no later contact or erosion work.
inline street::course::Stone rounded( street::course::Stone s, Site site, float traffic ) {
	using street::course::ease;
	using street::course::unit;
	const auto edge = street::course::margin( s );
	if ( !( edge.distanceCm > 0.f ) || bedding( s ) )
		return s;
	const auto order = contract( site, s );
	const unsigned m = order.stock;
	if ( m == Asphalt || m == Macadam || m == WoodBlock || m == TarBlock )
		return s;
	// A new engineering brick keeps most of its sharp arris. Cleaved
	// flint is more likely to have a rolled shoulder or a high spot.
	const float nature = m == Engineering ? .16f
						 : m == Flint	  ? 1.f
						 : m == Pennant	  ? .54f
						 : m == Cornish	  ? .63f
										  : .80f;
	const float dressing = grain( s.grain, 234 );
	const float run = grain( site.repair, 231 );
	const float age = order.repair ? .16f + .52f * run : .68f + .32f * run;
	const float edgeWear = clip( nature * age * ( .28f + .86f * dressing + .41f * traffic ) );
	const float clean = ( 1.f - edge.chip ) * ( 1.f - 1.8f * min( .53f, s.fracture ) );
	const V2 t = s.offsetCm / s.spanCm;
	const float f = grain( s.id, 238 ) > .5f ? 1.f : -1.f;
	const float g = grain( s.id, 239 ) > .5f ? 1.f : -1.f;
	const float front = f * t.x + g * t.y;
	const float drift = 1.f + .37f * front;
	const float limit = .396f * min( s.spanCm.x, s.spanCm.y );
	const float radius = min( limit, ( .85f + .61f * edge.radiusCm + 2.12f * edgeWear ) * drift );
	const float d = clip( edge.distanceCm / radius );
	// The curved land runs up from the actual irregular cut, tangent
	// to the crown at the high end. A fresh scar interrupts the roll.
	const float edgeHeight = 1.f - d;
	const float heel = edgeHeight * edgeHeight;
	const float worn = .14f + .86f * edgeWear;
	const float roundness = clean * worn * ease( .01f, .65f, edge.distanceCm );
	const float joint = s.joint + ( heel - s.joint ) * roundness;
	const float rise = ( unit( s.id, 45 ) - .5f ) * .84f + .94f * ease( .86f, .999f, unit( s.id, 14 ) );
	const float press = ( 1.f - 4.f * t.x * t.x ) * ( 1.f - 4.f * t.y * t.y );
	const float peak = rise + s.tiltX * t.x + s.tiltY * t.y + .18f * press;
	const float loss = .55f * unit( s.id, 4 ) + .17f * unit( s.id, 13 ) - .35f;
	const float prior = ( .845f + loss * ( 1.f - s.joint ) ) * max( s.joint, s.fracture * .93f );
	const float next = ( .845f + loss * ( 1.f - joint ) ) * max( joint, s.fracture * .93f );
	// A worn top is rarely centred. Vary the axis, amount of retained
	// crown and local punch mark. A sheltered fresh corner stays square.
	const float centred = press * ( 1.f + .54f * front );
	const float stone = grain( s.grain, 244 );
	const float core = ( .10f + .67f * stone ) * centred - .25f - .09f * traffic;
	const float x = ( t.x - .44f * ( grain( s.grain, 240 ) - .5f ) ) * ( 3.1f + 2.9f * stone );
	const float y = ( t.y - .48f * ( grain( s.grain, 241 ) - .5f ) ) * ( 4.3f + 2.f * run );
	const float mark = street::course::island( x + .29f * y, y - .25f * x );
	const float cup = mark * ease( .66f, .97f, grain( s.grain, 243 ) ) * ( .32f + .47f * traffic );
	const float mask = clean * ( 1.f - joint ) * ease( .01f, .67f, edge.distanceCm );
	s.liftCm += ( s.joint - joint ) * peak + ( prior - next ) + mask * ( worn * core - nature * cup );
	s.joint = joint;
	return s;
}

inline Lot lot( V2 worldCm, street::course::Stone s ) {
	using street::course::ease;
	const auto site = placement( worldCm, s );
	const V2 centre = site.centre;
	const int trade = site.trade;
	const unsigned block = site.block, lot2 = site.repair;
	const float patch = site.patch;
	const bool repaired = site.repaired;
	const unsigned lot =
		ward( street::course::courseIndex( centre.x, 317.f ), street::course::courseIndex( centre.y, 403.f ) );
	const float age = clip( .47f * grain( lot, 22 ) + .38f * grain( block, 8 ) + .15f * grain( s.grain, 3 ) );
	const float years = ( repaired ? .25f + 4.f * grain( lot2, 19 ) : 7.f + 63.f * age );
	const float ware = grain( s.grain, 7 );
	if ( s.kind == street::course::Setts ) {
		const auto order = contract( site, s );
		const auto spoils = order.spoils;
		const bool repair = order.repair;
		unsigned stock = order.stock;
		const bool bound = stock == Asphalt || stock == Macadam;
		const bool absent = !bound && missing( s );
		const auto fracture = street::course::wear( s );
		const bool joint = !bound && ( absent || bedding( s ) );
		if ( joint )
			stock = absent || patch > .32f ? Sand : Pointing;
		const auto path = street::course::tracks( worldCm );
		const float lane = abs( path.lateralCm );
		const float rim = path.contact * ( 1.f - ease( 1.25f, 4.7f, lane ) );
		const float wheel = path.contact * ( .65f + .35f * age );
		const float scar = bound ? 0.f : max( s.fracture, max( s.broken, fracture.broken ) );
		const float loss = absent ? 1.f : clip( .10f * ware + .25f * age + .3f * wheel + .63f * scar );
		const float polish =
			joint ? 0.f
				  : clip( .06f + .14f * age + .58f * wheel + .26f * rim - .23f * scar + .16f * ( ware - .5f ) );
		const float trap = bound ? 0.f : max( s.joint, max( fracture.fines, joint ? 1.f : 0.f ) );
		const float bank = ease( 270.f, 377.f, s.edge );
		const auto fall = sediment( worldCm, path, age, trap, bank, ware, absent );
		const auto packed = bound ? Packing{} : packing( worldCm, s, fracture, absent, path.contact );
		const float mm = fall.heightMm + packed.looseMm;
		const unsigned debris = streetSoil( s, spoils, trade, repair, joint, absent );
		const float placedYears = repair ? .25f + 4.f * grain( lot2, 19 ) : 7.f + 63.f * age;
		return { stock, debris, placedYears, loss, mm, polish, repair ? 1.f : 0.f, s.grain };
	}
	const bool flag = s.kind == street::course::Flags, kerb = s.kind == street::course::Kerb;
	const bool channel = s.kind == street::course::Channel;
	const float cut = .81f * grain( s.grain, 9 ) + .19f * grain( lot, 11 );
	unsigned stock = flag	   ? ( repaired		? Rag
								   : trade == 1 ? ( cut < .71f ? Cleft : Pennant )
								   : cut < .74f ? York
												: Cleft )
					 : kerb	   ? ( cut < .25f ? Cornish : Sett )
					 : channel ? ( cut < .72f ? Whin : Sett )
							   : road( trade, block, cut, repaired );
	const bool bound = stock == Asphalt || stock == Macadam;
	const bool joint = !bound && bedding( s );
	if ( joint )
		stock = channel || kerb || patch < .32f ? Pointing : Sand;
	const float t = grain( s.grain, 31 );
	const float track = abs( abs( s.edge - 160.f ) - 72.f );
	const float carts = ( 1.f - ease( 5.f, 29.f, track ) ) * ease( .23f, .62f, age );
	const float walk = ( 1.f - ease( 19.f, 104.f, abs( s.edge - 572.f ) ) ) * ( .36f + .55f * age );
	const float worn = max( carts, walk );
	const float broken = clip( ( .08f + .48f * ware + .25f * age + .36f * worn ) * ( .39f + age ) +
							   .25f * s.fracture + .16f * s.broken );
	const float polished = joint ? 0.f : clip( .54f * worn + .31f * age + .28f * t - .24f * s.joint );
	const float bank = 1.f - ease( 18.f, 88.f, abs( s.edge - 411.f ) );
	const float dirt = ( .34f + .57f * grain( lot2, 13 ) ) * ( 1.f - .67f * polished );
	const float pocket = max( s.joint, s.fracture );
	const float dust = dirt * ( .016f + .082f * ware + .57f * bank + .69f * pocket + .32f * broken * broken );
	const unsigned material = trade == 1				 ? ( channel ? Silt : ( t < .48f ? Dust : Grit ) )
							  : trade == 2				 ? ( t < .61f ? Clay : Wort )
							  : trade == 4				 ? ( t < .56f ? Stable : BrickDust )
							  : repaired && t > .46f	 ? BrickDust
							  : channel					 ? ( t > .59f ? Silt : Ash )
							  : t < .15f && track < 41.f ? Stable
							  : ware > .69f				 ? Grit
							  : t < .61f				 ? Clay
														 : Dust;
	return { stock, material, years, broken, dust, polished, repaired ? 1.f : 0.f, s.grain };
}
} // namespace orra::fabrication

// The initial quarry shape is cut within the space left by the two
// neighbouring shoulders. Keep the row witness and lot even when only
// the bedding is visible. A unit can lose much of one end. An edge may
// also bow into one corner, independent of the cleave across the top.
namespace orra::street::course {
inline float backset( float across, float breadth, unsigned word, float rounded, float riven ) {
	const float lean = ( fraction8( word, 0 ) - .5f ) * .68f;
	const float u = across - lean;
	const float skew = ( fraction8( word, 8 ) - .5f ) * .75f;
	const float bowed = u * u * ( .72f + skew * across );
	const float plane = max( 0.f, abs( u + skew ) - .44f );
	const float cut = ease( .48f, .96f, fraction8( word, 16 ) + .12f * riven );
	const float bit = max( 0.f, .61f - 1.52f * abs( across + 1.3f * skew ) );
	const float face = ( .06f + .56f * cut ) * rounded;
	return min( .22f * breadth,
				min( breadth, 15.f ) * ( face * .064f + rounded * ( .091f * bowed + .080f * plane ) +
										 riven * cut * ( .15f * bit + .055f * ( 1.f + across * lean ) ) ) );
}

inline Stone at( V2 cm ) {
	auto s = blank( cm );
	if ( s.kind != Setts || s.edge >= 383.f || fabrication::missing( s ) )
		return s;
	const auto site = fabrication::placement( cm, s );
	const auto order = fabrication::contract( site, s );
	const auto stock = order.stock;
	using namespace orra::fabrication;
	if ( stock == Macadam || stock == Asphalt || stock == WoodBlock || stock == TarBlock ||
		 stock == Engineering )
		return s;

	// Coarse, partly dressed batches and relaid cuts. A worn round
	// stone is distinct from a straight sett with a battered corner.
	const float lot = float( order.spoils ) * ( 1.f / 65535.f );
	const float rough = ease( .25f, .88f, lot + .11f * ( unit( s.grain, 316 ) - .5f ) );
	const float stone = stock == Flint ? 1.f : stock == Pennant ? .55f : stock == Cornish ? .68f : .83f;
	const float taper = 1.f - ease( 336.f, 383.f, s.edge );
	const float condition = ( order.repair ? .32f : 1.f ) * taper * stone;
	const float roundRun = ease( .10f, .87f, .52f * rough + .57f * unit( s.grain, 318 ) );
	const float oval = condition * ( .11f + .94f * roundRun );
	const float split = condition * ease( .54f, .96f, unit( s.grain, 317 ) + .21f * rough );
	const V2 t = s.offsetCm / s.spanCm;
	const V2 scale = 2.f * t;
	const V2 neg{ backset( scale.y, s.spanCm.x, mixKey( s.id ^ 0x2587a8f9u ), oval, split ),
				  backset( scale.x, s.spanCm.y, mixKey( s.id ^ 0x7fd150b3u ), oval, split ) };
	const V2 pos{ backset( scale.y, s.spanCm.x, mixKey( s.id ^ 0x91dc144bu ), oval, split ),
				  backset( scale.x, s.spanCm.y, mixKey( s.id ^ 0xc4031a29u ), oval, split ) };
	auto m = s.boundary;
	const V2 span = .5f * s.spanCm;
	const V2 lo = span + s.offsetCm, hi = span - s.offsetCm;
	m.negativeCm += neg;
	m.positiveCm += pos;
	const V2 a = lo - m.negativeCm, b = hi - m.positiveCm;
	const float x = min( a.x, b.x ), y = min( a.y, b.y );
	const float corner = unit( s.id, 322 ) > .5f ? t.x + t.y : t.x - t.y;
	const float limit = .433f * min( s.spanCm.x, s.spanCm.y );
	const float radius =
		min( limit, m.radiusCm + min( 2.67f, .25f * s.spanCm.y ) * oval * ( 1.f + .69f * corner ) );
	const float ax = max( 0.f, radius - x ), ay = max( 0.f, radius - y );
	const float border = max( min( x, y ), radius ) - sqrt( ax * ax + ay * ay );
	const float inset = min( min( lo.x, hi.x ), min( lo.y, hi.y ) );
	const float d = min( m.distanceCm, border );
	m.distanceCm = d;
	m.halfGapCm = max( 0.f, inset - d );
	m.fill = 1.f - ease( -.15f, .17f, d );
	m.radiusCm = radius;
	const float witness = .29f + .19f * unit( s.id, 8 );
	s.boundary = m;
	s.distCm = d + witness;
	const float joint = 1.f - ease( -.02f, .67f + .72f * radius, d );
	const float weather = .55f * unit( s.id, 4 ) + .17f * unit( s.id, 13 ) - .35f;
	const float before = ( .845f + weather * ( 1.f - s.joint ) ) * max( s.joint, .93f * s.fracture );
	const float after = ( .845f + weather * ( 1.f - joint ) ) * max( joint, .93f * s.fracture );
	const float bump = ( 1.f - scale.x * scale.x ) * ( 1.f - scale.y * scale.y );
	const float rise = ( unit( s.id, 45 ) - .5f ) * .84f + .94f * ease( .86f, .999f, unit( s.id, 14 ) );
	const float finish = rise + s.tiltX * t.x + s.tiltY * t.y + .18f * bump;
	// A slipped stone pivots around one shoulder of the depression.
	// The event is shared by neighbours, its bearing is individual.
	const float drag = ( unit( s.id, 319 ) - .5f ) * 1.38f;
	const float gouge = ease( .70f, .965f, unit( s.id, 320 ) + .18f * rough );
	const float shoulder = ( unit( s.grain, 321 ) > .5f ? scale.y : -scale.y );
	const float lean = ( .3f + .73f * rough ) * ( drag * scale.x + .71f * shoulder );
	const float release = oval * ( .41f * bump + lean ) +
						  condition * gouge * ( ( drag < 0.f ? -1.27f : 1.61f ) + .83f * shoulder );
	const float intact = ( 1.f - joint ) * ( 1.f - .91f * s.fracture );
	s.liftCm += ( s.joint - joint ) * finish + ( before - after ) + release * intact;
	s.joint = joint;
	return s;
}
} // namespace orra::street::course

namespace orra::street {
inline float surface( V2 absoluteCm ) {
	const auto crown = profile( absoluteCm );
	const auto stone = course::at( absoluteCm );
	const float base = course::height( crown.heightCm, stone.liftCm );
	if ( stone.kind != course::Setts )
		return base;
	const auto site = fabrication::placement( absoluteCm, stone );
	if ( fabrication::continuous( site ) )
		return course::continuous( crown.heightCm, absoluteCm );
	const bool absent = fabrication::missing( stone );
	const float shoulder = 1.f - course::ease( 336.f, 383.f, stone.edge );
	const float traffic = course::tracks( absoluteCm ).contact;
	const auto worn = absent ? stone : fabrication::rounded( stone, site, traffic );
	const float block = absent ? course::bedLoss( stone ) : course::tipped( worn );
	const float fill =
		absent ? 0.f : fabrication::packing( absoluteCm, stone, course::wear( stone ), false, traffic ).bedCm;
	const float z = course::height( crown.heightCm, worn.liftCm );
	const float dressed = base + shoulder * ( z - base );
	return course::displaced( dressed, shoulder * ( course::cambers( absoluteCm ) + block + fill ) );
}
} // namespace orra::street
