// ============================================================================
// Comprehensive Audit Proof Test for OrraMetal Event-Time, AI Decisions &
// Frontier GPU Crowd Simulation (`Saved/OrraMetal/Integration/NeonSupervision/Time.md`)
//
// Pure C++20 / Objective-C++ (-std=c++20 -Wall -Wextra -Werror) + Metal 3.1:
//   Suite A: SocialMemory exact per-inhabitant elapsed time (exact Time.md
//            alternating 1/30 s + 1/60 s 20-pair counterexample: slots 0 & 1
//            both lose exact 0.06 fear, NOT 0.08 vs 0.04!), settle-before-tier-
//            change round-trip accuracy, frozen rumor propagation invariance
//            across all 6 inhabitant permutations (zero same-round double-hop),
//            and 0 steady-state hot-path allocations.
//   Suite B: HearingSense dt == 0 preservation & same-time actionability,
//            EventBus::tryPublish saturation/unregistered failure accounting +
//            FIFO pending retention & zero-loss flush, SensoryCortex tryPeek +
//            per-accepted-item cursor advancement preserving unprocessed tail
//            under staging saturation + invalid vs saturation separation, and
//            0 steady-state hot-path allocations.
//   Suite C: Perception held-rate vs discrete-impulse tick-rate invariance
//            across 30/60/120/240 Hz (exact Time.md line 12 1.0/s vs 0.025
//            counterexample: zero winner inversion, both beliefs retained,
//            closed-form awareness match + mid-tick impulse timestamp),
//            Reopened Bug #87 Sight.cpp 15/15 preservation, and 0 allocs.
//   Suite D: GpuMassiveCrowdSim on live Apple M5 Max Metal 3.1 proving
//            bit-identical deterministic overfull-cell neighbor sorting (both
//            cnt = 128 SRAM and cnt = 640 device-memory Batcher Odd-Even
//            Mergesort), deterministic capped hero promotion selection before
//            marking (8/64 matching exact CPU reference across repeated GPU
//            runs), dt == 0.0f exact zero-motion invariance + one-shot threat
//            consumed once + threat/demotion capacity loss reporting,
//            completion-boundary ID map swap (uncommitted/failed command
//            buffer leaves published ID map untouched), and 0 C++ hot allocs.
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/AI/CrowdSteering.hpp"
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/Senses/HearingSense.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/SocialMemory.hpp"
#include "Engine/API/AiAndGameplayStudio.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <new>
#include <numeric>
#include <span>
#include <string>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gTrackedAllocs{ 0u };

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	if ( void* p = std::malloc( sz ? sz : 1u ) )
		return p;
	throw std::bad_alloc();
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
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

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max( std::size_t( al ), sizeof( void* ) );
	const std::size_t rounded = ( std::max<std::size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) == 0 && p )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::ai;
using namespace engine::ai::senses;
using namespace engine::ai::frontier;
using namespace engine::core;
using namespace engine::ecs;
using namespace engine::events;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "[FAIL] AiTimeAndCrowdAuditTest: %s\n", msg );
		std::exit( 1 );
	}
}

void requireNear( double actual, double expected, double tol, const char* msg ) {
	if ( !std::isfinite( actual ) || std::fabs( actual - expected ) > tol ) {
		std::fprintf( stderr,
					  "[FAIL] AiTimeAndCrowdAuditTest: %s (actual=%.8f, expected=%.8f, tol=%.8f)\n", msg,
					  actual, expected, tol );
		std::exit( 1 );
	}
}

template <class Fn> uint64_t measureAllocs( Fn&& fn ) {
	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gTrackedAllocs.load( std::memory_order_seq_cst );
}

std::string readTextFile( const std::string& relPath ) {
	std::ifstream f( "OrraMetal/" + relPath );
	if ( !f )
		f.open( relPath );
	require( bool( f ), ( "Unable to open source file: " + relPath ).c_str() );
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

id<MTLLibrary> compileCrowdMetalLib( id<MTLDevice> gpu ) {
	const std::string src = loadMergedMetalSource( "Engine/AI/Frontier/GpuMassiveCrowdSim.h",
												   "Engine/AI/Frontier/GpuMassiveCrowdSim.metal",
												   "GpuMassiveCrowdSim.h" );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil ) {
		std::fprintf( stderr, "[FAIL] Metal compile error: %s\n",
					  err ? err.localizedDescription.UTF8String : "unknown" );
		std::exit( 1 );
	}
	return lib;
}

// ============================================================================
// Suite A: SocialMemory Exact Per-Inhabitant Time & Frozen Rumor Propagation
// ============================================================================
void testSuiteASocialMemory() {
	// A1. Exact Time.md alternating 1/30 s + 1/60 s 20-pair counterexample!
	{
		ConfigRegistry reg( "OrraMetal" );
		auto cfgRes = SocialMemoryConfig::loadDefaultConfig( reg );
		SocialMemoryConfig cfg = cfgRes ? *cfgRes.value() : SocialMemoryConfig{};
		requireNear( cfg.tier0UpdateHz, 30.0, 1e-6, "social_memory tier0_update_hz must be 30 Hz" );
		requireNear( cfg.baseFearDecayPerSec, 0.06, 1e-6, "social_memory base_fear_decay_per_sec must be 0.06" );

		cfg.maxInhabitants = 32u;
		cfg.maxActiveDetailedNpcs = 16u;
		SocialMemoryWorld world( cfg );

		const uint32_t s0 = world.addInhabitant(
			InhabitantDesc{ 1u, 1u, V3{ 0.f, 0.f, 0.f }, 0.80f, 0.55f, 0.0f }, SimLodTier::Tier0_FullCombat );
		const uint32_t s1 = world.addInhabitant(
			InhabitantDesc{ 2u, 1u, V3{ 2.f, 0.f, 0.f }, 0.80f, 0.55f, 0.0f }, SimLodTier::Tier0_FullCombat );
		require( s0 == 0u && s1 == 1u, "Expected inhabitants in slots 0 and 1" );

		// Seed identical unsaturated positive fear (0.25) on both slots.
		world.recordEpisodicEvent( s0, EpisodicEventKind::WoundTaken, 999u, 1u, V3{}, 1.0f, 0.0f );
		world.recordEpisodicEvent( s1, EpisodicEventKind::WoundTaken, 999u, 2u, V3{}, 1.0f, 0.0f );
		const double initF0 = world.exactFear01( s0 );
		const double initF1 = world.exactFear01( s1 );
		requireNear( initF0, 0.25, 1e-5, "Initial fear on slot 0 must be 0.25" );
		requireNear( initF1, 0.25, 1e-5, "Initial fear on slot 1 must be 0.25" );

		// Run 20 alternating pairs of (1/30 s, 1/60 s) -> exact 1.0 s total elapsed time!
		float simT = 0.0f;
		const float dtA = 1.0f / 30.0f;
		const float dtB = 1.0f / 60.0f;
		for ( int pair = 0; pair < 20; ++pair ) {
			simT += dtA;
			(void)world.tick( dtA, simT, V3{ 0.f, 0.f, 0.f } );
			simT += dtB;
			(void)world.tick( dtB, simT, V3{ 0.f, 0.f, 0.f } );
		}

		requireNear( world.simClockSec(), 1.0, 1e-5, "20 alternating (1/30 + 1/60) pairs must sum to 1.0 s" );
		requireNear( world.lastIntegratedSimSec( s0 ), 1.0, 1e-5, "Slot 0 must integrate up to exact 1.0 s" );
		requireNear( world.lastIntegratedSimSec( s1 ), 1.0, 1e-5, "Slot 1 must integrate up to exact 1.0 s" );

		const double loss0 = initF0 - double( world.exactFear01( s0 ) );
		const double loss1 = initF1 - double( world.exactFear01( s1 ) );
		requireNear( loss0, 0.06, 1e-5, "Slot 0 fear decay over 1.0 s must be exact 0.06 (NOT 0.08!)" );
		requireNear( loss1, 0.06, 1e-5, "Slot 1 fear decay over 1.0 s must be exact 0.06 (NOT 0.04!)" );
		require( world.summary( s0 ).fearQ8 == world.summary( s1 ).fearQ8,
				 "Slots 0 and 1 must produce identical quantized fearQ8" );
	}

	// A2. Settle-before-tier-change round-trip accuracy (Tier 3 -> Tier 0 -> Tier 3)
	{
		SocialMemoryConfig cfg{};
		cfg.maxInhabitants = 16u;
		cfg.maxActiveDetailedNpcs = 16u;
		cfg.tier0RadiusM = 20.0f;
		cfg.tier1RadiusM = 40.0f;
		cfg.tier2RadiusM = 80.0f;
		cfg.lodHysteresisM = 4.0f;
		cfg.baseFearDecayPerSec = 0.06f;

		SocialMemoryWorld world( cfg );
		const uint32_t tierSwitcher = world.addInhabitant(
			InhabitantDesc{ 10u, 1u, V3{ 1000.f, 0.f, 0.f }, 0.80f, 0.55f, 0.0f },
			SimLodTier::Tier3_StatisticalWorld );
		const uint32_t controlT0 = world.addInhabitant(
			InhabitantDesc{ 11u, 1u, V3{ 0.f, 0.f, 0.f }, 0.80f, 0.55f, 0.0f }, SimLodTier::Tier0_FullCombat );

		world.recordEpisodicEvent( tierSwitcher, EpisodicEventKind::WoundTaken, 99u, 10u, V3{}, 1.0f, 0.0f );
		world.recordEpisodicEvent( controlT0, EpisodicEventKind::WoundTaken, 99u, 11u, V3{}, 1.0f, 0.0f );

		const float dt = 1.0f / 60.0f;
		float simT = 0.0f;
		// First 0.50 s: switcher stays in Tier 3 (10 s period, never hits Tier 3 deadline yet), control stays Tier 0.
		for ( int i = 0; i < 30; ++i ) {
			simT += dt;
			(void)world.tick( dt, simT, V3{ 0.f, 0.f, 0.f } );
		}
		// Move switcher close to focal point -> promotes Tier 3 -> Tier 0! Must settle 0.50 s of Tier 3 first!
		world.setPosition( tierSwitcher, V3{ 5.f, 0.f, 0.f } );
		for ( int i = 0; i < 29; ++i ) {
			simT += dt;
			(void)world.tick( dt, simT, V3{ 0.f, 0.f, 0.f } );
		}
		require( world.summary( tierSwitcher ).tier() == SimLodTier::Tier0_FullCombat,
				 "Tier switcher must promote to Tier 0" );
		// Move switcher far away on final tick (t = 1.0 s) -> demotes Tier 0 -> Tier 3, settling final dt first!
		world.setPosition( tierSwitcher, V3{ 1000.f, 0.f, 0.f } );
		simT += dt;
		(void)world.tick( dt, simT, V3{ 0.f, 0.f, 0.f } );
		require( world.summary( tierSwitcher ).tier() == SimLodTier::Tier3_StatisticalWorld,
				 "Tier switcher must demote back to Tier 3" );

		requireNear( double( world.exactFear01( tierSwitcher ) ), double( world.exactFear01( controlT0 ) ), 1e-5,
					 "Tier 3 -> Tier 0 -> Tier 3 round trip must match continuous Tier 0 fear decay exactly" );
	}

	// A3. Frozen rumor propagation invariance across ALL 6 inhabitant slot permutations + zero double-hop!
	{
		struct AgentSpec {
			uint32_t id;
			V3 pos;
			RumorTopic initTopic;
			float initIntensity;
		};
		const std::array<AgentSpec, 3> specs = { {
			{ 101u, V3{ 0.f, 0.f, 0.f }, RumorTopic::PlayerUsesStealth, 0.92f },
			{ 102u, V3{ 10.f, 0.f, 0.f }, RumorTopic::FireHazard, 0.80f }, // Already a carrier, bridges A & C!
			{ 103u, V3{ 20.f, 0.f, 0.f }, RumorTopic::None, 0.0f },		   // Within 12m of B, outside 12m of A!
		} };

		std::array<uint32_t, 3> perm{ 0u, 1u, 2u };
		bool hasRef = false;
		std::array<InhabitantSummary, 3> refRound1{};
		std::array<InhabitantSummary, 3> refRound2{};
		std::vector<RumorSpreadEvent> refEventsR1{};

		do {
			SocialMemoryConfig cfg{};
			cfg.maxInhabitants = 16u;
			cfg.maxActiveDetailedNpcs = 16u;
			cfg.rumorShareRadiusM = 12.0f;
			cfg.tier0RadiusM = 60.0f;
			cfg.tier1RadiusM = 100.0f;
			cfg.tier2RadiusM = 200.0f;
			SocialMemoryWorld world( cfg );
			EventBus bus;
			SocialMemoryWorld::registerEvents( bus );
			auto cur = bus.subscribe<RumorSpreadEvent>();

			std::array<uint32_t, 3> slotByLogical{};
			for ( uint32_t posIdx = 0u; posIdx < 3u; ++posIdx ) {
				const uint32_t li = perm[posIdx];
				const auto& sp = specs[li];
				slotByLogical[li] = world.addInhabitant(
					InhabitantDesc{ sp.id, 1u, sp.pos, 0.80f, 0.55f, 0.0f }, SimLodTier::Tier0_FullCombat );
			}
			for ( uint32_t li = 0u; li < 3u; ++li ) {
				if ( specs[li].initTopic != RumorTopic::None ) {
					world.recordEpisodicEvent( slotByLogical[li], EpisodicEventKind::WitnessedStealth, 999u, 0u,
											   specs[li].pos, specs[li].initIntensity, 0.0f, specs[li].initTopic,
											   true, true );
				}
			}

			// Round 1: B learns PlayerUsesStealth (hop 1), C learns FireHazard (hop 1),
			// C MUST NOT learn PlayerUsesStealth in Round 1 (zero intra-round double-hop!).
			(void)world.tick( 0.05f, 0.05f, V3{ 10.f, 0.f, 0.f }, &bus, 50'000'000ull );
			bus.flush();
			require( world.knowsRumor( slotByLogical[1], RumorTopic::PlayerUsesStealth ),
					 "Round 1: B must learn PlayerUsesStealth from A" );
			require( world.knowsRumor( slotByLogical[2], RumorTopic::FireHazard ),
					 "Round 1: C must learn FireHazard from B" );
			require( !world.knowsRumor( slotByLogical[2], RumorTopic::PlayerUsesStealth ),
					 "Round 1: C must NOT receive same-round double-hop relay of A's rumor through B!" );

			const auto slice = bus.drain<RumorSpreadEvent>( cur );
			std::vector<RumorSpreadEvent> evR1;
			for ( size_t i = 0u; i < slice.size(); ++i )
				evR1.push_back( slice[i].payload );

			std::array<InhabitantSummary, 3> snapR1{};
			for ( uint32_t li = 0u; li < 3u; ++li ) {
				snapR1[li] = world.summary( slotByLogical[li] );
				snapR1[li].detailPoolIdx = 0u; // Ignore pool index, compare semantic state!
			}

			// Round 2: Now B relays PlayerUsesStealth to C at hop 2!
			(void)world.tick( 0.05f, 0.10f, V3{ 10.f, 0.f, 0.f }, &bus, 100'000'000ull );
			require( world.knowsRumor( slotByLogical[2], RumorTopic::PlayerUsesStealth ),
					 "Round 2: C must now learn PlayerUsesStealth at hop 2 from B" );
			std::array<InhabitantSummary, 3> snapR2{};
			for ( uint32_t li = 0u; li < 3u; ++li ) {
				snapR2[li] = world.summary( slotByLogical[li] );
				snapR2[li].detailPoolIdx = 0u;
			}

			if ( !hasRef ) {
				refRound1 = snapR1;
				refRound2 = snapR2;
				refEventsR1 = evR1;
				hasRef = true;
			} else {
				for ( uint32_t li = 0u; li < 3u; ++li ) {
					require( std::memcmp( &snapR1[li], &refRound1[li], sizeof( InhabitantSummary ) ) == 0,
							 "Frozen rumor Round 1 state must be bitwise identical across all permutations" );
					require( std::memcmp( &snapR2[li], &refRound2[li], sizeof( InhabitantSummary ) ) == 0,
							 "Frozen rumor Round 2 state must be bitwise identical across all permutations" );
				}
				require( evR1.size() == refEventsR1.size(), "RumorSpreadEvent count must match across perms" );
				for ( size_t i = 0u; i < evR1.size(); ++i ) {
					require( std::memcmp( &evR1[i], &refEventsR1[i], sizeof( RumorSpreadEvent ) ) == 0,
							 "RumorSpreadEvent sequence must be bitwise identical across all permutations" );
				}
			}
		} while ( std::next_permutation( perm.begin(), perm.end() ) );
	}

	// A4. Competing carriers (high conf 0.90 vs lower conf 0.70 of PlayerLethal) + 0 hot-path allocs!
	{
		auto runPairOrder = []( bool highFirst ) -> std::pair<float, float> {
			SocialMemoryConfig cfg{};
			cfg.maxInhabitants = 16u;
			cfg.maxActiveDetailedNpcs = 16u;
			cfg.rumorShareRadiusM = 12.0f;
			cfg.tier0RadiusM = 60.0f;
			SocialMemoryWorld world( cfg );
			uint32_t sHigh = 0u, sLow = 0u;
			if ( highFirst ) {
				sHigh = world.addInhabitant( InhabitantDesc{ 201u, 1u, V3{ -2.f, 0.f, 0.f }, 0.80f, 0.55f, 0.f },
											 SimLodTier::Tier0_FullCombat );
				sLow = world.addInhabitant( InhabitantDesc{ 202u, 1u, V3{ +2.f, 0.f, 0.f }, 0.80f, 0.55f, 0.f },
											SimLodTier::Tier0_FullCombat );
			} else {
				sLow = world.addInhabitant( InhabitantDesc{ 202u, 1u, V3{ +2.f, 0.f, 0.f }, 0.80f, 0.55f, 0.f },
											SimLodTier::Tier0_FullCombat );
				sHigh = world.addInhabitant( InhabitantDesc{ 201u, 1u, V3{ -2.f, 0.f, 0.f }, 0.80f, 0.55f, 0.f },
											 SimLodTier::Tier0_FullCombat );
			}
			const uint32_t sRecv = world.addInhabitant(
				InhabitantDesc{ 203u, 1u, V3{ 0.f, 0.f, 0.f }, 0.80f, 0.55f, 0.f }, SimLodTier::Tier0_FullCombat );
			world.recordEpisodicEvent( sHigh, EpisodicEventKind::PlayerExecuted, 999u, 0u, V3{}, 0.90f, 0.0f,
									   RumorTopic::PlayerLethal, true, true );
			world.recordEpisodicEvent( sLow, EpisodicEventKind::PlayerExecuted, 999u, 0u, V3{}, 0.70f, 0.0f,
									   RumorTopic::PlayerLethal, true, true );

			const uint64_t allocs = measureAllocs( [&]() {
				(void)world.tick( 0.05f, 0.05f, V3{} );
			} );
			require( allocs == 0u, "SocialMemoryWorld::tick with frozen rumor propagation must do 0 allocs" );
			return { world.exactFear01( sRecv ), world.exactMorale01( sRecv ) };
		};

		const auto rHL = runPairOrder( true );
		const auto rLH = runPairOrder( false );
		requireNear( rHL.first, rLH.first, 1e-6,
					 "Competing carrier insertion order must yield identical receiver fear" );
		requireNear( rHL.second, rLH.second, 1e-6,
					 "Competing carrier insertion order must yield identical receiver morale" );
	}

	std::printf( "[PASS Suite A] SocialMemory exact 1/30+1/60 0.06/0.06 decay, tier settle round-trip, "
				 "6-perm frozen rumor invariance (0 double-hop), 0 allocs\n" );
}

// ============================================================================
// Suite B: HearingSense & SensoryCortex Delivery Integrity
// ============================================================================
void testSuiteBHearingAndCortexDelivery() {
	// B1. HearingSense dt == 0 preservation & immediate same-time actionability + invalid vs saturation
	{
		Registry reg;
		HearingSenseConfig hcfg{};
		hcfg.maxListeners = 16u;
		hcfg.maxEventsPerTick = 4u;
		HearingSenseSystem hearing( hcfg );
		const uint16_t prof = hearing.registerProfile( HearingProfile::humanGuard() );

		const Entity src = reg.create();
		SensoryEnvironment env{};
		env.ambientNoiseFloorDb = 20.0f;
		env.simTimeSec = 5.0f;

		// Invalid acoustic event (NaN position) reported separately from queue saturation!
		AcousticEvent badEv =
			AcousticEvent::makeFootstep( src, V3{ std::numeric_limits<float>::quiet_NaN(), 0.f, 0.f }, 65.0f );
		require( !hearing.submitEvent( badEv ), "NaN acoustic event must be rejected" );
		require( hearing.deliveryStats().totalSubmitRejectedInvalid == 1ull &&
					 hearing.deliveryStats().totalSubmitRejectedSaturation == 0ull,
				 "Invalid submit must be counted separately from saturation" );

		// Submit a valid footstep BEFORE any listener exists; dt == 0 must NOT clear it!
		require( hearing.submitEvent( AcousticEvent::makeFootstep( src, V3{ 6.f, 0.f, 0.f }, 68.0f ) ),
				 "Valid footstep submit must succeed" );
		hearing.tick( reg, 0.0f, env );
		require( hearing.pendingEventCount() == 1u,
				 "HearingSenseSystem::tick(dt == 0) with no listeners must NOT clear queued sounds" );

		// Negative dt must ALSO leave queued sounds intact!
		hearing.tick( reg, -0.05f, env );
		require( hearing.pendingEventCount() == 1u, "Negative dt must preserve queued sounds" );

		// Now attach a listener with non-zero TTS = 12.0 dB and tick at dt == 0.0f!
		const Entity listener = reg.create();
		reg.attach( listener, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		HearingSenseComponent hc{ prof };
		hc.tempThresholdShiftDb = 12.0f;
		reg.attach( listener, hc );

		EventBus bus;
		SensoryCortexSystem::registerEvents( bus );
		auto cur = bus.subscribe<SensoryStimulusEvent>();

		hearing.tick( reg, 0.0f, env, &bus, 5'000'000'000ull );
		bus.flush();

		const auto* after = reg.get<HearingSenseComponent>( listener );
		require( after != nullptr && after->heardThisTick(),
				 "Same-time dt == 0 notification must be immediately actionable by listeners" );
		requireNear( double( after->tempThresholdShiftDb ), 12.0, 1e-6,
					 "dt == 0 tick must NOT advance TTS recovery" );
		require( hearing.observations().size() == 1u, "dt == 0 tick must emit observation" );
		require( bus.drain<SensoryStimulusEvent>( cur ).size() == 1u,
				 "dt == 0 tick must publish SensoryStimulusEvent" );
	}

	// B2. HearingSense EventBus::tryPublish saturation/unregistered accounting & FIFO retention!
	{
		Registry reg;
		HearingSenseConfig hcfg{};
		hcfg.maxListeners = 16u;
		hcfg.maxEventsPerTick = 8u;
		HearingSenseSystem hearing( hcfg );
		const uint16_t prof = hearing.registerProfile( HearingProfile::humanGuard() );

		std::array<Entity, 8> listeners{};
		for ( size_t i = 0u; i < listeners.size(); ++i ) {
			listeners[i] = reg.create();
			reg.attach( listeners[i],
						SensoryPoseComponent::make( V3{ float( i ) * 0.5f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {},
													1u ) );
			reg.attach( listeners[i], HearingSenseComponent{ prof } );
		}
		const Entity intruder = reg.create();

		// Tight EventBus channel: capacity = 4 with StrictFail -> 8 listeners produce 4 accepted + 4 saturated!
		EventBus tightBus;
		tightBus.registerEvent<SensoryStimulusEvent>( OverflowPolicy::StrictFail, 4u );
		auto cur = tightBus.subscribe<SensoryStimulusEvent>();

		SensoryEnvironment env{};
		env.ambientNoiseFloorDb = 20.0f;
		env.simTimeSec = 1.0f;

		// Warm up once before measuring allocs.
		require( hearing.submitEvent( AcousticEvent::makeFootstep( intruder, V3{ 4.f, 2.f, 0.f }, 74.0f ) ),
				 "Submit footstep failed" );
		const uint64_t tickAllocs = measureAllocs( [&]() {
			hearing.tick( reg, 0.05f, env, &tightBus, 1'000'000'000ull );
		} );
		require( tickAllocs == 0u, "HearingSenseSystem::tick under saturation must perform 0 heap allocs" );

		const auto st1 = hearing.deliveryStats();
		require( st1.lastPublishedCount == 4u && st1.lastPublishFailures == 4u &&
					 st1.lastPublishSaturationFailures == 4u && st1.pendingPublishCount == 4u &&
					 st1.lastPendingPublishOverflow == 0u,
				 "HearingSense must surface exact 4 saturation failures and retain all 4 unaccepted items" );

		tightBus.flush();
		const auto batch1 = tightBus.drain<SensoryStimulusEvent>( cur );
		require( batch1.size() == 4u, "First drained batch must have 4 events" );
		// RingSlice is a zero-copy view into the 4-slot ring buffer; verify batch 1 BEFORE the next flush wraps it!
		for ( size_t i = 0u; i < 4u; ++i ) {
			require( batch1[i].payload.observation.observerEntity == listeners[i],
					 "Batch 1 FIFO order mismatch" );
		}

		// Flush retained pending publications into now-free bus with 0 heap allocs!
		size_t flushed = 0u;
		const uint64_t flushAllocs = measureAllocs( [&]() {
			flushed = hearing.flushPendingPublications( tightBus );
		} );
		require( flushAllocs == 0u, "flushPendingPublications must perform 0 heap allocs" );
		require( flushed == 4u && hearing.pendingPublishCount() == 0u,
				 "All 4 retained unaccepted events must flush cleanly once bus clears" );

		tightBus.flush();
		const auto batch2 = tightBus.drain<SensoryStimulusEvent>( cur );
		require( batch2.size() == 4u, "Second drained batch must recover all 4 previously unaccepted events" );

		// Verify the remaining 4 distinct listeners were delivered in exact FIFO order!
		for ( size_t i = 0u; i < 4u; ++i ) {
			require( batch2[i].payload.observation.observerEntity == listeners[4u + i],
					 "Batch 2 FIFO order mismatch" );
		}

		// Negative control: unregistered EventBus channel surfaces lastPublishUnregisteredFailures!
		EventBus unregBus;
		require( hearing.submitEvent( AcousticEvent::makeFootstep( intruder, V3{ 4.f, 2.f, 0.f }, 74.0f ) ),
				 "Submit footstep for unregistered bus test failed" );
		hearing.tick( reg, 0.05f, env, &unregBus, 2'000'000'000ull );
		require( hearing.deliveryStats().lastPublishUnregisteredFailures == 8u &&
					 hearing.pendingPublishCount() == 8u,
				 "Unregistered channel must surface unregistered failure count and retain items" );
	}

	// B3. SensoryCortex tryPeek + per-accepted-item cursor advancement (ZERO tail drop under saturation!)
	{
		Registry reg;
		SensoryCortexConfig ccfg{};
		ccfg.maxEntities = 16u;
		ccfg.maxIncomingObservations = 4u; // Tight staging capacity!
		ccfg.maxFusedBeliefsPerEntity = 16u;
		ccfg.maxObsPerEntityPerTick = 16u;
		SensoryCortexSystem cortex( ccfg );
		const uint16_t cxProf = cortex.registerProfile( CortexProfile::humanGuard() );

		const Entity observer = reg.create();
		reg.attach( observer, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
		reg.attach( observer, HearingSenseComponent{} );
		reg.attach( observer, SensoryCortexComponent{ cxProf } );

		EventBus bus;
		bus.registerEvent<SensoryStimulusEvent>( OverflowPolicy::StrictFail, 64u );
		bus.registerEvent<CortexFusedCueEvent>( OverflowPolicy::StrictFail, 64u );
		auto cur = bus.subscribe<SensoryStimulusEvent>();

		std::array<Entity, 9> sources{};
		for ( size_t i = 0u; i < sources.size(); ++i )
			sources[i] = reg.create();

		// Publish 10 envelopes: 2 valid, 1 invalid (flags=0), then 7 valid!
		auto makeObs = [&]( Entity src, float x ) {
			SensoryObservation o{};
			o.observerEntity = observer;
			o.sourceEntity = src;
			o.setEstimatedPos( V3{ x, 0.f, 0.f } );
			o.setBearing( V3{ 1.f, 0.f, 0.f } );
			o.uncertaintyRadiusM = 1.0f;
			o.intensity = 0.80f;
			o.confidence = 0.85f;
			o.timestampSec = 1.0f;
			o.chemicalOrSemanticTag = toTagU16( SensoryTag::Footstep );
			o.modality = SenseModality::Hearing;
			o.flags = SensoryObservation::kFlagValid | SensoryObservation::kFlagThreat;
			return o;
		};

		uint16_t ord = 0u;
		require( bool( bus.tryPublish<SensoryStimulusEvent>(
					 100u, kGlobalDomain, SensoryStimulusEvent{ makeObs( sources[0], 10.f ) }, observer, ord++ ) ),
				 "pub 0" );
		require( bool( bus.tryPublish<SensoryStimulusEvent>(
					 100u, kGlobalDomain, SensoryStimulusEvent{ makeObs( sources[1], 20.f ) }, observer, ord++ ) ),
				 "pub 1" );
		// Invalid observation at index 2 (must NOT wedge or drop valid events behind it!).
		require( bool( bus.tryPublish<SensoryStimulusEvent>(
					 100u, kGlobalDomain, SensoryStimulusEvent{ SensoryObservation{} }, observer, ord++ ) ),
				 "pub invalid" );
		for ( size_t i = 2u; i < 9u; ++i ) {
			require( bool( bus.tryPublish<SensoryStimulusEvent>(
						 100u, kGlobalDomain, SensoryStimulusEvent{ makeObs( sources[i], float( i + 1u ) * 10.f ) },
						 observer, ord++ ) ),
					 "pub tail" );
		}
		bus.flush();

		// Drain 1: stages 4 valid, skips 1 invalid, leaves exact 5-item suffix intact on EventBus!
		size_t d1 = 0u, d2 = 0u, d3 = 0u, d4 = 0u;
		const uint64_t cortexAllocs = measureAllocs( [&]() {
			d1 = cortex.drainFromEventBus( bus, cur );
			// Tick at dt == 0.0f: staged observations MUST be fused immediately!
			cortex.tick( reg, 0.0f, 1.0f );
			d2 = cortex.drainFromEventBus( bus, cur );
			cortex.tick( reg, 0.05f, 1.05f );
			d3 = cortex.drainFromEventBus( bus, cur );
			cortex.tick( reg, 0.05f, 1.10f );
			d4 = cortex.drainFromEventBus( bus, cur );
		} );
		require( cortexAllocs == 0u, "SensoryCortex drainFromEventBus + tick must perform 0 heap allocs" );
		require( d1 == 4u && d2 == 4u && d3 == 1u && d4 == 0u,
				 "SensoryCortex must drain 4 + 4 + 1 = all 9 valid events with ZERO dropped tail!" );
		require( cortex.deliveryStats().totalInvalidRejected == 1ull &&
					 cortex.deliveryStats().totalBusSaturationDeferred == 6ull, // 5 deferred on d1 + 1 on d2!
				 "SensoryCortex must report invalid rejection (1) separately from bus saturation deferrals (5+1)" );

		// Verify ALL 9 distinct sources reached the observer's fused belief table!
		for ( size_t i = 0u; i < sources.size(); ++i ) {
			require( cortex.findEntityBeliefBySource( reg, observer, sources[i] ) != nullptr,
					 "Every valid event from the saturated EventBus tail must reach SensoryCortex beliefs!" );
		}

		// Verify direct submitObservations() does NOT drop valid items after an invalid item!
		const std::array<SensoryObservation, 3> mixedSpan = {
			SensoryObservation{},
			makeObs( sources[0], 10.f ),
			makeObs( sources[1], 20.f ),
		};
		cortex.clearStagedObservations();
		cortex.submitObservations( mixedSpan );
		require( cortex.stagedObservationCount() == 2u,
				 "submitObservations must continue past invalid items and stage all subsequent valid items" );
	}

	std::printf( "[PASS Suite B] HearingSense dt==0 actionability + publish failure retention, "
				 "SensoryCortex tryPeek suffix preservation (9/9 valid, 1 invalid separated), 0 allocs\n" );
}

// ============================================================================
// Suite C: Perception Held-vs-Impulse Invariance & Reopened Bug #87 (15/15)
// ============================================================================
void testSuiteCPerception() {
	// C1. Exact Time.md line 12 counterexample: held rate = 1.0/s vs discrete impulse = 0.025 across 30/60/120/240 Hz!
	{
		constexpr std::array<int, 4> kRates{ 30, 60, 120, 240 };
		const double kHeldRate = 1.0;
		const double kImpulse = 0.025;
		const double kDuration = 0.5;
		const double kExpectedAwStartImp = 1.0 - ( 1.0 - kImpulse ) * std::exp( -kHeldRate * kDuration );
		const double kExpectedAwMidImp =
			1.0 - std::exp( -kHeldRate * kDuration ) + kImpulse * std::exp( -kHeldRate * 0.25 );

		SoundCategory firstTickCatRef = SoundCategory::Generic;
		uint32_t firstTickEventSrcRef = 0u;

		for ( size_t rIdx = 0u; rIdx < kRates.size(); ++rIdx ) {
			const int hz = kRates[rIdx];
			const float dt = 1.0f / float( hz );

			// Scenario 1: impulse at t = 0.0 s (tick 0, start of tick) alongside held continuous 1.0/s!
			{
				PerceptionSystem ps;
				PerceptionProfile prof{};
				prof.hearingGainScale = 1.0f;
				prof.hearingSensitivityDb = 30.0f;
				prof.alertnessDecayPerSec = 0.0f;
				prof.beliefDecayRate = 0.01f;

				const uint32_t obs = ps.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
				EventBus bus;
				PerceptionSystem::registerEvents( bus );
				auto stimCur = bus.subscribe<StimulusPerceivedEvent>();

				// Distance 1.0 m -> spreadLossDb = 0 -> snrDb = loudnessDb - 30.0!
				// Held = 1.0/s -> snr = 35 dB -> loudness = 65.0 dB.
				// Impulse = 0.025 -> snr = 0.875 dB -> loudness = 30.875 dB.
				const AcousticStimulus held{ 100u, V3{ -1.f, 0.f, 1.6f }, 65.0f, 30.f, 0.f,
											 SoundCategory::Footstep, 0u, AcousticDelivery::Continuous, 0.0f };
				const AcousticStimulus imp{ 200u, V3{ 0.f, 1.f, 1.6f }, 30.875f, 30.f, 0.f,
											SoundCategory::GlassBreak, 0u, AcousticDelivery::Impulse, 0.0f };
				const PerceptionEnvironment calmEnv{ 1.0f, 0.0f, 0.0f, 0.0f, 20.0f };

				const int steps = hz / 2; // Exact 0.5 s!
				for ( int s = 0; s < steps; ++s ) {
					require( ps.submitAcousticStimulus( held ), "Submit held stimulus failed" );
					if ( s == 0 )
						require( ps.submitAcousticStimulus( imp ), "Submit impulse stimulus failed" );
					ps.tick( dt, calmEnv, {}, &bus, uint64_t( s + 1 ) * 1'000'000ull );
					if ( s == 0 ) {
						bus.flush();
						const auto evs = bus.drain<StimulusPerceivedEvent>( stimCur );
						require( evs.size() == 1u, "Expected 1 StimulusPerceivedEvent on tick 0" );
						require( ps.findAgentBelief( obs, 100u ) != nullptr &&
									 ps.findAgentBelief( obs, 200u ) != nullptr,
								 "BOTH held continuous (100) AND discrete impulse (200) beliefs must be retained!" );
						if ( rIdx == 0u ) {
							firstTickCatRef = ps.agent( obs ).lastSoundCategory;
							firstTickEventSrcRef = evs[0].payload.sourceId;
							require( firstTickCatRef == SoundCategory::Footstep && firstTickEventSrcRef == 100u,
									 "Stronger held cue (1.0 vs 0.025) must be primary display cue" );
						} else {
							require( ps.agent( obs ).lastSoundCategory == firstTickCatRef &&
										 evs[0].payload.sourceId == firstTickEventSrcRef,
									 "Tick rate MUST NOT invert primary winner between 30 Hz and 60/120/240 Hz!" );
						}
					}
				}
				requireNear( double( ps.agent( obs ).awareness01 ), kExpectedAwStartImp, 2.5e-4,
							 "Held continuous + t=0 impulse awareness must match closed form across all rates" );
			}

			// Scenario 2: mid-tick impulse at exact t_imp = 0.25 s (mid-tick at 30 Hz, boundary at 60/120/240 Hz)!
			{
				PerceptionSystem ps;
				PerceptionProfile prof{};
				prof.hearingGainScale = 1.0f;
				prof.hearingSensitivityDb = 30.0f;
				prof.alertnessDecayPerSec = 0.0f;
				prof.beliefDecayRate = 0.01f;
				const uint32_t obs = ps.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
				const AcousticStimulus held{ 100u, V3{ -1.f, 0.f, 1.6f }, 65.0f, 30.f, 0.f,
											 SoundCategory::Footstep, 0u, AcousticDelivery::Continuous, 0.0f };
				const PerceptionEnvironment calmEnv{ 1.0f, 0.0f, 0.0f, 0.0f, 20.0f };

				const int steps = hz / 2;
				bool impulseDelivered = false;
				for ( int s = 0; s < steps; ++s ) {
					const double t0 = double( s ) * double( dt );
					const double t1 = t0 + double( dt );
					require( ps.submitAcousticStimulus( held ), "Submit held failed" );
					if ( !impulseDelivered && t0 <= 0.25 + 1e-6 && 0.25 < t1 + 1e-6 ) {
						const float off = static_cast<float>( std::clamp( 0.25 - t0, 0.0, double( dt ) ) );
						const AcousticStimulus imp{ 200u, V3{ 0.f, 1.f, 1.6f }, 30.875f, 30.f, 0.f,
													SoundCategory::GlassBreak, 0u, AcousticDelivery::Impulse, off };
						require( ps.submitAcousticStimulus( imp ), "Submit mid-tick impulse failed" );
						impulseDelivered = true;
					}
					ps.tick( dt, calmEnv );
				}
				require( impulseDelivered, "Mid-tick impulse must have been delivered" );
				requireNear( double( ps.agent( obs ).awareness01 ), kExpectedAwMidImp, 2.5e-4,
							 "Mid-tick impulse at t=0.25 s must match closed form across 30/60/120/240 Hz" );
			}

			// Scenario 3: Loud impulse (0.90) vs quiet held continuous (0.20) -> impulse wins display at ALL rates!
			{
				PerceptionSystem ps;
				PerceptionProfile prof{};
				prof.hearingGainScale = 1.0f;
				prof.hearingSensitivityDb = 30.0f;
				const uint32_t obs = ps.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
				const AcousticStimulus quietHeld{ 100u, V3{ -1.f, 0.f, 1.6f }, 30.0f + 35.0f * 0.20f, 30.f, 0.f,
												  SoundCategory::Footstep, 0u, AcousticDelivery::Continuous, 0.0f };
				const AcousticStimulus loudImp{ 200u, V3{ 0.f, 1.f, 1.6f }, 30.0f + 35.0f * 0.90f, 30.f, 0.f,
												SoundCategory::Explosion, 0u, AcousticDelivery::Impulse, 0.0f };
				require( ps.submitAcousticStimulus( quietHeld ), "Submit quietHeld failed" );
				require( ps.submitAcousticStimulus( loudImp ), "Submit loudImp failed" );
				ps.tick( dt, PerceptionEnvironment{ 1.0f, 0.0f, 0.0f, 0.0f, 20.0f } );
				require( ps.agent( obs ).lastSoundCategory == SoundCategory::Explosion,
						 "Loud impulse (0.90) must beat quiet held (0.20) at every tick rate" );
				require( ps.findAgentBelief( obs, 100u ) != nullptr && ps.findAgentBelief( obs, 200u ) != nullptr,
						 "Both quiet held and loud impulse beliefs must be retained" );
			}
		}
	}

	// C2. Exact Reopened Bug #87 Sight.cpp 15/15 matrix preservation!
	{
		uint32_t passed = 0u;
		for ( const int hz : { 30, 60, 120, 144, 240 } ) {
			for ( int mode = 0; mode < 3; ++mode ) {
				PerceptionSystem ps;
				PerceptionProfile p{};
				p.beliefDecayRate = 0.01f;
				const V3 eye{ 0.f, 0.f, 1.6f }, forward{ 1.f, 0.f, 0.f }, back{ -1.f, 0.f, 0.f },
					pos{ 9.f, 0.f, 1.6f };
				const uint32_t observer = ps.addAgent( 1u, eye, mode == 2 ? back : forward, p );
				(void)ps.addTarget( PerceptionTarget{ 99u, pos, V3{}, 1.f, 0u, false, true } );
				const float dt = 1.f / float( hz );
				for ( int i = 0; i < hz; ++i )
					ps.tick( dt, {} );
				const auto find = [&]() { return ps.findAgentBelief( observer, 99u ); };
				const auto* first = find();
				if ( mode != 2 )
					require( first && first->isCurrentlyVisible() && first->lastSeenCs == 0u,
							 "Sight #87 initial visibility check failed" );
				else
					require( !first, "Sight #87 never-seen initial belief must be null" );

				ps.setAgentPose( observer, eye, back );
				for ( int i = 0; i < 3 * hz; ++i ) {
					if ( mode != 0 ) {
						require( ps.submitAcousticStimulus( { 99u, pos, 90.f, 40.f, 0.f, SoundCategory::Footstep,
															  0u, AcousticDelivery::Continuous } ),
								 "Sight #87 submit failed" );
					}
					ps.tick( dt, {} );
				}
				const auto* b = find();
				require( b != nullptr && !b->isCurrentlyVisible() && ( mode == 0 || b->ageSec == 0.f ),
						 "Sight #87 post-3s belief check failed" );
				const uint16_t expected = ( mode == 2 ) ? 65535u : 300u;
				require( b->lastSeenCs == expected, "Sight #87 lastSeenCs mismatch!" );

				ps.setAgentPose( observer, eye, forward );
				ps.tick( dt, {} );
				const auto* re = find();
				require( re != nullptr && re->isCurrentlyVisible() && re->lastSeenCs == 0u,
						 "Sight #87 reacquisition check failed" );
				++passed;
			}
		}
		require( passed == 15u, "Expected 15/15 Sight.cpp cases to pass" );
	}

	// C3. Zero steady-state heap allocations on PerceptionSystem::tick (including mixed continuous + multi-impulse!)
	{
		PerceptionSystem ps;
		PerceptionProfile prof{};
		prof.hearingGainScale = 1.0f;
		const uint32_t obs = ps.addAgent( 1u, V3{ 0.f, 0.f, 1.6f }, V3{ 1.f, 0.f, 0.f }, prof );
		(void)obs;
		ps.tick( 1.f / 60.f, {} );
		const uint64_t allocs = measureAllocs( [&]() {
			for ( int i = 0; i < 30; ++i ) {
				(void)ps.submitAcousticStimulus( { 100u, V3{ -1.f, 0.f, 1.6f }, 65.f, 30.f, 0.f,
												   SoundCategory::Footstep, 0u, AcousticDelivery::Continuous } );
				(void)ps.submitAcousticStimulus( { 200u, V3{ 0.f, 1.f, 1.6f }, 55.f, 30.f, 0.f,
												   SoundCategory::GlassBreak, 0u, AcousticDelivery::Impulse } );
				(void)ps.submitAcousticStimulus( { 201u, V3{ 0.f, -1.f, 1.6f }, 60.f, 30.f, 0.f,
												   SoundCategory::WeaponImpact, 0u, AcousticDelivery::Impulse,
												   0.005f } );
				ps.tick( 1.f / 60.f, {} );
			}
		} );
		require( allocs == 0u, "PerceptionSystem::tick with mixed continuous + multi-impulse must do 0 allocs" );
	}

	std::printf( "[PASS Suite C] Perception held-vs-impulse invariance (30/60/120/240 Hz, mid-tick split, "
				 "both beliefs retained) + Sight.cpp #87 15/15, 0 allocs\n" );
}

// ============================================================================
// Suite D: GpuMassiveCrowdSim on Live Apple M5 Max Metal 3.1
// ============================================================================
void testSuiteDGpuMassiveCrowdSim( id<MTLDevice> gpu, id<MTLLibrary> lib ) {
	ConfigRegistry reg( "OrraMetal" );
	auto cfgRes = GpuMassiveCrowdSimConfig::loadDefaultConfig( reg );
	GpuMassiveCrowdSimConfig baseCfg = cfgRes ? *cfgRes.value() : GpuMassiveCrowdSimConfig{};

	// D1. Deterministic within-cell & overfull-cell neighbor sorting across all 3 sort tiers:
	//     cnt = 12 (in-place <= 16), cnt = 128 (SRAM Batcher <= 512), cnt = 640 (device Batcher > 512)!
	for ( const uint32_t denseCount : { 12u, 128u, 640u } ) {
		GpuMassiveCrowdSimConfig cfg = baseCfg;
		cfg.hashTableBuckets = 4096u;
		cfg.cellSizeCm = 200.0f;
		cfg.maxNeighborsPerAgent = 24u;
		cfg.maxHeroPromotions = 16u;
		const uint32_t totalN = denseCount + 32u;

		std::vector<FrontierCrowdAgent> initAgents;
		initAgents.reserve( totalN );
		for ( uint32_t i = 0u; i < denseCount; ++i ) {
			const float ox = 8.0f + float( i % 16u ) * 11.0f;
			const float oz = 8.0f + float( ( i / 16u ) % 16u ) * 11.0f;
			const float vx = ( i & 1u ) ? 60.0f : -60.0f;
			const float gx = ( i & 1u ) ? 2000.0f : -2000.0f;
			initAgents.push_back( makeCrowdAgent( CrowdFloat2{ ox, oz }, CrowdFloat2{ vx, 10.0f },
												  CrowdFloat2{ gx, oz }, uint8_t( i & 1u ), 0.0f ) );
		}
		for ( uint32_t i = 0u; i < 32u; ++i ) {
			initAgents.push_back( makeCrowdAgent( CrowdFloat2{ 210.0f + float( i % 8u ) * 15.0f,
															   20.0f + float( i / 8u ) * 30.0f },
												  CrowdFloat2{ -50.0f, 0.0f }, CrowdFloat2{ -1000.0f, 50.0f },
												  1u, 0.0f ) );
		}

		std::vector<FrontierCrowdAgent> refAgents;
		std::vector<uint32_t> refIds;
		for ( int run = 0; run < 4; ++run ) {
			GpuMassiveCrowdSimRunner runner;
			require( runner.init( gpu, lib, cfg, totalN ), "D1 runner init failed" );
			require( runner.uploadAgents( initAgents ), "D1 uploadAgents failed" );
			const GpuCrowdSimParams params = makeGpuCrowdSimParams(
				cfg, totalN, 1.0f / 60.0f, CrowdFloat2{ 50000.0f, 50000.0f }, 0u, 0u, {}, {}, totalN );

			uint64_t totalTruncs = 0ull;
			for ( int step = 0; step < 6; ++step ) {
				require( runner.stepGpu( params ) >= 0.0, "D1 stepGpu failed" );
				totalTruncs += runner.counters().overfullCellTruncations;
			}
			if ( denseCount > cfg.maxNeighborsPerAgent ) {
				require( totalTruncs > 0ull, "D1 must exercise overfull-cell neighbor sampling" );
			}

			const FrontierCrowdAgent* aPtr = runner.agentsPtr();
			const uint32_t* idPtr = runner.agentIdsPtr();
			const uint32_t* idToSlot = runner.agentIdToSlotPtr();

			// Verify exact ID<->slot bijection!
			for ( uint32_t id = 0u; id < totalN; ++id ) {
				const uint32_t slot = idToSlot[id];
				require( slot < totalN && idPtr[slot] == id, "D1 ID->slot bijection broken" );
			}

			if ( run == 0 ) {
				refAgents.assign( aPtr, aPtr + totalN );
				refIds.assign( idPtr, idPtr + totalN );
			} else {
				require( std::memcmp( aPtr, refAgents.data(), totalN * sizeof( FrontierCrowdAgent ) ) == 0,
						 "Overfull-cell GPU crowd agents MUST be bit-identical across repeated runs!" );
				require( std::memcmp( idPtr, refIds.data(), totalN * sizeof( uint32_t ) ) == 0,
						 "Overfull-cell GPU crowd agentIds MUST be bit-identical across repeated runs!" );
			}
		}

		// Verify strictly ascending within-cell agentId order directly on dt == 0 (unmoved positions)!
		{
			GpuMassiveCrowdSimRunner runner;
			require( runner.init( gpu, lib, cfg, totalN ), "D1 ascending check init failed" );
			require( runner.uploadAgents( initAgents ), "D1 ascending check upload failed" );
			const GpuCrowdSimParams p0 = makeGpuCrowdSimParams(
				cfg, totalN, 0.0f, CrowdFloat2{ 50000.0f, 50000.0f }, 0u, 0u, {}, {}, totalN );
			require( runner.stepGpu( p0 ) >= 0.0, "D1 dt==0 stepGpu failed" );
			const FrontierCrowdAgent* aPtr = runner.agentsPtr();
			const uint32_t* idPtr = runner.agentIdsPtr();
			const uint32_t hMask = cfg.hashTableBuckets - 1u;
			const uint32_t hBits = uint32_t( std::countr_zero( cfg.hashTableBuckets ) );
			const float invCell = 1.0f / cfg.cellSizeCm;
			for ( uint32_t s = 1u; s < totalN; ++s ) {
				const CrowdInt2 cPrev = crowd_detail::worldPosToCell2D( aPtr[s - 1u].posXZ, invCell );
				const CrowdInt2 cCur = crowd_detail::worldPosToCell2D( aPtr[s].posXZ, invCell );
				const uint32_t hPrev = crowd_detail::mortonSpatialHash2D( cPrev.x, cPrev.y, hMask, hBits );
				const uint32_t hCur = crowd_detail::mortonSpatialHash2D( cCur.x, cCur.y, hMask, hBits );
				require( hPrev <= hCur, "Morton cell hashes must be monotonically non-decreasing" );
				if ( hPrev == hCur ) {
					require( idPtr[s - 1u] < idPtr[s],
							 "Within-cell agentIds MUST be strictly ascending (zero atomic-arrival order!)" );
				}
			}
		}
	}

	// D2. Deterministic capped hero promotion ordering across multiple threadgroups (GPU == exact CPU reference!)
	{
		GpuMassiveCrowdSimConfig cfg = baseCfg;
		cfg.hashTableBuckets = 4096u;
		cfg.maxHeroPromotions = 8u; // Tight cap: 64 eligible heroes -> exact 8 closest/lowest-ID MUST win!
		cfg.heroRadiusCm = 1800.0f;
		const uint32_t totalN = 1024u; // 4 threadgroups of 256 competing!

		std::vector<FrontierCrowdAgent> initAgents( totalN );
		for ( uint32_t i = 0u; i < totalN; ++i ) {
			if ( ( i % 16u ) == 0u ) {
				// 64 hero candidates scattered across all 4 threadgroups with scrambled distances!
				const uint32_t idx64 = i / 16u;
				const float dist = 120.0f + float( ( idx64 * 23u + 11u ) % 64u ) * 24.0f;
				initAgents[i] = makeCrowdAgent( CrowdFloat2{ dist, 0.0f }, CrowdFloat2{ 0.0f, 0.0f },
												CrowdFloat2{ dist, 0.0f } );
			} else {
				// Distant non-hero agents
				const float x = 6000.0f + float( i ) * 25.0f;
				initAgents[i] = makeCrowdAgent( CrowdFloat2{ x, 6000.0f }, CrowdFloat2{ 0.0f, 0.0f },
												CrowdFloat2{ x, 6000.0f } );
			}
		}

		// Exact CPU ground-truth reference
		std::vector<FrontierHeroPromotionRecord> cpuRefPromos;
		GpuCrowdCounters cpuRefCounters{};
		const uint32_t cpuKept = extractDeterministicHeroCandidates(
			initAgents, CrowdFloat2{ 0.0f, 0.0f }, cfg, cpuRefPromos, cpuRefCounters );
		require( cpuKept == 8u && cpuRefCounters.promotedCount == 64u &&
					 cpuRefCounters.promotionOverflowCount == 56u,
				 "CPU hero promotion reference mismatch" );

		for ( int run = 0; run < 5; ++run ) {
			GpuMassiveCrowdSimRunner runner;
			require( runner.init( gpu, lib, cfg, totalN ), "D2 runner init failed" );
			require( runner.uploadAgents( initAgents ), "D2 uploadAgents failed" );
			const GpuCrowdSimParams p = makeGpuCrowdSimParams(
				cfg, totalN, 0.0f, CrowdFloat2{ 0.0f, 0.0f }, 0u, 0u, {}, {}, totalN );
			require( runner.stepGpu( p ) >= 0.0, "D2 stepGpu failed" );

			const auto c = runner.counters();
			const auto gpuPromos = runner.heroPromotions();
			require( c.promotedCount == 64u && c.promotionOverflowCount == 56u && gpuPromos.size() == 8u,
					 "GPU Pass 4 must report exact 64 eligible, 56 overflow, and 8 admitted promotions" );
			for ( size_t k = 0u; k < 8u; ++k ) {
				require( gpuPromos[k].agentId == cpuRefPromos[k].agentId,
						 "GPU capped hero promotions MUST match exact deterministic CPU priority order!" );
				requireNear( double( gpuPromos[k].distToCameraCm ), double( cpuRefPromos[k].distToCameraCm ), 1e-2,
							 "GPU hero promotion distance mismatch" );
			}

			// Verify ONLY the exact 8 winning agents were marked kCrowdFlagPromotedHero (0 stranded overflow)!
			uint32_t markedCount = 0u;
			const FrontierCrowdAgent* aPtr = runner.agentsPtr();
			const uint32_t* idPtr = runner.agentIdsPtr();
			for ( uint32_t s = 0u; s < totalN; ++s ) {
				if ( ( aPtr[s].flags & kCrowdFlagPromotedHero ) != 0u ) {
					++markedCount;
					bool inTop8 = false;
					for ( const auto& rec : gpuPromos ) {
						if ( rec.agentId == idPtr[s] )
							inTop8 = true;
					}
					require( inTop8, "Excluded overflow hero candidate must NEVER be marked promoted!" );
				}
			}
			require( markedCount == 8u, "Exactly 8 agents must carry kCrowdFlagPromotedHero" );
		}
	}

	// D3. dt == 0.0f zero-motion invariance + one-shot threat consumed once + threat/demotion capacity loss!
	{
		GpuMassiveCrowdSimConfig cfg = baseCfg;
		cfg.hashTableBuckets = 1024u;
		cfg.maxThreatImpulses = 4u;
		cfg.maxHeroDemotions = 4u;
		const uint32_t kN = 64u;

		std::vector<FrontierCrowdAgent> initAgents( kN );
		for ( uint32_t i = 0u; i < kN; ++i ) {
			// Intentionally overlapping positions, nonzero velocity, near corridor wall, nonzero panic!
			const float x = ( i < 32u ) ? ( float( i ) * 8.0f ) : ( 2000.0f + float( i ) * 20.0f );
			initAgents[i] = makeCrowdAgent( CrowdFloat2{ x, 10.0f }, CrowdFloat2{ 140.0f, -60.0f },
											CrowdFloat2{ x + 1500.0f, 10.0f }, uint8_t( i & 1u ), 0.30f );
		}

		GpuMassiveCrowdSimRunner runner;
		require( runner.init( gpu, lib, cfg, kN ), "D3 runner init failed" );
		require( runner.uploadAgents( initAgents ), "D3 uploadAgents failed" );

		const CrowdCorridorBounds tightBounds{ true, -100.0f, -100.0f, 5000.0f, 100.0f };
		const GpuCrowdSimParams pZeroNoThreat = makeGpuCrowdSimParams(
			cfg, kN, 0.0f, CrowdFloat2{ 50000.0f, 50000.0f }, 0u, 0u, tightBounds, {}, kN );
		require( pZeroNoThreat.dt == 0.0f, "makeGpuCrowdSimParams must preserve dt == 0.0f (no 0.1 ms floor!)" );

		require( runner.stepGpu( pZeroNoThreat ) >= 0.0, "D3 dt==0 no-threat step failed" );
		const FrontierCrowdAgent* aPtr = runner.agentsPtr();
		const uint32_t* idToSlot = runner.agentIdToSlotPtr();
		for ( uint32_t id = 0u; id < kN; ++id ) {
			const auto& after = aPtr[idToSlot[id]];
			const auto& before = initAgents[id];
			require( after.posXZ.x == before.posXZ.x && after.posXZ.y == before.posXZ.y &&
						 after.velXZ.x == before.velXZ.x && after.velXZ.y == before.velXZ.y &&
						 after.headingSnorm == before.headingSnorm && after.panicUnorm == before.panicUnorm &&
						 after.state == before.state,
					 "dt == 0.0f with no threats must leave pos/vel/heading/panic/state bit-for-bit identical!" );
		}

		// Submit a ONE-SHOT threat impulse at origin (radius 500 cm, intensity 0.45) and tick twice at dt == 0!
		const std::array<CrowdThreatImpulse, 1> oneShot = {
			makeOneShotThreatImpulse( CrowdFloat2{ 0.0f, 10.0f }, 500.0f, 0.45f, 1.0f, 1.0f ),
		};
		require( runner.uploadThreats( oneShot ), "D3 uploadThreats one-shot failed" );
		const GpuCrowdSimParams pZeroThreat = makeGpuCrowdSimParams(
			cfg, kN, 0.0f, CrowdFloat2{ 50000.0f, 50000.0f }, 1u, 0u, tightBounds, {}, kN );
		require( runner.stepGpu( pZeroThreat ) >= 0.0, "D3 dt==0 one-shot step 1 failed" );
		require( runner.submissionStats().lastThreatConsumedCount == 1u,
				 "One-shot threat impulse must be consumed on verified GPU completion" );

		// Capture post-impulse state: agent 0 (at origin) must gain panic (+0.45 -> ~0.75) with ZERO motion!
		const uint32_t slot0After1 = runner.agentIdToSlotPtr()[0];
		const FrontierCrowdAgent a0After1 = runner.agentsPtr()[slot0After1];
		require( a0After1.posXZ.x == initAgents[0].posXZ.x && a0After1.posXZ.y == initAgents[0].posXZ.y &&
					 a0After1.velXZ.x == initAgents[0].velXZ.x && a0After1.velXZ.y == initAgents[0].velXZ.y &&
					 a0After1.headingSnorm == initAgents[0].headingSnorm,
				 "dt == 0.0f threat notification must NOT step position, velocity, or heading" );
		require( crowd_detail::unpackPanicUnorm( a0After1.panicUnorm ) > 0.70f &&
					 a0After1.state == CrowdStateFlee,
				 "dt == 0.0f one-shot threat must inject panic impulse once" );

		// Second step with SAME params (threatCount == 1 without re-uploading): MUST NOT re-apply impulse!
		require( runner.stepGpu( pZeroThreat ) >= 0.0, "D3 dt==0 one-shot step 2 failed" );
		const FrontierCrowdAgent a0After2 = runner.agentsPtr()[runner.agentIdToSlotPtr()[0]];
		require( a0After2.panicUnorm == a0After1.panicUnorm && a0After2.posXZ.x == a0After1.posXZ.x,
				 "Consumed one-shot threat impulse must NEVER fire a second time!" );

		// Capacity loss reporting on threat & demotion overflow!
		std::vector<CrowdThreatImpulse> tooManyThreats( cfg.maxThreatImpulses + 5u, oneShot[0] );
		require( !runner.uploadThreats( tooManyThreats ), "Overflowing uploadThreats must fail loudly" );
		require( runner.submissionStats().lastThreatDroppedCount == 5u &&
					 runner.submissionStats().totalThreatDroppedCount == 5ull,
				 "Threat capacity loss must report exact 5 dropped impulses" );

		std::vector<FrontierHeroDemotionRecord> tooManyDemotes( cfg.maxHeroDemotions + 3u );
		require( !runner.uploadDemotions( tooManyDemotes, false ),
				 "Overflowing uploadDemotions(autoGrow=false) must fail loudly" );
		require( runner.submissionStats().lastDemotionDroppedCount == 3u &&
					 runner.submissionStats().totalDemotionDroppedCount == 3ull,
				 "Demotion capacity loss must report exact 3 dropped demotions" );
	}

	// D4. Completion-boundary ID buffer swap (uncommitted/failed command buffer preserves published ID map!)
	//     + 0 steady-state C++ heap allocations!
	{
		GpuMassiveCrowdSimConfig cfg = baseCfg;
		cfg.hashTableBuckets = 1024u;
		const uint32_t kN = 128u;

		std::vector<FrontierCrowdAgent> initAgents( kN );
		for ( uint32_t i = 0u; i < kN; ++i ) {
			initAgents[i] = makeCrowdAgent( CrowdFloat2{ float( i ) * 80.0f, float( i % 7u ) * 60.0f },
											CrowdFloat2{ 80.0f, 0.0f }, CrowdFloat2{ 50000.0f, 0.0f } );
		}

		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		require( queue != nil, "D4 newCommandQueue failed" );
		GpuMassiveCrowdSimRunner runner;
		require( runner.init( gpu, queue, lib, cfg, kN ), "D4 runner init failed" );
		require( runner.uploadAgents( initAgents ), "D4 uploadAgents failed" );

		const GpuCrowdSimParams params = makeGpuCrowdSimParams(
			cfg, kN, 1.0f / 60.0f, CrowdFloat2{ 50000.0f, 50000.0f }, 0u, 0u, {}, {}, kN );

		// Run 1 real step so published IDs are in Morton order.
		require( runner.stepGpu( params ) >= 0.0, "D4 initial stepGpu failed" );
		id<MTLBuffer> publishedBefore = runner.agentIdsBuffer();
		std::vector<uint32_t> snapshotIds( runner.agentIdsPtr(), runner.agentIdsPtr() + kN );

		// Encode a command buffer WITHOUT committing it -> published ID buffer MUST NOT swap at encode time!
		id<MTLCommandBuffer> uncommitted = [queue commandBuffer];
		require( uncommitted != nil && runner.encodeStepGpu( uncommitted, params ), "D4 encodeStepGpu failed" );
		require( runner.hasPendingIdSwap(), "Pending ID swap must be tracked until verified completion" );
		require( runner.agentIdsBuffer() == publishedBefore,
				 "encodeStepGpu MUST NOT swap published ID buffer before GPU completion!" );
		require( std::memcmp( runner.agentIdsPtr(), snapshotIds.data(), kN * sizeof( uint32_t ) ) == 0,
				 "Published ID contents must stay untouched before GPU completion" );

		// Finalizing an uncommitted / non-completed command buffer must FAIL and keep published IDs intact!
		require( !runner.finalizeStepGpu( uncommitted ),
				 "finalizeStepGpu must reject uncommitted/non-completed command buffer" );
		require( runner.submissionStats().failedStepCount == 1ull,
				 "Failed/uncommitted finalizeStepGpu must increment failedStepCount" );
		require( runner.agentIdsBuffer() == publishedBefore &&
					 std::memcmp( runner.agentIdsPtr(), snapshotIds.data(), kN * sizeof( uint32_t ) ) == 0,
				 "Failed GPU step MUST NOT advance the published ID map!" );

		// Subsequent valid stepGpu commits, completes, and NOW advances the published ID buffer cleanly!
		require( runner.stepGpu( params ) >= 0.0, "D4 recovery stepGpu failed" );
		require( runner.agentIdsBuffer() != publishedBefore,
				 "Verified MTLCommandBufferStatusCompleted must advance published ID buffer" );
		for ( uint32_t id = 0u; id < kN; ++id ) {
			const uint32_t slot = runner.agentIdToSlotPtr()[id];
			require( slot < kN && runner.agentIdsPtr()[slot] == id,
					 "Post-recovery ID->slot bijection must be exact" );
		}

		// Verify 0 steady-state Metal buffer reallocations and 0 C++ hot-path heap allocations!
		const size_t vramBefore = runner.totalAllocatedVramBytes();
		const std::array<CrowdThreatImpulse, 1> steadyThreat = {
			makeOneShotThreatImpulse( CrowdFloat2{ 99999.0f, 99999.0f }, 100.0f, 0.25f ),
		};
		for ( int k = 0; k < 5; ++k ) {
			id<MTLCommandBuffer> stepCmd = [queue commandBuffer];
			require( stepCmd != nil, "D4 steady-state commandBuffer failed" );
			const uint64_t preAllocs = measureAllocs( [&]() {
				const GpuCrowdSimParams pStep = makeGpuCrowdSimParams(
					cfg, kN, 1.0f / 60.0f, CrowdFloat2{ 50000.0f, 50000.0f }, 1u, 0u, {}, {}, kN );
				require( runner.uploadThreats( steadyThreat ), "D4 steady uploadThreats failed" );
				(void)pStep;
			} );
			require( preAllocs == 0u, "GpuMassiveCrowdSim params + threat upload must do 0 C++ allocs" );

			const GpuCrowdSimParams pStep = makeGpuCrowdSimParams(
				cfg, kN, 1.0f / 60.0f, CrowdFloat2{ 50000.0f, 50000.0f }, 1u, 0u, {}, {}, kN );
			require( runner.encodeStepGpu( stepCmd, pStep ), "D4 steady encodeStepGpu failed" );
			[stepCmd commit];
			[stepCmd waitUntilCompleted];
			const uint64_t postAllocs = measureAllocs( [&]() {
				require( runner.finalizeStepGpu( stepCmd ), "D4 steady finalizeStepGpu failed" );
				(void)runner.heroPromotions();
				(void)runner.counters();
			} );
			require( postAllocs == 0u, "GpuMassiveCrowdSim finalizeStepGpu + readback must do 0 C++ allocs" );
		}
		require( runner.totalAllocatedVramBytes() == vramBefore,
				 "Steady-state GPU crowd steps must allocate 0 additional Metal VRAM bytes" );
	}

	std::printf( "[PASS Suite D] GpuMassiveCrowdSim M5 Max Metal 3.1: bit-identical cells (12/128/640), "
				 "deterministic capped hero promos (8/64 == CPU), dt==0 zero-motion + one-shot threat + "
				 "capacity loss, completion-boundary ID swap, 0 VRAM growth / 0 C++ hot allocs\n" );
}

void testSuiteEAiAndGameplayStudioGpuMassiveCrowd( id<MTLDevice> gpu, id<MTLLibrary> lib ) {
	using namespace engine::api;
	using namespace engine::ai;
	using namespace engine::ai::frontier;

	engine::core::ConfigRegistry reg( "OrraMetal" );
	AiAndGameplayStudio studio;
	auto initSt = studio.initialize( reg );
	require( bool( initSt ), "AiAndGameplayStudio::initialize failed" );
	auto crowdCfgRes = engine::core::loadConfig<CrowdSteeringConfig>( reg );
	require( bool( crowdCfgRes ), "CrowdSteeringConfig load failed" );
	CrowdSteeringSystem cpuCrowd( crowdCfgRes.value() );

	// 1. Negative control: CPU-only enableGpuMassiveCrowd() MUST refuse GPU stepping until initializeGpu() is called.
	auto cpuOnlyRes = studio.enableGpuMassiveCrowd();
	require( bool( cpuOnlyRes ) && cpuOnlyRes.value() != nullptr && !cpuOnlyRes.value()->isGpuReady(),
			 "CPU-only enableGpuMassiveCrowd must not claim GPU readiness before initializeGpu()" );
	auto uninitStep = cpuOnlyRes.value()->stepGpuAndSyncHeroes(
		1.0f / 60.0f, CrowdFloat2{ 0.0f, 0.0f }, cpuCrowd );
	require( !uninitStep && uninitStep.error().code == StudioErrorCode::NotInitialized,
			 "Uninitialized GpuMassiveCrowdRuntime must reject stepGpuAndSyncHeroes explicitly" );

	// 2. Supported Metal 3.1 GPU opt-in via public AiAndGameplayStudio::enableGpuMassiveCrowdGpu().
	id<MTLCommandQueue> queue = [gpu newCommandQueue];
	require( queue != nil, "Suite E commandQueue creation failed" );
	auto gpuRes = studio.enableGpuMassiveCrowdGpu( gpu, queue, lib, 256u, "OrraMetal" );
	require( bool( gpuRes ) && gpuRes.value() != nullptr && gpuRes.value()->isGpuReady(),
			 "AiAndGameplayStudio::enableGpuMassiveCrowdGpu failed on M5 Max" );
	GpuMassiveCrowdRuntime& rt = *gpuRes.value();

	// Upload 64 crowd agents: 6 inside hero radius around (0,0) and 58 far away at (15000, 0).
	constexpr uint32_t kN = 64u;
	std::vector<FrontierCrowdAgent> agents( kN );
	for ( uint32_t i = 0u; i < kN; ++i ) {
		FrontierCrowdAgent a{};
		if ( i < 6u ) {
			a.posXZ = CrowdFloat2{ float( i ) * 80.0f, 0.0f };
		} else {
			a.posXZ = CrowdFloat2{ 15000.0f + float( i ) * 90.0f, 0.0f };
		}
		a.velXZ = CrowdFloat2{ 120.0f, 0.0f };
		a.goalXZ = CrowdFloat2{ 20000.0f, 0.0f };
		a.flags = static_cast<uint16_t>( kCrowdFlagActive | ( CrowdLodMid << kCrowdFlagLodShift ) );
		a.faction = 0u;
		a.state = CrowdStateWalk;
		agents[i] = a;
	}
	require( bool( rt.uploadAgents( agents ) ), "Suite E uploadAgents failed" );
	const size_t flowElems = size_t( rt.config.flowGridWidth ) * size_t( rt.config.flowGridHeight );
	std::vector<uint32_t> flowZero( flowElems, 0u );
	require( bool( rt.uploadFlowField( flowZero ) ), "Suite E uploadFlowField failed" );

	// 3. Register paced worker on shared SystemScheduler allocator & verify sleep-when-idle (0 idle ticks)!
	engine::events::EventBus bus;
	engine::tick::SystemScheduler scheduler( bus, false );
	auto stepDoneCur = bus.subscribe<GpuMassiveCrowdStepCompletedEvent>();
	const auto domId = rt.registerWorkerWithScheduler( scheduler, bus, &cpuCrowd );
	require( domId >= engine::tick::kFirstApplicationDomainId &&
				 scheduler.findDomainId( "GpuMassiveCrowdWorker" ) == domId,
			 "GpuMassiveCrowdWorker must register on shared application domain allocator" );

	// Still asleep before wake event -> 0 ticks!
	(void)scheduler.advanceBy( 50'000'000ull );
	require( rt.workerTicksExecuted == 0ull && rt.gpuDispatchesCompleted == 0ull,
			 "GpuMassiveCrowdWorker must sleep with 0 idle ticks before wake event" );

	// Wake worker with camera at (0, 0) -> live GPU step promotes nearby agents into CrowdSteeringSystem!
	bus.publish( scheduler.nowNs(), engine::events::kGlobalDomain,
				 GpuMassiveCrowdWakeEvent{ kN, 0u, 0.0f, 0.0f, 0u } );
	(void)scheduler.advanceBy( 35'000'000ull );
	const auto stepEvents = bus.drain( stepDoneCur );
	require( rt.gpuDispatchesCompleted >= 1ull && !stepEvents.empty(),
			 "GpuMassiveCrowdWorker must dispatch live GPU crowd steps and emit completion events" );
	require( rt.lastStepReport.activeCpuHeroes >= 6u && rt.lastStepReport.gpuPromotedMaskCount >= 6u &&
				 rt.lastStepReport.dualOwnedCount == 0u && rt.lastStepReport.oneOwnerInvariantVerified,
			 "Observable GPU->CPU hero handoff failed or violated one-owner-per-agent invariant" );

	// 4. Move camera far away -> CPU heroes demote cleanly and hand ownership BACK to GPU!
	auto stepDemote1 = rt.stepGpuAndSyncHeroes( 1.0f / 60.0f, CrowdFloat2{ -50000.0f, 0.0f }, cpuCrowd );
	require( bool( stepDemote1 ) && stepDemote1.value().oneOwnerInvariantVerified,
			 "Step collecting demotions failed" );
	auto stepDemote2 = rt.stepGpuAndSyncHeroes( 1.0f / 60.0f, CrowdFloat2{ -50000.0f, 0.0f }, cpuCrowd );
	require( bool( stepDemote2 ) && stepDemote2.value().demotedThisStep >= 6u &&
				 stepDemote2.value().activeCpuHeroes == 0u && stepDemote2.value().gpuPromotedMaskCount == 0u &&
				 stepDemote2.value().oneOwnerInvariantVerified,
			 "CPU->GPU hero demotion handback must clear CPU heroes and restore GPU ownership cleanly" );

	std::printf( "[PASS Suite E] AiAndGameplayStudio::enableGpuMassiveCrowdGpu live Metal 3.1 opt-in: "
				 "dispatches=%llu, promoted->demoted=%u->0, dualOwned=0 (strict 1-owner invariant), "
				 "SystemScheduler worker paced & 0 idle ticks!\n",
				 static_cast<unsigned long long>( rt.gpuDispatchesCompleted ),
				 stepDemote2.value().demotedThisStep );
}

} // namespace

int main() {
	@autoreleasepool {
		testSuiteASocialMemory();
		testSuiteBHearingAndCortexDelivery();
		testSuiteCPerception();

		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		require( gpu != nil, "No Apple Silicon Metal GPU available for Suite D" );
		id<MTLLibrary> lib = compileCrowdMetalLib( gpu );
		testSuiteDGpuMassiveCrowdSim( gpu, lib );
		testSuiteEAiAndGameplayStudioGpuMassiveCrowd( gpu, lib );

		std::printf( "\nALL 5 AI TIME, FRONTIER CROWD & STUDIO OPT-IN AUDIT SUITES PASSED "
					 "(0 failures, 0 steady-state hot-path allocs)!\n" );
		return 0;
	}
}
