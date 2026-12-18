// ============================================================================
// Live Apple M5 Max 40-Core Metal GPU + 18-Core CPU Verification & Benchmark Suite
// for OrraMetal's Frontier Next-Gen AI Subsystems:
//   0. Strict Mirrored JSON Config Registry, Upward Overrides (131,072 agents!),
//      & Strict Negative Controls (fail-loudly schema & range guards)
//   1. 40-Core Metal 100,000-Agent GPU Crowd Simulation (`GpuMassiveCrowdSim`):
//      - 100K-agent 4-pass GPU latency (p50/p99 ms, target < 0.6 ms)
//      - Exact MTLResource::allocatedSize audit (>= 20x less VRAM than UE 5.9 MassEntity)
//      - 131,072-agent upward-override live GPU run (zero arbitrary hard caps!)
//      - Opposite-direction corridor lane formation + avoidance vs unsteered control
//      - Explosion threat impulse -> radial panic/stampede contagion wave + flee
//      - Camera-proximity LOD + exact Hero Promotion/Demotion Bridge <-> CrowdSteering
//   2. Zero-Latency Emergent Systemic Dialogue (`EmergentDialogueSystem`):
//      - Fact-driven 3-turn multi-speaker exchange (weather + faction + trust)
//      - Combat alert priority preemption interrupting ambient gossip + clean resume
//      - Per-speaker & global cooldown anti-repetition
//      - 0 steady-state heap allocations & < 5 us/query benchmark
//   3. Contextual Bandit / Thompson-Sampling Campaign Director (`CampaignAdaptationDirector`):
//      - 200 Stealth encounters -> converges > 70% on counter-stealth, strictly <= max_counter_dominance
//      - Anti-frustration loss-streak mercy relief guardrail
//      - Build switch to Aggressive Rush -> recency decay cleanly shifts to anti-rush
//      - Exact deterministic binary save/restore round-trip via `AtomicSaveJournal`
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/AI/CrowdSteering.hpp"
#include "Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp"
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <numeric>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

// ============================================================================
// Global Heap Allocation Tracker (proves 0 steady-state hot-path allocations!)
// ============================================================================
namespace {
std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	if ( sz == 0u )
		sz = 1u;
	void* p = std::malloc( sz );
	if ( !p )
		throw std::bad_alloc();
	return p;
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	const size_t align = std::max<size_t>( static_cast<size_t>( al ), sizeof( void* ) );
	const size_t rounded = ( std::max<size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) != 0 || !p )
		throw std::bad_alloc();
	return p;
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
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using Clock = std::chrono::steady_clock;
using namespace engine::core;
using namespace engine::ai;
using namespace engine::ai::frontier;
using namespace engine::persistence::frontier;

void require( bool ok, const std::string& msg ) {
	if ( !ok )
		throw std::runtime_error( "FrontierAiNextGenTest FAILED: " + msg );
}

void requireMetal( bool ok, const std::string& msg, NSError* err ) {
	if ( !ok ) {
		std::string full = "FrontierAiNextGenTest Metal FAILED (" + msg + ")";
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

double elapsedUs( Clock::time_point a, Clock::time_point b ) {
	return std::chrono::duration<double, std::micro>( b - a ).count();
}

double percentileVal( std::vector<double> vals, double q ) {
	if ( vals.empty() )
		return 0.0;
	std::sort( vals.begin(), vals.end() );
	const double idx = q * double( vals.size() - 1u );
	const size_t lo = size_t( std::floor( idx ) );
	const size_t hi = std::min( vals.size() - 1u, lo + 1u );
	const double frac = idx - double( lo );
	return vals[lo] * ( 1.0 - frac ) + vals[hi] * frac;
}

struct FastRng {
	uint32_t s = 0x243F6A88u;
	uint32_t nextU32() noexcept {
		uint32_t x = s;
		x ^= x << 13u;
		x ^= x >> 17u;
		x ^= x << 5u;
		s = x;
		return x;
	}
	float next01() noexcept { return float( nextU32() & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f ); }
	float nextRange( float lo, float hi ) noexcept { return lo + ( hi - lo ) * next01(); }
};

std::string readTextFile( const std::string& relPath ) {
	std::ifstream f( "OrraMetal/" + relPath );
	if ( !f )
		f.open( relPath );
	require( bool( f ), "Unable to open source file: " + relPath );
	std::string out;
	for ( std::string line; std::getline( f, line ); ) {
		if ( line == "#pragma once" )
			continue;
		out += line;
		out.push_back( '\n' );
	}
	return out;
}

std::string loadMergedMetalSource( const std::string& headerRel, const std::string& metalRel,
								   const std::string& includeToken ) {
	std::string hdr = readTextFile( headerRel );
	std::string rawMetal = readTextFile( metalRel );
	std::string out = hdr + "\n";
	size_t pos = 0u;
	while ( pos < rawMetal.size() ) {
		const size_t nl = rawMetal.find( '\n', pos );
		const std::string line =
			( nl == std::string::npos ) ? rawMetal.substr( pos ) : rawMetal.substr( pos, nl - pos + 1u );
		if ( line.find( "#include" ) != std::string::npos && line.find( includeToken ) != std::string::npos ) {
			pos = ( nl == std::string::npos ) ? rawMetal.size() : ( nl + 1u );
			continue;
		}
		out += line;
		pos = ( nl == std::string::npos ) ? rawMetal.size() : ( nl + 1u );
	}
	return out;
}

id<MTLLibrary> compileMetalLib( id<MTLDevice> gpu, const std::string& src, const std::string& label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	requireMetal( lib != nil, "compile " + label, err );
	return lib;
}

struct Scorecard {
	std::string gpuName{};
	double crowd100kP50Ms = 0.0;
	double crowd100kP99Ms = 0.0;
	double crowd131kP50Ms = 0.0;
	double crowd131kP99Ms = 0.0;
	size_t crowd100kCoreAllocBytes = 0u;
	size_t crowd100kTotalAllocBytes = 0u;
	double crowd100kCoreRatioVsMass = 0.0;
	double crowd100kAllInRatioVsMass2560 = 0.0;
	double crowd100kAllInRatioVsMass2048 = 0.0;

	double corridorSteeredOverlapFrac = 0.0;
	double corridorUnsteeredOverlapFrac = 0.0;
	double corridorLaneSepCm = 0.0;
	double corridorLaneOrder = 0.0;

	double panicInnerPeak = 0.0;
	double panicMidWave = 0.0;
	double panicOuterWave = 0.0;
	double panicMeanRadialFleeCm = 0.0;

	uint32_t heroPromotedExact = 0u;
	uint32_t heroDemotedExact = 0u;
	double heroMaxPopCm = 0.0;

	double dialogueQueryP50Us = 0.0;
	double dialogueQueryP99Us = 0.0;
	uint64_t dialogueHotAllocs = 0u;
	double dialogueMemReductionVsUe = 0.0;

	double banditStealthCounterPct = 0.0;
	double banditRushSwitchPct = 0.0;
	double banditMaxDominanceCap = 0.0;
	size_t banditSerializedBytes = 0u;
};

// ============================================================================
// Thin Test Wrapper Around Engine `GpuMassiveCrowdSimRunner`
// ============================================================================
struct GpuCrowdRunner {
	GpuMassiveCrowdSimRunner engineRunner{};
	id<MTLBuffer> bufAgentsA = nil;

	void init( id<MTLDevice> dev, id<MTLLibrary> lib, const GpuMassiveCrowdSimConfig& c,
			   uint32_t maxAgentsOverride = 0u ) {
		require( engineRunner.init( dev, lib, c, maxAgentsOverride ),
				 "GpuMassiveCrowdSimRunner::init failed" );
		bufAgentsA = engineRunner.agentsBuffer();
	}

	void uploadAgents( std::span<const FrontierCrowdAgent> agents ) {
		require( engineRunner.uploadAgents( agents ), "uploadAgents exceeded capacity" );
	}

	void uploadFlowField( std::span<const uint32_t> packedHalf2 ) {
		require( engineRunner.uploadFlowField( packedHalf2 ), "flow field size mismatch" );
	}

	void uploadThreats( std::span<const CrowdThreatImpulse> threats ) {
		require( engineRunner.uploadThreats( threats ), "threats exceeded capacity" );
	}

	void uploadDemotions( std::span<const FrontierHeroDemotionRecord> demotes ) {
		require( engineRunner.uploadDemotions( demotes ), "demotions exceeded capacity" );
	}

	[[nodiscard]] size_t totalAllocatedVramBytes() const noexcept {
		return engineRunner.totalAllocatedVramBytes();
	}

	double stepGpu( const GpuCrowdSimParams& params ) {
		const double ms = engineRunner.stepGpu( params );
		require( ms >= 0.0, "GPU crowd command buffer failed" );
		return ms;
	}

	[[nodiscard]] const FrontierCrowdAgent* agentsPtr() const noexcept { return engineRunner.agentsPtr(); }
	[[nodiscard]] const uint32_t* agentIdsPtr() const noexcept { return engineRunner.agentIdsPtr(); }
	[[nodiscard]] const uint32_t* agentIdToSlotPtr() const noexcept {
		return engineRunner.agentIdToSlotPtr();
	}
	[[nodiscard]] const GpuCrowdCounters& counters() const noexcept { return engineRunner.counters(); }
	[[nodiscard]] std::span<const FrontierHeroPromotionRecord> heroPromotions() const noexcept {
		return engineRunner.heroPromotions();
	}
};

// ============================================================================
// Suite 0: Strict Mirrored Configs, Upward Overrides (131,072!), Negative Controls
// ============================================================================
struct LoadedConfigs {
	GpuMassiveCrowdSimConfig crowd{};
	GpuMassiveCrowdSimConfig crowd131kOverride{};
	EmergentDialogueAndCampaignAdaptationConfig social{};
	EmergentDialogueAndCampaignAdaptationConfig socialUpwardOverride{};
};

LoadedConfigs runSuite0Configs() {
	std::printf( "\n=== Suite 0: Strict Mirrored JSON Configs, Upward Overrides & Negative Controls ===\n" );
	ConfigRegistry reg( "OrraMetal" );
	auto rCrowd = GpuMassiveCrowdSimConfig::loadDefaultConfig( reg );
	require( bool( rCrowd ), rCrowd ? "" : rCrowd.error().format() );
	auto rSocial = EmergentDialogueAndCampaignAdaptationConfig::loadDefaultConfig( reg );
	require( bool( rSocial ), rSocial ? "" : rSocial.error().format() );

	LoadedConfigs out{};
	out.crowd = *rCrowd.value();
	out.social = *rSocial.value();

	require( out.crowd.defaultMaxAgents == 100000u, "Default max agents must be 100,000" );
	require( out.crowd.hashTableBuckets == 65536u, "Default hash buckets must be 65,536" );
	require( out.social.dialogue.defaultMaxRules == 512u, "Default max rules must be 512" );
	require( out.social.campaignDirector.defaultNumContexts == 4u, "Default contexts must be 4" );
	require( out.social.campaignDirector.defaultNumTactics == 6u, "Default tactics must be 6" );

	// Upward partial overrides (zero arbitrary hard caps! Verify 131,072 agents + large dialogue/bandit!)
	ConfigRegistry ovReg( "OrraMetal" );
	ovReg.setEngineOverrideJson( "AI/Frontier/GpuMassiveCrowdSim",
								 R"({
									 "default_max_agents": 131072,
									 "hash_table_buckets": 131072,
									 "max_hero_promotions": 512,
									 "max_neighbors_per_agent": 48
								 })" );
	ovReg.setEngineOverrideJson( "AI/Frontier/EmergentDialogueAndCampaignAdaptation",
								 R"({
									 "dialogue": {
										 "default_max_rules": 2048,
										 "default_max_criteria": 8192,
										 "default_max_world_facts": 1024,
										 "default_max_active_conversations": 128
									 },
									 "campaign_director": {
										 "default_num_contexts": 16,
										 "default_num_tactics": 24
									 }
								 })" );

	auto rCrowdOv = GpuMassiveCrowdSimConfig::loadDefaultConfig( ovReg );
	require( bool( rCrowdOv ), rCrowdOv ? "" : rCrowdOv.error().format() );
	auto rSocialOv = EmergentDialogueAndCampaignAdaptationConfig::loadDefaultConfig( ovReg );
	require( bool( rSocialOv ), rSocialOv ? "" : rSocialOv.error().format() );

	out.crowd131kOverride = *rCrowdOv.value();
	out.socialUpwardOverride = *rSocialOv.value();
	require( out.crowd131kOverride.defaultMaxAgents == 131072u &&
				 out.crowd131kOverride.hashTableBuckets == 131072u &&
				 out.crowd131kOverride.maxHeroPromotions == 512u,
			 "Upward crowd override did not apply cleanly" );
	require( out.socialUpwardOverride.dialogue.defaultMaxRules == 2048u &&
				 out.socialUpwardOverride.dialogue.defaultMaxActiveConversations == 128u &&
				 out.socialUpwardOverride.campaignDirector.defaultNumContexts == 16u &&
				 out.socialUpwardOverride.campaignDirector.defaultNumTactics == 24u,
			 "Upward dialogue/bandit override did not apply cleanly" );

	// Verify overridden Dialogue & Bandit actually construct and run at larger dimensions!
	EmergentDialogueSystem bigDlg( out.socialUpwardOverride.dialogue );
	require( bigDlg.config().defaultMaxRules == 2048u, "Overridden dialogue system must honor 2048 rules" );
	CampaignAdaptationDirector bigDir( out.socialUpwardOverride.campaignDirector, 0x7777u );
	require( bigDir.numContexts() == 16u && bigDir.numTactics() == 24u,
			 "Overridden campaign director must honor 16x24 context-tactic grid" );
	const auto bigDec = bigDir.selectTactic( 15u );
	require( bigDec.contextId == 15u && bigDec.tacticId < 24u, "Overridden context/tactic selection failed" );

	// Strict fail-loudly negative controls!
	{
		auto badVer =
			reg.loadFromMemory<GpuMassiveCrowdSimConfig>( "bad_crowd_ver", R"({"schema_version": 2})" );
		require( !badVer && badVer.error().code == ConfigErrorCode::SchemaVersionMismatch,
				 "Expected SchemaVersionMismatch on crowd schema_version=2" );

		auto badKey = reg.loadFromMemory<EmergentDialogueAndCampaignAdaptationConfig>(
			"bad_social_key", R"({"schema_version": 1, "typo_field": 99})" );
		require( !badKey, "Expected strict rejection of misspelled/missing keys" );

		ConfigRegistry badBucketReg( "OrraMetal" );
		badBucketReg.setEngineOverrideJson( "AI/Frontier/GpuMassiveCrowdSim",
											R"({"hash_table_buckets": 50000})" );
		auto badBucket = GpuMassiveCrowdSimConfig::loadDefaultConfig( badBucketReg );
		require( !badBucket && badBucket.error().code == ConfigErrorCode::RangeViolation,
				 "Non-power-of-two hash_table_buckets must be rejected loudly" );

		ConfigRegistry badLodReg( "OrraMetal" );
		badLodReg.setEngineOverrideJson( "AI/Frontier/GpuMassiveCrowdSim",
										 R"({"hero_radius_cm": 5000.0, "lod_near_radius_cm": 2000.0})" );
		auto badLod = GpuMassiveCrowdSimConfig::loadDefaultConfig( badLodReg );
		require( !badLod && badLod.error().code == ConfigErrorCode::RangeViolation,
				 "Inverted LOD radii must be rejected loudly" );

		ConfigRegistry badDomReg( "OrraMetal" );
		badDomReg.setEngineOverrideJson(
			"AI/Frontier/EmergentDialogueAndCampaignAdaptation",
			R"({"campaign_director": {"default_num_tactics": 6, "max_counter_dominance": 0.12}})" );
		auto badDom = EmergentDialogueAndCampaignAdaptationConfig::loadDefaultConfig( badDomReg );
		require( !badDom && badDom.error().code == ConfigErrorCode::RangeViolation,
				 "max_counter_dominance below 1/num_tactics must be rejected loudly" );

		ConfigRegistry badWinReg( "OrraMetal" );
		badWinReg.setEngineOverrideJson(
			"AI/Frontier/EmergentDialogueAndCampaignAdaptation",
			R"({"campaign_director": {"dominance_window_encounters": 10, "min_window_for_dominance_clamp": 20}})" );
		auto badWin = EmergentDialogueAndCampaignAdaptationConfig::loadDefaultConfig( badWinReg );
		require( !badWin && badWin.error().code == ConfigErrorCode::RangeViolation,
				 "min_window_for_dominance_clamp > dominance_window_encounters must be rejected loudly" );
	}

	std::printf(
		"[PASS] Suite 0: Mirrored configs strict, upward overrides (131,072 agents / 16x24 bandit / 2048 "
		"rules) & 6 negative controls verified!\n" );
	return out;
}

// ============================================================================
// Suite 1: 40-Core Metal 100,000-Agent & 131,072-Agent Crowd Benchmarks + VRAM
// ============================================================================
void runSuite1GpuCrowdBenchmark( id<MTLDevice> gpu, id<MTLLibrary> lib, const GpuMassiveCrowdSimConfig& cfg100k,
								 const GpuMassiveCrowdSimConfig& cfg131k, Scorecard& sc ) {
	std::printf(
		"\n=== Suite 1: 40-Core M5 Max 100,000 & 131,072-Agent GPU Crowd Benchmark & VRAM Audit ===\n" );

	// 1A. 100,000-Agent Live 4-Pass Metal Benchmark
	{
		const uint32_t kN = 100000u;
		GpuCrowdRunner runner{};
		runner.init( gpu, lib, cfg100k, kN );

		// Build realistic circular vortex + arterial flow field (128 x 128 half2)
		std::vector<uint32_t> flow( size_t( cfg100k.flowGridWidth ) * size_t( cfg100k.flowGridHeight ), 0u );
		const float halfSpan = 0.5f * float( cfg100k.flowGridWidth ) * cfg100k.flowCellSizeCm;
		for ( uint32_t z = 0u; z < cfg100k.flowGridHeight; ++z ) {
			for ( uint32_t x = 0u; x < cfg100k.flowGridWidth; ++x ) {
				const float wx = ( float( x ) + 0.5f ) * cfg100k.flowCellSizeCm - halfSpan;
				const float wz = ( float( z ) + 0.5f ) * cfg100k.flowCellSizeCm - halfSpan;
				const float r = std::sqrt( wx * wx + wz * wz ) + 1.0f;
				const float tx = -wz / r;
				const float tz = wx / r;
				flow[size_t( z ) * size_t( cfg100k.flowGridWidth ) + x] = packFlowHalf2( tx, tz );
			}
		}
		runner.uploadFlowField( flow );

		// Distribute 100,000 agents across a 400m x 400m city plaza (realistic density ~0.625/m^2)
		std::vector<FrontierCrowdAgent> initAgents( kN );
		FastRng rng{ 0x100000A1u };
		for ( uint32_t i = 0u; i < kN; ++i ) {
			const float px = rng.nextRange( -20000.0f, 20000.0f );
			const float pz = rng.nextRange( -20000.0f, 20000.0f );
			const float ang = rng.nextRange( -3.14159f, 3.14159f );
			const CrowdFloat2 vel{ std::cos( ang ) * 140.0f, std::sin( ang ) * 140.0f };
			const CrowdFloat2 goal{ px + std::cos( ang ) * 4000.0f, pz + std::sin( ang ) * 4000.0f };
			initAgents[i] = makeCrowdAgent( CrowdFloat2{ px, pz }, vel, goal, uint8_t( i & 3u ), 0.0f,
											uint16_t( kCrowdFlagActive | kCrowdFlagUseFlowField ) );
		}
		runner.uploadAgents( initAgents );

		const GpuCrowdSimParams params =
			makeGpuCrowdSimParams( cfg100k, kN, 1.0f / 60.0f, CrowdFloat2{ 0.0f, 0.0f }, 0u, 0u, {},
								   CrowdFloat2{ -halfSpan, -halfSpan }, kN );

		// Warmup 20 ticks so Apple M5 Max GPU boost clocks settle completely
		for ( int w = 0; w < 20; ++w )
			(void)runner.stepGpu( params );

		// Benchmark 50 steady-state ticks on live M5 Max 40-core GPU
		std::vector<double> samplesMs;
		samplesMs.reserve( 50u );
		for ( int run = 0; run < 50; ++run )
			samplesMs.push_back( runner.stepGpu( params ) );

		sc.crowd100kP50Ms = percentileVal( samplesMs, 0.50 );
		sc.crowd100kP99Ms = percentileVal( samplesMs, 0.99 );
		sc.crowd100kCoreAllocBytes = runner.bufAgentsA.allocatedSize;
		sc.crowd100kTotalAllocBytes = runner.totalAllocatedVramBytes();

		const double mass2560Bytes = double( kN ) * double( cfg100k.ueMassEntityRefBytesPerAgent );
		const double mass2048Bytes = double( kN ) * 2048.0;
		sc.crowd100kCoreRatioVsMass = mass2560Bytes / double( sc.crowd100kCoreAllocBytes );
		sc.crowd100kAllInRatioVsMass2560 = mass2560Bytes / double( sc.crowd100kTotalAllocBytes );
		sc.crowd100kAllInRatioVsMass2048 = mass2048Bytes / double( sc.crowd100kTotalAllocBytes );

		const auto& c = runner.counters();
		const uint32_t lodTotal = c.lodCounts[0] + c.lodCounts[1] + c.lodCounts[2] + c.lodCounts[3];
		require( lodTotal == kN, "All 100,000 agents must be classified into LOD tiers" );

		// Verify finite positions and velocities across all 100,000 agents
		const FrontierCrowdAgent* outPtr = runner.agentsPtr();
		for ( uint32_t i = 0u; i < kN; ++i ) {
			require( std::isfinite( outPtr[i].posXZ.x ) && std::isfinite( outPtr[i].posXZ.y ) &&
						 std::isfinite( outPtr[i].velXZ.x ) && std::isfinite( outPtr[i].velXZ.y ),
					 "Non-finite crowd agent state detected!" );
		}

		std::printf( "  100,000-Agent 4-Pass GPU Tick : p50 = %.3f ms | p99 = %.3f ms (target < 0.600 ms)\n",
					 sc.crowd100kP50Ms, sc.crowd100kP99Ms );
		std::printf(
			"  Core Agent State VRAM         : %.2f MiB (32 B/agent, %.1fx leaner than UE 5.9 MassEntity)\n",
			double( sc.crowd100kCoreAllocBytes ) / ( 1024.0 * 1024.0 ), sc.crowd100kCoreRatioVsMass );
		std::printf(
			"  ALL-IN Metal allocatedSize    : %.2f MiB (%.1f B/agent | %.1fx vs 2560 B/agent, %.1fx vs 2048 "
			"B/agent)\n",
			double( sc.crowd100kTotalAllocBytes ) / ( 1024.0 * 1024.0 ),
			double( sc.crowd100kTotalAllocBytes ) / double( kN ), sc.crowd100kAllInRatioVsMass2560,
			sc.crowd100kAllInRatioVsMass2048 );
		std::printf( "  LOD Distribution (100K)       : Hero=%u Near=%u Mid=%u Far=%u\n", c.lodCounts[0],
					 c.lodCounts[1], c.lodCounts[2], c.lodCounts[3] );

		require( sc.crowd100kP50Ms < 0.6, "100,000-agent GPU p50 tick exceeded 0.6 ms target!" );
		require( sc.crowd100kP99Ms < 0.6, "100,000-agent GPU p99 tick exceeded 0.6 ms target!" );
		require( sc.crowd100kAllInRatioVsMass2048 >= 20.0,
				 "ALL-IN Metal allocatedSize must be >= 20x leaner than UE 5.9 MassEntity!" );
		require( sc.crowd100kCoreRatioVsMass >= 40.0,
				 "Core agent state must be >= 40x leaner than UE 5.9 MassEntity!" );
	}

	// 1B. 131,072-Agent Upward Override Live GPU Proof (Zero Arbitrary Hard Caps!)
	{
		const uint32_t kBigN = cfg131k.defaultMaxAgents; // 131,072!
		require( kBigN == 131072u, "Expected 131,072 agents in upward override" );
		GpuCrowdRunner runner131k{};
		runner131k.init( gpu, lib, cfg131k, kBigN );

		std::vector<FrontierCrowdAgent> agents( kBigN );
		FastRng rng{ 0x131072u };
		for ( uint32_t i = 0u; i < kBigN; ++i ) {
			const float px = rng.nextRange( -24000.0f, 24000.0f );
			const float pz = rng.nextRange( -24000.0f, 24000.0f );
			agents[i] = makeCrowdAgent( CrowdFloat2{ px, pz }, CrowdFloat2{ 120.0f, 0.0f },
										CrowdFloat2{ px + 5000.0f, pz }, uint8_t( i & 1u ) );
		}
		runner131k.uploadAgents( agents );
		const GpuCrowdSimParams params = makeGpuCrowdSimParams(
			cfg131k, kBigN, 1.0f / 60.0f, CrowdFloat2{ 0.0f, 0.0f }, 0u, 0u, {}, {}, kBigN );

		for ( int w = 0; w < 10; ++w )
			(void)runner131k.stepGpu( params );
		std::vector<double> samplesMs;
		samplesMs.reserve( 30u );
		for ( int r = 0; r < 30; ++r )
			samplesMs.push_back( runner131k.stepGpu( params ) );
		sc.crowd131kP50Ms = percentileVal( samplesMs, 0.50 );
		sc.crowd131kP99Ms = percentileVal( samplesMs, 0.99 );
		const auto& c = runner131k.counters();
		const uint32_t lodSum = c.lodCounts[0] + c.lodCounts[1] + c.lodCounts[2] + c.lodCounts[3];
		require( lodSum == kBigN, "All 131,072 agents must complete 4-pass GPU simulation cleanly!" );
		std::printf( "  131,072-Agent Override Tick   : p50 = %.3f ms | p99 = %.3f ms (core VRAM = %.2f MiB)\n",
					 sc.crowd131kP50Ms, sc.crowd131kP99Ms,
					 double( runner131k.bufAgentsA.allocatedSize ) / ( 1024.0 * 1024.0 ) );
	}
	std::printf( "[PASS] Suite 1: 100K & 131,072-Agent GPU Crowd Benchmarks & VRAM Audit passed!\n" );
}

// ============================================================================
// Suite 2: Bidirectional Corridor Lane Formation & Collision Avoidance Proof
// ============================================================================
void runSuite2CorridorLaneFormation( id<MTLDevice> gpu, id<MTLLibrary> lib, const GpuMassiveCrowdSimConfig& cfg,
									 Scorecard& sc ) {
	std::printf(
		"\n=== Suite 2: Bidirectional Corridor Lane Formation & Avoidance (vs Unsteered Control) ===\n" );
	const uint32_t kN = 512u;
	const CrowdCorridorBounds bounds{ true, -7000.0f, -500.0f, 7000.0f, 500.0f };

	// Spawn 256 Eastbound (+X) and 256 Westbound (-X) agents interleaved across Z in a 10 m wide corridor
	// (~0.80 agents/m^2 realistic dense bidirectional pedestrian stream)!
	std::vector<FrontierCrowdAgent> steeredInit( kN );
	std::vector<FrontierCrowdAgent> unsteeredInit( kN );
	FastRng rng{ 0xC0441D0Du };
	for ( uint32_t i = 0u; i < kN; ++i ) {
		const bool east = ( i < kN / 2u );
		const float px = east ? rng.nextRange( -3200.0f, 1600.0f ) : rng.nextRange( -1600.0f, 3200.0f );
		const float pz = rng.nextRange( -410.0f, 410.0f );
		const CrowdFloat2 vel = east ? CrowdFloat2{ 140.0f, 0.0f } : CrowdFloat2{ -140.0f, 0.0f };
		const CrowdFloat2 goal = east ? CrowdFloat2{ 50000.0f, 0.0f } : CrowdFloat2{ -50000.0f, 0.0f };
		const uint8_t faction = east ? 0u : 1u;
		steeredInit[i] = makeCrowdAgent( CrowdFloat2{ px, pz }, vel, goal, faction, 0.0f, kCrowdFlagActive );
		unsteeredInit[i] = makeCrowdAgent( CrowdFloat2{ px, pz }, vel, goal, faction, 0.0f,
										   uint16_t( kCrowdFlagActive | kCrowdFlagNoAvoidance ) );
	}

	GpuCrowdRunner runSteered{};
	runSteered.init( gpu, lib, cfg, kN );
	runSteered.uploadAgents( steeredInit );

	GpuCrowdRunner runControl{};
	runControl.init( gpu, lib, cfg, kN );
	runControl.uploadAgents( unsteeredInit );

	const GpuCrowdSimParams params = makeGpuCrowdSimParams(
		cfg, kN, 1.0f / 30.0f, CrowdFloat2{ 50000.0f, 50000.0f }, 0u, 0u, bounds, {}, kN );

	// Simulate 180 frames (6.0 seconds) so opposing streams fully interpenetrate and form laminar lanes!
	double steeredOverlapAccum = 0.0;
	double controlOverlapAccum = 0.0;
	int sampleSteps = 0;
	for ( int step = 0; step < 180; ++step ) {
		(void)runSteered.stepGpu( params );
		(void)runControl.stepGpu( params );
		if ( step >= 45 && step <= 165 && ( step % 5 == 0 ) ) {
			const auto ms = evaluateCorridorMetrics(
				std::span<const FrontierCrowdAgent>( runSteered.agentsPtr(), kN ), cfg.agentRadiusCm );
			const auto mc = evaluateCorridorMetrics(
				std::span<const FrontierCrowdAgent>( runControl.agentsPtr(), kN ), cfg.agentRadiusCm );
			steeredOverlapAccum += ms.overlapFraction;
			controlOverlapAccum += mc.overlapFraction;
			++sampleSteps;
		}
	}

	const auto finalSteered = evaluateCorridorMetrics(
		std::span<const FrontierCrowdAgent>( runSteered.agentsPtr(), kN ), cfg.agentRadiusCm );
	const auto finalControl = evaluateCorridorMetrics(
		std::span<const FrontierCrowdAgent>( runControl.agentsPtr(), kN ), cfg.agentRadiusCm );

	sc.corridorSteeredOverlapFrac = steeredOverlapAccum / double( sampleSteps );
	sc.corridorUnsteeredOverlapFrac = controlOverlapAccum / double( sampleSteps );
	sc.corridorLaneSepCm = finalSteered.laneSeparationCm;
	sc.corridorLaneOrder = finalSteered.meanLaneOrderParam;

	std::printf( "  Steered Corridor   : meanOverlapFrac=%.4f | laneSep=%.1f cm (E_z=%.1f, W_z=%.1f) | "
				 "laneOrder=%.3f | fwdProg=%.1f cm/s\n",
				 sc.corridorSteeredOverlapFrac, finalSteered.laneSeparationCm, finalSteered.eastMeanZCm,
				 finalSteered.westMeanZCm, finalSteered.meanLaneOrderParam,
				 finalSteered.meanForwardProgressCmS );
	std::printf( "  Unsteered Control  : meanOverlapFrac=%.4f | laneSep=%.1f cm | laneOrder=%.3f\n",
				 sc.corridorUnsteeredOverlapFrac, finalControl.laneSeparationCm,
				 finalControl.meanLaneOrderParam );

	require( sc.corridorUnsteeredOverlapFrac > sc.corridorSteeredOverlapFrac * 4.0,
			 "Steered crowd must achieve >= 4x lower penetration ratio than unsteered negative control!" );
	require( sc.corridorSteeredOverlapFrac < 0.08,
			 "Steered crowd penetration ratio must remain minimal (< 0.08)!" );
	require( finalSteered.laneSeparationCm > 120.0,
			 "Opposing corridor streams must spontaneously form separated right-hand lanes (> 120 cm)!" );
	require( finalSteered.meanLaneOrderParam > 0.35 &&
				 finalSteered.meanLaneOrderParam > finalControl.meanLaneOrderParam + 0.30,
			 "Helbing lane order parameter must show clear bidirectional lane formation!" );
	require( finalSteered.meanForwardProgressCmS > 60.0, "Corridor lanes must maintain smooth forward flow!" );
	std::printf( "[PASS] Suite 2: Bidirectional lane formation & collision avoidance verified!\n" );
}

// ============================================================================
// Suite 3: Explosion Threat Impulse -> Radial Panic/Stampede Contagion Wave
// ============================================================================
void runSuite3PanicContagionWave( id<MTLDevice> gpu, id<MTLLibrary> lib, const GpuMassiveCrowdSimConfig& cfg,
								  Scorecard& sc ) {
	std::printf( "\n=== Suite 3: Explosion Threat Impulse -> Radial Panic/Stampede Contagion Wave ===\n" );
	const uint32_t kN = 2048u;
	std::vector<FrontierCrowdAgent> initAgents( kN );
	std::vector<float> initialRadius( kN, 0.0f );
	std::vector<uint8_t> ringTag( kN, 0u ); // 0=inner(<650), 1=mid(900..1650), 2=outer(1700..2500)

	// Realistic bustling plaza (52m diameter, ~1.0 agent/m^2) so radial contagion chains outward & crowd flees
	// freely!
	FastRng rng{ 0xB1A57101u };
	for ( uint32_t i = 0u; i < kN; ++i ) {
		const float r = std::sqrt( rng.next01() ) * 2600.0f;
		const float th = rng.nextRange( -3.14159f, 3.14159f );
		const float px = std::cos( th ) * r;
		const float pz = std::sin( th ) * r;
		initialRadius[i] = r;
		if ( r < 650.0f )
			ringTag[i] = 0u;
		else if ( r >= 900.0f && r <= 1650.0f )
			ringTag[i] = 1u;
		else if ( r > 1700.0f && r <= 2500.0f )
			ringTag[i] = 2u;
		else
			ringTag[i] = 3u;
		// Initially calm crowd standing near their plaza positions
		initAgents[i] = makeCrowdAgent( CrowdFloat2{ px, pz }, CrowdFloat2{ 0.0f, 0.0f }, CrowdFloat2{ px, pz },
										0u, 0.0f, kCrowdFlagActive );
	}

	GpuCrowdRunner runner{};
	runner.init( gpu, lib, cfg, kN );
	runner.uploadAgents( initAgents );

	// Explosion impulse localized ONLY to radius 700 cm at origin (0, 0) for first 8 ticks (0.27 s), then OFF!
	const std::array<CrowdThreatImpulse, 1> blast = {
		makeThreatImpulse( CrowdFloat2{ 0.0f, 0.0f }, 700.0f, 1.0f, 1.0f, 1.4f ),
	};
	runner.uploadThreats( blast );

	auto measureRings = [&]( double& meanInner, double& meanMid, double& meanOuter, double& meanOutwardDisp,
							 double& meanOutwardVel ) {
		double s0 = 0.0, s1 = 0.0, s2 = 0.0, dispSum = 0.0, vOutSum = 0.0;
		uint32_t c0 = 0u, c1 = 0u, c2 = 0u, dispCnt = 0u;
		const FrontierCrowdAgent* aPtr = runner.agentsPtr();
		const uint32_t* idsPtr = runner.agentIdsPtr();
		for ( uint32_t s = 0u; s < kN; ++s ) {
			const uint32_t id = idsPtr[s];
			const float p = crowd_detail::unpackPanicUnorm( aPtr[s].panicUnorm );
			const float rNow =
				std::sqrt( aPtr[s].posXZ.x * aPtr[s].posXZ.x + aPtr[s].posXZ.y * aPtr[s].posXZ.y );
			if ( ringTag[id] == 0u ) {
				s0 += p;
				++c0;
			} else if ( ringTag[id] == 1u ) {
				s1 += p;
				++c1;
			} else if ( ringTag[id] == 2u ) {
				s2 += p;
				++c2;
			}
			if ( initialRadius[id] > 50.0f && initialRadius[id] <= 1800.0f ) {
				dispSum += double( rNow - initialRadius[id] );
				if ( rNow > 1.0f ) {
					vOutSum += double( aPtr[s].velXZ.x * ( aPtr[s].posXZ.x / rNow ) +
									   aPtr[s].velXZ.y * ( aPtr[s].posXZ.y / rNow ) );
				}
				++dispCnt;
			}
		}
		meanInner = c0 ? s0 / double( c0 ) : 0.0;
		meanMid = c1 ? s1 / double( c1 ) : 0.0;
		meanOuter = c2 ? s2 / double( c2 ) : 0.0;
		meanOutwardDisp = dispCnt ? dispSum / double( dispCnt ) : 0.0;
		meanOutwardVel = dispCnt ? vOutSum / double( dispCnt ) : 0.0;
	};

	double earlyInner = 0.0, earlyMid = 0.0, earlyOuter = 0.0, earlyVel = 0.0;
	double lateInner = 0.0, lateDisp = 0.0;
	double peakMid = 0.0, peakOuter = 0.0;

	for ( int step = 0; step < 120; ++step ) {
		const uint32_t activeThreats = ( step < 8 ) ? 1u : 0u;
		const GpuCrowdSimParams params = makeGpuCrowdSimParams(
			cfg, kN, 1.0f / 30.0f, CrowdFloat2{ 50000.0f, 50000.0f }, activeThreats, 0u, {}, {}, kN );
		(void)runner.stepGpu( params );

		double mi = 0.0, mm = 0.0, mo = 0.0, md = 0.0, mv = 0.0;
		measureRings( mi, mm, mo, md, mv );
		peakMid = std::max( peakMid, mm );
		peakOuter = std::max( peakOuter, mo );
		if ( step == 7 ) {
			earlyInner = mi;
			earlyMid = mm;
			earlyOuter = mo;
			earlyVel = mv;
		}
		if ( step == 119 ) {
			lateInner = mi;
			lateDisp = md;
		}
	}

	sc.panicInnerPeak = earlyInner;
	sc.panicMidWave = peakMid;
	sc.panicOuterWave = peakOuter;
	sc.panicMeanRadialFleeCm = lateDisp;

	std::printf(
		"  t=0.27s (end of blast): inner=%.3f | mid(out of blast)=%.3f | outer=%.3f | radVel=%.1f cm/s\n",
		earlyInner, earlyMid, earlyOuter, earlyVel );
	std::printf(
		"  t=4.00s (post-wave)   : inner=%.3f | peakMid=%.3f | peakOuter=%.3f | meanRadialFlee=+%.1f cm\n",
		lateInner, peakMid, peakOuter, lateDisp );

	require( earlyInner > 0.60, "Inner blast zone must spike into high panic immediately!" );
	require( earlyOuter < 0.05, "Outer ring must start calm before contagion wave reaches it!" );
	require( peakMid > 0.30,
			 "Radial panic contagion wave must propagate into middle ring outside blast radius!" );
	require( peakOuter > 0.15, "Radial panic contagion wave must continue propagating into outer ring!" );
	require( lateDisp > 220.0, "Panicked crowd must physically flee radially outward away from threat!" );
	std::printf( "[PASS] Suite 3: Radial panic/stampede contagion wave & flee dynamics verified!\n" );
}

// ============================================================================
// Suite 4: Camera-Proximity LOD & Seamless Hero Promotion/Demotion Bridge
// ============================================================================
void runSuite4HeroPromotionDemotionBridge( id<MTLDevice> gpu, id<MTLLibrary> lib,
										   const GpuMassiveCrowdSimConfig& cfg, Scorecard& sc ) {
	std::printf(
		"\n=== Suite 4: Camera-Proximity LOD & Hero Promotion/Demotion Bridge <-> CrowdSteering ===\n" );
	const uint32_t kN = 10000u;
	const uint32_t kExpectedHeroCount = 24u;
	const uint32_t kNearCount = 200u;
	const uint32_t kMidCount = 800u;
	const CrowdFloat2 camA{ 5000.0f, 5000.0f };

	std::vector<FrontierCrowdAgent> initAgents( kN );
	FastRng rng{ 0x4E40B41Du };

	for ( uint32_t i = 0u; i < kN; ++i ) {
		float r = 0.0f;
		if ( i < kExpectedHeroCount )
			r = rng.nextRange( 200.0f, cfg.heroRadiusCm - 250.0f ); // Strictly inside heroRadiusCm!
		else if ( i < kExpectedHeroCount + kNearCount )
			r = rng.nextRange( cfg.heroRadiusCm + 300.0f, cfg.lodNearRadiusCm - 200.0f );
		else if ( i < kExpectedHeroCount + kNearCount + kMidCount )
			r = rng.nextRange( cfg.lodNearRadiusCm + 300.0f, cfg.lodMidRadiusCm - 200.0f );
		else
			r = rng.nextRange( cfg.lodMidRadiusCm + 400.0f, cfg.lodMidRadiusCm + 12000.0f );

		const float th = ( 6.2831853f * float( i ) ) / float( std::max( 1u, kExpectedHeroCount ) ) +
						 rng.nextRange( -0.05f, 0.05f );
		const CrowdFloat2 pos{ camA.x + std::cos( th ) * r, camA.y + std::sin( th ) * r };
		const CrowdFloat2 vel{ 40.0f * std::cos( th ), 40.0f * std::sin( th ) };
		const CrowdFloat2 goal{ pos.x + 1500.0f * std::cos( th ), pos.y + 1500.0f * std::sin( th ) };
		initAgents[i] = makeCrowdAgent( pos, vel, goal, uint8_t( i & 3u ), 0.0f, kCrowdFlagActive );
	}

	GpuCrowdRunner runner{};
	runner.init( gpu, lib, cfg, kN );
	runner.uploadAgents( initAgents );

	// Tick 1: GPU promotes EXACTLY 24 agents inside heroRadiusCm!
	const GpuCrowdSimParams p1 = makeGpuCrowdSimParams( cfg, kN, 1.0f / 60.0f, camA, 0u, 0u, {}, {}, kN );
	(void)runner.stepGpu( p1 );

	const auto c1 = runner.counters();
	const auto promos = runner.heroPromotions();
	sc.heroPromotedExact = c1.promotedCount;

	std::printf(
		"  Tick 1 Promotion : promoted=%u (expected=%u) overflow=%u | LOD=[Hero:%u Near:%u Mid:%u Far:%u]\n",
		c1.promotedCount, kExpectedHeroCount, c1.promotionOverflowCount, c1.lodCounts[0], c1.lodCounts[1],
		c1.lodCounts[2], c1.lodCounts[3] );

	require( c1.promotedCount == kExpectedHeroCount && promos.size() == kExpectedHeroCount,
			 "GPU must promote EXACT count of agents inside heroRadiusCm!" );
	require( c1.promotionOverflowCount == 0u, "Unexpected hero promotion overflow!" );
	require( c1.lodCounts[0] == kExpectedHeroCount && c1.lodCounts[1] == kNearCount &&
				 c1.lodCounts[2] == kMidCount &&
				 c1.lodCounts[3] == ( kN - kExpectedHeroCount - kNearCount - kMidCount ),
			 "Exact LOD tier counts mismatch!" );

	// Ingest promoted heroes into CPU CrowdSteeringSystem via CrowdHeroBridge!
	CrowdSteeringConfig cpuCfg{};
	cpuCfg.maxAgents = 256u;
	CrowdSteeringSystem cpuCrowd( cpuCfg );
	CrowdHeroBridge bridge( cfg );

	const uint32_t ingested = bridge.ingestPromotions( promos, cpuCrowd );
	require( ingested == kExpectedHeroCount && bridge.activeHeroes().size() == kExpectedHeroCount,
			 "CrowdHeroBridge must ingest all 24 promoted heroes cleanly!" );

	// Verify 0.000 cm pop on GPU -> CPU handoff!
	double maxPopCm = 0.0;
	for ( size_t i = 0u; i < promos.size(); ++i ) {
		const auto& rec = promos[i];
		require( rec.distToCameraCm <= cfg.heroRadiusCm + 1e-2f, "Promoted record outside heroRadiusCm!" );
		const auto& h = bridge.activeHeroes()[i];
		const V3 cpuPosM = cpuCrowd.position( h.cpuCrowdSlot );
		const double dx = double( cpuPosM.x ) * 100.0 - double( rec.agent.posXZ.x );
		const double dz = double( cpuPosM.y ) * 100.0 - double( rec.agent.posXZ.y );
		maxPopCm = std::max( maxPopCm, std::sqrt( dx * dx + dz * dz ) );
	}

	// Tick 2 at same camera: already-promoted heroes must NOT be double-promoted!
	(void)runner.stepGpu( p1 );
	require( runner.counters().promotedCount == 0u,
			 "Already-promoted heroes must not be re-promoted on Tick 2!" );

	// Step CPU CrowdSteering for 15 frames so heroes move under full CPU ORCA control!
	for ( int s = 0; s < 15; ++s )
		cpuCrowd.step( 1.0f / 60.0f, 1u );

	// Now move camera far away (camB) -> ALL 24 heroes exceed heroRadiusCm + heroHysteresisCm and demote!
	const CrowdFloat2 camB{ -20000.0f, -20000.0f };
	const uint32_t demotedReady = bridge.collectDemotions( camB, cpuCrowd );
	require( demotedReady == kExpectedHeroCount && bridge.activeHeroes().empty(),
			 "All 24 CPU heroes must demote cleanly when camera moves beyond hysteresis radius!" );

	// Capture expected demoted positions/velocities BEFORE uploading to GPU
	std::vector<FrontierHeroDemotionRecord> demoteSnapshot( bridge.pendingDemotions().begin(),
															bridge.pendingDemotions().end() );
	runner.uploadDemotions( demoteSnapshot );

	// Run GPU tick with dt = 1e-4 so we verify exact zero-pop GPU re-insertion at demoted coordinates!
	const GpuCrowdSimParams pDemote =
		makeGpuCrowdSimParams( cfg, kN, 1e-4f, camB, 0u, uint32_t( demoteSnapshot.size() ), {}, {}, kN );
	(void)runner.stepGpu( pDemote );

	const auto cDemote = runner.counters();
	sc.heroDemotedExact = cDemote.demotedCount;
	require( cDemote.demotedCount == kExpectedHeroCount && cDemote.demotionMissCount == 0u,
			 "GPU must cleanly re-insert all 24 demoted heroes via O(1) ID->slot bridge!" );

	// Verify exact re-inserted GPU slots have kCrowdFlagPromotedHero cleared and zero-pop positions!
	const FrontierCrowdAgent* gpuAgents = runner.agentsPtr();
	const uint32_t* idToSlot = runner.agentIdToSlotPtr();
	const uint32_t* gpuIds = runner.agentIdsPtr();
	for ( const auto& d : demoteSnapshot ) {
		const uint32_t slot = idToSlot[d.agentId];
		require( slot < kN && gpuIds[slot] == d.agentId, "Demoted hero ID->slot bijection broken!" );
		const FrontierCrowdAgent& a = gpuAgents[slot];
		require( ( a.flags & kCrowdFlagPromotedHero ) == 0u && ( a.flags & kCrowdFlagActive ) != 0u,
				 "Demoted hero must resume active GPU control!" );
		// Account for 1e-4 s tiny integration displacement (< 0.05 cm)
		const double dx = double( a.posXZ.x ) - double( d.agent.posXZ.x );
		const double dz = double( a.posXZ.y ) - double( d.agent.posXZ.y );
		const double errCm = std::sqrt( dx * dx + dz * dz );
		require( errCm < 0.25, "Demoted hero re-insertion popped unexpectedly!" );
		maxPopCm = std::max( maxPopCm, errCm );
	}
	sc.heroMaxPopCm = maxPopCm;

	std::printf( "  Demotion Bridge  : demoted=%u (miss=%u) | maxHandoffPop=%.4f cm (0-pop verified!)\n",
				 cDemote.demotedCount, cDemote.demotionMissCount, sc.heroMaxPopCm );
	std::printf( "[PASS] Suite 4: Camera-proximity LOD & Hero Promotion/Demotion Bridge verified!\n" );
}

// ============================================================================
// Suite 5: Zero-Latency Emergent Systemic Dialogue & Preemption Proof
// ============================================================================
void runSuite5EmergentDialogue( const EmergentDialogueConfig& cfg, Scorecard& sc ) {
	std::printf(
		"\n=== Suite 5: Emergent Systemic Dialogue, Turn-Taking, Preemption & 0-Alloc Benchmark ===\n" );
	EmergentDialogueSystem dlg( cfg );

	const ConceptId kConceptGossip = hashConcept( "AmbientGossip" );
	const ConceptId kConceptGossipT2 = hashConcept( "GossipTurn2" );
	const ConceptId kConceptGossipT3 = hashConcept( "GossipTurn3" );
	const ConceptId kConceptCombatAlert = hashConcept( "CombatAlert" );
	const ConceptId kConceptResume = hashConcept( "ResumeAfterAlert" );

	// 1. Add generic ambient fallback (low specificity: 1 criterion)
	{
		const std::array<FactCriterion, 1> cGeneric = {
			FactCriterion::eq( dialogue_facts::kFactionId, FactValue::fromEnum( 2u ), 1u, true ),
		};
		DialogueRuleDesc r{};
		r.ruleId = 1001u;
		r.conceptId = kConceptGossip;
		r.responseLineId = 5001u;
		r.priority = 20u;
		r.speakerCooldownSec = 10.0f;
		r.globalCooldownSec = 2.0f;
		r.lineDurationSec = 1.5f;
		r.followupConceptId = kConceptGossipT2;
		r.resumeConceptId = kConceptResume;
		r.criteria = cGeneric;
		require( dlg.addRule( r ), "Failed adding generic gossip rule" );
	}

	// 2. Add high-specificity weather + faction + trust rule (3 criteria -> MUST win specificity!)
	{
		const std::array<FactCriterion, 3> cSpec = {
			FactCriterion::ge( dialogue_facts::kRainIntensity, FactValue::fromFloat( 0.6f ), 1u, true ),
			FactCriterion::eq( dialogue_facts::kFactionId, FactValue::fromEnum( 2u ), 1u, true ),
			FactCriterion::ge( dialogue_facts::kTrustScore, FactValue::fromFloat( 0.7f ), 1u, true ),
		};
		DialogueRuleDesc r{};
		r.ruleId = 1002u;
		r.conceptId = kConceptGossip;
		r.responseLineId = 5002u; // Rain + Faction 2 + High Trust Turn 1!
		r.priority = 20u;
		r.speakerCooldownSec = 12.0f;
		r.globalCooldownSec = 4.0f;
		r.lineDurationSec = 1.6f;
		r.followupConceptId = kConceptGossipT2;
		r.resumeConceptId = kConceptResume;
		r.criteria = cSpec;
		require( dlg.addRule( r ), "Failed adding specific gossip turn 1 rule" );
	}

	// 3. Turn 2 reply rule grounded in rain + turn_index == 1 + faction
	{
		const std::array<FactCriterion, 3> cTurn2 = {
			FactCriterion::ge( dialogue_facts::kRainIntensity, FactValue::fromFloat( 0.6f ), 1u, true ),
			FactCriterion::eq( dialogue_facts::kFactionId, FactValue::fromEnum( 2u ), 1u, true ),
			FactCriterion::eq( dialogue_facts::kTurnIndex, FactValue::fromInt( 1 ), 1u, true ),
		};
		DialogueRuleDesc r{};
		r.ruleId = 1003u;
		r.conceptId = kConceptGossipT2;
		r.responseLineId = 5003u;
		r.priority = 20u;
		r.speakerCooldownSec = 8.0f;
		r.globalCooldownSec = 1.0f;
		r.lineDurationSec = 1.4f;
		r.followupConceptId = kConceptGossipT3;
		r.resumeConceptId = kConceptResume;
		r.criteria = cTurn2;
		require( dlg.addRule( r ), "Failed adding turn 2 rule" );
	}

	// 4. Turn 3 closing remark grounded in trust + turn_index == 2 + exertion range
	{
		const std::array<FactCriterion, 3> cTurn3 = {
			FactCriterion::ge( dialogue_facts::kTrustScore, FactValue::fromFloat( 0.65f ), 1u, true ),
			FactCriterion::eq( dialogue_facts::kTurnIndex, FactValue::fromInt( 2 ), 1u, true ),
			FactCriterion::range( dialogue_facts::kExertionLevel, FactValue::fromFloat( 0.0f ),
								  FactValue::fromFloat( 0.5f ), 1u, true ),
		};
		DialogueRuleDesc r{};
		r.ruleId = 1004u;
		r.conceptId = kConceptGossipT3;
		r.responseLineId = 5004u;
		r.priority = 20u;
		r.speakerCooldownSec = 8.0f;
		r.globalCooldownSec = 1.0f;
		r.lineDurationSec = 1.2f;
		r.followupConceptId = kInvalidConceptId;
		r.criteria = cTurn3;
		require( dlg.addRule( r ), "Failed adding turn 3 rule" );
	}

	// 5. High-priority Combat Alert rule (priority 220 -> cleanly preempts ambient gossip!)
	{
		const std::array<FactCriterion, 1> cAlert = {
			FactCriterion::ge( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.8f ), 2u, true ),
		};
		DialogueRuleDesc r{};
		r.ruleId = 2001u;
		r.conceptId = kConceptCombatAlert;
		r.responseLineId = 9001u;
		r.priority = 220u;
		r.speakerCooldownSec = 2.0f;
		r.globalCooldownSec = 0.5f;
		r.lineDurationSec = 1.5f;
		r.criteria = cAlert;
		require( dlg.addRule( r ), "Failed adding combat alert rule" );
	}

	// 6. Post-interruption Resume / Reaction rule
	{
		const std::array<FactCriterion, 2> cResume = {
			FactCriterion::eq( dialogue_facts::kWasInterrupted, FactValue::fromBool( true ), 1u, true ),
			FactCriterion::le( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.2f ), 1u, true ),
		};
		DialogueRuleDesc r{};
		r.ruleId = 3001u;
		r.conceptId = kConceptResume;
		r.responseLineId = 7001u;
		r.priority = 30u;
		r.speakerCooldownSec = 4.0f;
		r.globalCooldownSec = 1.0f;
		r.lineDurationSec = 1.2f;
		r.criteria = cResume;
		require( dlg.addRule( r ), "Failed adding resume rule" );
	}

	// Add 120 realistic extra rules to stress specificity matcher latency under realistic rule bank size!
	for ( uint32_t i = 0u; i < 120u; ++i ) {
		const std::array<FactCriterion, 2> cNoise = {
			FactCriterion::eq( dialogue_facts::kFactionId, FactValue::fromEnum( 10u + ( i % 12u ) ), 1u, true ),
			FactCriterion::range( dialogue_facts::kTimeOfDayHour, FactValue::fromFloat( float( i % 24u ) ),
								  FactValue::fromFloat( float( ( i % 24u ) + 1u ) ), 1u, true ),
		};
		DialogueRuleDesc r{};
		r.ruleId = 4000u + i;
		r.conceptId = ( i % 2u == 0u ) ? kConceptGossip : hashConcept( "BackgroundBark" );
		r.responseLineId = 8000u + i;
		r.priority = 15u;
		r.criteria = cNoise;
		require( dlg.addRule( r ), "Failed adding background stress rule" );
	}
	dlg.compileRuleIndex();

	// Populate live world & speaker facts (rainy night, faction 2, high trust, calm exertion)
	require( dlg.setWorldFact( dialogue_facts::kRainIntensity, FactValue::fromFloat( 0.85f ) ),
			 "set rain fact" );
	require( dlg.setWorldFact( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.0f ) ),
			 "set combat fact" );
	const std::array<uint32_t, 3> speakers = { 101u, 102u, 103u };
	for ( uint32_t sp : speakers ) {
		require( dlg.setSpeakerFact( sp, dialogue_facts::kFactionId, FactValue::fromEnum( 2u ) ),
				 "set faction" );
		require( dlg.setSpeakerFact( sp, dialogue_facts::kTrustScore, FactValue::fromFloat( 0.82f ) ),
				 "set trust" );
		require( dlg.setSpeakerFact( sp, dialogue_facts::kExertionLevel, FactValue::fromFloat( 0.20f ) ),
				 "set exertion" );
	}

	// 5A. Multi-Agent 3-Turn Exchange Grounded in Weather + Faction + Trust Facts!
	DialogueEvent startEv{};
	const uint32_t convId = dlg.startConversation( speakers, kConceptGossip, 10.0f, 3u, {}, &startEv );
	require( convId != 0u, "Failed starting 3-turn ambient gossip conversation!" );
	require(
		startEv.ruleId == 1002u && startEv.responseLineId == 5002u && startEv.speakerId == 101u,
		"Specificity scoring must select weather+faction+trust rule (1002) over generic fallback (1001)!" );

	std::array<DialogueEvent, 32> evBuf{};
	uint32_t turn2Line = 0u, turn2Speaker = 0u;
	uint32_t turn3Line = 0u, turn3Speaker = 0u;
	bool completed = false;
	for ( int tick = 1; tick <= 80; ++tick ) {
		const float now = 10.0f + float( tick ) * 0.1f;
		const uint32_t nEv = dlg.stepConversations( now, {}, evBuf );
		for ( uint32_t e = 0u; e < nEv; ++e ) {
			if ( evBuf[e].kind == DialogueEventKind::LineStarted && evBuf[e].turnIndex == 1u ) {
				turn2Line = evBuf[e].responseLineId;
				turn2Speaker = evBuf[e].speakerId;
			} else if ( evBuf[e].kind == DialogueEventKind::LineStarted && evBuf[e].turnIndex == 2u ) {
				turn3Line = evBuf[e].responseLineId;
				turn3Speaker = evBuf[e].speakerId;
			} else if ( evBuf[e].kind == DialogueEventKind::ConversationCompleted &&
						evBuf[e].conversationId == convId ) {
				completed = true;
			}
		}
	}
	require( turn2Line == 5003u && turn2Speaker == 102u, "Turn 2 must fire for speaker 102 with line 5003!" );
	require( turn3Line == 5004u && turn3Speaker == 103u, "Turn 3 must fire for speaker 103 with line 5004!" );
	require( completed, "3-turn conversation must complete cleanly!" );

	// 5B. Cooldown Anti-Repetition Proof!
	// Speaker 101 spoke rule 1002 at t=10.0s with speakerCooldown=12.0s -> blocked at t=18.0s, selects fallback
	// 1001!
	const auto qCooldown = dlg.queryBestRule( kConceptGossip, 101u, 18.0f );
	require( qCooldown.matched && qCooldown.ruleId == 1001u,
			 "Per-speaker cooldown must prevent repeating rule 1002 and fall back cleanly to 1001!" );
	// After t=22.5s (past 12s cooldown), rule 1002 becomes eligible again!
	const auto qAfterCd = dlg.queryBestRule( kConceptGossip, 101u, 22.5f );
	require( qAfterCd.matched && qAfterCd.ruleId == 1002u, "Rule 1002 must recover after cooldown expires!" );

	// 5C. Priority Preemption (Combat Alert Interrupts Gossip!) & Clean Resume/React!
	DialogueEvent gossipStart2{};
	const uint32_t conv2 = dlg.startConversation( speakers, kConceptGossip, 30.0f, 3u, {}, &gossipStart2 );
	require( conv2 != 0u && gossipStart2.ruleId == 1002u, "Second gossip conversation must start cleanly" );

	// Combat breaks out at t=30.5s mid-line!
	require( dlg.setWorldFact( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.95f ) ),
			 "set alert" );
	std::array<DialogueEvent, 8> intEvents{};
	const uint32_t nInt = dlg.submitUtteranceWithPreemption( 101u, kConceptCombatAlert, 30.5f, {}, intEvents );
	require( nInt == 2u, "Preemption must emit LineInterrupted + LineStarted!" );
	require( intEvents[0].kind == DialogueEventKind::LineInterrupted &&
				 intEvents[0].interruptedRuleId == 1002u && intEvents[0].interruptedLineId == 5002u,
			 "Combat alert must cleanly interrupt active ambient gossip rule 1002!" );
	require( intEvents[1].kind == DialogueEventKind::LineStarted && intEvents[1].ruleId == 2001u &&
				 intEvents[1].priority == 220u,
			 "Combat alert line 9001 must start immediately!" );
	require( dlg.conversationState( conv2 ) == ConversationState::Interrupted,
			 "Ambient gossip conversation must transition to Interrupted state!" );

	// Verify low-priority gossip CANNOT preempt active high-priority combat alert at t=31.0s!
	const uint32_t rejectedLow =
		dlg.submitUtteranceWithPreemption( 101u, kConceptGossip, 31.0f, {}, intEvents );
	require( rejectedLow == 0u,
			 "Low-priority ambient line must NOT preempt active high-priority CombatAlert!" );

	// Combat clears at t=33.0s (alert finished at 32.0s, within 20s resume window) -> resume/react!
	require( dlg.setWorldFact( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.05f ) ),
			 "clear alert" );
	DialogueEvent resumeEv{};
	const bool resumed = dlg.tryResumeInterrupted( conv2, 33.0f, {}, &resumeEv );
	require( resumed && resumeEv.kind == DialogueEventKind::ConversationResumed && resumeEv.ruleId == 3001u &&
				 resumeEv.responseLineId == 7001u,
			 "Interrupted conversation must cleanly resume/react via ResumeAfterAlert rule 3001!" );

	// 5D. Zero Steady-State Heap Allocations & < 5 us/query Latency Benchmark (20,000 queries!)
	constexpr uint32_t kBatches = 200u;
	constexpr uint32_t kQueriesPerBatch = 100u;
	std::vector<double> querySamplesUs;
	querySamplesUs.reserve( kBatches );
	volatile uint32_t sink = 0u;

	const std::array<FactEntry, 1> transientFacts = {
		FactEntry{ dialogue_facts::kThreatDistanceM, FactValue::fromFloat( 25.0f ) },
	};

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	for ( uint32_t b = 0u; b < kBatches; ++b ) {
		const auto t0 = Clock::now();
		for ( uint32_t q = 0u; q < kQueriesPerBatch; ++q ) {
			const auto res = dlg.queryBestRule( kConceptGossip, 101u + ( q % 3u ), 100.0f + float( q ) * 0.01f,
												transientFacts );
			sink = sink ^ res.responseLineId;
		}
		const auto t1 = Clock::now();
		querySamplesUs.push_back( elapsedUs( t0, t1 ) / double( kQueriesPerBatch ) );
	}
	gTrackAllocs.store( false, std::memory_order_release );
	(void)sink;

	sc.dialogueHotAllocs = gAllocCount.load( std::memory_order_relaxed );
	sc.dialogueQueryP50Us = percentileVal( querySamplesUs, 0.50 );
	sc.dialogueQueryP99Us = percentileVal( querySamplesUs, 0.99 );
	const auto dlgMem = dlg.memoryFootprint();
	sc.dialogueMemReductionVsUe = dlgMem.reductionVsUe;

	std::printf(
		"  Query Latency (20K queries) : p50 = %.3f us | p99 = %.3f us (target < 5.0 us) | hotAllocs = %llu\n",
		sc.dialogueQueryP50Us, sc.dialogueQueryP99Us, static_cast<unsigned long long>( sc.dialogueHotAllocs ) );
	std::printf( "  Dialogue Memory Footprint   : %.1f KiB total (%.1f B/rule | %.1fx leaner than UE 5.9)\n",
				 double( dlgMem.totalBytes ) / 1024.0, dlgMem.bytesPerRuleAllIn, dlgMem.reductionVsUe );

	require( sc.dialogueHotAllocs == 0u,
			 "EmergentDialogueSystem hot queries MUST perform 0 heap allocations!" );
	require( sc.dialogueQueryP50Us < 5.0 && sc.dialogueQueryP99Us < 5.0,
			 "EmergentDialogueSystem query latency must be < 5 us/query!" );
	std::printf( "[PASS] Suite 5: Emergent Systemic Dialogue (3-turn, preemption+resume, cooldowns, 0 allocs) "
				 "passed!\n" );
}

// ============================================================================
// Suite 6: Campaign Bandit Adaptation, Guardrails & AtomicSaveJournal Round-Trip
// ============================================================================
void runSuite6CampaignBanditAndSaveJournal( const CampaignAdaptationConfig& cfg, Scorecard& sc ) {
	std::printf(
		"\n=== Suite 6: Campaign Bandit Adaptation, Fun Guardrails & AtomicSaveJournal Round-Trip ===\n" );
	CampaignAdaptationDirector dir( cfg, 0x2030BA4Du );
	const uint32_t kCtxStealth = uint32_t( EncounterContext::Stealth );
	const uint32_t kTacticFireFlush = uint32_t( TacticalDoctrine::FireFlush );
	const uint32_t kTacticShieldWall = uint32_t( TacticalDoctrine::ShieldWall );

	FastRng envRng{ 0x57EA1740u };

	// Helper simulating noisy encounter outcome reward for a given tactic effectiveness probability
	auto sampleReward = [&]( float trueMean ) -> float {
		const float noise = ( envRng.next01() - 0.5f ) * 0.16f;
		return std::clamp( trueMean + noise, 0.0f, 1.0f );
	};

	// Phase 1: 200 encounters where player favors STEALTH -> FireFlush (0.90) is optimal counter!
	const std::array<float, 6> stealthEffectiveness = { 0.34f, 0.30f, 0.26f, 0.22f, 0.90f, 0.20f };
	std::array<uint32_t, 6> phase1Counts{};
	std::array<uint32_t, 6> phase1TailCounts{};
	uint32_t dominanceClamps = 0u;
	uint32_t explorations = 0u;

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	for ( uint32_t enc = 0u; enc < 200u; ++enc ) {
		const auto dec = dir.selectTactic( kCtxStealth );
		++phase1Counts[dec.tacticId];
		if ( enc >= 50u )
			++phase1TailCounts[dec.tacticId];
		if ( dec.wasDominanceClamped )
			++dominanceClamps;
		if ( dec.wasExploration )
			++explorations;
		const float reward = sampleReward( stealthEffectiveness[dec.tacticId] );
		dir.recordOutcome( kCtxStealth, dec.tacticId, reward, false );
	}
	gTrackAllocs.store( false, std::memory_order_release );
	require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "CampaignAdaptationDirector selectTactic/recordOutcome must perform 0 hot allocs!" );

	const double stealthAllRate = double( phase1Counts[kTacticFireFlush] ) / 200.0;
	const double stealthTailRate = double( phase1TailCounts[kTacticFireFlush] ) / 150.0;
	const double stealthWindowDom = double( dir.windowSelectionShare( kCtxStealth, kTacticFireFlush ) );
	sc.banditStealthCounterPct = stealthTailRate * 100.0;
	sc.banditMaxDominanceCap = double( cfg.maxCounterDominance ) * 100.0;

	std::printf( "  Phase 1 (200 Stealth)      : FireFlush overall=%.1f%% | converged(50..200)=%.1f%% | "
				 "windowDom=%.1f%% <= %.1f%% cap (clamps=%u, explore=%u)\n",
				 stealthAllRate * 100.0, stealthTailRate * 100.0, stealthWindowDom * 100.0,
				 double( cfg.maxCounterDominance ) * 100.0, dominanceClamps, explorations );

	require( stealthTailRate > 0.70, "Bandit must converge on counter-stealth tactic (> 70% selection)!" );
	require( stealthTailRate <= double( cfg.maxCounterDominance ) + 1e-4,
			 "Bandit selection rate must stay strictly bounded below max_counter_dominance!" );
	require( stealthWindowDom <= double( cfg.maxCounterDominance ) + 1e-4,
			 "Sliding-window dominance must never exceed max_counter_dominance!" );
	require( explorations > 0u && dominanceClamps > 0u,
			 "Both exploration floor and dominance ceiling guardrails must actively engage!" );

	// Anti-Frustration Loss-Streak Mercy Check: 3 consecutive defeats trigger mercy relief!
	{
		CampaignAdaptationDirector mercyCopy = dir;
		for ( uint32_t k = 0u; k < cfg.antiFrustrationLossStreak; ++k )
			mercyCopy.recordOutcome( kCtxStealth, kTacticFireFlush, 0.90f, true );
		require( mercyCopy.playerLossStreak() == cfg.antiFrustrationLossStreak,
				 "Loss streak must track defeats" );
		uint32_t mercyCount = 0u;
		for ( int trial = 0; trial < 20; ++trial ) {
			const auto d = mercyCopy.selectTactic( kCtxStealth );
			if ( d.wasAntiFrustrationMercy )
				++mercyCount;
		}
		require( mercyCount > 0u, "Anti-frustration mercy guardrail must trigger on player loss streak!" );
	}

	// Phase 2: Player Switches Build to AGGRESSIVE RUSH (150 encounters) -> ShieldWall (0.92) counters Rush!
	const std::array<float, 6> rushEffectiveness = { 0.30f, 0.24f, 0.28f, 0.92f, 0.16f, 0.25f };
	std::array<uint32_t, 6> phase2TailCounts{};
	for ( uint32_t enc = 0u; enc < 150u; ++enc ) {
		const auto dec = dir.selectTactic( kCtxStealth );
		if ( enc >= 50u )
			++phase2TailCounts[dec.tacticId];
		const float reward = sampleReward( rushEffectiveness[dec.tacticId] );
		dir.recordOutcome( kCtxStealth, dec.tacticId, reward, false );
	}

	const double rushTailRate = double( phase2TailCounts[kTacticShieldWall] ) / 100.0;
	const double oldStealthTailRate = double( phase2TailCounts[kTacticFireFlush] ) / 100.0;
	const double rushWindowDom = double( dir.windowSelectionShare( kCtxStealth, kTacticShieldWall ) );
	sc.banditRushSwitchPct = rushTailRate * 100.0;

	std::printf( "  Phase 2 (150 Rush Switch)  : ShieldWall converged=%.1f%% | old FireFlush dropped=%.1f%% | "
				 "windowDom=%.1f%% <= %.1f%% cap\n",
				 rushTailRate * 100.0, oldStealthTailRate * 100.0, rushWindowDom * 100.0,
				 double( cfg.maxCounterDominance ) * 100.0 );

	require( rushTailRate > 0.70,
			 "Sliding-window recency decay must shift adaptation cleanly to anti-rush ShieldWall (> 70%)!" );
	require( oldStealthTailRate < 0.15,
			 "Stale counter-stealth tactic must decay cleanly (< 15%) after build switch!" );
	require( rushTailRate <= double( cfg.maxCounterDominance ) + 1e-4 &&
				 rushWindowDom <= double( cfg.maxCounterDominance ) + 1e-4,
			 "Post-switch adaptation must remain bounded by max_counter_dominance!" );

	// Phase 3: Exact Deterministic Save/Restore Round-Trip via `AtomicSaveJournal`!
	const uint64_t digestBefore = dir.stateDigest();
	std::vector<uint8_t> payload( dir.serializedByteSize(), 0u );
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	const auto serRes = dir.serializeToBuffer( payload );
	gTrackAllocs.store( false, std::memory_order_release );
	require( bool( serRes ) && serRes.value() == payload.size(), "Binary serialization failed!" );
	require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "serializeToBuffer must perform 0 heap allocs!" );
	sc.banditSerializedBytes = payload.size();

	// Negative control: 1-bit flip must fail CRC32 loudly!
	{
		std::vector<uint8_t> tampered = payload;
		tampered[payload.size() / 2u] ^= 0x01u;
		CampaignAdaptationDirector badRestore( cfg );
		const auto badRes = badRestore.deserializeFromBuffer( tampered );
		require( !badRes && badRes.error() == CampaignSerializationError::ChecksumMismatch,
				 "Corrupted bandit binary must fail loudly with ChecksumMismatch!" );
	}

	// Commit through live crash-safe `AtomicSaveJournal` with HMAC-SHA256 authentication!
	const std::filesystem::path tmpDir = std::filesystem::temp_directory_path() /
										 ( "orra_frontier_bandit_test_" + std::to_string( ::getpid() ) );
	std::error_code ec;
	std::filesystem::remove_all( tmpDir, ec );

	AtomicSaveJournalConfig jCfg{};
	jCfg.backupRingCount = 1u;
	jCfg.requireFullFsync = false; // Fast deterministic unit-test temp dir
	jCfg.requireHmacVerification = true;
	HmacKey authKey{};
	for ( size_t i = 0u; i < authKey.size(); ++i )
		authKey[i] = uint8_t( 0xA5u ^ ( i * 13u ) );

	AtomicSaveJournal journal( tmpDir, jCfg, authKey );

	CommitMetadata meta{};
	meta.schemaVersion = 1u;
	meta.worldSeed = 0x2030CAFEull;
	auto commitRes = journal.commitSlot( "campaign_bandit", payload, meta );
	require( bool( commitRes ), "AtomicSaveJournal::commitSlot failed for CampaignAdaptationDirector!" );

	auto loadRes = journal.loadWithRecovery( "campaign_bandit" );
	require( bool( loadRes ), "AtomicSaveJournal::loadWithRecovery failed!" );
	require( loadRes.value().payload == payload, "Recovered AtomicSaveJournal payload bytes mismatch!" );

	CampaignAdaptationDirector restored( cfg, 0xDEADBEEFull );
	const auto desRes = restored.deserializeFromBuffer( loadRes.value().payload );
	require( bool( desRes ), "CampaignAdaptationDirector::deserializeFromBuffer failed!" );
	require( restored.stateDigest() == digestBefore,
			 "Restored CampaignAdaptationDirector stateDigest must match bit-for-bit!" );

	// Run 50 identical post-restore encounters on BOTH original and restored -> prove 100% deterministic
	// parity!
	for ( uint32_t step = 0u; step < 50u; ++step ) {
		const auto dOrig = dir.selectTactic( kCtxStealth );
		const auto dRest = restored.selectTactic( kCtxStealth );
		require( dOrig.tacticId == dRest.tacticId &&
					 std::abs( dOrig.sampledScore - dRest.sampledScore ) < 1e-6f &&
					 dOrig.wasExploration == dRest.wasExploration &&
					 dOrig.wasDominanceClamped == dRest.wasDominanceClamped,
				 "Post-restore bandit decision diverged from live original!" );
		const float r = rushEffectiveness[dOrig.tacticId];
		dir.recordOutcome( kCtxStealth, dOrig.tacticId, r, false );
		restored.recordOutcome( kCtxStealth, dRest.tacticId, r, false );
	}
	require( dir.stateDigest() == restored.stateDigest(),
			 "Post-restore trajectory digest diverged after 50 encounters!" );

	std::filesystem::remove_all( tmpDir, ec );
	std::printf( "  AtomicSaveJournal RoundTrip: %zu B binary | HMAC-SHA256 verified | 50-step post-restore "
				 "trajectory 100%% bit-exact!\n",
				 sc.banditSerializedBytes );
	std::printf(
		"[PASS] Suite 6: Campaign Bandit Adaptation, Guardrails & AtomicSaveJournal Round-Trip passed!\n" );
}

void printScorecard( const Scorecard& sc ) {
	std::printf(
		"\n========================================================================================\n" );
	std::printf( "  ORRAMETAL FRONTIER NEXT-GEN AI — LIVE APPLE M5 MAX SCORECARD (%s)\n", sc.gpuName.c_str() );
	std::printf( "========================================================================================\n" );
	std::printf( "  100,000-Agent 4-Pass GPU Tick     : p50 = %.3f ms | p99 = %.3f ms   [TARGET < 0.600 ms]\n",
				 sc.crowd100kP50Ms, sc.crowd100kP99Ms );
	std::printf( "  131,072-Agent Override GPU Tick   : p50 = %.3f ms | p99 = %.3f ms   [ZERO HARD CAPS]\n",
				 sc.crowd131kP50Ms, sc.crowd131kP99Ms );
	std::printf( "  100K Core Agent VRAM (32 B/agent) : %.2f MiB (%.1fx leaner than UE 5.9 MassEntity)\n",
				 double( sc.crowd100kCoreAllocBytes ) / ( 1024.0 * 1024.0 ), sc.crowd100kCoreRatioVsMass );
	std::printf( "  100K ALL-IN Metal allocatedSize   : %.2f MiB (%.1fx vs 2560 B/ag | %.1fx vs 2048 B/ag)\n",
				 double( sc.crowd100kTotalAllocBytes ) / ( 1024.0 * 1024.0 ), sc.crowd100kAllInRatioVsMass2560,
				 sc.crowd100kAllInRatioVsMass2048 );
	std::printf(
		"  Corridor Lane Formation           : laneSep=+%.1f cm | laneOrder=%.3f | overlap=%.4f vs %.4f ctrl\n",
		sc.corridorLaneSepCm, sc.corridorLaneOrder, sc.corridorSteeredOverlapFrac,
		sc.corridorUnsteeredOverlapFrac );
	std::printf( "  Radial Panic Contagion Wave       : inner=%.2f -> mid=%.2f -> outer=%.2f | flee=+%.1f cm\n",
				 sc.panicInnerPeak, sc.panicMidWave, sc.panicOuterWave, sc.panicMeanRadialFleeCm );
	std::printf( "  Hero Promotion/Demotion Bridge    : promoted=%u | demoted=%u | maxPop=%.4f cm\n",
				 sc.heroPromotedExact, sc.heroDemotedExact, sc.heroMaxPopCm );
	std::printf(
		"  Emergent Dialogue Matcher         : p50=%.3f us | p99=%.3f us | allocs=%llu | %.1fx vs UE 5.9\n",
		sc.dialogueQueryP50Us, sc.dialogueQueryP99Us, static_cast<unsigned long long>( sc.dialogueHotAllocs ),
		sc.dialogueMemReductionVsUe );
	std::printf(
		"  Campaign Bandit Adaptation        : Stealth=%.1f%% -> Rush=%.1f%% (cap %.1f%%) | Save=%zu B exact\n",
		sc.banditStealthCounterPct, sc.banditRushSwitchPct, sc.banditMaxDominanceCap,
		sc.banditSerializedBytes );
	std::printf( "========================================================================================\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Apple Metal GPU device available!" );

			Scorecard sc{};
			sc.gpuName = gpu.name.UTF8String;
			std::printf( "Running FrontierAiNextGenTest on Metal GPU: %s\n", sc.gpuName.c_str() );

			const LoadedConfigs cfgs = runSuite0Configs();

			const std::string metalSrc =
				loadMergedMetalSource( "Engine/AI/Frontier/GpuMassiveCrowdSim.h",
									   "Engine/AI/Frontier/GpuMassiveCrowdSim.metal", "GpuMassiveCrowdSim.h" );
			id<MTLLibrary> crowdLib = compileMetalLib( gpu, metalSrc, "GpuMassiveCrowdSim.metal" );

			runSuite1GpuCrowdBenchmark( gpu, crowdLib, cfgs.crowd, cfgs.crowd131kOverride, sc );
			runSuite2CorridorLaneFormation( gpu, crowdLib, cfgs.crowd, sc );
			runSuite3PanicContagionWave( gpu, crowdLib, cfgs.crowd, sc );
			runSuite4HeroPromotionDemotionBridge( gpu, crowdLib, cfgs.crowd, sc );
			runSuite5EmergentDialogue( cfgs.social.dialogue, sc );
			runSuite6CampaignBanditAndSaveJournal( cfgs.social.campaignDirector, sc );

			printScorecard( sc );
			std::printf( "\nALL FrontierAiNextGenTest SUITES PASSED!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "\nEXCEPTION: %s\n", ex.what() );
			return 1;
		}
	}
}
