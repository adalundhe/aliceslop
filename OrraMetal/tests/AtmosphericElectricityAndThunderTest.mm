// Live M5 Max Verification Suite for OrraMetal Frontier Weather Lane 3:
//   Atmospheric Electricity, Lightning & Thunder
//   - OrraMetal/Engine/World/Weather/Frontier/AtmosphericElectricityAndThunder.h
//   - OrraMetal/Engine/World/Weather/Frontier/AtmosphericElectricityAndThunder.hpp
//   - OrraMetal/Engine/World/Weather/Frontier/AtmosphericElectricityAndThunder.metal
//   - OrraMetal/Engine/Config/World/Weather/Frontier/atmospheric_electricity_and_thunder_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/World/Weather/Frontier/AtmosphericElectricityAndThunder.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <sstream>
#include <string>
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

using namespace engine::core;
using namespace engine::world::weather;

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

[[nodiscard]] std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	if ( !f.good() ) {
		throw std::runtime_error( "Failed to read file: " + path.string() );
	}
	return std::string( ( std::istreambuf_iterator<char>( f ) ), std::istreambuf_iterator<char>() );
}

[[nodiscard]] std::string replaceFirst( std::string text, std::string_view from, std::string_view to ) {
	const size_t pos = text.find( from );
	CHECK( pos != std::string::npos );
	if ( pos != std::string::npos ) {
		text.replace( pos, from.size(), to );
	}
	return text;
}

[[nodiscard]] std::string loadMergedMetalSource( const std::filesystem::path& headerPath,
												 const std::filesystem::path& metalPath,
												 std::string_view stripInclude ) {
	auto readLines = []( const std::filesystem::path& p, std::string_view stripInc ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "Missing shader/header file: " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			if ( !stripInc.empty() && line.find( stripInc ) != std::string::npos ) {
				continue;
			}
			out += line;
			out += '\n';
		}
		return out;
	};
	return readLines( headerPath, {} ) + "\n" + readLines( metalPath, stripInclude );
}

[[nodiscard]] float relDiff( float a, float b ) noexcept {
	const float denom = std::max( 1.0f, std::max( std::fabs( a ), std::fabs( b ) ) );
	return std::fabs( a - b ) / denom;
}

// ============================================================================
// SUITE 0: Exact ABI static_asserts, Mirrored JSON Config, Upward Overrides,
//          6 Negative Controls, Zero-Cost Disabled Path, VRAM Budget Audit
// ============================================================================
void suite0AbiConfigOverridesAndDisabled( AtmosphericElectricityConfig& outBaseCfg ) {
	// Exact ABI static_asserts on all shared GPU POD structs.
	static_assert( sizeof( LightningConductorTarget ) == 32u );
	static_assert( sizeof( LightningSegmentGpu ) == 48u );
	static_assert( sizeof( LightningBoltSummary ) == 96u );
	static_assert( sizeof( CoronaPreStrikeEvent ) == 32u );
	static_assert( sizeof( ThunderAcousticWave ) == 64u );
	static_assert( sizeof( ThunderListenerSample ) == 32u );
	static_assert( sizeof( LightningStrikeCouplingPacket ) == 80u );
	static_assert( sizeof( ElectricFieldUniforms ) == 128u );
	static_assert( sizeof( ElectricFieldGridSample ) == 16u );
	static_assert( sizeof( LightningSegmentRadianceGpu ) == 32u );
	static_assert( sizeof( ThunderListenerQueryGpu ) == 16u );
	static_assert( sizeof( LightningEvalParams ) == 64u );

	const auto root = engine::core::detail::discoverConfigRoot( {} );
	const auto engCfgPath = root / "Engine" / "Config" / "World" / "Weather" / "Frontier" /
							"atmospheric_electricity_and_thunder_config.json";

	const std::string engBytes = readTextFile( engCfgPath );
	CHECK( !engBytes.empty() );

	ConfigRegistry reg( root );
	auto rEng = AtmosphericElectricityConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( rEng ) );
	if ( !rEng ) {
		std::cerr << "[FAIL] Engine config load error: " << rEng.error().format() << "\n";
		return;
	}
	outBaseCfg = *rEng.value();
	CHECK( outBaseCfg.isValid() );
	CHECK( outBaseCfg.enabled );
	CHECK( outBaseCfg.budgets.chargeGridDimX == 32u );
	CHECK( outBaseCfg.budgets.chargeGridDimY == 32u );
	CHECK( outBaseCfg.budgets.chargeGridDimZ == 16u );
	CHECK( outBaseCfg.budgets.maxActiveBolts == 32u );
	CHECK( outBaseCfg.budgets.maxTotalSegments == 4096u );
	CHECK( outBaseCfg.budgets.maxAcousticEchoes == 4u );

	// Default VRAM budget audit: strictly < 6 MiB!
	const uint64_t defaultVramBytes = outBaseCfg.estimateGpuVramBytes();
	CHECK( defaultVramBytes > 0ull );
	CHECK( defaultVramBytes < 6ull * 1024ull * 1024ull );
	CHECK( defaultVramBytes <= uint64_t( outBaseCfg.budgets.maxVramBudgetBytes ) );

	// Upward override proof: raise grid dims, bolts, segments, conductors, and echoes via ConfigRegistry!
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson(
			"World/Weather/Frontier/AtmosphericElectricityAndThunder",
			R"({
				"budgets": {
					"charge_grid_dim_x": 48,
					"charge_grid_dim_y": 48,
					"charge_grid_dim_z": 24,
					"max_conductors": 512,
					"max_active_bolts": 64,
					"max_total_segments": 8192,
					"max_acoustic_echoes": 8
				}
			})" );
		auto ovRes = AtmosphericElectricityConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			const auto& ov = *ovRes.value();
			CHECK( ov.budgets.chargeGridDimX == 48u );
			CHECK( ov.budgets.chargeGridDimY == 48u );
			CHECK( ov.budgets.chargeGridDimZ == 24u );
			CHECK( ov.budgets.maxConductors == 512u );
			CHECK( ov.budgets.maxActiveBolts == 64u );
			CHECK( ov.budgets.maxTotalSegments == 8192u );
			CHECK( ov.budgets.maxAcousticEchoes == 8u );
			CHECK( ov.estimateGpuVramBytes() < 6ull * 1024ull * 1024ull );

			AtmosphericElectricityEngine ovEng( ov );
			CHECK( ovEng.buildUniforms().gridDimX == 48u );
		}
	}

	// 6 Strict Negative Controls (all MUST fail loudly with typed ConfigErrorCode).
	{
		// Neg 1: Unknown key rejected.
		const std::string badUnknown =
			replaceFirst( engBytes, "\"deterministic_seed\": 1337007,",
						  "\"deterministic_seed\": 1337007, \"unknown_policy_key\": 99," );
		auto doc1 = parseConfigJson( badUnknown, "neg1_unknown.json" );
		CHECK( static_cast<bool>( doc1 ) );
		auto res1 = AtmosphericElectricityConfig::fromConfig( doc1.value().asObject(), "neg1_unknown.json" );
		CHECK( !res1 && res1.error().code == ConfigErrorCode::UnknownKey );

		// Neg 2: Wrong schema_version rejected.
		const std::string badVer = replaceFirst( engBytes, "\"schema_version\": 1", "\"schema_version\": 2" );
		auto doc2 = parseConfigJson( badVer, "neg2_schema.json" );
		CHECK( static_cast<bool>( doc2 ) );
		auto res2 = AtmosphericElectricityConfig::fromConfig( doc2.value().asObject(), "neg2_schema.json" );
		CHECK( !res2 && res2.error().code == ConfigErrorCode::SchemaVersionMismatch );

		// Neg 3: NPW Lichtenberg exponent eta outside [1, 4] rejected.
		const std::string badEta =
			replaceFirst( engBytes, "\"dielectric_breakdown_eta\": 2.2", "\"dielectric_breakdown_eta\": 6.5" );
		auto doc3 = parseConfigJson( badEta, "neg3_eta.json" );
		CHECK( static_cast<bool>( doc3 ) );
		auto res3 = AtmosphericElectricityConfig::fromConfig( doc3.value().asObject(), "neg3_eta.json" );
		CHECK( !res3 && res3.error().code == ConfigErrorCode::RangeViolation );

		// Neg 4: Cross-field threshold violation (corona >= runaway breakdown).
		const std::string badCorona = replaceFirst( engBytes, "\"corona_threshold_kv_per_m\": 30.0",
													"\"corona_threshold_kv_per_m\": 400.0" );
		auto doc4 = parseConfigJson( badCorona, "neg4_corona.json" );
		CHECK( static_cast<bool>( doc4 ) );
		auto res4 = AtmosphericElectricityConfig::fromConfig( doc4.value().asObject(), "neg4_corona.json" );
		CHECK( !res4 && res4.error().code == ConfigErrorCode::RangeViolation );

		// Neg 5: Zero bolt pool budget rejected.
		const std::string badZero =
			replaceFirst( engBytes, "\"max_active_bolts\": 32", "\"max_active_bolts\": 0" );
		auto doc5 = parseConfigJson( badZero, "neg5_zero_bolts.json" );
		CHECK( static_cast<bool>( doc5 ) );
		auto res5 = AtmosphericElectricityConfig::fromConfig( doc5.value().asObject(), "neg5_zero_bolts.json" );
		CHECK( !res5 && res5.error().code == ConfigErrorCode::RangeViolation );

		// Neg 6: Bruce-Golde alpha >= beta rejected.
		const std::string badBg = replaceFirst( engBytes, "\"bruce_golde_alpha_per_s\": 65.0",
												"\"bruce_golde_alpha_per_s\": 1200.0" );
		auto doc6 = parseConfigJson( badBg, "neg6_bruce_golde.json" );
		CHECK( static_cast<bool>( doc6 ) );
		auto res6 = AtmosphericElectricityConfig::fromConfig( doc6.value().asObject(), "neg6_bruce_golde.json" );
		CHECK( !res6 && res6.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-cost disabled path proof: 0 allocations, 0 VRAM, 0 active simulation outputs.
	{
		AtmosphericElectricityConfig disCfg = outBaseCfg;
		disCfg.enabled = false;
		CHECK( disCfg.estimateGpuVramBytes() == 0ull );

		AtmosphericElectricityEngine disEng;
		uint64_t disAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			disEng.init( disCfg );
			const uint32_t cid =
				disEng.registerConductor( makeLightningConductor( 0.0f, 0.0f, 0.0f, 30.0f, 10.0f, 5.0f ) );
			disEng.step( 0.05f );
			const uint32_t bid =
				disEng.triggerStrike( kBoltCloudToGroundNeg, 0.0f, 0.0f, 4000.0f, 0.0f, 0.0f, 0.0f );
			const ThunderListenerSample th = disEng.sampleThunderAtListener( 100.0f, 0.0f, 1.7f, 0.5f );
			disAllocs = probe.allocations();
			if ( cid != kAeInvalidConductorIndex || bid != kAeInvalidBoltId || th.activeWaveCount != 0u ||
				 th.perceivedSplDb != 0.0f ) {
				disAllocs += 1000ull;
			}
		}
		CHECK( !disEng.isEnabled() );
		CHECK( disEng.activeBolts().empty() );
		CHECK( disEng.activeSegments().empty() );
		CHECK( disEng.acousticWaves().empty() );
		CHECK( disAllocs == 0ull );
	}

	std::printf( "[PASS] Suite 0: ABI exact, Engine JSON strict load, upward overrides + 6 negative controls, "
				 "disabled zero-alloc, est VRAM = %.2f KiB (< 6 MiB)\n",
				 double( defaultVramBytes ) / 1024.0 );
}

// ============================================================================
// SUITE 1: Electrostatics, Image-Charge Ground & Corona Pre-Strike Warning
// ============================================================================
void suite1ElectrostaticsAndCoronaPreStrike( const AtmosphericElectricityConfig& baseCfg ) {
	AtmosphericElectricityEngine eng( baseCfg );
	eng.setStormCenter( 0.0f, 0.0f );
	eng.setAtmosphere( 288.15f, kAeStdAtmPa, 0.85f );

	// Image-charge ground plane boundary proof: Phi(z == 0) == 0, tangential E == 0 on ground, E_z > 0 under -Q.
	const ElectricFieldUniforms u0 = eng.buildUniforms();
	const ElectricFieldGridSample gndSample =
		evalTripoleAmbientFieldAt( u0, baseCfg.worldBounds.groundPlaneZM, 250.0f, -150.0f, 0.0f );
	CHECK_NEAR( gndSample.potentialMV, 0.0f, 1.0e-5f );
	CHECK_NEAR( gndSample.fieldXKvPerM, 0.0f, 1.0e-5f );
	CHECK_NEAR( gndSample.fieldYKvPerM, 0.0f, 1.0e-5f );
	CHECK( gndSample.fieldZKvPerM > 5.0f );

	// Register 3 targets beneath storm core: bare ground < wet tree < tall metal spire.
	const uint32_t groundIdx = eng.registerConductor(
		makeLightningConductor( 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 500.0f, kConductorFlagActive ) );
	const uint32_t treeIdx = eng.registerConductor( makeLightningConductor(
		25.0f, 0.0f, 0.0f, 14.0f, 3.2f, 120.0f,
		kConductorFlagActive | kConductorFlagWetSurface | kConductorFlagGrounded ) );
	const uint32_t spireIdx = eng.registerConductor( makeLightningConductor(
		-25.0f, 0.0f, 0.0f, 35.0f, 10.0f, 4.0f,
		kConductorFlagActive | kConductorFlagMetallic | kConductorFlagGrounded ) );
	CHECK( groundIdx != kAeInvalidConductorIndex );
	CHECK( treeIdx != kAeInvalidConductorIndex );
	CHECK( spireIdx != kAeInvalidConductorIndex );

	// Start with modest cloud charge below corona threshold and ramp naturally via step().
	eng.setStormCharges( 0.8f, -0.8f, 0.08f );

	const float eGround0 = eng.evalConductorTipField( groundIdx );
	const float eTree0 = eng.evalConductorTipField( treeIdx );
	const float eSpire0 = eng.evalConductorTipField( spireIdx );
	CHECK( eSpire0 > eTree0 * 5.0f );
	CHECK( eTree0 > eGround0 * 2.0f );
	CHECK( eGround0 > 0.0f );

	bool sawCoronaBeforeStrike = false;
	float coronaFirstTime = -1.0f;
	float coronaFirstHumHz = 0.0f;
	float coronaPeakHumHz = 0.0f;
	float coronaMinTimeToBd = 1.0e9f;
	bool sawStrike = false;
	float strikeTime = -1.0f;
	uint32_t struckConductor = kAeInvalidConductorIndex;
	float chargeBeforeStrike = 0.0f;
	float chargeAfterStrike = 0.0f;

	for ( uint32_t step = 0u; step < 300u; ++step ) {
		const float preNegQ = std::fabs( eng.mainNegChargeC() );
		eng.step( 0.05f );

		if ( !sawStrike && !eng.coronaEvents().empty() ) {
			for ( const auto& ev : eng.coronaEvents() ) {
				if ( ev.conductorIndex == spireIdx ) {
					if ( !sawCoronaBeforeStrike ) {
						sawCoronaBeforeStrike = true;
						coronaFirstTime = eng.timeSec();
						coronaFirstHumHz = ev.humFrequencyHz;
					}
					coronaPeakHumHz = std::max( coronaPeakHumHz, ev.humFrequencyHz );
					coronaMinTimeToBd = std::min( coronaMinTimeToBd, ev.timeToBreakdownSec );
					CHECK( ev.violetGlowIntensity01 > 0.0f && ev.violetGlowIntensity01 <= 1.0f );
					CHECK( ev.localFieldKvPerM >= baseCfg.breakdown.coronaThresholdKvPerM );
					CHECK( ev.timeToBreakdownSec >= baseCfg.breakdown.coronaWarningMinSec &&
						   ev.timeToBreakdownSec <= baseCfg.breakdown.coronaWarningMaxSec );
				}
			}
		}

		if ( !eng.activeBolts().empty() ) {
			sawStrike = true;
			strikeTime = eng.timeSec();
			struckConductor = eng.activeBolts()[0].targetConductorIndex;
			chargeBeforeStrike = preNegQ;
			chargeAfterStrike = std::fabs( eng.mainNegChargeC() );
			break;
		}
	}

	CHECK( sawCoronaBeforeStrike );
	CHECK( sawStrike );
	CHECK( coronaFirstTime > 0.0f && strikeTime > coronaFirstTime + 0.5f );
	CHECK( coronaPeakHumHz > coronaFirstHumHz + 200.0f );
	CHECK( coronaMinTimeToBd <= 1.0f );
	CHECK( struckConductor == spireIdx ); // Tall metallic spire attracts breakdown strike!
	CHECK( chargeAfterStrike < chargeBeforeStrike * 0.5f );

	std::printf( "[PASS] Suite 1: Electrostatics + St. Elmo's corona warning at t=%.2fs (hum %.0f->%.0f Hz) "
				 "preceded spire strike at t=%.2fs (spire E0=%.2f > tree %.2f > ground %.2f kV/m)\n",
				 coronaFirstTime, coronaFirstHumHz, coronaPeakHumHz, strikeTime, eSpire0, eTree0, eGround0 );
}

// ============================================================================
// SUITE 2: Lichtenberg Dielectric Breakdown & Bruce-Golde Multi-Stroke Proof
// ============================================================================
void suite2LichtenbergBreakdownAndBruceGolde( const AtmosphericElectricityConfig& baseCfg ) {
	AtmosphericElectricityEngine engA( baseCfg );
	AtmosphericElectricityEngine engB( baseCfg );

	const float ox = 40.0f, oy = -20.0f, oz = 3600.0f;
	const float sx = 0.0f, sy = 0.0f, sz = 0.0f;

	const uint32_t negIdA =
		engA.triggerStrike( kBoltCloudToGroundNeg, ox, oy, oz, sx, sy, sz, kAeInvalidConductorIndex, 30.0f, 4u );
	const uint32_t negIdB =
		engB.triggerStrike( kBoltCloudToGroundNeg, ox, oy, oz, sx, sy, sz, kAeInvalidConductorIndex, 30.0f, 4u );
	CHECK( negIdA != kAeInvalidBoltId );
	CHECK( negIdA == negIdB );
	CHECK( engA.activeBolts().size() == 1u );
	CHECK( engA.activeSegments().size() == engB.activeSegments().size() );

	// Verify bitwise determinism across identical seeds.
	const auto segsA = engA.activeSegments();
	const auto segsB = engB.activeSegments();
	for ( size_t i = 0u; i < segsA.size(); ++i ) {
		CHECK( segsA[i].startX == segsB[i].startX );
		CHECK( segsA[i].startY == segsB[i].startY );
		CHECK( segsA[i].startZ == segsB[i].startZ );
		CHECK( segsA[i].endX == segsB[i].endX );
		CHECK( segsA[i].endY == segsB[i].endY );
		CHECK( segsA[i].endZ == segsB[i].endZ );
		CHECK( segsA[i].branchGeneration == segsB[i].branchGeneration );
	}

	// Verify main trunk continuity from origin -> strikePos & existence of forked leader branches.
	uint32_t trunkCount = 0u;
	uint32_t branchCount = 0u;
	uint32_t maxGenSeen = 0u;
	float prevEndX = ox, prevEndY = oy, prevEndZ = oz;
	bool attachedEnd = false;

	for ( const auto& seg : segsA ) {
		CHECK( std::isfinite( seg.startX ) && std::isfinite( seg.startY ) && std::isfinite( seg.startZ ) );
		CHECK( std::isfinite( seg.endX ) && std::isfinite( seg.endY ) && std::isfinite( seg.endZ ) );
		CHECK( std::isfinite( seg.channelRadiusM ) && seg.channelRadiusM > 0.0f );
		CHECK( std::isfinite( seg.peakCurrentKA ) && seg.peakCurrentKA > 0.0f );
		CHECK( std::isfinite( seg.opticalTempFactor ) && seg.opticalTempFactor > 0.0f );

		maxGenSeen = std::max( maxGenSeen, seg.branchGeneration );
		if ( seg.branchGeneration == 0u ) {
			CHECK_NEAR( seg.startX, prevEndX, 1.0e-3f );
			CHECK_NEAR( seg.startY, prevEndY, 1.0e-3f );
			CHECK_NEAR( seg.startZ, prevEndZ, 1.0e-3f );
			prevEndX = seg.endX;
			prevEndY = seg.endY;
			prevEndZ = seg.endZ;
			++trunkCount;
			if ( ( seg.flags & kSegmentFlagGroundAttachment ) != 0u ) {
				attachedEnd = true;
			}
		} else {
			++branchCount;
		}
	}
	CHECK( trunkCount >= 4u );
	CHECK( branchCount >= 1u );
	CHECK( maxGenSeen >= 1u && maxGenSeen <= baseCfg.breakdown.maxBranchDepth );
	CHECK( attachedEnd );
	CHECK_NEAR( prevEndX, sx, 1.0e-3f );
	CHECK_NEAR( prevEndY, sy, 1.0e-3f );
	CHECK_NEAR( prevEndZ, sz, 1.0e-3f );

	const LightningBoltSummary negBolt = engA.activeBolts()[0];
	const float straightDist = std::sqrt( ( sx - ox ) * ( sx - ox ) + ( sy - oy ) * ( sy - oy ) +
										  ( sz - oz ) * ( sz - oz ) );
	CHECK( negBolt.channelLengthM >= straightDist - 1.0e-2f );

	// Trigger +CG superbolt (200 kA) and verify it strictly exceeds -CG in current, blast energy, EMP & luminance.
	const uint32_t posId = engA.triggerStrike( kBoltCloudToGroundPos, 100.0f, 50.0f, 7500.0f, 100.0f, 50.0f,
											   0.0f, kAeInvalidConductorIndex, 200.0f, 2u );
	CHECK( posId != kAeInvalidBoltId );
	CHECK( engA.activeBolts().size() == 2u );
	const LightningBoltSummary posBolt = engA.activeBolts()[1];
	CHECK( posBolt.peakCurrentKA > negBolt.peakCurrentKA * 5.0f );
	CHECK( posBolt.blastEnergyJ > negBolt.blastEnergyJ * 10.0f );
	CHECK( posBolt.empPeakVPerM > negBolt.empPeakVPerM * 5.0f );
	CHECK( posBolt.luminousIntensityCd > negBolt.luminousIntensityCd * 5.0f );

	// Bruce-Golde 4-stroke return-stroke flicker proof: sweep 0..250 ms at 1 ms resolution and count distinct peaks!
	std::vector<float> envCurve;
	envCurve.reserve( 260u );
	for ( uint32_t ms = 0u; ms <= 250u; ++ms ) {
		const float t = float( ms ) * 0.001f;
		const float e = evalMultiStrokeEnvelope01( t, 4u, baseCfg.returnStroke.interStrokeDelaySec,
												   baseCfg.returnStroke.bruceGoldeAlphaPerS,
												   baseCfg.returnStroke.bruceGoldeBetaPerS,
												   baseCfg.returnStroke.restrikeAmplitudeDecay );
		CHECK( std::isfinite( e ) && e >= 0.0f && e <= 1.0f );
		envCurve.push_back( e );
	}
	uint32_t peakCount = 0u;
	uint32_t valleyCount = 0u;
	for ( size_t i = 1u; i + 1u < envCurve.size(); ++i ) {
		if ( envCurve[i] > envCurve[i - 1u] && envCurve[i] >= envCurve[i + 1u] && envCurve[i] > 0.25f ) {
			++peakCount;
		}
		if ( envCurve[i] < envCurve[i - 1u] && envCurve[i] <= envCurve[i + 1u] && envCurve[i] < 0.12f &&
			 i > 10u && i < 180u ) {
			++valleyCount;
		}
	}
	CHECK( peakCount == 4u );
	CHECK( valleyCount >= 3u );

	// Regression: ensureSegmentHeadroom evicts unconditionally when maxTotalSegments < maxActiveBolts * maxSegmentsPerBolt.
	{
		AtmosphericElectricityConfig tightCfg = baseCfg;
		tightCfg.budgets.maxActiveBolts = 16u;
		tightCfg.budgets.maxSegmentsPerBolt = 64u;
		tightCfg.budgets.maxTotalSegments = 128u;
		AtmosphericElectricityEngine tightEng( tightCfg );
		for ( uint32_t k = 0u; k < 8u; ++k ) {
			const uint32_t id = tightEng.triggerStrike(
				kBoltCloudToGroundNeg, float( k ) * 25.0f, 0.0f, 3600.0f, float( k ) * 25.0f, 0.0f, 0.0f,
				kAeInvalidConductorIndex, 30.0f, 2u );
			CHECK( id != kAeInvalidBoltId );
			CHECK( tightEng.activeSegments().size() <= tightCfg.budgets.maxTotalSegments );
			CHECK( tightEng.activeBolts().size() >= 1u );
			CHECK( tightEng.activeBolts().size() <= tightCfg.budgets.maxActiveBolts );
		}
		// Creation-frame radiance alignment: evalSegmentRadiance at t == startTimeSec matches cloud flash (1.0).
		std::vector<LightningSegmentRadianceGpu> radNow( tightEng.activeSegments().size() );
		tightEng.evaluateChannelRadianceCpu( tightEng.timeSec(), radNow );
		uint32_t litTrunkNow = 0u;
		for ( size_t i = 0u; i < tightEng.activeSegments().size(); ++i ) {
			if ( tightEng.activeSegments()[i].branchGeneration == 0u ) {
				CHECK_NEAR( radNow[i].currentEnvelope01, 1.0f, 1.0e-5f );
				CHECK( radNow[i].radianceB > 1000.0f );
				++litTrunkNow;
			}
		}
		CHECK( litTrunkNow >= 4u );
	}

	std::printf( "[PASS] Suite 2: NPW Lichtenberg trunk=%u segs + %u forked branch segs (deterministic), "
				 "+CG superbolt %.0f kA > -CG %.0f kA, Bruce-Golde 4-stroke flicker=%u peaks / %u valleys\n",
				 trunkCount, branchCount, posBolt.peakCurrentKA, negBolt.peakCurrentKA, peakCount,
				 valleyCount );
}

// ============================================================================
// SUITE 3: Multi-System Strike Fan-Out Proof (`LightningStrikeCouplingPacket`)
// ============================================================================
void suite3MultiSystemStrikeFanOut( const AtmosphericElectricityConfig& baseCfg ) {
	AtmosphericElectricityEngine eng( baseCfg );
	const uint32_t spireIdx = eng.registerConductor( makeLightningConductor(
		0.0f, 0.0f, 0.0f, 30.0f, 10.0f, 5.0f,
		kConductorFlagActive | kConductorFlagMetallic | kConductorFlagGrounded ) );

	(void)eng.triggerStrike( kBoltCloudToGroundNeg, 0.0f, 0.0f, 4000.0f, 0.0f, 0.0f, 30.0f, spireIdx, 30.0f,
							 3u );
	(void)eng.triggerStrike( kBoltCloudToGroundPos, 50.0f, 0.0f, 8000.0f, 50.0f, 0.0f, 0.0f,
							 kAeInvalidConductorIndex, 200.0f, 1u );
	(void)eng.triggerStrike( kBoltDryLightning, 120.0f, 0.0f, 4500.0f, 120.0f, 0.0f, 0.0f,
							 kAeInvalidConductorIndex, 30.0f, 2u );
	(void)eng.triggerStrike( kBoltIntraCloud, 0.0f, 0.0f, 4500.0f, 1500.0f, 0.0f, 7500.0f,
							 kAeInvalidConductorIndex, 22.0f, 2u );

	const auto pkts = eng.couplingPackets();
	CHECK( pkts.size() == 4u );
	const auto& pktNeg = pkts[0];
	const auto& pktPos = pkts[1];
	const auto& pktDry = pkts[2];
	const auto& pktIc = pkts[3];

	// 1. LightStudio HDR plasma luminance & blue-white 12,000-25,000 K blackbody CCT.
	CHECK( pktNeg.plasmaColorTempK >= 12000.0f && pktNeg.plasmaColorTempK <= 25000.0f );
	CHECK( pktPos.plasmaColorTempK >= 12000.0f && pktPos.plasmaColorTempK <= 25000.0f );
	CHECK( pktPos.plasmaColorTempK > pktNeg.plasmaColorTempK );
	CHECK( pktPos.hdrLuminanceCd > pktNeg.hdrLuminanceCd * 5.0f );

	const auto illum = toSpectralIlluminantSample( pktNeg, 200.0f, 0.0f, 1.7f );
	CHECK( illum.intensityLux > 0.0f && std::isfinite( illum.intensityLux ) );
	CHECK( ( illum.flags & engine::core::fields::kIlluminantFlagHasUvComponent ) != 0u );
	CHECK_NEAR( illum.cctKelvin, pktNeg.plasmaColorTempK, 1.0e-3f );

	// 2. NubisClouds internal cloud volumetric flash coupling.
	const auto nubisNeg = toNubisLightningBolt( pktNeg );
	const auto nubisPos = toNubisLightningBolt( pktPos );
	CHECK( nubisNeg.posRadiusM.w > 800.0f );
	CHECK( nubisPos.posRadiusM.w > nubisNeg.posRadiusM.w );
	CHECK( nubisNeg.colorIntensity.z > nubisNeg.colorIntensity.x ); // Blue-white ionized tint (B > R)
	CHECK( nubisNeg.colorIntensity.w > 0.9f );

	// 3. CompressibleBlastField / PhysicalFieldBus cylindrical shockwave impulse.
	CHECK( pktNeg.shockwaveOverpressure10mPa > 500.0f );
	CHECK( pktPos.shockwaveOverpressure10mPa > pktNeg.shockwaveOverpressure10mPa * 2.0f );
	const auto impNear = toPressureImpulseEvent( pktPos, 65.0f, 0.0f, 1.5f );
	const auto impFar = toPressureImpulseEvent( pktPos, 150.0f, 0.0f, 1.5f );
	const auto impIcUnder = toPressureImpulseEvent( pktIc, 1500.0f, 0.0f, 1.5f );
	CHECK( engine::core::fields::unpackPressureSourceKind( impNear.sourceAndFlags ) ==
		   engine::core::fields::kPressureSourceBlastShock );
	CHECK( impNear.overpressurePa > impFar.overpressurePa * 4.0f );
	// Intra-cloud strike at 7500 m altitude must use 3D distance, not ground-level horizontal projection!
	CHECK( impIcUnder.overpressurePa < 5.0f );
	CHECK( impIcUnder.overpressurePa < impNear.overpressurePa * 0.01f );

	// 4. CosseratCablesAndEM radiated EMP peak decaying strictly 1/r with distance + induced surge current.
	const float emp100 = evalEmpFieldAtDistanceVPerM( pktNeg, 100.0f );
	const float emp400 = evalEmpFieldAtDistanceVPerM( pktNeg, 400.0f );
	CHECK( emp100 > 5000.0f );
	CHECK_NEAR( emp100 / emp400, 4.0f, 1.0e-4f );
	CHECK( evalEmpFieldAtDistanceVPerM( pktPos, 100.0f ) > emp100 * 5.0f );
	CHECK( pktNeg.inducedSurgeCurrentA > 10000.0f ); // Direct conductor hit surge!

	// 5. WeatheringField / ThermomechanicalPhase thermal ignition heat flux & char/fulgurite radius.
	CHECK( pktNeg.ignitionHeatFluxWm2 > 1.0e5f );
	CHECK( pktNeg.charRadiusM > 0.2f );
	CHECK( pktNeg.peakSurfaceTempK > 1200.0f );
	CHECK( pktDry.ignitionHeatFluxWm2 > pktNeg.ignitionHeatFluxWm2 * 2.0f ); // Dry lightning ignition boost!
	CHECK( pktIc.ignitionHeatFluxWm2 == 0.0f );                              // Intra-cloud does not char ground
	CHECK( pktIc.charRadiusM == 0.0f );

	std::printf( "[PASS] Suite 3: Coupling fan-out verified (CCT=%.0f/%.0f K, shock10m=%.0f/%.0f Pa, "
				 "EMP@100m=%.0f V/m [1/r ratio=%.3f], dry heatFlux=%.2e W/m^2)\n",
				 pktNeg.plasmaColorTempK, pktPos.plasmaColorTempK, pktNeg.shockwaveOverpressure10mPa,
				 pktPos.shockwaveOverpressure10mPa, emp100, emp100 / emp400, pktDry.ignitionHeatFluxWm2 );
}

// ============================================================================
// SUITE 4: Distance-Delayed Acoustic Thunder, N-Wave Dispersion & Echoes
// ============================================================================
void suite4AcousticThunderAndDispersion( const AtmosphericElectricityConfig& baseCfg ) {
	const float cSound = evalSpeedOfSoundMps( baseCfg.thunder.ambientTempK );
	CHECK_NEAR( cSound, 340.285f, 0.1f );

	AtmosphericElectricityEngine eng( baseCfg );
	eng.setAtmosphere( baseCfg.thunder.ambientTempK, baseCfg.thunder.ambientPressurePa,
					   baseCfg.thunder.relativeHumidity01 );

	// Vertical -CG bolt at origin (0, 0, 0 -> 0, 0, 4200) at t = 0.
	(void)eng.triggerStrike( kBoltCloudToGroundNeg, 0.0f, 0.0f, 4200.0f, 0.0f, 0.0f, 0.0f,
							 kAeInvalidConductorIndex, 35.0f, 3u );
	CHECK( eng.acousticWaves().size() >= 10u );

	// Exact minimum segment distance from near (100 m) and far (1,700 m) listeners for exact d / c(T) proof.
	float minWaveDistNear = 1.0e30f;
	float minWaveDistFar = 1.0e30f;
	for ( const auto& w : eng.acousticWaves() ) {
		const float dn = std::sqrt( ( w.sourceX - 100.0f ) * ( w.sourceX - 100.0f ) +
									w.sourceY * w.sourceY + ( w.sourceZ - 1.7f ) * ( w.sourceZ - 1.7f ) );
		const float df = std::sqrt( ( w.sourceX - 1700.0f ) * ( w.sourceX - 1700.0f ) +
									w.sourceY * w.sourceY + ( w.sourceZ - 1.7f ) * ( w.sourceZ - 1.7f ) );
		minWaveDistNear = std::min( minWaveDistNear, dn );
		minWaveDistFar = std::min( minWaveDistFar, df );
	}

	// Near listener at 100 m (expected arrival ~ 100 / 340.285 = 0.294 s).
	const ThunderListenerSample nearEarly = eng.sampleThunderAtListener( 100.0f, 0.0f, 1.7f, 0.10f );
	CHECK( nearEarly.activeWaveCount == 0u );
	CHECK( nearEarly.perceivedSplDb == 0.0f );
	CHECK( nearEarly.instantaneousPressurePa == 0.0f );

	float nearFirstArrival = -1.0f;
	float nearPeakCrack = 0.0f;
	float nearPeakRumble = 0.0f;
	float nearPeakSpl = 0.0f;
	float nearArrivalAzimuth = 0.0f;
	for ( int i = 0; i <= 200; ++i ) {
		const float t = 0.20f + float( i ) * 0.01f;
		const ThunderListenerSample s = eng.sampleThunderAtListener( 100.0f, 0.0f, 1.7f, t );
		if ( s.activeWaveCount > 0u && nearFirstArrival < 0.0f ) {
			nearFirstArrival = t;
			nearArrivalAzimuth = s.arrivalAzimuthRad;
		}
		nearPeakCrack = std::max( nearPeakCrack, s.crackHfEnvelope01 );
		nearPeakRumble = std::max( nearPeakRumble, s.rumbleLfEnvelope01 );
		nearPeakSpl = std::max( nearPeakSpl, s.perceivedSplDb );
	}
	const float expectedNearDelay = 100.0f / cSound;
	CHECK( nearFirstArrival > 0.0f );
	CHECK_NEAR( nearFirstArrival, minWaveDistNear / cSound, 0.03f );
	CHECK_NEAR( nearFirstArrival, expectedNearDelay, 0.25f );
	CHECK( nearPeakCrack > 0.35f );
	CHECK( nearPeakSpl > 95.0f );
	// Listener is at (+100, 0), bolt is at (0, 0) -> arrival azimuth points toward -X (|az| near pi).
	CHECK( std::fabs( std::fabs( nearArrivalAzimuth ) - kAePi ) < 0.45f );

	// Distant listener at 1,700 m (expected arrival ~ 1700 / 340.285 = 4.996 s).
	const ThunderListenerSample farEarly = eng.sampleThunderAtListener( 1700.0f, 0.0f, 1.7f, 3.50f );
	CHECK( farEarly.activeWaveCount == 0u );
	CHECK( farEarly.perceivedSplDb == 0.0f );

	float farFirstArrival = -1.0f;
	float farLastAudible = -1.0f;
	float farPeakCrack = 0.0f;
	float farPeakRumble = 0.0f;
	float farPeakSpl = 0.0f;
	for ( int i = 0; i <= 350; ++i ) {
		const float t = 4.20f + float( i ) * 0.04f;
		const ThunderListenerSample s = eng.sampleThunderAtListener( 1700.0f, 0.0f, 1.7f, t );
		if ( s.activeWaveCount > 0u ) {
			if ( farFirstArrival < 0.0f ) {
				farFirstArrival = t;
			}
			if ( s.perceivedSplDb > 45.0f ) {
				farLastAudible = t;
			}
		}
		farPeakCrack = std::max( farPeakCrack, s.crackHfEnvelope01 );
		farPeakRumble = std::max( farPeakRumble, s.rumbleLfEnvelope01 );
		farPeakSpl = std::max( farPeakSpl, s.perceivedSplDb );
	}
	const float expectedFarDelay = 1700.0f / cSound;
	CHECK( farFirstArrival > 0.0f );
	CHECK_NEAR( farFirstArrival, minWaveDistFar / cSound, 0.08f );
	CHECK_NEAR( farFirstArrival, expectedFarDelay, 0.55f );
	const float farRollDurationSec = farLastAudible - farFirstArrival;
	CHECK( farRollDurationSec > 5.0f );           // Multi-segment rolling rumble across > 5 s!
	CHECK( farPeakRumble > farPeakCrack * 5.0f ); // Distant strike strongly LF rumble dominated!
	const float nearCrackToRumble = nearPeakCrack / std::max( nearPeakRumble, 1.0e-5f );
	const float farCrackToRumble = farPeakCrack / std::max( farPeakRumble, 1.0e-5f );
	CHECK( nearCrackToRumble > farCrackToRumble * 10.0f );

	// Configurable terrain echo proof: max_acoustic_echoes = 4 vs 0 extends late rolling tail energy.
	AtmosphericElectricityConfig noEchoCfg = baseCfg;
	noEchoCfg.budgets.maxAcousticEchoes = 0u;
	AtmosphericElectricityEngine noEchoEng( noEchoCfg );
	(void)noEchoEng.triggerStrike( kBoltCloudToGroundNeg, 0.0f, 0.0f, 4200.0f, 0.0f, 0.0f, 0.0f,
								   kAeInvalidConductorIndex, 35.0f, 3u );
	float echoTailEnergy = 0.0f;
	float noEchoTailEnergy = 0.0f;
	for ( int i = 0; i <= 50; ++i ) {
		const float t = 13.8f + float( i ) * 0.06f;
		echoTailEnergy += eng.sampleThunderAtListener( 1700.0f, 0.0f, 1.7f, t ).rumbleLfEnvelope01;
		noEchoTailEnergy += noEchoEng.sampleThunderAtListener( 1700.0f, 0.0f, 1.7f, t ).rumbleLfEnvelope01;
	}
	CHECK( echoTailEnergy > noEchoTailEnergy + 0.05f );

	std::printf( "[PASS] Suite 4: c(T)=%.2f m/s | 100m t=%.2fs (SPL=%.1f dB, crack=%.3f/rumble=%.3f) | "
				 "1700m t=%.2fs roll=%.1fs (SPL=%.1f dB, crack=%.4f/rumble=%.3f) | echoTail=%.3f > %.3f\n",
				 cSound, nearFirstArrival, nearPeakSpl, nearPeakCrack, nearPeakRumble, farFirstArrival,
				 farRollDurationSec, farPeakSpl, farPeakCrack, farPeakRumble, echoTailEnergy,
				 noEchoTailEnergy );
}

// ============================================================================
// SUITE 5: Live Metal 3.1 GPU Compute + CPU <-> GPU Parity (< 1e-4) +
//          VRAM < 6 MiB Audit + Zero Steady-State Allocations + 0 NaN/Inf
// ============================================================================
void suite5MetalGpuParityAndZeroAlloc( const AtmosphericElectricityConfig& baseCfg ) {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		CHECK( gpu != nil );
		if ( gpu == nil ) {
			return;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		CHECK( queue != nil );

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "World" / "Weather" / "Frontier" /
								"AtmosphericElectricityAndThunder.h";
		const auto metalPath = root / "Engine" / "World" / "Weather" / "Frontier" /
							   "AtmosphericElectricityAndThunder.metal";
		const std::string mergedSrc =
			loadMergedMetalSource( headerPath, metalPath, "#include \"AtmosphericElectricityAndThunder.h\"" );

		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
		NSError* err = nil;
		id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:mergedSrc.c_str()]
											   options:opts
												 error:&err];
		CHECK( err == nil );
		if ( lib == nil ) {
			std::cerr << "[FAIL] Metal 3.1 compile error: "
					  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
			++gFailures;
			return;
		}

		// Disabled GPU engine allocates 0 VRAM bytes.
		{
			AtmosphericElectricityConfig disCfg = baseCfg;
			disCfg.enabled = false;
			AtmosphericElectricityGpuEngine disGpu;
			disGpu.init( gpu, queue, lib, disCfg );
			CHECK( !disGpu.isEnabled() );
			CHECK( disGpu.vramBytesAllocated() == 0ull );
		}

		// Enabled GPU engine VRAM audit (< 6 MiB).
		AtmosphericElectricityGpuEngine gpuEng;
		gpuEng.init( gpu, queue, lib, baseCfg );
		CHECK( gpuEng.isEnabled() );
		CHECK( gpuEng.vramBytesAllocated() > 0ull );
		CHECK( gpuEng.vramBytesAllocated() < 6ull * 1024ull * 1024ull );

		// Populate representative storm scenario on host.
		AtmosphericElectricityEngine host( baseCfg );
		host.setStormCenter( 120.0f, -80.0f );
		host.setStormCharges( 36.0f, -38.0f, 3.8f );
		(void)host.registerConductor( makeLightningConductor( 120.0f, -80.0f, 0.0f, 35.0f, 10.0f, 5.0f,
															  kConductorFlagActive | kConductorFlagMetallic |
																  kConductorFlagGrounded ) );
		(void)host.registerConductor( makeLightningConductor( -240.0f, 190.0f, 0.0f, 18.0f, 4.0f, 80.0f,
															  kConductorFlagActive | kConductorFlagWetSurface |
																  kConductorFlagGrounded ) );
		(void)host.triggerStrike( kBoltCloudToGroundNeg, 120.0f, -80.0f, 4200.0f, 120.0f, -80.0f, 35.0f, 0u,
								  32.0f, 4u );
		(void)host.triggerStrike( kBoltCloudToGroundPos, -240.0f, 190.0f, 7200.0f, -240.0f, 190.0f, 18.0f, 1u,
								  190.0f, 2u );

		const ElectricFieldUniforms u = host.buildUniforms();
		const float evalTime = host.timeSec() + 0.053f; // Right on 2nd Bruce-Golde restrike peak!

		// Build 128 listener queries spanning 60 m..3500 m and 0.1 s..16.0 s.
		std::vector<ThunderListenerQueryGpu> queries( 128u );
		for ( uint32_t i = 0u; i < 128u; ++i ) {
			const float ang = float( i ) * 0.27f;
			const float dist = 60.0f + float( i ) * 26.5f;
			queries[i].listenerX = 120.0f + dist * std::cos( ang );
			queries[i].listenerY = -80.0f + dist * std::sin( ang );
			queries[i].listenerZ = 1.7f + float( i % 5u ) * 8.0f;
			queries[i].sampleTimeSec = ( dist / 340.285f ) + 0.05f + float( i % 7u ) * 0.45f;
		}

		// Pre-allocate CPU parity buffers BEFORE zero-alloc steady-state probe.
		const size_t gridCount = size_t( u.gridDimX ) * size_t( u.gridDimY ) * size_t( u.gridDimZ );
		std::vector<ElectricFieldGridSample> cpuGrid( gridCount );
		std::vector<LightningSegmentRadianceGpu> cpuRad( host.activeSegments().size() );
		std::vector<ThunderListenerSample> cpuThunder( queries.size() );

		// Zero steady-state heap allocation proof on CPU!
		uint64_t steadyAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			host.evaluateFieldGridCpu( cpuGrid );
			host.evaluateChannelRadianceCpu( evalTime, cpuRad );
			host.sampleThunderBatchCpu( queries, cpuThunder );
			host.step( 0.016f );
			(void)host.triggerStrike( kBoltAnvilCrawler, 0.0f, 0.0f, 6500.0f, 900.0f, 400.0f, 6200.0f,
									  kAeInvalidConductorIndex, 28.0f, 2u );
			steadyAllocs = probe.allocations();
		}
		CHECK( steadyAllocs == 0ull );

		// Re-run CPU parity snapshots on the current live host state & upload identically to Metal GPU!
		const ElectricFieldUniforms uParity = host.buildUniforms();
		const float evalTimeParity = host.timeSec() + 0.053f;
		const LightningEvalParams epParity = host.buildEvalParams( evalTimeParity, uint32_t( queries.size() ) );
		cpuRad.resize( host.activeSegments().size() );
		host.evaluateFieldGridCpu( cpuGrid );
		host.evaluateChannelRadianceCpu( evalTimeParity, cpuRad );
		host.sampleThunderBatchCpu( queries, cpuThunder );

		gpuEng.uploadFromHost( host );
		const double msField = gpuEng.dispatchElectricFieldGrid( uParity, epParity );
		const double msRad = gpuEng.dispatchChannelRadiance( uParity, epParity );
		const double msThunder = gpuEng.dispatchThunderListenerBatch( uParity, epParity, queries );

		// 1. Verify Electric Field Grid CPU <-> GPU parity & 0 NaN/Inf.
		const auto gpuGrid = gpuEng.fieldGridSpan();
		CHECK( gpuGrid.size() == cpuGrid.size() );
		float maxFieldErr = 0.0f;
		for ( size_t i = 0u; i < cpuGrid.size(); ++i ) {
			const auto& c = cpuGrid[i];
			const auto& g = gpuGrid[i];
			CHECK( std::isfinite( g.fieldXKvPerM ) && std::isfinite( g.fieldYKvPerM ) &&
				   std::isfinite( g.fieldZKvPerM ) && std::isfinite( g.potentialMV ) );
			maxFieldErr = std::max( maxFieldErr, relDiff( c.fieldXKvPerM, g.fieldXKvPerM ) );
			maxFieldErr = std::max( maxFieldErr, relDiff( c.fieldYKvPerM, g.fieldYKvPerM ) );
			maxFieldErr = std::max( maxFieldErr, relDiff( c.fieldZKvPerM, g.fieldZKvPerM ) );
			maxFieldErr = std::max( maxFieldErr, relDiff( c.potentialMV, g.potentialMV ) );
		}
		CHECK( maxFieldErr < 1.0e-4f );

		// 2. Verify Channel Radiance CPU <-> GPU parity & 0 NaN/Inf.
		const auto gpuRad = gpuEng.segmentRadianceSpan();
		CHECK( gpuRad.size() == cpuRad.size() );
		float maxRadErr = 0.0f;
		uint32_t litSegments = 0u;
		for ( size_t i = 0u; i < cpuRad.size(); ++i ) {
			const auto& c = cpuRad[i];
			const auto& g = gpuRad[i];
			CHECK( std::isfinite( g.radianceR ) && std::isfinite( g.radianceG ) &&
				   std::isfinite( g.radianceB ) && std::isfinite( g.luminousFluxLm ) &&
				   std::isfinite( g.apparentRadiusM ) && std::isfinite( g.temperatureK ) &&
				   std::isfinite( g.currentEnvelope01 ) );
			CHECK( c.boltId == g.boltId );
			if ( g.currentEnvelope01 > 0.05f ) {
				++litSegments;
			}
			maxRadErr = std::max( maxRadErr, relDiff( c.radianceR, g.radianceR ) );
			maxRadErr = std::max( maxRadErr, relDiff( c.radianceG, g.radianceG ) );
			maxRadErr = std::max( maxRadErr, relDiff( c.radianceB, g.radianceB ) );
			maxRadErr = std::max( maxRadErr, relDiff( c.luminousFluxLm, g.luminousFluxLm ) );
			maxRadErr = std::max( maxRadErr, std::fabs( c.apparentRadiusM - g.apparentRadiusM ) );
			maxRadErr = std::max( maxRadErr, relDiff( c.temperatureK, g.temperatureK ) );
			maxRadErr = std::max( maxRadErr, std::fabs( c.currentEnvelope01 - g.currentEnvelope01 ) );
		}
		CHECK( litSegments > 0u );
		CHECK( maxRadErr < 1.0e-4f );

		// 3. Verify Thunder Listener Batch CPU <-> GPU parity & 0 NaN/Inf.
		const auto gpuThunder = gpuEng.listenerSamplesSpan();
		CHECK( gpuThunder.size() == cpuThunder.size() );
		float maxThunderErr = 0.0f;
		uint32_t audibleListeners = 0u;
		for ( size_t i = 0u; i < cpuThunder.size(); ++i ) {
			const auto& c = cpuThunder[i];
			const auto& g = gpuThunder[i];
			CHECK( std::isfinite( g.instantaneousPressurePa ) && std::isfinite( g.crackHfEnvelope01 ) &&
				   std::isfinite( g.rumbleLfEnvelope01 ) && std::isfinite( g.perceivedSplDb ) &&
				   std::isfinite( g.arrivalAzimuthRad ) && std::isfinite( g.arrivalElevationRad ) &&
				   std::isfinite( g.distanceM ) );
			CHECK( c.activeWaveCount == g.activeWaveCount );
			if ( g.activeWaveCount > 0u ) {
				++audibleListeners;
			}
			maxThunderErr =
				std::max( maxThunderErr, relDiff( c.instantaneousPressurePa, g.instantaneousPressurePa ) );
			maxThunderErr = std::max( maxThunderErr, std::fabs( c.crackHfEnvelope01 - g.crackHfEnvelope01 ) );
			maxThunderErr = std::max( maxThunderErr, std::fabs( c.rumbleLfEnvelope01 - g.rumbleLfEnvelope01 ) );
			maxThunderErr = std::max( maxThunderErr, relDiff( c.perceivedSplDb, g.perceivedSplDb ) );
			float azDiff = std::fabs( c.arrivalAzimuthRad - g.arrivalAzimuthRad );
			if ( azDiff > kAePi ) {
				azDiff = std::fabs( kAeTwoPi - azDiff );
			}
			maxThunderErr = std::max( maxThunderErr, azDiff );
			maxThunderErr =
				std::max( maxThunderErr, std::fabs( c.arrivalElevationRad - g.arrivalElevationRad ) );
			maxThunderErr = std::max( maxThunderErr, relDiff( c.distanceM, g.distanceM ) );
		}
		CHECK( audibleListeners > 50u );
		CHECK( maxThunderErr < 1.0e-4f );

		std::printf( "[PASS] Suite 5: Metal 3.1 GPU (%s) VRAM=%.2f KiB (< 6 MiB) | 0 steady-state allocs | "
					 "parity maxErr: field=%.2e (%.3fms), rad=%.2e (%.3fms), thunder=%.2e (%.3fms)\n",
					 gpu.name.UTF8String, double( gpuEng.vramBytesAllocated() ) / 1024.0, maxFieldErr, msField,
					 maxRadErr, msRad, maxThunderErr, msThunder );
	}
}

} // namespace

int main() {
	try {
		AtmosphericElectricityConfig baseCfg{};
		suite0AbiConfigOverridesAndDisabled( baseCfg );
		suite1ElectrostaticsAndCoronaPreStrike( baseCfg );
		suite2LichtenbergBreakdownAndBruceGolde( baseCfg );
		suite3MultiSystemStrikeFanOut( baseCfg );
		suite4AcousticThunderAndDispersion( baseCfg );
		suite5MetalGpuParityAndZeroAlloc( baseCfg );
	} catch ( const std::exception& ex ) {
		std::cerr << "[EXCEPTION] " << ex.what() << "\n";
		return 1;
	}

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] AtmosphericElectricityAndThunderTest failed with " << gFailures
				  << " failure(s).\n";
		return 1;
	}
	std::cout << "[ALL PASS] AtmosphericElectricityAndThunderTest (Suites 0-5) passed with 0 failures!\n";
	return 0;
}
