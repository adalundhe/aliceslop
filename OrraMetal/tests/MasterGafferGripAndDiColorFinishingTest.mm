// Live M5 Max Verification Suite for OrraMetal Cinema Frontier Lane 3:
//   MasterGafferGripAndDiColorFinishing
//     - Physics-Driven Motivated Lighting Solver ("Deakins Engine")
//     - Full Physical Grip Hardware (20x20 Silks, Muslin Book Lights, True Black
//       Negative-Fill Floppies w/ Solid-Angle Occlusion, Egg-Crate Grids,
//       Animated Foliage/Blinds Cucoloris Cookies, Volumetric Hazer Plumes)
//     - Motorized Stepper-Kinematics Moving-Head Yokes (Shortest-Arc Wrap,
//       Slew-Rate Limits, Zoom/Iris/Dimmer/Strobe/Gobo/Prism/Frost)
//     - Closed-Loop Portrait Lighting Goal Seeker (Rembrandt / Butterfly / Split /
//       Chiaroscuro / High-Key clamped to physically motivated darkness floor)
//     - Full DI Color Finishing Pipeline (Lift/Gamma/Gain/Offset, 6-Vector Hue
//       Curves, 3D World-Tracked Power Windows, HSL Chroma Qualifiers,
//       Photochemical Subtractive Film Density, HDR10 / Dolby Vision L1/L2 Trim,
//       False-Color IRE & GPU Waveform / RGB Parade / Vectorscope / CIE-1931)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

// Verify clean composition with existing CinemaFrontier, Tracks & HDR headers (zero symbol clashes!).
#include "Engine/Color/HdrDisplayAndGrading.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.h"
#include "Engine/Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing.hpp"
#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.h"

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
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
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
using namespace engine::render::lighting::cinema_frontier;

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

[[nodiscard]] bool isFinite3( MgdVec3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

// ============================================================================
// SUITE 0: Exact ABI static_asserts, Strict Engine Config + Upward Overrides +
//          6 Negative Controls, Zero-Cost Disabled Path, VRAM Budget Audit
// ============================================================================
void suite0AbiConfigOverridesAndDisabled( MasterGafferAndDiConfig& outBaseCfg ) {
	// Exact ABI static_asserts on every shared GPU POD struct.
	static_assert( sizeof( MgdVec2 ) == 8u );
	static_assert( sizeof( MgdVec3 ) == 12u );
	static_assert( sizeof( MgdVec4 ) == 16u );
	static_assert( sizeof( MgdU2 ) == 8u );
	static_assert( sizeof( MgdSnorm16Vec3 ) == 6u );
	static_assert( sizeof( GripHardwareModifierGpu ) == 64u );
	static_assert( sizeof( MovingHeadFixtureGpu ) == 80u );
	static_assert( sizeof( PowerWindow3DGpu ) == 80u );
	static_assert( sizeof( ChromaQualifierGpu ) == 48u );
	static_assert( sizeof( DiGradeUniforms ) == 256u );
	static_assert( sizeof( TechnicalScopesSummaryGpu ) == 48u );
	static_assert( sizeof( TechnicalScopesAtomicGpu ) == 64u );
	static_assert( sizeof( PracticalEmitterGpu ) == 48u );
	static_assert( sizeof( GafferSurfaceSampleGpu ) == 48u );
	static_assert( sizeof( GafferSurfaceLightingResultGpu ) == 64u );
	static_assert( sizeof( GafferEvalUniforms ) == 64u );
	static_assert( sizeof( PortraitGoalRequest ) == 64u );
	static_assert( sizeof( PortraitGoalSolution ) == 96u );
	static_assert( sizeof( DiPixelInputGpu ) == 32u );
	static_assert( sizeof( DiPixelOutputGpu ) == 32u );

	const auto root = engine::core::detail::discoverConfigRoot( {} );
	const auto engCfgPath = root / "Engine" / "Config" / "Render" / "Lighting" / "CinemaFrontier" /
							"master_gaffer_grip_and_di_color_finishing_config.json";
	const auto forbiddenGameDupPath = root / "Game" / "Config" / "Render" / "Lighting" / "CinemaFrontier" /
									  "master_gaffer_grip_and_di_color_finishing_config.json";

	CHECK( std::filesystem::exists( engCfgPath ) );
	CHECK( !std::filesystem::exists( forbiddenGameDupPath ) ); // Config mirror rule: Engine ONLY!

	const std::string engBytes = readTextFile( engCfgPath );
	CHECK( !engBytes.empty() );

	ConfigRegistry reg( root );
	auto rEng = MasterGafferAndDiConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( rEng ) );
	if ( !rEng ) {
		std::cerr << "[FAIL] Engine config load error: " << rEng.error().format() << "\n";
		return;
	}
	outBaseCfg = *rEng.value();
	CHECK( outBaseCfg.isValid() );
	CHECK( outBaseCfg.enabled );
	CHECK( outBaseCfg.budgets.maxPracticals == 256u );
	CHECK( outBaseCfg.budgets.maxGripModifiers == 256u );
	CHECK( outBaseCfg.budgets.maxMovingHeads == 128u );
	CHECK( outBaseCfg.budgets.maxPowerWindows3D == 64u );
	CHECK( outBaseCfg.budgets.maxChromaQualifiers == 64u );
	CHECK( outBaseCfg.budgets.scopeWidth == 256u );
	CHECK( outBaseCfg.budgets.scopeHeight == 128u );
	CHECK( outBaseCfg.budgets.vectorscopeSize == 128u );
	CHECK_NEAR( outBaseCfg.gaffer.negativeFillAbsorptionLimit, 0.96f, 1.0e-5f );
	CHECK_NEAR( outBaseCfg.portraitSolver.keyToFillTolerance, 0.03f, 1.0e-5f );

	// Default VRAM budget audit: strictly < 8 MiB!
	const uint64_t defaultVramBytes = outBaseCfg.estimateGpuVramBytes();
	CHECK( defaultVramBytes > 0ull );
	CHECK( defaultVramBytes < 8ull * 1024ull * 1024ull );
	CHECK( defaultVramBytes <= uint64_t( outBaseCfg.budgets.maxVramBudgetBytes ) );

	// Upward override proof: raise ALL policy caps via ConfigRegistry & verify live consumer accepts > default!
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson(
			"Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing",
			R"({
				"budgets": {
					"max_practicals": 512,
					"max_grip_modifiers": 512,
					"max_moving_heads": 256,
					"max_power_windows_3d": 128,
					"max_chroma_qualifiers": 128,
					"scope_width": 512,
					"scope_height": 256,
					"vectorscope_size": 256,
					"max_vram_budget_bytes": 16777216
				},
				"gaffer": {
					"negative_fill_absorption_limit": 0.985
				},
				"portrait_solver": {
					"key_to_fill_tolerance": 0.015
				}
			})" );
		auto ovRes = MasterGafferAndDiConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			const auto& ov = *ovRes.value();
			CHECK( ov.budgets.maxPracticals == 512u );
			CHECK( ov.budgets.maxGripModifiers == 512u );
			CHECK( ov.budgets.maxMovingHeads == 256u );
			CHECK( ov.budgets.maxPowerWindows3D == 128u );
			CHECK( ov.budgets.maxChromaQualifiers == 128u );
			CHECK( ov.budgets.scopeWidth == 512u );
			CHECK( ov.budgets.scopeHeight == 256u );
			CHECK( ov.budgets.vectorscopeSize == 256u );
			CHECK_NEAR( ov.gaffer.negativeFillAbsorptionLimit, 0.985f, 1.0e-5f );
			CHECK_NEAR( ov.portraitSolver.keyToFillTolerance, 0.015f, 1.0e-5f );

			// Live consumer proof: register > default caps (300 practicals > 256, 80 power windows > 64).
			MasterGafferAndDiEngine ovEng( ov );
			uint32_t regPracticals = 0u;
			for ( uint32_t i = 0u; i < 300u; ++i ) {
				if ( ovEng.registerPractical(
						 makePracticalEmitter( mgdMakeVec3( float( i ), 0.0f, 2.0f ), 50.0f ) ) !=
					 kMgdInvalidIndex ) {
					++regPracticals;
				}
			}
			uint32_t regWindows = 0u;
			for ( uint32_t i = 0u; i < 80u; ++i ) {
				if ( ovEng.registerPowerWindow3D( makePowerWindow3D( mgdMakeVec3( float( i ), 0.0f, 1.5f ),
																	 mgdMakeVec3( 0.5f, 0.5f, 0.5f ) ) ) !=
					 kMgdInvalidIndex ) {
					++regWindows;
				}
			}
			CHECK( regPracticals == 300u );
			CHECK( regWindows == 80u );
			CHECK_NEAR( ovEng.buildGafferUniforms( 1u ).maxNegativeFillAbsorption, 0.985f, 1.0e-5f );
		}
	}

	// 6 Strict Negative Controls (all MUST fail loudly with typed ConfigErrorCode).
	{
		// Neg 1: Unknown key rejected under finishStrict().
		const std::string badUnknown =
			replaceFirst( engBytes, "\"strict_zero_alloc_steady_state\": true,",
						  "\"strict_zero_alloc_steady_state\": true, \"unknown_gaffer_typo\": 42," );
		auto d1 = parseConfigJson( badUnknown, "neg1_unknown.json" );
		CHECK( static_cast<bool>( d1 ) );
		auto r1 = MasterGafferAndDiConfig::fromConfig( d1.value().asObject(), "neg1_unknown.json" );
		CHECK( !r1 && r1.error().code == ConfigErrorCode::UnknownKey );

		// Neg 2: Wrong schema_version rejected.
		const std::string badVer = replaceFirst( engBytes, "\"schema_version\": 1", "\"schema_version\": 2" );
		auto d2 = parseConfigJson( badVer, "neg2_schema.json" );
		CHECK( static_cast<bool>( d2 ) );
		auto r2 = MasterGafferAndDiConfig::fromConfig( d2.value().asObject(), "neg2_schema.json" );
		CHECK( !r2 && r2.error().code == ConfigErrorCode::SchemaVersionMismatch );

		// Neg 3: Zero max_practicals budget rejected.
		const std::string badZero =
			replaceFirst( engBytes, "\"max_practicals\": 256", "\"max_practicals\": 0" );
		auto d3 = parseConfigJson( badZero, "neg3_zero_practicals.json" );
		CHECK( static_cast<bool>( d3 ) );
		auto r3 = MasterGafferAndDiConfig::fromConfig( d3.value().asObject(), "neg3_zero_practicals.json" );
		CHECK( !r3 && r3.error().code == ConfigErrorCode::RangeViolation );

		// Neg 4: Out-of-range negative_fill_absorption_limit (> 0.995) rejected.
		const std::string badNegAbs = replaceFirst( engBytes, "\"negative_fill_absorption_limit\": 0.96",
													"\"negative_fill_absorption_limit\": 1.05" );
		auto d4 = parseConfigJson( badNegAbs, "neg4_neg_fill_limit.json" );
		CHECK( static_cast<bool>( d4 ) );
		auto r4 = MasterGafferAndDiConfig::fromConfig( d4.value().asObject(), "neg4_neg_fill_limit.json" );
		CHECK( !r4 && r4.error().code == ConfigErrorCode::RangeViolation );

		// Neg 5: Invalid key_to_fill_tolerance (<= 0.0) rejected.
		const std::string badTol = replaceFirst( engBytes, "\"key_to_fill_tolerance\": 0.03",
												 "\"key_to_fill_tolerance\": 0.0" );
		auto d5 = parseConfigJson( badTol, "neg5_tolerance.json" );
		CHECK( static_cast<bool>( d5 ) );
		auto r5 = MasterGafferAndDiConfig::fromConfig( d5.value().asObject(), "neg5_tolerance.json" );
		CHECK( !r5 && r5.error().code == ConfigErrorCode::RangeViolation );

		// Neg 6: Cross-field false-color IRE invariant violation (skin_min >= skin_max) rejected.
		const std::string badSkinBand = replaceFirst( engBytes, "\"false_color_skin_min_ire\": 52.0",
													  "\"false_color_skin_min_ire\": 75.0" );
		auto d6 = parseConfigJson( badSkinBand, "neg6_skin_band.json" );
		CHECK( static_cast<bool>( d6 ) );
		auto r6 = MasterGafferAndDiConfig::fromConfig( d6.value().asObject(), "neg6_skin_band.json" );
		CHECK( !r6 && r6.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-cost disabled path proof: 0 heap allocations, 0 VRAM, 0 registered/produced outputs.
	{
		MasterGafferAndDiConfig disCfg = outBaseCfg;
		disCfg.enabled = false;
		CHECK( disCfg.estimateGpuVramBytes() == 0ull );

		MasterGafferAndDiEngine disEng;
		uint64_t disAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			disEng.init( disCfg );
			const uint32_t p =
				disEng.registerPractical( makePracticalEmitter( mgdMakeVec3( 0.0f, 1.0f, 2.0f ), 200.0f ) );
			const uint32_t g = disEng.registerGripModifier( makeGripNegativeFillFloppy(
				mgdMakeVec3( 0.0f, -1.0f, 1.5f ), mgdMakeVec3( 0.0f, 1.0f, 0.0f ), mgdMakeVec2( 1.0f, 1.0f ) ) );
			const uint32_t m = disEng.registerMovingHead( makeMovingHeadFixture(
				mgdMakeVec3( 0.0f, 0.0f, 4.0f ), 0.0f, -0.5f, 2.0f, 2.0f, mgdMakeVec3( 300.0f, 300.0f, 300.0f ) ) );
			const uint32_t w = disEng.registerPowerWindow3D(
				makePowerWindow3D( mgdMakeVec3( 0.0f, 0.0f, 1.6f ), mgdMakeVec3( 0.3f, 0.3f, 0.3f ) ) );
			const uint32_t q = disEng.registerChromaQualifier(
				makeChromaQualifier( 0.0f, 20.0f, 0.4f, 1.0f, 0.05f, 1.0f, 0.1f, 0.0f ) );
			disEng.stepMovingHeads( 1.0f / 60.0f );
			const GafferSurfaceLightingResultGpu gRes =
				disEng.evalGafferSurfaceSingleCpu( GafferSurfaceSampleGpu{} );
			const PortraitGoalSolution pSol = disEng.solvePortraitLightingGoal( PortraitGoalRequest{} );
			const DiPixelOutputGpu dRes = disEng.evalDiPixelSingleCpu(
				DiPixelInputGpu{}, makeNeutralDiGradeUniforms( disCfg, 1u, 1u ) );
			disAllocs = probe.allocations();
			if ( p != kMgdInvalidIndex || g != kMgdInvalidIndex || m != kMgdInvalidIndex ||
				 w != kMgdInvalidIndex || q != kMgdInvalidIndex || gRes.totalIlluminanceLux != 0.0f ||
				 pSol.converged != 0u || dRes.lumaIre != 0.0f ) {
				disAllocs += 1000ull;
			}
		}
		CHECK( !disEng.isEnabled() );
		CHECK( disEng.practicals().empty() );
		CHECK( disEng.gripModifiers().empty() );
		CHECK( disEng.movingHeads().empty() );
		CHECK( disEng.powerWindows().empty() );
		CHECK( disEng.chromaQualifiers().empty() );
		CHECK( disAllocs == 0ull );
	}

	std::printf( "[PASS] Suite 0: ABI exact (20 POD structs), strict Engine-only JSON + upward overrides + "
				 "6 negative controls, disabled 0-alloc/0-B, est VRAM = %.2f MiB (< 8 MiB)\n",
				 double( defaultVramBytes ) / ( 1024.0 * 1024.0 ) );
}

// ============================================================================
// SUITE 1: Motivated Lighting & Negative-Fill Floppy Physics + Grip Hardware
//          (Silk, Book Light, Egg-Crate, Cucoloris, Hazer) + Moving-Head Yoke
// ============================================================================
void suite1MotivatedLightingNegativeFillAndMovingHeads( const MasterGafferAndDiConfig& baseCfg ) {
	MasterGafferAndDiEngine eng( baseCfg );

	// 1A. Negative-Fill Floppy proof: inserting black floppy on fill side strictly deepens key-to-fill ratio!
	CHECK( eng.registerPractical( makePracticalEmitter( mgdMakeVec3( 0.8f, 2.0f, 2.2f ), 520.0f,
														mgdMakeVec3( 1.0f, 0.96f, 0.90f ) ) ) !=
		   kMgdInvalidIndex );

	GafferSurfaceSampleGpu keyCheek{};
	keyCheek.worldPos = mgdMakeVec3( 0.08f, 0.08f, 1.65f );
	keyCheek.normal = mgdNormalize3( mgdMakeVec3( 0.50f, 0.866f, 0.0f ), mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
	keyCheek.ambientFillLux = 28.0f;
	keyCheek.viewDir = mgdMakeVec3( 1.0f, 0.0f, 0.0f );

	GafferSurfaceSampleGpu fillCheek{};
	fillCheek.worldPos = mgdMakeVec3( 0.08f, -0.08f, 1.65f );
	fillCheek.normal = mgdNormalize3( mgdMakeVec3( 0.50f, -0.866f, 0.0f ), mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
	fillCheek.ambientFillLux = 28.0f;
	fillCheek.viewDir = mgdMakeVec3( 1.0f, 0.0f, 0.0f );

	const GafferSurfaceLightingResultGpu keyBefore = eng.evalGafferSurfaceSingleCpu( keyCheek );
	const GafferSurfaceLightingResultGpu fillBefore = eng.evalGafferSurfaceSingleCpu( fillCheek );
	const float ratioBefore = keyBefore.totalIlluminanceLux / std::max( fillBefore.totalIlluminanceLux, 1.0e-5f );
	CHECK( keyBefore.negativeFillOcclusion01 == 0.0f );
	CHECK( fillBefore.negativeFillOcclusion01 == 0.0f );

	// Place a black Duvetyne Negative-Fill Floppy on the fill side strictly behind keyCheek's hemisphere.
	CHECK( eng.registerGripModifier( makeGripNegativeFillFloppy(
			   mgdMakeVec3( 0.0f, -0.85f, 1.65f ), mgdMakeVec3( 0.0f, 1.0f, 0.0f ),
			   mgdMakeVec2( 0.8f, 1.4f ), 0.95f, true ) ) != kMgdInvalidIndex );

	const GafferSurfaceLightingResultGpu keyAfter = eng.evalGafferSurfaceSingleCpu( keyCheek );
	const GafferSurfaceLightingResultGpu fillAfter = eng.evalGafferSurfaceSingleCpu( fillCheek );
	const float ratioAfter = keyAfter.totalIlluminanceLux / std::max( fillAfter.totalIlluminanceLux, 1.0e-5f );

	CHECK( fillAfter.negativeFillOcclusion01 > 0.40f );
	CHECK( fillAfter.negativeFillOcclusion01 <= baseCfg.gaffer.negativeFillAbsorptionLimit + 1.0e-5f );
	CHECK( fillAfter.totalIlluminanceLux < fillBefore.totalIlluminanceLux * 0.62f );
	CHECK_NEAR( keyAfter.totalIlluminanceLux, keyBefore.totalIlluminanceLux, 1.0e-3f );
	CHECK( ratioAfter > ratioBefore * 1.50f );

	// 1B. Silk, Muslin Book Light, Egg-Crate Grid, Cucoloris Cookies & Hazer Plume physics checks.
	{
		MasterGafferAndDiEngine gripEng( baseCfg );
		CHECK( gripEng.registerPractical( makePracticalEmitter( mgdMakeVec3( 0.0f, 0.0f, 3.0f ), 400.0f ) ) !=
			   kMgdInvalidIndex );
		GafferSurfaceSampleGpu floorPt{};
		floorPt.worldPos = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
		floorPt.normal = mgdMakeVec3( 0.0f, 0.0f, 1.0f );
		floorPt.ambientFillLux = 0.0f;
		const GafferSurfaceLightingResultGpu bare = gripEng.evalGafferSurfaceSingleCpu( floorPt );

		// Insert 1-stop 20x20 Silk overhead.
		CHECK( gripEng.registerGripModifier( makeGripHardwareModifier(
				   kGripSilk20x20, mgdMakeVec3( 0.0f, 0.0f, 1.5f ), mgdMakeVec3( 0.0f, 0.0f, -1.0f ),
				   mgdMakeVec3( 1.0f, 0.0f, 0.0f ), mgdMakeVec2( 3.0f, 3.0f ), 1.0f ) ) != kMgdInvalidIndex );
		const GafferSurfaceLightingResultGpu silk = gripEng.evalGafferSurfaceSingleCpu( floorPt );
		CHECK_NEAR( silk.totalIlluminanceLux / bare.totalIlluminanceLux, 0.50f, 0.02f );
		CHECK( silk.effectiveSoftness01 >= 0.45f );

		// Replace with Muslin Book Light -> warm cotton wrap bounce + high softness.
		gripEng.clearGripModifiers();
		CHECK( gripEng.registerGripModifier( makeGripHardwareModifier(
				   kGripMuslinBookLight, mgdMakeVec3( 0.0f, 0.0f, 1.5f ), mgdMakeVec3( 0.0f, 0.0f, -1.0f ),
				   mgdMakeVec3( 1.0f, 0.0f, 0.0f ), mgdMakeVec2( 2.0f, 2.0f ), 1.0f, 0.0f, 0.7f, 1.0f, 0.0f,
				   0.85f ) ) != kMgdInvalidIndex );
		const GafferSurfaceLightingResultGpu book = gripEng.evalGafferSurfaceSingleCpu( floorPt );
		CHECK( book.effectiveSoftness01 >= 0.80f );
		CHECK( book.bounceAndHazeRgb.x > book.bounceAndHazeRgb.z );
		CHECK( ( book.activeModifierMask & ( 1u << kGripMuslinBookLight ) ) != 0u );

		// Replace with 20-deg Egg-Crate Grid -> preserves on-axis, strongly cuts 35-deg off-axis spill.
		gripEng.clearGripModifiers();
		CHECK( gripEng.registerGripModifier( makeGripHardwareModifier(
				   kGripEggCrateGrid, mgdMakeVec3( 0.0f, 0.0f, 2.0f ), mgdMakeVec3( 0.0f, 0.0f, -1.0f ),
				   mgdMakeVec3( 1.0f, 0.0f, 0.0f ), mgdMakeVec2( 3.0f, 3.0f ), 0.0f, 0.0f,
				   20.0f * kMgdDegToRad ) ) != kMgdInvalidIndex );
		const GafferSurfaceLightingResultGpu eggOnAxis = gripEng.evalGafferSurfaceSingleCpu( floorPt );
		GafferSurfaceSampleGpu offAxisPt = floorPt;
		offAxisPt.worldPos = mgdMakeVec3( 1.9f, 0.0f, 0.0f );
		const GafferSurfaceLightingResultGpu eggOffAxis = gripEng.evalGafferSurfaceSingleCpu( offAxisPt );
		CHECK( eggOnAxis.totalIlluminanceLux > bare.totalIlluminanceLux * 0.90f );
		CHECK( eggOffAxis.totalIlluminanceLux < eggOnAxis.totalIlluminanceLux * 0.10f );

		// Animated Foliage Cucoloris + Volumetric Hazer Plume.
		gripEng.clearGripModifiers();
		CHECK( gripEng.registerGripModifier( makeGripHardwareModifier(
				   kGripCucolorisFoliage, mgdMakeVec3( 0.0f, 0.0f, 1.8f ), mgdMakeVec3( 0.0f, 0.0f, -1.0f ),
				   mgdMakeVec3( 1.0f, 0.0f, 0.0f ), mgdMakeVec2( 2.0f, 2.0f ), 0.0f, 0.0f, 0.7f, 2.6f, 0.0f,
				   0.0f, 0.1f, static_cast<uint16_t>( kGripFlagEnabled | kGripFlagAnimatedCookie ) ) ) !=
			   kMgdInvalidIndex );
		CHECK( gripEng.registerGripModifier( makeGripHardwareModifier(
				   kGripHazerPlume, mgdMakeVec3( 0.0f, 0.0f, 1.0f ), mgdMakeVec3( 0.0f, 0.0f, 1.0f ),
				   mgdMakeVec3( 1.0f, 0.0f, 0.0f ), mgdMakeVec2( 1.5f, 1.5f ), 0.0f, 0.0f, 0.7f, 1.0f, 0.0f,
				   0.35f ) ) != kMgdInvalidIndex );
		const GafferSurfaceLightingResultGpu cT0 = gripEng.evalGafferSurfaceSingleCpu( floorPt, 0.0f );
		const GafferSurfaceLightingResultGpu cT1 = gripEng.evalGafferSurfaceSingleCpu( floorPt, 1.7f );
		CHECK( cT0.cookieTransmission01 < 0.99f );
		CHECK( std::fabs( cT0.cookieTransmission01 - cT1.cookieTransmission01 ) > 1.0e-3f );
		CHECK( mgdLumaRec709( cT0.bounceAndHazeRgb ) > 0.1f );
		CHECK( ( cT0.activeModifierMask & ( 1u << kGripHazerPlume ) ) != 0u );
	}

	// 1C. Practical darkness ducking proof: oversized helper held strictly below motivated ceiling!
	{
		MasterGafferAndDiEngine duckEng( baseCfg );
		CHECK( duckEng.registerPractical( makePracticalEmitter(
				   mgdMakeVec3( 2.0f, 0.0f, 1.65f ), 6000.0f, mgdMakeVec3( 1.0f, 1.0f, 1.0f ), 0.25f,
				   kPracticalFlagEnabled | kPracticalFlagMotivatedHelper ) ) != kMgdInvalidIndex );
		GafferSurfaceSampleGpu darkPt{};
		darkPt.worldPos = mgdMakeVec3( 0.0f, 0.0f, 1.65f );
		darkPt.normal = mgdMakeVec3( 1.0f, 0.0f, 0.0f );
		darkPt.ambientFillLux = 0.0f;

		const GafferSurfaceLightingResultGpu darkRes = duckEng.evalGafferSurfaceSingleCpu( darkPt, 0.0f, true );
		CHECK( darkRes.totalIlluminanceLux <= baseCfg.gaffer.darkRoomFloorLux + 1.0e-3f );
		CHECK( darkRes.totalIlluminanceLux > 0.0f );

		// Turn on a real practical lamp -> motivated ceiling rises proportionally!
		CHECK( duckEng.registerPractical(
				   makePracticalEmitter( mgdMakeVec3( 2.0f, 1.0f, 2.2f ), 600.0f ) ) != kMgdInvalidIndex );
		const GafferSurfaceLightingResultGpu litRes = duckEng.evalGafferSurfaceSingleCpu( darkPt, 0.0f, true );
		CHECK( litRes.totalIlluminanceLux > darkRes.totalIlluminanceLux * 8.0f );
	}

	// 1D. Moving-Head Yoke slew-rate & shortest-arc azimuth wrap proof (zero overshoot!).
	{
		MasterGafferAndDiEngine mhEng( baseCfg );
		const float startPan = 170.0f * kMgdDegToRad;
		const float targetPan = -170.0f * kMgdDegToRad; // Shortest arc is +20 deg across +-pi seam!
		const float startTilt = -20.0f * kMgdDegToRad;
		const float targetTilt = -65.0f * kMgdDegToRad;
		const float maxPanRate = 0.50f;  // rad/s
		const float maxTiltRate = 0.80f; // rad/s

		const uint32_t mhIdx = mhEng.registerMovingHead( makeMovingHeadFixture(
			mgdMakeVec3( 0.0f, 0.0f, 4.0f ), startPan, startTilt, maxPanRate, maxTiltRate,
			mgdMakeVec3( 800.0f, 800.0f, 900.0f ), 30.0f * kMgdDegToRad, 1.0f, 1.0f, 5.0f, 1u, 3u, 0.1f ) );
		CHECK( mhIdx != kMgdInvalidIndex );
		CHECK( mhEng.setMovingHeadTarget( mhIdx, targetPan, targetTilt ) );

		const float dt = 1.0f / 60.0f;
		float prevPan = startPan;
		float prevTilt = startTilt;
		float prevPanDist = std::fabs( mgdWrapAnglePi( targetPan - startPan ) );
		float prevTiltDist = std::fabs( targetTilt - startTilt );

		for ( uint32_t step = 0u; step < 120u; ++step ) {
			mhEng.stepMovingHeads( dt );
			const MovingHeadFixtureGpu& cur = mhEng.movingHeads()[mhIdx];
			const float stepPan = mgdWrapAnglePi( cur.panRad - prevPan );
			const float stepTilt = cur.tiltRad - prevTilt;

			// Strictly obeys slew-rate limits!
			CHECK( std::fabs( stepPan ) <= maxPanRate * dt + 1.0e-5f );
			CHECK( std::fabs( stepTilt ) <= maxTiltRate * dt + 1.0e-5f );
			// Moves along shortest +20 deg arc (positive step across +-pi seam, never negative -340 deg!).
			CHECK( stepPan >= -1.0e-5f );
			// Monotonic distance reduction -> zero overshoot!
			const float curPanDist = std::fabs( mgdWrapAnglePi( targetPan - cur.panRad ) );
			const float curTiltDist = std::fabs( targetTilt - cur.tiltRad );
			CHECK( curPanDist <= prevPanDist + 1.0e-5f );
			CHECK( curTiltDist <= prevTiltDist + 1.0e-5f );

			prevPan = cur.panRad;
			prevTilt = cur.tiltRad;
			prevPanDist = curPanDist;
			prevTiltDist = curTiltDist;
		}
		CHECK( prevPanDist < 1.0e-4f );
		CHECK( prevTiltDist < 1.0e-4f );

		// Verify strobe duty pulse toggles cleanly between on (t = 0.02s) and off (t = 0.12s at 5 Hz).
		GafferSurfaceSampleGpu targetFloor{};
		targetFloor.worldPos = mgdMakeVec3( -1.8f, -0.32f, 0.0f );
		targetFloor.normal = mgdMakeVec3( 0.0f, 0.0f, 1.0f );
		targetFloor.ambientFillLux = 0.0f;
		const GafferSurfaceLightingResultGpu mhOn = mhEng.evalGafferSurfaceSingleCpu( targetFloor, 0.02f );
		const GafferSurfaceLightingResultGpu mhOff = mhEng.evalGafferSurfaceSingleCpu( targetFloor, 0.12f );
		CHECK( mhOn.movingHeadLux > 5.0f );
		CHECK_NEAR( mhOff.movingHeadLux, 0.0f, 1.0e-5f );
	}

	std::printf( "[PASS] Suite 1: Negative-Fill deepened ratio %.2f:1 -> %.2f:1 (occ=%.2f) | "
				 "Silk/BookLight/EggCrate/Cookie/Hazer + Darkness Ducking + Moving-Head Slew/Wrap verified\n",
				 ratioBefore, ratioAfter, fillAfter.negativeFillOcclusion01 );
}

// ============================================================================
// SUITE 2: Closed-Loop Portrait Lighting Goal Seeker
//          (Rembrandt 4:1, Chiaroscuro 8:1, Butterfly, High-Key & Dark Floor)
// ============================================================================
void suite2PortraitLightingGoalSeeker( const MasterGafferAndDiConfig& baseCfg ) {
	MasterGafferAndDiEngine eng( baseCfg );

	// Motivated side-window interior practical giving ~123 lux incident light at the hero head.
	CHECK( eng.registerPractical( makePracticalEmitter( mgdMakeVec3( 0.5f, 2.1f, 2.4f ), 680.0f,
														mgdMakeVec3( 1.0f, 0.95f, 0.88f ) ) ) !=
		   kMgdInvalidIndex );

	PortraitGoalRequest req{};
	req.subjectHeadPos = mgdMakeVec3( 0.0f, 0.0f, 1.65f );
	req.headRadiusM = 0.11f;
	req.subjectForward = mgdMakeVec3( 1.0f, 0.0f, 0.0f );
	req.cameraPos = mgdMakeVec3( 2.8f, 0.0f, 1.65f );
	req.ambientFillLux = 22.0f;
	req.keySideSign = 1.0f;
	req.desiredKeyLux = 160.0f;

	// 2A. Rembrandt 4:1 convergence within 5%.
	req.style = kPortraitRembrandt;
	req.targetKeyToFillRatio = 4.0f;
	const PortraitGoalSolution remb = eng.solvePortraitLightingGoal( req );
	CHECK( remb.converged == 1u );
	CHECK( remb.relativeRatioError < 0.05f );
	CHECK_NEAR( remb.achievedKeyToFillRatio, 4.0f, 0.20f );

	// 2B. Chiaroscuro 8:1 with higher ambient fill (28 lux) -> auto-deploys negative-fill floppy!
	req.style = kPortraitChiaroscuro;
	req.targetKeyToFillRatio = 8.0f;
	req.ambientFillLux = 28.0f;
	const PortraitGoalSolution chi = eng.solvePortraitLightingGoal( req );
	CHECK( chi.converged == 1u );
	CHECK( chi.relativeRatioError < 0.05f );
	CHECK_NEAR( chi.achievedKeyToFillRatio, 8.0f, 0.40f );
	CHECK( chi.negFillAbsorption01 > 0.05f );
	CHECK( chi.negFillAbsorption01 <= baseCfg.gaffer.negativeFillAbsorptionLimit + 1.0e-5f );

	// 2C. Butterfly 2.5:1 & High-Key 1.6:1 convergence.
	req.style = kPortraitButterfly;
	req.targetKeyToFillRatio = 2.5f;
	req.ambientFillLux = 18.0f;
	const PortraitGoalSolution bfly = eng.solvePortraitLightingGoal( req );
	CHECK( bfly.converged == 1u );
	CHECK( bfly.relativeRatioError < 0.05f );

	req.style = kPortraitHighKey;
	req.targetKeyToFillRatio = 1.6f;
	const PortraitGoalSolution hkey = eng.solvePortraitLightingGoal( req );
	CHECK( hkey.converged == 1u );
	CHECK( hkey.relativeRatioError < 0.05f );

	// 2D. Dark-room floor proof: extinguish practicals, request bright 250 lux key -> strictly clamped!
	eng.clearPracticals();
	req.style = kPortraitRembrandt;
	req.targetKeyToFillRatio = 4.0f;
	req.ambientFillLux = 0.6f;
	req.desiredKeyLux = 250.0f;
	const PortraitGoalSolution darkSol = eng.solvePortraitLightingGoal( req );
	CHECK_NEAR( darkSol.motivatedCeilingLux, baseCfg.gaffer.darkRoomFloorLux, 1.0e-4f );
	CHECK( darkSol.achievedKeyLux <= baseCfg.gaffer.darkRoomFloorLux + 1.0f );
	CHECK( darkSol.converged == 1u );
	CHECK( darkSol.relativeRatioError < 0.05f );

	std::printf( "[PASS] Suite 2: Portrait Goal Seeker — Rembrandt %.2f:1 (err=%.2f%%), "
				 "Chiaroscuro %.2f:1 (err=%.2f%%, negFill=%.2f), Butterfly %.2f:1, HighKey %.2f:1, "
				 "DarkRoom key=%.2f lux (ceiling=%.1f)\n",
				 remb.achievedKeyToFillRatio, remb.relativeRatioError * 100.0f, chi.achievedKeyToFillRatio,
				 chi.relativeRatioError * 100.0f, chi.negFillAbsorption01, bfly.achievedKeyToFillRatio,
				 hkey.achievedKeyToFillRatio, darkSol.achievedKeyLux, darkSol.motivatedCeilingLux );
}

// ============================================================================
// SUITE 3: Full DI Color Finishing Pipeline
//          (3D World-Tracked Power Windows, Sin City Chroma Qualifier,
//           Subtractive Film Density, 6-Vector Hue Curves & Dolby L1/L2 Trim)
// ============================================================================
void suite3DiColorFinishingPipeline( const MasterGafferAndDiConfig& baseCfg ) {
	// 3A. 3D World-Tracked Power Window follows moving hero face without touching background!
	{
		MasterGafferAndDiEngine diEng( baseCfg );
		const MgdVec3 facePosA = mgdMakeVec3( 1.2f, 0.4f, 1.65f );
		const MgdVec3 facePosB = mgdMakeVec3( 4.5f, -1.8f, 1.72f );
		const MgdVec3 bgPos = mgdMakeVec3( -3.0f, 2.5f, 1.65f );
		const MgdVec3 baseSkin = mgdMakeVec3( 0.28f, 0.19f, 0.15f );

		const uint32_t winIdx = diEng.registerPowerWindow3D( makePowerWindow3D(
			facePosA, mgdMakeVec3( 0.25f, 0.25f, 0.30f ), 0.20f, +1.5f, 0.0f, 0.0f, 0.0f ) );
		CHECK( winIdx != kMgdInvalidIndex );

		DiGradeUniforms u = makeNeutralDiGradeUniforms( baseCfg, 4u, 1u );
		u.flags = kDiFlagEnabled | kDiFlagEnablePowerWindows;

		DiPixelInputGpu faceA{};
		faceA.sceneLinearRgb = baseSkin;
		faceA.worldPos = facePosA;
		faceA.pixelFlags = kDiPixelFlagHasWorldPos;

		DiPixelInputGpu faceB{};
		faceB.sceneLinearRgb = baseSkin;
		faceB.worldPos = facePosB;
		faceB.pixelFlags = kDiPixelFlagHasWorldPos;

		DiPixelInputGpu bgPx{};
		bgPx.sceneLinearRgb = baseSkin;
		bgPx.worldPos = bgPos;
		bgPx.pixelFlags = kDiPixelFlagHasWorldPos;

		// Frame A: window centered on facePosA.
		const DiPixelOutputGpu outFaceA_t0 = diEng.evalDiPixelSingleCpu( faceA, u );
		const DiPixelOutputGpu outBg_t0 = diEng.evalDiPixelSingleCpu( bgPx, u );
		const float expectedLift = std::exp2( 1.5f );
		CHECK_NEAR( mgdLumaRec709( outFaceA_t0.gradedLinearRgb ) / mgdLumaRec709( baseSkin ), expectedLift, 1.0e-3f );
		CHECK_NEAR( mgdLumaRec709( outBg_t0.gradedLinearRgb ) / mgdLumaRec709( baseSkin ), 1.0f, 1.0e-5f );

		// Frame B: hero moves to facePosB -> window tracks 3D world position cleanly!
		CHECK( diEng.setPowerWindow3DTransform( winIdx, facePosB, mgdMakeVec4( 0.0f, 0.0f, 0.0f, 1.0f ) ) );
		const DiPixelOutputGpu outFaceA_t1 = diEng.evalDiPixelSingleCpu( faceA, u );
		const DiPixelOutputGpu outFaceB_t1 = diEng.evalDiPixelSingleCpu( faceB, u );
		const DiPixelOutputGpu outBg_t1 = diEng.evalDiPixelSingleCpu( bgPx, u );
		CHECK_NEAR( mgdLumaRec709( outFaceB_t1.gradedLinearRgb ) / mgdLumaRec709( baseSkin ), expectedLift, 1.0e-3f );
		CHECK_NEAR( mgdLumaRec709( outFaceA_t1.gradedLinearRgb ) / mgdLumaRec709( baseSkin ), 1.0f, 1.0e-5f );
		CHECK_NEAR( mgdLumaRec709( outBg_t1.gradedLinearRgb ) / mgdLumaRec709( baseSkin ), 1.0f, 1.0e-5f );
	}

	// 3B. Chroma Qualifier ("Sin City" monochrome backdrop isolating vibrant red subject!).
	{
		MasterGafferAndDiEngine diEng( baseCfg );
		// Inverted Red qualifier: selects everything EXCEPT saturated red and strips saturation to 0.0!
		CHECK( diEng.registerChromaQualifier( makeChromaQualifier(
				   0.0f, 22.0f, 0.45f, 1.0f, 0.02f, 1.0f, 0.08f, 0.0f, 0.0f, 1.0f, kQualifierFlagInvert ) ) !=
			   kMgdInvalidIndex );

		DiGradeUniforms u = makeNeutralDiGradeUniforms( baseCfg, 4u, 1u );
		u.flags = kDiFlagEnabled | kDiFlagEnableQualifiers;

		auto evalColor = [&]( MgdVec3 c ) {
			DiPixelInputGpu px{};
			px.sceneLinearRgb = c;
			return diEng.evalDiPixelSingleCpu( px, u ).gradedLinearRgb;
		};

		const MgdVec3 outRed = evalColor( mgdMakeVec3( 0.78f, 0.05f, 0.05f ) );
		const MgdVec3 outGreen = evalColor( mgdMakeVec3( 0.08f, 0.56f, 0.10f ) );
		const MgdVec3 outBlue = evalColor( mgdMakeVec3( 0.06f, 0.14f, 0.72f ) );
		const MgdVec3 outYellow = evalColor( mgdMakeVec3( 0.65f, 0.60f, 0.05f ) );

		float redH = 0.0f, redS = 0.0f, redV = 0.0f;
		mgdRgbToHsv( outRed, redH, redS, redV );
		CHECK( redS > 0.85f );
		CHECK( outRed.x > 0.70f );

		auto chromaSpread = []( MgdVec3 c ) {
			return std::max( { c.x, c.y, c.z } ) - std::min( { c.x, c.y, c.z } );
		};
		CHECK( chromaSpread( outGreen ) < 1.0e-4f );
		CHECK( chromaSpread( outBlue ) < 1.0e-4f );
		CHECK( chromaSpread( outYellow ) < 1.0e-4f );
	}

	// 3C. Subtractive Film Density deepens saturated primaries without clipping & keeps grey invariant!
	{
		MasterGafferAndDiEngine diEng( baseCfg );
		DiGradeUniforms u = makeNeutralDiGradeUniforms( baseCfg, 3u, 1u );
		u.flags = kDiFlagEnabled | kDiFlagEnableSubtractiveDensity;
		u.subtractiveDensityStrength = 0.85f;

		const MgdVec3 rawRed = mgdMakeVec3( 0.85f, 0.14f, 0.10f );
		const MgdVec3 rawBlue = mgdMakeVec3( 0.10f, 0.16f, 0.86f );
		const MgdVec3 rawGrey = mgdMakeVec3( 0.50f, 0.50f, 0.50f );

		DiPixelInputGpu pR{};
		pR.sceneLinearRgb = rawRed;
		DiPixelInputGpu pB{};
		pB.sceneLinearRgb = rawBlue;
		DiPixelInputGpu pG{};
		pG.sceneLinearRgb = rawGrey;

		const MgdVec3 subRed = diEng.evalDiPixelSingleCpu( pR, u ).gradedLinearRgb;
		const MgdVec3 subBlue = diEng.evalDiPixelSingleCpu( pB, u ).gradedLinearRgb;
		const MgdVec3 subGrey = diEng.evalDiPixelSingleCpu( pG, u ).gradedLinearRgb;

		float h0 = 0.0f, s0 = 0.0f, v0 = 0.0f;
		float h1 = 0.0f, s1 = 0.0f, v1 = 0.0f;
		mgdRgbToHsv( rawRed, h0, s0, v0 );
		mgdRgbToHsv( subRed, h1, s1, v1 );
		CHECK( mgdLumaRec709( subRed ) < mgdLumaRec709( rawRed ) * 0.88f );
		CHECK( s1 > s0 );
		CHECK( std::max( { subRed.x, subRed.y, subRed.z } ) < std::max( { rawRed.x, rawRed.y, rawRed.z } ) );

		CHECK( mgdLumaRec709( subBlue ) < mgdLumaRec709( rawBlue ) * 0.88f );
		CHECK( std::max( { subBlue.x, subBlue.y, subBlue.z } ) < 0.86f );

		// Neutral grey axis MUST remain strictly invariant!
		CHECK_NEAR( subGrey.x, 0.50f, 1.0e-5f );
		CHECK_NEAR( subGrey.y, 0.50f, 1.0e-5f );
		CHECK_NEAR( subGrey.z, 0.50f, 1.0e-5f );
	}

	// 3D. 6-Vector Hue Curves proof (shift Green hue & boost Yellow sat while leaving Red untouched).
	{
		MasterGafferAndDiEngine diEng( baseCfg );
		DiGradeUniforms u = makeNeutralDiGradeUniforms( baseCfg, 2u, 1u );
		u.flags = kDiFlagEnabled | kDiFlagEnableHueCurves;
		u.hueVsHue[2] = +25.0f; // Shift Green (120 deg) +25 deg toward teal
		u.hueVsSat[1] = 1.35f;  // Boost Yellow (60 deg) saturation

		DiPixelInputGpu pxG{};
		pxG.sceneLinearRgb = mgdMakeVec3( 0.15f, 0.65f, 0.15f );
		DiPixelInputGpu pxR{};
		pxR.sceneLinearRgb = mgdMakeVec3( 0.65f, 0.15f, 0.15f );

		const MgdVec3 outG = diEng.evalDiPixelSingleCpu( pxG, u ).gradedLinearRgb;
		const MgdVec3 outR = diEng.evalDiPixelSingleCpu( pxR, u ).gradedLinearRgb;
		float hG = 0.0f, sG = 0.0f, vG = 0.0f;
		mgdRgbToHsv( outG, hG, sG, vG );
		CHECK_NEAR( hG, 145.0f, 0.5f );
		CHECK_NEAR( outR.x, 0.65f, 1.0e-4f );
		CHECK_NEAR( outR.y, 0.15f, 1.0e-4f );
	}

	// 3E. Dolby Vision L1/L2 Trim Pass: 1000-nit HDR cleanly trimmed to 100-nit SDR!
	{
		MasterGafferAndDiEngine diEng( baseCfg );
		DiGradeUniforms u = makeNeutralDiGradeUniforms( baseCfg, 6u, 1u );
		u.flags = kDiFlagEnabled | kDiFlagEnableDolbyTrim;
		u.hdrMaxCllNits = 1000.0f;
		u.hdrTargetDisplayNits = 100.0f;
		u.dolbyL1MinMaxAvg[0] = 0.0f;
		u.dolbyL1MinMaxAvg[1] = 1000.0f;
		u.dolbyL1MinMaxAvg[2] = 180.0f;

		auto trim = [&]( MgdVec3 c ) {
			DiPixelInputGpu px{};
			px.sceneLinearRgb = c;
			return diEng.evalDiPixelSingleCpu( px, u ).gradedLinearRgb;
		};

		const float y18 = mgdLumaRec709( trim( mgdMakeVec3( 0.18f, 0.18f, 0.18f ) ) );
		const float y70 = mgdLumaRec709( trim( mgdMakeVec3( 0.70f, 0.70f, 0.70f ) ) );
		const float y200 = mgdLumaRec709( trim( mgdMakeVec3( 2.00f, 2.00f, 2.00f ) ) );
		const float y500 = mgdLumaRec709( trim( mgdMakeVec3( 5.00f, 5.00f, 5.00f ) ) );
		const float y1000 = mgdLumaRec709( trim( mgdMakeVec3( 10.00f, 10.00f, 10.00f ) ) );
		const MgdVec3 satHdr = trim( mgdMakeVec3( 10.0f, 2.0f, 1.0f ) );

		// Diffuse midtones preserved 1:1!
		CHECK_NEAR( y18, 0.18f, 1.0e-4f );
		CHECK_NEAR( y70, 0.70f, 1.0e-4f );
		// Monotonic highlight compression strictly <= 1.0 (100 nits SDR ceiling, zero hard clip!).
		CHECK( y70 < y200 && y200 < y500 && y500 < y1000 && y1000 <= 1.0001f );
		CHECK( y1000 > 0.95f );
		CHECK( satHdr.x <= 1.0001f && satHdr.y <= 1.0001f && satHdr.z <= 1.0001f );
		CHECK( satHdr.x > satHdr.y && satHdr.y > satHdr.z );

		// Creative L2 shadow lift raises shadows cleanly while STILL respecting 100-nit ceiling!
		u.dolbyL2TrimLiftGainSat[0] = 0.18f;
		const float y18Lifted = mgdLumaRec709( trim( mgdMakeVec3( 0.18f, 0.18f, 0.18f ) ) );
		const float y1000Lifted = mgdLumaRec709( trim( mgdMakeVec3( 10.0f, 10.0f, 10.0f ) ) );
		CHECK( y18Lifted > y18 + 0.01f );
		CHECK( y1000Lifted <= 1.0001f );
	}

	std::printf( "[PASS] Suite 3: 3D World-Tracked Power Window, Sin City Chroma Qualifier, "
				 "Subtractive Film Density (grey-invariant, zero clip), 6-Vector Hue Curves & "
				 "Dolby Vision L1/L2 (1000->100 nit) verified\n" );
}

// ============================================================================
// SUITE 4: Live Metal 3.1 GPU Execution + Waveform / Parade / Vectorscope /
//          CIE-1931 / False-Color IRE Scopes + CPU <-> GPU Parity (< 1e-4) +
//          0 Steady-State Allocations + 0 NaN/Inf + VRAM < 8 MiB
// ============================================================================
void suite4MetalGpuParityScopesZeroAllocAndNaNAudit( const MasterGafferAndDiConfig& baseCfg ) {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		CHECK( gpu != nil );
		if ( gpu == nil ) {
			return;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		CHECK( queue != nil );

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath = root / "Engine" / "Render" / "Lighting" / "CinemaFrontier" /
								"MasterGafferGripAndDiColorFinishing.h";
		const auto metalPath = root / "Engine" / "Render" / "Lighting" / "CinemaFrontier" /
							   "MasterGafferGripAndDiColorFinishing.metal";
		const std::string mergedSrc = loadMergedMetalSource(
			headerPath, metalPath, "#include \"MasterGafferGripAndDiColorFinishing.h\"" );

		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
		opts.mathMode = MTLMathModeSafe;
		NSError* err = nil;
		id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:mergedSrc.c_str()]
											   options:opts
												 error:&err];
		if ( lib == nil ) {
			std::cerr << "[FAIL] Metal 3.1 compile error: "
					  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
			++gFailures;
			return;
		}
		if ( err != nil ) {
			std::cerr << "[FAIL] Metal 3.1 emitted warning (-Werror): "
					  << err.localizedDescription.UTF8String << "\n";
			++gFailures;
			return;
		}

		// Disabled GPU engine allocates 0 VRAM bytes.
		{
			MasterGafferAndDiConfig disCfg = baseCfg;
			disCfg.enabled = false;
			MasterGafferAndDiGpuEngine disGpu;
			disGpu.init( gpu, queue, lib, disCfg );
			CHECK( !disGpu.isEnabled() );
			CHECK( disGpu.vramBytesAllocated() == 0ull );
		}

		// Enabled GPU engine VRAM audit (< 8 MiB!).
		MasterGafferAndDiGpuEngine gpuEng;
		gpuEng.init( gpu, queue, lib, baseCfg );
		CHECK( gpuEng.isEnabled() );
		CHECK( gpuEng.vramBytesAllocated() > 0ull );
		CHECK( gpuEng.vramBytesAllocated() < 8ull * 1024ull * 1024ull );
		CHECK( gpuEng.vramBytesAllocated() <= uint64_t( baseCfg.budgets.maxVramBudgetBytes ) );

		// Build rich Cinema Frontier stage on host exercising ALL features simultaneously.
		MasterGafferAndDiEngine host( baseCfg );

		// 3 practicals + 1 motivated helper.
		CHECK( host.registerPractical( makePracticalEmitter( mgdMakeVec3( 1.5f, 2.2f, 2.6f ), 640.0f,
															 mgdMakeVec3( 1.0f, 0.94f, 0.86f ) ) ) !=
			   kMgdInvalidIndex );
		CHECK( host.registerPractical( makePracticalEmitter(
				   mgdMakeVec3( -2.0f, -1.8f, 3.1f ), 420.0f, mgdMakeVec3( 0.82f, 0.91f, 1.0f ), 0.30f,
				   kPracticalFlagEnabled | kPracticalFlagDirectional, mgdMakeVec3( 0.5f, 0.5f, -0.7f ) ) ) !=
			   kMgdInvalidIndex );
		CHECK( host.registerPractical( makePracticalEmitter(
				   mgdMakeVec3( 1.8f, 1.2f, 2.0f ), 500.0f, mgdMakeVec3( 1.0f, 0.98f, 0.95f ), 0.25f,
				   kPracticalFlagEnabled | kPracticalFlagMotivatedHelper ) ) != kMgdInvalidIndex );

		// All 7 physical grip hardware modifier kinds!
		CHECK( host.registerGripModifier( makeGripHardwareModifier(
				   kGripSilk20x20, mgdMakeVec3( 0.7f, 1.1f, 2.1f ), mgdMakeVec3( -0.5f, -0.7f, -0.5f ),
				   mgdMakeVec3( 1.0f, 0.0f, 0.0f ), mgdMakeVec2( 1.5f, 1.5f ), 0.75f ) ) != kMgdInvalidIndex );
		CHECK( host.registerGripModifier( makeGripHardwareModifier(
				   kGripMuslinBookLight, mgdMakeVec3( 0.9f, 0.9f, 1.9f ), mgdMakeVec3( -0.6f, -0.8f, 0.0f ),
				   mgdMakeVec3( 0.0f, 0.0f, 1.0f ), mgdMakeVec2( 1.0f, 1.0f ), 0.5f, 0.0f, 0.7f, 1.0f, 0.0f,
				   0.70f ) ) != kMgdInvalidIndex );
		CHECK( host.registerGripModifier( makeGripNegativeFillFloppy(
				   mgdMakeVec3( 0.4f, -1.0f, 1.6f ), mgdMakeVec3( -0.35f, 0.94f, 0.0f ),
				   mgdMakeVec2( 1.2f, 1.2f ), 0.92f, true ) ) != kMgdInvalidIndex );
		CHECK( host.registerGripModifier( makeGripHardwareModifier(
				   kGripEggCrateGrid, mgdMakeVec3( -1.0f, -0.9f, 2.4f ), mgdMakeVec3( 0.5f, 0.5f, -0.7f ),
				   mgdMakeVec3( 0.7f, -0.7f, 0.0f ), mgdMakeVec2( 1.2f, 1.2f ), 0.0f, 0.0f,
				   35.0f * kMgdDegToRad ) ) != kMgdInvalidIndex );
		CHECK( host.registerGripModifier( makeGripHardwareModifier(
				   kGripCucolorisFoliage, mgdMakeVec3( 0.5f, 0.7f, 2.2f ), mgdMakeVec3( 0.0f, 0.0f, -1.0f ),
				   mgdMakeVec3( 1.0f, 0.0f, 0.0f ), mgdMakeVec2( 1.6f, 1.6f ), 0.0f, 0.0f, 0.7f, 2.4f, 0.3f,
				   0.0f, 0.1f, static_cast<uint16_t>( kGripFlagEnabled | kGripFlagAnimatedCookie ) ) ) !=
			   kMgdInvalidIndex );
		CHECK( host.registerGripModifier( makeGripHardwareModifier(
				   kGripCucolorisBlinds, mgdMakeVec3( -0.8f, 0.8f, 2.0f ), mgdMakeVec3( 0.7f, -0.7f, 0.0f ),
				   mgdMakeVec3( 0.0f, 0.0f, 1.0f ), mgdMakeVec2( 1.2f, 1.2f ), 0.0f, 0.0f, 0.7f, 3.0f, 0.15f ) ) !=
			   kMgdInvalidIndex );
		CHECK( host.registerGripModifier( makeGripHardwareModifier(
				   kGripHazerPlume, mgdMakeVec3( 0.0f, 0.0f, 1.5f ), mgdMakeVec3( 0.0f, 0.0f, 1.0f ),
				   mgdMakeVec3( 1.0f, 0.0f, 0.0f ), mgdMakeVec2( 2.2f, 2.2f ), 0.0f, 0.0f, 0.7f, 1.0f, 0.0f,
				   0.18f ) ) != kMgdInvalidIndex );

		// 2 motorized moving-head fixtures.
		const uint32_t mh0 = host.registerMovingHead( makeMovingHeadFixture(
			mgdMakeVec3( 2.5f, 0.0f, 4.2f ), 2.9f, -0.95f, 2.5f, 2.0f, mgdMakeVec3( 900.0f, 820.0f, 700.0f ),
			36.0f * kMgdDegToRad, 0.85f, 0.90f, 0.0f, 1u, 3u, 0.15f ) );
		const uint32_t mh1 = host.registerMovingHead( makeMovingHeadFixture(
			mgdMakeVec3( -2.2f, 1.5f, 4.0f ), -0.55f, -0.85f, 2.5f, 2.0f, mgdMakeVec3( 420.0f, 680.0f, 950.0f ),
			42.0f * kMgdDegToRad, 1.0f, 0.75f, 4.0f, 2u, 1u, 0.25f,
			kMovingHeadFlagEnabled | kMovingHeadFlagStrobeSmooth ) );
		CHECK( mh0 != kMgdInvalidIndex && mh1 != kMgdInvalidIndex );
		CHECK( host.setMovingHeadTarget( mh0, 3.05f, -1.02f ) );
		CHECK( host.setMovingHeadTarget( mh1, -0.45f, -0.90f ) );

		// 2 3D Power Windows + 1 Chroma Qualifier.
		CHECK( host.registerPowerWindow3D( makePowerWindow3D(
				   mgdMakeVec3( 0.0f, 0.0f, 1.65f ), mgdMakeVec3( 0.65f, 0.65f, 0.65f ), 0.25f, +0.45f,
				   +0.08f, +0.10f, +350.0f ) ) != kMgdInvalidIndex );
		CHECK( host.registerPowerWindow3D( makePowerWindow3D(
				   mgdMakeVec3( 1.8f, -1.2f, 1.20f ), mgdMakeVec3( 0.80f, 0.60f, 0.70f ), 0.30f, -0.35f,
				   0.0f, -0.15f, -450.0f, false, mgdMakeVec4( 0.0f, 0.0f, 0.3826834f, 0.9238795f ),
				   kPowerWindowBox ) ) != kMgdInvalidIndex );
		CHECK( host.registerChromaQualifier( makeChromaQualifier(
				   120.0f, 28.0f, 0.35f, 1.0f, 0.04f, 0.95f, 0.12f, 0.72f, +12.0f, 0.95f ) ) !=
			   kMgdInvalidIndex );

		// Build 1024 gaffer surface queries & 128x128 = 16,384 DI frame pixels (covering shadows, skin tones,
		// saturated primaries, bright HDR highlights, and 3D tracked positions!).
		constexpr uint32_t kGafferN = 1024u;
		std::vector<GafferSurfaceSampleGpu> gafferSamples( kGafferN );
		for ( uint32_t i = 0u; i < kGafferN; ++i ) {
			const float u = float( i % 32u ) / 31.0f;
			const float v = float( i / 32u ) / 31.0f;
			const float ang = ( u - 0.5f ) * kMgdTwoPi;
			gafferSamples[i].worldPos = mgdMakeVec3( ( u - 0.5f ) * 3.0f, ( v - 0.5f ) * 3.0f,
													 0.6f + 1.4f * std::fabs( std::sin( float( i ) * 0.19f ) ) );
			gafferSamples[i].normal = mgdNormalize3(
				mgdMakeVec3( std::cos( ang ), std::sin( ang ), 0.25f + 0.5f * v ),
				mgdMakeVec3( 0.0f, 0.0f, 1.0f ) );
			gafferSamples[i].roughness = 0.2f + 0.6f * u;
			gafferSamples[i].ambientFillLux = 12.0f + 20.0f * v;
			gafferSamples[i].viewDir = mgdMakeVec3( 1.0f, 0.0f, 0.0f );
		}

		constexpr uint32_t kVpW = 128u;
		constexpr uint32_t kVpH = 128u;
		constexpr uint32_t kPixelN = kVpW * kVpH;
		std::vector<DiPixelInputGpu> diPixels( kPixelN );
		for ( uint32_t y = 0u; y < kVpH; ++y ) {
			for ( uint32_t x = 0u; x < kVpW; ++x ) {
				const uint32_t idx = y * kVpW + x;
				const float fx = float( x ) / float( kVpW - 1u );
				const float fy = float( y ) / float( kVpH - 1u );
				DiPixelInputGpu px{};
				px.worldPos = mgdMakeVec3( ( fx - 0.5f ) * 4.0f, ( fy - 0.5f ) * 3.0f, 1.0f + fy );
				px.alphaOrMask = 1.0f;
				px.pixelFlags = kDiPixelFlagHasWorldPos;

				if ( y < 16u ) {
					// Crushed deep shadow band (< 1 IRE)
					px.sceneLinearRgb = mgdMakeVec3( 0.0002f, 0.0002f, 0.0003f );
				} else if ( y < 56u ) {
					// Calibrated cinema skin-tone band (~56-65 IRE, strictly inside [52..70] IRE)
					px.sceneLinearRgb = mgdMakeVec3( 0.34f + 0.04f * fx, 0.25f + 0.03f * fx, 0.19f + 0.02f * fx );
				} else if ( y < 96u ) {
					// Rich chromatic primaries (Red, Green, Blue, Yellow)
					const float hue = fx * 360.0f;
					px.sceneLinearRgb = mgdHsvToRgb( hue, 0.85f, 0.30f + 0.14f * fy );
				} else {
					// High dynamic range 150..1000 nit stepped specular bands (cleanly off exact IRE knife-edges)
					const uint32_t band = ( x * 4u ) / kVpW;
					const float nitsScale =
						( band == 0u ) ? 1.5f : ( ( band == 1u ) ? 3.5f : ( ( band == 2u ) ? 7.0f : 10.0f ) );
					px.sceneLinearRgb = mgdMakeVec3( nitsScale, nitsScale * 0.94f, nitsScale * 0.86f );
				}
				diPixels[idx] = px;
			}
		}

		DiGradeUniforms diU = makeNeutralDiGradeUniforms( baseCfg, kVpW, kVpH );
		diU.liftRgb = mgdMakeVec3( -0.001f, -0.001f, -0.001f );
		diU.gammaRgb = mgdMakeVec3( 1.02f, 1.00f, 0.98f );
		diU.gainRgb = mgdMakeVec3( 1.03f, 1.00f, 0.99f );
		diU.hueVsHue[2] = +10.0f;
		diU.hueVsSat[0] = 1.08f;
		diU.subtractiveDensityStrength = 0.45f;
		diU.hdrMaxCllNits = 1000.0f;
		diU.hdrTargetDisplayNits = 100.0f;
		diU.dolbyL1MinMaxAvg[0] = 0.0f;
		diU.dolbyL1MinMaxAvg[1] = 1000.0f;
		diU.dolbyL1MinMaxAvg[2] = 185.0f;
		diU.dolbyL2TrimLiftGainSat[0] = 0.0f;
		diU.dolbyL2TrimLiftGainSat[1] = 0.02f;
		diU.dolbyL2TrimLiftGainSat[2] = 0.05f;
		diU.falseColorEnable = 0u;

		// Pre-allocate CPU output buffers BEFORE zero-alloc steady-state probe!
		std::vector<GafferSurfaceLightingResultGpu> cpuGafferOut( kGafferN );
		std::vector<DiPixelOutputGpu> cpuDiOut( kPixelN );
		TechnicalScopesSummaryGpu cpuScopeSummary{};
		PortraitGoalSolution steadyPortraitSol{};

		PortraitGoalRequest steadyReq{};
		steadyReq.subjectHeadPos = mgdMakeVec3( 0.0f, 0.0f, 1.65f );
		steadyReq.subjectForward = mgdMakeVec3( 1.0f, 0.0f, 0.0f );
		steadyReq.cameraPos = mgdMakeVec3( 2.8f, 0.0f, 1.65f );
		steadyReq.ambientFillLux = 22.0f;
		steadyReq.style = kPortraitRembrandt;
		steadyReq.targetKeyToFillRatio = 4.0f;
		steadyReq.desiredKeyLux = 160.0f;

		// Zero steady-state heap allocation proof across ALL host solvers!
		uint64_t steadyAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			host.stepMovingHeads( 1.0f / 60.0f );
			host.evalGafferSurfaceBatchCpu( gafferSamples, cpuGafferOut, 0.85f, true );
			steadyPortraitSol = host.solvePortraitLightingGoal( steadyReq, 0.85f );
			host.evalDiPixelsBatchCpu( diPixels, cpuDiOut, diU );
			cpuScopeSummary = host.accumulateTechnicalScopesCpu( cpuDiOut, diU );
			steadyAllocs = probe.allocations();
		}
		CHECK( steadyAllocs == 0ull );
		CHECK( steadyPortraitSol.converged == 1u );

		// Upload host scene & dispatch all 3 live Metal 3.1 compute kernels!
		gpuEng.uploadFromHost( host );
		const GafferEvalUniforms gafferU = host.buildGafferUniforms( kGafferN, 0.85f, true );
		const double msGaffer = gpuEng.dispatchGafferEval( gafferU, gafferSamples );
		const double msDiAndScopes =
			gpuEng.dispatchDiGradeAndScopes( host.prepareDiUniforms( diU, kPixelN ), diPixels );

		// 1. Verify gafferEvalGripAndMovingHeads CPU <-> GPU parity (< 1e-4) & 0 NaN/Inf.
		const auto gpuGafferOut = gpuEng.gafferResultsSpan();
		CHECK( gpuGafferOut.size() == cpuGafferOut.size() );
		float maxGafferErr = 0.0f;
		uint32_t activeNegFillCount = 0u;
		uint32_t activeMovingHeadCount = 0u;
		for ( size_t i = 0u; i < cpuGafferOut.size(); ++i ) {
			const auto& c = cpuGafferOut[i];
			const auto& g = gpuGafferOut[i];
			CHECK( isFinite3( g.directIrradianceRgb ) && std::isfinite( g.totalIlluminanceLux ) &&
				   isFinite3( g.ambientAfterNegFillRgb ) && std::isfinite( g.negativeFillOcclusion01 ) &&
				   isFinite3( g.bounceAndHazeRgb ) && std::isfinite( g.effectiveSoftness01 ) &&
				   std::isfinite( g.cookieTransmission01 ) && std::isfinite( g.movingHeadLux ) );
			if ( g.negativeFillOcclusion01 > 0.05f ) {
				++activeNegFillCount;
			}
			if ( g.movingHeadLux > 0.5f ) {
				++activeMovingHeadCount;
			}
			maxGafferErr = std::max( maxGafferErr, relDiff( c.directIrradianceRgb.x, g.directIrradianceRgb.x ) );
			maxGafferErr = std::max( maxGafferErr, relDiff( c.directIrradianceRgb.y, g.directIrradianceRgb.y ) );
			maxGafferErr = std::max( maxGafferErr, relDiff( c.directIrradianceRgb.z, g.directIrradianceRgb.z ) );
			maxGafferErr = std::max( maxGafferErr, relDiff( c.totalIlluminanceLux, g.totalIlluminanceLux ) );
			maxGafferErr =
				std::max( maxGafferErr, relDiff( c.ambientAfterNegFillRgb.x, g.ambientAfterNegFillRgb.x ) );
			maxGafferErr =
				std::max( maxGafferErr, relDiff( c.ambientAfterNegFillRgb.y, g.ambientAfterNegFillRgb.y ) );
			maxGafferErr =
				std::max( maxGafferErr, relDiff( c.ambientAfterNegFillRgb.z, g.ambientAfterNegFillRgb.z ) );
			maxGafferErr =
				std::max( maxGafferErr, std::fabs( c.negativeFillOcclusion01 - g.negativeFillOcclusion01 ) );
			maxGafferErr = std::max( maxGafferErr, relDiff( c.bounceAndHazeRgb.x, g.bounceAndHazeRgb.x ) );
			maxGafferErr = std::max( maxGafferErr, relDiff( c.bounceAndHazeRgb.y, g.bounceAndHazeRgb.y ) );
			maxGafferErr = std::max( maxGafferErr, relDiff( c.bounceAndHazeRgb.z, g.bounceAndHazeRgb.z ) );
			maxGafferErr = std::max( maxGafferErr, std::fabs( c.effectiveSoftness01 - g.effectiveSoftness01 ) );
			maxGafferErr =
				std::max( maxGafferErr, std::fabs( c.cookieTransmission01 - g.cookieTransmission01 ) );
			maxGafferErr = std::max( maxGafferErr, relDiff( c.movingHeadLux, g.movingHeadLux ) );
		}
		CHECK( activeNegFillCount > 0u );
		CHECK( activeMovingHeadCount > 0u );
		CHECK( maxGafferErr < 1.0e-4f );

		// 2. Verify diApplyGradeWindowsAndQualifiers CPU <-> GPU parity (< 1e-4) & 0 NaN/Inf.
		const auto gpuDiOut = gpuEng.diOutputsSpan();
		CHECK( gpuDiOut.size() == cpuDiOut.size() );
		float maxDiErr = 0.0f;
		for ( size_t i = 0u; i < cpuDiOut.size(); ++i ) {
			const auto& c = cpuDiOut[i];
			const auto& g = gpuDiOut[i];
			CHECK( isFinite3( g.gradedLinearRgb ) && std::isfinite( g.lumaIre ) &&
				   isFinite3( g.displayPreviewRgb ) );
			maxDiErr = std::max( maxDiErr, relDiff( c.gradedLinearRgb.x, g.gradedLinearRgb.x ) );
			maxDiErr = std::max( maxDiErr, relDiff( c.gradedLinearRgb.y, g.gradedLinearRgb.y ) );
			maxDiErr = std::max( maxDiErr, relDiff( c.gradedLinearRgb.z, g.gradedLinearRgb.z ) );
			maxDiErr = std::max( maxDiErr, relDiff( c.lumaIre, g.lumaIre ) );
			maxDiErr = std::max( maxDiErr, std::fabs( c.displayPreviewRgb.x - g.displayPreviewRgb.x ) );
			maxDiErr = std::max( maxDiErr, std::fabs( c.displayPreviewRgb.y - g.displayPreviewRgb.y ) );
			maxDiErr = std::max( maxDiErr, std::fabs( c.displayPreviewRgb.z - g.displayPreviewRgb.z ) );
		}
		CHECK( maxDiErr < 1.0e-4f );

		// 3. Verify diAccumulateTechnicalScopes: Summary + Waveform + RGB Parade + Vectorscope + CIE-1931!
		const TechnicalScopesSummaryGpu gpuSum = gpuEng.scopeSummary();
		CHECK( std::isfinite( gpuSum.minLumaIre ) && std::isfinite( gpuSum.maxLumaIre ) &&
			   std::isfinite( gpuSum.meanLumaIre ) && std::isfinite( gpuSum.peakCllNits ) &&
			   std::isfinite( gpuSum.fallNits ) );
		CHECK( gpuSum.totalPixels == kPixelN );
		CHECK( gpuSum.crushedShadowPixels > 0u );
		CHECK( gpuSum.falseColorSkinTonePixels > 0u );
		CHECK( gpuSum.peakCllNits <= 100.05f ); // Dolby L1/L2 trimmed 1000-nit ramp cleanly to 100-nit SDR!

		const float maxScopeErr = std::max(
			{ relDiff( cpuScopeSummary.minLumaIre, gpuSum.minLumaIre ),
			  relDiff( cpuScopeSummary.maxLumaIre, gpuSum.maxLumaIre ),
			  relDiff( cpuScopeSummary.meanLumaIre, gpuSum.meanLumaIre ),
			  relDiff( cpuScopeSummary.peakCllNits, gpuSum.peakCllNits ),
			  relDiff( cpuScopeSummary.fallNits, gpuSum.fallNits ) } );
		CHECK( maxScopeErr < 1.0e-4f );
		CHECK( cpuScopeSummary.totalPixels == gpuSum.totalPixels );
		CHECK( std::abs( int64_t( cpuScopeSummary.clippedHighlightPixels ) -
						 int64_t( gpuSum.clippedHighlightPixels ) ) <= 4 );
		CHECK( std::abs( int64_t( cpuScopeSummary.crushedShadowPixels ) -
						 int64_t( gpuSum.crushedShadowPixels ) ) <= 4 );
		CHECK( std::abs( int64_t( cpuScopeSummary.outOfRec709GamutPixels ) -
						 int64_t( gpuSum.outOfRec709GamutPixels ) ) <= 4 );
		CHECK( std::abs( int64_t( cpuScopeSummary.falseColorSkinTonePixels ) -
						 int64_t( gpuSum.falseColorSkinTonePixels ) ) <= 4 );

		// Verify total conservation & CPU <-> GPU histogram agreement across all 4 technical scopes!
		auto verifyScopeHistogram = []( std::span<const uint32_t> cpuBins, std::span<const uint32_t> gpuBins,
										uint64_t expectedSum ) {
			CHECK( cpuBins.size() == gpuBins.size() );
			uint64_t sumGpu = 0ull;
			uint64_t l1Diff = 0ull;
			for ( size_t i = 0u; i < gpuBins.size(); ++i ) {
				sumGpu += gpuBins[i];
				const int64_t d = int64_t( cpuBins[i] ) - int64_t( gpuBins[i] );
				l1Diff += uint64_t( d < 0 ? -d : d );
			}
			CHECK( sumGpu == expectedSum );
			// Allow at most negligible 1-ULP bin-edge rounding (< 0.1% of pixels).
			CHECK( l1Diff <= expectedSum / 1000ull );
		};

		verifyScopeHistogram( host.cpuWaveformBins(), gpuEng.waveformBinsSpan(), kPixelN );
		verifyScopeHistogram( host.cpuParadeBins(), gpuEng.paradeBinsSpan(), 3ull * kPixelN );
		verifyScopeHistogram( host.cpuVectorscopeBins(), gpuEng.vectorscopeBinsSpan(), kPixelN );
		verifyScopeHistogram( host.cpuCie1931Bins(), gpuEng.cie1931BinsSpan(), kPixelN );

		// 3B. Verify False-Color IRE Monitor Overlay live on GPU (crushed=purple, skin=pink, clip=red).
		{
			DiGradeUniforms fcU = diU;
			fcU.falseColorEnable = 1u;
			std::vector<DiPixelInputGpu> fcProbes( 3u );
			fcProbes[0].sceneLinearRgb = mgdMakeVec3( 0.0001f, 0.0001f, 0.0001f ); // Crushed -> purple
			fcProbes[0].pixelFlags = 0u;
			fcProbes[1].sceneLinearRgb = mgdMakeVec3( 0.34f, 0.28f, 0.24f ); // Skin ~58 IRE -> pink
			fcProbes[1].pixelFlags = 0u;
			fcProbes[2].sceneLinearRgb = mgdMakeVec3( 9.5f, 9.5f, 9.5f ); // ~99.6 IRE -> red clip warning
			fcProbes[2].pixelFlags = 0u;
			(void)gpuEng.dispatchDiGradeAndScopes( host.prepareDiUniforms( fcU, 3u ), fcProbes );
			const auto fcOut = gpuEng.diOutputsSpan();
			CHECK( fcOut.size() == 3u );
			if ( fcOut.size() == 3u ) {
				// Crushed purple (B > R > G)
				CHECK( fcOut[0].displayPreviewRgb.z > fcOut[0].displayPreviewRgb.x &&
					   fcOut[0].displayPreviewRgb.x > fcOut[0].displayPreviewRgb.y );
				// Skin tone pink (R > B > G)
				CHECK( fcOut[1].displayPreviewRgb.x > fcOut[1].displayPreviewRgb.z &&
					   fcOut[1].displayPreviewRgb.z > fcOut[1].displayPreviewRgb.y );
				// Highlight clip red (R >> G, B)
				CHECK( fcOut[2].displayPreviewRgb.x > 0.90f && fcOut[2].displayPreviewRgb.y < 0.20f );
			}
		}

		std::printf( "[PASS] Suite 4: Metal 3.1 GPU (%s) VRAM=%.2f MiB (< 8 MiB) | 0 steady-state allocs | "
					 "parity maxErr: gaffer=%.2e (%.3fms), di=%.2e, scopes=%.2e (%.3fms) | "
					 "IRE [%.1f..%.1f] mean=%.1f peak=%.1f nits skinPx=%u\n",
					 gpu.name.UTF8String, double( gpuEng.vramBytesAllocated() ) / ( 1024.0 * 1024.0 ),
					 maxGafferErr, msGaffer, maxDiErr, maxScopeErr, msDiAndScopes, gpuSum.minLumaIre,
					 gpuSum.maxLumaIre, gpuSum.meanLumaIre, gpuSum.peakCllNits, gpuSum.falseColorSkinTonePixels );
	}
}

} // namespace

int main() {
	try {
		MasterGafferAndDiConfig baseCfg{};
		suite0AbiConfigOverridesAndDisabled( baseCfg );
		suite1MotivatedLightingNegativeFillAndMovingHeads( baseCfg );
		suite2PortraitLightingGoalSeeker( baseCfg );
		suite3DiColorFinishingPipeline( baseCfg );
		suite4MetalGpuParityScopesZeroAllocAndNaNAudit( baseCfg );
	} catch ( const std::exception& ex ) {
		std::cerr << "[EXCEPTION] " << ex.what() << "\n";
		return 1;
	}

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] MasterGafferGripAndDiColorFinishingTest failed with " << gFailures
				  << " failure(s).\n";
		return 1;
	}
	std::cout << "[ALL PASS] MasterGafferGripAndDiColorFinishingTest (Suites 0-4) passed with 0 failures!\n";
	return 0;
}
