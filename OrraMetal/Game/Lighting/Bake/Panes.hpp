#pragma once
#include "Game/Lighting/Bake/Atlas.hpp"
#include "Game/Lighting/Bake/PaneSource.hpp"
#include <cmath>

namespace orra::bake {
// A projected pane is a connected group of coplanar luminous triangles.
// Retain both authored sides of a fanlight. Their cosine lobes face in
// opposite directions and share the budget of a single nearby fixture.
struct Pane {
	struct Patch {
		V4 a;	 // Parcel-local corner in cm, signed emitting side in W.
		V4 u;	 // First edge in cm, triangle area in square cells in W.
		V4 v;	 // Second edge in cm, stable quadrature phase in W.
		V4 flux; // RGB integrated power divided by 4 pi times squared pitch.
	};
	static_assert( sizeof( Patch ) == 16 * sizeof( float ) );
	int axis;
	uint32_t light = 0; // One-based parcel-local ordinal. Zero means independent.
	V3 low, high;
	std::vector<Patch> patches;
	V3 total{};
	float area = 0.f;

	// A proxy must project onto the emitting surface within half a
	// cell of the plane. A light beyond the wall remains independent.
	bool covers( V3 local ) const {
		if ( std::abs( local[axis] - low[axis] ) > .5f * PitchCm )
			return false;
		const int i = ( axis + 1 ) % 3, j = ( axis + 2 ) % 3;
		if ( local[i] < low[i] || local[i] > high[i] || local[j] < low[j] || local[j] > high[j] )
			return false;
		for ( const auto& piece : patches ) {
			const V3 d = local - piece.a.xyz;
			const float determinant = piece.u[i] * piece.v[j] - piece.u[j] * piece.v[i];
			const float u = ( d[i] * piece.v[j] - d[j] * piece.v[i] ) / determinant;
			const float v = ( d[j] * piece.u[i] - d[i] * piece.u[j] ) / determinant;
			if ( u >= -.00001f && v >= -.00001f && u + v <= 1.00001f )
				return true;
		}
		return false;
	}

	// Only material 45 uses the negative source tag. Paving and water
	// have unrelated uv.w conventions and never enter this function.
	static uint32_t ordinal( const Vertex& a, const Vertex& b, const Vertex& c ) {
		const float u = a.uv.w, v = b.uv.w, w = c.uv.w;
		if ( u >= 0.f && v >= 0.f && w >= 0.f )
			return 0;
		if ( !( u < 0.f && u >= -0x1p24f && u == v && u == w && u == std::trunc( u ) ) || a.p.w != 45.f ||
			 b.p.w != 45.f || c.p.w != 45.f )
			throw std::invalid_argument( "Invalid luminous glass source" );
		return uint32_t( -u );
	}

	static void append( std::vector<Pane>& groups, const Vertex& a, const Vertex& b, const Vertex& c,
						uint32_t light ) {
		// Use the same broad-glass branch as the material. Hotter bulb
		// geometry is already represented by the registered gas lights.
		const float peak = std::max( { a.c.w, b.c.w, c.c.w } );
		if ( peak <= 0.f || peak >= BulbThreshold )
			return;
		const V3 u = b.p.xyz - a.p.xyz, v = c.p.xyz - a.p.xyz;
		const V3 cross = simd_cross( u, v ), size = simd_abs( cross );
		const int axis = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
		if ( size[axis] < 1.f || std::abs( u[axis] ) > .01f || std::abs( v[axis] ) > .01f )
			return;
		const V3 low = simd_min( a.p.xyz, simd_min( b.p.xyz, c.p.xyz ) );
		const V3 high = simd_max( a.p.xyz, simd_max( b.p.xyz, c.p.xyz ) );
		if ( high.z < -Height * PitchCm / 2 || low.z > Height * PitchCm / 2 )
			return;
		const float area = size[axis] * .5f / ( PitchCm * PitchCm );
		// Average the lead coverage, grit and convection of Glass.metal.
		// Flux of a Lambertian patch of area A and radiance L is pi*A*L.
		constexpr float open = 1.f - 2.f * LeadHalfWidth;
		constexpr float transmission =
			ConvectionMean * GritMean * ( 1.f - LeadOpacity * ( 1.f - open * open ) );
		const V3 pass =
			a.uv.z <= -65536.f ? casement::power( a, b, c ) : V3{ transmission, transmission, transmission };
		const V3 power = ( a.c.xyz * a.c.w + b.c.xyz * b.c.w + c.c.xyz * c.c.w ) * ( area * pass / 12.f );
		if ( !simd_all( power >= 0.f ) || !std::isfinite( simd_reduce_add( power ) + area ) ||
			 !simd_all( low > -127.f * PitchCm ) || !simd_all( high < 127.f * PitchCm ) )
			throw std::invalid_argument( "Invalid emitting glass" );
		if ( simd_all( power == 0.f ) )
			return;
		const float n = a.n[axis] + b.n[axis] + c.n[axis];
		const float side = copysignf( 1.f, n == 0.f ? cross[axis] : n );
		auto group = std::find_if( groups.rbegin(), groups.rend(), [&]( const Pane& pane ) {
			return pane.light == light && pane.axis == axis && simd_all( low <= pane.high + .01f ) &&
				   simd_all( high >= pane.low - .01f );
		} );
		if ( group == groups.rend() ) {
			groups.push_back( { axis, light, low, high, {} } );
			group = groups.rbegin();
		}
		auto& pane = *group;
		pane.low = simd_min( pane.low, low );
		pane.high = simd_max( pane.high, high );
		// Start each triangle at a different point in the sequence.
		const unsigned initial =
			unsigned( int( low.x ) ) * 31u + unsigned( int( low.y ) ) * 47u + unsigned( int( low.z ) ) * 13u;
		const float phase = float( ( initial + 137u * unsigned( pane.patches.size() ) ) % Atlas::samples );
		pane.patches.push_back( { simd_make_float4( a.p.xyz, side ), simd_make_float4( u, area ),
								  simd_make_float4( v, phase ), simd_make_float4( power, 0.f ) } );
		pane.area += area;
		pane.total += power;
	}
};
} // namespace orra::bake
