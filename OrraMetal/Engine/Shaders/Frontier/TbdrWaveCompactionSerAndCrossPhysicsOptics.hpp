#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::shaders::frontier {

// ============================================================================
// 1. Strict Fail-Loudly Mirrored JSON Configuration Schema
//    OrraMetal/Engine/Config/Shaders/
//      tbdr_wave_compaction_ser_and_cross_physics_optics_config.json
// ============================================================================

struct TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig {
	bool enabled = true;
	uint32_t tileSizePx = kSerTileDimPx;
	uint32_t maxMaterialClasses = kSerMaxMaterialClasses;
	uint32_t maxTileImageblockBytes = kSerMaxTileImageblockBudgetBytes;
	uint32_t defaultViewportWidth = 128u;
	uint32_t defaultViewportHeight = 128u;
	uint32_t simdWaveWidth = kSerSimdWidth;
	bool enableVisibleFunctionTable = true;
	bool enableInlineRtShadows = true;
	bool enableInlineRtMicroReflections = true;
	float rtShadowRayBiasM = 0.002f;
	bool enableCrossPhysicsCoupler = true;
	float temperOxidePreExpNm2PerS = kSerTemperPreExpNm2PerS;
	float temperOxideActivationK = kSerTemperActivationK;
	float defaultBreakdownFieldVm = kSerDefaultAirBreakdownVm;
	float defaultFluorescenceScale = 1.0f;
	float defaultCoronaRadianceScale = 1.0f;
	float maxParityDelta = 1.0e-4f;
	float minCompactedCoherenceRatio = 0.90f;
	bool strictZeroAllocSteadyState = true;

	[[nodiscard]] bool operator==( const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& ) const noexcept =
		default;

	[[nodiscard]] constexpr uint32_t computeTilesX( uint32_t width ) const noexcept {
		return ( width + kSerTileDimPx - 1u ) / kSerTileDimPx;
	}

	[[nodiscard]] constexpr uint32_t computeTilesY( uint32_t height ) const noexcept {
		return ( height + kSerTileDimPx - 1u ) / kSerTileDimPx;
	}

	[[nodiscard]] constexpr uint32_t buildCompactionFlags() const noexcept {
		uint32_t flags = kSerFlagNone;
		if ( enableInlineRtShadows ) {
			flags |= kSerFlagEnableRtShadow;
		}
		if ( enableInlineRtMicroReflections ) {
			flags |= kSerFlagEnableRtMicroReflect;
		}
		if ( enableCrossPhysicsCoupler ) {
			flags |= kSerFlagEnableCrossPhysics;
		}
		if ( enableVisibleFunctionTable ) {
			flags |= kSerFlagEnableVftDispatch;
		}
		return flags;
	}

	[[nodiscard]] constexpr CrossPhysicsBatchUniformsGpu
	makeCrossPhysicsUniforms( uint32_t count, uint32_t overrideMask = kCrossPhysAll ) const noexcept {
		CrossPhysicsBatchUniformsGpu u{};
		u.count = count;
		u.flags = enableCrossPhysicsCoupler ? overrideMask : kCrossPhysNone;
		u.temperOxidePreExpNm2PerS = temperOxidePreExpNm2PerS;
		u.temperOxideActivationK = temperOxideActivationK;
		u.defaultBreakdownFieldVm = defaultBreakdownFieldVm;
		u.fluorescenceScale = defaultFluorescenceScale;
		u.coronaRadianceScale = defaultCoronaRadianceScale;
		u.reserved = 0u;
		return u;
	}

	[[nodiscard]] constexpr size_t estimatePipelineMemoryBytes( uint32_t width, uint32_t height,
																uint32_t materialCap = kSerMaxMaterialClasses,
																uint32_t crossPhysCap = 256u ) const noexcept {
		if ( !enabled || width == 0u || height == 0u ) {
			return 0u;
		}
		const size_t pixels = static_cast<size_t>( width ) * static_cast<size_t>( height );
		const size_t tiles =
			static_cast<size_t>( computeTilesX( width ) ) * static_cast<size_t>( computeTilesY( height ) );
		const size_t visBytes = pixels * sizeof( VisBufferSampleGpu );
		const size_t matBytes = static_cast<size_t>( std::max( materialCap, 1u ) ) *
								sizeof( WaveMaterialDescriptorGpu );
		const size_t tileRecBytes = tiles * sizeof( TileClassificationRecordGpu );
		const size_t offsetBytes = tiles * static_cast<size_t>( kSerMaxMaterialClasses ) * sizeof( uint32_t );
		const size_t numBlocks =
			std::max<size_t>( ( tiles + kSerPrefixBlockTiles - 1u ) / kSerPrefixBlockTiles, 1u );
		const size_t blockOffsetBytes =
			numBlocks * static_cast<size_t>( kSerMaxMaterialClasses ) * sizeof( uint32_t );
		const size_t queueBytes = pixels * sizeof( WaveCompactionPixelRecord );
		const size_t outBytes = 2u * pixels * sizeof( simd_float4 );
		const size_t visitBytes = pixels * sizeof( uint32_t );
		const size_t cpCap = static_cast<size_t>( std::max( crossPhysCap, 1u ) );
		const size_t crossBytes =
			cpCap * ( sizeof( CrossPhysicsOpticalInputGpu ) + sizeof( CrossPhysicsOpticalOutputGpu ) );
		const size_t ctrlBytes = sizeof( WaveCompactionSummaryGpu ) + sizeof( WaveRayStatsGpu );
		return visBytes + matBytes + tileRecBytes + offsetBytes + blockOffsetBytes + queueBytes + outBytes +
			   visitBytes + crossBytes + ctrlBytes;
	}

	[[nodiscard]] static engine::core::ConfigResult<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.tileSizePx = r.requireUint( "tile_size_px", kSerTileDimPx, kSerTileDimPx );
		cfg.maxMaterialClasses = r.requireUint( "max_material_classes", 1u, kSerMaxMaterialClasses );
		cfg.maxTileImageblockBytes =
			r.requireUint( "max_tile_imageblock_bytes", kTileImageblockBytes, kSerMaxTileImageblockBudgetBytes );
		cfg.defaultViewportWidth = r.requireUint( "default_viewport_width", 8u, 4096u );
		cfg.defaultViewportHeight = r.requireUint( "default_viewport_height", 8u, 4096u );
		cfg.simdWaveWidth = r.requireUint( "simd_wave_width", 16u, 64u );
		cfg.enableVisibleFunctionTable = r.requireBool( "enable_visible_function_table" );
		cfg.enableInlineRtShadows = r.requireBool( "enable_inline_rt_shadows" );
		cfg.enableInlineRtMicroReflections = r.requireBool( "enable_inline_rt_micro_reflections" );
		cfg.rtShadowRayBiasM = r.requireFloat( "rt_shadow_ray_bias_m", 1.0e-5f, 0.5f );
		cfg.enableCrossPhysicsCoupler = r.requireBool( "enable_cross_physics_coupler" );
		cfg.temperOxidePreExpNm2PerS = r.requireFloat( "temper_oxide_pre_exp_nm2_per_s", 1.0f, 1.0e10f );
		cfg.temperOxideActivationK = r.requireFloat( "temper_oxide_activation_k", 500.0f, 25000.0f );
		cfg.defaultBreakdownFieldVm = r.requireFloat( "default_breakdown_field_vm", 1.0e4f, 1.0e9f );
		cfg.defaultFluorescenceScale = r.requireFloat( "default_fluorescence_scale", 0.0f, 10.0f );
		cfg.defaultCoronaRadianceScale = r.requireFloat( "default_corona_radiance_scale", 0.0f, 10.0f );
		cfg.maxParityDelta = r.requireFloat( "max_parity_delta", 1.0e-7f, 1.0e-2f );
		cfg.minCompactedCoherenceRatio = r.requireFloat( "min_compacted_coherence_ratio", 0.5f, 1.0f );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>(
				std::move( st ).error() );
		}
		return engine::core::configOk<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>(
			"Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics" );
	}
};

// ============================================================================
// 2. SIMD Wave Coherence & 100% Pixel Bijection Telemetry (Zero-Allocation)
// ============================================================================

struct WaveCoherenceMetrics {
	uint32_t totalPixels = 0u;
	uint32_t totalWaves = 0u;
	uint32_t uniformWaves = 0u;
	float meanModalLaneCoherence = 0.0f;    // Mean over waves of (dominantClassLanes / activeLanes)
	float meanInverseUniqueClasses = 0.0f;  // Mean over waves of (1.0 / uniqueClassesInWave)
	float uniformWaveFraction = 0.0f;       // Fraction of SIMD waves with 100% single material class
	float meanUniqueClassesPerWave = 0.0f;
};

struct PixelBijectionReport {
	uint32_t expectedPixels = 0u;
	uint32_t queueSize = 0u;
	uint32_t visitedCount = 0u;
	uint32_t outOfBoundsCount = 0u;
	uint32_t queueMissingCount = 0u;
	uint32_t queueDuplicateCount = 0u;
	uint32_t visitMissingCount = 0u;
	uint32_t visitDuplicateCount = 0u;
	bool monotonicClassOrder = true;
	bool exactBijection = false;
};

[[nodiscard]] inline WaveCoherenceMetrics
computeUnsortedCoherence( std::span<const VisBufferSampleGpu> visBuffer,
						  uint32_t activeClassCount = kSerMaxMaterialClasses,
						  uint32_t simdWidth = kSerSimdWidth ) noexcept {
	WaveCoherenceMetrics m{};
	const uint32_t n = static_cast<uint32_t>( visBuffer.size() );
	const uint32_t wSize = std::max( simdWidth, 1u );
	const uint32_t classLimit = std::clamp( activeClassCount, 1u, kSerMaxMaterialClasses );
	if ( n == 0u ) {
		return m;
	}
	m.totalPixels = n;
	m.totalWaves = ( n + wSize - 1u ) / wSize;

	double sumModal = 0.0;
	double sumInvUnique = 0.0;
	double sumUnique = 0.0;
	std::array<uint32_t, kSerMaxMaterialClasses> counts{};

	for ( uint32_t w = 0u; w < m.totalWaves; ++w ) {
		counts.fill( 0u );
		const uint32_t start = w * wSize;
		const uint32_t end = std::min( start + wSize, n );
		const uint32_t activeLanes = end - start;
		for ( uint32_t i = start; i < end; ++i ) {
			const uint32_t cls = std::min( visBuffer[i].materialClassId, classLimit - 1u );
			++counts[cls];
		}
		uint32_t maxCount = 0u;
		uint32_t uniqueClasses = 0u;
		for ( uint32_t c = 0u; c < classLimit; ++c ) {
			if ( counts[c] > 0u ) {
				++uniqueClasses;
				if ( counts[c] > maxCount ) {
					maxCount = counts[c];
				}
			}
		}
		if ( uniqueClasses == 1u ) {
			++m.uniformWaves;
		}
		sumModal += static_cast<double>( maxCount ) / static_cast<double>( activeLanes );
		sumInvUnique += 1.0 / static_cast<double>( std::max( uniqueClasses, 1u ) );
		sumUnique += static_cast<double>( uniqueClasses );
	}

	const double invW = 1.0 / static_cast<double>( m.totalWaves );
	m.meanModalLaneCoherence = static_cast<float>( sumModal * invW );
	m.meanInverseUniqueClasses = static_cast<float>( sumInvUnique * invW );
	m.uniformWaveFraction = static_cast<float>( static_cast<double>( m.uniformWaves ) * invW );
	m.meanUniqueClassesPerWave = static_cast<float>( sumUnique * invW );
	return m;
}

[[nodiscard]] inline WaveCoherenceMetrics
computeCompactedCoherence( std::span<const WaveCompactionPixelRecord> compactedQueue,
						   uint32_t activeClassCount = kSerMaxMaterialClasses,
						   uint32_t simdWidth = kSerSimdWidth ) noexcept {
	WaveCoherenceMetrics m{};
	const uint32_t n = static_cast<uint32_t>( compactedQueue.size() );
	const uint32_t wSize = std::max( simdWidth, 1u );
	const uint32_t classLimit = std::clamp( activeClassCount, 1u, kSerMaxMaterialClasses );
	if ( n == 0u ) {
		return m;
	}
	m.totalPixels = n;
	m.totalWaves = ( n + wSize - 1u ) / wSize;

	double sumModal = 0.0;
	double sumInvUnique = 0.0;
	double sumUnique = 0.0;
	std::array<uint32_t, kSerMaxMaterialClasses> counts{};

	for ( uint32_t w = 0u; w < m.totalWaves; ++w ) {
		counts.fill( 0u );
		const uint32_t start = w * wSize;
		const uint32_t end = std::min( start + wSize, n );
		const uint32_t activeLanes = end - start;
		for ( uint32_t i = start; i < end; ++i ) {
			const uint32_t cls = std::min( compactedQueue[i].materialClassId, classLimit - 1u );
			++counts[cls];
		}
		uint32_t maxCount = 0u;
		uint32_t uniqueClasses = 0u;
		for ( uint32_t c = 0u; c < classLimit; ++c ) {
			if ( counts[c] > 0u ) {
				++uniqueClasses;
				if ( counts[c] > maxCount ) {
					maxCount = counts[c];
				}
			}
		}
		if ( uniqueClasses == 1u ) {
			++m.uniformWaves;
		}
		sumModal += static_cast<double>( maxCount ) / static_cast<double>( activeLanes );
		sumInvUnique += 1.0 / static_cast<double>( std::max( uniqueClasses, 1u ) );
		sumUnique += static_cast<double>( uniqueClasses );
	}

	const double invW = 1.0 / static_cast<double>( m.totalWaves );
	m.meanModalLaneCoherence = static_cast<float>( sumModal * invW );
	m.meanInverseUniqueClasses = static_cast<float>( sumInvUnique * invW );
	m.uniformWaveFraction = static_cast<float>( static_cast<double>( m.uniformWaves ) * invW );
	m.meanUniqueClassesPerWave = static_cast<float>( sumUnique * invW );
	return m;
}

[[nodiscard]] inline PixelBijectionReport
verifyPixelBijection( std::span<const WaveCompactionPixelRecord> compactedQueue,
					  std::span<const uint32_t> visitCounts,
					  uint32_t width,
					  uint32_t height,
					  std::span<uint32_t> scratchSeen ) noexcept {
	PixelBijectionReport rep{};
	const uint32_t total = width * height;
	rep.expectedPixels = total;
	rep.queueSize = static_cast<uint32_t>( compactedQueue.size() );
	if ( scratchSeen.size() < total ) {
		rep.exactBijection = false;
		return rep;
	}
	for ( uint32_t i = 0u; i < total; ++i ) {
		scratchSeen[i] = 0u;
	}

	uint32_t prevClass = 0u;
	for ( uint32_t i = 0u; i < rep.queueSize; ++i ) {
		const WaveCompactionPixelRecord& rec = compactedQueue[i];
		if ( i > 0u && rec.materialClassId < prevClass ) {
			rep.monotonicClassOrder = false;
		}
		prevClass = rec.materialClassId;
		if ( rec.pixelX >= width || rec.pixelY >= height ) {
			++rep.outOfBoundsCount;
			continue;
		}
		const uint32_t idx = rec.pixelY * width + rec.pixelX;
		++scratchSeen[idx];
	}

	for ( uint32_t i = 0u; i < total; ++i ) {
		if ( scratchSeen[i] == 0u ) {
			++rep.queueMissingCount;
		} else if ( scratchSeen[i] > 1u ) {
			rep.queueDuplicateCount += ( scratchSeen[i] - 1u );
		}
		if ( i < visitCounts.size() ) {
			rep.visitedCount += visitCounts[i];
			if ( visitCounts[i] == 0u ) {
				++rep.visitMissingCount;
			} else if ( visitCounts[i] > 1u ) {
				rep.visitDuplicateCount += ( visitCounts[i] - 1u );
			}
		} else {
			++rep.visitMissingCount;
		}
	}

	rep.exactBijection = ( rep.queueSize == total ) && ( rep.visitedCount == total ) &&
						 ( rep.outOfBoundsCount == 0u ) && ( rep.queueMissingCount == 0u ) &&
						 ( rep.queueDuplicateCount == 0u ) && ( rep.visitMissingCount == 0u ) &&
						 ( rep.visitDuplicateCount == 0u ) && rep.monotonicClassOrder;
	return rep;
}

// ============================================================================
// 3. Live Cross-Physics Optical Coupler Host API (Zero Steady-State Allocs)
// ============================================================================

class CrossPhysicsOpticCoupler {
public:
	[[nodiscard]] static CrossPhysicsOpticalInputGpu makeNeutralInput() noexcept {
		CrossPhysicsOpticalInputGpu in{};
		in.peakTemperatureC = 20.0f;
		in.thermalDwellSec = 0.0f;
		in.existingOxideNm = 0.0f;
		in.viewCosTheta = 1.0f;
		in.principalStressDiffPa = 0.0f;
		in.stressOpticCoeffPerPa = 3.5e-11f;
		in.opticalPathThicknessM = 0.005f;
		in.polarizerAzimuthRad = 0.25f * kSerPi;
		in.modalDisplacementM = 0.0f;
		in.modalFrequencyHz = 0.0f;
		in.wavePhaseSec = 0.0f;
		in.surfaceWaveSpeedMps = 0.35f;
		in.electricFieldVm = 0.0f;
		in.breakdownFieldVm = kSerDefaultAirBreakdownVm;
		in.fluorescenceQuantumYield = 0.0f;
		in.humidity01 = 0.0f;
		in.worldPosAndRoughness = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.25f );
		in.baseNormalAndPad = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
		in.couplingMask = kCrossPhysAll;
		in.oxideIor = kSerDefaultOxideIor;
		in.substrateIorN = kSerDefaultSteelIorN;
		in.substrateIorK = kSerDefaultSteelIorK;
		return in;
	}

	[[nodiscard]] static CrossPhysicsOpticalOutputGpu
	evaluateSample( const CrossPhysicsOpticalInputGpu& input,
					const CrossPhysicsBatchUniformsGpu& uniforms ) noexcept {
		return evaluateCrossPhysicsOpticalCoupling( input, uniforms );
	}

	static void evaluateBatch( std::span<const CrossPhysicsOpticalInputGpu> inputs,
							   std::span<CrossPhysicsOpticalOutputGpu> outputs,
							   const CrossPhysicsBatchUniformsGpu& uniforms ) noexcept {
		const size_t n = std::min( inputs.size(), outputs.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = evaluateCrossPhysicsOpticalCoupling( inputs[i], uniforms );
		}
	}
};

// ============================================================================
// 4. Analytical CPU Ray-Triangle Occluder Oracle (Mirrors Metal RT Intersector)
// ============================================================================

struct CpuTriangleOccluder {
	std::span<const simd_float4> vertices{};
	std::span<const uint32_t> indices{};

	[[nodiscard]] bool intersectRay( simd_float3 origin, simd_float3 dir, float minDist, float maxDist,
									 bool acceptAny, float& outHitDist ) const noexcept {
		ORRA_SER_NO_FP_CONTRACT
		const size_t triCount = indices.size() / 3u;
		bool hit = false;
		float bestT = maxDist;
		for ( size_t t = 0u; t < triCount; ++t ) {
			const uint32_t i0 = indices[3u * t + 0u];
			const uint32_t i1 = indices[3u * t + 1u];
			const uint32_t i2 = indices[3u * t + 2u];
			if ( i0 >= vertices.size() || i1 >= vertices.size() || i2 >= vertices.size() ) {
				continue;
			}
			const simd_float3 v0 = simd_make_float3( vertices[i0].x, vertices[i0].y, vertices[i0].z );
			const simd_float3 v1 = simd_make_float3( vertices[i1].x, vertices[i1].y, vertices[i1].z );
			const simd_float3 v2 = simd_make_float3( vertices[i2].x, vertices[i2].y, vertices[i2].z );

			const simd_float3 e1 = v1 - v0;
			const simd_float3 e2 = v2 - v0;
			const simd_float3 pvec = simd_cross( dir, e2 );
			const float det = simd_dot( e1, pvec );
			if ( std::fabs( det ) < 1.0e-8f ) {
				continue;
			}
			const float invDet = 1.0f / det;
			const simd_float3 tvec = origin - v0;
			const float u = simd_dot( tvec, pvec ) * invDet;
			if ( u < 0.0f || u > 1.0f ) {
				continue;
			}
			const simd_float3 qvec = simd_cross( tvec, e1 );
			const float v = simd_dot( dir, qvec ) * invDet;
			if ( v < 0.0f || ( u + v ) > 1.0f ) {
				continue;
			}
			const float dist = simd_dot( e2, qvec ) * invDet;
			if ( dist >= minDist && dist <= bestT ) {
				hit = true;
				bestT = dist;
				if ( acceptAny ) {
					outHitDist = bestT;
					return true;
				}
			}
		}
		if ( hit ) {
			outHitDist = bestT;
		}
		return hit;
	}
};

// ============================================================================
// 5. Pure C++20 Zero-Allocation CPU Reference Engine
// ============================================================================

class TbdrWaveCompactionSerCpuEngine {
public:
	void prepare( const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& cfg, uint32_t width,
				  uint32_t height ) {
		cfg_ = cfg;
		if ( !cfg.enabled || width == 0u || height == 0u ) {
			release();
			return;
		}
		width_ = width;
		height_ = height;
		tilesX_ = cfg.computeTilesX( width );
		tilesY_ = cfg.computeTilesY( height );
		const size_t totalPixels = static_cast<size_t>( width_ ) * static_cast<size_t>( height_ );
		const size_t totalTiles = static_cast<size_t>( tilesX_ ) * static_cast<size_t>( tilesY_ );

		tileRecords_.assign( totalTiles, TileClassificationRecordGpu{} );
		tileClassBaseOffsets_.assign( totalTiles * kSerMaxMaterialClasses, 0u );
		compactedQueue_.assign( totalPixels, WaveCompactionPixelRecord{} );
		visitCounts_.assign( totalPixels, 0u );
		compactedShaded_.assign( totalPixels, simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ) );
		naiveShaded_.assign( totalPixels, simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ) );
		scratchSeen_.assign( totalPixels, 0u );
		summary_ = WaveCompactionSummaryGpu{};
		rayStats_ = WaveRayStatsGpu{};
	}

	void release() noexcept {
		width_ = 0u;
		height_ = 0u;
		tilesX_ = 0u;
		tilesY_ = 0u;
		std::vector<TileClassificationRecordGpu>().swap( tileRecords_ );
		std::vector<uint32_t>().swap( tileClassBaseOffsets_ );
		std::vector<WaveCompactionPixelRecord>().swap( compactedQueue_ );
		std::vector<uint32_t>().swap( visitCounts_ );
		std::vector<simd_float4>().swap( compactedShaded_ );
		std::vector<simd_float4>().swap( naiveShaded_ );
		std::vector<uint32_t>().swap( scratchSeen_ );
		summary_ = WaveCompactionSummaryGpu{};
		rayStats_ = WaveRayStatsGpu{};
	}

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		return tileRecords_.capacity() * sizeof( TileClassificationRecordGpu ) +
			   tileClassBaseOffsets_.capacity() * sizeof( uint32_t ) +
			   compactedQueue_.capacity() * sizeof( WaveCompactionPixelRecord ) +
			   visitCounts_.capacity() * sizeof( uint32_t ) +
			   compactedShaded_.capacity() * sizeof( simd_float4 ) +
			   naiveShaded_.capacity() * sizeof( simd_float4 ) +
			   scratchSeen_.capacity() * sizeof( uint32_t );
	}

	// Steady-state 0-allocation full 3-pass TBDR wave compaction + VFT + inline RT + cross-physics.
	void executeCompactedPipeline( const WaveCompactionUniformsGpu& u,
								   std::span<const VisBufferSampleGpu> visBuffer,
								   std::span<const WaveMaterialDescriptorGpu> materials,
								   std::span<const CrossPhysicsOpticalInputGpu> crossInputs,
								   const CrossPhysicsBatchUniformsGpu& crossUniforms,
								   const CpuTriangleOccluder* occluder = nullptr ) noexcept {
		if ( !cfg_.enabled || width_ == 0u || height_ == 0u ) {
			return;
		}
		const uint32_t totalPixels = width_ * height_;
		const uint32_t totalTiles = tilesX_ * tilesY_;
		const uint32_t classLimit = std::clamp( u.activeClassCount, 1u, kSerMaxMaterialClasses );

		std::fill_n( visitCounts_.data(), totalPixels, 0u );
		rayStats_ = WaveRayStatsGpu{};

		// Pass 1: 8x8 tile classification
		for ( uint32_t ty = 0u; ty < tilesY_; ++ty ) {
			for ( uint32_t tx = 0u; tx < tilesX_; ++tx ) {
				const uint32_t tileIdx = ty * tilesX_ + tx;
				TileClassificationRecordGpu rec{};
				rec.tileX = tx;
				rec.tileY = ty;
				rec.tileIndex = tileIdx;
				for ( uint32_t ly = 0u; ly < kSerTileDimPx; ++ly ) {
					const uint32_t py = ty * kSerTileDimPx + ly;
					if ( py >= height_ ) {
						continue;
					}
					for ( uint32_t lx = 0u; lx < kSerTileDimPx; ++lx ) {
						const uint32_t px = tx * kSerTileDimPx + lx;
						if ( px >= width_ ) {
							continue;
						}
						const uint32_t cls = std::min( visBuffer[py * width_ + px].materialClassId,
													   classLimit - 1u );
						++rec.classCounts[cls];
					}
				}
				uint32_t domCount = 0u;
				for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
					const uint32_t cnt = rec.classCounts[c];
					rec.totalTilePixels += cnt;
					if ( cnt > 0u ) {
						rec.materialBitmask |= ( 1u << c );
						++rec.uniqueClassCount;
						if ( cnt > domCount ) {
							domCount = cnt;
							rec.dominantClassId = c;
						}
					}
				}
				tileRecords_[tileIdx] = rec;
			}
		}

		// Pass 2A: Deterministic exclusive prefix sums across tiles & classes
		summary_ = WaveCompactionSummaryGpu{};
		std::array<uint32_t, kSerMaxMaterialClasses> globalCounts{};
		for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
			uint32_t running = 0u;
			for ( uint32_t t = 0u; t < totalTiles; ++t ) {
				tileClassBaseOffsets_[t * kSerMaxMaterialClasses + c] = running;
				running += tileRecords_[t].classCounts[c];
			}
			globalCounts[c] = running;
		}
		uint32_t runningGlobal = 0u;
		for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
			summary_.globalClassCounts[c] = globalCounts[c];
			summary_.globalClassOffsets[c] = runningGlobal;
			runningGlobal += globalCounts[c];
			if ( globalCounts[c] > 0u ) {
				++summary_.activeClassesUsed;
				const uint32_t waves = ( globalCounts[c] + kSerSimdWidth - 1u ) / kSerSimdWidth;
				summary_.maxClassWaveCount = std::max( summary_.maxClassWaveCount, waves );
			}
		}
		summary_.totalPixels = runningGlobal;
		summary_.totalTiles = totalTiles;
		summary_.totalSimdWaves = ( runningGlobal + kSerSimdWidth - 1u ) / kSerSimdWidth;
		summary_.tileImageblockBytes = kTileImageblockBytes;
		for ( uint32_t c = 0u; c < kSerMaxMaterialClasses; ++c ) {
			const uint32_t base = summary_.globalClassOffsets[c];
			for ( uint32_t t = 0u; t < totalTiles; ++t ) {
				tileClassBaseOffsets_[t * kSerMaxMaterialClasses + c] += base;
			}
		}

		// Pass 2B: Deterministic 8x8 tile wave compaction
		std::array<uint32_t, kSerMaxMaterialClasses> localCursor{};
		for ( uint32_t ty = 0u; ty < tilesY_; ++ty ) {
			for ( uint32_t tx = 0u; tx < tilesX_; ++tx ) {
				const uint32_t tileIdx = ty * tilesX_ + tx;
				localCursor.fill( 0u );
				for ( uint32_t ly = 0u; ly < kSerTileDimPx; ++ly ) {
					const uint32_t py = ty * kSerTileDimPx + ly;
					if ( py >= height_ ) {
						continue;
					}
					for ( uint32_t lx = 0u; lx < kSerTileDimPx; ++lx ) {
						const uint32_t px = tx * kSerTileDimPx + lx;
						if ( px >= width_ ) {
							continue;
						}
						const uint32_t cls = std::min( visBuffer[py * width_ + px].materialClassId,
													   classLimit - 1u );
						const uint32_t rank = localCursor[cls]++;
						const uint32_t dst = tileClassBaseOffsets_[tileIdx * kSerMaxMaterialClasses + cls] + rank;
						WaveCompactionPixelRecord rec{};
						rec.pixelX = px;
						rec.pixelY = py;
						rec.materialClassId = cls;
						rec.tileIndexAndRank = ( tileIdx << 8u ) | ( rank & 0xFFu );
						compactedQueue_[dst] = rec;
					}
				}
			}
		}

		// Pass 3: Coherent wave shading + analytical RT query + cross-physics coupler
		for ( uint32_t i = 0u; i < totalPixels; ++i ) {
			const WaveCompactionPixelRecord& rec = compactedQueue_[i];
			const uint32_t pixelIdx = rec.pixelY * width_ + rec.pixelX;
			compactedShaded_[pixelIdx] =
				shadeSinglePixelCpu( visBuffer[pixelIdx], u, materials, crossInputs, crossUniforms, occluder,
									 true );
			++visitCounts_[pixelIdx];
		}
	}

	void executeUnsortedReference( const WaveCompactionUniformsGpu& u,
								   std::span<const VisBufferSampleGpu> visBuffer,
								   std::span<const WaveMaterialDescriptorGpu> materials,
								   std::span<const CrossPhysicsOpticalInputGpu> crossInputs,
								   const CrossPhysicsBatchUniformsGpu& crossUniforms,
								   const CpuTriangleOccluder* occluder = nullptr ) noexcept {
		if ( !cfg_.enabled || width_ == 0u || height_ == 0u ) {
			return;
		}
		const uint32_t totalPixels = width_ * height_;
		for ( uint32_t i = 0u; i < totalPixels; ++i ) {
			naiveShaded_[i] = shadeSinglePixelCpu( visBuffer[i], u, materials, crossInputs, crossUniforms,
												   occluder, false );
		}
	}

	[[nodiscard]] std::span<const TileClassificationRecordGpu> tileRecords() const noexcept {
		return tileRecords_;
	}
	[[nodiscard]] std::span<const WaveCompactionPixelRecord> compactedQueue() const noexcept {
		return compactedQueue_;
	}
	[[nodiscard]] std::span<const uint32_t> visitCounts() const noexcept { return visitCounts_; }
	[[nodiscard]] std::span<const simd_float4> compactedShaded() const noexcept { return compactedShaded_; }
	[[nodiscard]] std::span<const simd_float4> naiveShaded() const noexcept { return naiveShaded_; }
	[[nodiscard]] std::span<uint32_t> scratchSeen() noexcept { return scratchSeen_; }
	[[nodiscard]] const WaveCompactionSummaryGpu& summary() const noexcept { return summary_; }
	[[nodiscard]] const WaveRayStatsGpu& rayStats() const noexcept { return rayStats_; }

private:
	[[nodiscard]] simd_float4 shadeSinglePixelCpu( const VisBufferSampleGpu& vis,
												   const WaveCompactionUniformsGpu& u,
												   std::span<const WaveMaterialDescriptorGpu> materials,
												   std::span<const CrossPhysicsOpticalInputGpu> crossInputs,
												   const CrossPhysicsBatchUniformsGpu& crossUniforms,
												   const CpuTriangleOccluder* occluder,
												   bool recordStats ) noexcept {
		ORRA_SER_NO_FP_CONTRACT
		if ( ( vis.flags & kVisSampleFlagValid ) == 0u || materials.empty() ) {
			return simd_make_float4( u.skyColorAndRayBias.x, u.skyColorAndRayBias.y, u.skyColorAndRayBias.z,
									 1.0f );
		}
		const uint32_t matSlot =
			std::min( vis.materialSlotId, static_cast<uint32_t>( materials.size() - 1u ) );
		const WaveMaterialDescriptorGpu mat = materials[matSlot];

		CrossPhysicsOpticalOutputGpu crossOut{};
		crossOut.temperReflectanceAndOxideNm = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.0f );
		crossOut.perturbedNormalAndShimmer = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
		crossOut.combinedTintAndRoughness = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.5f );
		bool hasCross = false;
		if ( ( u.flags & kSerFlagEnableCrossPhysics ) != 0u &&
			 ( vis.flags & kVisSampleFlagCrossPhysics ) != 0u &&
			 vis.crossPhysicsIdx != kSerInvalidCrossPhysicsIdx &&
			 vis.crossPhysicsIdx < crossInputs.size() ) {
			crossOut = evaluateCrossPhysicsOpticalCoupling( crossInputs[vis.crossPhysicsIdx], crossUniforms );
			hasCross = true;
		}

		const simd_float3 worldPos =
			simd_make_float3( vis.worldPosAndDepth.x, vis.worldPosAndDepth.y, vis.worldPosAndDepth.z );
		const simd_float3 N = ser_detail::sSafeNormalize3(
			hasCross ? simd_make_float3( crossOut.perturbedNormalAndShimmer.x,
										 crossOut.perturbedNormalAndShimmer.y,
										 crossOut.perturbedNormalAndShimmer.z )
					 : simd_make_float3( vis.normalAndRoughness.x, vis.normalAndRoughness.y,
										 vis.normalAndRoughness.z ) );
		const simd_float3 camPos =
			simd_make_float3( u.cameraPosAndTime.x, u.cameraPosAndTime.y, u.cameraPosAndTime.z );
		const simd_float3 V = ser_detail::sSafeNormalize3( camPos - worldPos );
		const simd_float3 L = ser_detail::sSafeNormalize3(
			simd_make_float3( u.lightDirAndIntensity.x, u.lightDirAndIntensity.y, u.lightDirAndIntensity.z ) );

		float shadowVis = 1.0f;
		float reflectVis = 1.0f;
		if ( occluder != nullptr && !occluder->indices.empty() ) {
			const float bias = std::max( u.skyColorAndRayBias.w, 1.0e-4f );
			const simd_float3 origin = worldPos + N * bias;
			if ( ( u.flags & kSerFlagEnableRtShadow ) != 0u &&
				 ( vis.flags & kVisSampleFlagReceiveShadow ) != 0u ) {
				float hitDist = 0.0f;
				if ( occluder->intersectRay( origin, L, bias, 1.0e4f, true, hitDist ) ) {
					shadowVis = 0.0f;
					if ( recordStats ) {
						++rayStats_.shadowHits;
					}
				} else if ( recordStats ) {
					++rayStats_.shadowMisses;
				}
			}
			if ( ( u.flags & kSerFlagEnableRtMicroReflect ) != 0u &&
				 ( vis.flags & kVisSampleFlagMicroReflect ) != 0u ) {
				const simd_float3 negV = -V;
				const simd_float3 reflDir =
					ser_detail::sSafeNormalize3( negV - 2.0f * ser_detail::sDot3( negV, N ) * N );
				float hitDist = 0.0f;
				if ( occluder->intersectRay( origin, reflDir, bias, 1.0e4f, false, hitDist ) ) {
					reflectVis = std::clamp( hitDist * 0.1f, 0.15f, 0.85f );
					if ( recordStats ) {
						++rayStats_.reflectHits;
					}
				} else if ( recordStats ) {
					++rayStats_.reflectMisses;
				}
			}
		}

		const WaveShadeInput shadeIn =
			serBuildWaveShadeInput( vis, mat, u, shadowVis, reflectVis, hasCross, crossOut );
		return serDispatchMaterialShaderByIndex( mat.vftFunctionIndex, shadeIn );
	}

	TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig cfg_{};
	uint32_t width_{ 0u };
	uint32_t height_{ 0u };
	uint32_t tilesX_{ 0u };
	uint32_t tilesY_{ 0u };
	std::vector<TileClassificationRecordGpu> tileRecords_{};
	std::vector<uint32_t> tileClassBaseOffsets_{};
	std::vector<WaveCompactionPixelRecord> compactedQueue_{};
	std::vector<uint32_t> visitCounts_{};
	std::vector<simd_float4> compactedShaded_{};
	std::vector<simd_float4> naiveShaded_{};
	std::vector<uint32_t> scratchSeen_{};
	WaveCompactionSummaryGpu summary_{};
	WaveRayStatsGpu rayStats_{};
};

// ============================================================================
// 6. Live Apple Silicon Metal 3.1 Runtime (VFT + Inline RT + TBDR SER)
// ============================================================================

#ifdef __OBJC__

class TbdrWaveCompactionSerMetalRuntime {
public:
	TbdrWaveCompactionSerMetalRuntime() = default;
	TbdrWaveCompactionSerMetalRuntime( const TbdrWaveCompactionSerMetalRuntime& ) = delete;
	TbdrWaveCompactionSerMetalRuntime& operator=( const TbdrWaveCompactionSerMetalRuntime& ) = delete;

	void releaseMetalResources() noexcept {
		device_ = nil;
		library_ = nil;
		psoClear_ = nil;
		psoClassify_ = nil;
		psoBlockScan_ = nil;
		psoPrefixSum_ = nil;
		psoCompact_ = nil;
		psoShadeCompacted_ = nil;
		psoShadeNaive_ = nil;
		psoCrossPhysics_ = nil;
		vftCompacted_ = nil;
		vftNaive_ = nil;
		occlusionBlas_ = nil;
		blasVertexBuf_ = nil;
		blasIndexBuf_ = nil;
		visBufferBuf_ = nil;
		materialsBuf_ = nil;
		crossPhysicsInBuf_ = nil;
		crossPhysicsOutBuf_ = nil;
		tileRecordsBuf_ = nil;
		tileClassBaseOffsetsBuf_ = nil;
		blockClassOffsetsBuf_ = nil;
		compactedQueueBuf_ = nil;
		summaryBuf_ = nil;
		outShadedCompactedBuf_ = nil;
		outShadedNaiveBuf_ = nil;
		visitCountsBuf_ = nil;
		rayStatsBuf_ = nil;
		width_ = 0u;
		height_ = 0u;
		tilesX_ = 0u;
		tilesY_ = 0u;
		materialCap_ = 0u;
		crossPhysicsCap_ = 0u;
		allocatedGpuBytes_ = 0u;
		blasBytes_ = 0u;
		initialized_ = false;
	}

	bool initialize( id<MTLDevice> device,
					 id<MTLCommandQueue> queue,
					 const TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& cfg,
					 const std::filesystem::path& headerPath,
					 const std::filesystem::path& metalPath,
					 std::string* errorOut = nullptr ) {
		releaseMetalResources();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			initialized_ = true;
			return true;
		}
		if ( device == nil || queue == nil ) {
			setError( errorOut, "TbdrWaveCompactionSerMetalRuntime requires non-nil MTLDevice & MTLCommandQueue" );
			return false;
		}
		if ( ![device supportsRaytracing] ) {
			setError( errorOut, "MTLDevice does not support Metal 3.1 Hardware Raytracing" );
			return false;
		}
		device_ = device;

		std::string hdrSrc;
		std::string mtlSrc;
		if ( !readTextFile( headerPath, hdrSrc, errorOut ) || !readTextFile( metalPath, mtlSrc, errorOut ) ) {
			releaseMetalResources();
			return false;
		}
		const std::string combined = stripPragmaOnce( std::move( hdrSrc ) ) + "\n" +
									 stripPragmaOnce( std::move( mtlSrc ) );

		MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
		if ( @available( macOS 14.0, * ) ) {
			opts.languageVersion = MTLLanguageVersion3_1;
		}
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			opts.mathMode = MTLMathModeSafe;
			opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
		}
#endif
		NSError* compileErr = nil;
		library_ = [device_ newLibraryWithSource:[NSString stringWithUTF8String:combined.c_str()]
										 options:opts
										   error:&compileErr];
		if ( library_ == nil ) {
			setError( errorOut, "Failed compiling TbdrWaveCompactionSerAndCrossPhysicsOptics.metal", compileErr );
			releaseMetalResources();
			return false;
		}
		if ( compileErr != nil ) {
			setError( errorOut, "Metal 3.1 compiler emitted warning (-Werror violation)", compileErr );
			releaseMetalResources();
			return false;
		}

		// Standard compute pipelines (Clear, Classify, BlockScan, PrefixSum, Compact, CrossPhysics).
		psoClear_ = buildSimplePso( @"tbdrClearWaveStateKernel", errorOut );
		psoClassify_ = buildSimplePso( @"tbdrClassifyTilesKernel", errorOut );
		psoBlockScan_ = buildSimplePso( @"tbdrWaveBlockScanKernel", errorOut );
		psoPrefixSum_ = buildSimplePso( @"computeWaveClassOffsetsKernel", errorOut );
		psoCompact_ = buildSimplePso( @"compactMaterialWavesKernel", errorOut );
		psoCrossPhysics_ = buildSimplePso( @"evaluateCrossPhysicsOpticsKernel", errorOut );
		if ( psoClear_ == nil || psoClassify_ == nil || psoBlockScan_ == nil || psoPrefixSum_ == nil ||
			 psoCompact_ == nil || psoCrossPhysics_ == nil ) {
			releaseMetalResources();
			return false;
		}
		if ( psoClear_.maxTotalThreadsPerThreadgroup < kSerPrefixBlockTiles ||
			 psoBlockScan_.maxTotalThreadsPerThreadgroup < kSerPrefixBlockTiles ||
			 psoPrefixSum_.maxTotalThreadsPerThreadgroup < kSerPrefixBlockTiles ) {
			setError( errorOut, "TBDR scan/clear compute PSO requires >= 256 threads/threadgroup" );
			releaseMetalResources();
			return false;
		}

		// Fetch all 6 [[visible]] Metal 3.1 material shader functions.
		NSArray<NSString*>* visibleNames = @[
			@"shadeMaterialDielectric",
			@"shadeMaterialAnisotropicMetal",
			@"shadeMaterialThinFilmIridescent",
			@"shadeMaterialSubsurfaceOrganic",
			@"shadeMaterialWetDecayedStone",
			@"shadeMaterialEmissiveCorona",
		];
		NSMutableArray<id<MTLFunction>>* visibleFuncs =
			[NSMutableArray arrayWithCapacity:visibleNames.count];
		for ( NSString* fnName in visibleNames ) {
			id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
			if ( fn == nil ) {
				setError( errorOut, std::string( "Missing [[visible]] function: " ) + fnName.UTF8String );
				releaseMetalResources();
				return false;
			}
			[visibleFuncs addObject:fn];
		}

		// Build VFT-linked pipelines + per-pipeline MTLVisibleFunctionTables (16 class slots).
		if ( !buildVftPipeline( @"shadeCompactedWavesVftKernel", visibleFuncs, psoShadeCompacted_,
								vftCompacted_, errorOut ) ||
			 !buildVftPipeline( @"shadeUnsortedReferenceKernel", visibleFuncs, psoShadeNaive_, vftNaive_,
								errorOut ) ) {
			releaseMetalResources();
			return false;
		}

		// Build a minimal far-away default BLAS so sceneAccel is always a valid Metal resource.
		const std::array<simd_float4, 3> fallbackVerts = {
			simd_make_float4( -1.0f, -1.0f, -1.0e5f, 1.0f ),
			simd_make_float4( 1.0f, -1.0f, -1.0e5f, 1.0f ),
			simd_make_float4( 0.0f, 1.0f, -1.0e5f, 1.0f ),
		};
		const std::array<uint32_t, 3> fallbackIndices = { 0u, 1u, 2u };
		if ( !buildOcclusionBlas( queue, fallbackVerts, fallbackIndices, errorOut ) ) {
			releaseMetalResources();
			return false;
		}

		initialized_ = true;
		return true;
	}

	bool buildOcclusionBlas( id<MTLCommandQueue> queue,
							 std::span<const simd_float4> vertices,
							 std::span<const uint32_t> indices,
							 std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled || device_ == nil || queue == nil ) {
			return !cfg_.enabled;
		}
		if ( vertices.empty() || indices.size() < 3u || ( indices.size() % 3u ) != 0u ) {
			setError( errorOut, "Occlusion BLAS requires non-empty triangle list" );
			return false;
		}

		blasVertexBuf_ = [device_ newBufferWithBytes:vertices.data()
											  length:vertices.size() * sizeof( simd_float4 )
											 options:MTLResourceStorageModeShared];
		blasIndexBuf_ = [device_ newBufferWithBytes:indices.data()
											 length:indices.size() * sizeof( uint32_t )
											options:MTLResourceStorageModeShared];
		if ( blasVertexBuf_ == nil || blasIndexBuf_ == nil ) {
			setError( errorOut, "Failed allocating BLAS geometry buffers" );
			return false;
		}

		MTLAccelerationStructureTriangleGeometryDescriptor* triDesc =
			[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
		triDesc.vertexBuffer = blasVertexBuf_;
		triDesc.vertexStride = sizeof( simd_float4 );
		triDesc.vertexFormat = MTLAttributeFormatFloat3;
		triDesc.indexBuffer = blasIndexBuf_;
		triDesc.indexType = MTLIndexTypeUInt32;
		triDesc.triangleCount = indices.size() / 3u;
		triDesc.opaque = YES;

		MTLPrimitiveAccelerationStructureDescriptor* blasDesc =
			[MTLPrimitiveAccelerationStructureDescriptor descriptor];
		blasDesc.geometryDescriptors = @[ triDesc ];

		const MTLAccelerationStructureSizes sizes =
			[device_ accelerationStructureSizesWithDescriptor:blasDesc];
		id<MTLAccelerationStructure> accel =
			[device_ newAccelerationStructureWithSize:sizes.accelerationStructureSize];
		const NSUInteger scratchLen = std::max<NSUInteger>( sizes.buildScratchBufferSize, 256u );
		id<MTLBuffer> scratch = [device_ newBufferWithLength:scratchLen options:MTLResourceStorageModePrivate];
		if ( accel == nil || scratch == nil ) {
			setError( errorOut, "Failed allocating MTLPrimitiveAccelerationStructure or scratch buffer" );
			return false;
		}

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLAccelerationStructureCommandEncoder> enc = [cmd accelerationStructureCommandEncoder];
		if ( enc == nil ) {
			setError( errorOut, "Failed creating MTLAccelerationStructureCommandEncoder" );
			return false;
		}
		[enc buildAccelerationStructure:accel
							 descriptor:blasDesc
						  scratchBuffer:scratch
					scratchBufferOffset:0u];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			setError( errorOut, "MTLPrimitiveAccelerationStructure build failed", cmd.error );
			return false;
		}

		occlusionBlas_ = accel;
		blasBytes_ = static_cast<size_t>( sizes.accelerationStructureSize );
		return true;
	}

	// Pre-allocates ALL steady-state shared GPU buffers once before frame execution.
	bool prepareBuffers( uint32_t width, uint32_t height, uint32_t materialCap, uint32_t crossPhysicsCap,
						 std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( device_ == nil || width == 0u || height == 0u ) {
			setError( errorOut, "prepareBuffers requires initialized device and non-zero viewport" );
			return false;
		}
		width_ = width;
		height_ = height;
		tilesX_ = cfg_.computeTilesX( width );
		tilesY_ = cfg_.computeTilesY( height );
		materialCap_ = std::max( materialCap, 1u );
		crossPhysicsCap_ = std::max( crossPhysicsCap, 1u );

		const size_t totalPixels = static_cast<size_t>( width_ ) * static_cast<size_t>( height_ );
		const size_t totalTiles = static_cast<size_t>( tilesX_ ) * static_cast<size_t>( tilesY_ );
		const size_t numBlocks = std::max<size_t>(
			( totalTiles + kSerPrefixBlockTiles - 1u ) / kSerPrefixBlockTiles, 1u );

		auto allocBuf = [&]( size_t bytes, MTLResourceOptions opts, __strong id<MTLBuffer>& dst ) -> bool {
			const size_t safeBytes = std::max<size_t>( bytes, 16u );
			dst = [device_ newBufferWithLength:safeBytes options:opts];
			if ( dst == nil ) {
				setError( errorOut, "Failed allocating Metal buffer" );
				return false;
			}
			allocatedGpuBytes_ += safeBytes;
			return true;
		};

		allocatedGpuBytes_ = 0u;
		if ( !allocBuf( totalPixels * sizeof( VisBufferSampleGpu ), MTLResourceStorageModeShared, visBufferBuf_ ) ||
			 !allocBuf( static_cast<size_t>( materialCap_ ) * sizeof( WaveMaterialDescriptorGpu ),
						MTLResourceStorageModeShared, materialsBuf_ ) ||
			 !allocBuf( static_cast<size_t>( crossPhysicsCap_ ) * sizeof( CrossPhysicsOpticalInputGpu ),
						MTLResourceStorageModeShared, crossPhysicsInBuf_ ) ||
			 !allocBuf( static_cast<size_t>( crossPhysicsCap_ ) * sizeof( CrossPhysicsOpticalOutputGpu ),
						MTLResourceStorageModeShared, crossPhysicsOutBuf_ ) ||
			 !allocBuf( totalTiles * sizeof( TileClassificationRecordGpu ), MTLResourceStorageModeShared,
						tileRecordsBuf_ ) ||
			 !allocBuf( totalTiles * kSerMaxMaterialClasses * sizeof( uint32_t ), MTLResourceStorageModePrivate,
						tileClassBaseOffsetsBuf_ ) ||
			 !allocBuf( numBlocks * kSerMaxMaterialClasses * sizeof( uint32_t ), MTLResourceStorageModePrivate,
						blockClassOffsetsBuf_ ) ||
			 !allocBuf( totalPixels * sizeof( WaveCompactionPixelRecord ), MTLResourceStorageModeShared,
						compactedQueueBuf_ ) ||
			 !allocBuf( sizeof( WaveCompactionSummaryGpu ), MTLResourceStorageModeShared, summaryBuf_ ) ||
			 !allocBuf( totalPixels * sizeof( simd_float4 ), MTLResourceStorageModeShared,
						outShadedCompactedBuf_ ) ||
			 !allocBuf( totalPixels * sizeof( simd_float4 ), MTLResourceStorageModeShared, outShadedNaiveBuf_ ) ||
			 !allocBuf( totalPixels * sizeof( uint32_t ), MTLResourceStorageModeShared, visitCountsBuf_ ) ||
			 !allocBuf( sizeof( WaveRayStatsGpu ), MTLResourceStorageModeShared, rayStatsBuf_ ) ) {
			return false;
		}
		return true;
	}

	// Steady-state zero-allocation data upload via memcpy into pre-allocated shared MTLBuffers.
	void uploadSceneData( std::span<const VisBufferSampleGpu> visBuffer,
						  std::span<const WaveMaterialDescriptorGpu> materials,
						  std::span<const CrossPhysicsOpticalInputGpu> crossInputs ) noexcept {
		if ( !cfg_.enabled || !initialized_ ) {
			return;
		}
		const size_t totalPixels = static_cast<size_t>( width_ ) * static_cast<size_t>( height_ );
		if ( !visBuffer.empty() && visBufferBuf_ != nil ) {
			const size_t copyCount = std::min( visBuffer.size(), totalPixels );
			std::memcpy( visBufferBuf_.contents, visBuffer.data(), copyCount * sizeof( VisBufferSampleGpu ) );
		}
		if ( !materials.empty() && materialsBuf_ != nil ) {
			const size_t copyCount = std::min( materials.size(), static_cast<size_t>( materialCap_ ) );
			std::memcpy( materialsBuf_.contents, materials.data(),
						 copyCount * sizeof( WaveMaterialDescriptorGpu ) );
		}
		if ( !crossInputs.empty() && crossPhysicsInBuf_ != nil ) {
			const size_t copyCount = std::min( crossInputs.size(), static_cast<size_t>( crossPhysicsCap_ ) );
			std::memcpy( crossPhysicsInBuf_.contents, crossInputs.data(),
						 copyCount * sizeof( CrossPhysicsOpticalInputGpu ) );
		}
	}

	// Steady-state 0-C++-allocation GPU encoding of Pass 0 -> Pass 1 -> Pass 2A -> Pass 2B -> Pass 3 (VFT + RT).
	void encodeCompactedPipeline( id<MTLCommandBuffer> cmd,
								  const WaveCompactionUniformsGpu& u,
								  const CrossPhysicsBatchUniformsGpu& crossUniforms ) const noexcept {
		if ( !cfg_.enabled || !initialized_ || cmd == nil ) {
			return;
		}
		const uint32_t totalPixels = u.width * u.height;
		const uint32_t totalTiles = u.tilesX * u.tilesY;
		const uint32_t numBlocks = std::max<uint32_t>(
			( totalTiles + kSerPrefixBlockTiles - 1u ) / kSerPrefixBlockTiles, 1u );
		const uint32_t clearGroups = ( totalPixels + kSerPrefixBlockTiles - 1u ) / kSerPrefixBlockTiles;
		const uint32_t maxShadeTg = static_cast<uint32_t>(
			( psoShadeCompacted_.maxTotalThreadsPerThreadgroup / kSerSimdWidth ) * kSerSimdWidth );
		const uint32_t effectiveShadeTg =
			std::max<uint32_t>( std::min<uint32_t>( kSerPrefixBlockTiles, maxShadeTg ), kSerSimdWidth );
		const uint32_t shadeGroups = ( totalPixels + effectiveShadeTg - 1u ) / effectiveShadeTg;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];

		// Pass 0: Clear visit counts, ray telemetry & output buffer (256 threads/TG)
		[enc setComputePipelineState:psoClear_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:visitCountsBuf_ offset:0u atIndex:1u];
		[enc setBuffer:rayStatsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:outShadedCompactedBuf_ offset:0u atIndex:3u];
		[enc dispatchThreadgroups:MTLSizeMake( std::max( clearGroups, 1u ), 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( kSerPrefixBlockTiles, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 1: 8x8 TBDR tile material classification via 1D 64-thread SIMD ballot (0 atomics)
		[enc setComputePipelineState:psoClassify_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:visBufferBuf_ offset:0u atIndex:1u];
		[enc setBuffer:tileRecordsBuf_ offset:0u atIndex:2u];
		[enc dispatchThreadgroups:MTLSizeMake( u.tilesX, u.tilesY, 1u )
			threadsPerThreadgroup:MTLSizeMake( kSerTilePixelCount, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 2A-1: Parallel 256-thread TG-SRAM + SIMD block scan across all tiles
		[enc setComputePipelineState:psoBlockScan_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:tileRecordsBuf_ offset:0u atIndex:1u];
		[enc setBuffer:tileClassBaseOffsetsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:blockClassOffsetsBuf_ offset:0u atIndex:3u];
		[enc dispatchThreadgroups:MTLSizeMake( numBlocks, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( kSerPrefixBlockTiles, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 2A-2: Parallel 256-thread (8-SIMD) block prefix-sum & summary (zero 16-thread launches)
		[enc setComputePipelineState:psoPrefixSum_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:blockClassOffsetsBuf_ offset:0u atIndex:1u];
		[enc setBuffer:summaryBuf_ offset:0u atIndex:2u];
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( kSerPrefixBlockTiles, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 2B: Deterministic 8x8 tile wave compaction via O(1) 4-bit radix SIMD ballot
		[enc setComputePipelineState:psoCompact_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:visBufferBuf_ offset:0u atIndex:1u];
		[enc setBuffer:tileClassBaseOffsetsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:blockClassOffsetsBuf_ offset:0u atIndex:3u];
		[enc setBuffer:compactedQueueBuf_ offset:0u atIndex:4u];
		[enc dispatchThreadgroups:MTLSizeMake( u.tilesX, u.tilesY, 1u )
			threadsPerThreadgroup:MTLSizeMake( kSerTilePixelCount, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 3: Coherent wave shading via VFT + inline RT + simd_sum->TG rayStats reduction
		[enc setComputePipelineState:psoShadeCompacted_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:visBufferBuf_ offset:0u atIndex:1u];
		[enc setBuffer:materialsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:compactedQueueBuf_ offset:0u atIndex:3u];
		[enc setBuffer:crossPhysicsInBuf_ offset:0u atIndex:4u];
		[enc setBytes:&crossUniforms length:sizeof( crossUniforms ) atIndex:5u];
		[enc setBuffer:outShadedCompactedBuf_ offset:0u atIndex:6u];
		[enc setBuffer:visitCountsBuf_ offset:0u atIndex:7u];
		[enc setVisibleFunctionTable:vftCompacted_ atBufferIndex:8u];
		[enc setAccelerationStructure:occlusionBlas_ atBufferIndex:9u];
		[enc setBuffer:rayStatsBuf_ offset:0u atIndex:10u];
		[enc dispatchThreadgroups:MTLSizeMake( std::max( shadeGroups, 1u ), 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( effectiveShadeTg, 1u, 1u )];

		[enc endEncoding];
	}

	// Steady-state 0-C++-allocation GPU encoding of unsorted scanline reference pass.
	void encodeNaiveReference( id<MTLCommandBuffer> cmd,
							   const WaveCompactionUniformsGpu& u,
							   const CrossPhysicsBatchUniformsGpu& crossUniforms ) const noexcept {
		if ( !cfg_.enabled || !initialized_ || cmd == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoShadeNaive_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:visBufferBuf_ offset:0u atIndex:1u];
		[enc setBuffer:materialsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:crossPhysicsInBuf_ offset:0u atIndex:3u];
		[enc setBytes:&crossUniforms length:sizeof( crossUniforms ) atIndex:4u];
		[enc setBuffer:outShadedNaiveBuf_ offset:0u atIndex:5u];
		[enc setVisibleFunctionTable:vftNaive_ atBufferIndex:6u];
		[enc setAccelerationStructure:occlusionBlas_ atBufferIndex:7u];
		[enc dispatchThreadgroups:MTLSizeMake( u.tilesX, u.tilesY, 1u )
			threadsPerThreadgroup:MTLSizeMake( kSerTileDimPx, kSerTileDimPx, 1u )];
		[enc endEncoding];
	}

	// Steady-state 0-C++-allocation GPU encoding of CrossPhysicsOpticCoupler batch kernel.
	void encodeCrossPhysicsBatch( id<MTLCommandBuffer> cmd,
								  const CrossPhysicsBatchUniformsGpu& u ) const noexcept {
		if ( !cfg_.enabled || !initialized_ || cmd == nil || u.count == 0u ) {
			return;
		}
		const uint32_t groups = ( u.count + kSerTilePixelCount - 1u ) / kSerTilePixelCount;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoCrossPhysics_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:crossPhysicsInBuf_ offset:0u atIndex:1u];
		[enc setBuffer:crossPhysicsOutBuf_ offset:0u atIndex:2u];
		[enc dispatchThreadgroups:MTLSizeMake( groups, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( kSerTilePixelCount, 1u, 1u )];
		[enc endEncoding];
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] size_t allocatedGpuBytes() const noexcept { return allocatedGpuBytes_ + blasBytes_; }
	[[nodiscard]] size_t shadeCompactedStaticTgBytes() const noexcept {
		return psoShadeCompacted_ != nil ? static_cast<size_t>( psoShadeCompacted_.staticThreadgroupMemoryLength )
										 : 0u;
	}

	[[nodiscard]] std::span<const TileClassificationRecordGpu> tileRecordsSpan() const noexcept {
		if ( tileRecordsBuf_ == nil ) {
			return {};
		}
		return std::span<const TileClassificationRecordGpu>(
			static_cast<const TileClassificationRecordGpu*>( tileRecordsBuf_.contents ),
			static_cast<size_t>( tilesX_ ) * static_cast<size_t>( tilesY_ ) );
	}

	[[nodiscard]] std::span<const WaveCompactionPixelRecord> compactedQueueSpan() const noexcept {
		if ( compactedQueueBuf_ == nil ) {
			return {};
		}
		return std::span<const WaveCompactionPixelRecord>(
			static_cast<const WaveCompactionPixelRecord*>( compactedQueueBuf_.contents ),
			static_cast<size_t>( width_ ) * static_cast<size_t>( height_ ) );
	}

	[[nodiscard]] WaveCompactionSummaryGpu readSummary() const noexcept {
		WaveCompactionSummaryGpu out{};
		if ( summaryBuf_ != nil ) {
			std::memcpy( &out, summaryBuf_.contents, sizeof( out ) );
		}
		return out;
	}

	[[nodiscard]] WaveRayStatsGpu readRayStats() const noexcept {
		WaveRayStatsGpu out{};
		if ( rayStatsBuf_ != nil ) {
			std::memcpy( &out, rayStatsBuf_.contents, sizeof( out ) );
		}
		return out;
	}

	[[nodiscard]] std::span<const simd_float4> compactedShadedSpan() const noexcept {
		if ( outShadedCompactedBuf_ == nil ) {
			return {};
		}
		return std::span<const simd_float4>(
			static_cast<const simd_float4*>( outShadedCompactedBuf_.contents ),
			static_cast<size_t>( width_ ) * static_cast<size_t>( height_ ) );
	}

	[[nodiscard]] std::span<const simd_float4> naiveShadedSpan() const noexcept {
		if ( outShadedNaiveBuf_ == nil ) {
			return {};
		}
		return std::span<const simd_float4>(
			static_cast<const simd_float4*>( outShadedNaiveBuf_.contents ),
			static_cast<size_t>( width_ ) * static_cast<size_t>( height_ ) );
	}

	[[nodiscard]] std::span<const uint32_t> visitCountsSpan() const noexcept {
		if ( visitCountsBuf_ == nil ) {
			return {};
		}
		return std::span<const uint32_t>( static_cast<const uint32_t*>( visitCountsBuf_.contents ),
										  static_cast<size_t>( width_ ) * static_cast<size_t>( height_ ) );
	}

	[[nodiscard]] std::span<const CrossPhysicsOpticalOutputGpu>
	crossPhysicsOutSpan( uint32_t count ) const noexcept {
		if ( crossPhysicsOutBuf_ == nil ) {
			return {};
		}
		const size_t n = std::min<size_t>( count, crossPhysicsCap_ );
		return std::span<const CrossPhysicsOpticalOutputGpu>(
			static_cast<const CrossPhysicsOpticalOutputGpu*>( crossPhysicsOutBuf_.contents ), n );
	}

private:
	static void setError( std::string* out, std::string_view msg, NSError* nsErr = nil ) {
		if ( out == nullptr ) {
			return;
		}
		out->assign( msg );
		if ( nsErr != nil && nsErr.localizedDescription != nil ) {
			out->append( ": " );
			out->append( nsErr.localizedDescription.UTF8String );
		}
	}

	static bool readTextFile( const std::filesystem::path& path, std::string& out, std::string* errorOut ) {
		std::ifstream f( path, std::ios::binary );
		if ( !f ) {
			setError( errorOut, "Unable to read shader file: " + path.string() );
			return false;
		}
		out.assign( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
		return true;
	}

	static std::string stripPragmaOnce( std::string s ) {
		const std::string tag = "#pragma once";
		size_t pos = s.find( tag );
		while ( pos != std::string::npos ) {
			const size_t eol = s.find( '\n', pos );
			s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
			pos = s.find( tag );
		}
		return s;
	}

	id<MTLComputePipelineState> buildSimplePso( NSString* fnName, std::string* errorOut ) {
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, std::string( "Missing Metal kernel: " ) + fnName.UTF8String );
			return nil;
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			setError( errorOut, std::string( "Failed creating PSO: " ) + fnName.UTF8String, err );
		}
		return pso;
	}

	bool buildVftPipeline( NSString* kernelName,
						   NSArray<id<MTLFunction>>* visibleFuncs,
						   __strong id<MTLComputePipelineState>& outPso,
						   __strong id<MTLVisibleFunctionTable>& outVft,
						   std::string* errorOut ) {
		id<MTLFunction> kernelFn = [library_ newFunctionWithName:kernelName];
		if ( kernelFn == nil ) {
			setError( errorOut, std::string( "Missing VFT kernel: " ) + kernelName.UTF8String );
			return false;
		}

		MTLLinkedFunctions* linked = [MTLLinkedFunctions linkedFunctions];
		linked.functions = visibleFuncs;

		MTLComputePipelineDescriptor* desc = [[MTLComputePipelineDescriptor alloc] init];
		desc.computeFunction = kernelFn;
		desc.linkedFunctions = linked;
		desc.maxCallStackDepth = 2u;

		NSError* err = nil;
		id<MTLComputePipelineState> pso =
			[device_ newComputePipelineStateWithDescriptor:desc
												   options:MTLPipelineOptionNone
												reflection:nil
													 error:&err];
		if ( pso == nil ) {
			setError( errorOut, std::string( "Failed creating VFT-linked PSO: " ) + kernelName.UTF8String, err );
			return false;
		}

		MTLVisibleFunctionTableDescriptor* vftDesc =
			[MTLVisibleFunctionTableDescriptor visibleFunctionTableDescriptor];
		vftDesc.functionCount = kSerMaxMaterialClasses;
		id<MTLVisibleFunctionTable> vft = [pso newVisibleFunctionTableWithDescriptor:vftDesc];
		if ( vft == nil ) {
			setError( errorOut, "Failed creating MTLVisibleFunctionTable" );
			return false;
		}

		const NSUInteger archetypeCount = visibleFuncs.count;
		for ( NSUInteger slot = 0u; slot < kSerMaxMaterialClasses; ++slot ) {
			id<MTLFunction> targetFn = visibleFuncs[slot % archetypeCount];
			id<MTLFunctionHandle> handle = [pso functionHandleWithFunction:targetFn];
			if ( handle == nil ) {
				setError( errorOut, "functionHandleWithFunction: returned nil for [[visible]] material shader" );
				return false;
			}
			[vft setFunction:handle atIndex:slot];
		}

		outPso = pso;
		outVft = vft;
		return true;
	}

	TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig cfg_{};
	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLComputePipelineState> psoClear_ = nil;
	id<MTLComputePipelineState> psoClassify_ = nil;
	id<MTLComputePipelineState> psoBlockScan_ = nil;
	id<MTLComputePipelineState> psoPrefixSum_ = nil;
	id<MTLComputePipelineState> psoCompact_ = nil;
	id<MTLComputePipelineState> psoShadeCompacted_ = nil;
	id<MTLComputePipelineState> psoShadeNaive_ = nil;
	id<MTLComputePipelineState> psoCrossPhysics_ = nil;
	id<MTLVisibleFunctionTable> vftCompacted_ = nil;
	id<MTLVisibleFunctionTable> vftNaive_ = nil;
	id<MTLAccelerationStructure> occlusionBlas_ = nil;
	id<MTLBuffer> blasVertexBuf_ = nil;
	id<MTLBuffer> blasIndexBuf_ = nil;
	id<MTLBuffer> visBufferBuf_ = nil;
	id<MTLBuffer> materialsBuf_ = nil;
	id<MTLBuffer> crossPhysicsInBuf_ = nil;
	id<MTLBuffer> crossPhysicsOutBuf_ = nil;
	id<MTLBuffer> tileRecordsBuf_ = nil;
	id<MTLBuffer> tileClassBaseOffsetsBuf_ = nil;
	id<MTLBuffer> blockClassOffsetsBuf_ = nil;
	id<MTLBuffer> compactedQueueBuf_ = nil;
	id<MTLBuffer> summaryBuf_ = nil;
	id<MTLBuffer> outShadedCompactedBuf_ = nil;
	id<MTLBuffer> outShadedNaiveBuf_ = nil;
	id<MTLBuffer> visitCountsBuf_ = nil;
	id<MTLBuffer> rayStatsBuf_ = nil;
	uint32_t width_{ 0u };
	uint32_t height_{ 0u };
	uint32_t tilesX_{ 0u };
	uint32_t tilesY_{ 0u };
	uint32_t materialCap_{ 0u };
	uint32_t crossPhysicsCap_{ 0u };
	size_t allocatedGpuBytes_{ 0u };
	size_t blasBytes_{ 0u };
	bool initialized_{ false };
};

#endif // __OBJC__

} // namespace engine::shaders::frontier
