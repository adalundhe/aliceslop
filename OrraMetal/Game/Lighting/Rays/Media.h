#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/Rays/WaterColumn.h"
#include "Game/Lighting/Rays/WaterIndex.h"
#include "Resources/Generated/OpticalMedia.hpp"
namespace orra::lighting {
#endif
#ifdef __METAL_VERSION__
constant float
#else
inline constexpr float
#endif
	RayReceiverCm = 3600.f;
struct DistrictMedia {
	V4 scatterIor;
	V4 lossPhase;
	V4 glassIor;
	V4 bedThickness;
	V4 molecular;
	water_column::Window window;
};
static_assert( sizeof( DistrictMedia ) == 640 );
// Cut-independent water lookup. The wave atlas is sparse and deliberately
// omits quiet cells. Material availability never depends on that atlas.
struct LiquidFootprint {
	V4 bounds;	// inclusive plan in render-relative centimetres, low XY and high XY
	V4 surface; // rest Z, optical record, bed Z and reserved
};
// Reserved ranges separate current surface conditions from registered
// initial fills. Active rows 1..64. Row zero is the exterior medium.
enum : unsigned { LiquidFillFirst = 65, LiquidFillCount = 8, LiquidRouteCount = 2048 };
struct MediumBank {
	V4 count; // surveyed bodies, unique live media, all rendered reaches, live joins
	LiquidFootprint bodies[64];
	DistrictMedia records[LiquidFillFirst + LiquidFillCount];
	unsigned routes[LiquidRouteCount];
};
static_assert( sizeof( MediumBank ) <= 65536 );
#ifdef __METAL_VERSION__
inline unsigned liquidIndex( constant MediumBank& bank, float tag ) {
#else
inline unsigned liquidIndex( const MediumBank& bank, float tag ) {
#endif
	if ( !( tag >= 1.f && tag <= bank.count.z && tag <= float( LiquidRouteCount ) ) )
		return 0;
	const unsigned i = unsigned( tag );
	if ( float( i ) != tag )
		return 0;
	const unsigned value = bank.routes[i - 1];
	return value < LiquidFillFirst + LiquidFillCount ? value : 0;
}
#ifdef __METAL_VERSION__
inline unsigned findMedium( constant MediumBank& bank, float3 p ) {
#else
inline unsigned findMedium( const MediumBank& bank, V3 p ) {
#endif
	unsigned result = 0;
	float best = .25f;
	bool closed = false;
	for ( unsigned i = 0; i < unsigned( bank.count.x ); ++i ) {
		const auto body = bank.bodies[i];
		const auto q = body.bounds;
		if ( p.x < q.x || p.y < q.y || p.x > q.z || p.y > q.w )
			continue;
		const float dz = p.z - body.surface.x;
		const float distance = dz < 0.f ? -dz : dz;
		if ( distance > best )
			continue;
		// Prefer the containing half-open cell over its left or lower
		// neighbour exactly on a shared edge. A solitary outer edge
		// still belongs to its owner, even on a negative-world parcel.
		const bool edge = p.x == q.z || p.y == q.w;
		if ( result && distance == best && ( !closed || edge ) )
			continue;
		best = distance;
		closed = edge;
		result = unsigned( body.surface.y );
	}
	return result;
}
#ifndef __METAL_VERSION__
inline DistrictMedia
medium( const Resource<resources::OpticalMedia::Data>& asset = resources::OpticalMedia::District ) {
	const auto& a = asset.data;
	if ( !( simd_all( a.scatterPerCm >= 0.f ) && simd_all( a.turbidAbsorptionPerCm >= 0.f ) &&
			simd_all( a.glassAbsorptionPerCm >= 0.f ) && a.glassIor > 1.f && a.waterIor > 1.f &&
			a.paneThicknessCm > 0.f && std::abs( a.phaseG ) < 1.f && simd_all( a.bedAlbedo >= 0.f ) &&
			simd_all( a.bedAlbedo <= 1.f ) ) )
		throw std::invalid_argument( "Invalid district medium" );
	return {
		simd_make_float4( a.scatterPerCm, a.waterIor ),
		simd_make_float4( a.turbidAbsorptionPerCm, a.phaseG ),
		simd_make_float4( a.glassAbsorptionPerCm, a.glassIor ),
		simd_make_float4( a.bedAlbedo, a.paneThicknessCm ),
		V4{ transport::waterAbsorption[0], transport::waterAbsorption[1], transport::waterAbsorption[2], 0.f },
		water_column::skyWindow( a.waterIor, a.phaseG ) };
}
// Refresh at publication of a new physical state. A changed index
// also moves the critical cone and its angular quadrature.
inline void bindWater( DistrictMedia& receiver, refraction::WaterState state ) {
	const float index = float( refraction::inAir( state ) );
	if ( index == receiver.scatterIor.w )
		return;
	const auto replacement = water_column::skyWindow( index, receiver.lossPhase.w );
	receiver.window = replacement;
	receiver.scatterIor.w = index;
}
} // namespace orra::lighting
#endif
