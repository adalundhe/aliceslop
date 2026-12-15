#pragma once
#ifndef __METAL_VERSION__
#include "FaceSurface.h"
#include "NellContact.h"
#include "Shared.h"
#include "StrandFrame.h"
#include "HairMotion.hpp"
namespace orra {
using TempleVec = V3;
#else
using TempleVec = float3;
#endif

// dyeAndRoot bit 0 is the attachment, inverted on the hanging
// filaments which emerge over the brow. Their pin is already
// identifiable by arc == 0. Bits 1..17 retain the pigment
// run. Bits 18..28 address the shaft at 1/64 cm. Of the eight high-bit
// values, 1..6 are hanging locks and 7 is the arch on either side. With
// high bits clear, arc zero means ordinary rear motion, codes 1..257
// encode supported compliance, 320 and above select the shorter curl.
inline unsigned fibreDye( unsigned word ) {
	return ( word >> 1 ) & 131071u;
}
enum : unsigned { CurlCode = 320u, ArchCode = 1210u };
inline unsigned templeBank( unsigned word ) {
	const unsigned bank = word >> 29;
	return !bank && ( word >> 18 ) ? ( ( word >> 18 ) >= CurlCode ? 9u : 8u ) : bank;
}
inline float templeArcCm( unsigned word ) {
	const auto bank = templeBank( word );
	return float( ( ( word >> 18 ) & 2047u ) - ( bank == 9u ? CurlCode : unsigned( bank == 8u ) ) ) / 64.f;
}
inline bool fibrePinned( unsigned word ) {
	const unsigned bank = word >> 29;
	return bank >= 1u && bank <= 6u ? ( ( word >> 18 ) & 2047u ) == 0u : ( word & 1u ) != 0;
}
inline bool fibreVariant( unsigned word ) {
	return ( ( word & 1u ) != 0 ) != fibrePinned( word );
}
inline unsigned templeGuide( unsigned bank, TempleVec p, bool brow, ContactShape shape = nellContactShape() ) {
	if ( brow && bank >= 1u && bank <= 6u )
		return 12u + bank - 1u;
	// Each whole short path is assigned to one of four disjoint bind
	// regions at load. Classification must be material, never posed.
	if ( bank == 9u )
		return ( p.x < shape.earDivide ? 10u : 8u ) + unsigned( p.y > 0.f );
	return bank == 7 && p.y > 0.f ? 7 : bank - 1;
}
inline bool negativeTemple( unsigned guide ) {
	return guide < 3 || guide == 6 || guide == 8 || guide == 10 || ( guide >= 12 && guide < 15 );
}

// Supported shafts share a reduced set of longitudinal and cross-lock
// constraints. Grid origin and spacing are head-space centimetres.
enum : int { CrownRows = 10, CrownLanes = 12 };
#ifdef __METAL_VERSION__
constant float
#else
inline constexpr float
#endif
	ArchExtent = float( ArchCode ) / 64.f;
struct CrownLoad {
	V4 shift[CrownRows][CrownLanes];
	V4 bounds; // min X, max X, min Z, max Z of the active neighbourhood
};
struct CrownPair {
	CrownLoad left, right;
};
struct TemplePose {
	V4 shift[18][13]; // head cm, 2.1 cm along each dry shaft
	V4 finger[5], axis[5], stone[2];
	V4 knuckle[5];
};
static_assert( sizeof( TemplePose ) == 4016 && sizeof( TemplePose ) <= 4096 && sizeof( CrownPair ) == 3872 );

#ifndef __METAL_VERSION__
struct TempleState : TemplePose {
	CrownPair support;
};
struct TempleFrames {
	TempleState now, prev;
};
inline bool crownActive( const CrownPair& pair )
#else
inline bool crownActive( constant CrownPair& pair )
#endif
{
	return pair.left.bounds.w > 0.f || pair.right.bounds.w > 0.f;
}

// Slide a follower over a convex surface, including the derivative of
// the displacement along the shaft. The paraboloid bounds the front
// hemisphere. The final 3.5 mm ease the onset without flattening a tangent.
#ifndef __METAL_VERSION__
inline void templePush( V3& p, V3& tangent, V3 normal, float pressure, float rate )
#else
inline void templePush( thread float3& p, thread float3& tangent, float3 normal, float pressure, float rate )
#endif
{
	if ( pressure <= -.35f )
		return;
	const float k = pressure >= .35f ? 1.f : ( pressure + .35f ) / .7f;
	p += k * ( pressure + .35f * ( 1.f - k ) ) * normal;
	tangent += k * rate * normal;
}

// Project the final material point, including its longitudinal derivative.
// The measured shaft radius is taken at the pad, proximal to the skin tip.
// Equal-sign supports cannot undo an earlier finger contact.
#ifndef __METAL_VERSION__
inline void padSurface( V3& p, V3& tangent, V4 pad, V4 span, float width, float direction, TempleVec normal,
						ContactShape shape )
#else
inline void padSurface( thread float3& p, thread float3& tangent, float4 pad, float4 span, float width,
						float direction, TempleVec normal, ContactShape shape )
#endif
{
	if ( pad.w <= 0.f || -direction * pad.y <= shape.threshold )
		return;
	const TempleVec q = p - pad.xyz, axis = span.xyz;
	const float inward = hairDot( normal, axis );
	const TempleVec section = axis - inward * normal;
	const float length = hairDot( section, section );
	const float inv = normal.x == 0.f ? span.w : 1.f / ( length > .00001f ? length : .00001f );
	const float along = hairClamp( ( hairDot( q, section ) + width * inward ) * inv );
	const TempleVec gap = q - along * axis;
	const TempleVec slope = ( gap - normal * hairDot( gap, normal ) ) / width;
	const float h = pad.w + shape.padding - .5f * hairDot( slope, gap ) - hairDot( normal, gap );
	const float fade = hairClamp( ( -direction * pad.y - shape.threshold ) / .95f );
	const float k = fade * fade * ( 3.f - 2.f * fade );
	templePush( p, tangent, normal, k * h - .35f * ( 1.f - k ),
				k * ( -hairDot( normal, tangent ) - hairDot( slope, tangent ) ) );
}
inline V4 jointSpan( V4 pad, V4 axis, V4 knuckle ) {
	const TempleVec p = pad.xyz + axis.xyz - knuckle.xyz;
	const float d = p.x * p.x + p.z * p.z;
	return V4{ p.x, p.y, p.z, 1.f / ( d > .00001f ? d : .00001f ) };
}
#ifndef __METAL_VERSION__
inline void handSurface( const TemplePose& pose, V3& p, V3& tangent, float direction, float lean,
						 float widening, ContactShape shape )
#else
inline void handSurface( constant TemplePose& pose, thread float3& p, thread float3& tangent, float direction,
						 float lean, float widening, ContactShape shape )
#endif
{
	const TempleVec normal = TempleVec{ lean, direction, 0.f } * templeReciprocal( 1.f + lean * lean );
	for ( unsigned d = 0; d < 5; ++d ) {
		padSurface( p, tangent, pose.finger[d], pose.axis[d], shape.padWidth + widening, direction, normal,
					shape );
		if ( pose.knuckle[d].w > 0.f )
			padSurface( p, tangent, pose.knuckle[d], jointSpan( pose.finger[d], pose.axis[d], pose.knuckle[d] ),
						shape.jointWidth + widening, direction, normal, shape );
	}
}

// A mobile curl can slide over either face of a digit. The projected
// centre and tangent both move with the closest section on the phalanx.
// The backed mass uses a different, inward-only support above.
#ifndef __METAL_VERSION__
inline void mobilePad( V3& p, V3& tangent, V4 pad, V4 span, float direction, ContactShape shape )
#else
inline void mobilePad( thread float3& p, thread float3& tangent, float4 pad, float4 span, float direction,
					   ContactShape shape )
#endif
{
	if ( pad.w <= 0.f || -direction * pad.y <= shape.threshold )
		return;
	const TempleVec axis = span.xyz;
	const float l2 = hairDot( axis, axis );
	const float reciprocal = 1.f / ( l2 > .00001f ? l2 : .00001f );
	const float u = hairClamp( hairDot( p - pad.xyz, axis ) * reciprocal );
	const TempleVec gap = p - pad.xyz - u * axis;
	const float d2 = hairDot( gap, gap );
	const float radius = pad.w + .12f;
	if ( d2 >= ( radius + .095f ) * ( radius + .095f ) )
		return;
	const float inv = templeReciprocal( d2 > .00001f ? d2 : .00001f );
	const TempleVec n = d2 > .00001f ? gap * inv : TempleVec{ 0, direction, 0 };
	const float h = radius - d2 * inv;
	const float ease = hairClamp( ( h + .095f ) / .19f );
	const float push = ease * ( h + .095f * ( 1.f - ease ) );
	const float derivative = ( u > 0.f && u < 1.f ) ? hairDot( tangent, axis ) * reciprocal : 0.f;
	const TempleVec slope = tangent - derivative * axis;
	const float speed = hairDot( n, slope );
	tangent += ( push * inv ) * ( slope - speed * n ) - ease * speed * n;
	p += push * n;
}
#ifndef __METAL_VERSION__
inline void mobileHand( const TemplePose& pose, V3& p, V3& tangent, float direction, ContactShape shape )
#else
inline void mobileHand( constant TemplePose& pose, thread float3& p, thread float3& tangent, float direction,
						ContactShape shape )
#endif
{
	for ( unsigned d = 0; d < 5; d++ ) {
		mobilePad( p, tangent, pose.finger[d], pose.axis[d], direction, shape );
		if ( pose.knuckle[d].w > 0.f )
			mobilePad( p, tangent, pose.knuckle[d], jointSpan( pose.finger[d], pose.axis[d], pose.knuckle[d] ),
					   direction, shape );
	}
}

#ifndef __METAL_VERSION__
inline bool crownLoaded( const CrownPair& pair, V3 p, ContactShape shape = nellContactShape() )
#else
inline bool crownLoaded( constant CrownPair& pair, float3 p, ContactShape shape = nellContactShape() )
#endif
{
	const V4 r = p.y < 0.f ? pair.left.bounds : pair.right.bounds;
	return ( p.y < -shape.seam || p.y > shape.seam ) && p.x > r.x && p.x < r.y && p.z > r.z && p.z < r.w;
}

inline TempleVec crownWeight( float t ) {
	return TempleVec{ .5f * ( .5f - t ) * ( .5f - t ), .75f - t * t, .5f * ( .5f + t ) * ( .5f + t ) };
}
inline TempleVec crownSlope( float t ) {
	return TempleVec{ t - .5f, -2.f * t, t + .5f };
}

// Quadratic, C1 partition of unity on the fitted support. The derivative
// includes the changing root compliance, sampling coordinates and final
// local clearance correction. No bind normal is substituted for the bend.
#ifndef __METAL_VERSION__
inline V3 crownPoint( const TemplePose& pose, const CrownPair& pair, float arc, V3 bind, V3& tangent,
					  ContactShape shape = nellContactShape() )
#else
inline float3 crownPoint( constant TemplePose& pose, constant CrownPair& pair, float arc, float3 bind,
						  thread float3& tangent, ContactShape shape = nellContactShape() )
#endif
{
	if ( arc < 0.f || !crownLoaded( pair, bind, shape ) )
		return bind;
	const float direction = bind.y < 0.f ? 1.f : -1.f;
	const float a = ( shape.bounds.y - bind.x ) / shape.pitch;
	const float b = ( bind.z - shape.lower ) / shape.pitch;
	const int i = int( a + .5f ), j = int( b + .5f );
	const float x = a - float( i ), z = b - float( j );
	const TempleVec u = crownWeight( x ), v = crownWeight( z );
	const TempleVec dx = crownSlope( x ) * ( -tangent.x / shape.pitch ),
					dz = crownSlope( z ) * ( tangent.z / shape.pitch );
	TempleVec shift{}, derivative{};
	for ( int y = 0; y < 3; ++y )
		for ( int k = 0; k < 3; ++k ) {
			const int row = j + y - 1, lane = i + k - 1;
			if ( row < 0 || row >= CrownRows || lane < 0 || lane >= CrownLanes )
				continue;
			const TempleVec delta =
				direction > 0.f ? pair.left.shift[row][lane].xyz : pair.right.shift[row][lane].xyz;
			shift += ( u[k] * v[y] ) * delta;
			derivative += ( dx[k] * v[y] + u[k] * dz[y] ) * delta;
		}
	// The perimeter is joined to the surrounding updo. The value and
	// derivative vanish together, including along the moving rear locks.
	const float y = hairClamp( ( -direction * bind.y - shape.seam ) / shape.feather );
	const V4 bounds = shape.bounds;
	const bool front = bind.x > .5f * ( bounds.x + bounds.y ), up = bind.z > .5f * ( bounds.z + bounds.w );
	const float hx = hairClamp( ( front ? bounds.y - bind.x : bind.x - bounds.x ) / shape.pitch );
	const float hz = hairClamp( ( up ? bounds.w - bind.z : bind.z - bounds.z ) / shape.pitch );
	const float sx = hx * hx * ( 3.f - 2.f * hx );
	const float sy = y * y * ( 3.f - 2.f * y );
	const float sz = hz * hz * ( 3.f - 2.f * hz );
	const float side = sx * sy * sz;
	const float sideRate = ( front ? -6.f : 6.f ) / shape.pitch * hx * ( 1.f - hx ) * tangent.x * sy * sz -
						   6.f / shape.feather * direction * y * ( 1.f - y ) * tangent.y * sx * sz +
						   ( up ? -6.f : 6.f ) / shape.pitch * hz * ( 1.f - hz ) * tangent.z * sx * sy;
	const float f = hairClamp( arc * .25f );
	const float free = f * ( 2.f - f );
	const float w = side * free;
	const float rate = side * .5f * ( 1.f - f ) + sideRate * free;
	TempleVec p = bind + w * shift;
	tangent += w * derivative + rate * shift;
	// The follicle has no translation, even if a nail grazes it.
	TempleVec contact = p, next = tangent;
	handSurface( pose, contact, next, direction, 0.f, 0.f, shape );
	const float edge = hairClamp( arc / .72f );
	const float mix = side * edge * ( 2.f - edge );
	const float d = side * ( 2.f / .72f ) * ( 1.f - edge ) + sideRate * edge * ( 2.f - edge );
	tangent += mix * ( next - tangent ) + d * ( contact - p );
	return p + mix * ( contact - p );
}

#ifndef __METAL_VERSION__
inline V3 templePoint( const TemplePose& pose, const CrownPair& pair, unsigned bank, float arc, V3 bind,
					   V3& tangent, bool brow, ContactShape shape = nellContactShape(), bool follows = false,
					   V3 proposal = {}, V3 alongProposal = {} )
#else
inline float3 templePoint( constant TemplePose& pose, constant CrownPair& pair, unsigned bank, float arc,
						   float3 bind, thread float3& tangent, bool brow,
						   ContactShape shape = nellContactShape(), bool follows = false,
						   float3 proposal = float3( 0 ), float3 alongProposal = float3( 0 ) )
#endif
{
	if ( bank == 8 )
		return crownPoint( pose, pair, arc, bind, tangent, shape );
	if ( !bank || arc < 0.f || ( bank == 7 && arc >= ArchExtent ) )
		return bind;
	const unsigned guide = templeGuide( bank, bind, brow, shape );
	const bool arch = bank == 7;
	const float scale = 1.f / shape.spacing;
	// Ease out of the follicle over the first guide interval.
	// Derivative du/d(along) follows the same material point under load.
	const float along = arc * ( arch ? 9.f / ArchExtent : scale );
	const float taper = !arch ? hairClamp( 1.f - along ) : 0.f;
	const float u = along * ( 1.f - .14f * taper * taper );
	const float rate = arch ? 9.f * shape.spacing / ArchExtent : 1.f - .14f * taper * ( 3.f * taper - 2.f );
	if ( u >= 12.f )
		return bind + pose.shift[guide][12].xyz;
	const unsigned j = unsigned( u );
	const float t = u - float( j );
	// A short curvature fairing before Hermite interpolation spreads
	// sharp contact over neighbouring sections. Keep the follicle and
	// both comb attachments exact.
	const TempleVec here = pose.shift[guide][j].xyz, there = pose.shift[guide][j + 1].xyz;
	const TempleVec prev = j ? pose.shift[guide][j - 1].xyz : here;
	const TempleVec next = j < 11 ? pose.shift[guide][j + 2].xyz : there;
	const TempleVec a = !arch && j ? here + .064f * ( prev + there - 2.f * here ) : here;
	const TempleVec b = !arch && j < 11 ? there + .064f * ( here + next - 2.f * there ) : there;
	const TempleVec start =
		j ? .5f * ( there - prev )
		  : TempleVec{ pose.shift[guide][0].w, pose.shift[guide][1].w, pose.shift[guide][2].w } / .86f;
	const TempleVec stop = j < ( arch ? 8u : 11u ) ? .5f * ( next - here ) : TempleVec{};
	// Cubic Hermite displacements, with the derivative along the
	// original arclength. Keep the ribbon edge and highlight attached.
	const TempleVec m = 3.f * ( b - a ) - 2.f * start - stop;
	const TempleVec n = start + stop - 2.f * ( b - a );
	tangent += rate * scale * ( start + t * ( 2.f * m + 3.f * t * n ) );
	TempleVec p = bind + a + t * ( start + t * ( m + t * n ) );
	// The moving lock carries nearby followers. Let their own bend and
	// inertia separate them smoothly, before resolving skin or fingertip
	// contact. Differentiate the saturating slip along the same tangent.
	if ( follows ) {
		const TempleVec d = proposal - p, slope = alongProposal - tangent;
		const float radius = arch ? shape.archSlipCm : shape.looseSlipCm;
		const float inv = templeReciprocal( radius * radius + hairDot( d, d ) );
		const float share = ( arch ? shape.archShare : shape.looseShare ) * radius * inv;
		p += share * d;
		tangent += share * ( slope - d * ( hairDot( d, slope ) * inv * inv ) );
	}
	const bool left = negativeTemple( guide );
	{
		// A pin constrains translation, not the fibre's exit tangent.
		if ( arc == 0.f )
			return bind;
		const bool tail = arch && arc > .5f * ArchExtent;
		const float f = hairClamp( ( tail ? ArchExtent - arc : arc ) / 1.45f );
		TempleVec lifted = p, turning = tangent;
		handSurface( pose, lifted, turning, left ? 1.f : -1.f, pose.shift[guide][3].w,
					 arch ? shape.archSpread : 0.f, shape );
		const float w = f * f * ( 3.f - 2.f * f );
		const float speed = f * ( 1.f - f ) * ( tail ? -6.f : 6.f ) / 1.45f;
		tangent += w * ( turning - tangent ) + speed * ( lifted - p );
		p += w * ( lifted - p );
	}
	if ( shape.orbital )
		faceSurface( p, tangent, arc );
	if ( !arch ) {
		const unsigned side = left ? 0 : 1;
		const float signY = side ? 1.f : -1.f;
		const TempleVec outward{ 0, signY, 0 };
		const TempleVec mirror{ 1.f, signY, 1.f };
		const TempleVec ear = p - shape.ear * mirror;
		const auto radii = shape.earRadii;
		const TempleVec slope = ear * TempleVec{ 1.f / ( radii.x * radii.x ), 0, 1.f / ( radii.z * radii.z ) };
		const float r2 = hairDot( ear, slope );
		templePush( p, tangent, outward, radii.y * ( 1.f - r2 * ( .5f + .125f * r2 ) ) - signY * ear.y,
					-radii.y * ( 1.f + .5f * r2 ) * hairDot( slope, tangent ) - signY * tangent.y );
		// A lock can slide between the moving drop and the pin on an
		// interrupted brush. Continue the upper hoop's support to the hinge.
		if ( shape.pinDepth > 0.f ) {
			const TempleVec pin = p - shape.pin * mirror;
			const TempleVec radial = pin * TempleVec{ 1.f, 0, shape.pinZ };
			templePush( p, tangent, outward,
						shape.pinDepth * ( 1.f - .5f * hairDot( pin, radial ) ) - signY * pin.y,
						-shape.pinDepth * hairDot( radial, tangent ) - signY * tangent.y );
		}
		const V4 stone = pose.stone[side];
		if ( shape.stoneDepth > 0.f && stone.w > 0.f ) {
			const TempleVec rel = p - stone.xyz;
			const TempleVec tilt = rel * TempleVec{ 1.f, 0, shape.stoneZ };
			templePush( p, tangent, outward,
						shape.stoneDepth * ( 1.f - .5f * hairDot( rel, tilt ) ) - signY * rel.y,
						-shape.stoneDepth * hairDot( tilt, tangent ) - signY * tangent.y );
		}
	}
	return p;
}
#ifndef __METAL_VERSION__
inline V3 crownPoint( const TempleState& pose, float arc, V3 bind, V3& tangent ) {
	return crownPoint( pose, pose.support, arc, bind, tangent );
}
inline V3 templePoint( const TempleState& pose, unsigned bank, float arc, V3 bind, V3& tangent,
					   bool brow = false ) {
	return templePoint( pose, pose.support, bank, arc, bind, tangent, brow );
}
} // namespace orra
#endif
