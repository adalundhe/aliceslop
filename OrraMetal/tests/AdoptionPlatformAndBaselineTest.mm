// Comprehensive Verification Suite for Master Lane P0-A:
//   - Phase 0 Item 2: Computed Module Adoption Status + Lockless Live `ran` Registry
//     (OrraMetal/Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.{h,hpp})
//     (OrraMetal/Engine/Config/Core/Diagnostics/module_adoption_and_platform_config.json)
//   - Phase 0 Item 8: Explicit Platform Contract, Startup Metal / Apple Silicon
//     Feature Gate & Hardware Topology-Derived Thread Counts
//   - Phase 3 Item 3: Versioned Raw-Sample Benchmark Baseline Store, Statistical
//     Regression Gate & Zero-Unmeasured-Multiplier Policy
//     (OrraMetal/Engine/Diagnostics/BenchmarkBaselineStore.{h,hpp})
//     (OrraMetal/Engine/Config/Diagnostics/benchmark_baseline_store_config.json)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.hpp"
#include "Engine/Diagnostics/BenchmarkBaselineStore.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mach-o/dyld.h>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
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
	if ( posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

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

// Exported non-inlined probe type & symbol inside `engine::core::platform` so
// our direct pure-C++20 Mach-O LC_SYMTAB parser verifies real linked symbols
// inside this test executable itself.
namespace engine::core::platform {

struct MachOSelfProbeType {
	uint32_t value = 0u;

	uint32_t computeChecksum( uint32_t seed ) const noexcept;
};

__attribute__( ( noinline, used ) ) uint32_t
MachOSelfProbeType::computeChecksum( uint32_t seed ) const noexcept {
	return ( value ^ seed ) * 2654435761u;
}

uint32_t machOSelfParseProbeSymbol( uint32_t x ) noexcept;

__attribute__( ( noinline, used ) ) uint32_t machOSelfParseProbeSymbol( uint32_t x ) noexcept {
	MachOSelfProbeType probe{ x + 17u };
	return probe.computeChecksum( x ^ 0xA5A5A5A5u );
}

} // namespace engine::core::platform

namespace {

using namespace engine::core;
using namespace engine::core::platform;
using namespace engine::diagnostics::benchmarks;

int gFailures = 0;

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

// Compile-time POD & ordering invariants.
static_assert( std::is_trivially_copyable_v<OsVersionPod> );
static_assert( std::is_trivially_copyable_v<CpuTopology> );
static_assert( std::is_trivially_copyable_v<PlatformCapabilitiesPod> );
static_assert( std::is_trivially_copyable_v<ModuleUseStatsPod> );
static_assert( std::is_trivially_copyable_v<AdoptionCountsPod> );
static_assert( std::is_trivially_copyable_v<ComputedSampleStats> );
static_assert( std::is_trivially_copyable_v<StatisticalGatePod> );
static_assert( adoptionLevelRank( AdoptionLevel::None ) < adoptionLevelRank( AdoptionLevel::Included ) );
static_assert( adoptionLevelRank( AdoptionLevel::Included ) < adoptionLevelRank( AdoptionLevel::Compiled ) );
static_assert( adoptionLevelRank( AdoptionLevel::Compiled ) < adoptionLevelRank( AdoptionLevel::Linked ) );
static_assert( adoptionLevelRank( AdoptionLevel::Linked ) < adoptionLevelRank( AdoptionLevel::Configured ) );
static_assert( adoptionLevelRank( AdoptionLevel::Configured ) < adoptionLevelRank( AdoptionLevel::Ran ) );

struct TempDirGuard {
	std::filesystem::path dir{};

	explicit TempDirGuard( std::string_view tag ) {
		std::error_code ec;
		dir = std::filesystem::temp_directory_path( ec ) /
			  ( std::string( "orra_" ) + std::string( tag ) + "_" +
				std::to_string( static_cast<long long>( ::getpid() ) ) );
		std::filesystem::remove_all( dir, ec );
		std::filesystem::create_directories( dir, ec );
	}

	~TempDirGuard() noexcept {
		std::error_code ec;
		if ( !dir.empty() ) {
			std::filesystem::remove_all( dir, ec );
		}
	}
};

void writeTextFile( const std::filesystem::path& path, std::string_view content ) {
	std::error_code ec;
	if ( path.has_parent_path() ) {
		std::filesystem::create_directories( path.parent_path(), ec );
	}
	std::ofstream out( path, std::ios::binary | std::ios::trunc );
	out.write( content.data(), static_cast<std::streamsize>( content.size() ) );
	out.flush();
}

std::filesystem::path currentExecutablePath() {
	uint32_t size = 0u;
	(void)_NSGetExecutablePath( nullptr, &size );
	std::string buf( size + 1u, '\0' );
	if ( _NSGetExecutablePath( buf.data(), &size ) != 0 ) {
		return {};
	}
	std::error_code ec;
	return std::filesystem::weakly_canonical( std::filesystem::path( buf.c_str() ), ec );
}

void markEpochProbeModule() {
	ORRA_MARK_MODULE_RAN( "Core/EpochProbeModule" );
}

void markHybridReflectionsModule() {
	ORRA_MARK_MODULE_RAN( "Render/Visuals/HybridReflections" );
}

void markEpsilonModule() {
	ORRA_MARK_MODULE_RAN( "Core/Epsilon" );
}

// Synthetic ConfigSchema for testing live ConfigRegistry adoption detection.
struct SyntheticDeltaConfig {
	uint32_t schemaVersion = 1u;
	uint32_t lanes = 4u;

	[[nodiscard]] static ConfigResult<SyntheticDeltaConfig> fromConfig( const ConfigObject& obj,
																		std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		SyntheticDeltaConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.lanes = r.requireUint( "lanes", 1u, 64u );
		if ( auto st = r.finishStrict(); !st ) {
			return configErr<SyntheticDeltaConfig>( std::move( st ).error() );
		}
		return configOk<SyntheticDeltaConfig>( cfg );
	}
};

void testSuite0ConfigsAndNegativeControls( ModuleAdoptionAndPlatformConfig& outPlatformCfg,
										   BenchmarkBaselineStoreConfig& outBenchCfg ) {
	ConfigRegistry registry;

	auto platRes = loadModuleAdoptionAndPlatformConfig( registry );
	CHECK( static_cast<bool>( platRes ) );
	if ( platRes ) {
		outPlatformCfg = *platRes.value();
		CHECK( outPlatformCfg.schemaVersion == 1u );
		CHECK( outPlatformCfg.minMacOsMajor == 14u );
		CHECK( outPlatformCfg.minMacOsMinor == 0u );
		CHECK( outPlatformCfg.minAppleGpuFamily == 7u );
		CHECK( outPlatformCfg.requireMetal31 );
		CHECK( outPlatformCfg.requireSimdgroupMatrix );
		CHECK( outPlatformCfg.requireStageBoundaryTimestampCounters );
		CHECK( outPlatformCfg.requireUnifiedMemory );
		CHECK( outPlatformCfg.failOnMissingPlatformFeature );
		CHECK( outPlatformCfg.maxTrackedRanModules == 1024u );
		CHECK( std::find( outPlatformCfg.frontierFolderMarkers.begin(),
						  outPlatformCfg.frontierFolderMarkers.end(),
						  "Frontier" ) != outPlatformCfg.frontierFolderMarkers.end() );
		CHECK( std::find( outPlatformCfg.frontierFolderMarkers.begin(),
						  outPlatformCfg.frontierFolderMarkers.end(),
						  "FrontierNext" ) != outPlatformCfg.frontierFolderMarkers.end() );
	}

	auto benchRes = loadBenchmarkBaselineStoreConfig( registry );
	CHECK( static_cast<bool>( benchRes ) );
	if ( benchRes ) {
		outBenchCfg = *benchRes.value();
		CHECK( outBenchCfg.schemaVersion == 1u );
		CHECK( outBenchCfg.baselineSchemaVersion == 1u );
		CHECK( outBenchCfg.minRawSamples == 15u );
		CHECK_NEAR( outBenchCfg.regressionThresholdPct, 5.0, 1e-9 );
		CHECK( outBenchCfg.requireQuietLeaseReceipt );
		CHECK( outBenchCfg.forbidUnmeasuredMultipliers );
	}

	// Negative controls for ModuleAdoptionAndPlatformConfig.
	{
		ConfigRegistry negReg;
		const std::string missingKeyJson = R"({"schema_version": 1, "min_macos_major": 14})";
		auto rMissing = negReg.loadFromMemory<ModuleAdoptionAndPlatformConfig>( "neg_missing", missingKeyJson );
		CHECK( !rMissing );
		CHECK( rMissing.error().code == ConfigErrorCode::MissingRequiredKey );

		const std::string wrongSchemaJson = R"({
			"schema_version": 2,
			"min_macos_major": 14, "min_macos_minor": 0, "min_apple_gpu_family": 7,
			"require_metal31": true, "require_simdgroup_matrix": true,
			"require_stage_boundary_timestamp_counters": true, "require_unified_memory": true,
			"require_raytracing": true, "fail_on_missing_platform_feature": true,
			"max_tracked_ran_modules": 1024, "max_session_receipts_read": 40,
			"frontier_folder_markers": ["Frontier"], "excluded_engine_folders": ["Config"],
			"bare_include_roots": ["Core"], "min_render_encode_threads": 2,
			"min_sim_worker_threads": 2, "min_io_worker_threads": 1, "min_compile_worker_threads": 2
		})";
		auto rSchema = negReg.loadFromMemory<ModuleAdoptionAndPlatformConfig>( "neg_schema", wrongSchemaJson );
		CHECK( !rSchema );
		CHECK( rSchema.error().code == ConfigErrorCode::SchemaVersionMismatch );

		const std::string unknownKeyJson = R"({
			"schema_version": 1, "unexpected_typo_key": true,
			"min_macos_major": 14, "min_macos_minor": 0, "min_apple_gpu_family": 7,
			"require_metal31": true, "require_simdgroup_matrix": true,
			"require_stage_boundary_timestamp_counters": true, "require_unified_memory": true,
			"require_raytracing": true, "fail_on_missing_platform_feature": true,
			"max_tracked_ran_modules": 1024, "max_session_receipts_read": 40,
			"frontier_folder_markers": ["Frontier"], "excluded_engine_folders": ["Config"],
			"bare_include_roots": ["Core"], "min_render_encode_threads": 2,
			"min_sim_worker_threads": 2, "min_io_worker_threads": 1, "min_compile_worker_threads": 2
		})";
		auto rUnknown = negReg.loadFromMemory<ModuleAdoptionAndPlatformConfig>( "neg_unk", unknownKeyJson );
		CHECK( !rUnknown );
		CHECK( rUnknown.error().code == ConfigErrorCode::UnknownKey );

		const std::string outOfRangeJson = R"({
			"schema_version": 1,
			"min_macos_major": 14, "min_macos_minor": 0, "min_apple_gpu_family": 7,
			"require_metal31": true, "require_simdgroup_matrix": true,
			"require_stage_boundary_timestamp_counters": true, "require_unified_memory": true,
			"require_raytracing": true, "fail_on_missing_platform_feature": true,
			"max_tracked_ran_modules": 99999, "max_session_receipts_read": 40,
			"frontier_folder_markers": ["Frontier"], "excluded_engine_folders": ["Config"],
			"bare_include_roots": ["Core"], "min_render_encode_threads": 2,
			"min_sim_worker_threads": 2, "min_io_worker_threads": 1, "min_compile_worker_threads": 2
		})";
		auto rRange = negReg.loadFromMemory<ModuleAdoptionAndPlatformConfig>( "neg_rng", outOfRangeJson );
		CHECK( !rRange );
		CHECK( rRange.error().code == ConfigErrorCode::RangeViolation );
	}

	// Negative controls for BenchmarkBaselineStoreConfig.
	{
		ConfigRegistry negReg;
		const std::string badMinSamplesJson = R"({
			"schema_version": 1, "baseline_schema_version": 1,
			"min_raw_samples": 1, "max_raw_samples_per_series": 1000,
			"regression_threshold_pct": 5.0, "improvement_threshold_pct": 5.0,
			"significance_alpha": 0.05, "bootstrap_resamples": 1000,
			"bootstrap_confidence_level": 0.95, "bootstrap_seed": 1337,
			"require_quiet_lease_receipt": true, "require_matching_hardware_fingerprint": true,
			"forbid_unmeasured_multipliers": true
		})";
		auto rLow = negReg.loadFromMemory<BenchmarkBaselineStoreConfig>( "bench_low", badMinSamplesJson );
		CHECK( !rLow );
		CHECK( rLow.error().code == ConfigErrorCode::RangeViolation );

		const std::string badUnknownJson = R"({
			"schema_version": 1, "baseline_schema_version": 1, "extra_field": 42,
			"min_raw_samples": 15, "max_raw_samples_per_series": 1000,
			"regression_threshold_pct": 5.0, "improvement_threshold_pct": 5.0,
			"significance_alpha": 0.05, "bootstrap_resamples": 1000,
			"bootstrap_confidence_level": 0.95, "bootstrap_seed": 1337,
			"require_quiet_lease_receipt": true, "require_matching_hardware_fingerprint": true,
			"forbid_unmeasured_multipliers": true
		})";
		auto rUnk = negReg.loadFromMemory<BenchmarkBaselineStoreConfig>( "bench_unk", badUnknownJson );
		CHECK( !rUnk );
		CHECK( rUnk.error().code == ConfigErrorCode::UnknownKey );

		const std::string badParseJson = R"({"schema_version": 1, "regression_threshold_pct": NaN})";
		auto rNan = negReg.loadFromMemory<BenchmarkBaselineStoreConfig>( "bench_nan", badParseJson );
		CHECK( !rNan );
		CHECK( rNan.error().code == ConfigErrorCode::ParseError );
	}
}

void testSuite1TopologyDiscovery( const ModuleAdoptionAndPlatformConfig& platformCfg ) {
	std::string osVerStr;
	std::string osBuildStr;
	std::string deployTargetStr;
	const OsVersionPod os = queryOsVersion( &osVerStr, &osBuildStr, &deployTargetStr );
	CHECK( os.major >= 14u );
	CHECK( !osVerStr.empty() );
	CHECK( !osBuildStr.empty() );
	CHECK( !deployTargetStr.empty() );

	const CpuTopology live = queryCpuTopology( platformCfg );
	CHECK( live.perfCoreCount > 0u );
	CHECK( live.totalPhysicalCores > 0u );
	CHECK( live.totalPhysicalCores >= live.perfCoreCount );
	CHECK( live.totalLogicalCores >= live.totalPhysicalCores );
	CHECK( live.cacheLineBytes >= 64u );
	CHECK( live.physicalMemoryBytes > 0ull );
	CHECK( live.renderEncodeThreads > 0u && live.renderEncodeThreads <= live.totalPhysicalCores );
	CHECK( live.simWorkerThreads > 0u && live.simWorkerThreads <= live.totalPhysicalCores );
	CHECK( live.ioWorkerThreads > 0u && live.ioWorkerThreads <= live.totalPhysicalCores );
	CHECK( live.compileWorkerThreads > 0u && live.compileWorkerThreads <= live.totalPhysicalCores );

	// Prove worker counts scale monotonically from hardware topology (zero hardcoded constants).
	CpuTopology smallChip{};
	smallChip.perfCoreCount = 4u;
	smallChip.effCoreCount = 2u;
	smallChip.totalPhysicalCores = 6u;
	computeTopologyDerivedWorkers( smallChip, platformCfg.minRenderEncodeThreads,
								   platformCfg.minSimWorkerThreads, platformCfg.minIoWorkerThreads,
								   platformCfg.minCompileWorkerThreads );

	CpuTopology largeChip{};
	largeChip.perfCoreCount = 12u;
	largeChip.effCoreCount = 4u;
	largeChip.totalPhysicalCores = 16u;
	computeTopologyDerivedWorkers( largeChip, platformCfg.minRenderEncodeThreads,
								   platformCfg.minSimWorkerThreads, platformCfg.minIoWorkerThreads,
								   platformCfg.minCompileWorkerThreads );

	CHECK( smallChip.renderEncodeThreads == 2u );
	CHECK( largeChip.renderEncodeThreads == 6u );
	CHECK( largeChip.renderEncodeThreads > smallChip.renderEncodeThreads );
	CHECK( largeChip.simWorkerThreads > smallChip.simWorkerThreads );
	CHECK( smallChip.ioWorkerThreads == 2u );
	CHECK( largeChip.ioWorkerThreads == 4u );
	CHECK( largeChip.compileWorkerThreads > smallChip.compileWorkerThreads );
}

void testSuite2LiveMetalStartupContract( const ModuleAdoptionAndPlatformConfig& platformCfg ) {
	id<MTLDevice> device = MTLCreateSystemDefaultDevice();
	CHECK( device != nil );
	if ( device == nil ) {
		return;
	}

	PlatformCheckReport liveReport = verifyStartupPlatformCapabilitiesOrThrow( device, platformCfg );
	CHECK( liveReport.passed );
	CHECK( liveReport.missingCapabilities.empty() );
	CHECK( liveReport.capabilities.pod.hasMetalDevice );
	CHECK( liveReport.capabilities.pod.detectedAppleGpuFamily >= platformCfg.minAppleGpuFamily );
	CHECK( liveReport.capabilities.pod.supportsMetal3 );
	CHECK( liveReport.capabilities.pod.supportsMetal31 );
	CHECK( liveReport.capabilities.pod.supportsSimdgroupMatrix );
	CHECK( liveReport.capabilities.pod.supportsStageBoundaryCounters );
	CHECK( liveReport.capabilities.pod.supportsTimestampCounterSet );
	CHECK( liveReport.capabilities.pod.hasUnifiedMemory );
	CHECK( liveReport.capabilities.pod.supportsRaytracing );
	CHECK( !liveReport.capabilities.gpuDeviceName.empty() );

	// Verify emitted platform JSON parses strictly per RFC 8259.
	const std::string reportJson = liveReport.toJson();
	auto parsedJson = parseConfigJson( reportJson, "<platform_report>" );
	CHECK( static_cast<bool>( parsedJson ) );
	if ( parsedJson ) {
		CHECK( parsedJson.value().isObject() );
		const auto* passedVal = parsedJson.value().asObject().find( "passed" );
		CHECK( passedVal != nullptr && passedVal->isBool() && passedVal->asBool() );
	}

	// Negative control 1: require an impossible Apple GPU family -> must fail loudly & throw.
	ModuleAdoptionAndPlatformConfig impossibleGpuCfg = platformCfg;
	impossibleGpuCfg.minAppleGpuFamily = 99u;
	PlatformCheckReport gpuFail = verifyStartupPlatformCapabilities( device, impossibleGpuCfg );
	CHECK( !gpuFail.passed );
	CHECK( !gpuFail.missingCapabilities.empty() );
	CHECK( gpuFail.missingCapabilities[0].find( "apple_gpu_family_>=_99" ) != std::string::npos );

	bool threwOnUnsupportedGpu = false;
	try {
		(void)verifyStartupPlatformCapabilitiesOrThrow( device, impossibleGpuCfg );
	} catch ( const std::runtime_error& ex ) {
		threwOnUnsupportedGpu =
			std::string_view( ex.what() ).find( "apple_gpu_family_>=_99" ) != std::string_view::npos;
	}
	CHECK( threwOnUnsupportedGpu );

	// Negative control 2: require unsupported macOS major version.
	ModuleAdoptionAndPlatformConfig impossibleOsCfg = platformCfg;
	impossibleOsCfg.minMacOsMajor = 99u;
	PlatformCheckReport osFail = verifyStartupPlatformCapabilities( device, impossibleOsCfg );
	CHECK( !osFail.passed );
	CHECK( !osFail.missingCapabilities.empty() );
	CHECK( osFail.missingCapabilities[0].find( "macos_version_>=_99" ) != std::string::npos );

	// Negative control 3: nil Metal device must fail loudly.
	PlatformCheckReport nilFail = verifyStartupPlatformCapabilities( nil, platformCfg );
	CHECK( !nilFail.passed );
	CHECK( std::find( nilFail.missingCapabilities.begin(), nilFail.missingCapabilities.end(),
					  "metal_device_unavailable" ) != nilFail.missingCapabilities.end() );

	// Negative control 4: default config leaves raytracing optional (device without RT still passes if other caps ok);
	// explicit requireRaytracing=true rejects missing RT cleanly alongside every other required capability.
	PlatformCapabilities noRtOnly = liveReport.capabilities;
	noRtOnly.pod.supportsRaytracing = false;
	noRtOnly.pod.supportsHardwareRaytracingIntersector = false;
	PlatformCheckReport optInRtPass = verifyStartupPlatformCapabilities( noRtOnly, platformCfg );
	CHECK( optInRtPass.passed );

	ModuleAdoptionAndPlatformConfig strictRtCfg = platformCfg;
	strictRtCfg.requireRaytracing = true;
	PlatformCapabilities stripped = liveReport.capabilities;
	stripped.pod.supportsMetal31 = false;
	stripped.pod.supportsSimdgroupMatrix = false;
	stripped.pod.supportsStageBoundaryCounters = false;
	stripped.pod.supportsTimestampCounterSet = false;
	stripped.pod.hasUnifiedMemory = false;
	stripped.pod.supportsRaytracing = false;
	stripped.pod.supportsHardwareRaytracingIntersector = false;
	PlatformCheckReport strippedFail = verifyStartupPlatformCapabilities( stripped, strictRtCfg );
	CHECK( !strippedFail.passed );
	auto hasMissing = [&]( std::string_view needle ) {
		return std::find( strippedFail.missingCapabilities.begin(),
						  strippedFail.missingCapabilities.end(),
						  needle ) != strippedFail.missingCapabilities.end();
	};
	CHECK( hasMissing( "metal_3_1" ) );
	CHECK( hasMissing( "simdgroup_matrix" ) );
	CHECK( hasMissing( "mtl_counter_sampling_at_stage_boundary" ) );
	CHECK( hasMissing( "mtl_common_counter_set_timestamp" ) );
	CHECK( hasMissing( "unified_memory" ) );
	CHECK( hasMissing( "metal_raytracing" ) );

	// Verify centralized RayTracingBackendPolicy resolution separates capability, policy, scene accel & software path.
	const auto resDisabled =
		resolveRayTracingBackend( RayTracingBackendPolicy::Disabled, liveReport.capabilities.pod, true, true );
	CHECK( resDisabled.satisfied && resDisabled.backend == ActiveRayTracingBackend::None );
	const auto resSoft =
		resolveRayTracingBackend( RayTracingBackendPolicy::SoftwareOnly, noRtOnly.pod, false, true );
	CHECK( resSoft.satisfied && resSoft.backend == ActiveRayTracingBackend::Software && resSoft.usedSoftwareFallback );
	const auto resReqMissing =
		resolveRayTracingBackend( RayTracingBackendPolicy::HardwareRequired, liveReport.capabilities.pod, false, true );
	CHECK( !resReqMissing.satisfied && resReqMissing.backend == ActiveRayTracingBackend::None );
	const auto resReqLive =
		resolveRayTracingBackend( RayTracingBackendPolicy::HardwareRequired, liveReport.capabilities.pod, true, true );
	CHECK( resReqLive.satisfied && resReqLive.usedMetalRayApi );
}

void testSuite3LocklessModuleUseRegistry() {
	auto& reg = ModuleUseRegistry::instance();
	reg.setCapacityLimit( kModuleUseRegistryCapacity );
	reg.reset();
	CHECK( reg.stats().activeSlots == 0u );

	// Zero-allocation verification on both cold insert and steady-state hot path.
	{
		ScopedZeroAllocProbe probe;
		markHybridReflectionsModule();
		for ( int i = 0; i < 4096; ++i ) {
			markHybridReflectionsModule();
		}
		CHECK( reg.markRan( "Core/ZeroAllocTest" ) );
		CHECK( reg.hasRan( "Render/Visuals/HybridReflections" ) );
		CHECK( reg.hasRan( "Core/ZeroAllocTest" ) );
		CHECK( probe.allocations() == 0ull );
	}

	// Verify epoch reset forces ORRA_MARK_MODULE_RAN call-site cache to re-register cleanly.
	markEpochProbeModule();
	CHECK( reg.hasRan( "Core/EpochProbeModule" ) );
	reg.reset();
	CHECK( !reg.hasRan( "Core/EpochProbeModule" ) );
	markEpochProbeModule();
	CHECK( reg.hasRan( "Core/EpochProbeModule" ) );

	// Multi-threaded lockless contention stress test (8 threads x 64 overlapping IDs).
	reg.reset();
	constexpr uint32_t kThreadCount = 8u;
	constexpr uint32_t kDynamicModules = 64u;
	constexpr uint32_t kIterationsPerThread = 250u;
	std::vector<std::string> moduleNames;
	moduleNames.reserve( kDynamicModules );
	for ( uint32_t i = 0u; i < kDynamicModules; ++i ) {
		moduleNames.push_back( "Domain/Sub/Module_" + std::to_string( i ) );
	}

	std::vector<std::thread> workers;
	workers.reserve( kThreadCount );
	for ( uint32_t t = 0u; t < kThreadCount; ++t ) {
		workers.emplace_back( [t, &moduleNames]() {
			for ( uint32_t it = 0u; it < kIterationsPerThread; ++it ) {
				markHybridReflectionsModule();
				const uint32_t modIdx = ( t * 7u + it ) % kDynamicModules;
				(void)ModuleUseRegistry::instance().markRan( moduleNames[modIdx] );
			}
		} );
	}
	for ( auto& th : workers ) {
		th.join();
	}

	const ModuleUseStatsPod stats = reg.stats();
	CHECK( stats.activeSlots == kDynamicModules + 1u );
	CHECK( stats.overflowDrops == 0ull );
	CHECK( reg.hasRan( "Render/Visuals/HybridReflections" ) );

	const auto sortedMods = reg.snapshotSortedModules();
	CHECK( sortedMods.size() == kDynamicModules + 1u );
	CHECK( std::is_sorted( sortedMods.begin(), sortedMods.end() ) );
	CHECK( std::adjacent_find( sortedMods.begin(), sortedMods.end() ) == sortedMods.end() );

	// Verify strict RFC 8259 JSON receipt export round-trips cleanly.
	const std::string receiptFrag = reg.exportReceiptFragmentJson();
	auto parsedFrag = parseConfigJson( receiptFrag, "<ran_receipt>" );
	CHECK( static_cast<bool>( parsedFrag ) );
	if ( parsedFrag ) {
		const auto* modsArr = parsedFrag.value().asObject().find( "modules" );
		CHECK( modsArr != nullptr && modsArr->isArray() );
		CHECK( modsArr->asArray().size() == kDynamicModules + 1u );
	}

	// Capacity-limit enforcement test on isolated local registry.
	ModuleUseRegistry localReg;
	localReg.setCapacityLimit( 4u );
	CHECK( localReg.markRan( "Core/CapA" ) );
	CHECK( localReg.markRan( "Core/CapB" ) );
	CHECK( localReg.markRan( "Core/CapC" ) );
	CHECK( localReg.markRan( "Core/CapD" ) );
	CHECK( !localReg.markRan( "Core/CapOverflowE" ) );
	CHECK( localReg.stats().activeSlots == 4u );
	CHECK( localReg.stats().overflowDrops == 1ull );
	// Already-registered module must still succeed when table is at capacity.
	CHECK( localReg.markRan( "Core/CapA" ) );
	CHECK( localReg.hitCount( "Core/CapA" ) == 2ull );
}

void testSuite4RealMachOSelfBinaryParsing() {
	// Keep probe symbol live so the linker definitely emits it in LC_SYMTAB.
	volatile uint32_t probeArg = 42u;
	const uint32_t probeOut = machOSelfParseProbeSymbol( probeArg );
	CHECK( probeOut != 0u );

	const std::filesystem::path selfPath = currentExecutablePath();
	CHECK( !selfPath.empty() );

	const MachOSymbolTable selfSym = parseMachO64Binary( selfPath );
	CHECK( selfSym.status == MachOParseStatus::Ok );
	CHECK( selfSym.is64Bit );
	CHECK( selfSym.hasSymtab );
	CHECK( selfSym.totalSymbols > 0u );
	CHECK( selfSym.definedExternalCount > 0u );
	CHECK( !selfSym.definedExternalSymbols.empty() );
	CHECK( !selfSym.qualifiedDefinedScopes.empty() );
	CHECK( selfSym.hasQualifiedScope( "engine::core::platform::MachOSelfProbeType" ) );
	CHECK( selfSym.hasQualifiedScope( "engine::core::platform::machOSelfParseProbeSymbol" ) );
	CHECK( !selfSym.hasQualifiedScope( "engine::core::platform::NonExistentPhantomSymbol999" ) );

	// Verify N_SO / N_OSO debug provenance + N_SECT | N_EXT symbol parsing via a
	// synthetic minimal valid 64-bit Mach-O binary (independent of -g debug flags).
	TempDirGuard tmp( "macho_neg" );
	{
		std::string strtab;
		strtab.push_back( '\0' );
		auto addStr = [&]( std::string_view s ) -> uint32_t {
			const uint32_t off = static_cast<uint32_t>( strtab.size() );
			strtab.append( s );
			strtab.push_back( '\0' );
			return off;
		};
		const uint32_t offDir = addStr( "/workspace/Engine/Render/" );
		const uint32_t offFile = addStr( "SyntheticStabModule.hpp" );
		const uint32_t offObj = addStr( "/workspace/build/SyntheticStabModule.o" );
		const uint32_t offSym = addStr( "__ZN6engine6render19SyntheticStabSymbolEv" );

		struct mach_header_64 hdr{};
		hdr.magic = MH_MAGIC_64;
		hdr.cputype = CPU_TYPE_ARM64;
		hdr.cpusubtype = CPU_SUBTYPE_ARM64_ALL;
		hdr.filetype = MH_EXECUTE;
		hdr.ncmds = 1u;
		hdr.sizeofcmds = static_cast<uint32_t>( sizeof( struct symtab_command ) );

		struct symtab_command symCmd{};
		symCmd.cmd = LC_SYMTAB;
		symCmd.cmdsize = static_cast<uint32_t>( sizeof( struct symtab_command ) );
		symCmd.symoff = static_cast<uint32_t>( sizeof( hdr ) + sizeof( symCmd ) );
		symCmd.nsyms = 4u;
		symCmd.stroff = symCmd.symoff + static_cast<uint32_t>( 4u * sizeof( struct nlist_64 ) );
		symCmd.strsize = static_cast<uint32_t>( strtab.size() );

		std::array<struct nlist_64, 4> syms{};
		syms[0].n_un.n_strx = offDir;
		syms[0].n_type = N_SO;
		syms[1].n_un.n_strx = offFile;
		syms[1].n_type = N_SO;
		syms[2].n_un.n_strx = offObj;
		syms[2].n_type = N_OSO;
		syms[3].n_un.n_strx = offSym;
		syms[3].n_type = static_cast<uint8_t>( N_SECT | N_EXT );
		syms[3].n_sect = 1u;

		const std::filesystem::path synthMachOPath = tmp.dir / "synthetic_stab.macho";
		std::ofstream out( synthMachOPath, std::ios::binary | std::ios::trunc );
		out.write( reinterpret_cast<const char*>( &hdr ), sizeof( hdr ) );
		out.write( reinterpret_cast<const char*>( &symCmd ), sizeof( symCmd ) );
		out.write( reinterpret_cast<const char*>( syms.data() ),
				   static_cast<std::streamsize>( syms.size() * sizeof( struct nlist_64 ) ) );
		out.write( strtab.data(), static_cast<std::streamsize>( strtab.size() ) );
		out.flush();

		const MachOSymbolTable synthSym = parseMachO64Binary( synthMachOPath );
		CHECK( synthSym.status == MachOParseStatus::Ok );
		CHECK( synthSym.stabRecordCount == 3u );
		CHECK( synthSym.definedExternalCount == 1u );
		CHECK( synthSym.debugSourceFiles.size() == 1u );
		CHECK( !synthSym.debugSourceFiles.empty() &&
			   synthSym.debugSourceFiles[0] == "/workspace/Engine/Render/SyntheticStabModule.hpp" );
		CHECK( synthSym.debugObjectFiles.size() == 1u );
		CHECK( !synthSym.debugObjectFiles.empty() &&
			   synthSym.debugObjectFiles[0] == "/workspace/build/SyntheticStabModule.o" );
		CHECK( synthSym.hasQualifiedScope( "engine::render::SyntheticStabSymbol" ) );
	}

	// Negative controls for corrupted / missing binaries.
	const MachOSymbolTable missing = parseMachO64Binary( tmp.dir / "does_not_exist.bin" );
	CHECK( missing.status == MachOParseStatus::FileNotFound );

	const std::filesystem::path badMagicFile = tmp.dir / "garbage.bin";
	writeTextFile( badMagicFile, std::string( 128u, 'X' ) );
	const MachOSymbolTable badMagic = parseMachO64Binary( badMagicFile );
	CHECK( badMagic.status == MachOParseStatus::InvalidMagic );

	const std::filesystem::path truncFile = tmp.dir / "truncated.bin";
	writeTextFile( truncFile, "AB" );
	const MachOSymbolTable truncRes = parseMachO64Binary( truncFile );
	CHECK( truncRes.status == MachOParseStatus::Truncated );
}

void testSuite5LiveModuleAdoptionAuditor( const ModuleAdoptionAndPlatformConfig& platformCfg ) {
	TempDirGuard tmp( "adoption_sandbox" );
	const std::filesystem::path engineRoot = tmp.dir / "Engine";
	const std::filesystem::path consumerRoot = tmp.dir / "ConsumerApp";
	const std::filesystem::path depDir = tmp.dir / "BuildDeps";
	const std::filesystem::path receiptsDir = tmp.dir / "Receipts";

	// 6 Core Engine modules covering every adoption level (None -> Ran).
	writeTextFile( engineRoot / "Core" / "Alpha.hpp",
				   "#pragma once\nnamespace engine::core { struct AlphaOnlyIncluded { int x; }; }\n" );
	writeTextFile( engineRoot / "Core" / "Beta.hpp",
				   "#pragma once\nnamespace engine::core { struct BetaCompiled { int x; }; }\n" );
	writeTextFile(
		engineRoot / "Core" / "Gamma.hpp",
		"#pragma once\nnamespace engine::core::platform {\nstruct MachOSelfProbeType { uint32_t value; };\n}\n" );
	writeTextFile( engineRoot / "Core" / "Delta.hpp",
				   "#pragma once\nnamespace engine::core { struct DeltaConfigured { int x; }; }\n" );
	writeTextFile( engineRoot / "Config" / "Core" / "delta_config.json",
				   "{\n  \"schema_version\": 1,\n  \"lanes\": 8\n}\n" );
	writeTextFile( engineRoot / "Core" / "Epsilon.hpp",
				   "#pragma once\nnamespace engine::core { struct EpsilonRan { int x; }; }\n" );
	writeTextFile( engineRoot / "Core" / "UnusedCore.hpp",
				   "#pragma once\nnamespace engine::core { struct UnusedCoreType { int x; }; }\n" );

	// 2 Frontier Engine modules (strictly counted separately from Core!).
	writeTextFile( engineRoot / "Render" / "Frontier" / "NextGi.hpp",
				   "#pragma once\nnamespace engine::render::frontier { struct NextGiPass { int x; }; }\n" );
	writeTextFile(
		engineRoot / "Physics" / "FrontierNext" / "SoftSolver.hpp",
		"#pragma once\nnamespace engine::physics::frontier { struct SoftSolverState { int x; }; }\n" );

	// Consumer source includes Alpha, Beta, Gamma, Delta, Epsilon.
	writeTextFile( consumerRoot / "Main.cpp",
				   "#include \"Engine/Core/Alpha.hpp\"\n"
				   "#include \"Engine/Core/Beta.hpp\"\n"
				   "#include \"Engine/Core/Gamma.hpp\"\n"
				   "#include \"Engine/Core/Delta.hpp\"\n"
				   "#include \"Engine/Core/Epsilon.hpp\"\n"
				   "// #include \"Engine/Core/UnusedCore.hpp\"\n" );

	// Depfile marks Beta, Gamma, Delta, Epsilon compiled (Alpha intentionally not compiled).
	writeTextFile( depDir / "Main.d",
				   "Main.o: ConsumerApp/Main.cpp \\\n"
				   "  Engine/Core/Beta.hpp \\\n"
				   "  Engine/Core/Gamma.hpp \\\n"
				   "  Engine/Core/Delta.hpp \\\n"
				   "  Engine/Core/Epsilon.hpp\n" );

	// Session receipt marks Render/Frontier/NextGi as `ran`.
	writeTextFile( receiptsDir / "session_001.json",
				   "{\n"
				   "  \"assets\": {\n"
				   "    \"Engine/Config/Core/delta_config.json\": \"sha256:abc\"\n"
				   "  },\n"
				   "  \"modules\": [\n"
				   "    \"Render/Frontier/NextGi\"\n"
				   "  ]\n"
				   "}\n" );

	// Load Delta config into live ConfigRegistry & mark Core/Epsilon in live ModuleUseRegistry.
	ConfigRegistry sandboxConfigReg( tmp.dir );
	auto deltaRes = sandboxConfigReg.loadEngine<SyntheticDeltaConfig>( "Core/Delta" );
	CHECK( static_cast<bool>( deltaRes ) );

	ModuleUseRegistry::instance().reset();
	markEpsilonModule();

	ModuleAdoptionAuditRequest req{};
	req.engineRoot = engineRoot;
	req.workspaceRoot = tmp.dir;
	req.consumerSourceRoots = { consumerRoot };
	req.buildDepDir = depDir;
	req.expectedBuildObjects = { "Main.o" };
	req.consumerBinaryPath = currentExecutablePath();
	req.sessionReceiptsDir = receiptsDir;
	req.liveConfigRegistry = &sandboxConfigReg;
	req.includeLiveUseRegistry = true;

	const AdoptionSummary summary = ModuleAdoptionAuditor::audit( req, platformCfg );

	// Core vs Frontier strict separation counts.
	CHECK( summary.allModules.totalModules == 8u );
	CHECK( summary.coreModules.totalModules == 6u );
	CHECK( summary.frontierModules.totalModules == 2u );
	CHECK( summary.coreModules.totalModules + summary.frontierModules.totalModules ==
		   summary.allModules.totalModules );

	CHECK( summary.coreModules.levelNone == 1u );
	CHECK( summary.coreModules.levelIncluded == 1u );
	CHECK( summary.coreModules.levelCompiled == 1u );
	CHECK( summary.coreModules.levelLinked == 1u );
	CHECK( summary.coreModules.levelConfigured == 1u );
	CHECK( summary.coreModules.levelRan == 1u );

	CHECK( summary.frontierModules.levelRan == 1u );
	CHECK( summary.frontierModules.levelNone == 1u );
	CHECK( summary.frontierModules.reachedCount() == 1u );

	const auto* alpha = summary.findModule( "Core/Alpha" );
	const auto* beta = summary.findModule( "Core/Beta" );
	const auto* gamma = summary.findModule( "Core/Gamma" );
	const auto* delta = summary.findModule( "Core/Delta" );
	const auto* epsilon = summary.findModule( "Core/Epsilon" );
	const auto* unusedCore = summary.findModule( "Core/UnusedCore" );
	const auto* nextGi = summary.findModule( "Render/Frontier/NextGi" );
	const auto* softSolver = summary.findModule( "Physics/FrontierNext/SoftSolver" );

	CHECK( alpha != nullptr && !alpha->isFrontier && alpha->level == AdoptionLevel::Included );
	CHECK( beta != nullptr && !beta->isFrontier && beta->level == AdoptionLevel::Compiled );
	CHECK( gamma != nullptr && !gamma->isFrontier && gamma->level == AdoptionLevel::Linked &&
		   gamma->linked == EvidenceState::True );
	CHECK( delta != nullptr && !delta->isFrontier && delta->level == AdoptionLevel::Configured &&
		   delta->configured == EvidenceState::True );
	CHECK( epsilon != nullptr && !epsilon->isFrontier && epsilon->level == AdoptionLevel::Ran &&
		   epsilon->ran == EvidenceState::True );
	CHECK( unusedCore != nullptr && !unusedCore->isFrontier && unusedCore->level == AdoptionLevel::None );
	CHECK( nextGi != nullptr && nextGi->isFrontier && nextGi->level == AdoptionLevel::Ran );
	CHECK( softSolver != nullptr && softSolver->isFrontier && softSolver->level == AdoptionLevel::None );

	// Validate strict RFC 8259 JSON & Markdown outputs.
	const std::string adoptionJson = summary.toJson();
	auto parsedAdoption = parseConfigJson( adoptionJson, "<adoption_summary>" );
	CHECK( static_cast<bool>( parsedAdoption ) );
	const std::string adoptionMd = summary.toMarkdown();
	CHECK( adoptionMd.find( "| Core |" ) != std::string::npos );
	CHECK( adoptionMd.find( "| Frontier |" ) != std::string::npos );

	// Partial build negative control: missing depfile forces `compiled == Unknown` everywhere!
	req.expectedBuildObjects.push_back( "MissingUnit.o" );
	const AdoptionSummary partialSummary = ModuleAdoptionAuditor::audit( req, platformCfg );
	CHECK( partialSummary.build.isPartialBuild );
	CHECK( partialSummary.build.missingDepFiles.size() == 1u );
	CHECK( partialSummary.build.missingDepFiles[0] == "MissingUnit.d" );
	for ( const auto& rec : partialSummary.modules ) {
		CHECK( rec.compiled == EvidenceState::Unknown );
	}
}

void testSuite6BenchmarkBaselineStoreAndPolicy( const BenchmarkBaselineStoreConfig& benchCfg ) {
	TempDirGuard tmp( "bench_baseline" );
	id<MTLDevice> device = MTLCreateSystemDefaultDevice();
	const HardwareFingerprint hw = captureCurrentHardwareFingerprint( device );

	const std::vector<double> orraSamples = {
		3.92, 3.98, 4.01, 4.05, 3.96, 4.02, 3.99, 4.04, 4.00, 3.97,
		4.03, 3.95, 4.01, 4.00, 3.98, 4.06, 3.94, 4.02, 3.99, 4.01,
	};
	const std::vector<double> refSamples = {
		9.88, 10.05, 9.95, 10.12, 9.92, 10.04, 10.00, 10.08, 9.97, 10.01,
		10.06, 9.91, 10.02, 9.99, 10.03, 10.10, 9.94, 10.00, 9.98, 10.04,
	};

	BenchmarkBaselineFile baseline{};
	baseline.baselineSchemaVersion = 1u;
	baseline.baselineId = "baseline_p0a_verify_001";
	baseline.createdUtcIso8601 = "2026-12-17T23:30:00Z";
	baseline.gitCommitOrContentDigest = "sha256:deadbeefcafebabe0123456789abcdef";
	baseline.quietLeaseVerified = true;
	baseline.quietLeaseReceiptId = "lease-20261217-exclusive-001";
	baseline.hardware = hw;
	baseline.series.push_back( BenchmarkSeries{
		"physics/rigid_stack_step",
		"scene/rigid_stack_1k",
		"OrraMetal",
		"ms",
		orraSamples,
		5u,
		true,
	} );
	baseline.series.push_back( BenchmarkSeries{
		"physics/rigid_stack_step",
		"scene/rigid_stack_1k",
		"ReferencePhysics",
		"ms",
		refSamples,
		5u,
		true,
	} );

	// 1. Atomic save + strict reload round-trip verifying exact raw samples & recomputed stats.
	const std::filesystem::path baselinePath = tmp.dir / "rigid_stack_baseline.json";
	auto saveRes = saveBaselineFile( baselinePath, baseline, benchCfg );
	CHECK( static_cast<bool>( saveRes ) );

	auto loadRes = loadBaselineFile( baselinePath, benchCfg );
	CHECK( static_cast<bool>( loadRes ) );
	if ( loadRes ) {
		const auto& loaded = loadRes.value();
		CHECK( loaded.baselineId == baseline.baselineId );
		CHECK( loaded.quietLeaseVerified );
		CHECK( loaded.hardware.matchesHardware( hw ) );
		CHECK( loaded.series.size() == 2u );
		const auto* loadedOrra =
			loaded.findSeries( "physics/rigid_stack_step", "scene/rigid_stack_1k", "OrraMetal" );
		CHECK( loadedOrra != nullptr );
		if ( loadedOrra != nullptr ) {
			CHECK( loadedOrra->rawSamplesMs.size() == orraSamples.size() );
			for ( size_t i = 0u; i < orraSamples.size(); ++i ) {
				CHECK_NEAR( loadedOrra->rawSamplesMs[i], orraSamples[i], 1e-12 );
			}
			auto stRes = loadedOrra->computeStats();
			CHECK( static_cast<bool>( stRes ) );
			CHECK( stRes.value().sampleCount == 20u );
			CHECK_NEAR( stRes.value().p50Ms, 4.00, 0.02 );
			CHECK( stRes.value().p95Ms >= stRes.value().p50Ms );
			CHECK( stRes.value().p99Ms >= stRes.value().p95Ms );
			CHECK( stRes.value().stddevMs > 0.0 );
		}
	}

	// 2. Negative control: tampered / hand-typed summary statistics MUST fail loudly!
	auto jsonRes = serializeBaselineFileJson( baseline, benchCfg );
	CHECK( static_cast<bool>( jsonRes ) );
	if ( jsonRes ) {
		std::string tampered = jsonRes.value();
		const size_t pos = tampered.find( "\"p50_ms\": " );
		CHECK( pos != std::string::npos );
		if ( pos != std::string::npos ) {
			const size_t comma = tampered.find( ',', pos );
			tampered.replace( pos, comma - pos, "\"p50_ms\": 0.42" );
			auto tamperedRes = parseBaselineFileJson( tampered, benchCfg, "<tampered>" );
			CHECK( !tamperedRes );
			CHECK( tamperedRes.error().code == BaselineStoreErrorCode::TamperedComputedStats );
		}
	}

	// 3. Negative controls: missing quiet lease & insufficient raw samples.
	BenchmarkBaselineFile noLease = baseline;
	noLease.quietLeaseVerified = false;
	auto noLeaseRes = validateBaselineFile( noLease, benchCfg );
	CHECK( !noLeaseRes );
	CHECK( noLeaseRes.error().code == BaselineStoreErrorCode::MissingQuietLease );

	BenchmarkBaselineFile tooFew = baseline;
	tooFew.series[0].rawSamplesMs.resize( 5u );
	auto tooFewRes = validateBaselineFile( tooFew, benchCfg );
	CHECK( !tooFewRes );
	CHECK( tooFewRes.error().code == BaselineStoreErrorCode::InsufficientSamples );

	// 4. Statistical regression gate: Pass vs Regressed vs Improved vs Determinism vs HW mismatch.
	const BenchmarkSeries& baseRef = baseline.series[1]; // ~10.0 ms

	BenchmarkSeries tinyNoiseCand = baseRef;
	for ( size_t i = 0u; i < tinyNoiseCand.rawSamplesMs.size(); ++i ) {
		tinyNoiseCand.rawSamplesMs[i] += ( ( i & 1u ) == 0u ? 0.02 : -0.02 );
	}
	const auto passCmp = compareAgainstBaseline( baseRef, tinyNoiseCand, benchCfg, &hw, &hw );
	CHECK( passCmp.gate.verdict == RegressionVerdict::Pass );
	CHECK( !passCmp.gate.exceedsRegressionThreshold );

	BenchmarkSeries regressedCand = baseRef;
	for ( double& v : regressedCand.rawSamplesMs ) {
		v *= 1.20;
	}
	const auto regCmp1 = compareAgainstBaseline( baseRef, regressedCand, benchCfg, &hw, &hw );
	const auto regCmp2 = compareAgainstBaseline( baseRef, regressedCand, benchCfg, &hw, &hw );
	CHECK( regCmp1.gate.verdict == RegressionVerdict::Regressed );
	CHECK( regCmp1.gate.exceedsRegressionThreshold );
	CHECK( regCmp1.gate.statisticallySignificant );
	CHECK_NEAR( regCmp1.gate.medianRatio, 1.20, 0.01 );
	CHECK( regCmp1.gate.welchTwoTailedPValue < 0.001 );
	CHECK( regCmp1.gate.mannWhitneyTwoTailedPValue < 0.001 );
	CHECK( regCmp1.gate.bootstrapRatioCiLow > 1.15 );
	// Bit-exact deterministic bootstrap CI verification.
	CHECK( regCmp1.gate.bootstrapRatioCiLow == regCmp2.gate.bootstrapRatioCiLow );
	CHECK( regCmp1.gate.bootstrapRatioCiHigh == regCmp2.gate.bootstrapRatioCiHigh );

	BenchmarkSeries improvedCand = baseRef;
	for ( double& v : improvedCand.rawSamplesMs ) {
		v *= 0.80;
	}
	const auto impCmp = compareAgainstBaseline( baseRef, improvedCand, benchCfg, &hw, &hw );
	CHECK( impCmp.gate.verdict == RegressionVerdict::Improved );
	CHECK( impCmp.gate.statisticallySignificant );
	CHECK( impCmp.gate.bootstrapRatioCiHigh < 0.85 );

	BenchmarkSeries shortCand = baseRef;
	shortCand.rawSamplesMs.resize( 6u );
	const auto shortCmp = compareAgainstBaseline( baseRef, shortCand, benchCfg, &hw, &hw );
	CHECK( shortCmp.gate.verdict == RegressionVerdict::InsufficientSamples );

	HardwareFingerprint otherHw = hw;
	otherHw.cpuModel = "DifferentSyntheticCPU";
	const auto hwCmp = compareAgainstBaseline( baseRef, tinyNoiseCand, benchCfg, &hw, &otherHw );
	CHECK( hwCmp.gate.verdict == RegressionVerdict::HardwareMismatch );

	// 5. Zero-Unmeasured-Multiplier Policy (`auditComparisonClaim`).
	ComparisonClaim validClaim{};
	validClaim.claimText = "2.5x faster than ReferencePhysics on scene/rigid_stack_1k";
	validClaim.benchmarkId = "physics/rigid_stack_step";
	validClaim.sceneFixtureId = "scene/rigid_stack_1k";
	validClaim.subjectName = "OrraMetal";
	validClaim.referenceName = "ReferencePhysics";
	validClaim.claimedMultiplier = 0.0; // auto-parsed from claimText!
	validClaim.allowedRelativeDiscrepancyPct = 5.0;

	const ClaimAuditResult okClaim = auditComparisonClaim( validClaim, baseline, benchCfg );
	CHECK( okClaim.accepted );
	CHECK( okClaim.status == ClaimAuditStatus::Accepted );
	CHECK_NEAR( okClaim.claimedMultiplier, 2.5, 1e-6 );
	CHECK_NEAR( okClaim.measuredMultiplier, 2.5, 0.05 );
	CHECK( okClaim.bootstrapMultiplierCiLow > 2.3 );

	// Reject missing unmeasured reference (`Jolt` / `UE` without raw samples).
	ComparisonClaim missingRefClaim = validClaim;
	missingRefClaim.claimText = "3.0x faster than UnmeasuredExternalSolver";
	missingRefClaim.referenceName = "UnmeasuredExternalSolver";
	missingRefClaim.claimedMultiplier = 3.0;
	const ClaimAuditResult missRefRes = auditComparisonClaim( missingRefClaim, baseline, benchCfg );
	CHECK( !missRefRes.accepted );
	CHECK( missRefRes.status == ClaimAuditStatus::RejectedMissingReferenceSeries );

	// Reject missing subject.
	ComparisonClaim missingSubjClaim = validClaim;
	missingSubjClaim.subjectName = "UnmeasuredSubject";
	missingSubjClaim.claimedMultiplier = 2.5;
	const ClaimAuditResult missSubjRes = auditComparisonClaim( missingSubjClaim, baseline, benchCfg );
	CHECK( !missSubjRes.accepted );
	CHECK( missSubjRes.status == ClaimAuditStatus::RejectedMissingSubjectSeries );

	// Reject scene fixture mismatch (reference measured on a different fixture).
	BenchmarkBaselineFile diffFixtureFile = baseline;
	diffFixtureFile.series[1].sceneFixtureId = "scene/empty_plane_different";
	const ClaimAuditResult diffFixRes = auditComparisonClaim( validClaim, diffFixtureFile, benchCfg );
	CHECK( !diffFixRes.accepted );
	CHECK( diffFixRes.status == ClaimAuditStatus::RejectedSceneFixtureMismatch );

	// Reject exaggerated multiplier contradicting measured raw samples.
	ComparisonClaim exaggeratedClaim = validClaim;
	exaggeratedClaim.claimText = "5.0x faster than ReferencePhysics";
	exaggeratedClaim.claimedMultiplier = 5.0;
	const ClaimAuditResult exagRes = auditComparisonClaim( exaggeratedClaim, baseline, benchCfg );
	CHECK( !exagRes.accepted );
	CHECK( exagRes.status == ClaimAuditStatus::RejectedMultiplierMismatch );

	// Reject free-form report asserting unmeasured multiplier text with zero backing claims.
	const ClaimAuditResult unbackedText = auditReportTextForUnmeasuredClaims(
		"Solver achieves 4.2x faster broadphase and 3x leaner memory than Jolt", {}, baseline, benchCfg );
	CHECK( !unbackedText.accepted );
	CHECK( unbackedText.status == ClaimAuditStatus::RejectedUnmeasuredMultiplierText );

	// Negative control: normal resolution text (`1920x1080`) is NOT falsely flagged.
	const ClaimAuditResult benignText = auditReportTextForUnmeasuredClaims(
		"Frame rendered at 1920x1080 with 0x10 flags cleanly", {}, baseline, benchCfg );
	CHECK( benignText.accepted );
	CHECK( benignText.status == ClaimAuditStatus::Accepted );
}

} // namespace

int main() {
	@autoreleasepool {
		ModuleAdoptionAndPlatformConfig platformCfg{};
		BenchmarkBaselineStoreConfig benchCfg{};

		testSuite0ConfigsAndNegativeControls( platformCfg, benchCfg );
		testSuite1TopologyDiscovery( platformCfg );
		testSuite2LiveMetalStartupContract( platformCfg );
		testSuite3LocklessModuleUseRegistry();
		testSuite4RealMachOSelfBinaryParsing();
		testSuite5LiveModuleAdoptionAuditor( platformCfg );
		testSuite6BenchmarkBaselineStoreAndPolicy( benchCfg );

		if ( gFailures != 0 ) {
			std::cerr << "[AdoptionPlatformAndBaselineTest] FAILED with " << gFailures
					  << " failure(s)\n";
			return 1;
		}
		std::cout << "[AdoptionPlatformAndBaselineTest] ALL 7 SUITES PASSED\n";
		return 0;
	}
}
