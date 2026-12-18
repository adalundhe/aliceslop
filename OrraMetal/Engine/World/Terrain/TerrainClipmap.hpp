#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp"
#include "Engine/World/Terrain/TerrainClipmap.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace engine::world::terrain {

// ============================================================================
// Decima Nested Clipmap Terrain Host Controller
//
// Manages:
//  - Concentric power-of-two nested clipmap rings (kClipmapRings = 6, 64x64)
//    snapped in world-space integer grid steps (2 * stepCm(L) == stepCm(L+1))
//    so vertices never swim and Ring L / Ring L+1 outer/inner borders align.
//  - Indexed triangle generation skipping each ring's exact inner cutout.
//  - Rolling local mass-conserving DeformationField + Wetness RT state.
//  - Frustum plane extraction for reversed-Z view-projection matrices.
// ============================================================================

struct TerrainClipmapConfig {
	float baseStepCm = 100.0f;	 // Ring 0 cell pitch (100 cm = 1 m -> Ring 5 = 32 m)
	float morphBandCells = 4.0f; // smooth geomorph transition width inside outer ring border
	simd_float2 heightOriginCm = { -102400.0f, -102400.0f };
	simd_float2 heightSpanCm = { 204800.0f, 204800.0f }; // 2048 m x 2048 m default tile
	float heightScaleCm = 1.0f;
	float heightOffsetCm = 0.0f;
	float globalMaxHeightCm = 40000.0f; // 400 m peak ceiling for shadow early-out
	float heightTexelSizeCm = 200.0f;
	uint32_t heightMipCount = 8u;
	float microAmpCm = 8.0f; // procedural rock/gravel/mud micro-displacement amplitude
	float microWavelengthCm = 180.0f;
	float microFadeStartCm = 3500.0f;
	float microFadeEndCm = 9000.0f;
	float deformWindowExtentCm = 3200.0f; // 32 m x 32 m rolling local footprint RT
	bool deformEnabled = true;
	float focalPixels = 1080.0f; // viewportHeight / (2 * tan(fovY / 2))
	float targetPixelError = 1.5f;
	float maxTessFactor = 16.0f;
	float roughnessWeight = 1.0f;
	simd_float3 sunDir = { 0.85f, 0.15f, 0.50f };
	float sunAngularRadiusRad = 0.0093f; // ~0.53 deg solar disc
	float maxShadowDistCm = 300000.0f;	 // 3 km horizon shadow reach
	float shadowBiasCm = 8.0f;
	uint32_t maxShadowSteps = 128u;

	[[nodiscard]] static engine::core::ConfigResult<TerrainClipmapConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		TerrainClipmapConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.baseStepCm = r.requireFloat( "base_step_cm", 1.f, 10000.f );
		cfg.morphBandCells = r.requireFloat( "morph_band_cells", 0.5f, 32.f );
		float hOrig[2]{};
		r.requireFloatArray( "height_origin_cm", hOrig, -1e8f, 1e8f );
		cfg.heightOriginCm = simd_float2{ hOrig[0], hOrig[1] };
		float hSpan[2]{};
		r.requireFloatArray( "height_span_cm", hSpan, 100.f, 1e8f );
		cfg.heightSpanCm = simd_float2{ hSpan[0], hSpan[1] };
		cfg.heightScaleCm = r.requireFloat( "height_scale_cm", 1e-4f, 1e4f );
		cfg.heightOffsetCm = r.requireFloat( "height_offset_cm", -1e6f, 1e6f );
		cfg.globalMaxHeightCm = r.requireFloat( "global_max_height_cm", 100.f, 1e7f );
		cfg.heightTexelSizeCm = r.requireFloat( "height_texel_size_cm", 1.f, 100000.f );
		cfg.heightMipCount = r.requireUint( "height_mip_count", 1u, 16u );
		cfg.microAmpCm = r.requireFloat( "micro_amp_cm", 0.f, 500.f );
		cfg.microWavelengthCm = r.requireFloat( "micro_wavelength_cm", 1.f, 100000.f );
		cfg.microFadeStartCm = r.requireFloat( "micro_fade_start_cm", 0.f, 1e6f );
		cfg.microFadeEndCm = r.requireFloat( "micro_fade_end_cm", 1.f, 1e6f );
		cfg.deformWindowExtentCm = r.requireFloat( "deform_window_extent_cm", 100.f, 1e6f );
		cfg.deformEnabled = r.requireBool( "deform_enabled" );
		cfg.focalPixels = r.requireFloat( "focal_pixels", 64.f, 16384.f );
		cfg.targetPixelError = r.requireFloat( "target_pixel_error", 0.1f, 32.f );
		cfg.maxTessFactor = r.requireFloat( "max_tess_factor", 1.f, 64.f );
		cfg.roughnessWeight = r.requireFloat( "roughness_weight", 0.f, 16.f );
		cfg.sunDir = r.requireVec3As<simd_float3>( "sun_dir", -1.f, 1.f );
		cfg.sunAngularRadiusRad = r.requireFloat( "sun_angular_radius_rad", 0.0001f, 0.25f );
		cfg.maxShadowDistCm = r.requireFloat( "max_shadow_dist_cm", 100.f, 1e7f );
		cfg.shadowBiasCm = r.requireFloat( "shadow_bias_cm", 0.f, 500.f );
		cfg.maxShadowSteps = r.requireUint( "max_shadow_steps", 4u, 512u );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<TerrainClipmapConfig>( std::move( status ).error() );
		return engine::core::configOk<TerrainClipmapConfig>( cfg );
	}
};

struct ClipmapRingMeshIndices {
	std::vector<uint32_t> indices;
	std::array<uint32_t, kClipmapRings> indexOffsets{};
	std::array<uint32_t, kClipmapRings> indexCounts{};
};

struct ClipmapSpdMipBatch {
	uint32_t srcMip = 0u;
	uint32_t mipCount = 1u; // [1..kClipmapSpdMaxMips]
	uint32_t tgX = 1u;
	uint32_t tgY = 1u;
};

class TerrainClipmapSystem {
	TerrainClipmapConfig cfg{};
	simd_float2 deformCenterCm = { 0.0f, 0.0f };
	std::vector<DeformationStamp> pendingStamps;
	engine::physics::deformation::multiscale::NestedDeformationClipmapSystem* boundNestedDeform = nullptr;
	std::vector<engine::physics::deformation::multiscale::NestedDeformStamp> nestedStampBatch;

	static simd_float3 normalize3( simd_float3 v ) noexcept {
		const float len = simd_length( v );
		return ( len > 1e-6f ) ? ( v / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	}

	static simd_float4 normalizePlane( simd_float4 p ) noexcept {
		const float len = simd_length( simd_float3{ p.x, p.y, p.z } );
		if ( len > 1e-7f )
			return p / len;
		return simd_float4{ 0.0f, 0.0f, 0.0f, ( p.w >= 0.0f ) ? 1.0f : -1.0f };
	}

public:
	TerrainClipmapSystem() = default;

	TerrainClipmapConfig& config() noexcept { return cfg; }
	const TerrainClipmapConfig& config() const noexcept { return cfg; }
	simd_float2 deformationCenterCm() const noexcept { return deformCenterCm; }

	// Extracts 6 inward-facing frustum planes from a column-major reversed-Z ViewProj matrix.
	// Clip space convention: x in [-w, w], y in [-w, w], z in [0, w] (Metal NDC, near=1, far=0).
	static void extractFrustumPlanes( simd_float4x4 vp, simd_float4 outPlanes[6] ) noexcept {
		auto row = [&]( int r ) -> simd_float4 {
			return simd_float4{ vp.columns[0][r], vp.columns[1][r], vp.columns[2][r], vp.columns[3][r] };
		};
		const simd_float4 r0 = row( 0 );
		const simd_float4 r1 = row( 1 );
		const simd_float4 r2 = row( 2 );
		const simd_float4 r3 = row( 3 );
		outPlanes[0] = normalizePlane( r3 + r0 ); // left:   x >= -w
		outPlanes[1] = normalizePlane( r3 - r0 ); // right:  x <=  w
		outPlanes[2] = normalizePlane( r3 + r1 ); // bottom: y >= -w
		outPlanes[3] = normalizePlane( r3 - r1 ); // top:    y <=  w
		outPlanes[4] = normalizePlane( r2 );	  // far:    z >=  0
		outPlanes[5] = normalizePlane( r3 - r2 ); // near:   z <=  w
	}

	// Computes world-snapped concentric clipmap ring transforms and exact inner cutouts
	// around cameraPosCm. Snapping ring L to 2*stepCm(L) == stepCm(L+1) ensures Ring L's
	// outer boundary always lands on exact grid lines of Ring L+1 with zero swimming.
	std::array<ClipmapRingGpu, kClipmapRings> buildRings( simd_float3 cameraPosCm ) const noexcept {
		std::array<ClipmapRingGpu, kClipmapRings> rings{};
		std::array<simd_float2, kClipmapRings> centers{};

		for ( uint32_t r = 0u; r < kClipmapRings; ++r ) {
			const float stepCm = clipmapRingStepCm( cfg.baseStepCm, r );
			const float snapCm = clipmapRingSnapCm( cfg.baseStepCm, r );
			const float cx = std::floor( cameraPosCm.x / snapCm + 0.5f ) * snapCm;
			const float cy = std::floor( cameraPosCm.y / snapCm + 0.5f ) * snapCm;
			centers[r] = simd_float2{ cx, cy };

			const float halfSpan = 0.5f * float( kRingGridSize ) * stepCm; // 32 * stepCm
			ClipmapRingGpu gpu{};
			gpu.originStep = simd_float4{ cx - halfSpan, cy - halfSpan, stepCm, float( r ) };
			gpu.centerMorph =
				simd_float4{ cx, cy, cfg.morphBandCells, ( r + 1u < kClipmapRings ) ? 1.0f : 0.0f };

			if ( r > 0u ) {
				// (centers[r-1] - centers[r]) is an exact integer multiple of stepCm in {-1, 0, +1}.
				const int32_t offX = int32_t( std::lround( ( centers[r - 1u].x - cx ) / stepCm ) );
				const int32_t offY = int32_t( std::lround( ( centers[r - 1u].y - cy ) / stepCm ) );
				const uint32_t minX = uint32_t( std::clamp( 16 + offX, 1, int32_t( kRingGridSize ) - 33 ) );
				const uint32_t minY = uint32_t( std::clamp( 16 + offY, 1, int32_t( kRingGridSize ) - 33 ) );
				gpu.holeBounds = simd_uint4{ minX, minY, minX + 32u, minY + 32u };
				gpu.meta = simd_uint4{ r, 1u, 0u, 0u };
			} else {
				gpu.holeBounds = simd_uint4{ 0u, 0u, 0u, 0u };
				gpu.meta = simd_uint4{ 0u, 0u, 0u, 0u };
			}
			rings[r] = gpu;
		}
		return rings;
	}

	// Builds indexed triangle list for all 6 rings, cleanly skipping each outer ring's
	// exact 32x32 inner cutout occupied by the finer ring inside it.
	static ClipmapRingMeshIndices buildRingIndices( const std::array<ClipmapRingGpu, kClipmapRings>& rings ) {
		ClipmapRingMeshIndices out{};
		out.indices.reserve( kClipmapRings * kRingGridSize * kRingGridSize * 6u );

		for ( uint32_t r = 0u; r < kClipmapRings; ++r ) {
			const auto& ring = rings[r];
			const uint32_t start = uint32_t( out.indices.size() );
			const bool hasHole = ( ring.meta.y != 0u );

			for ( uint32_t iy = 0u; iy < kRingGridSize; ++iy ) {
				for ( uint32_t ix = 0u; ix < kRingGridSize; ++ix ) {
					if ( hasHole && ix >= ring.holeBounds.x && ix < ring.holeBounds.z &&
						 iy >= ring.holeBounds.y && iy < ring.holeBounds.w )
						continue;
					const uint32_t v00 = iy * kRingVertsPerSide + ix;
					const uint32_t v10 = v00 + 1u;
					const uint32_t v01 = v00 + kRingVertsPerSide;
					const uint32_t v11 = v01 + 1u;
					// Consistent CCW winding in Z-up world coordinates.
					out.indices.push_back( v00 );
					out.indices.push_back( v10 );
					out.indices.push_back( v11 );
					out.indices.push_back( v00 );
					out.indices.push_back( v11 );
					out.indices.push_back( v01 );
				}
			}
			out.indexOffsets[r] = start;
			out.indexCounts[r] = uint32_t( out.indices.size() ) - start;
		}
		return out;
	}

	// Updates rolling deformation window anchor around the player (snapped to texel pitch).
	void updateDeformationAnchor( simd_float2 playerXYCm, uint32_t deformTexDim = 512u ) noexcept {
		const float texelCm = cfg.deformWindowExtentCm / float( std::max( deformTexDim, 1u ) );
		deformCenterCm = simd_float2{ std::floor( playerXYCm.x / texelCm + 0.5f ) * texelCm,
									  std::floor( playerXYCm.y / texelCm + 0.5f ) * texelCm };
	}

	// Queues a mass-conserving boot / footprint / wheel deformation stamp.
	// Passing rimHeightCm <= 0 automatically applies exact mass conservation (0.56 * depthCm).
	void queueFootprint( simd_float2 worldXYCm, simd_float2 forwardDir, float halfLengthCm, float halfWidthCm,
						 float depthCm, float wetnessDeposit = 0.85f, float compactionDeposit = 0.90f,
						 float rimHeightCm = 0.0f ) {
		const float len = std::hypot( forwardDir.x, forwardDir.y );
		const simd_float2 dir = ( len > 1e-5f ) ? ( forwardDir / len ) : simd_float2{ 1.0f, 0.0f };
		DeformationStamp st{};
		st.posDirCm = simd_float4{ worldXYCm.x, worldXYCm.y, dir.x, dir.y };
		st.shapeCm = simd_float4{ std::max( halfLengthCm, 1.0f ), std::max( halfWidthCm, 1.0f ),
								  std::max( depthCm, 0.0f ), rimHeightCm };
		st.wetnessMeta = simd_float4{ std::clamp( wetnessDeposit, 0.0f, 1.0f ),
									  std::clamp( compactionDeposit, 0.0f, 1.0f ), 0.0f, 0.0f };
		pendingStamps.push_back( st );
	}

	const std::vector<DeformationStamp>& queuedStamps() const noexcept { return pendingStamps; }
	void clearQueuedStamps() noexcept { pendingStamps.clear(); }

	// Converts a TerrainClipmap footprint/wheel stamp into a physically calibrated 3-cascade
	// NestedDeformStamp whose plastic depth, rim berm, compaction, and pore-water response
	// match the authoritative poroelastic solver in NestedDeformationClipmap.
	[[nodiscard]] static engine::physics::deformation::multiscale::NestedDeformStamp
	toNestedDeformStamp( const DeformationStamp& s,
						 engine::physics::deformation::multiscale::NestedSubstrateKind substrate =
							 engine::physics::deformation::multiscale::NestedSubstrateSoilMud,
						 engine::physics::deformation::multiscale::NestedStampShape shape =
							 engine::physics::deformation::multiscale::NestedShapeBootSole ) noexcept {
		namespace ndef = engine::physics::deformation::multiscale;

		const float halfL = std::max( 1.0f, s.shapeCm.x );
		const float halfW = std::max( 1.0f, s.shapeCm.y );
		const float fwdLen = std::hypot( s.posDirCm.z, s.posDirCm.w );
		const ndef::NdefF2 fwd = ( fwdLen > 1e-5f )
									 ? ndef::NdefF2{ s.posDirCm.z / fwdLen, s.posDirCm.w / fwdLen }
									 : ndef::NdefF2{ 1.0f, 0.0f };

		float youngsPa = 1.8e6f;
		float yieldPa = 1.6e4f;
		float basePorosity = 0.42f;
		float hydCondMps = 3.5e-5f;
		float defaultLayerMm = 65.0f;
		float cohesionBasePa = 4500.0f;
		switch ( substrate ) {
			case ndef::NestedSubstrateSnow:
				youngsPa = 0.8e6f;
				yieldPa = 8.0e3f;
				basePorosity = 0.72f;
				hydCondMps = 2.0e-5f;
				defaultLayerMm = 120.0f;
				cohesionBasePa = 1800.0f;
				break;
			case ndef::NestedSubstrateTurf:
				youngsPa = 3.2e6f;
				yieldPa = 2.6e4f;
				basePorosity = 0.35f;
				hydCondMps = 5.0e-5f;
				defaultLayerMm = 55.0f;
				cohesionBasePa = 1200.0f;
				break;
			case ndef::NestedSubstrateSandGravel:
				youngsPa = 4.5e6f;
				yieldPa = 2.0e4f;
				basePorosity = 0.38f;
				hydCondMps = 1.2e-4f;
				defaultLayerMm = 80.0f;
				cohesionBasePa = 400.0f;
				break;
			case ndef::NestedSubstratePaving:
				youngsPa = 2.5e10f;
				yieldPa = 2.0e7f;
				basePorosity = 0.04f;
				hydCondMps = 1.0e-6f;
				defaultLayerMm = 10.0f;
				cohesionBasePa = 0.0f;
				break;
			case ndef::NestedSubstrateSoilMud:
			default:
				break;
		}

		const float sat01 = std::clamp( s.wetnessMeta.x, 0.0f, 1.0f );
		const float compDeposit = std::clamp( s.wetnessMeta.y, 0.0f, 1.0f );
		const float porosity = ( substrate == ndef::NestedSubstratePaving )
								   ? basePorosity
								   : std::clamp( basePorosity * ( 0.35f + 0.65f * compDeposit ), 0.05f, 0.85f );
		const float cohesionPa =
			( substrate == ndef::NestedSubstrateSoilMud ) ? ( cohesionBasePa * sat01 ) : cohesionBasePa;

		const float targetDepthMm = std::max( 0.0f, s.shapeCm.z ) * 10.0f;
		const float layerMm = std::max( defaultLayerMm, targetDepthMm / 0.45f );
		const float areaM2 = ( shape == ndef::NestedShapeBladeGouge )
								 ? std::max( 1e-4f, ( 2.0f * halfL * 0.01f ) * ( 2.0f * halfW * 0.01f ) )
								 : std::max( 1e-4f, ndef::kNestedPi * ( halfL * 0.01f ) * ( halfW * 0.01f ) );

		float normalForceN = 0.0f;
		if ( targetDepthMm > 1e-4f ) {
			const float yieldFraction = std::clamp( targetDepthMm / ( 0.65f * layerMm ), 0.0f, 0.95f );
			const float excessRatio = -std::log( 1.0f - yieldFraction ) / 0.90f;
			const float peakStressPa = yieldPa * ( 1.0f + excessRatio );
			normalForceN = 0.5f * peakStressPa * areaM2;
		}

		const float minR = std::max( 1.0f, std::min( halfL, halfW ) );
		const float rimW = std::max( 1.0f, 0.75f * minR );
		const float compactionShare = std::clamp( porosity * 0.80f, 0.0f, 0.80f );
		const float rimAreaScale =
			( s.shapeCm.w > 0.0f && targetDepthMm > 1e-4f )
				? std::clamp( ( s.shapeCm.w * 10.0f ) /
								  std::max( 1e-3f, targetDepthMm * ( 1.0f - compactionShare ) ),
							  0.05f, 4.0f )
				: ndef::nestedComputeRimAreaScale( halfL, halfW, rimW );
		const float treadLugAmp = ( shape == ndef::NestedShapeBootSole ) ? 0.14f : 0.0f;

		return ndef::NestedDeformStamp{
			ndef::NdefF4{ s.posDirCm.x, s.posDirCm.y, halfL, halfW },
			ndef::NdefF4{ fwd.x, fwd.y, 0.0f, 0.0f },
			ndef::NdefF4{ normalForceN, 0.18f, 0.0f, rimW },
			ndef::NdefF4{ std::max( 1e4f, youngsPa ), std::max( 1e3f, yieldPa ),
						  1.0f / std::max( 1e4f, youngsPa ), layerMm },
			ndef::NdefF4{ porosity, hydCondMps, sat01, cohesionPa },
			uint32_t( substrate ),
			uint32_t( shape ),
			rimAreaScale,
			treadLugAmp,
		};
	}

	// Binds the single authoritative 3-cascade NestedDeformationClipmapSystem (non-owning).
	void bindNestedDeformation(
		engine::physics::deformation::multiscale::NestedDeformationClipmapSystem* authoritative ) noexcept {
		boundNestedDeform = authoritative;
	}

	[[nodiscard]] engine::physics::deformation::multiscale::NestedDeformationClipmapSystem*
	nestedDeformation() const noexcept {
		return boundNestedDeform;
	}

	// Translates queued TerrainClipmap footprints into NestedDeformStamps for GPU dispatch on
	// `target`, appends them to `outStamps`, clears `pendingStamps`, and returns flushed count.
	uint32_t flushFootprintsToNestedDeformation(
		engine::physics::deformation::multiscale::NestedDeformationClipmapSystem& target,
		std::vector<engine::physics::deformation::multiscale::NestedDeformStamp>& outStamps,
		engine::physics::deformation::multiscale::NestedSubstrateKind substrate =
			engine::physics::deformation::multiscale::NestedSubstrateSoilMud,
		engine::physics::deformation::multiscale::NestedStampShape shape =
			engine::physics::deformation::multiscale::NestedShapeBootSole ) {
		if ( target.pitchCm( 0u ) <= 0.0f || pendingStamps.empty() )
			return 0u;
		outStamps.reserve( outStamps.size() + pendingStamps.size() );
		for ( const DeformationStamp& st : pendingStamps )
			outStamps.push_back( toNestedDeformStamp( st, substrate, shape ) );
		const uint32_t flushed = uint32_t( pendingStamps.size() );
		pendingStamps.clear();
		return flushed;
	}

	// Translates queued TerrainClipmap footprints into the controller's staged nested stamp batch
	// (`pendingNestedStamps()`) for GPU upload to `nestedDeformStampKernel`.
	uint32_t flushFootprintsToNestedDeformation(
		engine::physics::deformation::multiscale::NestedDeformationClipmapSystem& target,
		engine::physics::deformation::multiscale::NestedSubstrateKind substrate =
			engine::physics::deformation::multiscale::NestedSubstrateSoilMud,
		engine::physics::deformation::multiscale::NestedStampShape shape =
			engine::physics::deformation::multiscale::NestedShapeBootSole ) {
		return flushFootprintsToNestedDeformation( target, nestedStampBatch, substrate, shape );
	}

	uint32_t flushFootprintsToNestedDeformation(
		std::vector<engine::physics::deformation::multiscale::NestedDeformStamp>& outStamps,
		engine::physics::deformation::multiscale::NestedSubstrateKind substrate =
			engine::physics::deformation::multiscale::NestedSubstrateSoilMud,
		engine::physics::deformation::multiscale::NestedStampShape shape =
			engine::physics::deformation::multiscale::NestedShapeBootSole ) {
		if ( boundNestedDeform == nullptr )
			return 0u;
		return flushFootprintsToNestedDeformation( *boundNestedDeform, outStamps, substrate, shape );
	}

	uint32_t flushFootprintsToNestedDeformation(
		engine::physics::deformation::multiscale::NestedSubstrateKind substrate =
			engine::physics::deformation::multiscale::NestedSubstrateSoilMud,
		engine::physics::deformation::multiscale::NestedStampShape shape =
			engine::physics::deformation::multiscale::NestedShapeBootSole ) {
		if ( boundNestedDeform == nullptr )
			return 0u;
		return flushFootprintsToNestedDeformation( *boundNestedDeform, nestedStampBatch, substrate, shape );
	}

	[[nodiscard]] const std::vector<engine::physics::deformation::multiscale::NestedDeformStamp>&
	pendingNestedStamps() const noexcept {
		return nestedStampBatch;
	}
	void clearPendingNestedStamps() noexcept { nestedStampBatch.clear(); }

	// Advances the authoritative 3-cascade toroidal anchor and aligns TerrainClipmap's rolling
	// deformation window (`deformCenterCm` + `cfg.deformWindowExtentCm`) to exact texel centers
	// of `terrainCascadeIndex` for lossless `clipmapSyncFromNestedDeformation` projection.
	std::array<engine::physics::deformation::multiscale::CascadeScrollPlan,
			   engine::physics::deformation::multiscale::kNestedCascadeCount>
	syncDeformationAnchorWithNested(
		simd_float2 playerXYCm,
		engine::physics::deformation::multiscale::NestedDeformationClipmapSystem& target,
		uint32_t terrainCascadeIndex = 1u ) {
		namespace ndef = engine::physics::deformation::multiscale;
		const auto plans = target.updateAnchor( ndef::NdefF2{ playerXYCm.x, playerXYCm.y } );
		const uint32_t c = std::min( terrainCascadeIndex, ndef::kNestedCascadeCount - 1u );
		const float pitchCm = target.pitchCm( c );
		const float extentCm = float( ndef::kNestedGridSize ) * pitchCm;
		cfg.deformWindowExtentCm = extentCm;
		deformCenterCm = simd_float2{
			( float( target.originCellX( c ) ) + 0.5f * float( ndef::kNestedGridSize ) ) * pitchCm,
			( float( target.originCellY( c ) ) + 0.5f * float( ndef::kNestedGridSize ) ) * pitchCm };
		return plans;
	}

	std::array<engine::physics::deformation::multiscale::CascadeScrollPlan,
			   engine::physics::deformation::multiscale::kNestedCascadeCount>
	syncDeformationAnchorWithNested( simd_float2 playerXYCm, uint32_t terrainCascadeIndex = 1u ) {
		if ( boundNestedDeform != nullptr )
			return syncDeformationAnchorWithNested( playerXYCm, *boundNestedDeform, terrainCascadeIndex );
		updateDeformationAnchor( playerXYCm );
		return {};
	}

	// Plans fused SPD min-max height pyramid dispatches (up to 5 mips per 16x16 TG in SRAM),
	// preserving exact odd-dimension border folding across arbitrary texture dimensions.
	static std::vector<ClipmapSpdMipBatch> planMinMaxMipBatches( uint32_t width, uint32_t height,
																 uint32_t mipCount ) {
		std::vector<ClipmapSpdMipBatch> batches;
		uint32_t srcM = 0u;
		while ( srcM + 1u < mipCount ) {
			const uint32_t d1W = std::max( 1u, width >> ( srcM + 1u ) );
			const uint32_t d1H = std::max( 1u, height >> ( srcM + 1u ) );
			const bool singleTgX = ( d1W <= 16u );
			const bool singleTgY = ( d1H <= 16u );
			uint32_t count = 1u;
			while ( count < kClipmapSpdMaxMips && ( srcM + count + 1u ) < mipCount ) {
				const uint32_t curW = std::max( 1u, width >> ( srcM + count ) );
				const uint32_t curH = std::max( 1u, height >> ( srcM + count ) );
				const bool oddSplitX = !singleTgX && ( ( curW & 1u ) != 0u ) && ( curW > 1u );
				const bool oddSplitY = !singleTgY && ( ( curH & 1u ) != 0u ) && ( curH > 1u );
				if ( oddSplitX || oddSplitY )
					break;
				++count;
			}
			batches.push_back( { srcM, count, ( d1W + 15u ) / 16u, ( d1H + 15u ) / 16u } );
			srcM += count;
		}
		return batches;
	}

	// Builds complete GPU frame uniform block for clipmapEvaluateLod, clipmapVertex,
	// clipmapStampDeformation, and clipmapHeightfieldShadow.
	ClipmapFrameParams makeFrameParams( simd_float4x4 viewProj, simd_float3 cameraPosCm,
										float nearPlaneCm = 10.0f ) const noexcept {
		ClipmapFrameParams p{};
		p.viewProj = viewProj;
		extractFrustumPlanes( viewProj, p.frustumPlanes );
		p.cameraPosCm = simd_make_float4( cameraPosCm, std::max( nearPlaneCm, 1.0f ) );
		p.heightOriginSpanCm =
			simd_float4{ cfg.heightOriginCm.x, cfg.heightOriginCm.y, cfg.heightSpanCm.x, cfg.heightSpanCm.y };
		p.heightScaleMeta =
			simd_float4{ cfg.heightScaleCm, cfg.heightOffsetCm, cfg.globalMaxHeightCm, cfg.heightTexelSizeCm };
		p.microParams = simd_float4{ cfg.microAmpCm, 1.0f / std::max( cfg.microWavelengthCm, 1.0f ),
									 cfg.microFadeStartCm, cfg.microFadeEndCm };
		p.deformWindowCm = simd_float4{ deformCenterCm.x, deformCenterCm.y, cfg.deformWindowExtentCm,
										cfg.deformEnabled ? 1.0f : 0.0f };
		p.lodParams =
			simd_float4{ cfg.focalPixels, cfg.targetPixelError, cfg.maxTessFactor, cfg.roughnessWeight };
		p.sunDirRadius = simd_make_float4( normalize3( cfg.sunDir ), cfg.sunAngularRadiusRad );
		p.shadowParams = simd_float4{ cfg.maxShadowDistCm, cfg.shadowBiasCm, float( cfg.heightMipCount ),
									  float( cfg.maxShadowSteps ) };

		const auto rings = buildRings( cameraPosCm );
		for ( uint32_t r = 0u; r < kClipmapRings; ++r )
			p.rings[r] = rings[r];
		return p;
	}
};

} // namespace engine::world::terrain
