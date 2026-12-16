#pragma once
#ifndef __METAL_VERSION__
#include "Coursing.h"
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
inline Lot lot( V2 worldCm, street::course::Stone s ) {
	using street::course::ease;
	const V2 centre =
		s.kind == street::course::Setts ? s.centreCm : worldCm - ( s.swap ? s.offsetCm.yx : s.offsetCm );
	// The full width of the street shares a supply. Each forecourt can
	// use its own stock and finishing, without a join at a parcel origin.
	const V2 location = centre + ( s.kind < street::course::Kerb ? V2{ 440.f, 440.f } : V2{ 0, 0 } );
	const int ax = street::course::courseIndex( location.x, 5000.f ),
			  ay = street::course::courseIndex( location.y, 5000.f );
	const int trade = district( ax, ay );
	const unsigned block = ward( ax, ay );
	const unsigned lot =
		ward( street::course::courseIndex( centre.x, 317.f ), street::course::courseIndex( centre.y, 403.f ) );
	const unsigned lot2 = ward( street::course::courseIndex( ( centre.x + 55.f ), 195.f ),
								street::course::courseIndex( ( centre.y + 74.f ), 181.f ) );
	const float patch = grain( lot2, 14 );
	const bool repaired = patch > .855f;
	const float age = clip( .47f * grain( lot, 22 ) + .38f * grain( block, 8 ) + .15f * grain( s.grain, 3 ) );
	const float years = ( repaired ? .25f + 4.f * grain( lot2, 19 ) : 7.f + 63.f * age );
	const float ware = grain( s.grain, 7 );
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
	const bool joint = !bound && ( s.distCm < ( .29f + .19f * grain( s.id, 8 ) ) || s.fracture > .53f );
	if ( !bound && missing( s ) )
		stock = Sand;
	else if ( joint )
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

namespace orra::street {
inline float surface( V2 absoluteCm ) {
	const auto crown = profile( absoluteCm );
	const auto stone = course::at( absoluteCm );
	const float base = course::height( crown.heightCm, stone.liftCm );
	if ( stone.kind != course::Setts )
		return base;
	const auto stock = fabrication::lot( absoluteCm, stone ).stock;
	const bool bound = stock == fabrication::Asphalt || stock == fabrication::Macadam;
	if ( bound )
		return course::continuous( crown.heightCm, absoluteCm );
	const float block = fabrication::missing( stone ) ? course::bedLoss( stone ) : course::tipped( stone );
	// Leave both gutter profiles, drain mouths, kerbs and flags unchanged.
	const float shoulder = 1.f - course::ease( 336.f, 383.f, stone.edge );
	return course::displaced( base, shoulder * ( course::cambers( absoluteCm ) + block ) );
}
} // namespace orra::street
