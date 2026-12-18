// Verification suite for OrraMetal Tools/Frontier:
//   - OrraMetal/Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.h
//   - OrraMetal/Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.hpp
//   - OrraMetal/Engine/Config/Tools/Frontier/multi_domain_graphs_open_assets_and_telemetry_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>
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
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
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

namespace {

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

int runXcrunMetalCompile( const std::filesystem::path& metalPath, const std::filesystem::path& airPath ) {
	const pid_t pid = fork();
	if ( pid < 0 ) {
		return -1;
	}
	if ( pid == 0 ) {
		std::string bin = "/usr/bin/xcrun";
		std::string a1 = "-sdk";
		std::string a2 = "macosx";
		std::string a3 = "metal";
		std::string a4 = "-std=metal3.1";
		std::string a5 = "-Wall";
		std::string a6 = "-Werror";
		std::string a7 = "-c";
		std::string metalStr = metalPath.string();
		std::string a9 = "-o";
		std::string airStr = airPath.string();
		char* const argv[] = {
			bin.data(), a1.data(), a2.data(),		a3.data(), a4.data(),	  a5.data(),
			a6.data(),	a7.data(), metalStr.data(), a9.data(), airStr.data(), nullptr,
		};
		execv( "/usr/bin/xcrun", argv );
		_exit( 127 );
	}
	int status = 0;
	if ( waitpid( pid, &status, 0 ) < 0 ) {
		return -1;
	}
	if ( WIFEXITED( status ) ) {
		return WEXITSTATUS( status );
	}
	return -1;
}

// 1. Mirrored JSON Config, Upward Override, Negative Controls, and Opt-In Zero-Cost Path.
void testMirroredConfigAndZeroCost() {
	using namespace engine::core;
	using namespace engine::tools::frontier;

	ConfigRegistry reg;
	auto defRes = MultiDomainGraphsOpenAssetsAndTelemetryConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] Default config load failed: " << defRes.error().format() << "\n";
		return;
	}
	const auto& cfg = *defRes.value();
	CHECK( cfg.enabled == true );
	CHECK( cfg.graph.maxNodes == 4096u );
	CHECK( cfg.graph.audioSampleRateHz == 48000u );
	CHECK( cfg.assets.maxVertices == 2000000u );
	CHECK( cfg.telemetry.hdrSubBucketBits == 4u );
	CHECK( cfg.presets.maxOverlayLayers == 16u );

	// Valid upward override.
	reg.setEngineOverrideJson(
		"Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry",
		R"({"graph": {"max_nodes": 16384}, "telemetry": {"heatmap_max_cells": 131072}})" );
	auto upRes = reg.reloadIfModified( "Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& updated = reg.get<MultiDomainGraphsOpenAssetsAndTelemetryConfig>();
		CHECK( updated.graph.maxNodes == 16384u );
		CHECK( updated.telemetry.heatmapMaxCells == 131072u );
	}

	// Negative overrides: must fail with typed ConfigErrorCode and preserve prior valid generation.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_top_key": true})", ConfigErrorCode::UnknownKey },
		{ R"({"graph": {"unknown_nested_key": 1}})", ConfigErrorCode::UnknownKey },
		{ R"({"graph": {"max_nodes": 0}})", ConfigErrorCode::RangeViolation },
		{ R"({"graph": {"audio_sample_rate_hz": 1000}})", ConfigErrorCode::RangeViolation },
		{ R"({"telemetry": {"hdr_min_us": 500.0, "hdr_max_us": 100.0}})", ConfigErrorCode::RangeViolation },
		{ R"({"telemetry": {"hdr_sub_bucket_bits": 9}})", ConfigErrorCode::RangeViolation },
		{ R"({"presets": {"default_target_fps": "sixty"}})", ConfigErrorCode::TypeMismatch },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry", patch );
		auto bad = reg.reloadIfModified( "Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<MultiDomainGraphsOpenAssetsAndTelemetryConfig>().graph.maxNodes == 16384u );
	}

	// Missing required key negative control.
	auto parsedMissing = parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_test.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto cfgRes = MultiDomainGraphsOpenAssetsAndTelemetryConfig::fromConfig(
			parsedMissing.value().asObject(), "missing_test.json" );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Opt-in zero-cost disabled path: 0 heap allocations.
	MultiDomainGraphsOpenAssetsAndTelemetryConfig disabledCfg = cfg;
	disabledCfg.enabled = false;
	SpatialHeatmapAggregator disabledMap;
	{
		ScopedZeroAllocProbe probe;
		disabledMap.init( disabledCfg, true );
		CHECK( !disabledMap.isEnabled() );
		CHECK( !disabledMap.recordFrameSample( Vec3f{ 1.0f, 2.0f, 3.0f }, 12.0f, 900u ) );
		CHECK( !disabledMap.recordPlayerDeath( Vec3f{ 1.0f, 2.0f, 3.0f } ) );
		CHECK( !disabledMap.recordStuckPlayer( Vec3f{ 1.0f, 2.0f, 3.0f } ) );
		CHECK( disabledMap.activeCellCount() == 0u );
		CHECK( probe.allocations() == 0ull );
	}

	std::cout << "[PASS] Mirrored JSON config, upward/negative overrides & zero-cost disabled path\n";
}

// 2. Shared DAG IR Diagnostics (Cycle Rejection, Type Mismatch, Dead-Node Pruning) + All 6 Dialects.
void testMultiDomainNodeGraphDialects() {
	using namespace engine::tools::frontier;

	MultiDomainGraphsOpenAssetsAndTelemetryConfig cfg{};

	// 2A. Cycle rejection & type-mismatch diagnostics on shared DAG IR.
	{
		MultiDomainGraph cyclic{};
		cyclic.dialect = GraphDialect::AudioDsp;
		cyclic.addNode( 1u, GraphOp::AudioGain, { 0.5f } );
		cyclic.addNode( 2u, GraphOp::AudioSoftClip, { 2.0f } );
		cyclic.addNode( 3u, GraphOp::AudioOutputMaster );
		cyclic.connect( 1u, 0u, 2u, 0u );
		cyclic.connect( 2u, 0u, 1u, 0u );
		cyclic.connect( 2u, 0u, 3u, 0u );
		auto cycRes = compileAudioDspDialect( cyclic, cfg );
		CHECK( !cycRes );
		if ( !cycRes ) {
			CHECK( cycRes.error().code == DialectGraphError::CycleDetected );
		}

		MultiDomainGraph badType{};
		badType.dialect = GraphDialect::ShaderMaterial;
		badType.addNode( 1u, GraphOp::ShaderInputUv );	 // Vec2
		badType.addNode( 2u, GraphOp::ShaderOutputPbr ); // port 0 expects Vec3
		badType.connect( 1u, 0u, 2u, 0u );
		auto typeRes = compileShaderDialect( badType, cfg );
		CHECK( !typeRes );
		if ( !typeRes ) {
			CHECK( typeRes.error().code == DialectGraphError::TypeMismatch );
			CHECK( typeRes.error().nodeId == 2u );
		}

		MultiDomainGraph badNan{};
		badNan.dialect = GraphDialect::ShaderMaterial;
		badNan.addNode( 1u, GraphOp::ConstVec3, { std::numeric_limits<float>::quiet_NaN(), 0.5f, 0.5f } );
		badNan.addNode( 2u, GraphOp::ShaderOutputPbr );
		badNan.connect( 1u, 0u, 2u, 0u );
		auto nanRes = compileShaderDialect( badNan, cfg );
		CHECK( !nanRes );
		if ( !nanRes ) {
			CHECK( nanRes.error().code == DialectGraphError::NonFiniteParameter );
		}
	}

	// 2B. Dialect 1: Shader / Material Graph -> real Metal 3.1 (.metal) compiled by xcrun metal -Wall -Werror!
	{
		MultiDomainGraph g{};
		g.dialect = GraphDialect::ShaderMaterial;
		g.name = "FresnelCheckerPbr";
		g.addNode( 1u, GraphOp::ShaderInputUv );
		g.addNode( 2u, GraphOp::ShaderChecker, { 8.0f } );
		g.addNode( 3u, GraphOp::ConstVec3, { 0.15f, 0.25f, 0.45f } );
		g.addNode( 4u, GraphOp::ConstVec3, { 0.85f, 0.75f, 0.65f } );
		g.addNode( 5u, GraphOp::MixVec3 );
		g.addNode( 6u, GraphOp::ShaderInputNormal );
		g.addNode( 7u, GraphOp::ShaderInputViewDir );
		g.addNode( 8u, GraphOp::ShaderFresnel, { 5.0f } );
		g.addNode( 9u, GraphOp::ConstVec3, { 0.2f, 0.6f, 1.0f } );
		g.addNode( 10u, GraphOp::ScaleVec3 );
		g.addNode( 11u, GraphOp::ShaderOutputPbr, { 0.15f, 0.35f } );
		// Intentional dead nodes that must be pruned by DCE!
		g.addNode( 90u, GraphOp::ConstScalar, { 42.0f } );
		g.addNode( 91u, GraphOp::SinScalar );
		g.connect( 90u, 0u, 91u, 0u );

		g.connect( 1u, 0u, 2u, 0u );
		g.connect( 3u, 0u, 5u, 0u );
		g.connect( 4u, 0u, 5u, 1u );
		g.connect( 2u, 0u, 5u, 2u );
		g.connect( 6u, 0u, 8u, 0u );
		g.connect( 7u, 0u, 8u, 1u );
		g.connect( 9u, 0u, 10u, 0u );
		g.connect( 8u, 0u, 10u, 1u );
		g.connect( 5u, 0u, 11u, 0u );
		g.connect( 10u, 0u, 11u, 3u );

		auto shRes = compileShaderDialect( g, cfg );
		CHECK( static_cast<bool>( shRes ) );
		if ( shRes ) {
			const auto& prog = shRes.value();
			CHECK( prog.prunedNodeCount == 2u );
			CHECK( prog.prunedNodeIds.size() == 2u && prog.prunedNodeIds[0] == 90u &&
				   prog.prunedNodeIds[1] == 91u );
			CHECK( prog.metalSource.find( "evaluateMaterialGraph" ) != std::string::npos );
			CHECK( prog.metalSource.find( "evaluateMaterialGraphKernel" ) != std::string::npos );

			// Prove emitted .metal compiles cleanly via xcrun -sdk macosx metal -std=metal3.1 -Wall -Werror.
			const std::filesystem::path tmpDir = std::filesystem::temp_directory_path();
			const std::string tag =
				"orra_dialect_shader_" + std::to_string( static_cast<long long>( getpid() ) );
			const std::filesystem::path metalPath = tmpDir / ( tag + ".metal" );
			const std::filesystem::path airPath = tmpDir / ( tag + ".air" );
			{
				std::ofstream ofs( metalPath, std::ios::binary | std::ios::trunc );
				ofs << prog.metalSource;
			}
			const int rc = runXcrunMetalCompile( metalPath, airPath );
			std::error_code ec;
			std::filesystem::remove( metalPath, ec );
			std::filesystem::remove( airPath, ec );
			CHECK( rc == 0 );

			// Also verify live MTLDevice runtime compilation when a Metal GPU is present.
			@autoreleasepool {
				id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
				if ( dev != nil ) {
					MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
					opts.languageVersion = MTLLanguageVersion3_1;
					NSError* err = nil;
					NSString* src = [NSString stringWithUTF8String:prog.metalSource.c_str()];
					id<MTLLibrary> lib = [dev newLibraryWithSource:src options:opts error:&err];
					CHECK( lib != nil );
					CHECK( err == nil );
				}
			}
		}
	}

	// 2C. Dialect 2: Audio DSP Graph -> flat bytecode + zero-alloc execution.
	{
		MultiDomainGraph g{};
		g.dialect = GraphDialect::AudioDsp;
		g.addNode( 1u, GraphOp::AudioOscSine, { 440.0f, 0.7f } );
		g.addNode( 2u, GraphOp::AudioOscSaw, { 220.0f, 0.3f } );
		g.addNode( 3u, GraphOp::AudioMix, { 0.35f } );
		g.addNode( 4u, GraphOp::AudioLowPass, { 1800.0f } );
		g.addNode( 5u, GraphOp::AudioGain, { 1.4f } );
		g.addNode( 6u, GraphOp::AudioSoftClip, { 1.5f } );
		g.addNode( 7u, GraphOp::AudioOutputMaster );
		g.addNode( 88u, GraphOp::AudioWhiteNoise, { 0.5f }, { 99u } ); // Dead branch -> pruned

		g.connect( 1u, 0u, 3u, 0u );
		g.connect( 2u, 0u, 3u, 1u );
		g.connect( 3u, 0u, 4u, 0u );
		g.connect( 4u, 0u, 5u, 0u );
		g.connect( 5u, 0u, 6u, 0u );
		g.connect( 6u, 0u, 7u, 0u );

		auto audRes = compileAudioDspDialect( g, cfg );
		CHECK( static_cast<bool>( audRes ) );
		if ( audRes ) {
			const auto& prog = audRes.value();
			CHECK( prog.prunedNodeCount == 1u );
			CHECK( prog.instructions.size() == 7u );
			AudioDspVm vm;
			vm.reset( prog );
			std::array<float, 1024> blockA{};
			{
				ScopedZeroAllocProbe probe;
				vm.processBlock( prog, blockA, cfg.graph.audioSampleRateHz );
				CHECK( probe.allocations() == 0ull );
			}
			double energy = 0.0;
			bool allFiniteAndBounded = true;
			for ( const float s : blockA ) {
				if ( !std::isfinite( s ) || std::fabs( s ) > 1.0001f ) {
					allFiniteAndBounded = false;
				}
				energy += static_cast<double>( s ) * static_cast<double>( s );
			}
			CHECK( allFiniteAndBounded );
			CHECK( energy > 10.0 );

			// Determinism check.
			vm.reset( prog );
			std::array<float, 1024> blockB{};
			vm.processBlock( prog, blockB, cfg.graph.audioSampleRateHz );
			CHECK( blockA == blockB );
		}
	}

	// 2D. Dialect 3: VFX Emitter Graph -> lowered descriptor + deterministic particle sim.
	{
		MultiDomainGraph g{};
		g.dialect = GraphDialect::VfxEmitter;
		g.addNode( 1u, GraphOp::VfxSpawnRate, { 30.0f, 1.5f }, { 16u } );
		g.addNode( 2u, GraphOp::VfxInitVelocityCone, { 0.0f, 1.0f, 0.0f, 4.0f, 6.0f, 25.0f } );
		g.addNode( 3u, GraphOp::VfxForceGravity, { 0.0f, -9.80665f, 0.0f } );
		g.addNode( 4u, GraphOp::VfxDrag, { 0.8f } );
		g.addNode( 5u, GraphOp::VfxColorOverLife, { 1.0f, 0.8f, 0.2f, 1.0f, 0.2f, 0.05f, 0.0f, 0.0f } );
		g.addNode( 6u, GraphOp::VfxSizeOverLife, { 0.08f, 0.45f } );
		g.addNode( 7u, GraphOp::VfxOutputEmitter );
		g.connect( 1u, 0u, 2u, 0u );
		g.connect( 2u, 0u, 3u, 0u );
		g.connect( 3u, 0u, 4u, 0u );
		g.connect( 4u, 0u, 5u, 0u );
		g.connect( 5u, 0u, 6u, 0u );
		g.connect( 6u, 0u, 7u, 0u );

		auto vfxRes = compileVfxDialect( g, cfg );
		CHECK( static_cast<bool>( vfxRes ) );
		if ( vfxRes ) {
			const auto& desc = vfxRes.value().descriptor;
			CHECK( desc.burstCount == 16u );
			CHECK_NEAR( desc.spawnRatePerSec, 30.0f, 1.0e-5 );
			CHECK_NEAR( desc.gravityMps2.y, -9.80665f, 1.0e-5 );
			const auto particles = simulateVfxPreview( desc, 1.0f / 60.0f, 30u, 42u );
			CHECK( particles.size() >= 16u );
			bool allFinite = true;
			for ( const auto& p : particles ) {
				if ( !std::isfinite( p.position.x ) || !std::isfinite( p.position.y ) ||
					 !std::isfinite( p.position.z ) || !std::isfinite( p.sizeM ) || p.sizeM <= 0.0f ) {
					allFinite = false;
				}
			}
			CHECK( allFinite );
			CHECK( particles[0].sizeM > desc.sizeStartM );
			CHECK( particles[0].colorRgba.w < desc.colorStartRgba.w );
		}
	}

	// 2E. Dialect 4: Animation Blend Graph -> flat evaluation schedule + independent math oracle.
	{
		MultiDomainGraph g{};
		g.dialect = GraphDialect::AnimationBlend;
		g.addNode( 1u, GraphOp::AnimClipSampler, { 1.0f }, { 0u, 1u } );
		g.addNode( 2u, GraphOp::AnimClipSampler, { 1.0f }, { 1u, 1u } );
		g.addNode( 3u, GraphOp::AnimParamScalar, { 0.5f }, { 0u } );
		g.addNode( 4u, GraphOp::AnimBlend1D );
		g.addNode( 5u, GraphOp::AnimClipSampler, { 1.0f }, { 2u, 1u } );
		g.addNode( 6u, GraphOp::AnimLayeredMask, { 0.5f }, { 0xF0u } ); // channels 4..7 masked
		g.addNode( 7u, GraphOp::AnimOutputPose );

		g.connect( 1u, 0u, 4u, 0u );
		g.connect( 2u, 0u, 4u, 1u );
		g.connect( 3u, 0u, 4u, 2u );
		g.connect( 4u, 0u, 6u, 0u );
		g.connect( 5u, 0u, 6u, 1u );
		g.connect( 6u, 0u, 7u, 0u );

		auto animRes = compileAnimationDialect( g, cfg );
		CHECK( static_cast<bool>( animRes ) );
		if ( animRes ) {
			std::array<AnimPose, 3> clips{};
			clips[0].channels = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
			clips[0].rootMotionZ = 1.0f;
			clips[1].channels = { 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f };
			clips[1].rootMotionZ = 5.0f;
			clips[2].channels = { 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f };
			clips[2].rootMotionZ = 99.0f;

			const std::array<float, 1> params = { 0.25f };
			AnimPose out{};
			{
				ScopedZeroAllocProbe probe;
				evaluateAnimSchedule( animRes.value(), params, clips, out );
				CHECK( probe.allocations() == 0ull );
			}
			// Independent oracle: Blend1D(0, 4, 0.25) = 1.0; LayeredMask ch 0..3 stay 1.0, ch 4..7
			// lerp(1,10,0.5) = 5.5.
			CHECK_NEAR( out.channels[0], 1.0f, 1.0e-5 );
			CHECK_NEAR( out.channels[3], 1.0f, 1.0e-5 );
			CHECK_NEAR( out.channels[4], 5.5f, 1.0e-5 );
			CHECK_NEAR( out.channels[7], 5.5f, 1.0e-5 );
			CHECK_NEAR( out.rootMotionZ, 2.0f, 1.0e-5 );
		}
	}

	// 2F. Dialect 5: Quest / Narrative Graph -> reachability & dead-end trap validation.
	{
		// Valid branching + rejoining quest with an unreachable side island recorded.
		MultiDomainGraph validQuest{};
		validQuest.dialect = GraphDialect::QuestNarrative;
		validQuest.addNode( 1u, GraphOp::QuestStart );
		validQuest.addNode( 2u, GraphOp::QuestBranchChoice );
		validQuest.addNode( 3u, GraphOp::QuestObjective );
		validQuest.addNode( 4u, GraphOp::QuestObjective );
		validQuest.addNode( 5u, GraphOp::QuestJoin );
		validQuest.addNode( 6u, GraphOp::QuestEnding );
		validQuest.addNode( 77u, GraphOp::QuestObjective ); // unreachable orphan
		validQuest.connect( 1u, 0u, 2u, 0u );
		validQuest.connect( 2u, 0u, 3u, 0u );
		validQuest.connect( 2u, 1u, 4u, 0u );
		validQuest.connect( 3u, 0u, 5u, 0u );
		validQuest.connect( 4u, 0u, 5u, 1u );
		validQuest.connect( 5u, 0u, 6u, 0u );

		auto qOk = compileQuestDialect( validQuest, cfg );
		CHECK( static_cast<bool>( qOk ) );
		if ( qOk ) {
			CHECK( qOk.value().valid );
			CHECK( qOk.value().deadEndTrapNodeIds.empty() );
			CHECK( qOk.value().reachableEndingIds.size() == 1u && qOk.value().reachableEndingIds[0] == 6u );
			CHECK( qOk.value().unreachableNodeIds.size() == 1u && qOk.value().unreachableNodeIds[0] == 77u );
		}

		// Dead-end trap: branch port 1 goes to node 40 which has NO path to any QuestEnding!
		MultiDomainGraph trapQuest{};
		trapQuest.dialect = GraphDialect::QuestNarrative;
		trapQuest.addNode( 1u, GraphOp::QuestStart );
		trapQuest.addNode( 2u, GraphOp::QuestBranchChoice );
		trapQuest.addNode( 3u, GraphOp::QuestEnding );
		trapQuest.addNode( 40u, GraphOp::QuestObjective ); // dead-end trap
		trapQuest.connect( 1u, 0u, 2u, 0u );
		trapQuest.connect( 2u, 0u, 3u, 0u );
		trapQuest.connect( 2u, 1u, 40u, 0u );

		auto qTrap = compileQuestDialect( trapQuest, cfg );
		CHECK( !qTrap );
		if ( !qTrap ) {
			CHECK( qTrap.error().code == DialectGraphError::QuestDeadEndTrap );
			CHECK( qTrap.error().nodeId == 40u );
		}
	}

	// 2G. Dialect 6: PCG Biome / Scatter Graph -> spatial density, exclusion disc & min-spacing.
	{
		MultiDomainGraph pcg{};
		pcg.dialect = GraphDialect::PcgBiomeScatter;
		pcg.addNode( 1u, GraphOp::PcgHeightRange, { 2.0f, 30.0f, 2.0f } );
		pcg.addNode( 2u, GraphOp::PcgSlopeMask, { 25.0f } );
		pcg.addNode( 3u, GraphOp::PcgFieldMultiply );
		pcg.addNode( 4u, GraphOp::PcgExclusionRadius, { 50.0f, 50.0f, 20.0f } );
		pcg.addNode( 5u, GraphOp::PcgFieldSubtract );
		pcg.addNode( 6u, GraphOp::PcgOutputScatter, { 12.0f, 3.0f }, { 7u, 12345u } );

		pcg.connect( 1u, 0u, 3u, 0u );
		pcg.connect( 2u, 0u, 3u, 1u );
		pcg.connect( 3u, 0u, 5u, 0u );
		pcg.connect( 4u, 0u, 5u, 1u );
		pcg.connect( 5u, 0u, 6u, 0u );

		auto pcgRes = compilePcgDialect( pcg, cfg );
		CHECK( static_cast<bool>( pcgRes ) );
		if ( pcgRes ) {
			auto heightFn = []( float, float ) { return 10.0f; };
			auto slopeFn = []( float x, float ) { return ( x < 10.0f ) ? 45.0f : 5.0f; };
			const auto instA = executePcgScatter( pcgRes.value(), Vec2f{ 0.0f, 0.0f }, Vec2f{ 100.0f, 100.0f },
												  heightFn, slopeFn );
			const auto instB = executePcgScatter( pcgRes.value(), Vec2f{ 0.0f, 0.0f }, Vec2f{ 100.0f, 100.0f },
												  heightFn, slopeFn );
			CHECK( instA.size() > 50u );
			CHECK( instA.size() == instB.size() );
			bool exclusionRespected = true;
			bool slopeRespected = true;
			bool spacingRespected = true;
			for ( size_t i = 0u; i < instA.size(); ++i ) {
				const auto& p = instA[i];
				CHECK( std::isfinite( p.positionM.x ) && std::isfinite( p.positionM.y ) &&
					   std::isfinite( p.positionM.z ) );
				const float dx = p.positionM.x - 50.0f;
				const float dz = p.positionM.z - 50.0f;
				if ( dx * dx + dz * dz < 20.0f * 20.0f - 1.0e-3f ) {
					exclusionRespected = false;
				}
				if ( p.positionM.x < 10.0f ) {
					slopeRespected = false;
				}
				for ( size_t j = i + 1u; j < instA.size(); ++j ) {
					const float sx = p.positionM.x - instA[j].positionM.x;
					const float sz = p.positionM.z - instA[j].positionM.z;
					if ( sx * sx + sz * sz < 3.0f * 3.0f - 1.0e-3f ) {
						spacingRespected = false;
					}
				}
			}
			CHECK( exclusionRespected );
			CHECK( slopeRespected );
			CHECK( spacingRespected );
		}
	}

	std::cout << "[PASS] All 6 Multi-Domain NodeGraph Dialects (incl. live Metal 3.1 xcrun -Wall -Werror)\n";
}

// 3. Zero-Dependency OpenUSD (.usda), glTF 2.0 (.gltf/.glb) & Sparse VDB Round-Trips.
void testOpenAssetCodecs() {
	using namespace engine::tools::frontier;

	MultiDomainGraphsOpenAssetsAndTelemetryConfig cfg{};

	// 3A. OpenUSD (.usda) round-trip: hierarchy, points, face counts/indices, transforms, material binding.
	{
		UsdScene src{};
		src.upAxis = "Y";
		src.metersPerUnit = 1.0;
		src.defaultPrim = "World";

		const uint32_t worldIdx = src.addPrim( "World", "Xform", -1 );
		const uint32_t matsIdx = src.addPrim( "Materials", "Scope", static_cast<int32_t>( worldIdx ) );
		const uint32_t steelIdx = src.addPrim( "BrushedSteel", "Material", static_cast<int32_t>( matsIdx ) );
		src.prims[steelIdx].material.diffuseColor = Vec3f{ 0.72f, 0.74f, 0.78f };
		src.prims[steelIdx].material.metallic = 0.92f;
		src.prims[steelIdx].material.roughness = 0.24f;

		const uint32_t propGroupIdx = src.addPrim( "ArchGroup", "Xform", static_cast<int32_t>( worldIdx ) );
		src.prims[propGroupIdx].transform.translate = Vec3d{ 12.5, 0.0, -4.25 };
		src.prims[propGroupIdx].transform.hasTranslate = true;
		src.prims[propGroupIdx].transform.scale = Vec3d{ 2.0, 2.0, 2.0 };
		src.prims[propGroupIdx].transform.hasScale = true;

		const uint32_t meshIdx = src.addPrim( "KeystoneQuad", "Mesh", static_cast<int32_t>( propGroupIdx ) );
		src.prims[meshIdx].transform.orient = Quatf{ 0.70710678f, 0.0f, 0.70710678f, 0.0f };
		src.prims[meshIdx].transform.hasOrient = true;
		src.prims[meshIdx].mesh.points = {
			Vec3f{ -1.0f, 0.0f, 0.0f },
			Vec3f{ 1.0f, 0.0f, 0.0f },
			Vec3f{ 1.0f, 2.0f, 0.0f },
			Vec3f{ -1.0f, 2.0f, 0.0f },
		};
		src.prims[meshIdx].mesh.faceVertexCounts = { 3, 3 };
		src.prims[meshIdx].mesh.faceVertexIndices = { 0, 1, 2, 0, 2, 3 };
		src.prims[meshIdx].mesh.materialBindingPath = "/World/Materials/BrushedSteel";

		auto usdaOut = exportUsda( src, cfg );
		CHECK( static_cast<bool>( usdaOut ) );
		if ( usdaOut ) {
			CHECK( usdaOut.value().find( "#usda 1.0" ) == 0u );
			CHECK( usdaOut.value().find( "def Xform \"ArchGroup\"" ) != std::string::npos );
			CHECK( usdaOut.value().find( "def Mesh \"KeystoneQuad\"" ) != std::string::npos );
			CHECK( usdaOut.value().find( "rel material:binding = </World/Materials/BrushedSteel>" ) !=
				   std::string::npos );

			auto parsed = parseUsda( usdaOut.value(), cfg );
			CHECK( static_cast<bool>( parsed ) );
			if ( parsed ) {
				const UsdScene& dst = parsed.value();
				CHECK( dst.upAxis == "Y" );
				CHECK_NEAR( dst.metersPerUnit, 1.0, 1.0e-9 );
				CHECK( dst.defaultPrim == "World" );
				CHECK( dst.prims.size() == src.prims.size() );

				const UsdPrim* grp = dst.findByPath( "/World/ArchGroup" );
				CHECK( grp != nullptr );
				if ( grp ) {
					CHECK( grp->transform.hasTranslate && grp->transform.hasScale );
					CHECK_NEAR( grp->transform.translate.x, 12.5, 1.0e-6 );
					CHECK_NEAR( grp->transform.translate.z, -4.25, 1.0e-6 );
					CHECK_NEAR( grp->transform.scale.y, 2.0, 1.0e-6 );
				}
				const UsdPrim* mesh = dst.findByPath( "/World/ArchGroup/KeystoneQuad" );
				CHECK( mesh != nullptr );
				if ( mesh ) {
					CHECK( mesh->mesh.points.size() == 4u );
					CHECK_NEAR( mesh->mesh.points[2].x, 1.0f, 1.0e-6 );
					CHECK_NEAR( mesh->mesh.points[2].y, 2.0f, 1.0e-6 );
					CHECK( mesh->mesh.faceVertexCounts == src.prims[meshIdx].mesh.faceVertexCounts );
					CHECK( mesh->mesh.faceVertexIndices == src.prims[meshIdx].mesh.faceVertexIndices );
					CHECK( mesh->mesh.materialBindingPath == "/World/Materials/BrushedSteel" );
					CHECK( mesh->transform.hasOrient );
					CHECK_NEAR( mesh->transform.orient.w, 0.70710678f, 1.0e-5 );
				}
				const UsdPrim* mat = dst.findByPath( "/World/Materials/BrushedSteel" );
				CHECK( mat != nullptr );
				if ( mat ) {
					CHECK_NEAR( mat->material.metallic, 0.92f, 1.0e-5 );
					CHECK_NEAR( mat->material.roughness, 0.24f, 1.0e-5 );
				}
			}
		}

		// Negative control: invalid USDA header.
		auto badUsd = parseUsda( "not_a_usda_file", cfg );
		CHECK( !badUsd );
		if ( !badUsd ) {
			CHECK( badUsd.error().code == AssetIoError::InvalidHeader );
		}
	}

	// 3B. glTF 2.0 (.glb binary magic 0x46546C67 + .gltf embedded base64) exact round-trip.
	{
		GltfAsset src{};
		GltfPbrMaterial mat{};
		mat.name = "AnodizedCopper";
		mat.baseColorFactor = Vec4f{ 0.88f, 0.42f, 0.22f, 1.0f };
		mat.metallicFactor = 0.95f;
		mat.roughnessFactor = 0.18f;
		mat.emissiveFactor = Vec3f{ 0.05f, 0.01f, 0.0f };
		mat.doubleSided = true;
		src.materials.push_back( mat );

		GltfMesh mesh{};
		mesh.name = "PrismTri";
		GltfPrimitive prim{};
		prim.materialIndex = 0;
		prim.positions = { Vec3f{ 0.0f, 0.0f, 0.0f }, Vec3f{ 1.5f, 0.0f, 0.0f }, Vec3f{ 0.0f, 2.25f, -0.5f } };
		prim.normals = { Vec3f{ 0.0f, 0.0f, 1.0f }, Vec3f{ 0.0f, 0.0f, 1.0f }, Vec3f{ 0.0f, 0.0f, 1.0f } };
		prim.texcoords = { Vec2f{ 0.0f, 0.0f }, Vec2f{ 1.0f, 0.0f }, Vec2f{ 0.0f, 1.0f } };
		prim.indices = { 0u, 1u, 2u };
		mesh.primitives.push_back( std::move( prim ) );
		src.meshes.push_back( std::move( mesh ) );

		GltfNode rootNode{};
		rootNode.name = "RigRoot";
		rootNode.children = { 1u };
		rootNode.translation = Vec3f{ 3.0f, 1.0f, -2.0f };
		GltfNode childNode{};
		childNode.name = "PrismInstance";
		childNode.meshIndex = 0;
		childNode.scale = Vec3f{ 1.25f, 1.25f, 1.25f };
		src.nodes.push_back( rootNode );
		src.nodes.push_back( childNode );
		src.sceneRootNodes = { 0u };

		// Binary .glb export & verify header magic 0x46546C67.
		auto glbRes = exportGlb( src, cfg );
		CHECK( static_cast<bool>( glbRes ) );
		if ( glbRes ) {
			const auto& bytes = glbRes.value();
			CHECK( bytes.size() >= sizeof( GlbFileHeader ) + sizeof( GlbChunkHeader ) );
			GlbFileHeader hdr{};
			std::memcpy( &hdr, bytes.data(), sizeof( GlbFileHeader ) );
			CHECK( hdr.magic == 0x46546C67u );
			CHECK( hdr.version == 2u );
			CHECK( hdr.length == bytes.size() );

			auto decRes = parseGlb( bytes, cfg );
			CHECK( static_cast<bool>( decRes ) );
			if ( decRes ) {
				const GltfAsset& dst = decRes.value();
				CHECK( dst.nodes.size() == 2u );
				CHECK( dst.meshes.size() == 1u );
				CHECK( dst.materials.size() == 1u );
				CHECK( dst.meshes[0].primitives[0].positions == src.meshes[0].primitives[0].positions );
				CHECK( dst.meshes[0].primitives[0].normals == src.meshes[0].primitives[0].normals );
				CHECK( dst.meshes[0].primitives[0].texcoords == src.meshes[0].primitives[0].texcoords );
				CHECK( dst.meshes[0].primitives[0].indices == src.meshes[0].primitives[0].indices );
				CHECK_NEAR( dst.materials[0].baseColorFactor.x, 0.88f, 1.0e-6 );
				CHECK_NEAR( dst.materials[0].metallicFactor, 0.95f, 1.0e-6 );
				CHECK_NEAR( dst.materials[0].roughnessFactor, 0.18f, 1.0e-6 );
				CHECK_NEAR( dst.materials[0].emissiveFactor.x, 0.05f, 1.0e-6 );
				CHECK( dst.materials[0].doubleSided == true );
				CHECK( dst.nodes[0].translation == rootNode.translation );
				CHECK( dst.nodes[1].scale == childNode.scale );
			}

			// Negative control: corrupt GLB magic.
			std::vector<uint8_t> badGlb = bytes;
			badGlb[0] ^= 0xFFu;
			auto badRes = parseGlb( badGlb, cfg );
			CHECK( !badRes );
			if ( !badRes ) {
				CHECK( badRes.error().code == AssetIoError::InvalidHeader );
			}
		}

		// Standalone .gltf JSON with embedded base64 buffer round-trip.
		auto gltfTxtRes = exportGltfJson( src, cfg );
		CHECK( static_cast<bool>( gltfTxtRes ) );
		if ( gltfTxtRes ) {
			auto decTxt = parseGltfJson( gltfTxtRes.value(), {}, cfg );
			CHECK( static_cast<bool>( decTxt ) );
			if ( decTxt ) {
				CHECK( decTxt.value().meshes[0].primitives[0].positions ==
					   src.meshes[0].primitives[0].positions );
				CHECK( decTxt.value().meshes[0].primitives[0].indices == src.meshes[0].primitives[0].indices );
			}
		}
	}

	// 3C. Sparse VDB 3D Volumetric Grid: 1% active voxels in < 5% dense memory + exact readback & binary I/O.
	{
		SparseVdbTransform xform{};
		xform.voxelSizeM = Vec3f{ 0.25f, 0.25f, 0.25f };
		xform.originWorldM = Vec3f{ -8.0f, 0.0f, -8.0f };
		SparseVdbGrid grid( -1.0f, xform );
		grid.setMetadata( "name", "density" );
		grid.setMetadata( "class", "fog volume" );

		// Populate ~1% (2,621 / 262,144) active voxels in a 64x64x64 volume as realistic cloud plumes.
		std::vector<std::array<int32_t, 3>> writtenCoords;
		std::vector<float> writtenValues;
		constexpr uint32_t kDim = 64u;
		constexpr uint32_t kTargetActive = 2621u; // 1.00% of 64^3 = 262,144
		for ( int32_t x = 16; x < 48 && writtenCoords.size() < kTargetActive; ++x ) {
			for ( int32_t y = 16; y < 48 && writtenCoords.size() < kTargetActive; ++y ) {
				for ( int32_t z = 16; z < 48 && writtenCoords.size() < kTargetActive; ++z ) {
					const int32_t dx = x - 32;
					const int32_t dy = y - 32;
					const int32_t dz = z - 32;
					const int32_t r2 = dx * dx + dy * dy + dz * dz;
					if ( r2 >= 50 && r2 <= 115 ) {
						const float val = 0.01f * static_cast<float>( ( x * 7 + y * 13 + z * 17 ) % 97 ) + 0.1f;
						CHECK( grid.setVoxel( x, y, z, val, cfg.assets.vdbMaxLeafNodes ) );
						writtenCoords.push_back( { x, y, z } );
						writtenValues.push_back( val );
					}
				}
			}
		}
		grid.compact();

		const size_t denseBytes = SparseVdbGrid::denseEquivalentBytes( kDim, kDim, kDim );
		const size_t sparseBytes = grid.memoryUsageBytes();
		const double ratioPct =
			( static_cast<double>( sparseBytes ) / static_cast<double>( denseBytes ) ) * 100.0;
		CHECK( grid.activeVoxelCount() == writtenCoords.size() );
		CHECK( writtenCoords.size() == kTargetActive );
		CHECK( ratioPct < 5.0 );

		// Bit-exact active voxel readback + inactive background check.
		for ( size_t i = 0u; i < writtenCoords.size(); ++i ) {
			const auto& c = writtenCoords[i];
			CHECK( grid.isVoxelActive( c[0], c[1], c[2] ) );
			CHECK( grid.getVoxel( c[0], c[1], c[2] ) == writtenValues[i] );
		}
		CHECK( !grid.isVoxelActive( 0, 0, 0 ) );
		CHECK( grid.getVoxel( 0, 0, 0 ) == -1.0f );

		// World-to-index / index-to-world round-trip, trilinear sample & constant tile check.
		const Vec3f worldPt = grid.indexToWorld( Vec3f{ 20.0f, 24.0f, 28.0f } );
		const Vec3f idxBack = grid.worldToIndex( worldPt );
		CHECK_NEAR( idxBack.x, 20.0f, 1.0e-5 );
		CHECK_NEAR( idxBack.y, 24.0f, 1.0e-5 );
		CHECK_NEAR( idxBack.z, 28.0f, 1.0e-5 );
		CHECK( std::isfinite( grid.sampleWorldTrilinear( worldPt ) ) );
		CHECK( grid.setTileConstant( -8, -8, -8, 2.5f ) );
		CHECK( grid.constantTileCount() == 1u );
		CHECK( grid.getVoxel( -1, -1, -1 ) == 2.5f );
		CHECK_NEAR( grid.sampleWorldTrilinear( grid.indexToWorld( Vec3f{ -4.5f, -4.5f, -4.5f } ) ), 2.5f,
					1.0e-5 );

		// Binary serialize/deserialize round-trip + CRC32 tamper rejection.
		auto binRes = exportSparseVdbBinary( grid, cfg );
		CHECK( static_cast<bool>( binRes ) );
		if ( binRes ) {
			CHECK( binRes.value().size() < denseBytes / 20u ); // Serialized file also < 5% of dense!
			auto parseRes = parseSparseVdbBinary( binRes.value(), cfg );
			CHECK( static_cast<bool>( parseRes ) );
			if ( parseRes ) {
				const SparseVdbGrid& g2 = parseRes.value();
				CHECK( g2.background() == -1.0f );
				CHECK( g2.getMetadata( "name" ).value_or( "" ) == "density" );
				CHECK( g2.getMetadata( "class" ).value_or( "" ) == "fog volume" );
				CHECK( g2.getVoxel( -1, -1, -1 ) == 2.5f );
				for ( size_t i = 0u; i < writtenCoords.size(); i += 17u ) {
					const auto& c = writtenCoords[i];
					CHECK( g2.getVoxel( c[0], c[1], c[2] ) == writtenValues[i] );
				}
			}

			// Corrupt 1 byte in payload -> CRC32 mismatch error.
			std::vector<uint8_t> tampered = binRes.value();
			tampered.back() ^= 0x01u;
			auto badCrc = parseSparseVdbBinary( tampered, cfg );
			CHECK( !badCrc );
			if ( !badCrc ) {
				CHECK( badCrc.error().code == AssetIoError::ChecksumMismatch );
			}
		}

		std::cout << "[PASS] OpenUSD .usda, glTF 2.0 .gltf/.glb & Sparse VDB (" << sparseBytes << " B / "
				  << denseBytes << " B = " << ratioPct << "% dense memory)\n";
	}
}

// 4. Fleet-Scale HDR Latency Histogram, 2D/3D Spatial Heatmap & Build Regression Detector.
void testFleetTelemetryAndRegression() {
	using namespace engine::core;
	using namespace engine::tools::frontier;

	MultiDomainGraphsOpenAssetsAndTelemetryConfig cfg{};
	cfg.telemetry.heatmapMaxCells = 1024u;

	// 4A. Zero-alloc HDR latency histogram accuracy vs independent sorted-array oracle.
	{
		HdrLatencyHistogram hist;
		hist.configure( cfg.telemetry.hdrMinUs, cfg.telemetry.hdrMaxUs, cfg.telemetry.hdrSubBucketBits );

		std::vector<double> oracle;
		oracle.reserve( 10000u );
		uint32_t rng = 0xC0FFEE42u;
		for ( uint32_t i = 0u; i < 10000u; ++i ) {
			// 98% normal frames in [8000, 12000] us, 2% spike tail in [35000, 75000] us.
			const double u = static_cast<double>( engine::tools::frontier::detail::rand01( rng ) );
			const double latUs = ( ( i % 50u ) == 0u ) ? ( 35000.0 + u * 40000.0 ) : ( 8000.0 + u * 4000.0 );
			oracle.push_back( latUs );
		}

		{
			ScopedZeroAllocProbe probe;
			for ( const double v : oracle ) {
				CHECK( hist.record( v ) );
			}
			CHECK( !hist.record( std::numeric_limits<double>::quiet_NaN() ) );
			CHECK( !hist.record( -5.0 ) );
			const HdrSummary summary = hist.computeSummary();
			CHECK( probe.allocations() == 0ull );

			std::sort( oracle.begin(), oracle.end() );
			auto oraclePct = [&]( double p ) {
				const size_t idx =
					std::min( oracle.size() - 1u,
							  static_cast<size_t>( ( p / 100.0 ) * static_cast<double>( oracle.size() ) ) );
				return oracle[idx];
			};
			CHECK( summary.count == 10000ull );
			CHECK( summary.invalidCount == 2ull );
			CHECK_NEAR( summary.p50Us, oraclePct( 50.0 ), oraclePct( 50.0 ) * 0.035 );
			CHECK_NEAR( summary.p95Us, oraclePct( 95.0 ), oraclePct( 95.0 ) * 0.035 );
			CHECK_NEAR( summary.p99Us, oraclePct( 99.0 ), oraclePct( 99.0 ) * 0.035 );
			CHECK_NEAR( summary.p999Us, oraclePct( 99.9 ), oraclePct( 99.9 ) * 0.035 );
		}
	}

	// 4B. 3D Spatial World-Cell Heatmap Aggregator (zero-alloc steady-state recording, hotspot detection,
	// JSON/CSV).
	{
		SpatialHeatmapAggregator map;
		map.init( cfg, true );

		{
			ScopedZeroAllocProbe probe;
			// Cool cell (0, 0, 0): 40 frames at 9.5 ms, 1100 draw calls.
			for ( uint32_t i = 0u; i < 40u; ++i ) {
				CHECK( map.recordFrameSample( Vec3f{ 4.0f, 1.0f, 4.0f }, 9.5f, 1100u ) );
			}
			// Hot cell (3, 1, -2): 40 frames at 28.0 ms, 4200 draw calls + 5 stuck events + 4 deaths.
			const Vec3f hotPos{ 52.0f, 20.0f, -24.0f };
			for ( uint32_t i = 0u; i < 40u; ++i ) {
				CHECK( map.recordFrameSample( hotPos, 28.0f, 4200u ) );
			}
			for ( uint32_t i = 0u; i < 5u; ++i ) {
				CHECK( map.recordStuckPlayer( hotPos ) );
			}
			for ( uint32_t i = 0u; i < 4u; ++i ) {
				CHECK( map.recordPlayerDeath( hotPos ) );
			}
			CHECK( probe.allocations() == 0ull );
		}

		CHECK( map.activeCellCount() == 2u );
		const auto hotspots = map.detectHotspots();
		CHECK( hotspots.size() == 1u );
		if ( !hotspots.empty() ) {
			CHECK( hotspots[0].cellX == 3 && hotspots[0].cellY == 1 && hotspots[0].cellZ == -2 );
			CHECK( ( hotspots[0].flags & kHotspotFrameTimeSpike ) != 0u );
			CHECK( ( hotspots[0].flags & kHotspotDrawCallSpike ) != 0u );
			CHECK( ( hotspots[0].flags & kHotspotStuckPlayerTrap ) != 0u );
			CHECK( ( hotspots[0].flags & kHotspotDeathCluster ) != 0u );
		}

		// Verify JSON export parses strictly under engine RFC 8259 parser & CSV has exact header + rows.
		const std::string jsonExport = map.exportJson();
		auto parsedJson = parseConfigJson( jsonExport, "<heatmap_export>" );
		CHECK( static_cast<bool>( parsedJson ) );
		const std::string csvExport = map.exportCsv();
		CHECK( csvExport.find( "cell_x,cell_y,cell_z,samples,mean_frame_ms" ) == 0u );
		CHECK( csvExport.find( "3,1,-2,40," ) != std::string::npos );
	}

	// 4C. Build-over-Build Regression Detector.
	{
		BuildTelemetrySnapshot base{};
		base.buildId = "build-100";
		base.frameTimeUs.count = 500ull;
		base.frameTimeUs.p95Us = 12000.0;
		base.frameTimeUs.p99Us = 15000.0;
		base.meanDrawCalls = 1600.0;
		base.hotspotCount = 1u;

		// Neutral / improved candidate -> zero regression alerts.
		BuildTelemetrySnapshot goodCand = base;
		goodCand.buildId = "build-101";
		goodCand.frameTimeUs.p95Us = 11800.0;
		goodCand.frameTimeUs.p99Us = 14900.0;
		goodCand.meanDrawCalls = 1580.0;
		const auto repGood = detectBuildRegression( base, goodCand, cfg.telemetry );
		CHECK( repGood.sufficientSamples );
		CHECK( !repGood.regressed );
		CHECK( repGood.alerts.empty() );

		// Regressed candidate (+15% p95, +22% p99, +25% draw calls, +2 hotspots).
		BuildTelemetrySnapshot badCand = base;
		badCand.buildId = "build-102";
		badCand.frameTimeUs.p95Us = 13800.0;
		badCand.frameTimeUs.p99Us = 18300.0;
		badCand.meanDrawCalls = 2000.0;
		badCand.hotspotCount = 3u;
		const auto repBad = detectBuildRegression( base, badCand, cfg.telemetry );
		CHECK( repBad.sufficientSamples );
		CHECK( repBad.regressed );
		CHECK( repBad.alerts.size() == 4u );
		CHECK_NEAR( repBad.p95DeltaPct, 15.0, 1.0e-6 );
		CHECK_NEAR( repBad.p99DeltaPct, 22.0, 1.0e-6 );
		CHECK_NEAR( repBad.drawCallDeltaPct, 25.0, 1.0e-6 );
	}

	std::cout << "[PASS] Fleet HDR latency histogram (0 allocs), 2D/3D spatial heatmap & regression detector\n";
}

// 5. All 10 Composable Genre Starter Preset Packs.
void testGenreStarterPresets() {
	using namespace engine::core;
	using namespace engine::tools::frontier;

	MultiDomainGraphsOpenAssetsAndTelemetryConfig cfg{};
	const auto allPresets = getAllGenreStarterPresets();
	CHECK( allPresets.size() == 10u );

	std::set<std::string> uniqueKeys;
	for ( const GenreStarterPreset& p : allPresets ) {
		CHECK( uniqueKeys.insert( p.key ).second );
		auto valRes = validateGenrePreset( p );
		CHECK( static_cast<bool>( valRes ) );
		const std::string jsonStr = exportGenrePresetJson( p );
		auto parsed = parseConfigJson( jsonStr, p.key );
		CHECK( static_cast<bool>( parsed ) );
	}
	CHECK( uniqueKeys.size() == 10u );

	// Domain-specific capability sanity checks across distinct genres.
	CHECK( getGenreStarterPreset( GenreId::TacticalFpsBallistics ).simulation.enableSubframeBallistics );
	CHECK( getGenreStarterPreset( GenreId::OpenWorldRacing ).simulation.fixedSimHz >= 240u );
	CHECK( getGenreStarterPreset( GenreId::FlightSpaceSim ).simulation.enableLargeWorldOriginShift );
	CHECK( getGenreStarterPreset( GenreId::CityBuilderRts ).simulation.maxActiveEntities >= 100000u );
	CHECK( getGenreStarterPreset( GenreId::Cozy2dPlatformer ).camera.mode == PresetCameraMode::Ortho2DSide );
	CHECK( getGenreStarterPreset( GenreId::SurvivalHorror ).render.enableVolumetricFog );
	CHECK( getGenreStarterPreset( GenreId::StylizedCelShadedAdventure ).render.enableCelShading );
	CHECK( getGenreStarterPreset( GenreId::FightingRollbackCompetitive ).simulation.enableRollbackNetcode );
	CHECK( getGenreStarterPreset( GenreId::XrArchitecturalShowcase ).render.enableStereoXr );
	CHECK( getGenreStarterPreset( GenreId::XrArchitecturalShowcase ).render.targetFps >= 90u );

	// Composable valid overlay stacking.
	const GenreStarterPreset baseRpg = getGenreStarterPreset( GenreId::ActionRpgSoulslike );
	GenrePresetOverlay perfOv{};
	perfOv.overlayName = "120fpsPerformance";
	perfOv.targetFps = 120u;
	perfOv.renderScale = 0.85f;
	perfOv.maxDrawCalls = 2000u;
	perfOv.enableRayTracedGi = false;
	GenrePresetOverlay fovOv{};
	fovOv.overlayName = "WideFov";
	fovOv.verticalFovDeg = 72.0f;
	const std::array<GenrePresetOverlay, 2> validOverlays = { perfOv, fovOv };
	auto compOk = composeGenrePreset( baseRpg, validOverlays, cfg.presets );
	CHECK( static_cast<bool>( compOk ) );
	if ( compOk ) {
		CHECK( compOk.value().render.targetFps == 120u );
		CHECK_NEAR( compOk.value().render.renderScale, 0.85f, 1.0e-6 );
		CHECK_NEAR( compOk.value().camera.verticalFovDeg, 72.0f, 1.0e-6 );
		CHECK( compOk.value().appliedOverlayCount == 2u );
	}

	// Negative control: invalid XR frame rate overlay (stereo XR @ 30 fps) must be rejected.
	GenrePresetOverlay badXrOv{};
	badXrOv.overlayName = "InvalidSlowXr";
	badXrOv.targetFps = 30u;
	badXrOv.enableStereoXr = true;
	const std::array<GenrePresetOverlay, 1> badXrOverlay = { badXrOv };
	auto compBad = composeGenrePreset( baseRpg, badXrOverlay, cfg.presets );
	CHECK( !compBad );
	if ( !compBad ) {
		CHECK( compBad.error().code == PresetValidationError::InvalidXrFrameRate );
	}

	std::cout << "[PASS] All 10 Composable Genre Starter Preset Packs validated & strict JSON verified\n";
}

} // namespace

int main() {
	testMirroredConfigAndZeroCost();
	testMultiDomainNodeGraphDialects();
	testOpenAssetCodecs();
	testFleetTelemetryAndRegression();
	testGenreStarterPresets();

	if ( gFailures != 0 ) {
		std::cerr << "[SUMMARY] FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "[SUMMARY] ALL MultiDomainGraphsAndTelemetryTest CHECKS PASSED (0 failures).\n";
	return 0;
}
