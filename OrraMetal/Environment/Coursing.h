#pragma once
#ifndef __METAL_VERSION__
#include "StreetBed.h"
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
using std::sqrt;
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
// Retain a common gauge along an entire course. A crew laying reclaimed
// stone sorts it into runs, but two neighbouring runs need not be the
// same width. Set out each shared joint once on the sixteenth-cm lattice.
// Allow the skew of the shared bed as well as this 1.625 cm tolerance.
inline float gaugeShift( unsigned axis, int joint ) {
	return float( int( ticks( axis ^ unsigned( joint ), 0x59u, 53u ) ) - 26 ) * .0625f;
}
// Shared course edges follow broad settlement across the carriageway.
// Each bed joint has its own smaller lateral slippage. Sample the same
// joint on both sides, and compute the warped centre for the supplier
// from the centre of the stone, never from the sample's position.
inline int pin( unsigned axis, int joint, int node ) {
	const unsigned group = unsigned( joint >> 3 );
	const int step = joint & 7;
	const unsigned cut = axis ^ ( unsigned( node ) * 0x7789d9b9u );
	const int a = int( ticks( cut ^ group, 177, 33 ) ) - 16;
	const int b = int( ticks( cut ^ ( group + 1u ), 177, 33 ) ) - 16;
	const int slip = int( ticks( cut ^ unsigned( joint ), 178, 23 ) ) - 11;
	// The crown can also wander across several neighbouring runs.
	// The same transverse sweep is shared across the end of each group.
	const unsigned strip = unsigned( joint >> 4 );
	const int progress = joint & 15;
	const int from = int( ticks( cut ^ strip, 207, 37 ) ) - 18;
	const int to = int( ticks( cut ^ ( strip + 1u ), 207, 37 ) ) - 18;
	const int bow = 2 * ( ( 16 - progress ) * from + progress * to );
	return bow + 2 * ( ( 8 - step ) * a + step * b ) + 8 * slip;
}
inline float drift( unsigned axis, int joint, float alongCm ) {
	// 64 cm stakes, 1/64 cm survey along the street. All three integer
	// products survive contraction and signed parcel rebasing exactly.
	const int mark = int( floor( alongCm * 64.f ) );
	const int node = mark >> 12;
	const int t = mark & 4095;
	const int a = pin( axis, joint, node ), b = pin( axis, joint, node + 1 );
	return float( ( 4096 - t ) * a + t * b ) * 0x1p-19f;
}
inline float rule( unsigned axis, int joint, float alongCm ) {
	return gaugeShift( axis, joint ) + drift( axis, joint, alongCm );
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
// The same centreline cuts the top face and locates the seam vertices.
// Keep the untouched drains and flags on their registered templates.
inline float fissure( unsigned key, float widthCm, float v ) {
	const float rake = ( .08f + 1.12f * unit( key, 10 ) ) * ( unit( key, 62 ) < .5f ? -1.f : 1.f );
	const float centre = ( unit( key, 7 ) - .5f ) * widthCm * .64f;
	const float first = 1.f + 2.92f * unit( key, 112 );
	const float last = .5f + 3.5f * unit( key, 113 );
	const float bend = ( unit( key, 114 ) - .5f ) * 1.36f;
	const float tail = ( unit( key, 115 ) - .5f ) * 1.32f;
	return centre + rake * v + bend * ( abs( v + first ) - first ) + tail * ( abs( v - last ) - last );
}
// Select the width at one joint for both of the adjoining courses.
inline float head( unsigned line, int i, unsigned pitch, bool irregular ) {
	if ( !irregular )
		return seam( line, i, pitch );
	const int t = int( ticks( line ^ unsigned( i ), 0xb6u, pitch ) ) - int( pitch / 2u );
	// Retain alternating bond. Reused ends are squarer in some runs.
	const int weight = unit( line, 130 ) > .49f ? 6 : 4;
	return .0625f * float( ( t * weight + 8 ) >> 4 );
}
// The toe and heel of a sett can have different skews. Both owners
// query the same end. Evaluate its rake on the section crossing the
// sample. The centre station used for supply retains the unsheared cut.
inline float runLean( unsigned line ) {
	return float( int( ticks( line, 53, 23u ) ) - 11 ) * .015625f;
}
inline float headRake( unsigned line, int joint ) {
	return float( int( ticks( line ^ unsigned( joint ), 219, 23 ) ) - 11 ) * .015625f;
}
inline float endPitch( unsigned line, int joint, float across, unsigned module, bool sett ) {
	const float shear = sett ? headRake( line, joint ) : 0.f;
	return head( line, joint, module, sett ) + shear * across;
}
inline float fractureAmount( unsigned key ) {
	return ease( .686f, .952f, unit( key, 67 ) );
}
// A branch splits off on only one side of the parent fracture. Its
// offset is used by both the surface sample and the tessellation.
inline float spur( unsigned key, float y ) {
	const float junction = ( unit( key, 151 ) - .5f ) * 5.25f;
	return ( y - junction ) * ( .66f + unit( key, 152 ) * .92f ) * ( unit( key, 153 ) > .5f ? 1.f : -1.f );
}
inline float forkStrength( unsigned key ) {
	return ease( .46f, .86f, unit( key, 155 ) ) * fractureAmount( key );
}
// The aperture is measured from the actual shoulder or battered end.
// Distance is positive on the stone. Each width belongs to one sett.
// In the open joint the opposite side contributes its own half width.
// Negative and positive are paired (head, flank) in the local course.
struct Margin {
	float distanceCm, halfGapCm, radiusCm, fill, chip;
	V2 negativeCm, positiveCm;
};
struct Side {
	float insetCm, scale;
};
inline float fraction8( unsigned word, unsigned start ) {
	return float( ( word >> start ) & 255u ) * ( 1.f / 255.f );
}
// Distinct end cuts on a single face make a wedge. Adjacent setts
// share the gross gauge but can turn and spread independently. Limit
// the cut by the remaining stone, even on a narrow reclaimed course.
inline Side arris( unsigned bits, float span, float run, float s, float width, float slack ) {
	const float loose = ease( .40f, 1.f, fraction8( bits, 0 ) + .28f * slack );
	const float rest = .10f + width * ( .18f + .91f * fraction8( bits, 8 ) );
	const float loss = ( .45f + 1.15f * slack + 1.84f * loose );
	const float limit = .214f * span;
	const float nearEnd = fraction8( bits, 16 ), farEnd = fraction8( bits, 24 );
	const float first = min( limit, rest + loss * nearEnd * nearEnd * nearEnd );
	const float last = min( limit, rest + loss * farEnd * farEnd * farEnd );
	const float gradient = ( last - first ) / run;
	return { first + ( last - first ) * ( .5f + s ), 1.f / sqrt( 1.f + gradient * gradient ) };
}
inline Margin cut( V2 p, V2 span, unsigned key, fabrication::Address location, float boundCm ) {
	const V2 halfSize = .5f * span;
	const V2 u = p / span;
	const unsigned gang = mixKey( ( location.first >> 2u ) ^ mixKey( location.second >> 2u ) );
	const float slack = ease( .29f, .94f, unit( gang, 132 ) );
	const float bad = ease( .43f, .9f, unit( key, 198 ) + .30f * slack );
	const float separation = .25f + .43f * slack + .34f * bad;
	const auto x0 = arris( mixKey( key ^ 0x241e5fcau ), span.x, span.y, u.y, separation, slack );
	const auto x1 = arris( mixKey( key ^ 0xf2d74c29u ), span.x, span.y, u.y, separation, slack );
	const auto y0 = arris( mixKey( key ^ 0xb24275edu ), span.y, span.x, u.x, separation, slack );
	const auto y1 = arris( mixKey( key ^ 0xa0cd8953u ), span.y, span.x, u.x, separation, slack );
	const V2 lo{ ( halfSize.x + p.x - x0.insetCm ) * x0.scale, ( halfSize.y + p.y - y0.insetCm ) * y0.scale };
	const V2 hi{ ( halfSize.x - p.x - x1.insetCm ) * x1.scale, ( halfSize.y - p.y - y1.insetCm ) * y1.scale };
	const float x = min( lo.x, hi.x ), y = min( lo.y, hi.y );
	const float face = min( x, y );
	// Dressed ends, rounded setts, and the two planar facets left by
	// a struck corner. A full-length crack can meet either broken side.
	const float radius =
		min( .207f * min( span.x, span.y ), .16f + 2.28f * unit( key, 199 ) * unit( key, 199 ) + .38f * slack );
	const float qx = max( 0.f, radius - x ), qy = max( 0.f, radius - y );
	const float round = max( face - radius, 0.f ) + radius - sqrt( qx * qx + qy * qy );
	const unsigned split = mixKey( key ^ 0x72af4e39u );
	const float a = ( split & 1u ) ? hi.x : lo.x, b = ( split & 2u ) ? hi.y : lo.y;
	const float away = ( split & 1u ) ? lo.x : hi.x;
	const float longSide = .34f + .54f * fraction8( split, 8 );
	const float shortSide = sqrt( 1.f - longSide * longSide );
	const float strike = ease( .39f, .93f, fraction8( split, 16 ) + .11f * slack );
	const float other = ease( .69f, .98f, fraction8( split, 24 ) + .14f * bad );
	const float bite = min( .31f * span.y, .193f * span.x ) * strike;
	const float facet = min( a * longSide + b * shortSide - bite, .865f * a + .501f * b - .86f * bite );
	const float opposite = .52f * away + .854f * b - other * min( 2.85f, .195f * span.y );
	// A side can lose a local shard between its ends.
	const float side = ( split & 4u ) ? hi.y : lo.y;
	const float centre = ( unit( key, 200 ) - .5f ) * .56f * span.x;
	const float nick = bad * ease( .47f, .92f, unit( key, 201 ) ) * min( .23f * span.y, 2.63f );
	const float hollow = side - max( 0.f, nick - .82f * abs( p.x - centre ) );
	const float d = min( boundCm, min( round, min( hollow, min( facet, opposite ) ) ) );
	const float chip = ease( .12f, 1.49f, face - d ) * ( 1.f - ease( .16f, 1.32f, d ) );
	const float gap = max( 0.f, min( halfSize.x - abs( p.x ), halfSize.y - abs( p.y ) ) - d );
	return { d,
			 gap,
			 radius,
			 1.f - ease( -.15f, .17f, d ),
			 chip,
			 { x0.insetCm, y0.insetCm },
			 { x1.insetCm, y1.insetCm } };
}

struct Stone {
	V2 offsetCm, spanCm, centreCm;
	float edge, distCm, joint, broken, fracture, liftCm, tiltX, tiltY;
	fabrication::Address address;
	unsigned id, grain, kind;
	bool swap;
	Margin boundary;
};
inline Margin margin( Stone s ) {
	return s.boundary;
}
// A row can meet two open cracks. Offset is signed distance to the
// centre at this transverse coordinate along the local course axis.
// The outer cut is softened, leaving a core of constant strength.
struct Fissure {
	float offsetCm, coreCm, lipCm, amount;
};
struct Opening {
	Fissure root, branch;
};
inline Opening opening( unsigned kind, unsigned key, float spanCm, float dx, float dy ) {
	if ( kind == Setts ) {
		const float q = dx - fissure( key, spanCm, dy );
		const float gap = .19f + 1.26f * unit( key, 21 );
		const float spurGap = spur( key, dy );
		const float weaker = forkStrength( key ) * ease( .0f, 1.02f, spurGap );
		return { { q, .11f, gap + .49f, fractureAmount( key ) },
				 { q - spurGap, .08f, gap * .68f + .45f, weaker } };
	}
	const float lossWidth = .13f + .64f * unit( key, 21 );
	const float split = dx + ( .48f + unit( key, 10 ) * .78f ) * dy + ( unit( key, 7 ) - .5f ) * spanCm * .46f -
						.64f * abs( dy + 2.3f ) + .46f * abs( dy - 3.7f );
	return { { split, .09f, lossWidth + .57f, ease( .775f, .99f, unit( key, 67 ) ) }, {} };
}
inline float strength( Fissure s ) {
	if ( !( s.amount > 0.f ) )
		return 0.f;
	return s.amount * ( 1.f - ease( s.coreCm, s.lipCm, abs( s.offsetCm ) ) );
}

inline Stone blank( V2 p ) {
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
	float h = kind == Setts ? 12.5f : kind == Channel ? 19.f : kind == Kerb ? 18.f : 55.f;
	const float begin = kind == Setts ? 0.f : kind == Channel ? 383.f : kind == Kerb ? 440.f : 458.f;
	const float u = kind == Setts ? across : edge - begin;
	int row = courseIndex( u, h );
	float transverse = relative( u, row, h );
	const float lateralCm = swap ? q.y : q.x;
	const unsigned axis = mixKey( unsigned( int( swap ? a.y : a.x ) ) ^ ( swap ? 0x9170b5du : 0xf3c8061du ) );
	if ( kind == Setts ) {
		const float l = rule( axis, row, lateralCm );
		const float r = h + rule( axis, row + 1, lateralCm );
		if ( transverse < l ) {
			--row;
			const float first = rule( axis, row, lateralCm ) - h;
			h = l - first;
			transverse -= first;
		} else if ( transverse >= r ) {
			++row;
			h = 2.f * h + rule( axis, row + 1, lateralCm ) - r;
			transverse -= r;
		} else {
			h = r - l;
			transverse -= l;
		}
	}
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
	const float middle = relative( along, n, width ) + advance;
	// A head joint may lean with the run. Preserve the centre that owns
	// the material irrespective of which side of the piece is sampled.
	const float lean = kind == Setts ? runLean( line ) : 0.f;
	const float station = middle + lean * ( transverse - .5f * h );
	int i = n + int( station >= width );
	const float centre = station - float( i - n ) * width;
	const float distance = transverse - .5f * h;
	float l = endPitch( line, i, distance, module, kind == Setts );
	float r = endPitch( line, i + 1, distance, module, kind == Setts );
	if ( centre < l ) {
		--i;
		r = l;
		l = endPitch( line, i, distance, module, kind == Setts );
	} else if ( centre >= width + r ) {
		++i;
		l = r;
		r = endPitch( line, i + 1, distance, module, kind == Setts );
	}
	l += float( i - n ) * width;
	r += float( i - n + 1 ) * width;
	const auto address = fabrication::laid( i, band, kind + 4u * unsigned( swap ) + 8u * unsigned( crossing ) );
	const auto stream = fabrication::batch( address );
	const unsigned key = stream.first;
	const float dx = station - .5f * ( l + r ), dy = sign * ( transverse - .5f * h );
	const float sx = dx / ( r - l ), sy = dy / h;
	const float xFromMiddle =
		middle - float( i - n ) * width -
		.5f * ( head( line, i, module, kind == Setts ) + width + head( line, i + 1, module, kind == Setts ) );
	V2 centreOffset{ xFromMiddle, dy };
	if ( kind == Setts ) {
		// Head slope changes neither address nor survey position.
		const float a0 = lateralCm - xFromMiddle;
		const float shift = .5f * ( rule( axis, row, a0 ) + rule( axis, row + 1, a0 ) );
		centreOffset.y = relative( across, row, 12.5f ) - 6.25f - shift;
	}
	const V2 centreCm = p - ( swap ? centreOffset.yx : centreOffset );
	const float loss = unit( key, 4 );
	const float wx = min( station - l, r - station ), wy = min( transverse, h - transverse );
	// One fractured arris can run into a head joint. Its slope and
	// widths are measured on the same physical stone as the cut.
	const float missing =
		ease( .73f, .98f, loss ) * ( sx * ( unit( key, 2 ) < .5f ? -1.f : 1.f ) > 0.f ? 1.f : 0.f );
	const float wornSide = sy * ( unit( key, 116 ) > .5f ? 1.f : -1.f );
	const float bite = kind == Setts ? ( .16f + .84f * ease( -.33f, .34f, wornSide ) ) : 1.f;
	const float corner = ( kind == Flags ? 1.5f : 1.15f ) + missing * bite * min( 8.f, .38f * h );
	const float chip = corner - .78f * wy - ( .58f + .31f * unit( key, 3 ) ) * wx;
	float d = min( min( wx, wy ), min( abs( edge - 383.f ), abs( major - 383.f ) ) );
	if ( kind == Flags )
		d = min( d, 2500.f - edge );
	if ( !crossing )
		d = min( d, .70710678f * abs( x - y ) );
	const float witness = .29f + .19f * unit( key, 8 );
	Margin trim = {};
	float joint;
	if ( kind == Setts ) {
		trim = cut( V2{ dx, dy }, V2{ r - l, h }, key, address,
					min( abs( edge - 383.f ), abs( major - 383.f ) ) - witness );
		// Existing callers compare distCm with the original pointing
		// threshold. Keep that convention and expose the signed face.
		d = trim.distanceCm + witness;
		joint = 1.f - ease( -.02f, .67f + .72f * trim.radiusCm, trim.distanceCm );
	} else {
		d = min( d, -chip );
		const float grout = .28f + .39f * unit( key, 8 );
		joint = 1.f - ease( grout * .44f, grout + 1.18f, d );
		trim.distanceCm = d - witness;
		trim.fill = joint;
	}
	const auto cutProfile = opening( kind, key, r - l, dx, dy );
	const float fracture = max( strength( cutProfile.root ), strength( cutProfile.branch ) );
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
	return { { dx, dy }, { r - l, h }, centreCm, edge,			d,	  joint, missing, fracture, lift, tiltX,
			 tiltY,		 address,	   key,		 stream.second, kind, swap,	 trim };
}
inline float height( float crown, float lift ) {
	// The setting bed limits the cut depth. Preserve the uncut face.
	return crown + max( -2.98f - crown, min( 2.98f - crown, lift ) );
}
// Read both ruts before combining. The broad banks may overlap; only
// the signed distance switches at the midpoint, outside the contacts.
struct Tracks {
	float contact, shoulder, displacementCm, lateralCm;
};
inline Tracks tracksAt( float station, float sweep, float support, float amount ) {
	const float shift = ( sweep - .5f ) * 78.f + ( support - .5f ) * 22.f;
	const float gauge = 144.f + 12.f * ( sweep - .5f );
	const float lane = station - shift - 160.f;
	const float width = 19.f + 17.f * support;
	const float left = lane + .5f * gauge, right = lane - .5f * gauge;
	const float contact = bed::hollow( { left, {} }, width ).z + bed::hollow( { right, {} }, width ).z;
	const float side = bed::hollow( { abs( left ) - 1.34f * width, {} }, 1.13f * width ).z +
					   bed::hollow( { abs( right ) - 1.34f * width, {} }, 1.13f * width ).z;
	const float loaded = ease( .06f, .72f, amount + .39f * ( support - .5f ) );
	return { contact * loaded, min( 1.f, side * loaded ), loaded * ( .93f * side - 2.14f * contact ),
			 lane < 0.f ? left : right };
}
inline Tracks tracks( V2 p ) {
	const auto sweep = bed::damage( .25f * p );
	const auto support = bed::damage( .5f * p );
	const float station = bed::edgeDistance( { p.x, {} }, { p.y, {} } ).z;
	return tracksAt( station, sweep.track.z, support.track.z, sweep.settle.z );
}
// Broad settlement passes through the entire course, including the
// pointing and any length resurfaced in a continuous material.
inline float cambers( V2 p ) {
	const auto sweep = bed::damage( .25f * p );
	const auto support = bed::damage( .5f * p );
	const float station = bed::edgeDistance( { p.x, {} }, { p.y, {} } ).z;
	const auto wheel = tracksAt( station, sweep.track.z, support.track.z, sweep.settle.z );
	const float rise = 1.56f * bed::hollow( { station, {} }, 302.f ).z;
	const float roll = 2.07f * ( support.settle.z - .5f ) + 1.41f * ( sweep.settle.z - .5f );
	return rise + roll + wheel.displacementCm;
}
// The open fraction exposes the pointing or bedding. A stone has one
// bearing, but an unsupported corner and the pieces either side of an
// old split can sit at different levels. Distances here are centimetres.
struct Damage {
	float broken, open, fines, recessCm, rubble;
};
inline float island( float x, float y ) {
	const float w = max( 0.f, 1.f - x * x - y * y );
	return w * w;
}
inline Damage wear( Stone s ) {
	if ( s.kind != Setts )
		return {};
	const V2 halfSize = .5f * s.spanCm;
	const float along = halfSize.x - abs( s.offsetCm.x ), across = halfSize.y - abs( s.offsetCm.y );
	const float inside = ease( 0.f, 1.25f, min( along, across ) );
	const float bare = margin( s ).fill;
	const float split = ease( .21f, .91f, s.fracture );
	const float open = max( bare, split );
	const float loss = ease( .48f, 1.84f, min( along, across ) - s.distCm );
	const float broken = max( max( split, loss * s.joint ), margin( s ).chip );
	// The crest of an aggregate chip protrudes from a recessed band.
	// A second pocket is displaced along the joint; its contour and
	// height are the same in the mapped substrate and the colour layer.
	const float x = s.offsetCm.x, y = s.offsetCm.y;
	const float px = ( unit( s.id, 139 ) - .5f ) * s.spanCm.x;
	const float py = ( unit( s.id, 141 ) - .5f ) * s.spanCm.y;
	const float ox = ( unit( s.id, 142 ) - .5f ) * 2.f;
	const float layer = unit( s.id, 143 );
	const float chip = max( island( ( x - px ) * .58f, ( across - .67f ) * 1.21f ),
							island( ( y - py ) * .78f, ( along - .97f ) * 1.05f ) );
	const float fiss = island( ( x - fissure( s.id, s.spanCm.x, y ) - ox ) * 1.22f, ( y - py ) * .8f );
	const float rubble = inside * open * max( chip, split * fiss );
	const float hollow = inside * ( .41f + .63f * layer ) * broken;
	const float recess = max( 0.f, .33f * open + hollow - .67f * rubble );
	const float fines = min( 1.f, ( .27f + .57f * open + .16f * broken ) * max( s.joint, s.fracture ) *
									  ( 1.f - .84f * rubble ) );
	return { broken, open, fines, recess, rubble };
}
// Eroded sand in the socket of a missing unbound sett. A piece left
// at one arris pitches towards the bottom. The opposite bank is made
// of smaller fragments. These functions also locate the survey cuts.
struct Socket {
	float chip, bank, hollow, depthCm;
};
inline V2 heel( Stone s ) {
	const float turn = unit( s.id, 191 ) > .5f ? 1.f : -1.f;
	return V2{ turn * ( .16f + .16f * unit( s.id, 192 ) ), .39f * ( unit( s.id, 193 ) - .5f ) } * s.spanCm;
}
inline Socket socket( Stone s ) {
	if ( s.kind != Setts )
		return {};
	const V2 d = s.offsetCm / s.spanCm;
	const V2 toe = heel( s );
	const float sign = toe.x > 0.f ? 1.f : -1.f;
	const float u = d.x * sign, v = d.y;
	const float X = ( s.offsetCm.x - toe.x ) * sign, Y = s.offsetCm.y - toe.y;
	const float width = 1.77f + 2.52f * unit( s.id, 194 );
	const float length = 1.67f + 2.39f * unit( s.id, 195 );
	const float longFace = max( abs( X + .45f * Y ) / width, abs( Y - .12f * X ) / length );
	const float fracture = max( longFace, ( .93f * Y - X ) / length );
	const float chip = 1.f - ease( .58f, 1.09f, fracture );
	const float X2 = ( u + .2f ) * s.spanCm.x;
	const float Y2 = ( v + .12f ) * s.spanCm.y;
	const float silt = island( ( u + .089f ) * 2.53f, ( v - .091f ) * 2.45f );
	const float wall = ease( .024f, .47f, max( abs( u + .24f * v ), abs( v - .12f * u ) ) );
	const float pile = max( island( ( X2 - .38f * Y2 ) * .32f, Y2 * .42f ),
							island( ( X2 + 2.5f ) * .57f, ( Y2 - 2.64f ) * .69f ) );
	const float bank = min( 1.f, .68f * wall + pile );
	const float slope = .29f * u - ( unit( s.id, 196 ) - .5f ) * 1.45f * v;
	const float low = 1.55f + .61f * unit( s.id, 127 ) + .67f * silt - .7f * bank - .47f * pile + slope;
	const float lip = .48f - .62f * u + .19f * v;
	const float gap = max( .07f, low + ( lip - low ) * chip );
	const float rim =
		1.f - ease( .06f, 1.58f,
					min( .5f * s.spanCm.x - abs( s.offsetCm.x ), .5f * s.spanCm.y - abs( s.offsetCm.y ) ) );
	// The rim shares the neighbouring bed line even across page edges.
	const float depth = .33f * rim + ( 1.f - rim ) * gap;
	return { chip * ( 1.f - rim ), bank, silt, depth };
}
inline float bedLoss( Stone s ) {
	const auto hole = socket( s );
	// Retain the small fillet of original pointing at the cut only.
	return -( 1.f - s.joint ) * s.liftCm - hole.depthCm;
}
// A loss of bedding affects several stones. Sample the support once per
// block at its own centre, even where two surveyed tiles share that block.
// The highest corner and the axis of rotation depend on the laid piece.
inline float tipped( Stone s ) {
	const V2 centre = s.centreCm;
	const auto bearing = bed::damage( centre );
	const float slack = ease( .26f, .7f, bearing.track.z );
	const float failed = ease( .56f, .89f, bearing.settle.z );
	const float raised = ease( .44f, .81f, 1.f - bearing.settle.z );
	const float set = slack * ( raised * .87f - failed * 1.29f );
	const float loose = ease( .872f - .266f * slack - .095f * failed, 1.f, unit( s.id, 101 ) );
	const float damaged = ease( .818f - .144f * slack, 1.f, unit( s.id, 109 ) );
	const V2 plane = s.offsetCm / s.spanCm;
	const float signU = unit( s.id, 104 ) > .5f ? 1.f : -1.f;
	const float signV = unit( s.id, 105 ) > .5f ? 1.f : -1.f;
	const float weight = .08f + .84f * unit( s.id, 106 );
	const float pivot = weight * plane.x * signU + ( 1.f - weight ) * plane.y * signV;
	const float side = s.offsetCm.x - fissure( s.id, s.spanCm.x, s.offsetCm.y );
	const float broken = ease( .65f, .95f, fractureAmount( s.id ) );
	const float high = unit( s.id, 161 ) > .5f ? side : -side;
	const float hinge = broken * ( .63f + .8f * unit( s.id, 162 ) ) * ( ease( -1.4f, 1.65f, high ) - .65f );
	const float separate = ease( .48f, .94f, unit( s.id, 202 ) );
	const float horn = loose * ( 2.38f + 7.48f * pivot ) + separate * .84f * ( .41f + pivot );
	const float loss = damaged * ( 2.38f - 2.85f * pivot );
	const float carried = ( horn - loss + set + hinge ) * ( 1.f - s.joint ) * ( 1.f - .79f * s.fracture );
	return carried - wear( s ).recessCm;
}
// Keep the cut bed inside the existing +/-3 cm receiver. The easing is
// linear until the last part of the available lift, with no flat shelf.
inline float displaced( float baseCm, float deltaCm ) {
	const float limit = max( 0.f, 2.98f - ( deltaCm < 0.f ? -baseCm : baseCm ) );
	const float a = abs( deltaCm );
	const float knee = .65f * limit;
	if ( a <= knee )
		return baseCm + deltaCm;
	const float above = a - knee;
	const float excursion = knee + above * ( limit - knee ) / ( limit - knee + above );
	return baseCm + ( deltaCm < 0.f ? -excursion : excursion );
}
// A continuous bound course carries the crown, rolled areas and ruts,
// without inheriting arrises, missing setts or open fractures underneath.
// Returns the final elevation relative to the datum, in centimetres.
// Match the exact shoulder used by the discrete course at crossings.
inline float continuous( float crownCm, V2 absoluteCm ) {
	const float x = relative( absoluteCm.x, courseIndex( absoluteCm.x + 2500.f, 5000.f ), 5000.f );
	const float y = relative( absoluteCm.y, courseIndex( absoluteCm.y + 2500.f, 5000.f ), 5000.f );
	const float shoulder = 1.f - ease( 336.f, 383.f, min( abs( x ), abs( y ) ) );
	return displaced( height( crownCm, 0.f ), shoulder * cambers( absoluteCm ) );
}
} // namespace orra::street::course
