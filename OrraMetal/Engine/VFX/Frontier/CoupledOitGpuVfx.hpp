#pragma once

// ============================================================================
// Frontier Coupled Fluid/Aero/RT GPU VFX Engine — Host C++20 / ObjC++ Controller
//
// Features:
//   - Strict mirrored JSON config loading (Engine/Config/VFX/Frontier/
//     coupled_oit_gpu_vfx_config.json) with zero arbitrary capacity caps
//   - Metal [[function_constant]] PSO cache specializing stackable sim modules
//   - Single 32 B/particle GPU pool + lock-free free-list + SIMD compaction
//   - Two-way SparseFluidVdb & AeroVortexField coupling + Metal Hardware RT
//     (MTLPrimitiveAccelerationStructure + MTLInstanceAccelerationStructure)
//   - 4-Layer Deep Opacity Maps (RGBA16F transmittance) + WBOIT (RGBA32F + R8Unorm)
//   - Live MTLResource::allocatedSize VRAM audit against UE 5.9 Niagara
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include "Engine/VFX/Frontier/CoupledOitGpuVfx.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::vfx::frontier {

static_assert( sizeof( FrontierVfxParticle ) == 32u, "FrontierVfxParticle must remain 32 bytes" );
static_assert( sizeof( VfxParticleThermo8 ) == 8u, "VfxParticleThermo8 must remain 8 bytes" );
static_assert( sizeof( VfxParticleOrient16 ) == 16u, "VfxParticleOrient16 must remain 16 bytes" );
static_assert( sizeof( SurfaceDepositEventGpu ) == sizeof( engine::core::fields::SurfaceDepositEventGpu ),
			   "SurfaceDepositEventGpu must match PhysicalFieldBus ABI" );
static_assert( kFrontierVfxLiquidSpeciesCustomBase == engine::core::fields::kLiquidSpeciesCustomBase,
			   "kFrontierVfxLiquidSpeciesCustomBase must match PhysicalFieldBus::kLiquidSpeciesCustomBase" );

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Cap Walls)
// ============================================================================
struct CoupledOitGpuVfxConfig {
	uint32_t defaultMaxParticles = 262144u;
	uint32_t maxEmitters = 128u;
	uint32_t maxModuleProfiles = 64u;
	uint32_t maxAeroVortices = 256u;
	uint32_t maxAeroShockwaves = 32u;
	uint32_t maxFluidFeedbackBricks = 1024u;
	uint32_t wboitWidth = 1280u;
	uint32_t wboitHeight = 720u;
	float wboitDepthScaleM = 6.0f;
	float wboitMaxWeight = 500.0f;
	uint32_t domResolution = 256u;
	std::array<float, 4> domLayerDepthsM = { 0.5f, 1.5f, 3.5f, 8.0f };
	float domExtinctionScale = 2.4f;
	float domAmbientFloor = 0.08f;
	float rtContactOffsetM = 0.004f;
	uint32_t rtMaxSubBounces = 2u;
	float rtSubEmitMinImpactSpeedMps = 1.5f;
	float defaultDtS = 0.0166667f;
	float maxDtS = 0.05f;
	float airDensityKgM3 = 1.225f;
	float speedOfSoundMps = 343.0f;
	float fluidFeedbackFixedScale = 1024.0f;

	// Opt-in Frontier Particle Physics Upgrades (0 B allocated & 0 GPU cycles when false)
	bool enableSpatialHashGrid = false;
	uint32_t spatialHashTableSize = 65536u;
	float spatialHashCellSizeM = 0.08f;
	std::array<float, 3> spatialHashOriginM = { -16.0f, -16.0f, -4.0f };

	bool enableDemGranular = false;
	uint32_t demSubsteps = 4u;
	float demDefaultYoungsModulusPa = 1000000.0f;
	float demDefaultPoissonRatio = 0.3f;
	float demDefaultRollingFriction = 0.25f;

	bool enablePbfMicroFluid = false;
	uint32_t pbfSolverIterations = 3u;
	float pbfSmoothingRadiusM = 0.08f;
	float pbfRestDensityKgM3 = 1000.0f;
	float pbfCfmRelaxation = 100.0f;
	float pbfTensileK = 0.001f;
	float pbfXsphViscosity = 0.02f;

	bool enableThermoSideband = false;
	float ambientTemperatureK = 293.15f;
	float ambientRelativeHumidity = 0.45f;
	float emberIgnitionThresholdK = 573.15f;

	bool enableOrientSideband = false;

	bool enableWeberBreakup = false;
	float weberCritical = 12.0f;
	float weberCoalesceCritical = 8.0f;
	float weberMinBreakupRadiusM = 0.0004f;

	bool enableSurfaceDepositHandoff = false;
	uint32_t surfaceDepositRingCapacity = 4096u;

	[[nodiscard]] constexpr bool needsSpatialHash() const noexcept {
		return enableSpatialHashGrid || enableDemGranular || enablePbfMicroFluid || enableWeberBreakup;
	}

	[[nodiscard]] constexpr bool hasAnyFrontierPhysicsUpgrade() const noexcept {
		return needsSpatialHash() || enableThermoSideband || enableOrientSideband ||
			   enableSurfaceDepositHandoff;
	}

	[[nodiscard]] static engine::core::ConfigResult<CoupledOitGpuVfxConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CoupledOitGpuVfxConfig c{};
		c.defaultMaxParticles = r.requireUintAtLeast( "default_max_particles", 256u );
		c.maxEmitters = r.requireUintAtLeast( "max_emitters", 1u );
		c.maxModuleProfiles = r.requireUint( "max_module_profiles", 1u, kFrontierVfxModuleIdMask + 1u );
		c.maxAeroVortices = r.requireUintAtLeast( "max_aero_vortices", 1u );
		c.maxAeroShockwaves = r.requireUintAtLeast( "max_aero_shockwaves", 1u );
		c.maxFluidFeedbackBricks = r.requireUintAtLeast( "max_fluid_feedback_bricks", 1u );
		c.wboitWidth = r.requireUint( "wboit_width", 16u, 16384u );
		c.wboitHeight = r.requireUint( "wboit_height", 16u, 16384u );
		c.wboitDepthScaleM = r.requireFloat( "wboit_depth_scale_m", 0.05f, 10000.0f );
		c.wboitMaxWeight = r.requireFloat( "wboit_max_weight", 1.0f, 3000.0f );
		c.domResolution = r.requireUint( "dom_resolution", 16u, 8192u );
		r.requireFloatArray( "dom_layer_depths_m", c.domLayerDepthsM, 0.01f, 1000.0f );
		c.domExtinctionScale = r.requireFloat( "dom_extinction_scale", 0.01f, 100.0f );
		c.domAmbientFloor = r.requireFloat( "dom_ambient_floor", 0.0f, 1.0f );
		c.rtContactOffsetM = r.requireFloat( "rt_contact_offset_m", 1e-5f, 0.5f );
		c.rtMaxSubBounces = r.requireUint( "rt_max_sub_bounces", 1u, 8u );
		c.rtSubEmitMinImpactSpeedMps = r.requireFloat( "rt_sub_emit_min_impact_speed_mps", 0.0f, 1000.0f );
		c.defaultDtS = r.requireFloat( "default_dt_s", 1e-4f, 0.25f );
		c.maxDtS = r.requireFloat( "max_dt_s", 1e-4f, 0.5f );
		c.airDensityKgM3 = r.requireFloat( "air_density_kg_m3", 0.01f, 20.0f );
		c.speedOfSoundMps = r.requireFloat( "speed_of_sound_mps", 50.0f, 2000.0f );
		c.fluidFeedbackFixedScale = r.requireFloat( "fluid_feedback_fixed_scale", 1.0f, 65536.0f );

		c.enableSpatialHashGrid = r.requireBool( "enable_spatial_hash_grid" );
		c.spatialHashTableSize = r.requirePowerOfTwoUint( "spatial_hash_table_size", 256u, 1048576u );
		c.spatialHashCellSizeM = r.requireFloat( "spatial_hash_cell_size_m", 0.001f, 100.0f );
		r.requireFloatArray( "spatial_hash_origin_m", c.spatialHashOriginM, -100000.0f, 100000.0f );

		c.enableDemGranular = r.requireBool( "enable_dem_granular" );
		c.demSubsteps = r.requireUint( "dem_substeps", 1u, 16u );
		c.demDefaultYoungsModulusPa = r.requireFloat( "dem_default_youngs_modulus_pa", 100.0f, 1e11f );
		c.demDefaultPoissonRatio = r.requireFloat( "dem_default_poisson_ratio", 0.0f, 0.499f );
		c.demDefaultRollingFriction = r.requireFloat( "dem_default_rolling_friction", 0.0f, 5.0f );

		c.enablePbfMicroFluid = r.requireBool( "enable_pbf_micro_fluid" );
		c.pbfSolverIterations = r.requireUint( "pbf_solver_iterations", 1u, 16u );
		c.pbfSmoothingRadiusM = r.requireFloat( "pbf_smoothing_radius_m", 0.002f, 10.0f );
		c.pbfRestDensityKgM3 = r.requireFloat( "pbf_rest_density_kg_m3", 10.0f, 25000.0f );
		c.pbfCfmRelaxation = r.requireFloat( "pbf_cfm_relaxation", 1e-4f, 1e8f );
		c.pbfTensileK = r.requireFloat( "pbf_tensile_k", 0.0f, 1.0f );
		c.pbfXsphViscosity = r.requireFloat( "pbf_xsph_viscosity", 0.0f, 1.0f );

		c.enableThermoSideband = r.requireBool( "enable_thermo_sideband" );
		c.ambientTemperatureK = r.requireFloat( "ambient_temperature_k", 50.0f, 2000.0f );
		c.ambientRelativeHumidity = r.requireFloat( "ambient_relative_humidity", 0.0f, 1.0f );
		c.emberIgnitionThresholdK = r.requireFloat( "ember_ignition_threshold_k", 300.0f, 3000.0f );

		c.enableOrientSideband = r.requireBool( "enable_orient_sideband" );

		c.enableWeberBreakup = r.requireBool( "enable_weber_breakup" );
		c.weberCritical = r.requireFloat( "weber_critical", 1.0f, 1000.0f );
		c.weberCoalesceCritical = r.requireFloat( "weber_coalesce_critical", 0.1f, 500.0f );
		c.weberMinBreakupRadiusM = r.requireFloat( "weber_min_breakup_radius_m", 1e-5f, 0.5f );

		c.enableSurfaceDepositHandoff = r.requireBool( "enable_surface_deposit_handoff" );
		c.surfaceDepositRingCapacity = r.requireUintAtLeast( "surface_deposit_ring_capacity", 64u );

		if ( r.ok() ) {
			if ( !( c.domLayerDepthsM[0] < c.domLayerDepthsM[1] &&
					c.domLayerDepthsM[1] < c.domLayerDepthsM[2] &&
					c.domLayerDepthsM[2] < c.domLayerDepthsM[3] ) ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "dom_layer_depths_m",
						"dom_layer_depths_m must be strictly monotonically increasing" );
			}
		}
		if ( r.ok() && c.maxDtS < c.defaultDtS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_dt_s",
					"max_dt_s must be >= default_dt_s" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CoupledOitGpuVfxConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CoupledOitGpuVfxConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CoupledOitGpuVfxConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CoupledOitGpuVfxConfig>( "VFX/Frontier/CoupledOitGpuVfx" );
	}
};

// ============================================================================
// Live Metal VRAM Audit vs. UE 5.9 Niagara Reference Baseline
// ============================================================================
struct FrontierVfxMemoryAudit {
	uint32_t maxParticles = 0u;
	uint32_t wboitWidth = 0u;
	uint32_t wboitHeight = 0u;
	uint32_t domResolution = 0u;

	size_t particlePoolBytes = 0u;			 // Single 32 B/particle pool (8.0 MiB @ 262,144)
	size_t compactionAndFreeListBytes = 0u;	 // aliveA + aliveB + freeList + deadScratch
	size_t descriptorsAndIndirectBytes = 0u; // modules, emitters, aero, feedback, indirect, stats
	size_t wboitTargetsBytes = 0u;			 // RGBA16F accum (normalized weight) + R8Unorm revealage
	size_t domTargetsBytes = 0u;			 // Depth32F front + RGBA16F 4-layer transmittance
	size_t thermoSidebandBytes = 0u;		 // Opt-in 8 B/particle thermo sideband (0 B when off)
	size_t orientSidebandBytes = 0u;		 // Opt-in 16 B/particle orient sideband (0 B when off)
	size_t spatialHashAndSolverBytes = 0u;	 // Opt-in Morton hash + DEM/PBF/Weber scratch (0 B when off)
	size_t surfaceDepositRingBytes = 0u;	 // Opt-in SurfaceDepositEventGpu ring (0 B when off)
	size_t totalAllocatedBytes = 0u;		 // Exact sum of MTLResource::allocatedSize

	size_t ueNiagaraParticleAndSortBytes = 0u;
	size_t ueNiagaraOitKBufferBytes = 0u;
	size_t ueNiagaraVolumetricShadowBytes = 0u;
	size_t ueNiagaraGrid3dFluidBytes = 0u;
	size_t ueNiagaraTotalEquivalentBytes = 0u;

	double canonicalParticleSavingsVsUe = 0.0;
	double totalVramSavingsVsUe = 0.0;
};

[[nodiscard]] inline FrontierVfxMemoryAudit finalizeMemoryAudit( FrontierVfxMemoryAudit a ) noexcept {
	a.totalAllocatedBytes = a.particlePoolBytes + a.compactionAndFreeListBytes + a.descriptorsAndIndirectBytes +
							a.wboitTargetsBytes + a.domTargetsBytes + a.thermoSidebandBytes +
							a.orientSidebandBytes + a.spatialHashAndSolverBytes + a.surfaceDepositRingBytes;
	a.ueNiagaraParticleAndSortBytes = size_t( a.maxParticles ) * 336u;
	a.ueNiagaraOitKBufferBytes = size_t( a.wboitWidth ) * size_t( a.wboitHeight ) * 68u;
	a.ueNiagaraVolumetricShadowBytes = 3u * 128u * 128u * 128u * 8u;
	a.ueNiagaraGrid3dFluidBytes = 128u * 128u * 128u * 48u;
	a.ueNiagaraTotalEquivalentBytes = a.ueNiagaraParticleAndSortBytes + a.ueNiagaraOitKBufferBytes +
									  a.ueNiagaraVolumetricShadowBytes + a.ueNiagaraGrid3dFluidBytes;
	a.canonicalParticleSavingsVsUe =
		a.particlePoolBytes > 0u ? double( a.ueNiagaraParticleAndSortBytes ) / double( a.particlePoolBytes )
								 : 0.0;
	a.totalVramSavingsVsUe = a.totalAllocatedBytes > 0u
								 ? double( a.ueNiagaraTotalEquivalentBytes ) / double( a.totalAllocatedBytes )
								 : 0.0;
	return a;
}

// ============================================================================
// Pure C++20 30-Bit Morton Z-Order Spatial Hash Grid (CPU Parity & Oracle)
// ============================================================================
class MortonSpatialHashGridCpu {
public:
	void configure( uint32_t tableSize, float cellSizeM, simd_float3 originM ) {
		const uint32_t pow2 = std::bit_ceil( std::clamp( tableSize, 256u, 1048576u ) );
		tableSize_ = pow2;
		tableMask_ = pow2 - 1u;
		tableBits_ = static_cast<uint32_t>( std::countr_zero( pow2 ) );
		invCellSizeM_ = 1.0f / std::max( cellSizeM, 1e-4f );
		originM_ = originM;
		cellCounts_.assign( tableSize_, 0u );
		cellOffsets_.assign( tableSize_, 0u );
		cellStart_.assign( tableSize_, kFrontierVfxMortonEmptyCell );
		cellEnd_.assign( tableSize_, 0u );
	}

	void build( std::span<const simd_float3> positions ) {
		if ( tableSize_ == 0u ) {
			configure( 65536u, 0.08f, simd_make_float3( -16.0f, -16.0f, -4.0f ) );
		}
		const uint32_t n = static_cast<uint32_t>( positions.size() );
		std::fill( cellCounts_.begin(), cellCounts_.end(), 0u );
		std::fill( cellStart_.begin(), cellStart_.end(), kFrontierVfxMortonEmptyCell );
		std::fill( cellEnd_.begin(), cellEnd_.end(), 0u );
		particleMorton_.resize( n );
		particleBucketOff_.resize( n );
		sortedIndices_.resize( n );
		sortedMortonKeys_.resize( n );

		for ( uint32_t i = 0u; i < n; ++i ) {
			const simd_int3 c = detail::mortonPosToCell( positions[i], originM_, invCellSizeM_ );
			const uint32_t m30 = detail::mortonEncode3D10( uint32_t( c.x ), uint32_t( c.y ), uint32_t( c.z ) );
			const uint32_t b = detail::mortonBucketHash( m30, tableMask_, tableBits_ );
			particleMorton_[i] = m30;
			particleBucketOff_[i] = cellCounts_[b]++;
		}

		uint32_t running = 0u;
		for ( uint32_t b = 0u; b < tableSize_; ++b ) {
			const uint32_t cnt = cellCounts_[b];
			cellOffsets_[b] = running;
			if ( cnt > 0u ) {
				cellStart_[b] = running;
				cellEnd_[b] = running + cnt;
			}
			running += cnt;
		}

		for ( uint32_t i = 0u; i < n; ++i ) {
			const uint32_t m30 = particleMorton_[i];
			const uint32_t b = detail::mortonBucketHash( m30, tableMask_, tableBits_ );
			const uint32_t dst = cellOffsets_[b] + particleBucketOff_[i];
			sortedIndices_[dst] = i;
			sortedMortonKeys_[dst] = m30;
		}
	}

	template <class Fn> void forEachNeighbor27( simd_float3 queryPosM, Fn&& visit ) const {
		if ( tableSize_ == 0u ) {
			return;
		}
		const simd_int3 base = detail::mortonPosToCell( queryPosM, originM_, invCellSizeM_ );
		for ( int32_t dz = -1; dz <= 1; ++dz ) {
			const int32_t cz = base.z + dz;
			if ( cz < 0 || cz > static_cast<int32_t>( kFrontierVfxMortonAxisMax ) ) {
				continue;
			}
			for ( int32_t dy = -1; dy <= 1; ++dy ) {
				const int32_t cy = base.y + dy;
				if ( cy < 0 || cy > static_cast<int32_t>( kFrontierVfxMortonAxisMax ) ) {
					continue;
				}
				for ( int32_t dx = -1; dx <= 1; ++dx ) {
					const int32_t cx = base.x + dx;
					if ( cx < 0 || cx > static_cast<int32_t>( kFrontierVfxMortonAxisMax ) ) {
						continue;
					}
					const uint32_t nbMorton =
						detail::mortonEncode3D10( uint32_t( cx ), uint32_t( cy ), uint32_t( cz ) );
					const uint32_t bucket = detail::mortonBucketHash( nbMorton, tableMask_, tableBits_ );
					const uint32_t cStart = cellStart_[bucket];
					if ( cStart == kFrontierVfxMortonEmptyCell ) {
						continue;
					}
					const uint32_t cEnd = cellEnd_[bucket];
					for ( uint32_t k = cStart; k < cEnd; ++k ) {
						if ( sortedMortonKeys_[k] == nbMorton ) {
							visit( sortedIndices_[k] );
						}
					}
				}
			}
		}
	}

	[[nodiscard]] uint32_t tableSize() const noexcept { return tableSize_; }
	[[nodiscard]] const std::vector<uint32_t>& cellStart() const noexcept { return cellStart_; }
	[[nodiscard]] const std::vector<uint32_t>& cellEnd() const noexcept { return cellEnd_; }
	[[nodiscard]] const std::vector<uint32_t>& sortedIndices() const noexcept { return sortedIndices_; }
	[[nodiscard]] const std::vector<uint32_t>& sortedMortonKeys() const noexcept { return sortedMortonKeys_; }

private:
	uint32_t tableSize_ = 0u;
	uint32_t tableMask_ = 0u;
	uint32_t tableBits_ = 0u;
	float invCellSizeM_ = 12.5f;
	simd_float3 originM_ = { -16.0f, -16.0f, -4.0f };
	std::vector<uint32_t> cellCounts_{};
	std::vector<uint32_t> cellOffsets_{};
	std::vector<uint32_t> cellStart_{};
	std::vector<uint32_t> cellEnd_{};
	std::vector<uint32_t> particleMorton_{};
	std::vector<uint32_t> particleBucketOff_{};
	std::vector<uint32_t> sortedIndices_{};
	std::vector<uint32_t> sortedMortonKeys_{};
};

// ============================================================================
// Pure Math & Module Descriptor Builders
// ============================================================================
[[nodiscard]] inline simd_float4x4 makeLookAtMatrix( simd_float3 eye, simd_float3 target,
													 simd_float3 up ) noexcept {
	const simd_float3 f = simd_normalize( target - eye );
	const simd_float3 s = simd_normalize( simd_cross( f, up ) );
	const simd_float3 u = simd_cross( s, f );
	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[0] = simd_make_float4( s.x, u.x, -f.x, 0.0f );
	m.columns[1] = simd_make_float4( s.y, u.y, -f.y, 0.0f );
	m.columns[2] = simd_make_float4( s.z, u.z, -f.z, 0.0f );
	m.columns[3] = simd_make_float4( -simd_dot( s, eye ), -simd_dot( u, eye ), simd_dot( f, eye ), 1.0f );
	return m;
}

[[nodiscard]] inline simd_float4x4 makePerspectiveMatrix( float fovYRad, float aspect, float nearZ,
														  float farZ ) noexcept {
	const float f = 1.0f / std::tan( 0.5f * fovYRad );
	simd_float4x4 m{};
	m.columns[0] = simd_make_float4( f / aspect, 0.0f, 0.0f, 0.0f );
	m.columns[1] = simd_make_float4( 0.0f, f, 0.0f, 0.0f );
	m.columns[2] = simd_make_float4( 0.0f, 0.0f, farZ / ( nearZ - farZ ), -1.0f );
	m.columns[3] = simd_make_float4( 0.0f, 0.0f, ( farZ * nearZ ) / ( nearZ - farZ ), 0.0f );
	return m;
}

[[nodiscard]] inline simd_float4x4 makeOrthoMatrix( float left, float right, float bottom, float top,
													float nearZ, float farZ ) noexcept {
	simd_float4x4 m{};
	m.columns[0] = simd_make_float4( 2.0f / ( right - left ), 0.0f, 0.0f, 0.0f );
	m.columns[1] = simd_make_float4( 0.0f, 2.0f / ( top - bottom ), 0.0f, 0.0f );
	m.columns[2] = simd_make_float4( 0.0f, 0.0f, 1.0f / ( nearZ - farZ ), 0.0f );
	m.columns[3] = simd_make_float4( -( right + left ) / ( right - left ), -( top + bottom ) / ( top - bottom ),
									 nearZ / ( nearZ - farZ ), 1.0f );
	return m;
}

inline simd_float4x4 buildDirectionalLightViewProj( simd_float3 lightDirToScene, simd_float3 focusCenterM,
													float halfExtentM, float lightDistM, float nearM,
													float farM, simd_float3& outLightRight,
													simd_float3& outLightUp ) noexcept {
	const simd_float3 dir = simd_normalize( lightDirToScene );
	const simd_float3 upHint = ( std::abs( dir.z ) > 0.9f ) ? simd_make_float3( 0.0f, 1.0f, 0.0f )
															: simd_make_float3( 0.0f, 0.0f, 1.0f );
	const simd_float3 eye = focusCenterM - dir * lightDistM;
	const simd_float4x4 view = makeLookAtMatrix( eye, focusCenterM, upHint );
	const simd_float4x4 proj =
		makeOrthoMatrix( -halfExtentM, halfExtentM, -halfExtentM, halfExtentM, nearM, farM );
	outLightRight = simd_normalize( simd_cross( dir, upHint ) );
	outLightUp = simd_cross( outLightRight, dir );
	return simd_mul( proj, view );
}

[[nodiscard]] inline FrontierModuleDescriptor makeDefaultSmokeModule() noexcept {
	FrontierModuleDescriptor m{};
	m.stageMask = kFrontierModDrag | kFrontierModCurlTurbulence | kFrontierModFluidVdbCoupling |
				  kFrontierModAeroFieldCoupling | kFrontierModColorLifeCurve;
	m.subEmitModuleId = 0u;
	m.subEmitBurstCount = 0u;
	m.renderFlags = kFrontierRenderCastDom | kFrontierRenderReceiveDom;
	m.gravityAndDrag = simd_make_float4( 0.0f, 0.0f, 0.4f, 0.35f );
	m.curlAndVortex = simd_make_float4( 0.65f, 0.75f, 0.0f, 0.5f );
	m.vortexCenterAndGain = simd_make_float4( 0.0f, 0.0f, 0.0f, 4.0f );
	m.collisionPhysics = simd_make_float4( 0.2f, 0.4f, 0.1f, 0.5f );
	m.colorStartRgba = simd_make_float4( 0.85f, 0.85f, 0.88f, 0.75f );
	m.colorMidRgba = simd_make_float4( 0.65f, 0.65f, 0.68f, 0.55f );
	m.colorEndRgba = simd_make_float4( 0.35f, 0.35f, 0.38f, 0.0f );
	m.sizeAndHdrParams = simd_make_float4( 1.0f, 1.8f, 0.0f, 1.0f );
	m.subEmitParams = simd_make_float4( 0.5f, 0.02f, 2.0f, 0.05f );
	return m;
}

[[nodiscard]] inline FrontierModuleDescriptor makeDefaultSparkModule() noexcept {
	FrontierModuleDescriptor m{};
	m.stageMask = kFrontierModGravity | kFrontierModDrag | kFrontierModColorLifeCurve |
				  kFrontierModSizeVelocityStretch | kFrontierModRtCollision;
	m.subEmitModuleId = 0u;
	m.subEmitBurstCount = 0u;
	m.renderFlags = kFrontierRenderAdditive | kFrontierRenderVelocityStretch;
	m.gravityAndDrag = simd_make_float4( 0.0f, 0.0f, -9.80665f, 0.25f );
	m.curlAndVortex = simd_make_float4( 0.0f, 1.0f, 0.0f, 0.2f );
	m.vortexCenterAndGain = simd_make_float4( 0.0f, 0.0f, 0.0f, 2.0f );
	m.collisionPhysics = simd_make_float4( 0.65f, 0.2f, 0.25f, 0.6f );
	m.colorStartRgba = simd_make_float4( 1.0f, 0.92f, 0.6f, 0.95f );
	m.colorMidRgba = simd_make_float4( 1.0f, 0.48f, 0.12f, 0.75f );
	m.colorEndRgba = simd_make_float4( 0.6f, 0.12f, 0.02f, 0.0f );
	m.sizeAndHdrParams = simd_make_float4( 1.0f, 0.4f, 0.08f, 6.0f );
	m.subEmitParams = simd_make_float4( 0.4f, 0.015f, 2.5f, 0.01f );
	return m;
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor makeDefaultPhysicsModule() noexcept {
	FrontierPhysicsModuleDescriptor pm{};
	pm.demElasticity = simd_make_float4( 2650.0f, 1000000.0f, 0.30f, 0.25f );
	pm.demCapillary = simd_make_float4( 0.0f, kFrontierVfxWaterSurfaceTensionNm, 0.85f, 1.0f );
	pm.pbfParams = simd_make_float4( 1000.0f, 0.08f, 0.02f, 0.25f );
	pm.thermoEvap = simd_make_float4( 2.0e-6f, 1.0f, 0.0f, 273.15f );
	pm.thermoEmber = simd_make_float4( 0.88f, 1100.0f, 573.15f, 293.15f );
	pm.orientAero = simd_make_float4( 1.6f, 0.12f, 1.8f, 0.45f );
	pm.orientTorque = simd_make_float4( 1.2f, 1.5f, 0.0f, 800.0f );
	pm.defaultLiquidSpeciesId = engine::core::fields::kLiquidSpeciesFreshWater;
	pm.defaultThermoFlags = kFrontierThermoNone;
	pm.weberBreakupChildren = 2u;
	pm.physicsFlags = kFrontierPhysFlagNone;
	return pm;
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor
makeDefaultPhysicsModule( const CoupledOitGpuVfxConfig& cfg ) noexcept {
	FrontierPhysicsModuleDescriptor pm = makeDefaultPhysicsModule();
	pm.demElasticity = simd_make_float4( 2650.0f, cfg.demDefaultYoungsModulusPa, cfg.demDefaultPoissonRatio,
										 cfg.demDefaultRollingFriction );
	return pm;
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor makeDefaultDrySandPhysicsModule() noexcept {
	FrontierPhysicsModuleDescriptor pm = makeDefaultPhysicsModule();
	pm.demElasticity = simd_make_float4( 2650.0f, 1000000.0f, 0.30f, 0.35f );
	pm.demCapillary = simd_make_float4( 0.0f, kFrontierVfxWaterSurfaceTensionNm, 0.85f, 0.0f );
	return pm;
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor
makeDefaultWetSandPhysicsModule( float wetness01 = 0.65f, float capillaryScale = 450.0f ) noexcept {
	FrontierPhysicsModuleDescriptor pm = makeDefaultDrySandPhysicsModule();
	pm.demCapillary = simd_make_float4( std::clamp( wetness01, 0.0f, 1.0f ), kFrontierVfxWaterSurfaceTensionNm,
										0.85f, std::max( capillaryScale, 0.0f ) );
	return pm;
}

[[nodiscard]] inline constexpr uint32_t mapThermoSpeciesKindToFieldBusId( uint32_t speciesKind ) noexcept {
	namespace th = engine::physics::thermo;
	namespace fb = engine::core::fields;
	if ( speciesKind == 0xFFFFu ) {
		return fb::kLiquidSpeciesNone;
	}
	switch ( speciesKind ) {
		case th::kLiquidSpeciesFreshWater:
			return fb::kLiquidSpeciesFreshWater;
		case th::kLiquidSpeciesSeawaterBrine:
			return fb::kLiquidSpeciesSaltBrine;
		case th::kLiquidSpeciesArterialBlood:
			return fb::kLiquidSpeciesArterialBlood;
		case th::kLiquidSpeciesVenousBlood:
			return fb::kLiquidSpeciesVenousBlood;
		case th::kLiquidSpeciesCrudeMotorOil:
			return fb::kLiquidSpeciesLampOil;
		case th::kLiquidSpeciesIronGallInk:
			return fb::kLiquidSpeciesInkDye;
		case th::kLiquidSpeciesMudSiltSlurry:
			return fb::kLiquidSpeciesMudSlurry;
		case th::kLiquidSpeciesPineResinSap:
			return fb::kLiquidSpeciesPlantResin;
		case th::kLiquidSpeciesCorrosiveAcid:
			return fb::kLiquidSpeciesAcidCorrosive;
		default:
			return fb::kLiquidSpeciesCustomBase + speciesKind;
	}
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor makeDefaultPbfFluidPhysicsModule(
	uint32_t speciesKind = engine::physics::thermo::kLiquidSpeciesFreshWater ) noexcept {
	const auto sp = engine::physics::thermo::makeBuiltinLiquidSpecies( speciesKind );
	FrontierPhysicsModuleDescriptor pm = makeDefaultPhysicsModule();
	pm.demCapillary = simd_make_float4( 1.0f, sp.surfaceTensionNm, 0.85f, 1.0f );
	pm.pbfParams = simd_make_float4( sp.densityKgM3, 0.08f,
									 std::clamp( 0.02f + sp.baseViscosityPaS * 4.0f, 0.02f, 0.5f ), 0.35f );
	pm.thermoEvap = simd_make_float4( 2.0e-6f, sp.volatilityScale, sp.coagulationRatePerS, sp.freezingTempK );
	pm.defaultLiquidSpeciesId = mapThermoSpeciesKindToFieldBusId( speciesKind );
	pm.defaultThermoFlags =
		kFrontierThermoDropletEvap |
		( ( ( sp.flags & engine::physics::thermo::kLiquidFlagCoagulates ) != 0u ) ? kFrontierThermoCoagulating
																				  : 0u );
	pm.physicsFlags = kFrontierPhysFlagAbsorbOnDeposit;
	return pm;
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor makeDefaultDropletPhysicsModule(
	uint32_t speciesKind = engine::physics::thermo::kLiquidSpeciesFreshWater ) noexcept {
	FrontierPhysicsModuleDescriptor pm = makeDefaultPbfFluidPhysicsModule( speciesKind );
	pm.weberBreakupChildren = 2u;
	return pm;
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor
makeDefaultEmberPhysicsModule( float initTempK = 1450.0f, float ignitionTempK = 573.15f ) noexcept {
	FrontierPhysicsModuleDescriptor pm = makeDefaultPhysicsModule();
	pm.thermoEmber = simd_make_float4( 0.90f, 1100.0f, ignitionTempK, initTempK );
	pm.orientTorque.w = 650.0f; // glowing wood-charcoal ember density (kg/m^3)
	pm.defaultLiquidSpeciesId = engine::core::fields::kLiquidSpeciesNone;
	pm.defaultThermoFlags = kFrontierThermoEmberRadiative;
	return pm;
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor
makeDefaultLeafFlutterPhysicsModule( float flutterAsym = 0.85f ) noexcept {
	FrontierPhysicsModuleDescriptor pm = makeDefaultPhysicsModule();
	pm.orientAero = simd_make_float4( 2.2f, 0.10f, 2.4f, 0.60f );
	pm.orientTorque = simd_make_float4( 1.6f, 1.4f, flutterAsym, 280.0f );
	pm.physicsFlags = kFrontierPhysFlagOrientedQuadRender;
	return pm;
}

[[nodiscard]] inline FrontierPhysicsModuleDescriptor makeDefaultShrapnelPhysicsModule() noexcept {
	FrontierPhysicsModuleDescriptor pm = makeDefaultPhysicsModule();
	pm.orientAero = simd_make_float4( 0.8f, 0.4f, 0.0f, 0.05f );
	pm.orientTorque = simd_make_float4( 0.0f, 0.15f, 0.0f, 7800.0f );
	pm.physicsFlags = kFrontierPhysFlagOrientedQuadRender;
	return pm;
}

struct FrontierRtCollisionMesh {
	std::vector<simd_float3> vertices{};
	std::vector<uint32_t> indices{};
	std::vector<float> triangleFrictionScales{};
	std::vector<float> triangleRestitutionScales{};

	[[nodiscard]] uint32_t triangleCount() const noexcept {
		return static_cast<uint32_t>( indices.size() / 3u );
	}

	void addQuad( simd_float3 p0, simd_float3 p1, simd_float3 p2, simd_float3 p3, float frictionScale = 1.0f,
				  float restitutionScale = 1.0f ) {
		const uint32_t base = static_cast<uint32_t>( vertices.size() );
		vertices.push_back( p0 );
		vertices.push_back( p1 );
		vertices.push_back( p2 );
		vertices.push_back( p3 );
		indices.push_back( base + 0u );
		indices.push_back( base + 1u );
		indices.push_back( base + 2u );
		indices.push_back( base + 0u );
		indices.push_back( base + 2u );
		indices.push_back( base + 3u );
		triangleFrictionScales.push_back( frictionScale );
		triangleFrictionScales.push_back( frictionScale );
		triangleRestitutionScales.push_back( restitutionScale );
		triangleRestitutionScales.push_back( restitutionScale );
	}
};

#ifdef __OBJC__

// ============================================================================
// Metal Hardware RT Collision Scene (BLAS + TLAS + Exact Triangle Normals)
// ============================================================================
class FrontierRtCollisionScene {
public:
	FrontierRtCollisionScene() = default;

	bool build( id<MTLDevice> dev, id<MTLCommandQueue> queue, const FrontierRtCollisionMesh& mesh,
				std::string* errorOut = nullptr ) {
		if ( dev == nil || queue == nil || ![dev supportsRaytracing] || mesh.triangleCount() == 0u ) {
			if ( errorOut != nullptr ) {
				*errorOut = "FrontierRtCollisionScene requires Metal RT device and >= 1 triangle";
			}
			return false;
		}
		const uint32_t triCount = mesh.triangleCount();
		std::vector<MTLPackedFloat3> packedVerts( mesh.vertices.size() );
		for ( size_t i = 0u; i < mesh.vertices.size(); ++i ) {
			packedVerts[i] = MTLPackedFloat3Make( mesh.vertices[i].x, mesh.vertices[i].y, mesh.vertices[i].z );
		}

		std::vector<FrontierRtTriangleSurface> surfaces( triCount );
		for ( uint32_t t = 0u; t < triCount; ++t ) {
			const simd_float3 v0 = mesh.vertices[mesh.indices[t * 3u + 0u]];
			const simd_float3 v1 = mesh.vertices[mesh.indices[t * 3u + 1u]];
			const simd_float3 v2 = mesh.vertices[mesh.indices[t * 3u + 2u]];
			simd_float3 n = simd_cross( v1 - v0, v2 - v0 );
			const float nLen = simd_length( n );
			n = ( nLen > 1e-6f ) ? ( n / nLen ) : simd_make_float3( 0.0f, 0.0f, 1.0f );
			const float fric =
				( t < mesh.triangleFrictionScales.size() ) ? mesh.triangleFrictionScales[t] : 1.0f;
			const float rest =
				( t < mesh.triangleRestitutionScales.size() ) ? mesh.triangleRestitutionScales[t] : 1.0f;
			surfaces[t].normalAndFrictionScale = simd_make_float4( n, fric );
			surfaces[t].restitutionAndPad = simd_make_float4( rest, 1.0f, 0.0f, 0.0f );
		}

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		vertexBuf_ = [dev newBufferWithBytes:packedVerts.data()
									  length:packedVerts.size() * sizeof( MTLPackedFloat3 )
									 options:shared];
		indexBuf_ = [dev newBufferWithBytes:mesh.indices.data()
									 length:mesh.indices.size() * sizeof( uint32_t )
									options:shared];
		surfaceBuf_ = [dev newBufferWithBytes:surfaces.data()
									   length:surfaces.size() * sizeof( FrontierRtTriangleSurface )
									  options:shared];

		MTLAccelerationStructureTriangleGeometryDescriptor* geo =
			[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
		geo.vertexBuffer = vertexBuf_;
		geo.vertexFormat = MTLAttributeFormatFloat3;
		geo.vertexStride = sizeof( MTLPackedFloat3 );
		geo.indexBuffer = indexBuf_;
		geo.indexType = MTLIndexTypeUInt32;
		geo.triangleCount = triCount;
		geo.opaque = YES;

		MTLPrimitiveAccelerationStructureDescriptor* blasDesc =
			[MTLPrimitiveAccelerationStructureDescriptor descriptor];
		blasDesc.geometryDescriptors = @[ geo ];
		const MTLAccelerationStructureSizes blasSizes = [dev accelerationStructureSizesWithDescriptor:blasDesc];
		blas_ = [dev newAccelerationStructureWithSize:blasSizes.accelerationStructureSize];
		if ( blas_ == nil ) {
			if ( errorOut != nullptr ) {
				*errorOut = "Failed allocating MTLPrimitiveAccelerationStructure (BLAS)";
			}
			return false;
		}

		MTLAccelerationStructureInstanceDescriptor inst{};
		inst.transformationMatrix = MTLPackedFloat4x3( { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
													   { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } );
		inst.options = MTLAccelerationStructureInstanceOptionOpaque |
					   MTLAccelerationStructureInstanceOptionDisableTriangleCulling;
		inst.mask = 0xFFu;
		inst.intersectionFunctionTableOffset = 0u;
		inst.accelerationStructureIndex = 0u;
		instanceBuf_ = [dev newBufferWithBytes:&inst length:sizeof( inst ) options:shared];

		MTLInstanceAccelerationStructureDescriptor* tlasDesc =
			[MTLInstanceAccelerationStructureDescriptor descriptor];
		tlasDesc.instancedAccelerationStructures = @[ blas_ ];
		tlasDesc.instanceCount = 1u;
		tlasDesc.instanceDescriptorBuffer = instanceBuf_;
		const MTLAccelerationStructureSizes tlasSizes = [dev accelerationStructureSizesWithDescriptor:tlasDesc];
		tlas_ = [dev newAccelerationStructureWithSize:tlasSizes.accelerationStructureSize];
		if ( tlas_ == nil ) {
			if ( errorOut != nullptr ) {
				*errorOut = "Failed allocating MTLInstanceAccelerationStructure (TLAS)";
			}
			return false;
		}

		const NSUInteger scratchSize =
			std::max( blasSizes.buildScratchBufferSize, tlasSizes.buildScratchBufferSize );
		id<MTLBuffer> scratch = [dev newBufferWithLength:scratchSize options:MTLResourceStorageModePrivate];

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLAccelerationStructureCommandEncoder> bEnc = [cmd accelerationStructureCommandEncoder];
		[bEnc buildAccelerationStructure:blas_
							  descriptor:blasDesc
						   scratchBuffer:scratch
					 scratchBufferOffset:0u];
		[bEnc endEncoding];

		id<MTLAccelerationStructureCommandEncoder> tEnc = [cmd accelerationStructureCommandEncoder];
		[tEnc buildAccelerationStructure:tlas_
							  descriptor:tlasDesc
						   scratchBuffer:scratch
					 scratchBufferOffset:0u];
		[tEnc endEncoding];

		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			if ( errorOut != nullptr ) {
				*errorOut = "Metal Hardware RT BLAS/TLAS build failed";
			}
			return false;
		}

		blasArray_ = @[ blas_ ];
		triangleCount_ = triCount;
		return true;
	}

	id<MTLAccelerationStructure> tlas() const noexcept { return tlas_; }
	id<MTLAccelerationStructure> blas() const noexcept { return blas_; }
	NSArray<id<MTLAccelerationStructure>>* blasArray() const noexcept { return blasArray_; }
	id<MTLBuffer> triangleSurfaceBuffer() const noexcept { return surfaceBuf_; }
	uint32_t triangleCount() const noexcept { return triangleCount_; }

	size_t allocatedBytes() const noexcept {
		size_t total = 0u;
		if ( vertexBuf_ != nil )
			total += vertexBuf_.allocatedSize;
		if ( indexBuf_ != nil )
			total += indexBuf_.allocatedSize;
		if ( surfaceBuf_ != nil )
			total += surfaceBuf_.allocatedSize;
		if ( instanceBuf_ != nil )
			total += instanceBuf_.allocatedSize;
		if ( blas_ != nil )
			total += blas_.allocatedSize;
		if ( tlas_ != nil )
			total += tlas_.allocatedSize;
		return total;
	}

private:
	id<MTLBuffer> vertexBuf_ = nil;
	id<MTLBuffer> indexBuf_ = nil;
	id<MTLBuffer> surfaceBuf_ = nil;
	id<MTLBuffer> instanceBuf_ = nil;
	id<MTLAccelerationStructure> blas_ = nil;
	id<MTLAccelerationStructure> tlas_ = nil;
	NSArray<id<MTLAccelerationStructure>>* blasArray_ = nil;
	uint32_t triangleCount_ = 0u;
};

// ============================================================================
// Step Inputs for Coupled Fluid / Aero / Hardware RT Simulation Dispatch
// ============================================================================
struct FrontierStepInputs {
	float dtS = 0.0166667f;
	float simTimeS = 0.0f;
	uint32_t frameIndex = 0u;
	uint32_t activeStageMask = kFrontierModGravity | kFrontierModDrag;
	simd_float3 ambientWindMps = { 0.0f, 0.0f, 0.0f };
	float curlTimeOffset = 0.0f;

	std::span<const FrontierVfxEmitter> emitters{};

	// Optional SparseFluidVdb coupling bindings (compatible with SparseFluidVdb.h)
	id<MTLBuffer> fluidBrickTable = nil;
	id<MTLBuffer> fluidVelDivPool = nil;
	simd_float3 fluidOriginM = { 0.0f, 0.0f, 0.0f };
	float fluidVoxelDxM = 0.25f;
	uint32_t fluidBrickDimX = 0u;
	uint32_t fluidBrickDimY = 0u;
	uint32_t fluidBrickDimZ = 0u;
	bool enableFluidFeedback = false;

	// Optional AeroVortexField coupling overrides (defaults to internally uploaded aero buffers)
	id<MTLBuffer> externalAeroVortices = nil;
	uint32_t externalAeroVortexCount = 0u;
	id<MTLBuffer> externalAeroShockwaves = nil;
	uint32_t externalAeroShockwaveCount = 0u;

	// Optional Metal Hardware RT collision scene (TLAS + referenced BLAS array + triangle normals)
	id<MTLAccelerationStructure> rtScene = nil;
	NSArray<id<MTLAccelerationStructure>>* rtReferencedBlas = nil;
	id<MTLBuffer> rtTriSurfaces = nil;
	uint32_t rtTriangleCount = 0u;

	// Optional Frontier Particle Physics runtime overrides (0 / false -> use config defaults)
	bool useCustomSpatialBounds = false;
	simd_float3 spatialHashOriginM = { -16.0f, -16.0f, -4.0f };
	float spatialHashCellSizeM = 0.0f;
	bool forceRebuildSpatialHash = false;

	bool demFloorEnabled = false;
	float demFloorZ = 0.0f;
	float demFloorFriction = 0.65f;
	float demFloorRestitution = 0.15f;
	uint32_t demSubstepsOverride = 0u;

	bool pbfBoxXYEnabled = false;
	simd_float4 pbfBoxMinMaxXY = { -1.0f, -1.0f, 1.0f, 1.0f }; // (minX, minY, maxX, maxY)
	uint32_t pbfIterationsOverride = 0u;

	float ambientTempKOverride = 0.0f;
	float ambientRelHumidityOverride = -1.0f;
	bool clearSurfaceDepositsBeforeStep = false;

	// Optional external PhysicalFieldBus::SurfaceDepositAndLiquidPort GPU ring override
	id<MTLBuffer> externalDepositRing = nil;
	id<MTLBuffer> externalDepositHeaderBuf = nil;
	id<MTLBuffer> externalDepositContactsBuf = nil;
	uint32_t externalDepositCapacity = 0u;
};

// ============================================================================
// CoupledOitGpuVfxPipeline: Zero-Cap Frontier GPU VFX Host Controller
// ============================================================================
class CoupledOitGpuVfxPipeline {
	static constexpr uint32_t kMaxInFlightFrames = 3u;

public:
	CoupledOitGpuVfxPipeline() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const CoupledOitGpuVfxConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil || cfg.defaultMaxParticles == 0u ) {
			setError( errorOut,
					  "CoupledOitGpuVfxPipeline requires valid Metal device, library, and particle capacity" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		pingPong_ = 0u;
		moduleCount_ = 1u;
		aeroVortexCount_ = 0u;
		aeroShockwaveCount_ = 0u;
		specializedStepPsos_.clear();

		// Release any prior opt-in physics resources so disabled features hold strictly 0 B.
		psoHashClear_ = nil;
		psoHashCount_ = nil;
		psoHashScanBlocks_ = nil;
		psoHashScanTop_ = nil;
		psoHashScanFinalize_ = nil;
		psoHashScatter_ = nil;
		psoDemContact_ = nil;
		psoDemApply_ = nil;
		psoPbfPredict_ = nil;
		psoPbfDensityLambda_ = nil;
		psoPbfDeltaPos_ = nil;
		psoPbfApplyDelta_ = nil;
		psoPbfUpdateVel_ = nil;
		psoPbfXsph_ = nil;
		psoWeberMatch_ = nil;
		psoWeberApply_ = nil;
		physModulesBuf_ = nil;
		physStatsBuf_ = nil;
		thermoBuf_ = nil;
		orientBuf_ = nil;
		cellCountsBuf_ = nil;
		cellOffsetsBuf_ = nil;
		cellStartBuf_ = nil;
		cellEndBuf_ = nil;
		blockSumsBuf_ = nil;
		particleMortonBuf_ = nil;
		particleBucketOffBuf_ = nil;
		sortedSlotsBuf_ = nil;
		sortedMortonKeysBuf_ = nil;
		demOmegaBuf_ = nil;
		demVelOutBuf_ = nil;
		demOmegaOutBuf_ = nil;
		pbfOldPosBuf_ = nil;
		pbfLambdaDensityBuf_ = nil;
		pbfDeltaPosBuf_ = nil;
		pbfVelScratchBuf_ = nil;
		coalesceClaimBuf_ = nil;
		coalescePartnerBuf_ = nil;
		depositRingBuf_ = nil;
		depositHdrBuf_ = nil;
		depositContactsBuf_ = nil;

		// Build non-specialized compute pipelines
		if ( !buildComputePipeline( @"frontierVfxInitFreeListKernel", nil, psoInitFreeList_, errorOut ) ||
			 !buildComputePipeline( @"frontierVfxPrepStepKernel", nil, psoPrepStep_, errorOut ) ||
			 !buildComputePipeline( @"frontierVfxReclaimDeadKernel", nil, psoReclaimDead_, errorOut ) ||
			 !buildComputePipeline( @"frontierVfxEmitKernel", nil, psoEmit_, errorOut ) ||
			 !buildComputePipeline( @"frontierVfxDomResolveKernel", nil, psoDomResolve_, errorOut ) ||
			 !buildComputePipeline( @"frontierVfxWboitCompositeKernel", nil, psoWboitComposite_, errorOut ) ) {
			return false;
		}

		// Build DOM & WBOIT render pipelines
		if ( !buildRenderPipelines( errorOut ) ) {
			return false;
		}

		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		const MTLResourceOptions shared = MTLResourceStorageModeShared;

		// Single ultra-compact 32 B/particle pool (262,144 particles = 8.0 MiB!)
		particlesBuf_ =
			[device_ newBufferWithLength:size_t( cfg_.defaultMaxParticles ) * sizeof( FrontierVfxParticle )
								 options:priv];

		// Lock-free SIMD compaction & free-list index buffers
		const size_t idxBytes = size_t( cfg_.defaultMaxParticles ) * sizeof( uint32_t );
		aliveIndicesBufs_[0] = [device_ newBufferWithLength:idxBytes options:priv];
		aliveIndicesBufs_[1] = [device_ newBufferWithLength:idxBytes options:priv];
		freeListBuf_ = [device_ newBufferWithLength:idxBytes options:priv];
		deadScratchBuf_ = [device_ newBufferWithLength:idxBytes options:priv];

		freeListHdrBuf_ = [device_ newBufferWithLength:sizeof( FrontierFreeListHeader ) options:shared];
		dispatchBlockBuf_ = [device_ newBufferWithLength:sizeof( FrontierStepDispatchBlock ) options:shared];
		drawArgsBufs_[0] =
			[device_ newBufferWithLength:sizeof( FrontierDrawIndexedIndirectArgs ) options:shared];
		drawArgsBufs_[1] =
			[device_ newBufferWithLength:sizeof( FrontierDrawIndexedIndirectArgs ) options:shared];
		statsBuf_ = [device_ newBufferWithLength:sizeof( FrontierSimStats ) options:shared];

		modulesBuf_ =
			[device_ newBufferWithLength:size_t( cfg_.maxModuleProfiles ) * sizeof( FrontierModuleDescriptor )
								 options:shared];
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			emittersBufs_[s] =
				[device_ newBufferWithLength:size_t( cfg_.maxEmitters ) * sizeof( FrontierVfxEmitter )
									 options:shared];
		}
		emitterCompletionEvent_ = [device_ newSharedEvent];
		if ( emitterCompletionEvent_ != nil ) {
			emitterCompletionEvent_.signaledValue = 0ull;
		}
		nextEmitterTicket_ = 0ull;
		nextEmitterSlot_ = 0u;
		emitterSlotReadyTicket_.fill( 0ull );
		emitterSlotCmdPtr_.fill( nullptr );
		aeroVorticesBuf_ =
			[device_ newBufferWithLength:size_t( cfg_.maxAeroVortices ) * sizeof( FrontierAeroVortex )
								 options:shared];
		aeroShockwavesBuf_ =
			[device_ newBufferWithLength:size_t( cfg_.maxAeroShockwaves ) * sizeof( FrontierAeroShockwave )
								 options:shared];
		fluidFeedbackBuf_ = [device_
			newBufferWithLength:size_t( cfg_.maxFluidFeedbackBricks ) * sizeof( FrontierFluidFeedbackBrick )
						options:shared];

		const std::array<uint16_t, 6> quadIndices = { 0u, 1u, 2u, 0u, 2u, 3u };
		quadIndexBuf_ =
			[device_ newBufferWithBytes:quadIndices.data() length:sizeof( quadIndices ) options:shared];
		dummyZeroBuf_ = [device_ newBufferWithLength:256u options:shared];
		if ( dummyZeroBuf_ != nil ) {
			std::memset( dummyZeroBuf_.contents, 0, 256u );
		}

		// WBOIT Render Targets: RGBA16F accum (scale-invariant 1/64 normalized weight prevents FP16
		// overflow up to 320+ dense HDR layers while halving VRAM) + R8Unorm revealage
		MTLTextureDescriptor* accumDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.wboitWidth
															  height:cfg_.wboitHeight
														   mipmapped:NO];
		accumDesc.storageMode = MTLStorageModePrivate;
		accumDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		wboitAccumTex_ = [device_ newTextureWithDescriptor:accumDesc];

		MTLTextureDescriptor* revealDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
															   width:cfg_.wboitWidth
															  height:cfg_.wboitHeight
														   mipmapped:NO];
		revealDesc.storageMode = MTLStorageModePrivate;
		revealDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		wboitRevealTex_ = [device_ newTextureWithDescriptor:revealDesc];

		// 4-Layer Deep Opacity Map Targets: Depth32F front-depth + RGBA16F 4-layer transmittance
		MTLTextureDescriptor* domDepthDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
															   width:cfg_.domResolution
															  height:cfg_.domResolution
														   mipmapped:NO];
		domDepthDesc.storageMode = MTLStorageModePrivate;
		domDepthDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		domDepthTex_ = [device_ newTextureWithDescriptor:domDepthDesc];

		MTLTextureDescriptor* domTransDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.domResolution
															  height:cfg_.domResolution
														   mipmapped:NO];
		domTransDesc.storageMode = MTLStorageModePrivate;
		domTransDesc.usage =
			MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		domTransmittanceTex_ = [device_ newTextureWithDescriptor:domTransDesc];

		// Safe 1x1 fallback DOM textures bound when enableDom == false so WBOIT never binds uninitialized VRAM
		MTLTextureDescriptor* dummyDomDepthDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
															   width:1u
															  height:1u
														   mipmapped:NO];
		dummyDomDepthDesc.storageMode = MTLStorageModePrivate;
		dummyDomDepthDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		dummyDomDepthTex_ = [device_ newTextureWithDescriptor:dummyDomDepthDesc];
		dummyDomDepthCleared_ = false;

		MTLTextureDescriptor* dummyDomTransDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:1u
															  height:1u
														   mipmapped:NO];
		dummyDomTransDesc.storageMode = MTLStorageModeShared;
		dummyDomTransDesc.usage = MTLTextureUsageShaderRead;
		dummyDomTransTex_ = [device_ newTextureWithDescriptor:dummyDomTransDesc];
		if ( dummyDomTransTex_ != nil ) {
			const uint16_t oneH = detail::floatToHalfBits( 1.0f );
			const std::array<uint16_t, 4> ones = { oneH, oneH, oneH, oneH };
			[dummyDomTransTex_ replaceRegion:MTLRegionMake2D( 0, 0, 1, 1 )
								 mipmapLevel:0
								   withBytes:ones.data()
								 bytesPerRow:sizeof( ones )];
		}

		if ( !particlesBuf_ || !aliveIndicesBufs_[0] || !aliveIndicesBufs_[1] || !freeListBuf_ ||
			 !deadScratchBuf_ || !freeListHdrBuf_ || !dispatchBlockBuf_ || !drawArgsBufs_[0] ||
			 !drawArgsBufs_[1] || !statsBuf_ || !modulesBuf_ || !emittersBufs_[0] || !emittersBufs_[1] ||
			 !emittersBufs_[2] || !emitterCompletionEvent_ || !aeroVorticesBuf_ || !aeroShockwavesBuf_ ||
			 !fluidFeedbackBuf_ || !quadIndexBuf_ || !dummyZeroBuf_ || !wboitAccumTex_ || !wboitRevealTex_ ||
			 !domDepthTex_ || !domTransmittanceTex_ || !dummyDomDepthTex_ || !dummyDomTransTex_ ) {
			setError( errorOut, "Failed allocating CoupledOitGpuVfx Metal buffers or textures" );
			return false;
		}

		// Populate module slot 0 with default smoke profile so module lookup is always valid.
		const FrontierModuleDescriptor defaultMod = makeDefaultSmokeModule();
		std::memcpy( modulesBuf_.contents, &defaultMod, sizeof( defaultMod ) );

		// Strictly opt-in allocation for the 6 Frontier Particle Physics Upgrades (0 B when disabled!).
		if ( cfg_.hasAnyFrontierPhysicsUpgrade() ) {
			physModulesBuf_ = [device_
				newBufferWithLength:size_t( cfg_.maxModuleProfiles ) * sizeof( FrontierPhysicsModuleDescriptor )
							options:shared];
			physStatsBuf_ = [device_ newBufferWithLength:sizeof( FrontierPhysicsStats ) options:shared];
			if ( !physModulesBuf_ || !physStatsBuf_ ) {
				setError( errorOut, "Failed allocating opt-in Frontier physics descriptor/stats buffers" );
				return false;
			}
			const FrontierPhysicsModuleDescriptor defPhys = makeDefaultPhysicsModule( cfg_ );
			auto* pmDst = static_cast<FrontierPhysicsModuleDescriptor*>( physModulesBuf_.contents );
			for ( uint32_t i = 0u; i < cfg_.maxModuleProfiles; ++i ) {
				pmDst[i] = defPhys;
			}
			std::memset( physStatsBuf_.contents, 0, sizeof( FrontierPhysicsStats ) );
		}

		if ( cfg_.enableThermoSideband ) {
			thermoBuf_ =
				[device_ newBufferWithLength:size_t( cfg_.defaultMaxParticles ) * sizeof( VfxParticleThermo8 )
									 options:priv];
			if ( !thermoBuf_ ) {
				setError( errorOut, "Failed allocating opt-in 8-byte VfxParticleThermo8 sideband buffer" );
				return false;
			}
		}

		if ( cfg_.enableOrientSideband ) {
			orientBuf_ =
				[device_ newBufferWithLength:size_t( cfg_.defaultMaxParticles ) * sizeof( VfxParticleOrient16 )
									 options:priv];
			if ( !orientBuf_ ) {
				setError( errorOut, "Failed allocating opt-in 16-byte VfxParticleOrient16 sideband buffer" );
				return false;
			}
		}

		if ( cfg_.needsSpatialHash() ) {
			if ( !buildComputePipeline( @"frontierVfxHashClearKernel", nil, psoHashClear_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxHashCountKernel", nil, psoHashCount_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxHashScanBlocksKernel", nil, psoHashScanBlocks_,
										errorOut ) ||
				 !buildComputePipeline( @"frontierVfxHashScanTopKernel", nil, psoHashScanTop_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxHashScanFinalizeKernel", nil, psoHashScanFinalize_,
										errorOut ) ||
				 !buildComputePipeline( @"frontierVfxHashScatterKernel", nil, psoHashScatter_, errorOut ) ) {
				return false;
			}
			const uint32_t tablePow2 = std::bit_ceil( std::clamp( cfg_.spatialHashTableSize, 256u, 1048576u ) );
			const size_t tableBytes = size_t( tablePow2 ) * sizeof( uint32_t );
			const uint32_t numBlocks = ( tablePow2 + 255u ) / 256u;
			cellCountsBuf_ = [device_ newBufferWithLength:tableBytes options:priv];
			cellOffsetsBuf_ = [device_ newBufferWithLength:tableBytes options:priv];
			cellStartBuf_ = [device_ newBufferWithLength:tableBytes options:priv];
			cellEndBuf_ = [device_ newBufferWithLength:tableBytes options:priv];
			blockSumsBuf_ =
				[device_ newBufferWithLength:size_t( std::max( numBlocks, 1u ) ) * sizeof( uint32_t )
									 options:priv];
			particleMortonBuf_ = [device_ newBufferWithLength:idxBytes options:priv];
			particleBucketOffBuf_ = [device_ newBufferWithLength:idxBytes options:priv];
			sortedSlotsBuf_ = [device_ newBufferWithLength:idxBytes options:priv];
			sortedMortonKeysBuf_ = [device_ newBufferWithLength:idxBytes options:priv];
			if ( !cellCountsBuf_ || !cellOffsetsBuf_ || !cellStartBuf_ || !cellEndBuf_ || !blockSumsBuf_ ||
				 !particleMortonBuf_ || !particleBucketOffBuf_ || !sortedSlotsBuf_ || !sortedMortonKeysBuf_ ) {
				setError( errorOut, "Failed allocating opt-in 30-bit Morton spatial hash GPU buffers" );
				return false;
			}
		}

		if ( cfg_.enableDemGranular ) {
			if ( !buildComputePipeline( @"frontierVfxDemContactKernel", nil, psoDemContact_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxDemApplyKernel", nil, psoDemApply_, errorOut ) ) {
				return false;
			}
			const size_t vec4Bytes = size_t( cfg_.defaultMaxParticles ) * sizeof( simd_float4 );
			demVelOutBuf_ = [device_ newBufferWithLength:vec4Bytes options:priv];
			demOmegaOutBuf_ = [device_ newBufferWithLength:vec4Bytes options:priv];
			if ( !cfg_.enableOrientSideband ) {
				demOmegaBuf_ =
					[device_ newBufferWithLength:size_t( cfg_.defaultMaxParticles ) * 8u options:priv];
			}
			if ( !demVelOutBuf_ || !demOmegaOutBuf_ || ( !cfg_.enableOrientSideband && !demOmegaBuf_ ) ) {
				setError( errorOut, "Failed allocating opt-in DEM granular solver buffers" );
				return false;
			}
		}

		if ( cfg_.enablePbfMicroFluid ) {
			if ( !buildComputePipeline( @"frontierVfxPbfPredictKernel", nil, psoPbfPredict_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxPbfDensityLambdaKernel", nil, psoPbfDensityLambda_,
										errorOut ) ||
				 !buildComputePipeline( @"frontierVfxPbfDeltaPosKernel", nil, psoPbfDeltaPos_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxPbfApplyDeltaKernel", nil, psoPbfApplyDelta_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxPbfUpdateVelKernel", nil, psoPbfUpdateVel_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxPbfXsphKernel", nil, psoPbfXsph_, errorOut ) ) {
				return false;
			}
			const size_t vec4Bytes = size_t( cfg_.defaultMaxParticles ) * sizeof( simd_float4 );
			const size_t vec2Bytes = size_t( cfg_.defaultMaxParticles ) * sizeof( simd_float2 );
			pbfOldPosBuf_ = [device_ newBufferWithLength:vec4Bytes options:priv];
			pbfLambdaDensityBuf_ = [device_ newBufferWithLength:vec2Bytes options:priv];
			pbfDeltaPosBuf_ = [device_ newBufferWithLength:vec4Bytes options:priv];
			pbfVelScratchBuf_ = [device_ newBufferWithLength:vec4Bytes options:priv];
			if ( !pbfOldPosBuf_ || !pbfLambdaDensityBuf_ || !pbfDeltaPosBuf_ || !pbfVelScratchBuf_ ) {
				setError( errorOut, "Failed allocating opt-in PBF micro-fluid solver buffers" );
				return false;
			}
		}

		if ( cfg_.enableWeberBreakup ) {
			if ( !buildComputePipeline( @"frontierVfxWeberMatchKernel", nil, psoWeberMatch_, errorOut ) ||
				 !buildComputePipeline( @"frontierVfxWeberApplyKernel", nil, psoWeberApply_, errorOut ) ) {
				return false;
			}
			coalesceClaimBuf_ = [device_ newBufferWithLength:idxBytes options:priv];
			coalescePartnerBuf_ = [device_ newBufferWithLength:idxBytes options:priv];
			if ( !coalesceClaimBuf_ || !coalescePartnerBuf_ ) {
				setError( errorOut, "Failed allocating opt-in Weber coalescence buffers" );
				return false;
			}
		}

		if ( cfg_.enableSurfaceDepositHandoff ) {
			const uint32_t depCap = std::max( cfg_.surfaceDepositRingCapacity, 64u );
			depositRingBuf_ = [device_ newBufferWithLength:size_t( depCap ) * sizeof( SurfaceDepositEventGpu )
												   options:shared];
			depositHdrBuf_ = [device_ newBufferWithLength:sizeof( FrontierDepositRingHeader ) options:shared];
			depositContactsBuf_ =
				[device_ newBufferWithLength:size_t( depCap ) * sizeof( FrontierSurfaceDepositContactGpu )
									 options:shared];
			if ( !depositRingBuf_ || !depositHdrBuf_ || !depositContactsBuf_ ) {
				setError( errorOut, "Failed allocating opt-in SurfaceDepositEventGpu ring buffers" );
				return false;
			}
			clearSurfaceDeposits();
		}

		// Prewarm baseline specialized stage mask (Gravity + Drag).
		if ( !prewarmStageMask( kFrontierModGravity | kFrontierModDrag, errorOut ) ) {
			return false;
		}
		return true;
	}

	bool prewarmStageMask( uint32_t stageMask, std::string* errorOut = nullptr ) {
		const uint32_t masked = stageMask & kFrontierModAll;
		return getOrBuildStepPipeline( masked, errorOut ) != nil;
	}

	void encodeReset( id<MTLCommandBuffer> cmd ) {
		pingPong_ = 0u;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"FrontierVfx.InitFreeList";
		const uint32_t cap = cfg_.defaultMaxParticles;
		[enc setComputePipelineState:psoInitFreeList_];
		[enc setBytes:&cap length:sizeof( cap ) atIndex:0];
		[enc setBuffer:freeListBuf_ offset:0 atIndex:1];
		[enc setBuffer:freeListHdrBuf_ offset:0 atIndex:2];
		[enc setBuffer:drawArgsBufs_[0] offset:0 atIndex:3];
		[enc setBuffer:drawArgsBufs_[1] offset:0 atIndex:4];
		[enc setBuffer:statsBuf_ offset:0 atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( ( cap + 255u ) / 256u, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];

		// Clear DOM targets so private VRAM is initialized to full transmittance (depth=1, T=1)
		clearDomTexture( cmd, domDepthTex_, domTransmittanceTex_ );
		clearDomDepthOnly( cmd, dummyDomDepthTex_ );
		dummyDomDepthCleared_ = true;

		if ( physStatsBuf_ != nil ) {
			std::memset( physStatsBuf_.contents, 0, sizeof( FrontierPhysicsStats ) );
		}
		if ( depositHdrBuf_ != nil ) {
			clearSurfaceDeposits();
		}
		if ( demOmegaBuf_ != nil || coalesceClaimBuf_ != nil ) {
			id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
			if ( demOmegaBuf_ != nil ) {
				[blit fillBuffer:demOmegaBuf_ range:NSMakeRange( 0u, demOmegaBuf_.length ) value:0];
			}
			if ( coalesceClaimBuf_ != nil ) {
				[blit fillBuffer:coalesceClaimBuf_ range:NSMakeRange( 0u, coalesceClaimBuf_.length ) value:0];
			}
			[blit endEncoding];
		}
	}

	[[nodiscard]] FrontierStepInputs makeDefaultStepInputs() const noexcept {
		FrontierStepInputs in{};
		in.dtS = cfg_.defaultDtS;
		return in;
	}

	void reset( id<MTLCommandQueue> queue ) {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		encodeReset( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	void clearFluidFeedback() noexcept {
		if ( fluidFeedbackBuf_ != nil ) {
			std::memset( fluidFeedbackBuf_.contents, 0,
						 size_t( cfg_.maxFluidFeedbackBricks ) * sizeof( FrontierFluidFeedbackBrick ) );
		}
	}

	uint32_t uploadModules( std::span<const FrontierModuleDescriptor> mods ) noexcept {
		const uint32_t cnt = static_cast<uint32_t>( std::min<size_t>( mods.size(), cfg_.maxModuleProfiles ) );
		if ( cnt > 0u && modulesBuf_ != nil ) {
			std::memcpy( modulesBuf_.contents, mods.data(), cnt * sizeof( FrontierModuleDescriptor ) );
			moduleCount_ = cnt;
		}
		return cnt;
	}

	uint32_t uploadPhysicsModules( std::span<const FrontierPhysicsModuleDescriptor> mods ) noexcept {
		const uint32_t cnt = static_cast<uint32_t>( std::min<size_t>( mods.size(), cfg_.maxModuleProfiles ) );
		if ( cnt > 0u && physModulesBuf_ != nil ) {
			std::memcpy( physModulesBuf_.contents, mods.data(),
						 cnt * sizeof( FrontierPhysicsModuleDescriptor ) );
		}
		return cnt;
	}

	void clearSurfaceDeposits() noexcept {
		if ( depositHdrBuf_ != nil ) {
			FrontierDepositRingHeader hdr{};
			hdr.count = 0u;
			hdr.overflow = 0u;
			hdr.capacity = cfg_.surfaceDepositRingCapacity;
			hdr.pad0 = 0u;
			std::memcpy( depositHdrBuf_.contents, &hdr, sizeof( hdr ) );
		}
	}

	bool uploadExplicitThermoSideband( id<MTLCommandQueue> queue,
									   std::span<const VfxParticleThermo8> srcThermo ) {
		if ( thermoBuf_ == nil || queue == nil || srcThermo.empty() ) {
			return false;
		}
		const uint32_t count =
			static_cast<uint32_t>( std::min<size_t>( srcThermo.size(), cfg_.defaultMaxParticles ) );
		id<MTLBuffer> stage = [device_ newBufferWithBytes:srcThermo.data()
												   length:size_t( count ) * sizeof( VfxParticleThermo8 )
												  options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromBuffer:stage
				 sourceOffset:0u
					 toBuffer:thermoBuf_
			destinationOffset:0u
						 size:size_t( count ) * sizeof( VfxParticleThermo8 )];
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		return cmd.status == MTLCommandBufferStatusCompleted;
	}

	bool uploadExplicitOrientSideband( id<MTLCommandQueue> queue,
									   std::span<const VfxParticleOrient16> srcOrient ) {
		if ( orientBuf_ == nil || queue == nil || srcOrient.empty() ) {
			return false;
		}
		const uint32_t count =
			static_cast<uint32_t>( std::min<size_t>( srcOrient.size(), cfg_.defaultMaxParticles ) );
		id<MTLBuffer> stage = [device_ newBufferWithBytes:srcOrient.data()
												   length:size_t( count ) * sizeof( VfxParticleOrient16 )
												  options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromBuffer:stage
				 sourceOffset:0u
					 toBuffer:orientBuf_
			destinationOffset:0u
						 size:size_t( count ) * sizeof( VfxParticleOrient16 )];
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		return cmd.status == MTLCommandBufferStatusCompleted;
	}

	void uploadAeroField( std::span<const FrontierAeroVortex> vortices,
						  std::span<const FrontierAeroShockwave> shockwaves ) noexcept {
		aeroVortexCount_ = static_cast<uint32_t>( std::min<size_t>( vortices.size(), cfg_.maxAeroVortices ) );
		if ( aeroVortexCount_ > 0u && aeroVorticesBuf_ != nil ) {
			std::memcpy( aeroVorticesBuf_.contents, vortices.data(),
						 aeroVortexCount_ * sizeof( FrontierAeroVortex ) );
		}
		aeroShockwaveCount_ =
			static_cast<uint32_t>( std::min<size_t>( shockwaves.size(), cfg_.maxAeroShockwaves ) );
		if ( aeroShockwaveCount_ > 0u && aeroShockwavesBuf_ != nil ) {
			std::memcpy( aeroShockwavesBuf_.contents, shockwaves.data(),
						 aeroShockwaveCount_ * sizeof( FrontierAeroShockwave ) );
		}
	}

	// Uploads an exact deterministic particle array (preserves particle draw order for OIT proofs).
	bool uploadExplicitParticles( id<MTLCommandQueue> queue,
								  std::span<const FrontierVfxParticle> srcParticles ) {
		const uint32_t count =
			static_cast<uint32_t>( std::min<size_t>( srcParticles.size(), cfg_.defaultMaxParticles ) );
		const uint32_t cap = cfg_.defaultMaxParticles;
		pingPong_ = 0u;

		id<MTLBuffer> stageParts =
			( count > 0u ) ? [device_ newBufferWithBytes:srcParticles.data()
												  length:size_t( count ) * sizeof( FrontierVfxParticle )
												 options:MTLResourceStorageModeShared]
						   : nil;

		std::vector<uint32_t> aliveCpu( count );
		for ( uint32_t i = 0u; i < count; ++i ) {
			aliveCpu[i] = i;
		}
		id<MTLBuffer> stageAlive = ( count > 0u )
									   ? [device_ newBufferWithBytes:aliveCpu.data()
															  length:size_t( count ) * sizeof( uint32_t )
															 options:MTLResourceStorageModeShared]
									   : nil;

		const uint32_t freeCnt = cap - count;
		std::vector<uint32_t> freeCpu( std::max( freeCnt, 1u ), 0u );
		for ( uint32_t i = 0u; i < freeCnt; ++i ) {
			freeCpu[i] = count + i;
		}
		id<MTLBuffer> stageFree =
			[device_ newBufferWithBytes:freeCpu.data()
								 length:size_t( std::max( freeCnt, 1u ) ) * sizeof( uint32_t )
								options:MTLResourceStorageModeShared];

		FrontierFreeListHeader hdr{};
		hdr.freeCount = static_cast<int32_t>( freeCnt );
		hdr.deadCount = 0u;
		std::memcpy( freeListHdrBuf_.contents, &hdr, sizeof( hdr ) );

		FrontierDrawIndexedIndirectArgs argsA{ 6u, count, 0u, 0, 0u };
		FrontierDrawIndexedIndirectArgs argsB{ 6u, 0u, 0u, 0, 0u };
		std::memcpy( drawArgsBufs_[0].contents, &argsA, sizeof( argsA ) );
		std::memcpy( drawArgsBufs_[1].contents, &argsB, sizeof( argsB ) );

		FrontierSimStats zeroStats{};
		zeroStats.aliveCount = count;
		std::memcpy( statsBuf_.contents, &zeroStats, sizeof( zeroStats ) );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( count > 0u ) {
			[blit copyFromBuffer:stageParts
					 sourceOffset:0u
						 toBuffer:particlesBuf_
				destinationOffset:0u
							 size:size_t( count ) * sizeof( FrontierVfxParticle )];
			[blit copyFromBuffer:stageAlive
					 sourceOffset:0u
						 toBuffer:aliveIndicesBufs_[0]
				destinationOffset:0u
							 size:size_t( count ) * sizeof( uint32_t )];
		}
		if ( freeCnt > 0u ) {
			[blit copyFromBuffer:stageFree
					 sourceOffset:0u
						 toBuffer:freeListBuf_
				destinationOffset:0u
							 size:size_t( freeCnt ) * sizeof( uint32_t )];
		}
		if ( demOmegaBuf_ != nil ) {
			[blit fillBuffer:demOmegaBuf_ range:NSMakeRange( 0u, demOmegaBuf_.length ) value:0];
		}
		if ( coalesceClaimBuf_ != nil ) {
			[blit fillBuffer:coalesceClaimBuf_ range:NSMakeRange( 0u, coalesceClaimBuf_.length ) value:0];
		}
		if ( physStatsBuf_ != nil ) {
			std::memset( physStatsBuf_.contents, 0, sizeof( FrontierPhysicsStats ) );
		}
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		return cmd.status == MTLCommandBufferStatusCompleted;
	}

	// Encodes 100% GPU-driven Reclaim + Emit + Optional Morton Hash / DEM / PBF / Weber +
	// Specialized Coupled Sim + Hardware RT + SurfaceDeposit + SIMD Compaction.
	void encodeStep( id<MTLCommandBuffer> cmd, const FrontierStepInputs& in ) {
		const uint32_t eCount =
			static_cast<uint32_t>( std::min<size_t>( in.emitters.size(), cfg_.maxEmitters ) );
		uint32_t totalEmit = 0u;
		for ( uint32_t i = 0u; i < eCount; ++i ) {
			totalEmit += in.emitters[i].spawnCount;
		}
		id<MTLBuffer> activeEmittersBuf = nil;
		uint32_t emitterSlot = 0u;
		bool usedEmitterRingSlot = false;
		if ( totalEmit > 0u ) {
			if ( acquireEmitterRingSlot( cmd, emitterSlot ) ) {
				activeEmittersBuf = emittersBufs_[emitterSlot];
				usedEmitterRingSlot = true;
			} else {
				activeEmittersBuf = [device_ newBufferWithLength:size_t( eCount ) * sizeof( FrontierVfxEmitter )
														 options:MTLResourceStorageModeShared];
			}
			if ( activeEmittersBuf != nil ) {
				auto* dstEm = static_cast<FrontierVfxEmitter*>( activeEmittersBuf.contents );
				uint32_t runningOffset = 0u;
				for ( uint32_t i = 0u; i < eCount; ++i ) {
					FrontierVfxEmitter e = in.emitters[i];
					e.baseOffset = runningOffset;
					runningOffset += e.spawnCount;
					dstEm[i] = e;
				}
			} else {
				totalEmit = 0u;
			}
		}

		// Automatically mask off stages whose opt-in backing resources are disabled or unbound.
		uint32_t effectiveMask = in.activeStageMask & kFrontierModAll;
		const bool hasRt = ( ( effectiveMask & kFrontierModRtCollision ) != 0u ) && ( in.rtScene != nil ) &&
						   ( in.rtTriSurfaces != nil ) && ( in.rtTriangleCount > 0u );
		if ( !hasRt ) {
			effectiveMask &= ~( kFrontierModRtCollision | kFrontierModSubEmitterOnImpact );
		}
		const bool hasFluid = ( ( effectiveMask & kFrontierModFluidVdbCoupling ) != 0u ) &&
							  ( in.fluidBrickTable != nil ) && ( in.fluidVelDivPool != nil ) &&
							  ( in.fluidBrickDimX > 0u ) && ( in.fluidBrickDimY > 0u ) &&
							  ( in.fluidBrickDimZ > 0u );
		if ( !hasFluid ) {
			effectiveMask &= ~kFrontierModFluidVdbCoupling;
		}
		const bool hasSpatialHash = ( cellStartBuf_ != nil ) && ( sortedSlotsBuf_ != nil );
		const bool hasDem = ( ( effectiveMask & kFrontierModDemGranular ) != 0u ) && hasSpatialHash &&
							( psoDemContact_ != nil ) && ( demVelOutBuf_ != nil );
		if ( !hasDem ) {
			effectiveMask &= ~kFrontierModDemGranular;
		}
		const bool hasPbf = ( ( effectiveMask & kFrontierModPbfMicroFluid ) != 0u ) && hasSpatialHash &&
							( psoPbfPredict_ != nil ) && ( pbfLambdaDensityBuf_ != nil );
		if ( !hasPbf ) {
			effectiveMask &= ~kFrontierModPbfMicroFluid;
		}
		const bool hasThermo = ( ( effectiveMask & kFrontierModThermoPhase ) != 0u ) && ( thermoBuf_ != nil );
		if ( !hasThermo ) {
			effectiveMask &= ~kFrontierModThermoPhase;
		}
		const bool hasOrient = ( ( effectiveMask & kFrontierModOrientFlutter ) != 0u ) && ( orientBuf_ != nil );
		if ( !hasOrient ) {
			effectiveMask &= ~kFrontierModOrientFlutter;
		}
		const bool hasWeber =
			( ( effectiveMask & kFrontierModWeberBreakup ) != 0u ) && ( cfg_.enableWeberBreakup );
		if ( !hasWeber ) {
			effectiveMask &= ~kFrontierModWeberBreakup;
		}
		const bool hasWeberCoalesce = hasWeber && hasSpatialHash && ( psoWeberMatch_ != nil ) &&
									  ( coalesceClaimBuf_ != nil ) && ( coalescePartnerBuf_ != nil );

		id<MTLBuffer> activeDepRing =
			( in.externalDepositRing != nil ) ? in.externalDepositRing : depositRingBuf_;
		id<MTLBuffer> activeDepHdr =
			( in.externalDepositHeaderBuf != nil ) ? in.externalDepositHeaderBuf : depositHdrBuf_;
		id<MTLBuffer> activeDepContacts =
			( in.externalDepositContactsBuf != nil ) ? in.externalDepositContactsBuf : depositContactsBuf_;
		const uint32_t activeDepCap =
			( in.externalDepositRing != nil ) ? in.externalDepositCapacity : cfg_.surfaceDepositRingCapacity;
		const bool hasDeposit = ( ( effectiveMask & kFrontierModSurfaceDeposit ) != 0u ) &&
								( activeDepRing != nil ) && ( activeDepHdr != nil ) && ( activeDepCap > 0u );
		if ( !hasDeposit ) {
			effectiveMask &= ~kFrontierModSurfaceDeposit;
		}

		id<MTLComputePipelineState> stepPso = getOrBuildStepPipeline( effectiveMask, nullptr );
		if ( stepPso == nil ) {
			return;
		}

		id<MTLBuffer> vBuf = ( in.externalAeroVortices != nil ) ? in.externalAeroVortices : aeroVorticesBuf_;
		const uint32_t vCnt =
			( in.externalAeroVortices != nil ) ? in.externalAeroVortexCount : aeroVortexCount_;
		id<MTLBuffer> sBuf =
			( in.externalAeroShockwaves != nil ) ? in.externalAeroShockwaves : aeroShockwavesBuf_;
		const uint32_t sCnt =
			( in.externalAeroShockwaves != nil ) ? in.externalAeroShockwaveCount : aeroShockwaveCount_;

		FrontierSimUniforms u{};
		const float requestedDt = ( in.dtS < 0.0f ) ? cfg_.defaultDtS : in.dtS;
		const float clampedDt = std::clamp( requestedDt, 0.0f, cfg_.maxDtS );
		u.timeAndRtParams =
			simd_make_float4( clampedDt, in.simTimeS, cfg_.rtContactOffsetM, cfg_.rtSubEmitMinImpactSpeedMps );
		const float vdx = std::max( in.fluidVoxelDxM, 1e-4f );
		u.fluidOriginAndDxM = simd_make_float4( in.fluidOriginM, vdx );
		u.aeroEnvParams = simd_make_float4( cfg_.airDensityKgM3, cfg_.speedOfSoundMps,
											cfg_.fluidFeedbackFixedScale, 1.0f / vdx );
		u.ambientWindAndCurlT = simd_make_float4( in.ambientWindMps, in.curlTimeOffset );

		u.maxParticles = cfg_.defaultMaxParticles;
		u.emitTotalCount = totalEmit;
		u.emitterCount = eCount;
		u.moduleCount = moduleCount_;
		u.fluidBrickDimX = hasFluid ? in.fluidBrickDimX : 0u;
		u.fluidBrickDimY = hasFluid ? in.fluidBrickDimY : 0u;
		u.fluidBrickDimZ = hasFluid ? in.fluidBrickDimZ : 0u;
		u.fluidMaxFeedbackBricks = cfg_.maxFluidFeedbackBricks;
		u.aeroVortexCount = vCnt;
		u.aeroShockwaveCount = sCnt;
		u.rtTriangleCount = hasRt ? in.rtTriangleCount : 0u;
		u.rtMaxSubBounces = cfg_.rtMaxSubBounces;
		u.frameIndex = in.frameIndex;
		u.activeStageMask = effectiveMask;
		u.hasFluidFeedback = ( hasFluid && in.enableFluidFeedback ) ? 1u : 0u;
		u.pad0 = 0u;

		// Build FrontierPhysicsUniforms (only consumed when opt-in stages are active).
		const uint32_t tablePow2 =
			hasSpatialHash ? std::bit_ceil( std::clamp( cfg_.spatialHashTableSize, 256u, 1048576u ) ) : 0u;
		const uint32_t tableBits = hasSpatialHash ? static_cast<uint32_t>( std::countr_zero( tablePow2 ) ) : 0u;
		const uint32_t demSubsteps =
			std::clamp( ( in.demSubstepsOverride > 0u ) ? in.demSubstepsOverride : cfg_.demSubsteps, 1u, 16u );
		const uint32_t pbfIters = std::clamp(
			( in.pbfIterationsOverride > 0u ) ? in.pbfIterationsOverride : cfg_.pbfSolverIterations, 1u, 16u );

		float cellSizeM =
			( in.spatialHashCellSizeM > 1e-4f ) ? in.spatialHashCellSizeM : cfg_.spatialHashCellSizeM;
		if ( hasPbf ) {
			cellSizeM = std::max( cellSizeM, cfg_.pbfSmoothingRadiusM );
		}
		const simd_float3 hashOriginM =
			in.useCustomSpatialBounds
				? in.spatialHashOriginM
				: simd_make_float3( cfg_.spatialHashOriginM[0], cfg_.spatialHashOriginM[1],
									cfg_.spatialHashOriginM[2] );

		FrontierPhysicsUniforms physU{};
		physU.spatialOriginAndInvCell = simd_make_float4( hashOriginM, 1.0f / std::max( cellSizeM, 1e-4f ) );
		physU.demFloorAndSubDt = simd_make_float4( in.demFloorZ, std::max( in.demFloorFriction, 0.0f ),
												   std::clamp( in.demFloorRestitution, 0.0f, 1.0f ),
												   clampedDt / float( demSubsteps ) );
		physU.pbfGlobalParams = simd_make_float4( cfg_.pbfSmoothingRadiusM, cfg_.pbfRestDensityKgM3,
												  cfg_.pbfCfmRelaxation, cfg_.pbfTensileK );
		physU.pbfXsphAndBoxMin = simd_make_float4( cfg_.pbfXsphViscosity, in.pbfBoxMinMaxXY.x,
												   in.pbfBoxMinMaxXY.y, in.pbfBoxMinMaxXY.z );
		const float ambTempK =
			( in.ambientTempKOverride > 1.0f ) ? in.ambientTempKOverride : cfg_.ambientTemperatureK;
		const float ambRh = ( in.ambientRelHumidityOverride >= 0.0f )
								? std::clamp( in.ambientRelHumidityOverride, 0.0f, 1.0f )
								: cfg_.ambientRelativeHumidity;
		physU.thermoAmbientParams = simd_make_float4( ambTempK, ambRh, cfg_.emberIgnitionThresholdK, 8.0e-5f );
		physU.weberParams = simd_make_float4( cfg_.weberCritical, cfg_.weberCoalesceCritical,
											  cfg_.weberMinBreakupRadiusM, in.pbfBoxMinMaxXY.w );
		physU.spatialHashTableSize = tablePow2;
		physU.spatialHashTableMask = ( tablePow2 > 0u ) ? ( tablePow2 - 1u ) : 0u;
		physU.spatialHashTableBits = tableBits;
		physU.spatialHashNumBlocks = ( tablePow2 + 255u ) / 256u;
		physU.depositRingCapacity = hasDeposit ? activeDepCap : 0u;
		physU.hasThermoSideband = ( thermoBuf_ != nil ) ? 1u : 0u;
		physU.hasOrientSideband = ( orientBuf_ != nil ) ? 1u : 0u;
		uint32_t floorBoxFlags = kFrontierDemFlagNone;
		if ( in.demFloorEnabled ) {
			floorBoxFlags |= kFrontierDemFlagFloorEnabled;
		}
		if ( in.pbfBoxXYEnabled ) {
			floorBoxFlags |= kFrontierDemFlagBoxXYEnabled;
		}
		if ( orientBuf_ != nil ) {
			floorBoxFlags |= kFrontierDemFlagUseOrientOmega;
		}
		if ( hasDeposit && activeDepContacts != nil ) {
			floorBoxFlags |= kFrontierDemFlagHasDepositContacts;
		}
		physU.demFloorAndBoxFlags = floorBoxFlags;

		const uint32_t srcIdx = pingPong_;
		const uint32_t dstIdx = pingPong_ ^ 1u;
		id<MTLBuffer> physModsBound = ( physModulesBuf_ != nil ) ? physModulesBuf_ : dummyZeroBuf_;
		id<MTLBuffer> physStatsBound = ( physStatsBuf_ != nil ) ? physStatsBuf_ : dummyZeroBuf_;
		id<MTLBuffer> thermoBound = ( thermoBuf_ != nil ) ? thermoBuf_ : dummyZeroBuf_;
		id<MTLBuffer> orientBound = ( orientBuf_ != nil ) ? orientBuf_ : dummyZeroBuf_;
		id<MTLBuffer> depRingBound = hasDeposit ? activeDepRing : dummyZeroBuf_;
		id<MTLBuffer> depHdrBound = hasDeposit ? activeDepHdr : dummyZeroBuf_;
		id<MTLBuffer> depContactsBound =
			( hasDeposit && activeDepContacts != nil ) ? activeDepContacts : dummyZeroBuf_;
		id<MTLBuffer> coalClaimBound = ( coalesceClaimBuf_ != nil ) ? coalesceClaimBuf_ : dummyZeroBuf_;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"FrontierVfx.CoupledStep";

		// 1. Prepare reclaim, emit & indirect step args
		const uint32_t hasPhysStatsFlag = ( physStatsBuf_ != nil ) ? 1u : 0u;
		const uint32_t clearDepFlag = ( hasDeposit && in.clearSurfaceDepositsBeforeStep ) ? 1u : 0u;
		[enc setComputePipelineState:psoPrepStep_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:drawArgsBufs_[srcIdx] offset:0 atIndex:1];
		[enc setBuffer:drawArgsBufs_[dstIdx] offset:0 atIndex:2];
		[enc setBuffer:freeListHdrBuf_ offset:0 atIndex:3];
		[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:4];
		[enc setBuffer:statsBuf_ offset:0 atIndex:5];
		[enc setBuffer:physStatsBound offset:0 atIndex:6];
		[enc setBytes:&hasPhysStatsFlag length:sizeof( hasPhysStatsFlag ) atIndex:7];
		[enc setBuffer:depHdrBound offset:0 atIndex:8];
		[enc setBytes:&clearDepFlag length:sizeof( clearDepFlag ) atIndex:9];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 2. Indirect dead-slot reclaim into GPU free-list
		[enc setComputePipelineState:psoReclaimDead_];
		[enc setBuffer:freeListHdrBuf_ offset:0 atIndex:0];
		[enc setBuffer:deadScratchBuf_ offset:0 atIndex:1];
		[enc setBuffer:freeListBuf_ offset:0 atIndex:2];
		[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
							   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, reclaimDispatch )
							  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 3. Zero-atomic deterministic GPU particle emitter
		if ( totalEmit > 0u && activeEmittersBuf != nil ) {
			[enc setComputePipelineState:psoEmit_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:activeEmittersBuf offset:0 atIndex:1];
			[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:2];
			[enc setBuffer:freeListBuf_ offset:0 atIndex:3];
			[enc setBuffer:particlesBuf_ offset:0 atIndex:4];
			[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:5];
			[enc setBytes:&physU length:sizeof( physU ) atIndex:6];
			[enc setBuffer:physModsBound offset:0 atIndex:7];
			[enc setBuffer:thermoBound offset:0 atIndex:8];
			[enc setBuffer:orientBound offset:0 atIndex:9];
			const uint32_t emitGroups = ( totalEmit + 255u ) / 256u;
			[enc dispatchThreadgroups:MTLSizeMake( emitGroups, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		}

		// 3B. Opt-in DEM Hertz-Mindlin Granular + Rolling Friction + Pendular Capillary Substeps
		bool hashCurrentForPos = false;
		if ( hasDem ) {
			id<MTLBuffer> demOmegaBound = ( demOmegaBuf_ != nil ) ? demOmegaBuf_ : dummyZeroBuf_;
			for ( uint32_t sub = 0u; sub < demSubsteps; ++sub ) {
				encodeSpatialHashBuild( enc, u, physU, aliveIndicesBufs_[srcIdx], false );
				[enc setComputePipelineState:psoDemContact_];
				[enc setBytes:&u length:sizeof( u ) atIndex:0];
				[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
				[enc setBuffer:modulesBuf_ offset:0 atIndex:2];
				[enc setBuffer:physModsBound offset:0 atIndex:3];
				[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:4];
				[enc setBuffer:particlesBuf_ offset:0 atIndex:5];
				[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:6];
				[enc setBuffer:cellStartBuf_ offset:0 atIndex:7];
				[enc setBuffer:cellEndBuf_ offset:0 atIndex:8];
				[enc setBuffer:sortedSlotsBuf_ offset:0 atIndex:9];
				[enc setBuffer:sortedMortonKeysBuf_ offset:0 atIndex:10];
				[enc setBuffer:thermoBound offset:0 atIndex:11];
				[enc setBuffer:orientBound offset:0 atIndex:12];
				[enc setBuffer:demOmegaBound offset:0 atIndex:13];
				[enc setBuffer:demVelOutBuf_ offset:0 atIndex:14];
				[enc setBuffer:demOmegaOutBuf_ offset:0 atIndex:16];
				[enc setBuffer:physStatsBound offset:0 atIndex:19];
				[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
									   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
									  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

				[enc setComputePipelineState:psoDemApply_];
				[enc setBytes:&u length:sizeof( u ) atIndex:0];
				[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
				[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:2];
				[enc setBuffer:particlesBuf_ offset:0 atIndex:3];
				[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:4];
				[enc setBuffer:demVelOutBuf_ offset:0 atIndex:5];
				[enc setBuffer:demOmegaOutBuf_ offset:0 atIndex:6];
				[enc setBuffer:demOmegaBound offset:0 atIndex:7];
				[enc setBuffer:orientBound offset:0 atIndex:8];
				[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
									   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
									  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
			hashCurrentForPos = false;
		}

		// 3C. Opt-in PBF Cohesive Micro-Fluid Solver over 30-Bit Morton Spatial Hash
		if ( hasPbf ) {
			[enc setComputePipelineState:psoPbfPredict_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
			[enc setBuffer:modulesBuf_ offset:0 atIndex:2];
			[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:3];
			[enc setBuffer:particlesBuf_ offset:0 atIndex:4];
			[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:5];
			[enc setBuffer:pbfOldPosBuf_ offset:0 atIndex:6];
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
								   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
								  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			encodeSpatialHashBuild( enc, u, physU, aliveIndicesBufs_[srcIdx], false );
			hashCurrentForPos = true;

			for ( uint32_t iter = 0u; iter < pbfIters; ++iter ) {
				[enc setComputePipelineState:psoPbfDensityLambda_];
				[enc setBytes:&u length:sizeof( u ) atIndex:0];
				[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
				[enc setBuffer:modulesBuf_ offset:0 atIndex:2];
				[enc setBuffer:physModsBound offset:0 atIndex:3];
				[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:4];
				[enc setBuffer:particlesBuf_ offset:0 atIndex:5];
				[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:6];
				[enc setBuffer:cellStartBuf_ offset:0 atIndex:7];
				[enc setBuffer:cellEndBuf_ offset:0 atIndex:8];
				[enc setBuffer:sortedSlotsBuf_ offset:0 atIndex:9];
				[enc setBuffer:sortedMortonKeysBuf_ offset:0 atIndex:10];
				[enc setBuffer:pbfLambdaDensityBuf_ offset:0 atIndex:11];
				[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
									   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
									  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

				[enc setComputePipelineState:psoPbfDeltaPos_];
				[enc setBytes:&u length:sizeof( u ) atIndex:0];
				[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
				[enc setBuffer:modulesBuf_ offset:0 atIndex:2];
				[enc setBuffer:physModsBound offset:0 atIndex:3];
				[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:4];
				[enc setBuffer:particlesBuf_ offset:0 atIndex:5];
				[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:6];
				[enc setBuffer:cellStartBuf_ offset:0 atIndex:7];
				[enc setBuffer:cellEndBuf_ offset:0 atIndex:8];
				[enc setBuffer:sortedSlotsBuf_ offset:0 atIndex:9];
				[enc setBuffer:sortedMortonKeysBuf_ offset:0 atIndex:10];
				[enc setBuffer:pbfLambdaDensityBuf_ offset:0 atIndex:11];
				[enc setBuffer:pbfDeltaPosBuf_ offset:0 atIndex:12];
				[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
									   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
									  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

				[enc setComputePipelineState:psoPbfApplyDelta_];
				[enc setBytes:&u length:sizeof( u ) atIndex:0];
				[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
				[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:2];
				[enc setBuffer:particlesBuf_ offset:0 atIndex:3];
				[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:4];
				[enc setBuffer:pbfDeltaPosBuf_ offset:0 atIndex:5];
				[enc setBuffer:pbfOldPosBuf_ offset:0 atIndex:6];
				[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
									   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
									  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}

			// Re-evaluate final converged densities for diagnostics & XSPH weighting.
			[enc setComputePipelineState:psoPbfDensityLambda_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
			[enc setBuffer:modulesBuf_ offset:0 atIndex:2];
			[enc setBuffer:physModsBound offset:0 atIndex:3];
			[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:4];
			[enc setBuffer:particlesBuf_ offset:0 atIndex:5];
			[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:6];
			[enc setBuffer:cellStartBuf_ offset:0 atIndex:7];
			[enc setBuffer:cellEndBuf_ offset:0 atIndex:8];
			[enc setBuffer:sortedSlotsBuf_ offset:0 atIndex:9];
			[enc setBuffer:sortedMortonKeysBuf_ offset:0 atIndex:10];
			[enc setBuffer:pbfLambdaDensityBuf_ offset:0 atIndex:11];
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
								   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
								  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			[enc setComputePipelineState:psoPbfUpdateVel_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:1];
			[enc setBuffer:particlesBuf_ offset:0 atIndex:2];
			[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:3];
			[enc setBuffer:pbfOldPosBuf_ offset:0 atIndex:4];
			[enc setBuffer:pbfVelScratchBuf_ offset:0 atIndex:5];
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
								   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
								  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			[enc setComputePipelineState:psoPbfXsph_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
			[enc setBuffer:physModsBound offset:0 atIndex:2];
			[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:3];
			[enc setBuffer:particlesBuf_ offset:0 atIndex:4];
			[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:5];
			[enc setBuffer:cellStartBuf_ offset:0 atIndex:6];
			[enc setBuffer:cellEndBuf_ offset:0 atIndex:7];
			[enc setBuffer:sortedSlotsBuf_ offset:0 atIndex:8];
			[enc setBuffer:sortedMortonKeysBuf_ offset:0 atIndex:9];
			[enc setBuffer:pbfLambdaDensityBuf_ offset:0 atIndex:10];
			[enc setBuffer:pbfVelScratchBuf_ offset:0 atIndex:11];
			[enc setBuffer:pbfOldPosBuf_ offset:0 atIndex:12];
			[enc setBuffer:thermoBound offset:0 atIndex:13];
			[enc setBuffer:physStatsBound offset:0 atIndex:14];
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
								   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
								  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		}

		// 3D. Opt-in Lock-Free Low-Weber Droplet Coalescence (2 race-free passes)
		if ( hasWeberCoalesce ) {
			encodeSpatialHashBuild( enc, u, physU, aliveIndicesBufs_[srcIdx], true );
			hashCurrentForPos = true;

			[enc setComputePipelineState:psoWeberMatch_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
			[enc setBuffer:modulesBuf_ offset:0 atIndex:2];
			[enc setBuffer:physModsBound offset:0 atIndex:3];
			[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:4];
			[enc setBuffer:particlesBuf_ offset:0 atIndex:5];
			[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:6];
			[enc setBuffer:cellStartBuf_ offset:0 atIndex:7];
			[enc setBuffer:cellEndBuf_ offset:0 atIndex:8];
			[enc setBuffer:sortedSlotsBuf_ offset:0 atIndex:9];
			[enc setBuffer:sortedMortonKeysBuf_ offset:0 atIndex:10];
			[enc setBuffer:coalesceClaimBuf_ offset:0 atIndex:11];
			[enc setBuffer:coalescePartnerBuf_ offset:0 atIndex:12];
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
								   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
								  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			[enc setComputePipelineState:psoWeberApply_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
			[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:2];
			[enc setBuffer:particlesBuf_ offset:0 atIndex:3];
			[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:4];
			[enc setBuffer:coalesceClaimBuf_ offset:0 atIndex:5];
			[enc setBuffer:coalescePartnerBuf_ offset:0 atIndex:6];
			[enc setBuffer:thermoBound offset:0 atIndex:7];
			[enc setBuffer:physStatsBound offset:0 atIndex:8];
			[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
								   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
								  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		} else if ( in.forceRebuildSpatialHash && hasSpatialHash && !hashCurrentForPos ) {
			encodeSpatialHashBuild( enc, u, physU, aliveIndicesBufs_[srcIdx], false );
		}

		// 4. Indirect Specialized Coupled Simulation + Thermo/Orient/Weber + Hardware RT + SIMD Compaction
		[enc setComputePipelineState:stepPso];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:modulesBuf_ offset:0 atIndex:1];
		[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:2];
		[enc setBuffer:particlesBuf_ offset:0 atIndex:3];
		[enc setBuffer:aliveIndicesBufs_[srcIdx] offset:0 atIndex:4];
		[enc setBuffer:aliveIndicesBufs_[dstIdx] offset:0 atIndex:5];
		[enc setBuffer:freeListHdrBuf_ offset:0 atIndex:6];
		[enc setBuffer:freeListBuf_ offset:0 atIndex:7];
		[enc setBuffer:deadScratchBuf_ offset:0 atIndex:8];
		[enc setBuffer:drawArgsBufs_[dstIdx] offset:0 atIndex:9];
		[enc setBuffer:statsBuf_ offset:0 atIndex:10];
		[enc setBuffer:(hasFluid ? in.fluidBrickTable : dummyZeroBuf_) offset:0 atIndex:11];
		[enc setBuffer:(hasFluid ? in.fluidVelDivPool : dummyZeroBuf_) offset:0 atIndex:12];
		[enc setBuffer:fluidFeedbackBuf_ offset:0 atIndex:13];
		[enc setBuffer:( vBuf != nil ? vBuf : dummyZeroBuf_ ) offset:0 atIndex:14];
		[enc setBuffer:( sBuf != nil ? sBuf : dummyZeroBuf_ ) offset:0 atIndex:16];
		[enc setBuffer:(hasRt ? in.rtTriSurfaces : dummyZeroBuf_) offset:0 atIndex:19];
		if ( hasRt ) {
			[enc setAccelerationStructure:in.rtScene atBufferIndex:20];
			if ( in.rtReferencedBlas != nil ) {
				for ( id<MTLAccelerationStructure> blas in in.rtReferencedBlas ) {
					[enc useResource:blas usage:MTLResourceUsageRead];
				}
			}
		}
		[enc setBytes:&physU length:sizeof( physU ) atIndex:21];
		[enc setBuffer:physModsBound offset:0 atIndex:22];
		[enc setBuffer:thermoBound offset:0 atIndex:23];
		[enc setBuffer:orientBound offset:0 atIndex:25];
		[enc setBuffer:depRingBound offset:0 atIndex:26];
		[enc setBuffer:depHdrBound offset:0 atIndex:27];
		[enc setBuffer:depContactsBound offset:0 atIndex:28];
		[enc setBuffer:physStatsBound offset:0 atIndex:29];
		[enc setBuffer:coalClaimBound offset:0 atIndex:30];
		[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
							   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
							  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];

		if ( usedEmitterRingSlot ) {
			retireEmitterRingSlot( cmd, emitterSlot );
		}

		pingPong_ = dstIdx;
	}

	// Encodes 4-Layer Deep Opacity Maps + WBOIT MRT + WBOIT Composite (100% Indirect Draw!).
	void encodeDomAndWboit( id<MTLCommandBuffer> cmd, const FrontierRenderUniforms& baseUniforms,
							id<MTLTexture> bgColorTex, id<MTLTexture> outCompositeTex, bool enableDom = true ) {
		FrontierRenderUniforms u = baseUniforms;
		u.domLayerDepthsM = simd_make_float4( cfg_.domLayerDepthsM[0], cfg_.domLayerDepthsM[1],
											  cfg_.domLayerDepthsM[2], cfg_.domLayerDepthsM[3] );
		u.domWboitParams = simd_make_float4( cfg_.domExtinctionScale, cfg_.domAmbientFloor,
											 cfg_.wboitDepthScaleM, cfg_.wboitMaxWeight );
		u.wboitWidth = cfg_.wboitWidth;
		u.wboitHeight = cfg_.wboitHeight;
		u.domResolution = enableDom ? cfg_.domResolution : 0u;
		u.moduleCount = moduleCount_;

		id<MTLBuffer> liveIdxBuf = aliveIndicesBufs_[pingPong_];
		id<MTLBuffer> drawArgsBuf = drawArgsBufs_[pingPong_];

		// ---- Pass A & B & C: 4-Layer Deep Opacity Maps ----
		if ( enableDom ) {
			// Pass A: Front-surface depth prepass
			MTLRenderPassDescriptor* depthRp = [MTLRenderPassDescriptor renderPassDescriptor];
			depthRp.depthAttachment.texture = domDepthTex_;
			depthRp.depthAttachment.loadAction = MTLLoadActionClear;
			depthRp.depthAttachment.storeAction = MTLStoreActionStore;
			depthRp.depthAttachment.clearDepth = 1.0;

			id<MTLRenderCommandEncoder> dEnc = [cmd renderCommandEncoderWithDescriptor:depthRp];
			dEnc.label = @"FrontierVfx.DomFrontDepth";
			[dEnc setRenderPipelineState:rpsoDomDepth_];
			[dEnc setDepthStencilState:dssDomDepthWrite_];
			[dEnc setVertexBytes:&u length:sizeof( u ) atIndex:0];
			[dEnc setVertexBuffer:particlesBuf_ offset:0 atIndex:1];
			[dEnc setVertexBuffer:liveIdxBuf offset:0 atIndex:2];
			[dEnc setVertexBuffer:modulesBuf_ offset:0 atIndex:3];
			[dEnc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
							  indexType:MTLIndexTypeUInt16
							indexBuffer:quadIndexBuf_
					  indexBufferOffset:0u
						 indirectBuffer:drawArgsBuf
				   indirectBufferOffset:0u];
			[dEnc endEncoding];

			// Pass B: 4-Layer cumulative optical depth accumulation (RGBA16F, additive)
			MTLRenderPassDescriptor* accumRp = [MTLRenderPassDescriptor renderPassDescriptor];
			accumRp.colorAttachments[0].texture = domTransmittanceTex_;
			accumRp.colorAttachments[0].loadAction = MTLLoadActionClear;
			accumRp.colorAttachments[0].storeAction = MTLStoreActionStore;
			accumRp.colorAttachments[0].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 );

			id<MTLRenderCommandEncoder> aEnc = [cmd renderCommandEncoderWithDescriptor:accumRp];
			aEnc.label = @"FrontierVfx.DomOpticalDepth";
			[aEnc setRenderPipelineState:rpsoDomAccum_];
			[aEnc setVertexBytes:&u length:sizeof( u ) atIndex:0];
			[aEnc setVertexBuffer:particlesBuf_ offset:0 atIndex:1];
			[aEnc setVertexBuffer:liveIdxBuf offset:0 atIndex:2];
			[aEnc setVertexBuffer:modulesBuf_ offset:0 atIndex:3];
			[aEnc setFragmentBytes:&u length:sizeof( u ) atIndex:0];
			[aEnc setFragmentTexture:domDepthTex_ atIndex:0];
			[aEnc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
							  indexType:MTLIndexTypeUInt16
							indexBuffer:quadIndexBuf_
					  indexBufferOffset:0u
						 indirectBuffer:drawArgsBuf
				   indirectBufferOffset:0u];
			[aEnc endEncoding];

			// Pass C: In-place Beer-Lambert transmittance resolve: T = exp(-tau)
			id<MTLComputeCommandEncoder> rEnc = [cmd computeCommandEncoder];
			rEnc.label = @"FrontierVfx.DomResolveTransmittance";
			[rEnc setComputePipelineState:psoDomResolve_];
			[rEnc setBytes:&u length:sizeof( u ) atIndex:0];
			[rEnc setTexture:domTransmittanceTex_ atIndex:0];
			[rEnc dispatchThreadgroups:MTLSizeMake( ( cfg_.domResolution + 15u ) / 16u,
													( cfg_.domResolution + 15u ) / 16u, 1 )
				 threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			[rEnc endEncoding];
		} else if ( !dummyDomDepthCleared_ ) {
			clearDomDepthOnly( cmd, dummyDomDepthTex_ );
			dummyDomDepthCleared_ = true;
		}

		// ---- Pass D: Order-Independent Transparency (WBOIT MRT: RGBA32F + R8Unorm) ----
		MTLRenderPassDescriptor* wboitRp = [MTLRenderPassDescriptor renderPassDescriptor];
		wboitRp.colorAttachments[0].texture = wboitAccumTex_;
		wboitRp.colorAttachments[0].loadAction = MTLLoadActionClear;
		wboitRp.colorAttachments[0].storeAction = MTLStoreActionStore;
		wboitRp.colorAttachments[0].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 );

		wboitRp.colorAttachments[1].texture = wboitRevealTex_;
		wboitRp.colorAttachments[1].loadAction = MTLLoadActionClear;
		wboitRp.colorAttachments[1].storeAction = MTLStoreActionStore;
		wboitRp.colorAttachments[1].clearColor = MTLClearColorMake( 1.0, 1.0, 1.0, 1.0 );

		id<MTLRenderCommandEncoder> wEnc = [cmd renderCommandEncoderWithDescriptor:wboitRp];
		wEnc.label = @"FrontierVfx.WboitMrt";
		[wEnc setRenderPipelineState:rpsoWboit_];
		[wEnc setVertexBytes:&u length:sizeof( u ) atIndex:0];
		[wEnc setVertexBuffer:particlesBuf_ offset:0 atIndex:1];
		[wEnc setVertexBuffer:liveIdxBuf offset:0 atIndex:2];
		[wEnc setVertexBuffer:modulesBuf_ offset:0 atIndex:3];
		[wEnc setVertexBuffer:( orientBuf_ != nil ? orientBuf_ : dummyZeroBuf_ ) offset:0 atIndex:4];
		[wEnc setFragmentBytes:&u length:sizeof( u ) atIndex:0];
		id<MTLTexture> boundDomDepth = enableDom ? domDepthTex_ : dummyDomDepthTex_;
		id<MTLTexture> boundDomTrans = enableDom ? domTransmittanceTex_ : dummyDomTransTex_;
		[wEnc setFragmentTexture:boundDomDepth atIndex:0];
		[wEnc setFragmentTexture:boundDomTrans atIndex:1];
		[wEnc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
						  indexType:MTLIndexTypeUInt16
						indexBuffer:quadIndexBuf_
				  indexBufferOffset:0u
					 indirectBuffer:drawArgsBuf
			   indirectBufferOffset:0u];
		[wEnc endEncoding];

		// ---- Pass E: WBOIT Composite Over Background Scene ----
		if ( bgColorTex != nil && outCompositeTex != nil ) {
			id<MTLComputeCommandEncoder> cEnc = [cmd computeCommandEncoder];
			cEnc.label = @"FrontierVfx.WboitComposite";
			[cEnc setComputePipelineState:psoWboitComposite_];
			[cEnc setBytes:&u length:sizeof( u ) atIndex:0];
			[cEnc setTexture:wboitAccumTex_ atIndex:0];
			[cEnc setTexture:wboitRevealTex_ atIndex:1];
			[cEnc setTexture:bgColorTex atIndex:2];
			[cEnc setTexture:outCompositeTex atIndex:3];
			[cEnc dispatchThreadgroups:MTLSizeMake( ( cfg_.wboitWidth + 15u ) / 16u,
													( cfg_.wboitHeight + 15u ) / 16u, 1 )
				 threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			[cEnc endEncoding];
		}
	}

	// ---- Inspection, Readback & Live MTLResource::allocatedSize Audit ----
	[[nodiscard]] FrontierSimStats readStats() const noexcept {
		FrontierSimStats s{};
		if ( statsBuf_ != nil ) {
			std::memcpy( &s, statsBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	[[nodiscard]] FrontierPhysicsStats readPhysicsStats() const noexcept {
		FrontierPhysicsStats s{};
		if ( physStatsBuf_ != nil ) {
			std::memcpy( &s, physStatsBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	[[nodiscard]] FrontierDepositRingHeader readSurfaceDepositHeader() const noexcept {
		FrontierDepositRingHeader h{};
		if ( depositHdrBuf_ != nil ) {
			std::memcpy( &h, depositHdrBuf_.contents, sizeof( h ) );
		}
		return h;
	}

	[[nodiscard]] std::vector<SurfaceDepositEventGpu> readSurfaceDeposits() const {
		if ( depositRingBuf_ == nil || depositHdrBuf_ == nil ) {
			return {};
		}
		const FrontierDepositRingHeader h = readSurfaceDepositHeader();
		const uint32_t cnt = std::min( h.count, cfg_.surfaceDepositRingCapacity );
		std::vector<SurfaceDepositEventGpu> out( cnt );
		if ( cnt > 0u ) {
			std::memcpy( out.data(), depositRingBuf_.contents,
						 size_t( cnt ) * sizeof( SurfaceDepositEventGpu ) );
		}
		return out;
	}

	[[nodiscard]] std::vector<FrontierSurfaceDepositContactGpu> readSurfaceDepositContacts() const {
		if ( depositContactsBuf_ == nil || depositHdrBuf_ == nil ) {
			return {};
		}
		const FrontierDepositRingHeader h = readSurfaceDepositHeader();
		const uint32_t cnt = std::min( h.count, cfg_.surfaceDepositRingCapacity );
		std::vector<FrontierSurfaceDepositContactGpu> out( cnt );
		if ( cnt > 0u ) {
			std::memcpy( out.data(), depositContactsBuf_.contents,
						 size_t( cnt ) * sizeof( FrontierSurfaceDepositContactGpu ) );
		}
		return out;
	}

	uint32_t
	flushSurfaceDepositsToPort( engine::core::fields::SurfaceDepositAndLiquidPort& port ) const noexcept {
		if ( depositRingBuf_ == nil || depositHdrBuf_ == nil ) {
			return 0u;
		}
		const FrontierDepositRingHeader h = readSurfaceDepositHeader();
		const uint32_t bufCap =
			static_cast<uint32_t>( depositRingBuf_.length / sizeof( SurfaceDepositEventGpu ) );
		const uint32_t cap = std::min( cfg_.surfaceDepositRingCapacity, bufCap );
		const uint32_t cnt = std::min( h.count, cap );
		if ( cnt == 0u ) {
			return 0u;
		}
		const auto* events = static_cast<const SurfaceDepositEventGpu*>( depositRingBuf_.contents );
		if ( events == nullptr ) {
			return 0u;
		}
		uint32_t pushed = 0u;
		for ( uint32_t i = 0u; i < cnt; ++i ) {
			if ( port.pushSurfaceDeposit( events[i] ) ) {
				++pushed;
			}
		}
		return pushed;
	}

	void bindToSurfaceLiquidPort( engine::core::fields::SurfaceDepositAndLiquidPort& port ) const noexcept {
		if ( depositRingBuf_ == nil || depositHdrBuf_ == nil ) {
			return;
		}
		engine::core::fields::SurfaceLiquidGpuView view = engine::core::fields::getGpuView( port );
		view.depositEventRing = depositRingBuf_;
		view.depositCounterBuf = depositHdrBuf_;
		engine::core::fields::setGpuView( port, view );
	}

	[[nodiscard]] FrontierDrawIndexedIndirectArgs readDrawArgs() const noexcept {
		FrontierDrawIndexedIndirectArgs a{};
		if ( drawArgsBufs_[pingPong_] != nil ) {
			std::memcpy( &a, drawArgsBufs_[pingPong_].contents, sizeof( a ) );
		}
		return a;
	}

	[[nodiscard]] FrontierFreeListHeader readFreeListHeader() const noexcept {
		FrontierFreeListHeader h{};
		if ( freeListHdrBuf_ != nil ) {
			std::memcpy( &h, freeListHdrBuf_.contents, sizeof( h ) );
		}
		return h;
	}

	[[nodiscard]] std::span<const FrontierFluidFeedbackBrick>
	fluidFeedbackSpan( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, cfg_.maxFluidFeedbackBricks );
		return std::span<const FrontierFluidFeedbackBrick>(
			static_cast<const FrontierFluidFeedbackBrick*>( fluidFeedbackBuf_.contents ), n );
	}

	// Test/diagnostic GPU readback of all currently alive compacted particles.
	[[nodiscard]] std::vector<FrontierVfxParticle> readbackLiveParticles( id<MTLCommandQueue> queue ) const {
		const FrontierDrawIndexedIndirectArgs args = readDrawArgs();
		const uint32_t count = std::min( args.instanceCount, cfg_.defaultMaxParticles );
		if ( count == 0u || queue == nil ) {
			return {};
		}
		const size_t idxBytes = size_t( count ) * sizeof( uint32_t );
		const size_t poolBytes = size_t( cfg_.defaultMaxParticles ) * sizeof( FrontierVfxParticle );
		id<MTLBuffer> stageIdx = [device_ newBufferWithLength:idxBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> stagePool = [device_ newBufferWithLength:poolBytes options:MTLResourceStorageModeShared];

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromBuffer:aliveIndicesBufs_[pingPong_]
				 sourceOffset:0u
					 toBuffer:stageIdx
			destinationOffset:0u
						 size:idxBytes];
		[blit copyFromBuffer:particlesBuf_
				 sourceOffset:0u
					 toBuffer:stagePool
			destinationOffset:0u
						 size:poolBytes];
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* idxs = static_cast<const uint32_t*>( stageIdx.contents );
		const auto* pool = static_cast<const FrontierVfxParticle*>( stagePool.contents );
		std::vector<FrontierVfxParticle> out( count );
		for ( uint32_t i = 0u; i < count; ++i ) {
			const uint32_t slot = std::min( idxs[i], cfg_.defaultMaxParticles - 1u );
			out[i] = pool[slot];
		}
		return out;
	}

	[[nodiscard]] std::vector<VfxParticleThermo8>
	readbackLiveThermoSideband( id<MTLCommandQueue> queue ) const {
		const FrontierDrawIndexedIndirectArgs args = readDrawArgs();
		const uint32_t count = std::min( args.instanceCount, cfg_.defaultMaxParticles );
		if ( count == 0u || queue == nil || thermoBuf_ == nil ) {
			return {};
		}
		const size_t idxBytes = size_t( count ) * sizeof( uint32_t );
		const size_t poolBytes = size_t( cfg_.defaultMaxParticles ) * sizeof( VfxParticleThermo8 );
		id<MTLBuffer> stageIdx = [device_ newBufferWithLength:idxBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> stagePool = [device_ newBufferWithLength:poolBytes options:MTLResourceStorageModeShared];

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromBuffer:aliveIndicesBufs_[pingPong_]
				 sourceOffset:0u
					 toBuffer:stageIdx
			destinationOffset:0u
						 size:idxBytes];
		[blit copyFromBuffer:thermoBuf_ sourceOffset:0u toBuffer:stagePool destinationOffset:0u size:poolBytes];
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* idxs = static_cast<const uint32_t*>( stageIdx.contents );
		const auto* pool = static_cast<const VfxParticleThermo8*>( stagePool.contents );
		std::vector<VfxParticleThermo8> out( count );
		for ( uint32_t i = 0u; i < count; ++i ) {
			const uint32_t slot = std::min( idxs[i], cfg_.defaultMaxParticles - 1u );
			out[i] = pool[slot];
		}
		return out;
	}

	[[nodiscard]] std::vector<VfxParticleOrient16>
	readbackLiveOrientSideband( id<MTLCommandQueue> queue ) const {
		const FrontierDrawIndexedIndirectArgs args = readDrawArgs();
		const uint32_t count = std::min( args.instanceCount, cfg_.defaultMaxParticles );
		if ( count == 0u || queue == nil || orientBuf_ == nil ) {
			return {};
		}
		const size_t idxBytes = size_t( count ) * sizeof( uint32_t );
		const size_t poolBytes = size_t( cfg_.defaultMaxParticles ) * sizeof( VfxParticleOrient16 );
		id<MTLBuffer> stageIdx = [device_ newBufferWithLength:idxBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> stagePool = [device_ newBufferWithLength:poolBytes options:MTLResourceStorageModeShared];

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromBuffer:aliveIndicesBufs_[pingPong_]
				 sourceOffset:0u
					 toBuffer:stageIdx
			destinationOffset:0u
						 size:idxBytes];
		[blit copyFromBuffer:orientBuf_ sourceOffset:0u toBuffer:stagePool destinationOffset:0u size:poolBytes];
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* idxs = static_cast<const uint32_t*>( stageIdx.contents );
		const auto* pool = static_cast<const VfxParticleOrient16*>( stagePool.contents );
		std::vector<VfxParticleOrient16> out( count );
		for ( uint32_t i = 0u; i < count; ++i ) {
			const uint32_t slot = std::min( idxs[i], cfg_.defaultMaxParticles - 1u );
			out[i] = pool[slot];
		}
		return out;
	}

	[[nodiscard]] std::vector<float> readbackLivePbfDensities( id<MTLCommandQueue> queue ) const {
		const FrontierDrawIndexedIndirectArgs args = readDrawArgs();
		const uint32_t count = std::min( args.instanceCount, cfg_.defaultMaxParticles );
		if ( count == 0u || queue == nil || pbfLambdaDensityBuf_ == nil ) {
			return {};
		}
		const size_t idxBytes = size_t( count ) * sizeof( uint32_t );
		const size_t poolBytes = size_t( cfg_.defaultMaxParticles ) * sizeof( simd_float2 );
		id<MTLBuffer> stageIdx = [device_ newBufferWithLength:idxBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> stagePool = [device_ newBufferWithLength:poolBytes options:MTLResourceStorageModeShared];

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromBuffer:aliveIndicesBufs_[pingPong_]
				 sourceOffset:0u
					 toBuffer:stageIdx
			destinationOffset:0u
						 size:idxBytes];
		[blit copyFromBuffer:pbfLambdaDensityBuf_
				 sourceOffset:0u
					 toBuffer:stagePool
			destinationOffset:0u
						 size:poolBytes];
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* idxs = static_cast<const uint32_t*>( stageIdx.contents );
		const auto* pool = static_cast<const simd_float2*>( stagePool.contents );
		std::vector<float> out( count );
		for ( uint32_t i = 0u; i < count; ++i ) {
			const uint32_t slot = std::min( idxs[i], cfg_.defaultMaxParticles - 1u );
			out[i] = pool[slot].y;
		}
		return out;
	}

	bool readbackSpatialHashTable( id<MTLCommandQueue> queue, std::vector<uint32_t>& outCellStart,
								   std::vector<uint32_t>& outCellEnd, std::vector<uint32_t>& outSortedSlots,
								   std::vector<uint32_t>& outSortedMortonKeys ) const {
		if ( queue == nil || cellStartBuf_ == nil || cellEndBuf_ == nil || sortedSlotsBuf_ == nil ||
			 sortedMortonKeysBuf_ == nil ) {
			return false;
		}
		const FrontierDrawIndexedIndirectArgs args = readDrawArgs();
		const uint32_t activeCount = std::min( args.instanceCount, cfg_.defaultMaxParticles );
		const uint32_t tablePow2 = std::bit_ceil( std::clamp( cfg_.spatialHashTableSize, 256u, 1048576u ) );
		const size_t tblBytes = size_t( tablePow2 ) * sizeof( uint32_t );
		const size_t actBytes = size_t( std::max( activeCount, 1u ) ) * sizeof( uint32_t );

		id<MTLBuffer> stStart = [device_ newBufferWithLength:tblBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> stEnd = [device_ newBufferWithLength:tblBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> stSlots = [device_ newBufferWithLength:actBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> stKeys = [device_ newBufferWithLength:actBytes options:MTLResourceStorageModeShared];

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromBuffer:cellStartBuf_ sourceOffset:0u toBuffer:stStart destinationOffset:0u size:tblBytes];
		[blit copyFromBuffer:cellEndBuf_ sourceOffset:0u toBuffer:stEnd destinationOffset:0u size:tblBytes];
		if ( activeCount > 0u ) {
			[blit copyFromBuffer:sortedSlotsBuf_
					 sourceOffset:0u
						 toBuffer:stSlots
				destinationOffset:0u
							 size:size_t( activeCount ) * sizeof( uint32_t )];
			[blit copyFromBuffer:sortedMortonKeysBuf_
					 sourceOffset:0u
						 toBuffer:stKeys
				destinationOffset:0u
							 size:size_t( activeCount ) * sizeof( uint32_t )];
		}
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			return false;
		}

		outCellStart.resize( tablePow2 );
		outCellEnd.resize( tablePow2 );
		std::memcpy( outCellStart.data(), stStart.contents, tblBytes );
		std::memcpy( outCellEnd.data(), stEnd.contents, tblBytes );
		outSortedSlots.resize( activeCount );
		outSortedMortonKeys.resize( activeCount );
		if ( activeCount > 0u ) {
			std::memcpy( outSortedSlots.data(), stSlots.contents, size_t( activeCount ) * sizeof( uint32_t ) );
			std::memcpy( outSortedMortonKeys.data(), stKeys.contents,
						 size_t( activeCount ) * sizeof( uint32_t ) );
		}
		return true;
	}

	// Exact hardware-reported MTLResource::allocatedSize VRAM audit.
	[[nodiscard]] FrontierVfxMemoryAudit auditVram() const noexcept {
		FrontierVfxMemoryAudit a{};
		a.maxParticles = cfg_.defaultMaxParticles;
		a.wboitWidth = cfg_.wboitWidth;
		a.wboitHeight = cfg_.wboitHeight;
		a.domResolution = cfg_.domResolution;

		if ( particlesBuf_ != nil ) {
			a.particlePoolBytes = particlesBuf_.allocatedSize;
		}
		for ( id<MTLBuffer> b :
			  { aliveIndicesBufs_[0], aliveIndicesBufs_[1], freeListBuf_, deadScratchBuf_ } ) {
			if ( b != nil ) {
				a.compactionAndFreeListBytes += b.allocatedSize;
			}
		}
		for ( id<MTLBuffer> b :
			  { freeListHdrBuf_, dispatchBlockBuf_, drawArgsBufs_[0], drawArgsBufs_[1], statsBuf_, modulesBuf_,
				emittersBufs_[0], emittersBufs_[1], emittersBufs_[2], aeroVorticesBuf_, aeroShockwavesBuf_,
				fluidFeedbackBuf_, quadIndexBuf_, dummyZeroBuf_, physModulesBuf_, physStatsBuf_ } ) {
			if ( b != nil ) {
				a.descriptorsAndIndirectBytes += b.allocatedSize;
			}
		}
		if ( wboitAccumTex_ != nil ) {
			a.wboitTargetsBytes += wboitAccumTex_.allocatedSize;
		}
		if ( wboitRevealTex_ != nil ) {
			a.wboitTargetsBytes += wboitRevealTex_.allocatedSize;
		}
		if ( domDepthTex_ != nil ) {
			a.domTargetsBytes += domDepthTex_.allocatedSize;
		}
		if ( domTransmittanceTex_ != nil ) {
			a.domTargetsBytes += domTransmittanceTex_.allocatedSize;
		}
		if ( thermoBuf_ != nil ) {
			a.thermoSidebandBytes = thermoBuf_.allocatedSize;
		}
		if ( orientBuf_ != nil ) {
			a.orientSidebandBytes = orientBuf_.allocatedSize;
		}
		for ( id<MTLBuffer> b :
			  { cellCountsBuf_, cellOffsetsBuf_, cellStartBuf_, cellEndBuf_, blockSumsBuf_, particleMortonBuf_,
				particleBucketOffBuf_, sortedSlotsBuf_, sortedMortonKeysBuf_, demOmegaBuf_, demVelOutBuf_,
				demOmegaOutBuf_, pbfOldPosBuf_, pbfLambdaDensityBuf_, pbfDeltaPosBuf_, pbfVelScratchBuf_,
				coalesceClaimBuf_, coalescePartnerBuf_ } ) {
			if ( b != nil ) {
				a.spatialHashAndSolverBytes += b.allocatedSize;
			}
		}
		for ( id<MTLBuffer> b : { depositRingBuf_, depositHdrBuf_, depositContactsBuf_ } ) {
			if ( b != nil ) {
				a.surfaceDepositRingBytes += b.allocatedSize;
			}
		}
		return finalizeMemoryAudit( a );
	}

	const CoupledOitGpuVfxConfig& config() const noexcept { return cfg_; }
	id<MTLBuffer> particleBuffer() const noexcept { return particlesBuf_; }
	id<MTLBuffer> activeAliveIndicesBuffer() const noexcept { return aliveIndicesBufs_[pingPong_]; }
	id<MTLBuffer> activeDrawArgsBuffer() const noexcept { return drawArgsBufs_[pingPong_]; }
	id<MTLBuffer> thermoSidebandBuffer() const noexcept { return thermoBuf_; }
	id<MTLBuffer> orientSidebandBuffer() const noexcept { return orientBuf_; }
	id<MTLBuffer> surfaceDepositRingBuffer() const noexcept { return depositRingBuf_; }
	id<MTLBuffer> surfaceDepositHeaderBuffer() const noexcept { return depositHdrBuf_; }
	id<MTLTexture> wboitAccumTexture() const noexcept { return wboitAccumTex_; }
	id<MTLTexture> wboitRevealTexture() const noexcept { return wboitRevealTex_; }
	id<MTLTexture> domDepthTexture() const noexcept { return domDepthTex_; }
	id<MTLTexture> domTransmittanceTexture() const noexcept { return domTransmittanceTex_; }
	size_t specializedPipelineCount() const noexcept { return specializedStepPsos_.size(); }

private:
	struct SpecializedPsoEntry {
		uint32_t stageMask = 0u;
		id<MTLComputePipelineState> pso = nil;
	};

	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool buildComputePipeline( NSString* fnName, MTLFunctionConstantValues* constants,
							   __strong id<MTLComputePipelineState>& outPso, std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = ( constants != nil )
								 ? [library_ newFunctionWithName:fnName constantValues:constants error:&err]
								 : [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing or failed specializing FrontierVfx Metal kernel", err );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed compiling FrontierVfx compute pipeline", err );
			return false;
		}
		return true;
	}

	void encodeSpatialHashBuild( id<MTLComputeCommandEncoder> enc, const FrontierSimUniforms& u,
								 const FrontierPhysicsUniforms& physU, id<MTLBuffer> aliveInBuf,
								 bool clearCoalesce ) {
		const uint32_t tableSize = physU.spatialHashTableSize;
		const uint32_t numBlocks = physU.spatialHashNumBlocks;
		const uint32_t clearFlag = ( clearCoalesce && coalesceClaimBuf_ != nil ) ? 1u : 0u;
		id<MTLBuffer> coalBound = ( coalesceClaimBuf_ != nil ) ? coalesceClaimBuf_ : dummyZeroBuf_;

		[enc setComputePipelineState:psoHashClear_];
		[enc setBytes:&physU length:sizeof( physU ) atIndex:0];
		[enc setBuffer:cellCountsBuf_ offset:0 atIndex:1];
		[enc setBuffer:cellStartBuf_ offset:0 atIndex:2];
		[enc setBuffer:cellEndBuf_ offset:0 atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( numBlocks, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoHashCount_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
		[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:2];
		[enc setBuffer:particlesBuf_ offset:0 atIndex:3];
		[enc setBuffer:aliveInBuf offset:0 atIndex:4];
		[enc setBuffer:cellCountsBuf_ offset:0 atIndex:5];
		[enc setBuffer:particleMortonBuf_ offset:0 atIndex:6];
		[enc setBuffer:particleBucketOffBuf_ offset:0 atIndex:7];
		[enc setBuffer:coalBound offset:0 atIndex:8];
		[enc setBytes:&clearFlag length:sizeof( clearFlag ) atIndex:9];
		[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
							   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
							  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoHashScanBlocks_];
		[enc setBytes:&physU length:sizeof( physU ) atIndex:0];
		[enc setBuffer:cellCountsBuf_ offset:0 atIndex:1];
		[enc setBuffer:cellOffsetsBuf_ offset:0 atIndex:2];
		[enc setBuffer:blockSumsBuf_ offset:0 atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( numBlocks, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoHashScanTop_];
		[enc setBytes:&physU length:sizeof( physU ) atIndex:0];
		[enc setBuffer:blockSumsBuf_ offset:0 atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoHashScanFinalize_];
		[enc setBytes:&physU length:sizeof( physU ) atIndex:0];
		[enc setBuffer:cellCountsBuf_ offset:0 atIndex:1];
		[enc setBuffer:cellOffsetsBuf_ offset:0 atIndex:2];
		[enc setBuffer:blockSumsBuf_ offset:0 atIndex:3];
		[enc setBuffer:cellStartBuf_ offset:0 atIndex:4];
		[enc setBuffer:cellEndBuf_ offset:0 atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( ( tableSize + 255u ) / 256u, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoHashScatter_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBytes:&physU length:sizeof( physU ) atIndex:1];
		[enc setBuffer:dispatchBlockBuf_ offset:0 atIndex:2];
		[enc setBuffer:aliveInBuf offset:0 atIndex:3];
		[enc setBuffer:particleMortonBuf_ offset:0 atIndex:4];
		[enc setBuffer:particleBucketOffBuf_ offset:0 atIndex:5];
		[enc setBuffer:cellOffsetsBuf_ offset:0 atIndex:6];
		[enc setBuffer:sortedSlotsBuf_ offset:0 atIndex:7];
		[enc setBuffer:sortedMortonKeysBuf_ offset:0 atIndex:8];
		[enc dispatchThreadgroupsWithIndirectBuffer:dispatchBlockBuf_
							   indirectBufferOffset:offsetof( FrontierStepDispatchBlock, stepDispatch )
							  threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
	}

	id<MTLComputePipelineState> getOrBuildStepPipeline( uint32_t stageMask, std::string* errorOut ) {
		for ( const auto& entry : specializedStepPsos_ ) {
			if ( entry.stageMask == stageMask ) {
				return entry.pso;
			}
		}
		MTLFunctionConstantValues* vals = [MTLFunctionConstantValues new];
		for ( uint32_t bit = 0u; bit < 16u; ++bit ) {
			bool flag = ( ( stageMask & ( 1u << bit ) ) != 0u );
			[vals setConstantValue:&flag type:MTLDataTypeBool atIndex:bit];
		}
		id<MTLComputePipelineState> pso = nil;
		if ( !buildComputePipeline( @"frontierVfxStepCompactKernel", vals, pso, errorOut ) ) {
			return nil;
		}
		specializedStepPsos_.push_back( SpecializedPsoEntry{ stageMask, pso } );
		return pso;
	}

	bool buildRenderPipelines( std::string* errorOut ) {
		NSError* err = nil;

		// 1. DOM Front-Surface Depth Prepass
		id<MTLFunction> domVert = [library_ newFunctionWithName:@"frontierVfxDomDepthVertex"];
		id<MTLFunction> domDepthFrag = [library_ newFunctionWithName:@"frontierVfxDomDepthFragment"];
		id<MTLFunction> domAccumFrag = [library_ newFunctionWithName:@"frontierVfxDomAccumFragment"];
		MTLFunctionConstantValues* wboitVals = [MTLFunctionConstantValues new];
		bool orientVertFlag = cfg_.enableOrientSideband;
		[wboitVals setConstantValue:&orientVertFlag type:MTLDataTypeBool atIndex:13];
		id<MTLFunction> wboitVert =
			[library_ newFunctionWithName:@"frontierVfxWboitVertex" constantValues:wboitVals error:&err];
		id<MTLFunction> wboitFrag = [library_ newFunctionWithName:@"frontierVfxWboitFragment"];
		if ( !domVert || !domDepthFrag || !domAccumFrag || !wboitVert || !wboitFrag ) {
			setError( errorOut, "Missing DOM or WBOIT Metal render shader functions", err );
			return false;
		}

		MTLRenderPipelineDescriptor* dDesc = [MTLRenderPipelineDescriptor new];
		dDesc.vertexFunction = domVert;
		dDesc.fragmentFunction = domDepthFrag;
		dDesc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
		rpsoDomDepth_ = [device_ newRenderPipelineStateWithDescriptor:dDesc error:&err];
		if ( rpsoDomDepth_ == nil ) {
			setError( errorOut, "Failed compiling DOM depth render pipeline", err );
			return false;
		}

		MTLDepthStencilDescriptor* dsDesc = [MTLDepthStencilDescriptor new];
		dsDesc.depthCompareFunction = MTLCompareFunctionLess;
		dsDesc.depthWriteEnabled = YES;
		dssDomDepthWrite_ = [device_ newDepthStencilStateWithDescriptor:dsDesc];

		// 2. DOM 4-Layer Cumulative Optical Depth (RGBA16F, additive ONE + ONE)
		MTLRenderPipelineDescriptor* aDesc = [MTLRenderPipelineDescriptor new];
		aDesc.vertexFunction = domVert;
		aDesc.fragmentFunction = domAccumFrag;
		aDesc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
		aDesc.colorAttachments[0].blendingEnabled = YES;
		aDesc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
		aDesc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
		aDesc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
		aDesc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOne;
		aDesc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
		aDesc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOne;
		rpsoDomAccum_ = [device_ newRenderPipelineStateWithDescriptor:aDesc error:&err];
		if ( rpsoDomAccum_ == nil ) {
			setError( errorOut, "Failed compiling DOM optical depth accumulation pipeline", err );
			return false;
		}

		// 3. WBOIT MRT Render Pipeline (Attachment 0: RGBA16F additive; Attachment 1: R8Unorm multiplicative
		// reveal)
		MTLRenderPipelineDescriptor* wDesc = [MTLRenderPipelineDescriptor new];
		wDesc.vertexFunction = wboitVert;
		wDesc.fragmentFunction = wboitFrag;

		wDesc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
		wDesc.colorAttachments[0].blendingEnabled = YES;
		wDesc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
		wDesc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
		wDesc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
		wDesc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOne;
		wDesc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
		wDesc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOne;

		wDesc.colorAttachments[1].pixelFormat = MTLPixelFormatR8Unorm;
		wDesc.colorAttachments[1].blendingEnabled = YES;
		wDesc.colorAttachments[1].rgbBlendOperation = MTLBlendOperationAdd;
		wDesc.colorAttachments[1].alphaBlendOperation = MTLBlendOperationAdd;
		wDesc.colorAttachments[1].sourceRGBBlendFactor = MTLBlendFactorZero;
		wDesc.colorAttachments[1].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceColor;
		wDesc.colorAttachments[1].sourceAlphaBlendFactor = MTLBlendFactorZero;
		wDesc.colorAttachments[1].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

		rpsoWboit_ = [device_ newRenderPipelineStateWithDescriptor:wDesc error:&err];
		if ( rpsoWboit_ == nil ) {
			setError( errorOut, "Failed compiling WBOIT MRT render pipeline", err );
			return false;
		}
		return true;
	}

	static void clearDomDepthOnly( id<MTLCommandBuffer> cmd, id<MTLTexture> depthTex ) {
		if ( cmd == nil || depthTex == nil ) {
			return;
		}
		MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
		rp.depthAttachment.texture = depthTex;
		rp.depthAttachment.loadAction = MTLLoadActionClear;
		rp.depthAttachment.storeAction = MTLStoreActionStore;
		rp.depthAttachment.clearDepth = 1.0;
		id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
		enc.label = @"FrontierVfx.ClearDomDepth";
		[enc endEncoding];
	}

	static void clearDomTexture( id<MTLCommandBuffer> cmd, id<MTLTexture> depthTex, id<MTLTexture> transTex ) {
		if ( cmd == nil ) {
			return;
		}
		if ( depthTex != nil ) {
			clearDomDepthOnly( cmd, depthTex );
		}
		if ( transTex != nil ) {
			MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
			rp.colorAttachments[0].texture = transTex;
			rp.colorAttachments[0].loadAction = MTLLoadActionClear;
			rp.colorAttachments[0].storeAction = MTLStoreActionStore;
			rp.colorAttachments[0].clearColor = MTLClearColorMake( 1.0, 1.0, 1.0, 1.0 );
			id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
			enc.label = @"FrontierVfx.ClearDomTrans";
			[enc endEncoding];
		}
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	CoupledOitGpuVfxConfig cfg_{};
	uint32_t pingPong_ = 0u;
	uint32_t moduleCount_ = 1u;
	uint32_t aeroVortexCount_ = 0u;
	uint32_t aeroShockwaveCount_ = 0u;

	id<MTLComputePipelineState> psoInitFreeList_ = nil;
	id<MTLComputePipelineState> psoPrepStep_ = nil;
	id<MTLComputePipelineState> psoReclaimDead_ = nil;
	id<MTLComputePipelineState> psoEmit_ = nil;
	id<MTLComputePipelineState> psoDomResolve_ = nil;
	id<MTLComputePipelineState> psoWboitComposite_ = nil;
	id<MTLComputePipelineState> psoHashClear_ = nil;
	id<MTLComputePipelineState> psoHashCount_ = nil;
	id<MTLComputePipelineState> psoHashScanBlocks_ = nil;
	id<MTLComputePipelineState> psoHashScanTop_ = nil;
	id<MTLComputePipelineState> psoHashScanFinalize_ = nil;
	id<MTLComputePipelineState> psoHashScatter_ = nil;
	id<MTLComputePipelineState> psoDemContact_ = nil;
	id<MTLComputePipelineState> psoDemApply_ = nil;
	id<MTLComputePipelineState> psoPbfPredict_ = nil;
	id<MTLComputePipelineState> psoPbfDensityLambda_ = nil;
	id<MTLComputePipelineState> psoPbfDeltaPos_ = nil;
	id<MTLComputePipelineState> psoPbfApplyDelta_ = nil;
	id<MTLComputePipelineState> psoPbfUpdateVel_ = nil;
	id<MTLComputePipelineState> psoPbfXsph_ = nil;
	id<MTLComputePipelineState> psoWeberMatch_ = nil;
	id<MTLComputePipelineState> psoWeberApply_ = nil;
	std::vector<SpecializedPsoEntry> specializedStepPsos_{};

	id<MTLRenderPipelineState> rpsoDomDepth_ = nil;
	id<MTLRenderPipelineState> rpsoDomAccum_ = nil;
	id<MTLRenderPipelineState> rpsoWboit_ = nil;
	id<MTLDepthStencilState> dssDomDepthWrite_ = nil;

	bool acquireEmitterRingSlot( id<MTLCommandBuffer> cmd, uint32_t& outSlot ) noexcept {
		if ( cmd == nil || emitterCompletionEvent_ == nil ) {
			return false;
		}
		const uint32_t slot = nextEmitterSlot_;
		const uint64_t needed = emitterSlotReadyTicket_[slot];
		const void* rawCmd = ( __bridge const void* )cmd;
		if ( needed > 0ull && emitterCompletionEvent_.signaledValue < needed ) {
			if ( emitterSlotCmdPtr_[slot] == rawCmd && cmd.status == MTLCommandBufferStatusNotEnqueued ) {
				return false;
			}
			if ( @available( macOS 12.0, * ) ) {
				const BOOL ok = [emitterCompletionEvent_ waitUntilSignaledValue:needed timeoutMS:5000ull];
				if ( !ok && emitterCompletionEvent_.signaledValue < needed ) {
					return false;
				}
			} else {
				const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( 5000 );
				while ( emitterCompletionEvent_.signaledValue < needed ) {
					if ( std::chrono::steady_clock::now() >= deadline ) {
						return false;
					}
					std::this_thread::yield();
				}
			}
		}
		outSlot = slot;
		return true;
	}

	void retireEmitterRingSlot( id<MTLCommandBuffer> cmd, uint32_t slot ) noexcept {
		if ( cmd == nil || emitterCompletionEvent_ == nil ) {
			return;
		}
		const uint64_t ticket = ++nextEmitterTicket_;
		[cmd encodeSignalEvent:emitterCompletionEvent_ value:ticket];
		emitterSlotReadyTicket_[slot] = ticket;
		emitterSlotCmdPtr_[slot] = ( __bridge const void* )cmd;
		nextEmitterSlot_ = ( slot + 1u ) % kMaxInFlightFrames;
	}

	id<MTLBuffer> particlesBuf_ = nil;
	std::array<id<MTLBuffer>, 2> aliveIndicesBufs_{};
	id<MTLBuffer> freeListBuf_ = nil;
	id<MTLBuffer> deadScratchBuf_ = nil;
	id<MTLBuffer> freeListHdrBuf_ = nil;
	id<MTLBuffer> dispatchBlockBuf_ = nil;
	std::array<id<MTLBuffer>, 2> drawArgsBufs_{};
	id<MTLBuffer> statsBuf_ = nil;
	id<MTLBuffer> modulesBuf_ = nil;
	std::array<id<MTLBuffer>, kMaxInFlightFrames> emittersBufs_{};
	id<MTLSharedEvent> emitterCompletionEvent_ = nil;
	uint64_t nextEmitterTicket_ = 0ull;
	uint32_t nextEmitterSlot_ = 0u;
	std::array<uint64_t, kMaxInFlightFrames> emitterSlotReadyTicket_{};
	std::array<const void*, kMaxInFlightFrames> emitterSlotCmdPtr_{};
	id<MTLBuffer> aeroVorticesBuf_ = nil;
	id<MTLBuffer> aeroShockwavesBuf_ = nil;
	id<MTLBuffer> fluidFeedbackBuf_ = nil;
	id<MTLBuffer> quadIndexBuf_ = nil;
	id<MTLBuffer> dummyZeroBuf_ = nil;

	// Opt-in Frontier Particle Physics Upgrade GPU buffers (strictly nil / 0 B when disabled)
	id<MTLBuffer> physModulesBuf_ = nil;
	id<MTLBuffer> physStatsBuf_ = nil;
	id<MTLBuffer> thermoBuf_ = nil;
	id<MTLBuffer> orientBuf_ = nil;
	id<MTLBuffer> cellCountsBuf_ = nil;
	id<MTLBuffer> cellOffsetsBuf_ = nil;
	id<MTLBuffer> cellStartBuf_ = nil;
	id<MTLBuffer> cellEndBuf_ = nil;
	id<MTLBuffer> blockSumsBuf_ = nil;
	id<MTLBuffer> particleMortonBuf_ = nil;
	id<MTLBuffer> particleBucketOffBuf_ = nil;
	id<MTLBuffer> sortedSlotsBuf_ = nil;
	id<MTLBuffer> sortedMortonKeysBuf_ = nil;
	id<MTLBuffer> demOmegaBuf_ = nil;
	id<MTLBuffer> demVelOutBuf_ = nil;
	id<MTLBuffer> demOmegaOutBuf_ = nil;
	id<MTLBuffer> pbfOldPosBuf_ = nil;
	id<MTLBuffer> pbfLambdaDensityBuf_ = nil;
	id<MTLBuffer> pbfDeltaPosBuf_ = nil;
	id<MTLBuffer> pbfVelScratchBuf_ = nil;
	id<MTLBuffer> coalesceClaimBuf_ = nil;
	id<MTLBuffer> coalescePartnerBuf_ = nil;
	id<MTLBuffer> depositRingBuf_ = nil;
	id<MTLBuffer> depositHdrBuf_ = nil;
	id<MTLBuffer> depositContactsBuf_ = nil;

	id<MTLTexture> wboitAccumTex_ = nil;
	id<MTLTexture> wboitRevealTex_ = nil;
	id<MTLTexture> domDepthTex_ = nil;
	id<MTLTexture> domTransmittanceTex_ = nil;
	id<MTLTexture> dummyDomDepthTex_ = nil;
	id<MTLTexture> dummyDomTransTex_ = nil;
	bool dummyDomDepthCleared_ = false;
};

#endif // __OBJC__

} // namespace engine::vfx::frontier
