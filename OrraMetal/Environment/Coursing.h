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
// A shift of at most 1.625 cm cannot skip even the narrowest row.
inline float gaugeShift( unsigned axis, int joint ) {
	return float( int( ticks( axis ^ unsigned( joint ), 0x59u, 53u ) ) - 26 ) * .0625f;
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
struct Stone {
	V2 offsetCm, spanCm, centreCm;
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
	float h = kind == Setts ? 12.5f : kind == Channel ? 19.f : kind == Kerb ? 18.f : 55.f;
	const float begin = kind == Setts ? 0.f : kind == Channel ? 383.f : kind == Kerb ? 440.f : 458.f;
	const float u = kind == Setts ? across : edge - begin;
	int row = courseIndex( u, h );
	float transverse = relative( u, row, h );
	if ( kind == Setts ) {
		const unsigned axis =
			mixKey( unsigned( int( swap ? a.y : a.x ) ) ^ ( swap ? 0x9170b5du : 0xf3c8061du ) );
		const float l = gaugeShift( axis, row );
		const float r = h + gaugeShift( axis, row + 1 );
		if ( transverse < l ) {
			--row;
			const float first = gaugeShift( axis, row ) - h;
			h = l - first;
			transverse -= first;
		} else if ( transverse >= r ) {
			++row;
			h = 2.f * h + gaugeShift( axis, row + 1 ) - r;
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
	const float lean = kind == Setts ? float( int( ticks( line, 53, 23u ) ) - 11 ) * .015625f : 0.f;
	const float station = middle + lean * ( transverse - .5f * h );
	int i = n + int( station >= width );
	const float centre = station - float( i - n ) * width;
	if ( centre < head( line, i, module, kind == Setts ) )
		--i;
	else if ( centre >= width + head( line, i + 1, module, kind == Setts ) )
		++i;
	const float l = float( i - n ) * width + head( line, i, module, kind == Setts );
	const float r = float( i - n + 1 ) * width + head( line, i + 1, module, kind == Setts );
	const auto address = fabrication::laid( i, band, kind + 4u * unsigned( swap ) + 8u * unsigned( crossing ) );
	const auto stream = fabrication::batch( address );
	const unsigned key = stream.first;
	const float dx = station - .5f * ( l + r ), dy = sign * ( transverse - .5f * h );
	const float sx = dx / ( r - l ), sy = dy / h;
	const V2 centreOffset{ middle - .5f * ( l + r ), dy };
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
	d = min( d, -chip );
	if ( kind == Setts ) {
		// Deterioration runs along gangs of adjacent joints. Sample
		// the bedding footprint once per stone so opposite ends remain
		// recognisably part of the same course.
		const unsigned group = mixKey( ( address.first >> 2u ) ^ mixKey( address.second >> 2u ) );
		const float poor = ease( .43f, .91f, unit( group, 132 ) );
		const float ledge = ease( -.29f, .33f, wornSide );
		const float rake = ( unit( key, 117 ) - .5f ) * ( 3.4f + 2.61f * poor );
		const float endLoss = max( 0.f, ( unit( key, 118 ) - .33f ) * 1.34f + sx * rake );
		const float head = ( unit( key, 128 ) > .5f ? -1.f : 1.f ) * sx;
		const float eroded = poor * ease( .03f, .91f, unit( key, 131 ) );
		const float sideLoss =
			ease( -.37f, .41f, head ) * max( 0.f, ( unit( key, 126 ) - .36f ) * 1.64f + eroded * 1.34f +
													  sy * ( unit( key, 129 ) - .5f ) * 3.76f );
		// An arris buckles out of line before the next bedding joint.
		const float notch = abs( dx + ( unit( key, 133 ) - .5f ) * .64f * ( r - l ) );
		const float gap = eroded * max( 0.f, 2.75f - .88f * notch );
		d = min( d, min( wy - ( endLoss + gap ) * ledge, wx - sideLoss ) );
	}
	const float grout = .28f + .39f * unit( key, 8 );
	const float joint = 1.f - ease( grout * .44f, grout + 1.18f, d );
	const float lossWidth = .13f + .64f * unit( key, 21 );
	float fracture;
	if ( kind == Setts ) {
		const float q = dx - fissure( key, r - l, dy );
		const float gap = .19f + 1.26f * unit( key, 21 );
		const float spurGap = spur( key, dy );
		const float weaker = forkStrength( key ) * ease( .0f, 1.02f, spurGap ) *
							 ( 1.f - ease( .08f, gap * .68f + .45f, abs( q - spurGap ) ) );
		const float root = fractureAmount( key ) * ( 1.f - ease( .11f, gap + .49f, abs( q ) ) );
		fracture = max( root, weaker );
	} else {
		const float split =
			abs( dx + ( .48f + unit( key, 10 ) * .78f ) * dy + ( unit( key, 7 ) - .5f ) * ( r - l ) * .46f -
				 .64f * abs( dy + 2.3f ) + .46f * abs( dy - 3.7f ) );
		fracture = ease( .775f, .99f, unit( key, 67 ) ) * ( 1.f - ease( .09f, lossWidth + .57f, split ) );
	}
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
	return { { dx, dy }, { r - l, h }, centreCm, edge,	  d,   joint,		  missing, fracture,
			 lift,		 tiltX,		   tiltY,	 address, key, stream.second, kind,	   swap };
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
	const float bare = 1.f - ease( .09f, .71f, s.distCm );
	const float split = ease( .21f, .91f, s.fracture );
	const float open = max( bare, split );
	const float loss = ease( .48f, 1.84f, min( along, across ) - s.distCm );
	const float broken = max( split, loss * s.joint );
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
inline float bedLoss( Stone s ) {
	// The cut reaches its original bed at the rim. Removing a sett also
	// removes its crown and lean. The bedding falls inwards from there.
	const V2 d = s.offsetCm / s.spanCm;
	const float seat = ( 1.f - 4.f * d.x * d.x ) * ( 1.f - 4.f * d.y * d.y );
	const float sink = 1.52f + .46f * unit( s.id, 127 ) + .71f * seat + .46f * ( d.x - .44f * d.y );
	return -( 1.f - s.joint ) * ( s.liftCm + sink ) - .33f * s.joint;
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
	const float loose = ease( .912f - .261f * slack - .091f * failed, 1.f, unit( s.id, 101 ) );
	const float damaged = ease( .844f - .112f * slack, 1.f, unit( s.id, 109 ) );
	const V2 plane = s.offsetCm / s.spanCm;
	const float signU = unit( s.id, 104 ) > .5f ? 1.f : -1.f;
	const float signV = unit( s.id, 105 ) > .5f ? 1.f : -1.f;
	const float weight = .08f + .84f * unit( s.id, 106 );
	const float pivot = weight * plane.x * signU + ( 1.f - weight ) * plane.y * signV;
	const float side = s.offsetCm.x - fissure( s.id, s.spanCm.x, s.offsetCm.y );
	const float broken = ease( .65f, .95f, fractureAmount( s.id ) );
	const float high = unit( s.id, 161 ) > .5f ? side : -side;
	const float hinge = broken * ( .63f + .8f * unit( s.id, 162 ) ) * ( ease( -1.4f, 1.65f, high ) - .65f );
	const float horn = loose * ( 2.17f + 7.26f * pivot );
	const float loss = damaged * ( 2.07f - 2.71f * pivot );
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
} // namespace orra::street::course
