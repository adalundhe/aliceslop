#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"
#include "Engine/Materials/WeatheringField.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::materials {

// ============================================================================
// WeatheringFieldConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct WeatheringFieldConfig {
	bool enabledByDefault = true;
	uint32_t gpuThreadgroupSize = 256u;
	uint32_t cpuParallelMinBatch = 256u;
	uint32_t cpuParallelChunkSize = 64u;
	uint32_t maxGpuSurfaces = 65536u; // 0 = grow on demand from initial batch
	bool allowUnboundedGpuGrowth = true;
	WeatheringEnvironment defaults = defaultWeatheringEnvironment();

	[[nodiscard]] static engine::core::ConfigResult<WeatheringFieldConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		WeatheringFieldConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.enabledByDefault = r.requireBool( "enabled_by_default" );
		cfg.gpuThreadgroupSize = r.requireUint( "gpu_threadgroup_size", 32u, 1024u );
		cfg.cpuParallelMinBatch = r.requireUint( "cpu_parallel_min_batch", 1u, 16777216u );
		cfg.cpuParallelChunkSize = r.requireUint( "cpu_parallel_chunk_size", 1u, 65536u );
		cfg.maxGpuSurfaces = r.requireUint( "max_gpu_surfaces", 0u, 16777216u );
		cfg.allowUnboundedGpuGrowth = r.requireBool( "allow_unbounded_gpu_growth" );

		r.requireObject( "environment_defaults", [&]( engine::core::ConfigReader& e ) {
			cfg.defaults.rainIntensityMmHr = e.requireFloat( "rain_intensity_mm_hr", 0.0f, 2000.0f );
			cfg.defaults.ambientTempK = e.requireFloat( "ambient_temp_k", 50.0f, 3000.0f );
			cfg.defaults.relativeHumidity01 = e.requireFloat( "relative_humidity_01", 0.0f, 1.0f );
			cfg.defaults.salinityGkg = e.requireFloat( "salinity_g_kg", 0.0f, 42.0f );
			cfg.defaults.snowfallRateMmHr = e.requireFloat( "snowfall_rate_mm_hr", 0.0f, 2000.0f );
			cfg.defaults.windSpeedMps = e.requireFloat( "wind_speed_mps", 0.0f, 300.0f );
			cfg.defaults.stormDurationSec = e.requireFloat( "storm_duration_s", 0.0f, 315360000.0f );
		} );

		r.requireObject( "rates", [&]( engine::core::ConfigReader& rt ) {
			cfg.defaults.runoffFilmGainMm = rt.requireFloat( "runoff_film_gain_mm", 0.0f, 100.0f );
			cfg.defaults.runoffStreakContrast = rt.requireFloat( "runoff_streak_contrast", 0.0f, 1.0f );
			cfg.defaults.mossGrowthTauHours = rt.requireFloat( "moss_growth_tau_hours", 1.0f, 1000000.0f );
			cfg.defaults.mossMaxThicknessMm = rt.requireFloat( "moss_max_thickness_mm", 0.1f, 500.0f );
			cfg.defaults.mossSunInhibition = rt.requireFloat( "moss_sun_inhibition", 0.0f, 1.0f );
			cfg.defaults.uvBleachTauHours = rt.requireFloat( "uv_bleach_tau_hours", 1.0f, 10000000.0f );
			cfg.defaults.uvMaxBleach01 = rt.requireFloat( "uv_max_bleach_01", 0.0f, 1.0f );
			cfg.defaults.oxidationTauHours = rt.requireFloat( "oxidation_tau_hours", 1.0f, 1000000.0f );
			cfg.defaults.oxidationMaxThicknessUm =
				rt.requireFloat( "oxidation_max_thickness_um", 1.0f, 50000.0f );
			cfg.defaults.maritimeSalinityBoost = rt.requireFloat( "maritime_salinity_boost", 1.0f, 100.0f );
			cfg.defaults.wearPolishRoughnessReduction =
				rt.requireFloat( "wear_polish_roughness_reduction", 0.0f, 1.0f );
			cfg.defaults.wearDepositScrubStrength =
				rt.requireFloat( "wear_deposit_scrub_strength", 0.0f, 1.0f );
			cfg.defaults.charOnsetTempK = rt.requireFloat( "char_onset_temp_k", 300.0f, 4000.0f );
			cfg.defaults.charFullTempK = rt.requireFloat( "char_full_temp_k", 350.0f, 5000.0f );
			cfg.defaults.sootMaxThicknessMm = rt.requireFloat( "soot_max_thickness_mm", 0.0f, 500.0f );
			cfg.defaults.scratchPatinaCarveGain = rt.requireFloat( "scratch_patina_carve_gain", 0.0f, 16.0f );
		} );

		if ( r.ok() && cfg.defaults.charFullTempK <= cfg.defaults.charOnsetTempK ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "rates.char_full_temp_k",
					"char_full_temp_k must be strictly greater than char_onset_temp_k" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<WeatheringFieldConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<WeatheringFieldConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const WeatheringFieldConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<WeatheringFieldConfig>( "Materials/WeatheringField" );
	}
};

// ============================================================================
// WeatheringFieldSummary: ARM64 NEON-Accelerated Batch Diagnostic Aggregator
// ============================================================================
struct WeatheringBatchSummary {
	uint32_t surfaceCount = 0u;
	uint32_t wetSurfaceCount = 0u;
	uint32_t frostedSurfaceCount = 0u;
	uint32_t charredSurfaceCount = 0u;
	float meanRoughness = 0.0f;
	float meanFriction = 0.0f;
	float meanWetness = 0.0f;
};

struct WeatheringLiquidDecaySummary {
	uint32_t totalCount = 0u;
	uint32_t activeSidebandCount = 0u;
	uint32_t stainedCount = 0u;
	uint32_t decayedCount = 0u;
	uint32_t emissiveDecayCount = 0u;
	uint32_t perforatedCount = 0u;
};

// ============================================================================
// WeatheringFieldEngine: Unified 18-Core ARM64 NEON CPU + 40-Core Metal GPU
//
// Zero steady-state heap allocations; 1T == 18T bitwise deterministic on CPU;
// exact numerical parity between CPU and Metal GPU!
// ============================================================================
class WeatheringFieldEngine {
	WeatheringFieldConfig cfg_{};
	SubstratePhysicsParams phys_ = defaultSubstratePhysicsParams();

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoEvolve_ = nil;
	id<MTLComputePipelineState> psoEvolveLiquidDecay_ = nil;
	id<MTLBuffer> contextBuf_ = nil;
	id<MTLBuffer> inStackBuf_ = nil;
	id<MTLBuffer> outStackBuf_ = nil;
	id<MTLBuffer> outRecordBuf_ = nil;
	id<MTLBuffer> liveInputBuf_ = nil;
	id<MTLBuffer> outLiquidStainBuf_ = nil;
	uint32_t gpuMaxSurfaces_ = 0u;
#endif

public:
	WeatheringFieldEngine() = default;

	explicit WeatheringFieldEngine(
		const WeatheringFieldConfig& cfg,
		const SubstratePhysicsParams& phys = defaultSubstratePhysicsParams() ) noexcept
		: cfg_( cfg ), phys_( phys ) {}

	[[nodiscard]] bool isEnabledByDefault() const noexcept { return cfg_.enabledByDefault; }
	[[nodiscard]] const WeatheringFieldConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const WeatheringEnvironment& defaultEnvironment() const noexcept { return cfg_.defaults; }

	// Zero-allocation 18-core ARM64 parallel weathering evolution -> 64 B GpuMaterialRecord buffer.
	// If `inStacks` is empty, synthesizes base stacks directly from `contexts[i].basePresetId`.
	// If `outEvolvedStacks` is non-empty, also writes the evolved 5-layer SubstrateStacks.
	void evaluateBatchCpu( std::span<const LocationContext> contexts, std::span<const SubstrateStack> inStacks,
						   const WeatheringEnvironment& env, std::span<GpuMaterialRecord> outRecords,
						   std::span<SubstrateStack> outEvolvedStacks = {}, uint32_t maxThreads = 0u ) const {
		const size_t n = std::min( contexts.size(), outRecords.size() );
		if ( n == 0u ) {
			return;
		}
		const bool hasIn = inStacks.size() >= n;
		const bool writeOutStacks = outEvolvedStacks.size() >= n;

		auto runRange = [&]( size_t start, size_t end ) {
			for ( size_t i = start; i < end; ++i ) {
				const SubstrateStack base = hasIn ? inStacks[i] : makePresetStack( contexts[i].basePresetId );
				const SubstrateStack evolved = evolveWeatheringStack( contexts[i], base, env );
				if ( writeOutStacks ) {
					outEvolvedStacks[i] = evolved;
				}
				outRecords[i] = evaluateSubstrateToGpuRecord( evolved, phys_ );
			}
		};

		if ( n < cfg_.cpuParallelMinBatch || maxThreads == 1u ) {
			runRange( 0u, n );
			return;
		}
		const size_t chunk = std::max<size_t>( 1u, cfg_.cpuParallelChunkSize );
		engine::core::allCoreTeam().parallelForRangesDynamic(
			n, chunk, [&]( size_t start, size_t end, uint32_t ) { runRange( start, end ); }, maxThreads );
	}

	// Zero-allocation 18-core CPU weathering resolve bridging live SurfaceLiquidOpticalState +
	// DecayDeformationEval into paired 64 B GpuMaterialRecord + 64 B opt-in GpuLiquidStainRecord buffers.
	void evaluateBatchWithLiquidDecayCpu(
		std::span<const LocationContext> contexts, std::span<const SubstrateStack> inStacks,
		std::span<const WeatheringLiveLiquidDecayInput> liveInputs, const WeatheringEnvironment& env,
		std::span<GpuMaterialRecord> outRecords, std::span<GpuLiquidStainRecord> outLiquidStains,
		std::span<SubstrateStack> outEvolvedStacks = {}, bool enableLiveLiquid = true,
		bool enableLiveDecay = true, float maxOilTranslucency = 0.65f, uint32_t maxThreads = 0u ) const {
		const size_t n =
			std::min( { contexts.size(), liveInputs.size(), outRecords.size(), outLiquidStains.size() } );
		if ( n == 0u ) {
			return;
		}
		const bool hasIn = inStacks.size() >= n;
		const bool writeOutStacks = outEvolvedStacks.size() >= n;

		auto runRange = [&]( size_t start, size_t end ) {
			for ( size_t i = start; i < end; ++i ) {
				const SubstrateStack base = hasIn ? inStacks[i] : makePresetStack( contexts[i].basePresetId );
				SubstrateStack evolved{};
				const WeatheringResolvedMaterialPair resolved = evolveWeatheringWithLiquidAndDecay(
					contexts[i], base, env, phys_, liveInputs[i], enableLiveLiquid, enableLiveDecay,
					maxOilTranslucency, evolved );
				if ( writeOutStacks ) {
					outEvolvedStacks[i] = evolved;
				}
				outRecords[i] = resolved.material;
				outLiquidStains[i] = resolved.liquidStain;
			}
		};

		if ( n < cfg_.cpuParallelMinBatch || maxThreads == 1u ) {
			runRange( 0u, n );
			return;
		}
		const size_t chunk = std::max<size_t>( 1u, cfg_.cpuParallelChunkSize );
		engine::core::allCoreTeam().parallelForRangesDynamic(
			n, chunk, [&]( size_t start, size_t end, uint32_t ) { runRange( start, end ); }, maxThreads );
	}

	[[nodiscard]] static WeatheringLiquidDecaySummary
	summarizeLiquidStains( std::span<const GpuLiquidStainRecord> sidebands ) noexcept {
		WeatheringLiquidDecaySummary s{};
		s.totalCount = static_cast<uint32_t>( sidebands.size() );
		for ( const GpuLiquidStainRecord& rec : sidebands ) {
			if ( isLiquidStainRecordActive( rec ) ) {
				++s.activeSidebandCount;
			}
			if ( ( rec.flags & kLiquidStainFlagHasStain ) != 0u ) {
				++s.stainedCount;
			}
			if ( ( rec.flags & kLiquidStainFlagHasDecay ) != 0u ) {
				++s.decayedCount;
			}
			if ( ( rec.flags & kLiquidStainFlagHasEmissive ) != 0u ) {
				++s.emissiveDecayCount;
			}
			if ( ( rec.flags & kLiquidStainFlagHasPerforation ) != 0u ) {
				++s.perforatedCount;
			}
		}
		return s;
	}

	// ARM64 NEON vectorized summary over compact 64-byte GpuMaterialRecord buffers (0 heap allocs).
	[[nodiscard]] static WeatheringBatchSummary
	summarizeRecordsNeon( std::span<const GpuMaterialRecord> records ) noexcept {
		WeatheringBatchSummary s{};
		const size_t n = records.size();
		if ( n == 0u ) {
			return s;
		}
		s.surfaceCount = static_cast<uint32_t>( n );

		double sumRough = 0.0;
		double sumFric = 0.0;
		double sumWet = 0.0;
		uint32_t wetCnt = 0u;
		uint32_t frostCnt = 0u;
		uint32_t charCnt = 0u;

		size_t i = 0u;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
		constexpr float kInv65535 = 1.0f / 65535.0f;
		constexpr float kFricScale = 2.0f / 65535.0f;
		float32x4_t accR = vdupq_n_f32( 0.0f );
		float32x4_t accF = vdupq_n_f32( 0.0f );
		float32x4_t accW = vdupq_n_f32( 0.0f );
		const float32x4_t vInv = vdupq_n_f32( kInv65535 );
		const float32x4_t vFric = vdupq_n_f32( kFricScale );

		for ( ; i + 4u <= n; i += 4u ) {
			const GpuMaterialRecord& r0 = records[i + 0u];
			const GpuMaterialRecord& r1 = records[i + 1u];
			const GpuMaterialRecord& r2 = records[i + 2u];
			const GpuMaterialRecord& r3 = records[i + 3u];

			const float rawR[4] = { float( r0.roughness ), float( r1.roughness ), float( r2.roughness ),
									float( r3.roughness ) };
			const float rawF[4] = { float( r0.dynamicFriction ), float( r1.dynamicFriction ),
									float( r2.dynamicFriction ), float( r3.dynamicFriction ) };
			const float rawW[4] = { float( r0.wetness01 ), float( r1.wetness01 ), float( r2.wetness01 ),
									float( r3.wetness01 ) };
			accR = vmlaq_f32( accR, vld1q_f32( rawR ), vInv );
			accF = vmlaq_f32( accF, vld1q_f32( rawF ), vFric );
			accW = vmlaq_f32( accW, vld1q_f32( rawW ), vInv );

			for ( size_t k = 0u; k < 4u; ++k ) {
				const uint32_t fl = static_cast<uint32_t>( records[i + k].flagsAndPreset >> 8u );
				wetCnt += ( ( fl & kGpuMatFlagWetFilm ) != 0u ) ? 1u : 0u;
				frostCnt += ( ( fl & kGpuMatFlagFrosted ) != 0u ) ? 1u : 0u;
				charCnt += ( ( fl & kGpuMatFlagCharred ) != 0u ) ? 1u : 0u;
			}
		}
		sumRough += double( vaddvq_f32( accR ) );
		sumFric += double( vaddvq_f32( accF ) );
		sumWet += double( vaddvq_f32( accW ) );
#endif
		for ( ; i < n; ++i ) {
			const GpuMaterialRecord& r = records[i];
			sumRough += double( sub_detail::unpackUnorm16( r.roughness ) );
			sumFric += double( sub_detail::unpackRange16( r.dynamicFriction, 0.0f, 2.0f ) );
			sumWet += double( sub_detail::unpackUnorm16( r.wetness01 ) );
			const uint32_t fl = static_cast<uint32_t>( r.flagsAndPreset >> 8u );
			wetCnt += ( ( fl & kGpuMatFlagWetFilm ) != 0u ) ? 1u : 0u;
			frostCnt += ( ( fl & kGpuMatFlagFrosted ) != 0u ) ? 1u : 0u;
			charCnt += ( ( fl & kGpuMatFlagCharred ) != 0u ) ? 1u : 0u;
		}
		const double invN = 1.0 / double( n );
		s.wetSurfaceCount = wetCnt;
		s.frostedSurfaceCount = frostCnt;
		s.charredSurfaceCount = charCnt;
		s.meanRoughness = static_cast<float>( sumRough * invN );
		s.meanFriction = static_cast<float>( sumFric * invN );
		s.meanWetness = static_cast<float>( sumWet * invN );
		return s;
	}

#ifdef __OBJC__
	bool allocateGpuSurfaceBuffers( uint32_t newMaxSurfaces ) {
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		id<MTLBuffer> newCtx =
			[device_ newBufferWithLength:size_t( newMaxSurfaces ) * sizeof( LocationContext ) options:shared];
		id<MTLBuffer> newIn =
			[device_ newBufferWithLength:size_t( newMaxSurfaces ) * sizeof( SubstrateStack ) options:shared];
		id<MTLBuffer> newOutStack =
			[device_ newBufferWithLength:size_t( newMaxSurfaces ) * sizeof( SubstrateStack ) options:shared];
		id<MTLBuffer> newOutRec =
			[device_ newBufferWithLength:size_t( newMaxSurfaces ) * sizeof( GpuMaterialRecord ) options:shared];
		id<MTLBuffer> newLiveIn =
			[device_ newBufferWithLength:size_t( newMaxSurfaces ) * sizeof( WeatheringLiveLiquidDecayInput )
								 options:shared];
		id<MTLBuffer> newOutSide =
			[device_ newBufferWithLength:size_t( newMaxSurfaces ) * sizeof( GpuLiquidStainRecord )
								 options:shared];
		if ( !newCtx || !newIn || !newOutStack || !newOutRec || !newLiveIn || !newOutSide )
			return false;
		contextBuf_ = newCtx;
		inStackBuf_ = newIn;
		outStackBuf_ = newOutStack;
		outRecordBuf_ = newOutRec;
		liveInputBuf_ = newLiveIn;
		outLiquidStainBuf_ = newOutSide;
		gpuMaxSurfaces_ = newMaxSurfaces;
		return true;
	}

	bool initializeGpu( id<MTLDevice> dev, id<MTLLibrary> lib, uint32_t maxSurfaces = 0u,
						std::string* errOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			if ( errOut != nullptr ) {
				*errOut = "WeatheringFieldEngine::initializeGpu requires valid Metal device and library";
			}
			return false;
		}
		device_ = dev;
		const uint32_t seedSurfaces =
			maxSurfaces > 0u ? maxSurfaces : ( cfg_.maxGpuSurfaces > 0u ? cfg_.maxGpuSurfaces : 256u );
		const uint32_t initSurfaces = std::max<uint32_t>( seedSurfaces, 64u );

		id<MTLFunction> fn = [lib newFunctionWithName:@"weatheringEvolveBatchKernel"];
		if ( fn == nil ) {
			if ( errOut != nullptr ) {
				*errOut = "Missing Metal kernel: weatheringEvolveBatchKernel";
			}
			return false;
		}
		NSError* err = nil;
		psoEvolve_ = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( psoEvolve_ == nil ) {
			if ( errOut != nullptr ) {
				*errOut = std::string( "Failed to build weatheringEvolveBatchKernel PSO: " ) +
						  ( err ? err.localizedDescription.UTF8String : "unknown" );
			}
			return false;
		}
		id<MTLFunction> fnLive = [lib newFunctionWithName:@"weatheringEvolveWithLiquidDecayKernel"];
		if ( fnLive != nil ) {
			psoEvolveLiquidDecay_ = [device_ newComputePipelineStateWithFunction:fnLive error:&err];
			if ( psoEvolveLiquidDecay_ == nil ) {
				if ( errOut != nullptr ) {
					*errOut = std::string( "Failed to build weatheringEvolveWithLiquidDecayKernel PSO: " ) +
							  ( err ? err.localizedDescription.UTF8String : "unknown" );
				}
				return false;
			}
		}

		if ( !allocateGpuSurfaceBuffers( initSurfaces ) ) {
			if ( errOut != nullptr ) {
				*errOut = "Failed allocating WeatheringFieldEngine Metal buffers";
			}
			return false;
		}
		return true;
	}

	bool ensureGpuSurfaceCapacity( uint32_t requiredSurfaces ) {
		if ( requiredSurfaces <= gpuMaxSurfaces_ )
			return true;
		if ( device_ == nil )
			return false;
		const uint32_t grown = std::max<uint32_t>( requiredSurfaces, gpuMaxSurfaces_ * 2u );
		return allocateGpuSurfaceBuffers( grown );
	}

	[[nodiscard]] uint32_t gpuMaxSurfaces() const noexcept { return gpuMaxSurfaces_; }
	[[nodiscard]] id<MTLBuffer> gpuRecordBuffer() const noexcept { return outRecordBuf_; }
	[[nodiscard]] id<MTLBuffer> gpuLiquidStainBuffer() const noexcept { return outLiquidStainBuf_; }
	[[nodiscard]] size_t gpuRecordTableBytes() const noexcept {
		return size_t( gpuMaxSurfaces_ ) * sizeof( GpuMaterialRecord );
	}

	// Zero-steady-state-allocation 40-core Metal GPU batch weathering -> 64 B GpuMaterialRecord buffer.
	// Returns pure GPU execution time in microseconds.
	double evaluateBatchGpu( id<MTLCommandQueue> queue, std::span<const LocationContext> contexts,
							 std::span<const SubstrateStack> inStacks, const WeatheringEnvironment& env,
							 std::span<GpuMaterialRecord> outRecords,
							 std::span<SubstrateStack> outEvolvedStacks = {}, bool copyInputs = true,
							 bool copyOutputs = true ) {
		if ( contexts.size() > gpuMaxSurfaces_ &&
			 ( cfg_.allowUnboundedGpuGrowth || cfg_.maxGpuSurfaces == 0u ) ) {
			(void)ensureGpuSurfaceCapacity( static_cast<uint32_t>( contexts.size() ) );
		}
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( contexts.size(), gpuMaxSurfaces_ ) );
		if ( n == 0u || queue == nil || psoEvolve_ == nil ) {
			return 0.0;
		}
		const bool useIn = inStacks.size() >= n;
		const bool writeStacks = outEvolvedStacks.size() >= n;
		if ( copyInputs ) {
			std::memcpy( contextBuf_.contents, contexts.data(), size_t( n ) * sizeof( LocationContext ) );
			if ( useIn ) {
				std::memcpy( inStackBuf_.contents, inStacks.data(), size_t( n ) * sizeof( SubstrateStack ) );
			}
		}

		WeatheringBatchUniforms u{};
		u.count = n;
		u.useInputStacks = useIn ? 1u : 0u;
		u.writeEvolvedStacks = writeStacks ? 1u : 0u;
		u.env = env;
		u.phys = phys_;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"WeatheringField.EvolveBatch";
		[enc setComputePipelineState:psoEvolve_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:contextBuf_ offset:0u atIndex:1u];
		[enc setBuffer:inStackBuf_ offset:0u atIndex:2u];
		[enc setBuffer:outRecordBuf_ offset:0u atIndex:3u];
		[enc setBuffer:outStackBuf_ offset:0u atIndex:4u];
		const NSUInteger tg =
			std::min<NSUInteger>( cfg_.gpuThreadgroupSize, psoEvolve_.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		if ( copyOutputs ) {
			if ( outRecords.size() >= n ) {
				std::memcpy( outRecords.data(), outRecordBuf_.contents,
							 size_t( n ) * sizeof( GpuMaterialRecord ) );
			}
			if ( writeStacks ) {
				std::memcpy( outEvolvedStacks.data(), outStackBuf_.contents,
							 size_t( n ) * sizeof( SubstrateStack ) );
			}
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
	}

	// Zero-steady-state-allocation GPU live liquid + decay weathering resolve (buffers 0..6, conflict-free).
	double evaluateBatchWithLiquidDecayGpu(
		id<MTLCommandQueue> queue, std::span<const LocationContext> contexts,
		std::span<const SubstrateStack> inStacks, std::span<const WeatheringLiveLiquidDecayInput> liveInputs,
		const WeatheringEnvironment& env, std::span<GpuMaterialRecord> outRecords,
		std::span<GpuLiquidStainRecord> outLiquidStains, std::span<SubstrateStack> outEvolvedStacks = {},
		bool enableLiveLiquid = true, bool enableLiveDecay = true, float maxOilTranslucency = 0.65f,
		bool copyInputs = true, bool copyOutputs = true ) {
		const size_t req = std::min( contexts.size(), liveInputs.size() );
		if ( req > gpuMaxSurfaces_ && ( cfg_.allowUnboundedGpuGrowth || cfg_.maxGpuSurfaces == 0u ) ) {
			(void)ensureGpuSurfaceCapacity( static_cast<uint32_t>( req ) );
		}
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( req, gpuMaxSurfaces_ ) );
		if ( n == 0u || queue == nil || psoEvolveLiquidDecay_ == nil ) {
			return 0.0;
		}
		const bool useIn = inStacks.size() >= n;
		const bool writeStacks = outEvolvedStacks.size() >= n;
		if ( copyInputs ) {
			std::memcpy( contextBuf_.contents, contexts.data(), size_t( n ) * sizeof( LocationContext ) );
			std::memcpy( liveInputBuf_.contents, liveInputs.data(),
						 size_t( n ) * sizeof( WeatheringLiveLiquidDecayInput ) );
			if ( useIn ) {
				std::memcpy( inStackBuf_.contents, inStacks.data(), size_t( n ) * sizeof( SubstrateStack ) );
			}
		}

		WeatheringLiquidDecayUniforms u{};
		u.base.count = n;
		u.base.useInputStacks = useIn ? 1u : 0u;
		u.base.writeEvolvedStacks = writeStacks ? 1u : 0u;
		u.base.env = env;
		u.base.phys = phys_;
		u.enableLiveLiquid = enableLiveLiquid ? 1u : 0u;
		u.enableLiveDecay = enableLiveDecay ? 1u : 0u;
		u.maxOilTranslucency = maxOilTranslucency;
		u.reserved = 0.0f;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"WeatheringField.EvolveWithLiquidDecay";
		[enc setComputePipelineState:psoEvolveLiquidDecay_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:contextBuf_ offset:0u atIndex:1u];
		[enc setBuffer:inStackBuf_ offset:0u atIndex:2u];
		[enc setBuffer:outRecordBuf_ offset:0u atIndex:3u];
		[enc setBuffer:outStackBuf_ offset:0u atIndex:4u];
		[enc setBuffer:liveInputBuf_ offset:0u atIndex:5u];
		[enc setBuffer:outLiquidStainBuf_ offset:0u atIndex:6u];
		const NSUInteger tg = std::min<NSUInteger>( cfg_.gpuThreadgroupSize,
													psoEvolveLiquidDecay_.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		if ( copyOutputs ) {
			if ( outRecords.size() >= n ) {
				std::memcpy( outRecords.data(), outRecordBuf_.contents,
							 size_t( n ) * sizeof( GpuMaterialRecord ) );
			}
			if ( outLiquidStains.size() >= n ) {
				std::memcpy( outLiquidStains.data(), outLiquidStainBuf_.contents,
							 size_t( n ) * sizeof( GpuLiquidStainRecord ) );
			}
			if ( writeStacks ) {
				std::memcpy( outEvolvedStacks.data(), outStackBuf_.contents,
							 size_t( n ) * sizeof( SubstrateStack ) );
			}
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
	}
#endif // __OBJC__
};

} // namespace engine::materials
