#pragma once
#ifndef __METAL_VERSION__
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
namespace orra {
using PanelV = V3;
#else
using PanelV = float3;
#endif

// Displacement over a closed 16-gore skirt. There is a sewn row at the
// waist and three simulated rows. Evaluate identical values and first
// derivatives on CPU (attachments, loads) and GPU (position, normal).
struct ClothSurface {
	PanelV cm, dx, dy, dz;
	PanelV carry( PanelV n ) const {
#ifdef __METAL_VERSION__
		return n.x * cross( dy, dz ) + n.y * cross( dz, dx ) + n.z * cross( dx, dy );
#else
		return n.x * simd_cross( dy, dz ) + n.y * simd_cross( dz, dx ) + n.z * simd_cross( dx, dy );
#endif
	}
#ifndef __METAL_VERSION__
	float determinant() const { return simd_dot( simd_cross( dx, dy ), dz ); }
#endif
};
// Shared support for simulation, deformation, and history.
// The fourth component of each radial control is one word of a
// paired-frame contact array. Each surface and its history use exactly
// the same stations and transport. No centre or normal is quantised.
#ifdef __METAL_VERSION__
#define ORRA_PANEL_CONTROL constant
#else
#define ORRA_PANEL_CONTROL const
#endif
struct ClothSupport {
	PanelV center;
	float radius;
	PanelV normal;
	float load;
	enum : unsigned { slots = 6 };
	static ClothSupport at( ORRA_PANEL_CONTROL V4* p, unsigned i ) {
		const unsigned k = i * 8;
		return { PanelV{ p[k].w, p[k + 1].w, p[k + 2].w }, p[k + 3].w,
				 PanelV{ p[k + 4].w, p[k + 5].w, p[k + 6].w }, p[k + 7].w };
	}
#ifndef __METAL_VERSION__
	void store( V4* p, unsigned i ) const {
		const unsigned k = i * 8;
		for ( unsigned a = 0; a < 3; ++a ) {
			p[k + a].w = center[a];
			p[k + 4 + a].w = normal[a];
		}
		p[k + 3].w = radius;
		p[k + 7].w = load;
	}
#endif
	static float inner( PanelV a, PanelV b ) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	struct Fade {
		float value, slope;
	};
	static Fade ramp( float t ) {
		if ( t <= 0.f )
			return { 0, 0 };
		if ( t >= 1.f )
			return { 1, 0 };
		return { t * t * ( 3.f - 2.f * t ), 6.f * t * ( 1.f - t ) };
	}
	// Apply a smooth finite support. The cap continues on its tangent
	// at slope two. The textile approaches the obstacle with a compliant
	// residual gap, so nested layers retain different positions. Carry
	// the exact derivatives, including both material edge tapers.
	float cuffRise() const { return .18f * radius; }
	ClothSurface press( ClothSurface s, Fade edge, PanelV shaft, bool shin ) const {
		if ( load <= 0.f )
			return s;
		const PanelV d = s.cm - center;
		const float along = inner( d, normal );
		const float feather = 1.8f;
		if ( along <= -1.5f * radius || along >= radius + feather + ( shin ? cuffRise() : 0.f ) )
			return s;
		const PanelV across = d - along * normal;
		// The upper curve has a real shaft. Its axis comes from the
		// same two posed sites even when the thigh is horizontal. The
		// cap's slope is continuous at either end of the straight run.
		const float shaft2 = inner( shaft, shaft );
		PanelV residual;
		PanelV slope{ 0, 0, 0 };
		float q, support = radius;
		if ( shaft2 > .0001f && !shin ) {
			const PanelV axis = shaft / sqrt( shaft2 );
			const float alongAxis = inner( across, axis );
			const float station = alongAxis < -radius ? -radius : alongAxis > radius ? radius : alongAxis;
			residual = across - station * axis;
			q = inner( residual, residual );
		} else {
			const float lateral = sqrt( normal.x * normal.x + normal.y * normal.y );
			const float scale = lateral > 1.e-6f ? normal.z / lateral : 0.f;
			const PanelV grain =
				lateral > 1.e-6f ? PanelV{ scale * normal.x, scale * normal.y, -lateral } : PanelV{ 1, 0, 0 };
			residual = across - .56f * inner( across, grain ) * grain;
			q = inner( across, residual );
			if ( shin && shaft2 > .0001f ) {
				const float length = sqrt( shaft2 );
				const PanelV axis = shaft / length;
				const float descent = inner( across, axis );
				if ( descent > 0.f ) {
					// The knee-to-calf spacing sets the ruler. Continue
					// only toward the real boot, leaving the original
					// proximal knot untouched. Retain the softer axial cap.
					const auto share = ramp( descent / ( .52f * length ) );
					const float over = descent > 1.25f * length ? descent - 1.25f * length : 0.f;
					const auto radial = across - descent * axis;
					const float extended = inner( radial, radial ) + .44f * over * over;
					const auto derivative = radial + .44f * over * axis;
					residual += share.value * ( derivative - residual ) +
								( .5f * share.slope / ( .52f * length ) ) * ( extended - q ) * axis;
					q += share.value * ( extended - q );
					// Posed cuff at bind z22 measured 10.18 to 10.19
					// cm versus 8.8 cm at the upper calf. Use the same
					// section for position, strain and normal transport.
					const auto turn = ramp( ( descent / length - .32f ) / .87f );
					support += turn.value * cuffRise();
					slope = axis * ( turn.slope * cuffRise() / ( .87f * length ) );
				}
			}
		}
		if ( q >= 4.f * support * support )
			return s;
		float cap, gradient, width;
		if ( q >= .8f * support * support ) {
			const float a = sqrt( q );
			width = 2.2360679775f;
			cap = width * support - 2.f * a;
			gradient = 2.f / a;
		} else {
			cap = sqrt( support * support - q );
			width = support / cap;
			gradient = 1.f / cap;
		}
		const float overlap = cap - along;
		if ( overlap <= -feather )
			return s;
		const float u = 1.f + overlap / feather;
		const float amount = overlap > 0.f ? overlap + .6f / u : .6f * u * u;
		const float change = overlap > 0.f ? 1.f - 1.f / ( 3.f * u * u ) : ( 2.f / 3.f ) * u;
		const auto back = ramp( 2.f * ( along / radius + 1.5f ) );
		const float gain = load * edge.value;
		const PanelV grad = gain * ( amount * ( 2.f / radius ) * back.slope * normal -
									 change * back.value * ( normal + gradient * residual - width * slope ) );
		const float extent = load * back.value * amount;
		s.cm += normal * ( extent * edge.value );
		s.dx += normal * inner( grad, s.dx );
		s.dy += normal * inner( grad, s.dy );
		s.dz += normal * ( inner( grad, s.dz ) + extent * edge.slope );
		return s;
	}
};
inline ClothSurface settleCloth( ORRA_PANEL_CONTROL V4* controls, float height, ClothSurface surface ) {
	// Swing is pinned at 90. The actual foundations continue above
	// that guide. Only local contact may move that section. Fade to
	// zero below the independent fixed sash, which starts at z101.4.
	if ( height <= 30.f || height >= 100.5f ||
		 ( controls[7].w <= 0.f && controls[15].w <= 0.f && controls[23].w <= 0.f && controls[31].w <= 0.f &&
		   controls[39].w <= 0.f && controls[47].w <= 0.f ) )
		return surface;
	const auto high = ClothSupport::ramp( ( 100.5f - height ) / 5.f );
	const auto low = ClothSupport::ramp( ( height - 30.f ) / 10.f );
	const ClothSupport::Fade edge{ low.value * high.value,
								   .1f * low.slope * high.value - low.value * high.slope / 5.f };
	for ( unsigned i = 0; i < ClothSupport::slots; i += 3 ) {
		const auto thigh = ClothSupport::at( controls, i );
		const auto knee = ClothSupport::at( controls, i + 1 );
		const auto calf = ClothSupport::at( controls, i + 2 );
		const PanelV d = knee.center - thigh.center;
		const PanelV shaft =
			knee.load > 0.f ? d - ClothSupport::inner( d, thigh.normal ) * thigh.normal : PanelV{ 0, 0, 0 };
		surface = thigh.press( surface, edge, shaft, false );
		surface = knee.press( surface, edge, PanelV{ 0, 0, 0 }, false );
		const auto leg = calf.center - knee.center;
		const PanelV shin =
			knee.load > 0.f ? leg - ClothSupport::inner( leg, calf.normal ) * calf.normal : PanelV{ 0, 0, 0 };
		surface = calf.press( surface, edge, shin, true );
	}
	return surface;
}
#undef ORRA_PANEL_CONTROL

struct ClothArc {
	PanelV p, t;
	ClothArc( PanelV a, PanelV b, PanelV c, PanelV d, float f ) {
		const PanelV left = .5f * ( c - a );
		const PanelV right = .5f * ( d - b );
		const PanelV second = 3.f * ( c - b ) - 2.f * left - right;
		const PanelV third = left + right - 2.f * ( c - b );
		p = b + f * ( left + f * ( second + f * third ) );
		t = left + f * ( 2.f * second + 3.f * f * third );
	}
};
#ifdef __METAL_VERSION__
inline ClothSurface clothSurface( constant V4* offsets, PanelV p )
#else
inline ClothSurface clothSurface( const V4* offsets, PanelV p )
#endif
{
	const PanelV x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 };
	if ( p.z >= 90.f )
		return settleCloth( offsets, p.z, ClothSurface{ p, x, y, z } );
	constexpr float perRad = 2.54647908947f;
	const float r = p.x * p.x + p.y * p.y;
	const float h = ( 90.f - p.z ) * .05f;
#ifdef __METAL_VERSION__
	const float turn = atan2( p.y, p.x ) * perRad + 16.f;
#else
	const float turn = atan2f( p.y, p.x ) * perRad + 16.f;
#endif
	const int i = int( turn ) & 15;
	const float u = turn - float( int( turn ) ), v = h < 3.f ? h : 3.f;
	const auto band = int( v ) < 2 ? int( v ) : 2;
	// Periodic around the waist. Shared slopes on both sides of each
	// ring. Mirror the end samples so the transition to the pinned
	// bodice and to the hanging finish is flat in displacement space.
	const ClothArc top( offsets[( i + 15 ) & 15].xyz, offsets[i].xyz, offsets[( i + 1 ) & 15].xyz,
						offsets[( i + 2 ) & 15].xyz, u );
	const ClothArc mid( offsets[16 + ( ( i + 15 ) & 15 )].xyz, offsets[16 + i].xyz,
						offsets[16 + ( ( i + 1 ) & 15 )].xyz, offsets[16 + ( ( i + 2 ) & 15 )].xyz, u );
	const ClothArc low( offsets[32 + ( ( i + 15 ) & 15 )].xyz, offsets[32 + i].xyz,
						offsets[32 + ( ( i + 1 ) & 15 )].xyz, offsets[32 + ( ( i + 2 ) & 15 )].xyz, u );
	const PanelV pin = { 0, 0, 0 };
	const PanelV a = band == 1 ? pin : top.p, b = band == 0 ? pin : band == 1 ? top.p : mid.p;
	const PanelV c = band == 0 ? top.p : band == 1 ? mid.p : low.p, d = band == 1 ? low.p : mid.p;
	const ClothArc span( a, b, c, d, v - float( band ) );
	const ClothArc around( band == 1 ? pin : top.t,
						   band == 0   ? pin
						   : band == 1 ? top.t
									   : mid.t,
						   band == 0   ? top.t
						   : band == 1 ? mid.t
									   : low.t,
						   band == 1 ? low.t : mid.t, v - float( band ) );
	const PanelV shear = around.p * ( perRad / ( r > .001f ? r : .001f ) );
	const ClothSurface coarse{ p + span.p, x - p.y * shear, y + p.x * shear, z - .05f * span.t };
	return settleCloth( offsets, p.z, coarse );
}
#ifndef __METAL_VERSION__
} // namespace orra
#endif
