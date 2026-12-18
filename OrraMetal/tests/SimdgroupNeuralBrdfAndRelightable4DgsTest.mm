// Live Apple Silicon Metal 3.1 Verification Suite for OrraShader Wave 4C:
// `SimdgroupNeuralBrdfAndRelightable4Dgs`
//   - OrraMetal/Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.h
//   - OrraMetal/Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.hpp
//   - OrraMetal/Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.metal
//   - OrraMetal/Engine/Config/Shaders/Frontier/simdgroup_neural_brdf_and_relightable4_dgs_config.json
//
// Proves:
//   0. 16-byte aligned POD ABI, strict mirrored JSON config, upward overrides,
//      negative controls, and zero-cost disabled path (0 B CPU / 0 B GPU).
//   1. Real Metal 3.1 simdgroup_half8x8 cooperative MLP kernel executes cleanly
//      on Apple Silicon GPU, matches CPU FP32 & FP16 references within < 2e-3,
//      and fits an anisotropic/iridescent BRDF to < 0.02 RMSE.
//   2. Relightable BRDF-decomposed 4DGS splats scale diffuse accurately with
//      rotating light cos(N, L), drop direct lighting on shadow occlusion,
//      exhibit wet-film darkening + specular boost and decay roughening, and
//      match CPU <-> Metal 3.1 GPU within < 1e-4 across directional/point/area lights.
//   3. Live GPU Differentiable LookDev Fitter passes exact finite-difference
//      adjoint verification and recovers hidden (albedo, roughness, metallic, coat)
//      targets with > 95% MSE reduction in <= 60 iterations (< 200 ms).
//   4. Strictly zero steady-state CPU allocations and flat GPU memory across frames.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <new>
#include <pthread.h>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

std::atomic<pthread_t> gTrackThread{ nullptr };
std::atomic<uint64_t> gAllocCount{ 0u };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	const pthread_t target = gTrackThread.load( std::memory_order_relaxed );
	if ( target != nullptr && pthread_equal( pthread_self(), target ) != 0 ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0u, std::memory_order_relaxed );
		gTrackThread.store( pthread_self(), std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackThread.store( nullptr, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::shaders::frontier;

int gFailures = 0;
uint64_t gNonFiniteCount = 0u;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

std::string readFileBytes( const std::filesystem::path& path ) {
	std::ifstream file( path, std::ios::binary );
	if ( !file ) {
		throw std::runtime_error( "Unable to open file: " + path.string() );
	}
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string src ) {
	const std::string tag = "#pragma once";
	size_t pos = src.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = src.find( '\n', pos );
		src.erase( pos, ( eol == std::string::npos ) ? ( src.size() - pos ) : ( eol - pos + 1u ) );
		pos = src.find( tag );
	}
	return src;
}

void replaceInclude( std::string& body, const std::string& literal, const std::string& replacement ) {
	const size_t pos = body.find( literal );
	if ( pos != std::string::npos ) {
		body.replace( pos, literal.size(), replacement );
	}
}

id<MTLLibrary> compileWave4CLibraryStrict( id<MTLDevice> gpu ) {
	const std::filesystem::path root = engine::core::detail::discoverConfigRoot( {} );
	const std::string hdr = stripPragmaOnce(
		readFileBytes( root / "Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.h" ) );
	std::string src = stripPragmaOnce(
		readFileBytes( root / "Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.metal" ) );

	replaceInclude( src, "#include \"Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.h\"", hdr );

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;

	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil || err != nil ) {
		std::cerr << "[FAIL] Metal 3.1 strict compile failed: "
				  << ( err ? err.localizedDescription.UTF8String : "nil library" ) << "\n";
		++gFailures;
		return nil;
	}
	return lib;
}

void auditFiniteBrdfOutputs( std::span<const NeuralBrdfSampleOutput> outputs ) noexcept {
	for ( const NeuralBrdfSampleOutput& o : outputs ) {
		if ( !std::isfinite( o.diffuseRgb[0] ) || !std::isfinite( o.diffuseRgb[1] ) ||
			 !std::isfinite( o.diffuseRgb[2] ) || !std::isfinite( o.specularRgb[0] ) ||
			 !std::isfinite( o.specularRgb[1] ) || !std::isfinite( o.specularRgb[2] ) ||
			 !std::isfinite( o.roughness ) || !std::isfinite( o.energyScale ) ) {
			++gNonFiniteCount;
		}
	}
}

void auditFiniteRelitOutputs( std::span<const Relit4DgsSplatOutput> outputs ) noexcept {
	for ( const Relit4DgsSplatOutput& o : outputs ) {
		if ( !std::isfinite( o.totalRgb[0] ) || !std::isfinite( o.totalRgb[1] ) || !std::isfinite( o.totalRgb[2] ) ||
			 !std::isfinite( o.effectiveRough ) || !std::isfinite( o.diffuseRgb[0] ) ||
			 !std::isfinite( o.diffuseRgb[1] ) || !std::isfinite( o.diffuseRgb[2] ) ||
			 !std::isfinite( o.wetCoatFactor ) || !std::isfinite( o.specularRgb[0] ) ||
			 !std::isfinite( o.specularRgb[1] ) || !std::isfinite( o.specularRgb[2] ) ||
			 !std::isfinite( o.ndotlPrimary ) ) {
			++gNonFiniteCount;
		}
	}
}

void auditFiniteFitState( const DiffLookdevFitState& s ) noexcept {
	for ( uint32_t k = 0u; k < 8u; ++k ) {
		if ( !std::isfinite( s.params[k] ) || !std::isfinite( s.grad[k] ) || !std::isfinite( s.adamM[k] ) ||
			 !std::isfinite( s.adamV[k] ) ) {
			++gNonFiniteCount;
		}
	}
	if ( !std::isfinite( s.currentMse ) || !std::isfinite( s.initialMse ) ) {
		++gNonFiniteCount;
	}
}

Relightable4DgsSplat makeTestSplat( simd_float3 pos, simd_float3 normal, simd_float3 albedo, float roughness,
									float metallic, float sssWeight = 0.0f, float wetMm = 0.0f,
									float decayMask = 0.0f, float shadowOcc = 0.0f,
									simd_float3 residualSh0 = simd_make_float3( 0.0f, 0.0f, 0.0f ),
									uint32_t flags = kSplatFlagActive ) noexcept {
	Relightable4DgsSplat s{};
	s.centerPos[0] = pos.x;
	s.centerPos[1] = pos.y;
	s.centerPos[2] = pos.z;
	s.opacity = 1.0f;
	s.cov3dScale[0] = 0.08f;
	s.cov3dScale[1] = 0.08f;
	s.cov3dScale[2] = 0.08f;
	s.roughness = roughness;
	s.rotQuat[0] = 0.0f;
	s.rotQuat[1] = 0.0f;
	s.rotQuat[2] = 0.0f;
	s.rotQuat[3] = 1.0f;
	s.baseAlbedo[0] = albedo.x;
	s.baseAlbedo[1] = albedo.y;
	s.baseAlbedo[2] = albedo.z;
	s.metallic = metallic;
	const simd_float3 unitN = sf4cNormalize3( normal, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	s.normalWorld[0] = unitN.x;
	s.normalWorld[1] = unitN.y;
	s.normalWorld[2] = unitN.z;
	s.sssWeight = sssWeight;
	s.residualSh0[0] = residualSh0.x;
	s.residualSh0[1] = residualSh0.y;
	s.residualSh0[2] = residualSh0.z;
	s.wetFilmDepthMm = wetMm;
	s.decayMask = decayMask;
	s.shadowOcclusion = shadowOcc;
	s.flags = flags;
	s.materialId = 1u;
	return s;
}

// ============================================================================
// Suite 0: 16-Byte Aligned POD ABI, Strict Config, Overrides, Negative Controls
//          and Zero-Cost Disabled Path
// ============================================================================
void suite0AbiConfigAndDisabledPath( id<MTLDevice> gpu, id<MTLLibrary> lib,
									 SimdgroupNeuralBrdfAndRelightable4DgsConfig& outCfg ) {
	std::cout << "[Suite 0] 16B POD ABI, Mirrored Config, Upward Overrides, Negative Controls & Disabled Path...\n";

	static_assert( sizeof( NeuralBrdfMlpWeights ) == 1120 && alignof( NeuralBrdfMlpWeights ) == 16 );
	static_assert( sizeof( NeuralBrdfSampleInput ) == 32 && alignof( NeuralBrdfSampleInput ) == 16 );
	static_assert( sizeof( NeuralBrdfSampleOutput ) == 32 && alignof( NeuralBrdfSampleOutput ) == 16 );
	static_assert( sizeof( NeuralBrdfDispatchUniforms ) == 16 && alignof( NeuralBrdfDispatchUniforms ) == 16 );
	static_assert( sizeof( Relightable4DgsSplat ) == 112 && alignof( Relightable4DgsSplat ) == 16 );
	static_assert( sizeof( DynamicLightPrompt ) == 64 && alignof( DynamicLightPrompt ) == 16 );
	static_assert( sizeof( Relit4DgsSplatOutput ) == 48 && alignof( Relit4DgsSplatOutput ) == 16 );
	static_assert( sizeof( Relight4DgsUniforms ) == 48 && alignof( Relight4DgsUniforms ) == 16 );
	static_assert( sizeof( LookdevSwatchPixel ) == 80 && alignof( LookdevSwatchPixel ) == 16 );
	static_assert( sizeof( DiffLookdevFitState ) == 160 && alignof( DiffLookdevFitState ) == 16 );
	static_assert( sizeof( DiffLookdevUniforms ) == 32 && alignof( DiffLookdevUniforms ) == 16 );

	const std::filesystem::path root = engine::core::detail::discoverConfigRoot( {} );
	const std::string cfgBytes =
		readFileBytes( root / "Engine/Config/Shaders/Frontier/simdgroup_neural_brdf_and_relightable4_dgs_config.json" );
	CHECK( !cfgBytes.empty() );

	ConfigRegistry reg;
	auto loaded = SimdgroupNeuralBrdfAndRelightable4DgsConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( loaded ) );
	if ( !loaded ) {
		std::cerr << "[FAIL] Config load error: " << loaded.error().format() << "\n";
		return;
	}

	outCfg = *loaded.value();
	CHECK( outCfg.enabled );
	CHECK( outCfg.maxNeuralBrdfSamples == 4096u );
	CHECK_NEAR( outCfg.neuralBrdfFp16ParityTolerance, 0.002, 1e-7 );
	CHECK_NEAR( outCfg.neuralBrdfTargetRmse, 0.02, 1e-7 );
	CHECK( outCfg.maxRelightable4DgsSplats == 16384u );
	CHECK( outCfg.maxDynamicLights == 16u );
	CHECK_NEAR( outCfg.relightParityTolerance, 0.0001, 1e-8 );
	CHECK( outCfg.lookdevMaxIterations == 60u );
	CHECK_NEAR( outCfg.lookdevMinMseReduction, 0.95, 1e-7 );
	CHECK_NEAR( outCfg.lookdevTimeBudgetMs, 200.0, 1e-6 );

	// Upward override hot-reload proof.
	reg.setEngineOverrideJson( kSimdgroupBrdf4DgsConfigModulePath, R"({
		"max_neural_brdf_samples": 16384,
		"max_relightable_4dgs_splats": 65536,
		"lookdev_max_swatch_pixels": 16384,
		"lookdev_max_iterations": 80
	})" );
	auto upRes = reg.reloadIfModified( kSimdgroupBrdf4DgsEngineConfigKey );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& ov = reg.get<SimdgroupNeuralBrdfAndRelightable4DgsConfig>( kSimdgroupBrdf4DgsEngineConfigKey );
		CHECK( ov.maxNeuralBrdfSamples == 16384u );
		CHECK( ov.maxRelightable4DgsSplats == 65536u );
		CHECK( ov.lookdevMaxSwatchPixels == 16384u );
		CHECK( ov.lookdevMaxIterations == 80u );
	}

	// Strict negative controls: invalid overrides must fail loudly and keep valid generation intact.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_wave4c_knob": 1})", ConfigErrorCode::UnknownKey },
		{ R"({"max_dynamic_lights": 0})", ConfigErrorCode::RangeViolation },
		{ R"({"lookdev_learning_rate": -0.05})", ConfigErrorCode::RangeViolation },
		{ R"({"default_wetness_scale": 9.0})", ConfigErrorCode::RangeViolation },
		{ R"({"enabled": "yes"})", ConfigErrorCode::TypeMismatch },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( kSimdgroupBrdf4DgsConfigModulePath, patch );
		auto bad = reg.reloadIfModified( kSimdgroupBrdf4DgsEngineConfigKey );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<SimdgroupNeuralBrdfAndRelightable4DgsConfig>( kSimdgroupBrdf4DgsEngineConfigKey )
				   .maxNeuralBrdfSamples == 16384u );
	}

	// Missing required key negative control.
	auto parsedMissing = parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_wave4c_keys.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto res = SimdgroupNeuralBrdfAndRelightable4DgsConfig::fromConfig( parsedMissing.value().asObject(),
																			"missing_wave4c_keys.json" );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Zero-cost disabled path proof across all 3 engines (0 B CPU & 0 B GPU).
	SimdgroupNeuralBrdfAndRelightable4DgsConfig disabledCfg = outCfg;
	disabledCfg.enabled = false;
	std::string errStr;

	SimdgroupNeuralBrdfEngine disBrdf;
	CHECK( disBrdf.initializeGpu( gpu, lib, disabledCfg, &errStr ) );
	CHECK( !disBrdf.isEnabled() );
	CHECK( disBrdf.cpuAllocatedBytes() == 0u );
	CHECK( disBrdf.gpuAllocatedBytes() == 0u );

	Relightable4DgsShadingEngine disRelight;
	CHECK( disRelight.initializeGpu( gpu, lib, disabledCfg, &errStr ) );
	CHECK( !disRelight.isEnabled() );
	CHECK( disRelight.cpuAllocatedBytes() == 0u );
	CHECK( disRelight.gpuAllocatedBytes() == 0u );

	GpuDifferentiableLookdevFitter disFitter;
	CHECK( disFitter.initializeGpu( gpu, lib, disabledCfg, &errStr ) );
	CHECK( !disFitter.isEnabled() );
	CHECK( disFitter.cpuAllocatedBytes() == 0u );
	CHECK( disFitter.gpuAllocatedBytes() == 0u );
}

// ============================================================================
// Suite 1: Real Metal 3.1 simdgroup_half8x8 Cooperative Neural BRDF Evaluator
//          (< 2e-3 CPU FP32/FP16 Parity & < 0.02 Anisotropic/Iridescent RMSE)
// ============================================================================
void suite1SimdgroupNeuralBrdf( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
								const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg,
								NeuralBrdfMlpWeights& outTrainedWeights ) {
	std::cout << "[Suite 1] Metal 3.1 simdgroup_half8x8 Neural BRDF Evaluator (< 2e-3 parity, < 0.02 RMSE)...\n";

	constexpr uint32_t kTrainCount = 256u;
	constexpr uint32_t kValCount = 133u; // Non-multiple of 8 to verify uniform partial-batch execution!

	std::vector<NeuralBrdfSampleInput> trainIn;
	std::vector<NeuralBrdfSampleOutput> trainTargets;
	std::vector<NeuralBrdfSampleInput> valIn;
	std::vector<NeuralBrdfSampleOutput> valTargets;
	SimdgroupNeuralBrdfEngine::generateAnisoIridescentDataset( kTrainCount, 0xA1150001u, trainIn, trainTargets );
	SimdgroupNeuralBrdfEngine::generateAnisoIridescentDataset( kValCount, 0xB2260002u, valIn, valTargets );

	const BrdfTrainingReport rep = SimdgroupNeuralBrdfEngine::trainAnisoIridescentBrdf(
		trainIn, trainTargets, outTrainedWeights, cfg.neuralBrdfTrainEpochs, cfg.neuralBrdfTrainLr, 0x51D6B0DFu );

	CHECK( rep.epochsRun == cfg.neuralBrdfTrainEpochs );
	CHECK( rep.finalFp32Rmse < cfg.neuralBrdfTargetRmse );
	CHECK( rep.finalFp16Rmse < cfg.neuralBrdfTargetRmse );
	CHECK( rep.finalFp16Rmse < rep.initialRmse * 0.25f );

	SimdgroupNeuralBrdfEngine engine;
	std::string errStr;
	CHECK( engine.initializeGpu( gpu, lib, cfg, &errStr ) );
	if ( !engine.isGpuReady() ) {
		std::cerr << "[FAIL] SimdgroupNeuralBrdfEngine GPU init failed: " << errStr << "\n";
		return;
	}
	engine.uploadWeights( outTrainedWeights );

	// 1a. Execute simdgroup_half8x8 GPU kernel on full 256-sample training set.
	CHECK( engine.uploadSamples( trainIn ) == kTrainCount );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeSimdgroupInference( cmd, kTrainCount ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	std::vector<NeuralBrdfSampleOutput> cpuTrainFp32( kTrainCount );
	std::vector<NeuralBrdfSampleOutput> cpuTrainFp16( kTrainCount );
	engine.evaluateBatchCpuFp32( outTrainedWeights, trainIn, cpuTrainFp32 );
	engine.evaluateBatchCpuFp16( outTrainedWeights, trainIn, cpuTrainFp16 );

	const auto gpuTrainOut = engine.gpuOutputs( kTrainCount );
	auditFiniteBrdfOutputs( gpuTrainOut );
	const float trainErrVsFp32 = SimdgroupNeuralBrdfEngine::computeMaxAbsDiff( gpuTrainOut, cpuTrainFp32 );
	const float trainErrVsFp16 = SimdgroupNeuralBrdfEngine::computeMaxAbsDiff( gpuTrainOut, cpuTrainFp16 );
	const float trainGpuRmse = SimdgroupNeuralBrdfEngine::computeOutputRmse( gpuTrainOut, trainTargets );
	CHECK( trainErrVsFp32 < cfg.neuralBrdfFp16ParityTolerance );
	CHECK( trainErrVsFp16 < cfg.neuralBrdfFp16ParityTolerance );
	CHECK( trainGpuRmse < cfg.neuralBrdfTargetRmse );

	// 1b. Execute simdgroup_half8x8 GPU kernel on unseen 133-sample validation set (partial 8-sample tail batch).
	CHECK( engine.uploadSamples( valIn ) == kValCount );
	engine.stampOutputSentinel( kValCount, 999.0f );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeSimdgroupInference( cmd, kValCount ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	std::vector<NeuralBrdfSampleOutput> cpuValFp32( kValCount );
	std::vector<NeuralBrdfSampleOutput> cpuValFp16( kValCount );
	engine.evaluateBatchCpuFp32( outTrainedWeights, valIn, cpuValFp32 );
	engine.evaluateBatchCpuFp16( outTrainedWeights, valIn, cpuValFp16 );

	const auto gpuValWithSentinel = engine.gpuOutputs( kValCount + 1u );
	const auto gpuValOut = gpuValWithSentinel.subspan( 0u, kValCount );
	auditFiniteBrdfOutputs( gpuValOut );
	CHECK_NEAR( gpuValWithSentinel[kValCount].roughness, 999.0, 1e-6 );
	CHECK_NEAR( gpuValWithSentinel[kValCount].diffuseRgb[0], 999.0, 1e-6 );

	const float valErrVsFp32 = SimdgroupNeuralBrdfEngine::computeMaxAbsDiff( gpuValOut, cpuValFp32 );
	const float valErrVsFp16 = SimdgroupNeuralBrdfEngine::computeMaxAbsDiff( gpuValOut, cpuValFp16 );
	const float valGpuRmse = SimdgroupNeuralBrdfEngine::computeOutputRmse( gpuValOut, valTargets );
	CHECK( valErrVsFp32 < cfg.neuralBrdfFp16ParityTolerance );
	CHECK( valErrVsFp16 < cfg.neuralBrdfFp16ParityTolerance );
	CHECK( valGpuRmse < cfg.neuralBrdfTargetRmse );

	// 1c. Verify anisotropy (cosPhiD) and iridescence (cosThetaD) physical response on GPU.
	std::array<NeuralBrdfSampleInput, 4> probes{};
	// Probe 0 vs 1: fixed theta_h, theta_d, high anisotropy latent, cosPhiD = 1 vs cosPhiD = 0.
	probes[0] = NeuralBrdfSampleInput{ 0.92f, std::sqrt( 1.0f - 0.92f * 0.92f ), 0.85f, 1.0f,
									   { 0.3f, 0.85f, 0.4f, 0.2f } };
	probes[1] = NeuralBrdfSampleInput{ 0.92f, std::sqrt( 1.0f - 0.92f * 0.92f ), 0.85f, 0.0f,
									   { 0.3f, 0.85f, 0.4f, 0.2f } };
	// Probe 2 vs 3: near-specular theta_h, grazing vs normal cosThetaD for iridescent color shift.
	probes[2] = NeuralBrdfSampleInput{ 0.98f, std::sqrt( 1.0f - 0.98f * 0.98f ), 0.96f, 0.5f,
									   { -0.2f, 0.2f, 0.75f, -0.3f } };
	probes[3] = NeuralBrdfSampleInput{ 0.98f, std::sqrt( 1.0f - 0.98f * 0.98f ), 0.30f, 0.5f,
									   { -0.2f, 0.2f, 0.75f, -0.3f } };
	CHECK( engine.uploadSamples( probes ) == 4u );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeSimdgroupInference( cmd, 4u ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	const auto gpuProbes = engine.gpuOutputs( 4u );
	auditFiniteBrdfOutputs( gpuProbes );
	// Anisotropy: cosPhiD=1 has higher directional roughness than cosPhiD=0.
	CHECK( gpuProbes[0].roughness > gpuProbes[1].roughness + 0.08f );
	// Iridescence: R/B chromatic ratio shifts cleanly between normal and grazing difference angle.
	const float rbNormal = gpuProbes[2].specularRgb[0] / std::max( gpuProbes[2].specularRgb[2], 1e-4f );
	const float rbGrazing = gpuProbes[3].specularRgb[0] / std::max( gpuProbes[3].specularRgb[2], 1e-4f );
	CHECK( std::fabs( rbNormal - rbGrazing ) > 0.20f );

	std::cout << "  -> simdgroup_half8x8 GPU: trainRMSE=" << std::fixed << std::setprecision( 5 ) << trainGpuRmse
			  << ", unseenValRMSE=" << valGpuRmse << " (< 0.02), maxErrVsFp32=" << std::scientific
			  << std::setprecision( 3 ) << std::max( trainErrVsFp32, valErrVsFp32 )
			  << ", maxErrVsFp16=" << std::max( trainErrVsFp16, valErrVsFp16 ) << " (< 2e-3), trainMs=" << std::fixed
			  << std::setprecision( 1 ) << rep.elapsedMs << "\n";
}

// ============================================================================
// Suite 2: Relightable BRDF-Decomposed 4D Gaussian Splats
//          (Rotating Light cos(N,L), Shadow Occlusion, Wet-Film Darkening &
//           Specular Boost, Decay Modulation, Multi-Light < 1e-4 GPU Parity)
// ============================================================================
void suite2Relightable4DgsSplats( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
								  const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg ) {
	std::cout << "[Suite 2] Relightable BRDF-Decomposed 4DGS Splats (cos(N,L), shadows, wet-film, < 1e-4 parity)...\n";

	Relightable4DgsShadingEngine engine;
	std::string errStr;
	CHECK( engine.initializeGpu( gpu, lib, cfg, &errStr ) );
	if ( !engine.isGpuReady() ) {
		std::cerr << "[FAIL] Relightable4DgsShadingEngine GPU init failed: " << errStr << "\n";
		return;
	}

	const simd_float3 camPos = simd_make_float3( 0.0f, 3.0f, 0.0f );
	const simd_float3 zeroAmb = simd_make_float3( 0.0f, 0.0f, 0.0f );

	// 2a. Rotating directional light cosine law dot(N, L) sweep.
	const std::array<Relightable4DgsSplat, 1> matteSplat = { {
		makeTestSplat( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
					   simd_make_float3( 0.72f, 0.54f, 0.36f ), 0.85f, 0.0f ),
	} };
	CHECK( engine.uploadSplats( matteSplat ) == 1u );

	const std::array<float, 5> anglesDeg = { { 0.0f, 30.0f, 60.0f, 75.0f, 120.0f } };
	std::array<Relit4DgsSplatOutput, 5> rotGpuOut{};
	float worstRotParity = 0.0f;

	for ( size_t i = 0u; i < anglesDeg.size(); ++i ) {
		const float rad = anglesDeg[i] * ( kSf4cPi / 180.0f );
		const std::array<DynamicLightPrompt, 1> dirLight = { {
			Relightable4DgsShadingEngine::makeDirectionalLight(
				simd_make_float3( std::sin( rad ), std::cos( rad ), 0.0f ),
				simd_make_float3( 2.0f, 2.0f, 2.0f ) ),
		} };
		CHECK( engine.uploadLights( dirLight ) == 1u );
		const Relight4DgsUniforms u = Relightable4DgsShadingEngine::makeUniforms( cfg, camPos, zeroAmb, 1u, 1u );

		std::array<Relit4DgsSplatOutput, 1> cpuOut{};
		engine.relightCpu( matteSplat, dirLight, u, cpuOut );

		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( engine.encodeRelightPass( cmd, u ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
		const auto gpuOut = engine.gpuOutputs( 1u );
		auditFiniteRelitOutputs( gpuOut );
		rotGpuOut[i] = gpuOut[0];
		worstRotParity = std::max( worstRotParity, Relightable4DgsShadingEngine::computeMaxAbsDiff( gpuOut, cpuOut ) );

		const float expectedCos = std::max( std::cos( rad ), 0.0f );
		CHECK_NEAR( rotGpuOut[i].ndotlPrimary, expectedCos, 1e-5 );
	}
	CHECK( worstRotParity < cfg.relightParityTolerance );
	CHECK( rotGpuOut[0].diffuseRgb[0] > 0.35f );
	// Verify diffuse brightness scales accurately with cos(theta) at 30 deg, 60 deg, 75 deg, and 0 at 120 deg!
	CHECK_NEAR( rotGpuOut[1].diffuseRgb[0] / rotGpuOut[0].diffuseRgb[0], std::cos( 30.0f * kSf4cPi / 180.0f ), 2e-3 );
	CHECK_NEAR( rotGpuOut[2].diffuseRgb[0] / rotGpuOut[0].diffuseRgb[0], std::cos( 60.0f * kSf4cPi / 180.0f ), 2e-3 );
	CHECK_NEAR( rotGpuOut[3].diffuseRgb[0] / rotGpuOut[0].diffuseRgb[0], std::cos( 75.0f * kSf4cPi / 180.0f ), 5e-3 );
	CHECK_NEAR( rotGpuOut[4].diffuseRgb[0], 0.0, 1e-6 );
	CHECK_NEAR( rotGpuOut[4].specularRgb[0], 0.0, 1e-6 );

	// 2b. Shadow occlusion test: unshadowed vs 50% shadowed vs 100% shadowed.
	const std::array<Relightable4DgsSplat, 3> shadowSplats = { {
		makeTestSplat( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
					   simd_make_float3( 0.6f, 0.5f, 0.4f ), 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
					   simd_make_float3( 0.08f, 0.06f, 0.04f ) ),
		makeTestSplat( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
					   simd_make_float3( 0.6f, 0.5f, 0.4f ), 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f,
					   simd_make_float3( 0.08f, 0.06f, 0.04f ) ),
		makeTestSplat( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
					   simd_make_float3( 0.6f, 0.5f, 0.4f ), 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
					   simd_make_float3( 0.08f, 0.06f, 0.04f ) ),
	} };
	const std::array<DynamicLightPrompt, 1> overheadLight = { {
		Relightable4DgsShadingEngine::makeDirectionalLight( simd_make_float3( 0.0f, 1.0f, 0.0f ),
															simd_make_float3( 2.2f, 2.0f, 1.8f ) ),
	} };
	CHECK( engine.uploadSplats( shadowSplats ) == 3u );
	CHECK( engine.uploadLights( overheadLight ) == 1u );
	const Relight4DgsUniforms uShad =
		Relightable4DgsShadingEngine::makeUniforms( cfg, camPos, simd_make_float3( 0.1f, 0.1f, 0.12f ), 3u, 1u );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeRelightPass( cmd, uShad ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	const auto shadOut = engine.gpuOutputs( 3u );
	auditFiniteRelitOutputs( shadOut );
	CHECK( shadOut[0].diffuseRgb[0] > 0.25f );
	CHECK_NEAR( shadOut[1].diffuseRgb[0], shadOut[0].diffuseRgb[0] * 0.5f, 1e-5 );
	CHECK_NEAR( shadOut[1].specularRgb[0], shadOut[0].specularRgb[0] * 0.5f, 1e-5 );
	CHECK_NEAR( shadOut[2].diffuseRgb[0], 0.0, 1e-6 );
	CHECK_NEAR( shadOut[2].specularRgb[0], 0.0, 1e-6 );
	// Ambient + residual SH0 remain visible inside full shadow.
	CHECK( shadOut[2].totalRgb[0] > 0.05f && shadOut[2].totalRgb[0] < shadOut[0].totalRgb[0] * 0.35f );

	// 2c. Wet-film Fresnel darkening + specular boost & Decay modulation.
	const std::array<Relightable4DgsSplat, 4> surfSplats = { {
		// 0: Dry porous dielectric
		makeTestSplat( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
					   simd_make_float3( 0.55f, 0.42f, 0.32f ), 0.68f, 0.0f, 0.0f, 0.0f, 0.0f ),
		// 1: Wet film (2.0 mm) porous dielectric -> darkened diffuse + sharp specular boost!
		makeTestSplat( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
					   simd_make_float3( 0.55f, 0.42f, 0.32f ), 0.68f, 0.0f, 0.0f, 2.0f, 0.0f ),
		// 2: Clean smooth surface
		makeTestSplat( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
					   simd_make_float3( 0.70f, 0.58f, 0.44f ), 0.25f, 0.0f, 0.0f, 0.0f, 0.0f ),
		// 3: Decayed weathered surface (decayMask = 0.9) -> roughened & darkened!
		makeTestSplat( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
					   simd_make_float3( 0.70f, 0.58f, 0.44f ), 0.25f, 0.0f, 0.0f, 0.0f, 0.9f ),
	} };
	// Specular-aligned view & light (V = (0, 0.8, 0.6), L = (0, 0.8, -0.6) -> H = +Y = N!).
	const std::array<DynamicLightPrompt, 1> specLight = { {
		Relightable4DgsShadingEngine::makeDirectionalLight( simd_make_float3( 0.0f, 0.8f, -0.6f ),
															simd_make_float3( 2.4f, 2.4f, 2.4f ) ),
	} };
	CHECK( engine.uploadSplats( surfSplats ) == 4u );
	CHECK( engine.uploadLights( specLight ) == 1u );
	const Relight4DgsUniforms uSurf = Relightable4DgsShadingEngine::makeUniforms(
		cfg, simd_make_float3( 0.0f, 2.4f, 1.8f ), zeroAmb, 4u, 1u );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeRelightPass( cmd, uSurf ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	const auto surfOut = engine.gpuOutputs( 4u );
	auditFiniteRelitOutputs( surfOut );
	// Wet film darkens diffuse albedo and boosts specular highlight substantially.
	CHECK( surfOut[1].diffuseRgb[0] < surfOut[0].diffuseRgb[0] * 0.75f );
	CHECK( surfOut[1].specularRgb[0] > surfOut[0].specularRgb[0] * 2.5f );
	CHECK( surfOut[1].effectiveRough < surfOut[0].effectiveRough );
	CHECK( surfOut[1].wetCoatFactor > 0.70f );
	// Decay roughens surface and darkens albedo.
	CHECK( surfOut[3].effectiveRough > surfOut[2].effectiveRough + 0.15f );
	CHECK( surfOut[3].diffuseRgb[0] < surfOut[2].diffuseRgb[0] );

	// 2d. 256-splat heterogeneous scene under simultaneous Directional + Point + Area lights (< 1e-4 CPU<->GPU).
	constexpr uint32_t kSceneCount = 256u;
	std::vector<Relightable4DgsSplat> sceneSplats( kSceneCount );
	uint32_t rng = 0x4D65F123u;
	for ( uint32_t i = 0u; i < kSceneCount; ++i ) {
		const simd_float3 pos = simd_make_float3( engine::shaders::frontier::detail::nextDetSigned( rng ) * 4.0f,
												  engine::shaders::frontier::detail::nextDetSigned( rng ) * 2.0f,
												  engine::shaders::frontier::detail::nextDetSigned( rng ) * 4.0f );
		const simd_float3 nrm = sf4cNormalize3(
			simd_make_float3( engine::shaders::frontier::detail::nextDetSigned( rng ),
							  0.3f + engine::shaders::frontier::detail::nextDetUnit01( rng ),
							  engine::shaders::frontier::detail::nextDetSigned( rng ) ),
			simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		const simd_float3 alb = simd_make_float3( 0.15f + 0.8f * engine::shaders::frontier::detail::nextDetUnit01( rng ),
												  0.15f + 0.8f * engine::shaders::frontier::detail::nextDetUnit01( rng ),
												  0.15f + 0.8f * engine::shaders::frontier::detail::nextDetUnit01( rng ) );
		const float rough = 0.08f + 0.88f * engine::shaders::frontier::detail::nextDetUnit01( rng );
		const float metal = ( ( i % 3u ) == 0u ) ? ( 0.7f + 0.3f * engine::shaders::frontier::detail::nextDetUnit01( rng ) )
												 : ( 0.2f * engine::shaders::frontier::detail::nextDetUnit01( rng ) );
		const float sss = ( ( i % 4u ) == 0u ) ? ( 0.6f * engine::shaders::frontier::detail::nextDetUnit01( rng ) ) : 0.0f;
		const float wet = ( ( i % 2u ) == 0u ) ? ( 2.5f * engine::shaders::frontier::detail::nextDetUnit01( rng ) ) : 0.0f;
		const float decay = ( ( i % 5u ) == 0u ) ? engine::shaders::frontier::detail::nextDetUnit01( rng ) : 0.0f;
		const float shad = ( ( i % 7u ) == 0u ) ? ( 0.8f * engine::shaders::frontier::detail::nextDetUnit01( rng ) ) : 0.0f;
		const simd_float3 sh0 = simd_make_float3( 0.04f, 0.03f, 0.05f );
		uint32_t flg = kSplatFlagActive;
		if ( ( i % 6u ) == 0u ) {
			flg |= kSplatFlagRotateNormalByQuat;
		}
		sceneSplats[i] = makeTestSplat( pos, nrm, alb, rough, metal, sss, wet, decay, shad, sh0, flg );
		if ( ( flg & kSplatFlagRotateNormalByQuat ) != 0u ) {
			sceneSplats[i].rotQuat[0] = engine::shaders::frontier::detail::nextDetSigned( rng ) * 0.4f;
			sceneSplats[i].rotQuat[1] = engine::shaders::frontier::detail::nextDetSigned( rng ) * 0.4f;
			sceneSplats[i].rotQuat[2] = engine::shaders::frontier::detail::nextDetSigned( rng ) * 0.4f;
			sceneSplats[i].rotQuat[3] = 1.0f;
		}
	}

	const std::array<DynamicLightPrompt, 3> multiLights = { {
		Relightable4DgsShadingEngine::makeDirectionalLight( simd_make_float3( 0.4f, 0.8f, 0.45f ),
															simd_make_float3( 1.9f, 1.75f, 1.55f ), 0.0f, 0.04f ),
		Relightable4DgsShadingEngine::makePointLight( simd_make_float3( -1.8f, 2.2f, 1.5f ),
													  simd_make_float3( 6.0f, 3.2f, 1.8f ), 10.0f, 0.1f ),
		Relightable4DgsShadingEngine::makeAreaLight( simd_make_float3( 2.0f, 3.0f, -1.2f ),
													 simd_make_float3( -0.3f, -0.9f, 0.3f ),
													 simd_make_float3( 4.5f, 5.2f, 6.0f ), 0.85f, 1.1f, 0.0f ),
	} };

	CHECK( engine.uploadSplats( sceneSplats ) == kSceneCount );
	CHECK( engine.uploadLights( multiLights ) == 3u );
	const Relight4DgsUniforms uScene = Relightable4DgsShadingEngine::makeUniforms(
		cfg, simd_make_float3( 0.5f, 2.8f, 6.0f ), simd_make_float3( 0.08f, 0.10f, 0.13f ), kSceneCount, 3u );

	std::vector<Relit4DgsSplatOutput> cpuSceneOut( kSceneCount );
	engine.relightCpu( sceneSplats, multiLights, uScene, cpuSceneOut );

	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeRelightPass( cmd, uScene ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	const auto gpuSceneOut = engine.gpuOutputs( kSceneCount );
	auditFiniteRelitOutputs( gpuSceneOut );
	const float sceneParityErr = Relightable4DgsShadingEngine::computeMaxAbsDiff( gpuSceneOut, cpuSceneOut );
	CHECK( sceneParityErr < cfg.relightParityTolerance );

	std::cout << "  -> Relightable 4DGS: cos(N,L) verified, shadow drop=100%, wetSpecBoost=" << std::fixed
			  << std::setprecision( 2 ) << ( surfOut[1].specularRgb[0] / std::max( surfOut[0].specularRgb[0], 1e-6f ) )
			  << "x, multiLightParity=" << std::scientific << std::setprecision( 3 ) << sceneParityErr
			  << " (< 1e-4)\n";
}

// ============================================================================
// Suite 3: Live GPU Differentiable Relighting & LookDev Auto-Matcher
//          (Finite-Diff Adjoint Check, > 95% MSE Drop in <= 60 Iters, < 200 ms)
// ============================================================================
void suite3DifferentiableLookdevFitter( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
										const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg ) {
	std::cout << "[Suite 3] Live GPU Differentiable LookDev Auto-Matcher (> 95% MSE drop <= 60 iters, < 200 ms)...\n";

	GpuDifferentiableLookdevFitter fitter;
	std::string errStr;
	CHECK( fitter.initializeGpu( gpu, lib, cfg, &errStr ) );
	if ( !fitter.isGpuReady() ) {
		std::cerr << "[FAIL] GpuDifferentiableLookdevFitter GPU init failed: " << errStr << "\n";
		return;
	}

	constexpr uint32_t kW = 48u;
	constexpr uint32_t kH = 48u;
	constexpr uint32_t kPixCount = kW * kH;
	const simd_float3 keyDir = sf4cNormalize3( simd_make_float3( 0.42f, 0.52f, 0.74f ),
											   simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const simd_float3 keyRgb = simd_make_float3( 2.6f, 2.5f, 2.4f );
	constexpr float kAmbientIrr = 0.22f;

	// Hidden target 1: coated semi-metallic crimson lacquer.
	const std::array<float, kLookdevParamCount> target1 = { { 0.76f, 0.24f, 0.14f, 0.42f, 0.45f, 0.72f } };
	const std::array<float, kLookdevParamCount> init1 = { { 0.35f, 0.35f, 0.35f, 0.72f, 0.10f, 0.10f } };

	std::vector<LookdevSwatchPixel> swatch1;
	GpuDifferentiableLookdevFitter::generateLookdevSphereSwatch( kW, kH, target1, keyDir, keyRgb, kAmbientIrr,
																 swatch1 );
	CHECK( fitter.uploadSwatchPixels( swatch1 ) == kPixCount );

	// 3a. Exact reverse-mode adjoint gradient check vs CPU and central finite differences!
	const std::array<float, kLookdevParamCount> probeP = { { 0.44f, 0.52f, 0.60f, 0.56f, 0.28f, 0.34f } };
	const DiffLookdevFitState probeState = GpuDifferentiableLookdevFitter::makeInitialFitState( probeP, cfg );
	fitter.uploadFitState( probeState );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( fitter.encodeEvaluateGradients( cmd, kPixCount ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	const DiffLookdevFitState gpuGradState = fitter.readFitState();
	auditFiniteFitState( gpuGradState );

	float cpuGradRaw[6]{};
	float cpuLossRaw = 0.0f;
	float cpuWeightRaw = 0.0f;
	GpuDifferentiableLookdevFitter::evaluateAdjointCpu( swatch1, probeState, cpuGradRaw, cpuLossRaw, cpuWeightRaw );
	const float invW = 1.0f / std::max( cpuWeightRaw, 1e-6f );

	float maxGpuVsCpuGradErr = 0.0f;
	float maxAdjointVsFdErr = 0.0f;
	constexpr float kFdEps = 2.0e-4f;
	for ( uint32_t k = 0u; k < kLookdevParamCount; ++k ) {
		const float cpuG = cpuGradRaw[k] * invW;
		const float gpuG = gpuGradState.grad[k];
		maxGpuVsCpuGradErr = std::max( maxGpuVsCpuGradErr, std::fabs( gpuG - cpuG ) );

		DiffLookdevFitState sPlus = probeState;
		DiffLookdevFitState sMinus = probeState;
		sPlus.params[k] += kFdEps;
		sMinus.params[k] -= kFdEps;
		float dummyG[6]{};
		float lPlus = 0.0f;
		float wPlus = 0.0f;
		float lMinus = 0.0f;
		float wMinus = 0.0f;
		GpuDifferentiableLookdevFitter::evaluateAdjointCpu( swatch1, sPlus, dummyG, lPlus, wPlus );
		GpuDifferentiableLookdevFitter::evaluateAdjointCpu( swatch1, sMinus, dummyG, lMinus, wMinus );
		const float fdGrad = ( lPlus / wPlus - lMinus / wMinus ) / ( 2.0f * kFdEps );
		const float denom = std::max( 1.0f, std::fabs( fdGrad ) );
		maxAdjointVsFdErr = std::max( maxAdjointVsFdErr, std::fabs( gpuG - fdGrad ) / denom );
	}
	CHECK( maxGpuVsCpuGradErr < 1e-5f );
	CHECK( maxAdjointVsFdErr < 2e-3f );

	// 3b. Live GPU Adam optimization on target 1 (<= 60 iterations, < 200 ms, > 95% MSE reduction).
	const DiffLookdevFitState startState1 = GpuDifferentiableLookdevFitter::makeInitialFitState( init1, cfg );
	fitter.uploadFitState( startState1 );

	const auto tGpu0 = std::chrono::steady_clock::now();
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( fitter.encodeFitIterations( cmd, kPixCount, cfg.lookdevMaxIterations, cfg.lookdevTargetMse,
										   cfg.lookdevLrDecayPerIter ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	const auto tGpu1 = std::chrono::steady_clock::now();
	const double gpuFitMs1 = std::chrono::duration<double, std::milli>( tGpu1 - tGpu0 ).count();

	const DiffLookdevFitState gpuFit1 = fitter.readFitState();
	auditFiniteFitState( gpuFit1 );
	CHECK( gpuFitMs1 < double( cfg.lookdevTimeBudgetMs ) );
	CHECK( gpuFit1.iteration <= cfg.lookdevMaxIterations );
	CHECK( gpuFit1.initialMse > 0.01f );
	const float reduction1 = 1.0f - ( gpuFit1.currentMse / std::max( gpuFit1.initialMse, 1e-9f ) );
	CHECK( reduction1 > cfg.lookdevMinMseReduction );

	float maxParamErr1 = 0.0f;
	for ( uint32_t k = 0u; k < kLookdevParamCount; ++k ) {
		maxParamErr1 = std::max( maxParamErr1, std::fabs( gpuFit1.params[k] - target1[k] ) );
	}
	CHECK( maxParamErr1 < 0.06f );

	// Verify CPU reference Adam matches live GPU Adam trajectory.
	DiffLookdevFitState cpuFit1 = startState1;
	fitter.fitCpu( swatch1, cpuFit1, cfg.lookdevMaxIterations, cfg.lookdevTargetMse, cfg.lookdevLrDecayPerIter );
	float maxGpuVsCpuParamDiff = 0.0f;
	for ( uint32_t k = 0u; k < kLookdevParamCount; ++k ) {
		maxGpuVsCpuParamDiff = std::max( maxGpuVsCpuParamDiff, std::fabs( gpuFit1.params[k] - cpuFit1.params[k] ) );
	}
	CHECK( maxGpuVsCpuParamDiff < 2e-3f );

	// 3c. Second distinct hidden target: coated high-metal gold.
	const std::array<float, kLookdevParamCount> target2 = { { 0.90f, 0.72f, 0.28f, 0.38f, 0.88f, 0.55f } };
	const std::array<float, kLookdevParamCount> init2 = { { 0.25f, 0.45f, 0.65f, 0.75f, 0.15f, 0.05f } };
	std::vector<LookdevSwatchPixel> swatch2;
	GpuDifferentiableLookdevFitter::generateLookdevSphereSwatch( kW, kH, target2, keyDir, keyRgb, kAmbientIrr,
																 swatch2 );
	CHECK( fitter.uploadSwatchPixels( swatch2 ) == kPixCount );
	fitter.uploadFitState( GpuDifferentiableLookdevFitter::makeInitialFitState( init2, cfg ) );

	const auto tGpu2Start = std::chrono::steady_clock::now();
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( fitter.encodeFitIterations( cmd, kPixCount, cfg.lookdevMaxIterations, cfg.lookdevTargetMse,
										   cfg.lookdevLrDecayPerIter ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	const auto tGpu2End = std::chrono::steady_clock::now();
	const double gpuFitMs2 = std::chrono::duration<double, std::milli>( tGpu2End - tGpu2Start ).count();

	const DiffLookdevFitState gpuFit2 = fitter.readFitState();
	auditFiniteFitState( gpuFit2 );
	CHECK( gpuFitMs2 < double( cfg.lookdevTimeBudgetMs ) );
	CHECK( gpuFit2.iteration <= cfg.lookdevMaxIterations );
	const float reduction2 = 1.0f - ( gpuFit2.currentMse / std::max( gpuFit2.initialMse, 1e-9f ) );
	CHECK( reduction2 > cfg.lookdevMinMseReduction );

	float maxParamErr2 = 0.0f;
	for ( uint32_t k = 0u; k < kLookdevParamCount; ++k ) {
		maxParamErr2 = std::max( maxParamErr2, std::fabs( gpuFit2.params[k] - target2[k] ) );
	}
	CHECK( maxParamErr2 < 0.08f );

	std::cout << "  -> GPU LookDev Fitter: adjointVsFD=" << std::scientific << std::setprecision( 2 )
			  << maxAdjointVsFdErr << ", target1 drop=" << std::fixed << std::setprecision( 2 ) << ( reduction1 * 100.0f )
			  << "% in " << gpuFit1.iteration << " iters (" << gpuFitMs1 << " ms, maxParamErr=" << std::setprecision( 4 )
			  << maxParamErr1 << "), target2 drop=" << std::setprecision( 2 ) << ( reduction2 * 100.0f ) << "% in "
			  << gpuFit2.iteration << " iters (" << gpuFitMs2 << " ms)\n";
}

// ============================================================================
// Suite 4: Zero Steady-State CPU Allocations & Flat GPU Memory Across Frames
// ============================================================================
void suite4ZeroSteadyStateAllocations( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
									   const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg,
									   const NeuralBrdfMlpWeights& trainedWeights ) {
	std::cout << "[Suite 4] Zero Steady-State CPU Allocations & Flat GPU Memory Proof...\n";

	SimdgroupNeuralBrdfEngine brdfEng;
	Relightable4DgsShadingEngine relightEng;
	GpuDifferentiableLookdevFitter lookdevEng;
	std::string errStr;
	CHECK( brdfEng.initializeGpu( gpu, lib, cfg, &errStr ) );
	CHECK( relightEng.initializeGpu( gpu, lib, cfg, &errStr ) );
	CHECK( lookdevEng.initializeGpu( gpu, lib, cfg, &errStr ) );

	std::vector<NeuralBrdfSampleInput> brdfIn;
	std::vector<NeuralBrdfSampleOutput> brdfTgt;
	SimdgroupNeuralBrdfEngine::generateAnisoIridescentDataset( 64u, 0x7777u, brdfIn, brdfTgt );
	std::vector<NeuralBrdfSampleOutput> cpuBrdfOut( 64u );

	std::vector<Relightable4DgsSplat> splats( 64u );
	for ( uint32_t i = 0u; i < 64u; ++i ) {
		splats[i] = makeTestSplat( simd_make_float3( float( i ) * 0.1f, 0.0f, 0.0f ),
								   simd_make_float3( 0.0f, 1.0f, 0.0f ), simd_make_float3( 0.6f, 0.4f, 0.3f ), 0.4f,
								   0.2f );
	}
	const std::array<DynamicLightPrompt, 1> lights = { {
		Relightable4DgsShadingEngine::makeDirectionalLight( simd_make_float3( 0.3f, 0.9f, 0.3f ),
															simd_make_float3( 2.0f, 2.0f, 2.0f ) ),
	} };
	std::vector<Relit4DgsSplatOutput> cpuRelightOut( 64u );

	std::vector<LookdevSwatchPixel> swatch;
	const std::array<float, kLookdevParamCount> tgt = { { 0.70f, 0.30f, 0.20f, 0.40f, 0.40f, 0.60f } };
	const std::array<float, kLookdevParamCount> ini = { { 0.40f, 0.40f, 0.40f, 0.65f, 0.15f, 0.15f } };
	GpuDifferentiableLookdevFitter::generateLookdevSphereSwatch(
		32u, 32u, tgt, simd_make_float3( 0.4f, 0.5f, 0.7f ), simd_make_float3( 2.5f, 2.5f, 2.5f ), 0.2f, swatch );
	const DiffLookdevFitState initState = GpuDifferentiableLookdevFitter::makeInitialFitState( ini, cfg );
	const Relight4DgsUniforms relightU = Relightable4DgsShadingEngine::makeUniforms(
		cfg, simd_make_float3( 0.0f, 2.0f, 3.0f ), simd_make_float3( 0.1f, 0.1f, 0.1f ), 64u, 1u );

	brdfEng.uploadWeights( trainedWeights );
	(void)brdfEng.uploadSamples( brdfIn );
	(void)relightEng.uploadSplats( splats );
	(void)relightEng.uploadLights( lights );
	(void)lookdevEng.uploadSwatchPixels( swatch );
	lookdevEng.uploadFitState( initState );

	// Warm up 3 full GPU frames so Apple's Metal driver command pools stabilize.
	for ( int w = 0; w < 3; ++w ) {
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( brdfEng.encodeSimdgroupInference( cmd, 64u ) );
			CHECK( relightEng.encodeRelightPass( cmd, relightU ) );
			CHECK( lookdevEng.encodeFitIterations( cmd, 1024u, 4u, cfg.lookdevTargetMse, cfg.lookdevLrDecayPerIter ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
	}

	const size_t gpuBytesBefore =
		brdfEng.gpuAllocatedBytes() + relightEng.gpuAllocatedBytes() + lookdevEng.gpuAllocatedBytes();
	const NSUInteger devBytesBefore = [gpu currentAllocatedSize];
	uint64_t steadyAllocs = 0u;

	for ( int frame = 0; frame < 10; ++frame ) {
		{
			ScopedZeroAllocProbe probe;
			brdfEng.uploadWeights( trainedWeights );
			(void)brdfEng.uploadSamples( brdfIn );
			brdfEng.evaluateBatchCpuFp16( trainedWeights, brdfIn, cpuBrdfOut );
			(void)brdfEng.gpuOutputs( 64u );

			(void)relightEng.uploadSplats( splats );
			(void)relightEng.uploadLights( lights );
			relightEng.relightCpu( splats, lights, relightU, cpuRelightOut );
			(void)relightEng.gpuOutputs( 64u );

			(void)lookdevEng.uploadSwatchPixels( swatch );
			lookdevEng.uploadFitState( initState );
			DiffLookdevFitState cpuState = initState;
			lookdevEng.fitCpu( swatch, cpuState, 4u, cfg.lookdevTargetMse, cfg.lookdevLrDecayPerIter );
			(void)lookdevEng.readFitState();
			steadyAllocs += probe.allocations();
		}

		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( brdfEng.encodeSimdgroupInference( cmd, 64u ) );
			CHECK( relightEng.encodeRelightPass( cmd, relightU ) );
			CHECK( lookdevEng.encodeFitIterations( cmd, 1024u, 4u, cfg.lookdevTargetMse, cfg.lookdevLrDecayPerIter ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
	}

	const size_t gpuBytesAfter =
		brdfEng.gpuAllocatedBytes() + relightEng.gpuAllocatedBytes() + lookdevEng.gpuAllocatedBytes();
	const NSUInteger devBytesAfter = [gpu currentAllocatedSize];

	CHECK( steadyAllocs == 0u );
	CHECK( gpuBytesAfter == gpuBytesBefore );
	CHECK( devBytesAfter <= devBytesBefore + 65536u );
	std::cout << "  -> 10 steady-state frames: cpuAllocs=" << steadyAllocs << ", engineGpuBytes=" << gpuBytesAfter
			  << " B (flat)\n";
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		if ( gpu == nil ) {
			std::cerr << "[FAIL] No Apple Silicon Metal device available\n";
			return 1;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		if ( queue == nil ) {
			std::cerr << "[FAIL] Failed creating MTLCommandQueue\n";
			return 1;
		}
		std::cout << "=== SimdgroupNeuralBrdfAndRelightable4Dgs Live Verification on " << gpu.name.UTF8String
				  << " ===\n";

		id<MTLLibrary> lib = compileWave4CLibraryStrict( gpu );
		if ( lib == nil ) {
			return 1;
		}

		SimdgroupNeuralBrdfAndRelightable4DgsConfig cfg{};
		suite0AbiConfigAndDisabledPath( gpu, lib, cfg );

		NeuralBrdfMlpWeights trainedWeights{};
		suite1SimdgroupNeuralBrdf( gpu, queue, lib, cfg, trainedWeights );
		suite2Relightable4DgsSplats( gpu, queue, lib, cfg );
		suite3DifferentiableLookdevFitter( gpu, queue, lib, cfg );
		suite4ZeroSteadyStateAllocations( gpu, queue, lib, cfg, trainedWeights );

		CHECK( gNonFiniteCount == 0u );

		if ( gFailures != 0 ) {
			std::cerr << "=== FAILED SimdgroupNeuralBrdfAndRelightable4DgsTest (" << gFailures << " failures, "
					  << gNonFiniteCount << " non-finite values) ===\n";
			return 1;
		}
		std::cout << "=== ALL SUITES PASSED (0 failures, 0 NaN/Inf, 0 steady-state allocs) ===\n";
		return 0;
	}
}
