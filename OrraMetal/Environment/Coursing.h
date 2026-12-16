#pragma once
#ifndef __METAL_VERSION__
#include "../StreetBed.h"
#include "Fabrication.h"
#endif
// Same registration for the cut stone, the rain receiver and the foot.
// Heights are relative to the paving datum. The large-scale bed and its
// continuous derivative above remain available to the broad solver.
namespace orra::street::course {
#ifndef __METAL_VERSION__
using std::abs;
using std::floor;
using std::max;
using std::min;
#endif
enum Kind : unsigned { Setts, Channel, Kerb, Flags };
inline float ease( float lo, float hi, float x ) {
	const float t = min( 1.f, max( 0.f, ( x - lo ) / ( hi - lo ) ) );
	return t * t * ( 3.f - 2.f * t );
}
inline unsigned mixKey( unsigned x ) {
	return fabrication::permute( x );
}
inline float unit( unsigned key, unsigned field ) {
	return fabrication::grain( key, field );
}
// Floor (sample / 2^24) * scale using two safe 12-bit products.
// A slot very close to a half tick otherwise moves a whole sixteenth
// of a centimetre when the renderer contracts a multiply and add.
inline unsigned ticks( unsigned seed, unsigned field, unsigned scale ) {
	const unsigned x = mixKey( seed ^ ( field * 0x9e3779b9u ) ) >> 8;
	return ( ( x >> 12 ) * scale + ( ( ( x & 4095u ) * scale ) >> 12 ) ) >> 12;
}
inline float seam( unsigned key, int i, unsigned width ) {
	const int d = int( ticks( key ^ unsigned( i ), 0xb6u, width ) ) - int( width / 2u );
	return .0625f * float( ( d + 2 ) >> 2 );
}
inline int courseIndex( float p, float width ) {
	// Fast Metal division may put a point on a joint in the previous
	// row. Compare in centimetres against binary-exact course bounds.
	const int trial = int( p / width );
	const float first = float( trial ) * width;
	return trial - int( p < first ) + int( p >= first + width );
}
inline float relative( float value, int cell, float pitch ) {
	// Subtract the large multiple using exact sixteenth-centimetre
	// integers. Reassociation cannot spend a far coordinate's last bit
	// when the two edges of a narrow fissure are added below.
	const float w = floor( value );
	return float( int( w ) * 16 - cell * int( 16.f * pitch ) ) * .0625f + max( 0.f, min( 1.f, value - w ) );
}
struct Stone {
	V2 offsetCm, spanCm;
	float edge, distCm, joint, broken, fracture, liftCm, tiltX, tiltY;
	fabrication::Address address;
	unsigned id, grain, kind;
	bool swap;
};
inline Stone at( V2 p ) {
	// IEEE subnormals next to zero round to zero on hardware with
	// flush-to-zero. Canonicalize just that unrepresentable interval.
	if ( abs( p.x ) < 0x1p-126f )
		p.x = 0.f;
	if ( abs( p.y ) < 0x1p-126f )
		p.y = 0.f;
	// Do not perform a fractional UV warp at district-scale coordinates.
	// Split the integer page first. A stone and both its neighbours use
	// the same cut point, even across the signed world origin.
	const V2 a{ float( courseIndex( p.x + 2500.f, 5000.f ) ), float( courseIndex( p.y + 2500.f, 5000.f ) ) };
	const V2 q{ relative( p.x, int( a.x ), 5000.f ), relative( p.y, int( a.y ), 5000.f ) };
	const float x = abs( q.x ), y = abs( q.y );
	const float edge = min( x, y ), major = max( x, y );
	const bool vertical = x < y;
	const unsigned kind = edge < 383.f ? Setts : edge < 440.f ? Channel : edge < 458.f ? Kerb : Flags;
	const bool crossing = major < 383.f;
	const bool swap = crossing || ( vertical == ( kind != Setts ) );
	const float along = swap ? p.y : p.x;
	const float across = swap ? p.x : p.y;
	const float h = kind == Setts ? 12.5f : kind == Channel ? 19.f : kind == Kerb ? 18.f : 55.f;
	const float begin = kind == Setts ? 0.f : kind == Channel ? 383.f : kind == Kerb ? 440.f : 458.f;
	const float u = kind == Setts ? across : edge - begin;
	const int row = courseIndex( u, h );
	const float transverse = relative( u, row, h );
	const float sign = kind == Setts ? 1.f : ( ( swap ? q.x : q.y ) < 0.f ? -1.f : 1.f );
	const int band = kind == Setts ? row : int( ( swap ? a.x : a.y ) * 128.f ) + int( sign ) * ( row + 1 );
	const unsigned line =
		mixKey( unsigned( band ) * 0x85ebca77u ^ ( kind * 0x57b5b559u ) ^ ( swap ? 0xb229fu : 0x4d6du ) );
	const float courseLot = unit( mixKey( unsigned( band >> 3 ) ), 0x4dbu );
	const float width = kind == Setts	   ? ( crossing			  ? 18.75f
											   : courseLot < .25f ? 21.875f
											   : courseLot > .78f ? 28.125f
																  : 25.f )
						: kind == Channel  ? 31.25f
						: kind == Kerb	   ? 100.f
						: courseLot < .26f ? 62.5f
						: courseLot > .70f ? 112.5f
										   : 87.5f;
	const unsigned module = unsigned( 16.f * width );
	const float advance =
		float( ( unsigned( row ) & 1u ) * ( module / 2u ) + ( ticks( line, 9, 19u * module ) + 25u ) / 50u ) *
		.0625f;
	const int n = courseIndex( along, width );
	const float station = relative( along, n, width ) + advance;
	int i = n + int( station >= width );
	const float centre = station - float( i - n ) * width;
	if ( centre < seam( line, i, module ) )
		--i;
	else if ( centre >= width + seam( line, i + 1, module ) )
		++i;
	const float l = float( i - n ) * width + seam( line, i, module );
	const float r = float( i - n + 1 ) * width + seam( line, i + 1, module );
	const auto address = fabrication::laid( i, band, kind + 4u * unsigned( swap ) + 8u * unsigned( crossing ) );
	const auto stream = fabrication::batch( address );
	const unsigned key = stream.first;
	const float dx = station - .5f * ( l + r ), dy = sign * ( transverse - .5f * h );
	const float sx = dx / ( r - l ), sy = dy / h;
	const float loss = unit( key, 4 );
	const float wx = min( station - l, r - station ), wy = min( transverse, h - transverse );
	// One fractured arris can run into a head joint. Its slope and
	// widths are measured on the same physical stone as the cut.
	const float missing =
		ease( .73f, .98f, loss ) * ( sx * ( unit( key, 2 ) < .5f ? -1.f : 1.f ) > 0.f ? 1.f : 0.f );
	const float corner = ( kind == Flags ? 1.5f : 1.15f ) + missing * min( 8.f, .27f * h );
	const float chip = corner - .78f * wy - ( .58f + .31f * unit( key, 3 ) ) * wx;
	float d = min( min( wx, wy ), min( abs( edge - 383.f ), abs( major - 383.f ) ) );
	if ( kind == Flags )
		d = min( d, 2500.f - edge );
	if ( !crossing )
		d = min( d, .70710678f * abs( x - y ) );
	d = min( d, -chip );
	const float grout = .28f + .39f * unit( key, 8 );
	const float joint = 1.f - ease( grout * .44f, grout + 1.18f, d );
	const float lossWidth = .13f + .64f * unit( key, 21 );
	const float split =
		abs( dx + ( .48f + unit( key, 10 ) * .78f ) * dy + ( unit( key, 7 ) - .5f ) * ( r - l ) * .46f -
			 .64f * abs( dy + 2.3f ) + .46f * abs( dy - 3.7f ) );
	const float fracture =
		ease( .775f, .99f, unit( key, 67 ) ) * ( 1.f - ease( .09f, lossWidth + .57f, split ) );
	const float tiltX = ( unit( key, 6 ) - .5f ) * ( kind == Flags ? 1.42f : .93f );
	const float tiltY = ( unit( key, 5 ) - .5f ) * ( kind == Flags ? 1.32f : .69f );
	const float rise = ( unit( key, 45 ) - .5f ) * .84f + .94f * ease( .86f, .999f, unit( key, 14 ) );
	const float finish =
		rise + tiltX * sx + tiltY * sy + .18f * ( 1.f - 4.f * sx * sx ) * ( 1.f - 4.f * sy * sy );
	const float weathered = .845f + ( .55f * loss + .17f * unit( key, 13 ) - .35f ) * ( 1.f - joint );
	const float cutLoss = weathered * max( joint, fracture * .93f );
	const float lip = ease( 439.5f, 441.5f, edge ) * ( 1.f - ease( 540.f, 718.f, edge ) ) * 2.72f;
	const float invertDist = abs( edge - 411.f );
	const float factor = ease( 19.f, 40.f, invertDist );
	const float amplitude = ( kind == Kerb ? .23f : kind == Channel ? .27f : 1.f );
	const float lift = lip + factor * amplitude * ( ( 1.f - joint ) * finish - cutLoss );
	return { { dx, dy }, { r - l, h }, edge,	d,	 joint,			missing, fracture, lift,
			 tiltX,		 tiltY,		   address, key, stream.second, kind,	 swap };
}
inline float height( float crown, float lift ) {
	// The setting bed limits the cut depth. Preserve the uncut face.
	return crown + max( -2.98f - crown, min( 2.98f - crown, lift ) );
}
} // namespace orra::street::course
namespace orra::street {
inline float surface( V2 absoluteCm ) {
	const auto crown = profile( absoluteCm );
	const auto stone = course::at( absoluteCm );
	return course::height( crown.heightCm, stone.liftCm );
}
} // namespace orra::street
