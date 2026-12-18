#pragma once
#include "Game/Physics/SurfaceFrame.h"
#include "Engine/Physics/Rigid/Types.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Runtime/Visibility.hpp"
#include "Game/Lighting/ParticleTable.hpp"
#include "Game/Graphs/Generated/ParticleOptics.hpp"
#include "Game/Graphs/Generated/ContactFinish.hpp"
#include "Game/Graphs/Generated/DisplayResponse.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <stdexcept>

namespace orra::physics::surface {
// Borrow the actual immutable optical table and the unjittered, guarded
// view for one submission. Nothing here belongs to a simulation snapshot.
class Lens {
	Visibility volume;
	V4 depth;
	V4 eye;
	float nearCm, focusCm, aperturePxCm, exposure;
	std::span<const lighting::Coefficients> table;

public:
	Lens( M4 guarded, V4 eyes, V4 viewport, V4 focus, std::span<const lighting::Coefficients> optics )
		: volume( guarded ), depth( simd_transpose( guarded ).columns[3] ), eye( eyes ), focusCm( focus.x ),
		  aperturePxCm( viewport.w ), exposure( focus.z ), table( optics ) {
		// The engine uses reversed Metal depth, so w - z is the near plane.
		const auto plane = depth - simd_transpose( guarded ).columns[2];
		const auto scale = simd_dot( plane.xyz, depth.xyz );
		if ( !( scale > 0 && std::abs( simd_length_squared( depth.xyz ) - 1 ) < .001f && eye.w > 0 &&
				eye.w < 1.e8f && focusCm > 0 && focusCm < 1.e7f && aperturePxCm >= 0 && aperturePxCm < 1.e10f &&
				exposure > 0 && exposure < 1.e8f && viewport.x > 0 && viewport.y > 0 &&
				table.size() == unsigned( Material::Count ) ) )
			throw std::invalid_argument( "Invalid surface lens" );
		for ( auto col : guarded.columns )
			if ( !std::isfinite( simd_reduce_add( simd_abs( col ) ) ) )
				throw std::invalid_argument( "Nonfinite surface projection" );
		nearCm = -simd_dot( plane, simd_make_float4( eye.xyz, 1.f ) ) / scale;
		if ( !( nearCm > 0 && std::isfinite( nearCm ) ) )
			throw std::invalid_argument( "Missing surface near plane" );
	}

	bool visible( V3 centreCm, float radiusCm, V3 unitNormal, float halfDepthCm ) const {
		// Shader support is a disk with normal tolerance. Bound each
		// coordinate across the entire cylinder, including the rim and
		// back of the slab. Crossing a plane at the centre is insufficient.
		// The shader tests h = dot(delta, n), so its thickness along
		// the unit axis is tolerance / |n| even for an encoded normal.
		const float n2 = simd_length_squared( unitNormal );
		if ( !( n2 > 0 && std::isfinite( n2 ) ) )
			return false;
		const V3 axis = simd_abs( unitNormal ) / std::sqrt( n2 );
		const V3 ext = radiusCm * simd::sqrt( simd_max( V3{}, 1.f - axis * axis ) ) +
					   halfDepthCm * simd_abs( unitNormal ) / n2 + .01f;
		return volume.intersects( centreCm - ext, centreCm + ext );
	}
	struct Footprint {
		float axialCm, weightedPixels, spreadPixels;
	};
	Footprint project( const SurfaceStamp& s ) const {
		const auto c = s.centreRadiusCm;
		const float axial = std::max( nearCm, simd_dot( depth, simd_make_float4( c.xyz, 1.f ) ) );
		// Perspective area differential at the centre of the mark.
		// Integral of (1-r^2/R^2)^2 over the disk is pi R^2 / 3.
		const float radius = c.w * eye.w / axial;
		const float inclination = std::abs( simd_dot( eye.xyz - c.xyz, s.normalDepthCm.xyz ) ) / axial;
		constexpr float pi = std::numbers::pi_v<float>;
		const float pixels = ( pi / 3.f ) * radius * radius * inclination;
		const float coc = std::min( 14.f, aperturePxCm * std::abs( 1.f / axial - 1.f / focusCm ) );
		// Resolve blends from the pinhole to the finite pupil.
		const float t = std::clamp( ( coc - .65f ) / .70f, 0.f, 1.f );
		return { axial, pixels, pixels + 1.f + pi * coc * coc * ( t * t * ( 3.f - 2.f * t ) ) };
	}
	// Estimate change under neutral incident light. The actual BRDF,
	// occlusion, town texture, weather and neighbouring marks are unknown
	// before the pass. This score only resolves overflow.
	float importance( const SurfaceStamp& s, Material material, float wetness ) const {
		if ( material == Material::None || material >= Material::Count )
			throw std::invalid_argument( "Unknown optical surface" );
		const auto& m = table[unsigned( material )];
		const auto bare = graph::ParticleOptics::evaluate(
			{ m.baseRough.xyz, m.baseRough.w, m.emissionMetal.w, wetness, m.attenuationIor.w, m.asymmetry } );
		const V4 color = s.pigment.colorRough.w > 0 ? __builtin_convertvector( s.pigment.colorRough, V4 )
													: table[unsigned( Material::Dust )].baseRough;
		const auto finish =
			graph::ContactFinish::evaluate( { bare.albedo, bare.roughness, m.emissionMetal.w, s.response.x,
											  s.response.y, s.response.z, color.xyz, color.w } );
		const auto footprint = project( s );
		const float fraction = footprint.weightedPixels / footprint.spreadPixels;
		const V4 glow = __builtin_convertvector( s.pigment.glow, V4 );
		const V3 emission = s.response.z > 0 ? 3.f * glow.xyz / std::max( 1.f, 3.f * glow.w ) : V3{};
		const V3 before = bare.albedo + m.emissionMetal.xyz;
		const V3 after = before + ( finish.albedo - bare.albedo + emission ) * fraction;
		auto display = [&]( V3 v ) { return graph::DisplayResponse::evaluate( { v * exposure } ).linearRgb; };
		const float contrast = simd_reduce_max( simd_abs( display( after ) - display( before ) ) );
		// The strongest indentation gradient lies at r = R / sqrt(3).
		const float slope = 8.f / ( 3.f * std::sqrt( 3.f ) ) * s.normalDepthCm.w / s.centreRadiusCm.w;
		const float change =
			std::max( { slope / std::sqrt( 1.f + slope * slope ), std::abs( finish.roughness - bare.roughness ),
						std::abs( finish.metallic - m.emissionMetal.w ) } );
		const float surviving = std::max( contrast, fraction * change );
		return surviving * surviving * footprint.spreadPixels;
	}
};
} // namespace orra::physics::surface
