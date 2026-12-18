#pragma once
#ifndef ORRA_ENGINE_RIGGING_GROOM_GROOM_AND_HAIR_ENGINE_HPP
#define ORRA_ENGINE_RIGGING_GROOM_GROOM_AND_HAIR_ENGINE_HPP

// ============================================================================
// OrraMetal Dedicated GPU Strand Hair, Fur & Groom Engine
//   - Strict Mirrored JSON Configuration (`Engine/Core/Config.hpp`)
//   - Zero-Allocation Steady-State C++20 Reference Simulator (`GroomAndHairSimulator`)
//   - Blender-Compatible Curve-Groom Ingestion + Procedural Crown Builder
//   - Live Apple Silicon Metal 3.1 GPU Compute Engine (`GroomAndHairGpuEngine`)
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Rigging/Groom/GroomAndHairEngine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::rigging::groom {

// UE 5.9 100K-strand Groom + Deep Opacity Shadow + interpolation baseline (~192 MiB).
inline constexpr size_t kUeGroom100kBaselineBytes = 192u * 1024u * 1024u;
// OrraMetal 100K-strand resident GPU VRAM ceiling (< 16 MiB, >= 10x leaner than UE 5.9).
inline constexpr size_t kGroomTarget100kVramCeilingBytes = 16u * 1024u * 1024u;

// ============================================================================
// Strict Mirrored JSON Config Schema
// (`Engine/Config/Rigging/Groom/groom_and_hair_engine_config.json`)
// ============================================================================

// Honest VRAM budget breakdown reconciling persistent guide representation vs simultaneously expanded window.
struct GroomVramBudgetReport {
	uint32_t requestedRenderedStrands = 0u;
	uint32_t guideStrandsRequired = 0u;
	uint32_t proceduralStrandsRepresented = 0u;
	uint32_t admittedExpandedStrands = 0u;
	uint32_t admittedExpandedVertices = 0u;
	size_t persistentGuideAndGridBytes = 0u;
	size_t expandedStagingBytes = 0u;
	size_t residentTotalBytes = 0u;
	size_t unwindowedFullExpansionBytes = 0u;
};

struct GroomAndHairEngineConfig {
	bool enabled = true;

	uint32_t maxGuideStrands = 2048u;
	uint32_t maxVerticesPerStrand = 16u;
	uint32_t renderedStrandsPerGuide = 64u;
	uint32_t maxExpandedRenderedVertices = 131072u;
	uint32_t maxClumps = 128u;

	uint32_t xpbdSubsteps = 4u;
	uint32_t constraintIterations = 4u;
	float stretchCompliance = 1.0e-7f;
	float bendCompliance = 0.15f;
	float twistCompliance = 0.05f;
	float velocityDampingPerS = 2.2f;

	float wetnessClumpStrength = 14.0f;
	float wetMassMultiplier = 0.65f;
	float wetDampingBoost = 3.5f;

	uint32_t maxCollisionCapsules = 64u;
	float capsuleFriction = 0.35f;

	uint32_t fomShadowWidth = 256u;
	uint32_t fomShadowHeight = 256u;
	float fomExtinctionScale = 1.65f;
	float fomOpacityScale = 0.55f;

	uint32_t voxelSelfCollisionDim = 24u;
	float selfCollisionRadiusM = 0.008f;
	float selfCollisionStiffness = 0.35f;

	float windDragCoeff = 2.4f;
	float windGustAmplitude = 0.28f;

	float clumpRadiusM = 0.018f;
	float frizzAmplitudeM = 0.0035f;
	float curlAmplitudeM = 0.0045f;
	float curlFrequencyRadPerM = 28.0f;
	float flyawayFraction = 0.05f;

	float hairIor = 1.55f;
	float hairRoughness = 0.28f;
	float cuticleShiftRad = 0.035f;
	float glintWeight = 0.35f;
	float dualScatterForwardGain = 0.55f;
	float dualScatterBackGain = 0.35f;
	float wetRoughnessScale = 0.52f;
	float wetDarkeningScale = 0.45f;

	bool enableWetnessClumping = true;
	bool enableSelfCollision = true;
	bool enableFomShadows = true;
	bool enableDualScattering = true;

	[[nodiscard]] bool operator==( const GroomAndHairEngineConfig& ) const noexcept = default;

	[[nodiscard]] constexpr uint32_t featureFlags() const noexcept {
		uint32_t f = kGroomFlagNone;
		if ( enableWetnessClumping ) {
			f |= kGroomFlagWetnessClumping;
		}
		if ( enableSelfCollision ) {
			f |= kGroomFlagSelfCollision;
		}
		if ( enableFomShadows ) {
			f |= kGroomFlagFomShadows;
		}
		if ( enableDualScattering ) {
			f |= kGroomFlagDualScattering;
		}
		return f;
	}

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return maxGuideStrands >= 1u && maxGuideStrands <= 1048575u && maxVerticesPerStrand >= 2u &&
			   maxVerticesPerStrand <= 4095u && renderedStrandsPerGuide >= 1u &&
			   renderedStrandsPerGuide <= 1024u && maxExpandedRenderedVertices >= 64u && maxClumps >= 1u &&
			   xpbdSubsteps >= 1u && xpbdSubsteps <= 64u && constraintIterations >= 1u &&
			   constraintIterations <= 32u && stretchCompliance >= 0.0f && bendCompliance >= 0.0f &&
			   twistCompliance >= 0.0f && wetnessClumpStrength >= 0.0f && wetMassMultiplier >= 0.0f &&
			   fomShadowWidth >= 16u && ( fomShadowWidth & ( fomShadowWidth - 1u ) ) == 0u &&
			   fomShadowHeight >= 16u && ( fomShadowHeight & ( fomShadowHeight - 1u ) ) == 0u &&
			   voxelSelfCollisionDim >= 4u && hairIor >= 1.05f && hairRoughness >= 0.02f &&
			   hairRoughness <= 1.0f;
	}

	// Reconciles persistent guide/FOM/voxel GPU state (for `targetRenderedStrands` procedural strands)
	// with the bounded expanded-vertex staging window (`maxExpandedRenderedVertices`), honestly
	// reporting BOTH simultaneously admitted strands/vertices and unwindowed full-expansion cost.
	[[nodiscard]] GroomVramBudgetReport computeVramBudgetReport( uint32_t targetRenderedStrands,
																 uint32_t vertsPerStrand = 0u ) const noexcept {
		GroomVramBudgetReport rep{};
		rep.requestedRenderedStrands = targetRenderedStrands;
		if ( !enabled || targetRenderedStrands == 0u || renderedStrandsPerGuide == 0u || maxVerticesPerStrand < 2u ) {
			return rep;
		}
		const uint32_t effVps =
			( vertsPerStrand >= 2u && vertsPerStrand <= maxVerticesPerStrand ) ? vertsPerStrand : maxVerticesPerStrand;
		const uint32_t neededGuides = std::min<uint32_t>(
			maxGuideStrands, ( targetRenderedStrands + renderedStrandsPerGuide - 1u ) / renderedStrandsPerGuide );
		const uint64_t represented64 =
			std::min<uint64_t>( targetRenderedStrands,
								static_cast<uint64_t>( neededGuides ) * static_cast<uint64_t>( renderedStrandsPerGuide ) );
		const uint32_t maxSimultaneousStrands = maxExpandedRenderedVertices / effVps;
		const uint32_t admittedStrands =
			static_cast<uint32_t>( std::min<uint64_t>( represented64, maxSimultaneousStrands ) );
		const uint32_t admittedVerts = admittedStrands * effVps;

		const size_t guideVertCount = static_cast<size_t>( neededGuides ) * effVps;
		const size_t voxCount = static_cast<size_t>( voxelSelfCollisionDim ) * voxelSelfCollisionDim *
								voxelSelfCollisionDim;
		const size_t fomCount = static_cast<size_t>( fomShadowWidth ) * fomShadowHeight;
		const size_t clumpSlots = static_cast<size_t>( maxClumps ) * maxVerticesPerStrand;

		rep.guideStrandsRequired = neededGuides;
		rep.proceduralStrandsRepresented = static_cast<uint32_t>( represented64 );
		rep.admittedExpandedStrands = admittedStrands;
		rep.admittedExpandedVertices = admittedVerts;
		rep.persistentGuideAndGridBytes =
			guideVertCount * ( sizeof( GroomStrandVertexGpu ) + sizeof( GroomRestVertexGpu ) ) +
			static_cast<size_t>( neededGuides ) * sizeof( GroomGuideHeaderGpu ) +
			clumpSlots * sizeof( GroomClumpCentroidGpu ) +
			static_cast<size_t>( maxCollisionCapsules ) * sizeof( GroomCollisionCapsuleGpu ) +
			voxCount * sizeof( GroomVoxelCellGpu ) + fomCount * sizeof( GroomFomTexelGpu );
		rep.expandedStagingBytes =
			static_cast<size_t>( admittedVerts ) *
			( sizeof( GroomRenderedStrandVertexGpu ) + sizeof( GroomShadedVertexGpu ) );
		rep.residentTotalBytes = rep.persistentGuideAndGridBytes + rep.expandedStagingBytes;
		const size_t fullExpansionVerts = static_cast<size_t>( represented64 ) * effVps;
		rep.unwindowedFullExpansionBytes =
			rep.persistentGuideAndGridBytes +
			fullExpansionVerts * ( sizeof( GroomRenderedStrandVertexGpu ) + sizeof( GroomShadedVertexGpu ) );
		return rep;
	}

	// Resident GPU VRAM estimate = persistent guide/FOM/voxel state for `targetRenderedStrands`
	// procedural strands + bounded expanded staging window (`admittedExpandedVertices <= maxExpandedRenderedVertices`).
	[[nodiscard]] size_t estimateVramBytesForStrands( uint32_t targetRenderedStrands ) const noexcept {
		return computeVramBudgetReport( targetRenderedStrands ).residentTotalBytes;
	}

	[[nodiscard]] static engine::core::ConfigResult<GroomAndHairEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		GroomAndHairEngineConfig c{};
		c.enabled = r.requireBool( "enabled" );

		c.maxGuideStrands = r.requireUintAtLeast( "max_guide_strands", 1u, 1048575u );
		c.maxVerticesPerStrand = r.requireUint( "max_vertices_per_strand", 2u, 4095u );
		c.renderedStrandsPerGuide = r.requireUint( "rendered_strands_per_guide", 1u, 1024u );
		c.maxExpandedRenderedVertices = r.requireUintAtLeast( "max_expanded_rendered_vertices", 64u, 67108864u );
		c.maxClumps = r.requireUint( "max_clumps", 1u, 65536u );

		c.xpbdSubsteps = r.requireUint( "xpbd_substeps", 1u, 64u );
		c.constraintIterations = r.requireUint( "constraint_iterations", 1u, 32u );
		c.stretchCompliance = r.requireFloat( "stretch_compliance", 0.0f, 1.0f );
		c.bendCompliance = r.requireFloat( "bend_compliance", 0.0f, 10.0f );
		c.twistCompliance = r.requireFloat( "twist_compliance", 0.0f, 10.0f );
		c.velocityDampingPerS = r.requireFloat( "velocity_damping_per_s", 0.0f, 50.0f );

		c.wetnessClumpStrength = r.requireFloat( "wetness_clump_strength", 0.0f, 200.0f );
		c.wetMassMultiplier = r.requireFloat( "wet_mass_multiplier", 0.0f, 5.0f );
		c.wetDampingBoost = r.requireFloat( "wet_damping_boost", 0.0f, 50.0f );

		c.maxCollisionCapsules = r.requireUint( "max_collision_capsules", 0u, 2048u );
		c.capsuleFriction = r.requireFloat( "capsule_friction", 0.0f, 1.0f );

		c.fomShadowWidth = r.requirePowerOfTwoUint( "fom_shadow_width", 16u, 4096u );
		c.fomShadowHeight = r.requirePowerOfTwoUint( "fom_shadow_height", 16u, 4096u );
		c.fomExtinctionScale = r.requireFloat( "fom_extinction_scale", 0.0f, 20.0f );
		c.fomOpacityScale = r.requireFloat( "fom_opacity_scale", 0.01f, 4.0f );

		c.voxelSelfCollisionDim = r.requireUint( "voxel_self_collision_dim", 4u, 128u );
		c.selfCollisionRadiusM = r.requireFloat( "self_collision_radius_m", 0.0f, 0.25f );
		c.selfCollisionStiffness = r.requireFloat( "self_collision_stiffness", 0.0f, 1.0f );

		c.windDragCoeff = r.requireFloat( "wind_drag_coeff", 0.0f, 100.0f );
		c.windGustAmplitude = r.requireFloat( "wind_gust_amplitude", 0.0f, 2.0f );

		c.clumpRadiusM = r.requireFloat( "clump_radius_m", 0.0f, 0.5f );
		c.frizzAmplitudeM = r.requireFloat( "frizz_amplitude_m", 0.0f, 0.2f );
		c.curlAmplitudeM = r.requireFloat( "curl_amplitude_m", 0.0f, 0.2f );
		c.curlFrequencyRadPerM = r.requireFloat( "curl_frequency_rad_per_m", 0.0f, 400.0f );
		c.flyawayFraction = r.requireFloat( "flyaway_fraction", 0.0f, 0.5f );

		c.hairIor = r.requireFloat( "hair_ior", 1.05f, 3.0f );
		c.hairRoughness = r.requireFloat( "hair_roughness", 0.02f, 1.0f );
		c.cuticleShiftRad = r.requireFloat( "cuticle_shift_rad", 0.0f, 0.35f );
		c.glintWeight = r.requireFloat( "glint_weight", 0.0f, 1.0f );
		c.dualScatterForwardGain = r.requireFloat( "dual_scatter_forward_gain", 0.0f, 2.0f );
		c.dualScatterBackGain = r.requireFloat( "dual_scatter_back_gain", 0.0f, 2.0f );
		c.wetRoughnessScale = r.requireFloat( "wet_roughness_scale", 0.05f, 1.0f );
		c.wetDarkeningScale = r.requireFloat( "wet_darkening_scale", 0.0f, 4.0f );

		c.enableWetnessClumping = r.requireBool( "enable_wetness_clumping" );
		c.enableSelfCollision = r.requireBool( "enable_self_collision" );
		c.enableFomShadows = r.requireBool( "enable_fom_shadows" );
		c.enableDualScattering = r.requireBool( "enable_dual_scattering" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<GroomAndHairEngineConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<GroomAndHairEngineConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GroomAndHairEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GroomAndHairEngineConfig>( "Rigging/Groom/GroomAndHairEngine" );
	}
};

// ============================================================================
// Blender-Compatible Curve-Groom Ingestion Descriptor (Z-Up SI Metres)
// ============================================================================

struct BlenderCurveGroomData {
	// Prefix-sum vertex offsets per curve (length == curveCount + 1, offsets[0] == 0, offsets.back() == positions.size()).
	std::vector<uint32_t> curveOffsets{};
	// World/object-space guide control points in Z-up metres.
	std::vector<simd_float3> positionsM{};
	// Optional per-point radius in metres (if empty, uses defaultRootWidthM / defaultTipWidthM).
	std::vector<float> pointRadiiM{};
	// Optional per-curve clump ID (if empty, defaults to 0).
	std::vector<uint32_t> clumpIds{};
	// Optional per-curve root attachment bone index (if empty, defaults to 0).
	std::vector<uint32_t> rootBoneIndices{};
	// Optional per-point or per-curve wetness [0..1] (if empty, defaults to 0.0).
	std::vector<float> wetness01{};
	// Optional per-curve melanin [0..1] (if empty, defaults to 0.55).
	std::vector<float> melanin01{};
	// Optional per-curve pheomelanin [0..1] (if empty, defaults to 0.15).
	std::vector<float> pheomelanin01{};

	float defaultVertexMassKg = 0.001f; // 1 g guide-bundle mass -> invMass = 1000 [1/kg]
	float defaultRootWidthM = 8.5e-5f;	// 85 micron hair root diameter
	float defaultTipWidthM = 4.0e-5f;	// 40 micron tapered tip diameter
};

// ============================================================================
// Deterministic Zero-Steady-State-Alloc C++20 Groom & Hair Simulator
// ============================================================================

class GroomAndHairSimulator {
	GroomAndHairEngineConfig cfg_{};

	std::vector<GroomStrandVertexGpu> guideVertices_{};
	std::vector<GroomRestVertexGpu> restVertices_{};
	std::vector<GroomGuideHeaderGpu> guideHeaders_{};
	std::vector<GroomCollisionCapsuleGpu> capsules_{};
	std::vector<GroomClumpCentroidGpu> clumpCentroids_{};
	std::vector<GroomVoxelCellGpu> voxelGrid_{};
	std::vector<GroomRenderedStrandVertexGpu> renderedVertices_{};
	std::vector<GroomFomTexelGpu> fomGrid_{};
	std::vector<GroomShadedVertexGpu> shadedVertices_{};

	simd_float3 gravityMps2_{ 0.0f, 0.0f, -kGroomStdGravityMps2 };
	simd_float3 windVecMps_{ 0.0f, 0.0f, 0.0f };
	simd_float3 lightDir_{ 0.0f, 0.0f, 1.0f };
	simd_float3 viewDir_{ 0.0f, -1.0f, 0.25f };
	simd_float3 cameraPos_{ 0.0f, 0.0f, 0.0f };
	simd_float3 boundsCenter_{ 0.0f, 0.0f, 0.0f };
	float boundsRadiusM_ = 0.5f;
	float simTimeSec_ = 0.0f;

	uint32_t activeClumpCount_ = 0u;
	uint32_t activeRenderedVertexCount_ = 0u;
	uint32_t activeRenderedStrandCount_ = 0u;
	bool hasExplicitBounds_ = false;
	bool usePerspectiveView_ = false;

	void recomputeBoundsFromRest() noexcept {
		if ( restVertices_.empty() ) {
			boundsCenter_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
			boundsRadiusM_ = 0.5f;
			return;
		}
		simd_float3 minP{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
						  std::numeric_limits<float>::max() };
		simd_float3 maxP{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
						  -std::numeric_limits<float>::max() };
		for ( const auto& rv : restVertices_ ) {
			minP.x = std::min( minP.x, rv.restPosX );
			minP.y = std::min( minP.y, rv.restPosY );
			minP.z = std::min( minP.z, rv.restPosZ );
			maxP.x = std::max( maxP.x, rv.restPosX );
			maxP.y = std::max( maxP.y, rv.restPosY );
			maxP.z = std::max( maxP.z, rv.restPosZ );
		}
		boundsCenter_ = 0.5f * ( minP + maxP );
		float maxR2 = 0.0f;
		for ( const auto& rv : restVertices_ ) {
			const float dx = rv.restPosX - boundsCenter_.x;
			const float dy = rv.restPosY - boundsCenter_.y;
			const float dz = rv.restPosZ - boundsCenter_.z;
			maxR2 = std::max( maxR2, dx * dx + dy * dy + dz * dz );
		}
		boundsRadiusM_ = std::max( 0.15f, std::sqrt( maxR2 ) * 1.45f + 0.08f );
	}

	void buildClumpsAndVoxelsCpu( const GroomSimUniforms& u, const GroomShadingParamsGpu& sp ) noexcept {
		using namespace groom_detail;
		const uint32_t clumpSlots = std::min<uint32_t>(
			sp.clumpCount * u.maxVertsPerStrand, static_cast<uint32_t>( clumpCentroids_.size() ) );
		for ( uint32_t i = 0u; i < clumpSlots; ++i ) {
			clumpCentroids_[i] = GroomClumpCentroidGpu{ 0.0f, 0.0f, 0.0f, 0.0f };
		}
		const uint32_t voxDim = u.voxelGridDim;
		const uint32_t voxSlots = std::min<uint32_t>(
			voxDim * voxDim * voxDim, static_cast<uint32_t>( voxelGrid_.size() ) );
		for ( uint32_t i = 0u; i < voxSlots; ++i ) {
			voxelGrid_[i] = GroomVoxelCellGpu{ 0.0f, 0.0f, 0.0f, 0.0f };
		}

		const bool doClump = ( u.flags & kGroomFlagWetnessClumping ) != 0u && sp.clumpCount > 0u;
		const bool doVoxel = ( u.flags & kGroomFlagSelfCollision ) != 0u && voxDim >= 2u;
		if ( !doClump && !doVoxel ) {
			return;
		}
		const GroomF3 bCenter = makeF3( u.groomBoundsCenterX, u.groomBoundsCenterY, u.groomBoundsCenterZ );
		const float invRad = 1.0f / gMax( u.groomBoundsRadiusM, 1.0e-5f );

		// Mirror Metal 3.1 Pass 0b with identical int32 fixed-point accumulation in-place (0 allocs, strict-aliasing safe).
		for ( uint32_t g = 0u; g < u.guideCount; ++g ) {
			const GroomGuideHeaderGpu& hdr = guideHeaders_[g];
			for ( uint32_t k = 1u; k < hdr.vertexCount; ++k ) {
				const GroomStrandVertexGpu& v = guideVertices_[hdr.firstVertex + k];
				const int32_t qx = groomQuantizeCoordOffset( v.posX, bCenter.x, invRad );
				const int32_t qy = groomQuantizeCoordOffset( v.posY, bCenter.y, invRad );
				const int32_t qz = groomQuantizeCoordOffset( v.posZ, bCenter.z, invRad );
				if ( doClump && hdr.clumpId < sp.clumpCount && k < u.maxVertsPerStrand ) {
					const uint32_t cIdx = hdr.clumpId * u.maxVertsPerStrand + k;
					if ( cIdx < clumpSlots ) {
						int32_t q[4];
						std::memcpy( q, &clumpCentroids_[cIdx], sizeof( q ) );
						q[0] += qx;
						q[1] += qy;
						q[2] += qz;
						q[3] += 1;
						std::memcpy( &clumpCentroids_[cIdx], q, sizeof( q ) );
					}
				}
				if ( doVoxel ) {
					uint32_t vx = 0u;
					uint32_t vy = 0u;
					uint32_t vz = 0u;
					if ( groomWorldToVoxelCoord( groomVertexPos( v ), bCenter, u.groomBoundsRadiusM, voxDim, vx, vy,
												   vz ) ) {
						const uint32_t vIdx = groomVoxelLinearIdx( vx, vy, vz, voxDim );
						if ( vIdx < voxSlots ) {
							int32_t q[4];
							std::memcpy( q, &voxelGrid_[vIdx], sizeof( q ) );
							q[0] += qx;
							q[1] += qy;
							q[2] += qz;
							q[3] += 1;
							std::memcpy( &voxelGrid_[vIdx], q, sizeof( q ) );
						}
					}
				}
			}
		}

		// Mirror Metal 3.1 Pass 0c dequantization to IEEE-754 floats identically.
		for ( uint32_t i = 0u; i < clumpSlots; ++i ) {
			int32_t q[4];
			std::memcpy( q, &clumpCentroids_[i], sizeof( q ) );
			clumpCentroids_[i] = groomDequantizeClumpCentroid( q[0], q[1], q[2], q[3], u );
		}
		for ( uint32_t i = 0u; i < voxSlots; ++i ) {
			int32_t q[4];
			std::memcpy( q, &voxelGrid_[i], sizeof( q ) );
			voxelGrid_[i] = groomDequantizeVoxelCell( q[0], q[1], q[2], q[3], u );
		}
	}

public:
	GroomAndHairSimulator() noexcept = default;

	explicit GroomAndHairSimulator( const GroomAndHairEngineConfig& cfg ) : cfg_( cfg ) {
		if ( !cfg_.enabled ) {
			return;
		}
		capsules_.reserve( cfg_.maxCollisionCapsules );
		const size_t fomCount = static_cast<size_t>( cfg_.fomShadowWidth ) * cfg_.fomShadowHeight;
		fomGrid_.assign( fomCount, makeEmptyFomTexel() );
		const size_t voxCount = static_cast<size_t>( cfg_.voxelSelfCollisionDim ) * cfg_.voxelSelfCollisionDim *
								cfg_.voxelSelfCollisionDim;
		voxelGrid_.assign( voxCount, GroomVoxelCellGpu{ 0.0f, 0.0f, 0.0f, 0.0f } );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const GroomAndHairEngineConfig& config() const noexcept { return cfg_; }

	void setGravity( simd_float3 g ) noexcept { gravityMps2_ = g; }
	void setWind( simd_float3 w ) noexcept { windVecMps_ = w; }
	void setLightDir( simd_float3 l ) noexcept {
		lightDir_ = groom_detail::gSafeNorm( l, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	}
	void setViewDir( simd_float3 v ) noexcept {
		viewDir_ = groom_detail::gSafeNorm( v, simd_make_float3( 0.0f, -1.0f, 0.25f ) );
		usePerspectiveView_ = false;
	}
	void setCameraPosition( simd_float3 camPosM ) noexcept {
		cameraPos_ = camPosM;
		usePerspectiveView_ = true;
	}
	void setBounds( simd_float3 center, float radiusM ) noexcept {
		boundsCenter_ = center;
		boundsRadiusM_ = std::max( radiusM, 0.05f );
		hasExplicitBounds_ = true;
	}
	void resetSimTime( float t = 0.0f ) noexcept { simTimeSec_ = t; }
	[[nodiscard]] float simTimeSec() const noexcept { return simTimeSec_; }

	void clearCollisionCapsules() noexcept { capsules_.clear(); }

	[[nodiscard]] bool addCollisionCapsule( const GroomCollisionCapsuleGpu& cap ) {
		if ( !cfg_.enabled ) {
			return false;
		}
		if ( capsules_.size() >= cfg_.maxCollisionCapsules ) {
			return false;
		}
		if ( !std::isfinite( cap.p0X ) || !std::isfinite( cap.p0Y ) || !std::isfinite( cap.p0Z ) ||
			 !std::isfinite( cap.p1X ) || !std::isfinite( cap.p1Y ) || !std::isfinite( cap.p1Z ) ||
			 !std::isfinite( cap.radius0 ) || !std::isfinite( cap.radius1 ) || cap.radius0 < 0.0f ||
			 cap.radius1 < 0.0f ) {
			return false;
		}
		capsules_.push_back( cap );
		return true;
	}

	// Ingest a Blender-compatible Curves groom and pre-allocate all steady-state working buffers.
	[[nodiscard]] bool ingestBlenderCurveGroom( const BlenderCurveGroomData& src, std::string* errorOut = nullptr ) {
		auto fail = [&]( const char* msg ) -> bool {
			if ( errorOut != nullptr ) {
				*errorOut = msg;
			}
			return false;
		};
		if ( !cfg_.enabled ) {
			return fail( "GroomAndHairSimulator is disabled" );
		}
		if ( src.curveOffsets.size() < 2u ) {
			return fail( "curveOffsets must contain at least 1 curve (size >= 2)" );
		}
		const uint32_t curveCount = static_cast<uint32_t>( src.curveOffsets.size() - 1u );
		if ( curveCount > cfg_.maxGuideStrands ) {
			return fail( "curveCount exceeds configured max_guide_strands" );
		}
		if ( src.curveOffsets.front() != 0u || src.curveOffsets.back() != src.positionsM.size() ) {
			return fail( "curveOffsets endpoints do not match positionsM size" );
		}
		if ( !std::isfinite( src.defaultVertexMassKg ) || src.defaultVertexMassKg <= 0.0f ) {
			return fail( "defaultVertexMassKg must be finite and > 0" );
		}

		// Validate every curve offset range & finite position before mutating state.
		uint32_t maxClumpSeen = 0u;
		for ( uint32_t g = 0u; g < curveCount; ++g ) {
			const uint32_t first = src.curveOffsets[g];
			const uint32_t end = src.curveOffsets[g + 1u];
			if ( end < first ) {
				return fail( "curveOffsets must be monotonically non-decreasing" );
			}
			const uint32_t vc = end - first;
			if ( vc < 2u || vc > cfg_.maxVerticesPerStrand ) {
				return fail( "curve vertex count out of configured [2, max_vertices_per_strand] range" );
			}
			if ( !src.clumpIds.empty() && g < src.clumpIds.size() ) {
				if ( src.clumpIds[g] >= cfg_.maxClumps ) {
					return fail( "clumpId exceeds configured max_clumps" );
				}
				maxClumpSeen = std::max( maxClumpSeen, src.clumpIds[g] );
			}
			for ( uint32_t k = first; k < end; ++k ) {
				const simd_float3 p = src.positionsM[k];
				if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) || !std::isfinite( p.z ) ) {
					return fail( "non-finite position in BlenderCurveGroomData" );
				}
			}
		}

		const size_t totalGuideVerts = src.positionsM.size();
		guideHeaders_.resize( curveCount );
		guideVertices_.resize( totalGuideVerts );
		restVertices_.resize( totalGuideVerts );

		const float defaultInvMass = std::min( 60000.0f, 1.0f / src.defaultVertexMassKg );
		const bool perPointWet = src.wetness01.size() == totalGuideVerts;
		const bool perCurveWet = !perPointWet && src.wetness01.size() == curveCount;

		for ( uint32_t g = 0u; g < curveCount; ++g ) {
			const uint32_t first = src.curveOffsets[g];
			const uint32_t vc = src.curveOffsets[g + 1u] - first;
			const uint32_t clumpId = ( g < src.clumpIds.size() ) ? src.clumpIds[g] : 0u;
			const uint32_t rootBone = ( g < src.rootBoneIndices.size() ) ? src.rootBoneIndices[g] : 0u;
			const float mel = ( g < src.melanin01.size() ) ? groom_detail::gSaturate( src.melanin01[g] ) : 0.55f;
			const float pheo =
				( g < src.pheomelanin01.size() ) ? groom_detail::gSaturate( src.pheomelanin01[g] ) : 0.15f;

			float rootW = src.defaultRootWidthM;
			float tipW = src.defaultTipWidthM;
			if ( src.pointRadiiM.size() == totalGuideVerts ) {
				rootW = std::max( 1.0e-6f, 2.0f * src.pointRadiiM[first] );
				tipW = std::max( 1.0e-6f, 2.0f * src.pointRadiiM[first + vc - 1u] );
			}

			GroomGuideHeaderGpu hdr{};
			hdr.firstVertex = first;
			hdr.vertexCount = vc;
			hdr.rootBoneIndex = rootBone;
			hdr.clumpId = clumpId;
			hdr.thicknessRootM = rootW;
			hdr.thicknessTipM = tipW;
			hdr.melanin01 = mel;
			hdr.pheomelanin01 = pheo;
			guideHeaders_[g] = hdr;

			for ( uint32_t k = 0u; k < vc; ++k ) {
				const simd_float3 p = src.positionsM[first + k];
				float restLen = 0.0f;
				if ( k > 0u ) {
					const simd_float3 prevP = src.positionsM[first + k - 1u];
					restLen = groom_detail::gLen( p - prevP );
				}
				const float invMass = ( k == 0u ) ? 0.0f : defaultInvMass;
				float wet = 0.0f;
				if ( perPointWet ) {
					wet = groom_detail::gSaturate( src.wetness01[first + k] );
				} else if ( perCurveWet ) {
					wet = groom_detail::gSaturate( src.wetness01[g] );
				}

				guideVertices_[first + k] =
					makeGroomStrandVertex( p, p, simd_make_float3( 0.0f, 0.0f, 0.0f ), invMass, restLen, 0.0f, wet, g,
										   k );
				restVertices_[first + k] = GroomRestVertexGpu{ p.x, p.y, p.z, 0.0f };
			}
		}

		activeClumpCount_ = std::min<uint32_t>( cfg_.maxClumps, maxClumpSeen + 1u );
		clumpCentroids_.assign( static_cast<size_t>( activeClumpCount_ ) * cfg_.maxVerticesPerStrand,
								GroomClumpCentroidGpu{ 0.0f, 0.0f, 0.0f, 0.0f } );

		const size_t voxCount = static_cast<size_t>( cfg_.voxelSelfCollisionDim ) * cfg_.voxelSelfCollisionDim *
								cfg_.voxelSelfCollisionDim;
		voxelGrid_.assign( voxCount, GroomVoxelCellGpu{ 0.0f, 0.0f, 0.0f, 0.0f } );

		const size_t fomCount = static_cast<size_t>( cfg_.fomShadowWidth ) * cfg_.fomShadowHeight;
		fomGrid_.assign( fomCount, makeEmptyFomTexel() );

		const uint64_t totalDesiredRenderVerts =
			static_cast<uint64_t>( totalGuideVerts ) * static_cast<uint64_t>( cfg_.renderedStrandsPerGuide );
		const uint32_t renderVertCap = static_cast<uint32_t>(
			std::min<uint64_t>( totalDesiredRenderVerts, static_cast<uint64_t>( cfg_.maxExpandedRenderedVertices ) ) );

		// Count exact admitted full strands and exact emitted vertex high-water mark within renderVertCap.
		// Publishing the actual emitted vertex count eliminates unwritten trailing slots so reloading
		// a smaller or cap-truncated groom never leaks stale GPU vertices into FOM shadows or downloads.
		uint32_t fullStrands = 0u;
		uint32_t emittedVertEnd = 0u;
		for ( uint32_t g = 0u; g < curveCount; ++g ) {
			const GroomGuideHeaderGpu& h = guideHeaders_[g];
			for ( uint32_t c = 0u; c < cfg_.renderedStrandsPerGuide; ++c ) {
				const uint64_t outBase64 =
					static_cast<uint64_t>( h.firstVertex ) * static_cast<uint64_t>( cfg_.renderedStrandsPerGuide ) +
					static_cast<uint64_t>( c ) * static_cast<uint64_t>( h.vertexCount );
				const uint64_t outEnd64 = outBase64 + static_cast<uint64_t>( h.vertexCount );
				if ( outEnd64 <= static_cast<uint64_t>( renderVertCap ) ) {
					++fullStrands;
					emittedVertEnd = std::max( emittedVertEnd, static_cast<uint32_t>( outEnd64 ) );
				}
			}
		}
		activeRenderedStrandCount_ = fullStrands;
		activeRenderedVertexCount_ = emittedVertEnd;

		renderedVertices_.assign( activeRenderedVertexCount_, GroomRenderedStrandVertexGpu{} );
		shadedVertices_.assign( activeRenderedVertexCount_, GroomShadedVertexGpu{} );

		if ( !hasExplicitBounds_ ) {
			recomputeBoundsFromRest();
		}
		simTimeSec_ = 0.0f;
		return true;
	}

	// Zero-allocation wetness update across all active guide vertices.
	void setUniformWetness( float wetness01 ) noexcept {
		const float w = groom_detail::gSaturate( wetness01 );
		for ( auto& v : guideVertices_ ) {
			v.twistWetPack = packGroomTwistWet( groomVertexTwistAngle( v ), w );
		}
	}

	[[nodiscard]] GroomSimUniforms makeSimUniforms( float stepDt ) const noexcept {
		GroomSimUniforms u{};
		u.dt = stepDt;
		u.substeps = cfg_.xpbdSubsteps;
		u.windGustAmp = cfg_.windGustAmplitude;
		u.windDragCoeff = cfg_.windDragCoeff;

		u.gravityX = gravityMps2_.x;
		u.gravityY = gravityMps2_.y;
		u.gravityZ = gravityMps2_.z;
		u.velocityDampingPerS = cfg_.velocityDampingPerS;

		u.windX = windVecMps_.x;
		u.windY = windVecMps_.y;
		u.windZ = windVecMps_.z;
		u.simTimeSec = simTimeSec_;

		u.wetnessClumpStrength = cfg_.wetnessClumpStrength;
		u.wetMassMultiplier = cfg_.wetMassMultiplier;
		u.stretchCompliance = cfg_.stretchCompliance;
		u.bendCompliance = cfg_.bendCompliance;

		u.selfCollisionRadiusM = cfg_.selfCollisionRadiusM;
		u.selfCollisionStiffness = cfg_.selfCollisionStiffness;
		u.clumpRadiusM = cfg_.clumpRadiusM;
		u.wetDampingBoost = cfg_.wetDampingBoost;

		u.guideCount = static_cast<uint32_t>( guideHeaders_.size() );
		u.renderStrandsPerGuide = cfg_.renderedStrandsPerGuide;
		u.capsuleCount = static_cast<uint32_t>( capsules_.size() );
		u.flags = cfg_.featureFlags() | ( usePerspectiveView_ ? kGroomFlagPerspectiveView : 0u );

		u.fomWidth = cfg_.fomShadowWidth;
		u.fomHeight = cfg_.fomShadowHeight;
		u.voxelGridDim = cfg_.voxelSelfCollisionDim;
		u.maxVertsPerStrand = cfg_.maxVerticesPerStrand;

		u.lightDirX = lightDir_.x;
		u.lightDirY = lightDir_.y;
		u.lightDirZ = lightDir_.z;
		u.groomBoundsRadiusM = boundsRadiusM_;

		u.groomBoundsCenterX = boundsCenter_.x;
		u.groomBoundsCenterY = boundsCenter_.y;
		u.groomBoundsCenterZ = boundsCenter_.z;
		u.curlAmplitudeM = cfg_.curlAmplitudeM;

		const simd_float3 viewParam = usePerspectiveView_ ? cameraPos_ : viewDir_;
		u.viewDirX = viewParam.x;
		u.viewDirY = viewParam.y;
		u.viewDirZ = viewParam.z;
		u.frizzAmplitudeM = cfg_.frizzAmplitudeM;
		return u;
	}

	[[nodiscard]] GroomShadingParamsGpu makeShadingParams() const noexcept {
		GroomShadingParamsGpu sp{};
		sp.hairIor = cfg_.hairIor;
		sp.hairRoughness = cfg_.hairRoughness;
		sp.cuticleShiftRad = cfg_.cuticleShiftRad;
		sp.glintWeight = cfg_.glintWeight;

		sp.fomExtinctionScale = cfg_.fomExtinctionScale;
		sp.fomOpacityScale = cfg_.fomOpacityScale;
		sp.dualScatterForwardGain = cfg_.dualScatterForwardGain;
		sp.dualScatterBackGain = cfg_.dualScatterBackGain;

		sp.wetRoughnessScale = cfg_.wetRoughnessScale;
		sp.wetDarkeningScale = cfg_.wetDarkeningScale;
		sp.curlFrequencyRadPerM = cfg_.curlFrequencyRadPerM;
		sp.flyawayFraction = cfg_.flyawayFraction;

		sp.twistCompliance = cfg_.twistCompliance;
		sp.capsuleFriction = cfg_.capsuleFriction;
		sp.constraintIterations = cfg_.constraintIterations;
		sp.clumpCount = activeClumpCount_;
		return sp;
	}

	// Zero-heap-allocation XPBD + wetness clumping + capsule/voxel collision step.
	void step( float frameDtS ) noexcept {
		if ( !cfg_.enabled || guideHeaders_.empty() || frameDtS <= 0.0f || !std::isfinite( frameDtS ) ) {
			return;
		}
		const uint32_t substeps = std::max( 1u, cfg_.xpbdSubsteps );
		const float subDt = frameDtS / static_cast<float>( substeps );
		const GroomShadingParamsGpu sp = makeShadingParams();
		const uint32_t gCount = static_cast<uint32_t>( guideHeaders_.size() );
		const GroomCollisionCapsuleGpu* capPtr = capsules_.empty() ? nullptr : capsules_.data();

		float stepSimTime = static_cast<float>( simTimeSec_ );
		for ( uint32_t s = 0u; s < substeps; ++s ) {
			GroomSimUniforms u = makeSimUniforms( subDt );
			u.simTimeSec = stepSimTime;
			buildClumpsAndVoxelsCpu( u, sp );
			for ( uint32_t g = 0u; g < gCount; ++g ) {
				groomStepSingleGuideStrand( g, u, sp, guideVertices_.data(), restVertices_.data(),
											guideHeaders_.data(), capPtr, clumpCentroids_.data(), voxelGrid_.data() );
			}
			stepSimTime += subDt;
		}
		simTimeSec_ = static_cast<double>( stepSimTime );
	}

	// Zero-heap-allocation barycentric / clump-helix guide-to-rendered-strand expansion.
	void interpolateRenderedStrands() noexcept {
		if ( !cfg_.enabled || guideHeaders_.empty() || activeRenderedVertexCount_ == 0u ) {
			return;
		}
		const GroomSimUniforms u = makeSimUniforms( 0.0f );
		const GroomShadingParamsGpu sp = makeShadingParams();
		const uint32_t totalRenderStrands = u.guideCount * u.renderStrandsPerGuide;
		for ( uint32_t rs = 0u; rs < totalRenderStrands; ++rs ) {
			groomInterpolateSingleRenderedStrand( rs, activeRenderedVertexCount_, u, sp, guideVertices_.data(),
												  guideHeaders_.data(), renderedVertices_.data() );
		}
	}

	// Zero-heap-allocation 4-harmonic Fourier Opacity Map (FOM) shadow accumulation.
	void accumulateFomShadows() noexcept {
#ifdef __clang__
#pragma clang fp contract(off)
#endif
		if ( !cfg_.enabled || fomGrid_.empty() ) {
			return;
		}
		for ( auto& tex : fomGrid_ ) {
			tex = makeEmptyFomTexel();
		}
		if ( !cfg_.enableFomShadows || activeRenderedVertexCount_ == 0u ) {
			return;
		}
		using namespace groom_detail;
		const GroomSimUniforms u = makeSimUniforms( 0.0f );
		const GroomShadingParamsGpu sp = makeShadingParams();

		for ( uint32_t vIdx = 0u; vIdx < activeRenderedVertexCount_; ++vIdx ) {
			const GroomRenderedStrandVertexGpu& rv = renderedVertices_[vIdx];
			if ( ( groomRenderFlags( rv ) & kGroomRenderFlagActive ) == 0u ) {
				continue;
			}
			float fxF = 0.0f;
			float fyF = 0.0f;
			float depth01 = 0.0f;
			if ( !groomProjectToFomLightSpaceContinuous( groomRenderWorldPos( rv ), u, fxF, fyF, depth01 ) ) {
				continue;
			}
			const float tau = groomComputeFomSampleTau( rv, u, sp );
			const float zF = 0.1f + 0.8f * gSaturate( depth01 );
			const float w1 = kGroomTwoPi * zF;
			const float w2 = 2.0f * w1;
			const float w3 = 3.0f * w1;
			const float twoTau = 2.0f * tau;
			const float c1 = gCos( w1 );
			const float s1 = gSin( w1 );
			const float c2 = gCos( w2 );
			const float s2 = gSin( w2 );
			const float c3 = gCos( w3 );
			const float s3 = gSin( w3 );

			// Mirror Metal 3.1 2x2 bilinear FOM splat bit-identically.
			const uint32_t x0 = static_cast<uint32_t>( gFloor( fxF ) );
			const uint32_t y0 = static_cast<uint32_t>( gFloor( fyF ) );
			const uint32_t x1 = ( x0 + 1u < u.fomWidth ) ? ( x0 + 1u ) : x0;
			const uint32_t y1 = ( y0 + 1u < u.fomHeight ) ? ( y0 + 1u ) : y0;
			const float tx = ( x1 != x0 ) ? gSaturate( fxF - static_cast<float>( x0 ) ) : 0.0f;
			const float ty = ( y1 != y0 ) ? gSaturate( fyF - static_cast<float>( y0 ) ) : 0.0f;
			const uint32_t tapX[4] = { x0, x1, x0, x1 };
			const uint32_t tapY[4] = { y0, y0, y1, y1 };
			const float tapW[4] = {
				( 1.0f - tx ) * ( 1.0f - ty ),
				tx * ( 1.0f - ty ),
				( 1.0f - tx ) * ty,
				tx * ty,
			};

			for ( uint32_t t = 0u; t < 4u; ++t ) {
				const float wt = tapW[t];
				if ( wt <= 1.0e-5f ) {
					continue;
				}
				const float wTwoTau = twoTau * wt;
				GroomFomTexelGpu& tex = fomGrid_[tapY[t] * u.fomWidth + tapX[t]];
				int32_t q[7];
				std::memcpy( q, &tex, sizeof( q ) );
				q[0] += groomQuantizeFomCoeff( wTwoTau );
				q[1] += groomQuantizeFomCoeff( wTwoTau * c1 );
				q[2] += groomQuantizeFomCoeff( wTwoTau * s1 );
				q[3] += groomQuantizeFomCoeff( wTwoTau * c2 );
				q[4] += groomQuantizeFomCoeff( wTwoTau * s2 );
				q[5] += groomQuantizeFomCoeff( wTwoTau * c3 );
				q[6] += groomQuantizeFomCoeff( wTwoTau * s3 );
				std::memcpy( &tex, q, sizeof( q ) );
				if ( wt >= 0.05f ) {
					tex.depthMin = gMin( tex.depthMin, gMax( gFiniteOr( depth01, 0.0f ), 0.0f ) );
				}
			}
		}

		// Mirror Metal 3.1 Pass 3c dequantization to IEEE-754 floats identically.
		for ( auto& tex : fomGrid_ ) {
			int32_t q[7];
			std::memcpy( q, &tex, sizeof( q ) );
			tex = groomDequantizeFomTexel( q[0], q[1], q[2], q[3], q[4], q[5], q[6], tex.depthMin );
		}
	}

	// Zero-heap-allocation Marschner Dual-Scattering + FOM transmittance shading pass.
	void evaluateDualScatterShading() noexcept {
		if ( !cfg_.enabled || guideHeaders_.empty() || activeRenderedVertexCount_ == 0u ) {
			return;
		}
		const GroomSimUniforms u = makeSimUniforms( 0.0f );
		const GroomShadingParamsGpu sp = makeShadingParams();
		const uint32_t totalRenderStrands = u.guideCount * u.renderStrandsPerGuide;
		for ( uint32_t rs = 0u; rs < totalRenderStrands; ++rs ) {
			groomShadeSingleRenderedStrand( rs, activeRenderedVertexCount_, u, sp, guideVertices_.data(),
											guideHeaders_.data(), renderedVertices_.data(), fomGrid_.data(),
											shadedVertices_.data() );
		}
	}

	// Full steady-state frame update (zero heap allocations).
	void stepAndShade( float frameDtS ) noexcept {
		step( frameDtS );
		interpolateRenderedStrands();
		accumulateFomShadows();
		evaluateDualScatterShading();
	}

	// Read-only & mutable buffer views.
	[[nodiscard]] std::span<const GroomStrandVertexGpu> guideVertices() const noexcept { return guideVertices_; }
	[[nodiscard]] std::span<GroomStrandVertexGpu> mutableGuideVertices() noexcept { return guideVertices_; }
	[[nodiscard]] std::span<const GroomRestVertexGpu> restVertices() const noexcept { return restVertices_; }
	[[nodiscard]] std::span<const GroomGuideHeaderGpu> guideHeaders() const noexcept { return guideHeaders_; }
	[[nodiscard]] std::span<const GroomCollisionCapsuleGpu> capsules() const noexcept { return capsules_; }
	[[nodiscard]] std::span<const GroomRenderedStrandVertexGpu> renderedVertices() const noexcept {
		return renderedVertices_;
	}
	[[nodiscard]] std::span<GroomRenderedStrandVertexGpu> mutableRenderedVertices() noexcept {
		return renderedVertices_;
	}
	[[nodiscard]] std::span<const GroomFomTexelGpu> fomGrid() const noexcept { return fomGrid_; }
	[[nodiscard]] std::span<GroomFomTexelGpu> mutableFomGrid() noexcept { return fomGrid_; }
	[[nodiscard]] std::span<const GroomShadedVertexGpu> shadedVertices() const noexcept { return shadedVertices_; }
	[[nodiscard]] std::span<GroomShadedVertexGpu> mutableShadedVertices() noexcept { return shadedVertices_; }

	[[nodiscard]] uint32_t guideCount() const noexcept { return static_cast<uint32_t>( guideHeaders_.size() ); }
	[[nodiscard]] uint32_t activeClumpCount() const noexcept { return activeClumpCount_; }
	[[nodiscard]] uint32_t activeRenderedVertexCount() const noexcept { return activeRenderedVertexCount_; }
	[[nodiscard]] uint32_t activeRenderedStrandCount() const noexcept { return activeRenderedStrandCount_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		return guideVertices_.capacity() * sizeof( GroomStrandVertexGpu ) +
			   restVertices_.capacity() * sizeof( GroomRestVertexGpu ) +
			   guideHeaders_.capacity() * sizeof( GroomGuideHeaderGpu ) +
			   capsules_.capacity() * sizeof( GroomCollisionCapsuleGpu ) +
			   clumpCentroids_.capacity() * sizeof( GroomClumpCentroidGpu ) +
			   voxelGrid_.capacity() * sizeof( GroomVoxelCellGpu ) +
			   renderedVertices_.capacity() * sizeof( GroomRenderedStrandVertexGpu ) +
			   fomGrid_.capacity() * sizeof( GroomFomTexelGpu ) +
			   shadedVertices_.capacity() * sizeof( GroomShadedVertexGpu );
	}

	// Physics verification helpers (zero allocations).
	[[nodiscard]] float maxInextensibilityRelativeError() const noexcept {
		float maxRel = 0.0f;
		for ( const auto& h : guideHeaders_ ) {
			for ( uint32_t k = 1u; k < h.vertexCount; ++k ) {
				const GroomStrandVertexGpu& v0 = guideVertices_[h.firstVertex + k - 1u];
				const GroomStrandVertexGpu& v1 = guideVertices_[h.firstVertex + k];
				const float restL = groomVertexRestLength( v1 );
				if ( restL <= 1.0e-6f ) {
					continue;
				}
				const float dx = v1.posX - v0.posX;
				const float dy = v1.posY - v0.posY;
				const float dz = v1.posZ - v0.posZ;
				const float dist = std::sqrt( dx * dx + dy * dy + dz * dz );
				const float rel = std::fabs( dist - restL ) / restL;
				maxRel = std::max( maxRel, rel );
			}
		}
		return maxRel;
	}

	[[nodiscard]] float minCapsuleSignedDistance() const noexcept {
		if ( capsules_.empty() ) {
			return std::numeric_limits<float>::infinity();
		}
		float minSd = std::numeric_limits<float>::infinity();
		for ( const auto& h : guideHeaders_ ) {
			for ( uint32_t k = 1u; k < h.vertexCount; ++k ) {
				const simd_float3 p = groomVertexPos( guideVertices_[h.firstVertex + k] );
				for ( const auto& cap : capsules_ ) {
					GroomF3 n{};
					GroomF3 surfPt{};
					const float sd = groomCapsuleSignedDistance( p, cap, n, surfPt );
					minSd = std::min( minSd, sd );
				}
			}
		}
		return minSd;
	}

	[[nodiscard]] bool hasAnyNonFinite() const noexcept {
		for ( const auto& v : guideVertices_ ) {
			if ( !std::isfinite( v.posX ) || !std::isfinite( v.posY ) || !std::isfinite( v.posZ ) ||
				 !std::isfinite( v.velX ) || !std::isfinite( v.velY ) || !std::isfinite( v.velZ ) ) {
				return true;
			}
		}
		for ( const auto& rv : renderedVertices_ ) {
			if ( !std::isfinite( rv.worldPosX ) || !std::isfinite( rv.worldPosY ) || !std::isfinite( rv.worldPosZ ) ||
				 !std::isfinite( rv.tangentX ) || !std::isfinite( rv.tangentY ) || !std::isfinite( rv.tangentZ ) ||
				 !std::isfinite( rv.widthM ) ) {
				return true;
			}
		}
		for ( const auto& sv : shadedVertices_ ) {
			if ( !std::isfinite( sv.scatterR ) || !std::isfinite( sv.scatterG ) || !std::isfinite( sv.scatterB ) ||
				 !std::isfinite( sv.transmittance ) || !std::isfinite( sv.lobeRLum ) ||
				 !std::isfinite( sv.lobeTTLum ) || !std::isfinite( sv.lobeTRTLum ) ||
				 !std::isfinite( sv.energyBound ) ) {
				return true;
			}
		}
		for ( const auto& fom : fomGrid_ ) {
			if ( !std::isfinite( fom.a0 ) || !std::isfinite( fom.a1 ) || !std::isfinite( fom.b1 ) ||
				 !std::isfinite( fom.a2 ) || !std::isfinite( fom.b2 ) || !std::isfinite( fom.a3 ) ||
				 !std::isfinite( fom.b3 ) || !std::isfinite( fom.depthMin ) ) {
				return true;
			}
		}
		return false;
	}
};

// ============================================================================
// Live Apple Silicon Metal 3.1 GPU Groom & Hair Engine (`#ifdef __OBJC__`)
// ============================================================================

#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string loadMergedGroomMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) -> std::string {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "GroomAndHairGpuEngine: missing Metal source " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	std::string merged;
	merged += readClean( orraRoot / "Engine/Rigging/Groom/GroomAndHairEngine.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Rigging/Groom/GroomAndHairEngine.metal" );
	return merged;
}

class GroomAndHairGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;

	id<MTLComputePipelineState> pClearClumpsVoxels_ = nil;
	id<MTLComputePipelineState> pBuildClumpsVoxels_ = nil;
	id<MTLComputePipelineState> pFinalizeClumps_ = nil;
	id<MTLComputePipelineState> pStepPhysics_ = nil;
	id<MTLComputePipelineState> pInterpolate_ = nil;
	id<MTLComputePipelineState> pClearFom_ = nil;
	id<MTLComputePipelineState> pAccumFom_ = nil;
	id<MTLComputePipelineState> pFinalizeFom_ = nil;
	id<MTLComputePipelineState> pEvalShading_ = nil;

	id<MTLBuffer> bufGuideVerts_ = nil;
	id<MTLBuffer> bufRestVerts_ = nil;
	id<MTLBuffer> bufGuideHeaders_ = nil;
	id<MTLBuffer> bufCapsules_ = nil;
	id<MTLBuffer> bufClumpCentroids_ = nil;
	id<MTLBuffer> bufVoxelGrid_ = nil;
	id<MTLBuffer> bufRenderedVerts_ = nil;
	id<MTLBuffer> bufFomGrid_ = nil;
	id<MTLBuffer> bufShadedVerts_ = nil;

	GroomAndHairEngineConfig cfg_{};
	uint32_t guideCap_ = 0u;
	uint32_t guideVertCap_ = 0u;
	uint32_t renderedVertCap_ = 0u;
	uint32_t loadedGuideCount_ = 0u;
	uint32_t loadedGuideVertCount_ = 0u;
	uint32_t loadedCapsuleCount_ = 0u;
	uint32_t loadedRenderedVertCount_ = 0u;
	bool initialized_ = false;

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		if ( fn == nil ) {
			throw std::runtime_error( std::string( "GroomAndHairGpuEngine: missing Metal kernel " ) + name );
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String : name );
		}
		return pso;
	}

	static void dispatch1D( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso,
							uint32_t count ) noexcept {
		if ( count == 0u || pso == nil ) {
			return;
		}
		const NSUInteger rawMaxTg = pso.maxTotalThreadsPerThreadgroup;
		const NSUInteger alignedMaxTg = ( rawMaxTg >= 32u ) ? ( ( rawMaxTg / 32u ) * 32u ) : rawMaxTg;
		const NSUInteger maxTg = std::min<NSUInteger>( alignedMaxTg, 256u );
		const NSUInteger roundedCount = ( ( static_cast<NSUInteger>( count ) + 31u ) / 32u ) * 32u;
		const NSUInteger tgW = std::min<NSUInteger>( maxTg, roundedCount );
		[enc dispatchThreads:MTLSizeMake( count, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
	}

public:
	GroomAndHairGpuEngine() noexcept = default;
	GroomAndHairGpuEngine( const GroomAndHairGpuEngine& ) = delete;
	GroomAndHairGpuEngine& operator=( const GroomAndHairGpuEngine& ) = delete;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib, const GroomAndHairEngineConfig& cfg,
			   uint32_t guideCapacity = 0u, uint32_t guideVertCapacity = 0u,
			   uint32_t expandedRenderVertCapacity = 0u ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			return;
		}
		if ( dev == nil || q == nil || lib == nil ) {
			throw std::invalid_argument( "GroomAndHairGpuEngine::init: nil Metal device, queue, or library" );
		}

		gpu_ = dev;
		queue_ = q;
		pClearClumpsVoxels_ = makePipe( dev, lib, "groomClearClumpsAndVoxels" );
		pBuildClumpsVoxels_ = makePipe( dev, lib, "groomBuildClumpsAndVoxels" );
		pFinalizeClumps_ = makePipe( dev, lib, "groomFinalizeClumps" );
		pStepPhysics_ = makePipe( dev, lib, "groomStepGuidePhysics" );
		pInterpolate_ = makePipe( dev, lib, "groomInterpolateRenderedStrands" );
		pClearFom_ = makePipe( dev, lib, "groomClearFomShadows" );
		pAccumFom_ = makePipe( dev, lib, "groomAccumulateFomShadows" );
		pFinalizeFom_ = makePipe( dev, lib, "groomFinalizeFomShadows" );
		pEvalShading_ = makePipe( dev, lib, "groomEvalDualScatterShading" );

		guideCap_ = ( guideCapacity > 0u ) ? std::min( guideCapacity, cfg.maxGuideStrands ) : cfg.maxGuideStrands;
		const uint64_t defaultVertCap =
			static_cast<uint64_t>( guideCap_ ) * static_cast<uint64_t>( cfg.maxVerticesPerStrand );
		guideVertCap_ = ( guideVertCapacity > 0u )
							? guideVertCapacity
							: static_cast<uint32_t>( std::min<uint64_t>( defaultVertCap, 0xFFFFFFFFull ) );
		renderedVertCap_ = ( expandedRenderVertCapacity > 0u )
							   ? std::min( expandedRenderVertCapacity, cfg.maxExpandedRenderedVertices )
							   : cfg.maxExpandedRenderedVertices;

		const size_t clumpSlots =
			std::max<size_t>( 1u, static_cast<size_t>( cfg.maxClumps ) * cfg.maxVerticesPerStrand );
		const size_t capSlots = std::max<size_t>( 1u, static_cast<size_t>( cfg.maxCollisionCapsules ) );
		const size_t voxSlots = std::max<size_t>( 1u, static_cast<size_t>( cfg.voxelSelfCollisionDim ) *
														  cfg.voxelSelfCollisionDim * cfg.voxelSelfCollisionDim );
		const size_t fomSlots =
			std::max<size_t>( 1u, static_cast<size_t>( cfg.fomShadowWidth ) * cfg.fomShadowHeight );
		const MTLResourceOptions shrd = MTLResourceStorageModeShared;

		bufGuideVerts_ =
			[dev newBufferWithLength:std::max<size_t>( 1u, guideVertCap_ ) * sizeof( GroomStrandVertexGpu )
							 options:shrd];
		bufRestVerts_ = [dev newBufferWithLength:std::max<size_t>( 1u, guideVertCap_ ) * sizeof( GroomRestVertexGpu )
										 options:shrd];
		bufGuideHeaders_ =
			[dev newBufferWithLength:std::max<size_t>( 1u, guideCap_ ) * sizeof( GroomGuideHeaderGpu ) options:shrd];
		bufCapsules_ = [dev newBufferWithLength:capSlots * sizeof( GroomCollisionCapsuleGpu ) options:shrd];
		bufClumpCentroids_ = [dev newBufferWithLength:clumpSlots * sizeof( GroomClumpCentroidGpu ) options:shrd];
		bufVoxelGrid_ = [dev newBufferWithLength:voxSlots * sizeof( GroomVoxelCellGpu ) options:shrd];
		bufRenderedVerts_ =
			[dev newBufferWithLength:std::max<size_t>( 1u, renderedVertCap_ ) * sizeof( GroomRenderedStrandVertexGpu )
							 options:shrd];
		bufFomGrid_ = [dev newBufferWithLength:fomSlots * sizeof( GroomFomTexelGpu ) options:shrd];
		bufShadedVerts_ =
			[dev newBufferWithLength:std::max<size_t>( 1u, renderedVertCap_ ) * sizeof( GroomShadedVertexGpu )
							 options:shrd];

		if ( bufGuideVerts_ == nil || bufRestVerts_ == nil || bufGuideHeaders_ == nil || bufCapsules_ == nil ||
			 bufClumpCentroids_ == nil || bufVoxelGrid_ == nil || bufRenderedVerts_ == nil || bufFomGrid_ == nil ||
			 bufShadedVerts_ == nil ) {
			shutdown();
			throw std::runtime_error( "GroomAndHairGpuEngine::init: MTLBuffer allocation failed" );
		}

		bufGuideVerts_.label = @"OrraMetal.Groom.GuideVertices";
		bufRestVerts_.label = @"OrraMetal.Groom.RestVertices";
		bufGuideHeaders_.label = @"OrraMetal.Groom.GuideHeaders";
		bufCapsules_.label = @"OrraMetal.Groom.CollisionCapsules";
		bufClumpCentroids_.label = @"OrraMetal.Groom.ClumpCentroids";
		bufVoxelGrid_.label = @"OrraMetal.Groom.VoxelSelfCollision";
		bufRenderedVerts_.label = @"OrraMetal.Groom.RenderedStrands";
		bufFomGrid_.label = @"OrraMetal.Groom.FomShadowGrid";
		bufShadedVerts_.label = @"OrraMetal.Groom.DualScatterShaded";

		initialized_ = true;
	}

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pClearClumpsVoxels_ = nil;
		pBuildClumpsVoxels_ = nil;
		pFinalizeClumps_ = nil;
		pStepPhysics_ = nil;
		pInterpolate_ = nil;
		pClearFom_ = nil;
		pAccumFom_ = nil;
		pFinalizeFom_ = nil;
		pEvalShading_ = nil;
		bufGuideVerts_ = nil;
		bufRestVerts_ = nil;
		bufGuideHeaders_ = nil;
		bufCapsules_ = nil;
		bufClumpCentroids_ = nil;
		bufVoxelGrid_ = nil;
		bufRenderedVerts_ = nil;
		bufFomGrid_ = nil;
		bufShadedVerts_ = nil;
		guideCap_ = 0u;
		guideVertCap_ = 0u;
		renderedVertCap_ = 0u;
		loadedGuideCount_ = 0u;
		loadedGuideVertCount_ = 0u;
		loadedCapsuleCount_ = 0u;
		loadedRenderedVertCount_ = 0u;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return static_cast<size_t>( bufGuideVerts_.length + bufRestVerts_.length + bufGuideHeaders_.length +
									bufCapsules_.length + bufClumpCentroids_.length + bufVoxelGrid_.length +
									bufRenderedVerts_.length + bufFomGrid_.length + bufShadedVerts_.length );
	}

	[[nodiscard]] id<MTLBuffer> guideVertexBuffer() const noexcept { return bufGuideVerts_; }
	[[nodiscard]] id<MTLBuffer> renderedStrandBuffer() const noexcept { return bufRenderedVerts_; }
	[[nodiscard]] id<MTLBuffer> fomShadowBuffer() const noexcept { return bufFomGrid_; }
	[[nodiscard]] id<MTLBuffer> shadedOutputBuffer() const noexcept { return bufShadedVerts_; }

	void uploadFromSimulator( const GroomAndHairSimulator& sim ) {
		if ( !initialized_ || !sim.isEnabled() ) {
			return;
		}
		if ( sim.guideHeaders().size() > guideCap_ || sim.guideVertices().size() > guideVertCap_ ||
			 sim.activeRenderedVertexCount() > renderedVertCap_ ||
			 sim.capsules().size() > cfg_.maxCollisionCapsules ) {
			throw std::invalid_argument( "GroomAndHairGpuEngine::uploadFromSimulator: simulator exceeds GPU capacity" );
		}
		loadedGuideCount_ = static_cast<uint32_t>( sim.guideHeaders().size() );
		loadedGuideVertCount_ = static_cast<uint32_t>( sim.guideVertices().size() );
		loadedCapsuleCount_ = static_cast<uint32_t>( sim.capsules().size() );
		loadedRenderedVertCount_ = sim.activeRenderedVertexCount();

		if ( loadedGuideVertCount_ > 0u ) {
			std::memcpy( bufGuideVerts_.contents, sim.guideVertices().data(),
						 loadedGuideVertCount_ * sizeof( GroomStrandVertexGpu ) );
			std::memcpy( bufRestVerts_.contents, sim.restVertices().data(),
						 loadedGuideVertCount_ * sizeof( GroomRestVertexGpu ) );
		}
		if ( loadedGuideCount_ > 0u ) {
			std::memcpy( bufGuideHeaders_.contents, sim.guideHeaders().data(),
						 loadedGuideCount_ * sizeof( GroomGuideHeaderGpu ) );
		}
		if ( loadedCapsuleCount_ > 0u ) {
			std::memcpy( bufCapsules_.contents, sim.capsules().data(),
						 loadedCapsuleCount_ * sizeof( GroomCollisionCapsuleGpu ) );
		}
	}

	void downloadToSimulator( GroomAndHairSimulator& sim ) const {
		if ( !initialized_ || !sim.isEnabled() ) {
			return;
		}
		if ( loadedGuideVertCount_ > 0u && sim.guideVertices().size() >= loadedGuideVertCount_ ) {
			std::memcpy( sim.mutableGuideVertices().data(), bufGuideVerts_.contents,
						 loadedGuideVertCount_ * sizeof( GroomStrandVertexGpu ) );
		}
		if ( loadedRenderedVertCount_ > 0u && sim.renderedVertices().size() >= loadedRenderedVertCount_ ) {
			std::memcpy( sim.mutableRenderedVertices().data(), bufRenderedVerts_.contents,
						 loadedRenderedVertCount_ * sizeof( GroomRenderedStrandVertexGpu ) );
			std::memcpy( sim.mutableShadedVertices().data(), bufShadedVerts_.contents,
						 loadedRenderedVertCount_ * sizeof( GroomShadedVertexGpu ) );
		}
		const size_t fomCount = static_cast<size_t>( cfg_.fomShadowWidth ) * cfg_.fomShadowHeight;
		if ( sim.fomGrid().size() == fomCount ) {
			std::memcpy( sim.mutableFomGrid().data(), bufFomGrid_.contents, fomCount * sizeof( GroomFomTexelGpu ) );
		}
	}

	// Zero-heap-allocation compute encoding for 1 complete Groom physics + interpolation + FOM + shading frame.
	void encodeFrame( id<MTLComputeCommandEncoder> enc, const GroomSimUniforms& frameUniforms,
					  const GroomShadingParamsGpu& sp, bool runPhysics = true ) noexcept {
		if ( !initialized_ || enc == nil || loadedGuideCount_ == 0u ) {
			return;
		}
		GroomSimUniforms u = frameUniforms;
		u.guideCount = loadedGuideCount_;
		u.capsuleCount = loadedCapsuleCount_;

		if ( runPhysics && frameUniforms.dt > 0.0f ) {
			const uint32_t substeps = std::max( 1u, frameUniforms.substeps );
			const float subDt = frameUniforms.dt / static_cast<float>( substeps );
			u.dt = subDt;

			const uint32_t clumpSlots = sp.clumpCount * u.maxVertsPerStrand;
			const uint32_t voxSlots = u.voxelGridDim * u.voxelGridDim * u.voxelGridDim;
			const uint32_t clearCount = std::max( clumpSlots, voxSlots );

			for ( uint32_t s = 0u; s < substeps; ++s ) {
				// 0a. Clear clump centroids & voxel density grid
				[enc setComputePipelineState:pClearClumpsVoxels_];
				[enc setBuffer:bufClumpCentroids_ offset:0 atIndex:0];
				[enc setBuffer:bufVoxelGrid_ offset:0 atIndex:1];
				[enc setBytes:&u length:sizeof( u ) atIndex:2];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:3];
				dispatch1D( enc, pClearClumpsVoxels_, clearCount );

				// 0b. Scatter guide vertices into clumps & voxels
				[enc setComputePipelineState:pBuildClumpsVoxels_];
				[enc setBuffer:bufGuideVerts_ offset:0 atIndex:0];
				[enc setBuffer:bufGuideHeaders_ offset:0 atIndex:1];
				[enc setBuffer:bufClumpCentroids_ offset:0 atIndex:2];
				[enc setBuffer:bufVoxelGrid_ offset:0 atIndex:3];
				[enc setBytes:&u length:sizeof( u ) atIndex:4];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:5];
				dispatch1D( enc, pBuildClumpsVoxels_, loadedGuideCount_ );

				// 0c. Dequantize fixed-point clump centroids & 3D voxel cells to IEEE-754 floats
				if ( clearCount > 0u ) {
					[enc setComputePipelineState:pFinalizeClumps_];
					[enc setBuffer:bufClumpCentroids_ offset:0 atIndex:0];
					[enc setBuffer:bufVoxelGrid_ offset:0 atIndex:1];
					[enc setBytes:&u length:sizeof( u ) atIndex:2];
					[enc setBytes:&sp length:sizeof( sp ) atIndex:3];
					dispatch1D( enc, pFinalizeClumps_, clearCount );
				}

				// 1. Cosserat/XPBD guide physics + wetness clumping + voxel & capsule collision
				[enc setComputePipelineState:pStepPhysics_];
				[enc setBuffer:bufGuideVerts_ offset:0 atIndex:0];
				[enc setBuffer:bufRestVerts_ offset:0 atIndex:1];
				[enc setBuffer:bufGuideHeaders_ offset:0 atIndex:2];
				[enc setBuffer:bufCapsules_ offset:0 atIndex:3];
				[enc setBuffer:bufClumpCentroids_ offset:0 atIndex:4];
				[enc setBuffer:bufVoxelGrid_ offset:0 atIndex:5];
				[enc setBytes:&u length:sizeof( u ) atIndex:6];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:7];
				dispatch1D( enc, pStepPhysics_, loadedGuideCount_ );

				u.simTimeSec += subDt;
			}
		}
		u.dt = 0.0f;

		// 2a. Clear 4-harmonic FOM shadow grid unconditionally so reloading a smaller/empty groom leaves zero stale FOM data.
		const uint32_t fomTexels = u.fomWidth * u.fomHeight;
		if ( fomTexels > 0u ) {
			[enc setComputePipelineState:pClearFom_];
			[enc setBuffer:bufFomGrid_ offset:0 atIndex:0];
			[enc setBytes:&u length:sizeof( u ) atIndex:1];
			dispatch1D( enc, pClearFom_, fomTexels );
		}

		// 2b. Barycentric / Clump-Helix Guide-to-Rendered-Strand Interpolation
		const uint32_t totalRenderedStrands = loadedGuideCount_ * u.renderStrandsPerGuide;
		const uint32_t maxExpVerts = loadedRenderedVertCount_;
		if ( maxExpVerts > 0u && totalRenderedStrands > 0u ) {
			[enc setComputePipelineState:pInterpolate_];
			[enc setBuffer:bufGuideVerts_ offset:0 atIndex:0];
			[enc setBuffer:bufGuideHeaders_ offset:0 atIndex:1];
			[enc setBuffer:bufRenderedVerts_ offset:0 atIndex:2];
			[enc setBytes:&u length:sizeof( u ) atIndex:3];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:4];
			[enc setBytes:&maxExpVerts length:sizeof( maxExpVerts ) atIndex:5];
			dispatch1D( enc, pInterpolate_, totalRenderedStrands );

			// 3. Accumulate & dequantize 4-harmonic FOM shadows (over exact emitted vertices [0..maxExpVerts-1])
			if ( ( u.flags & kGroomFlagFomShadows ) != 0u && fomTexels > 0u ) {
				[enc setComputePipelineState:pAccumFom_];
				[enc setBuffer:bufRenderedVerts_ offset:0 atIndex:0];
				[enc setBuffer:bufFomGrid_ offset:0 atIndex:1];
				[enc setBytes:&u length:sizeof( u ) atIndex:2];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:3];
				[enc setBytes:&maxExpVerts length:sizeof( maxExpVerts ) atIndex:4];
				dispatch1D( enc, pAccumFom_, maxExpVerts );

				[enc setComputePipelineState:pFinalizeFom_];
				[enc setBuffer:bufFomGrid_ offset:0 atIndex:0];
				[enc setBytes:&u length:sizeof( u ) atIndex:1];
				dispatch1D( enc, pFinalizeFom_, fomTexels );
			}

			// 4. Evaluate 4-harmonic FOM transmittance + Marschner Dual-Scattering
			[enc setComputePipelineState:pEvalShading_];
			[enc setBuffer:bufGuideVerts_ offset:0 atIndex:0];
			[enc setBuffer:bufGuideHeaders_ offset:0 atIndex:1];
			[enc setBuffer:bufRenderedVerts_ offset:0 atIndex:2];
			[enc setBuffer:bufFomGrid_ offset:0 atIndex:3];
			[enc setBuffer:bufShadedVerts_ offset:0 atIndex:4];
			[enc setBytes:&u length:sizeof( u ) atIndex:5];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:6];
			[enc setBytes:&maxExpVerts length:sizeof( maxExpVerts ) atIndex:7];
			dispatch1D( enc, pEvalShading_, totalRenderedStrands );
		}
	}

	// Asynchronous command-buffer encoding for live frame loops (never stalls CPU on waitUntilCompleted).
	bool encodeStepAndShadeGpu( id<MTLCommandBuffer> cmd, const GroomSimUniforms& frameUniforms,
								const GroomShadingParamsGpu& sp, bool runPhysics = true ) noexcept {
		if ( !initialized_ || cmd == nil || loadedGuideCount_ == 0u ) {
			return false;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		encodeFrame( enc, frameUniforms, sp, runPhysics );
		[enc endEncoding];
		return true;
	}

	// Synchronous unit-test / readback helper delegating to encodeStepAndShadeGpu + commit/wait.
	double stepAndShadeGpu( const GroomSimUniforms& frameUniforms, const GroomShadingParamsGpu& sp,
							bool runPhysics = true ) {
		if ( !initialized_ ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		if ( cmd == nil ) {
			throw std::runtime_error( "GroomAndHairGpuEngine: failed creating Metal command buffer" );
		}
		if ( !encodeStepAndShadeGpu( cmd, frameUniforms, sp, runPhysics ) ) {
			return 0.0;
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error( cmd.error != nil ? cmd.error.localizedDescription.UTF8String
													   : "GroomAndHairGpuEngine: Metal command buffer failed" );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::rigging::groom

#endif // ORRA_ENGINE_RIGGING_GROOM_GROOM_AND_HAIR_ENGINE_HPP
