// Comprehensive Verification, Memory-Footprint & M5 Max 18-Core Benchmark Suite
// for OrraMetal Frontier Character AI (Lane 2):
//   1. BeliefAndTheoryOfMind.hpp: subjective belief bank (8 inline + overflow),
//      telephone-game rumor distortion (3-hop + skeptic vs paranoid divergence),
//      missing-ally roll-call deduction & clue tasks, 2nd-order Theory-of-Mind.
//   2. RelationshipsAndNemesis.hpp: 24 B DyadicBond, personal tragedy & command
//      chain succession (Captain fracture vs Rival promotion, Mentor vengeance),
//      emergent Nemesis scars -> non-cheating counter-traits, rank elevation,
//      dialogue memory facts & bit-exact CRC32 binary serialization.
//   3. MicroBehaviorsAndPresence.hpp: priority gaze arbitrator with staggered
//      eye->head->torso springs at t=60ms, social gaze aversion, threat override
//      & blink suppression, Hall's proxemic personal-space rings (friend vs
//      intimidated citizen), and context-driven micro-behaviors with cooldowns.
//   4. Strictly opt-in ECS traits, upward config overrides (32 beliefs / 64 bonds
//      / 32 scars), negative schema controls, 2,048-NPC 1T == 18T bit-exact
//      determinism, 0 steady-state allocs, and < 260 B/NPC combined (> 45x < UE 5.9).

#include "Engine/AI/Character/BeliefAndTheoryOfMind.hpp"
#include "Engine/AI/Character/MicroBehaviorsAndPresence.hpp"
#include "Engine/AI/Character/RelationshipsAndNemesis.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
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

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max( std::size_t( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, align, sz ? sz : 1u ) == 0 && p )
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

using namespace engine::ai::character;
using namespace engine::core;
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "CharacterBeliefsNemesisPresenceTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

uint64_t measureAllocs( auto&& fn ) {
	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gTrackedAllocs.load( std::memory_order_seq_cst );
}

// ============================================================================
// 1. Mirrored Configs, Upward Overrides & Strict Negative Schema Controls
// ============================================================================
void testConfigsOverridesAndNegativeControls() {
	ConfigRegistry registry;
	auto bRes = BeliefAndTheoryOfMindConfig::loadDefaultConfig( registry );
	if ( !bRes )
		std::fprintf( stderr, "Belief config error: %s\n", bRes.error().format().c_str() );
	require( bool( bRes ), "belief_and_theory_of_mind_config.json must load cleanly" );
	require( bRes.value()->maxBeliefsPerNpc == 8u, "default max_beliefs_per_npc must be 8" );

	auto rRes = RelationshipsAndNemesisConfig::loadDefaultConfig( registry );
	if ( !rRes )
		std::fprintf( stderr, "Relationships config error: %s\n", rRes.error().format().c_str() );
	require( bool( rRes ), "relationships_and_nemesis_config.json must load cleanly" );
	require( rRes.value()->maxBondsPerNpc == 8u, "default max_bonds_per_npc must be 8" );
	require( rRes.value()->maxScarsPerNemesis == 8u, "default max_scars_per_nemesis must be 8" );

	auto pRes = MicroBehaviorsAndPresenceConfig::loadDefaultConfig( registry );
	if ( !pRes )
		std::fprintf( stderr, "Presence config error: %s\n", pRes.error().format().c_str() );
	require( bool( pRes ), "micro_behaviors_and_presence_config.json must load cleanly" );
	require( pRes.value()->gaze.omegaEyeRadS > pRes.value()->gaze.omegaHeadRadS,
			 "omega_eye_rad_s must exceed omega_head_rad_s" );

	// Upward config overrides (zero arbitrary hard caps!):
	//   max_beliefs_per_npc = 32, max_bonds_per_npc = 64, max_scars_per_nemesis = 32
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson( "AI/Character/BeliefAndTheoryOfMind", R"({"max_beliefs_per_npc": 32})" );
		ovReg.setEngineOverrideJson( "AI/Character/RelationshipsAndNemesis",
									 R"({"max_bonds_per_npc": 64, "max_scars_per_nemesis": 32})" );

		auto bOv = BeliefAndTheoryOfMindConfig::loadDefaultConfig( ovReg );
		require( bool( bOv ) && bOv.value()->maxBeliefsPerNpc == 32u,
				 "upward override max_beliefs_per_npc=32 must succeed" );

		auto rOv = RelationshipsAndNemesisConfig::loadDefaultConfig( ovReg );
		require( bool( rOv ) && rOv.value()->maxBondsPerNpc == 64u && rOv.value()->maxScarsPerNemesis == 32u,
				 "upward override max_bonds_per_npc=64 & max_scars_per_nemesis=32 must succeed" );

		// Prove SubjectiveBeliefBank 8 inline fast-path + 24 overflow = 32 beliefs!
		SubjectiveBeliefBank bank( bOv.value()->maxBeliefsPerNpc );
		for ( uint32_t i = 1u; i <= 32u; ++i ) {
			SubjectiveBelief sb{};
			sb.subjectId = 1000u + i;
			sb.factKind = BeliefFactKind::HostileLocation;
			sb.provenance = BeliefProvenance::SawDirectly;
			sb.confidence01 = 0.85f;
			sb.timestampSec = float( i );
			require( bank.upsert( sb, float( i ) ), "bank upsert up to 32 must succeed" );
		}
		require( bank.size() == 32u && bank.inlineCount() == 8u && bank.overflowCount() == 24u,
				 "SubjectiveBeliefBank must hold 8 inline + 24 overflow = 32" );

		// Prove BeliefAndTheoryOfMindWorld holds 32 beliefs on a single NPC!
		BeliefAndTheoryOfMindConfig bCfg = *bOv.value();
		bCfg.maxNpcs = 4u;
		BeliefAndTheoryOfMindWorld bWorld( bCfg );
		const uint32_t npc =
			bWorld.registerNpc( BeliefAgentDesc{ 1u, 0u, V3{ 0, 0, 0 }, 0.f, 0.2f, 0.2f, 0.f } );
		for ( uint32_t i = 1u; i <= 32u; ++i ) {
			require( bWorld.recordBelief( npc, 2000u + i, BeliefFactKind::HostileLocation,
										  BeliefProvenance::SawDirectly, V3{ float( i * 10 ), 0.f, 0.f }, 0.9f,
										  float( i ) ),
					 "world recordBelief up to 32 must succeed" );
		}
		require( bWorld.beliefCount( npc ) == 32u, "world NPC must retain all 32 beliefs" );
		require( bWorld.findBelief( npc, 2032u, BeliefFactKind::HostileLocation ) != nullptr,
				 "32nd belief must be queryable" );

		// Prove RelationshipsAndNemesisWorld holds 64 bonds & 32 nemesis scars!
		RelationshipsAndNemesisConfig rCfg = *rOv.value();
		rCfg.maxNpcs = 4u;
		RelationshipsAndNemesisWorld rWorld( rCfg );
		const uint32_t leader =
			rWorld.registerNpc( SocialAgentDesc{ 10u, 1u, command_rank::kCaptain, 0.8f, 0.8f, 0.8f } );
		for ( uint32_t i = 1u; i <= 64u; ++i ) {
			DyadicBond bond{};
			bond.otherEntityId = 5000u + i;
			bond.affinity = 0.5f;
			bond.respect = 0.6f;
			bond.roleTag = BondRoleTag::Ally;
			require( rWorld.setBond( leader, bond ), "setBond up to 64 must succeed" );
		}
		require( rWorld.bondCount( leader ) == 64u, "NPC must retain all 64 bonds" );
		require( rWorld.findBond( leader, 5064u ) != nullptr, "64th bond must be queryable" );

		for ( uint32_t i = 1u; i <= 32u; ++i ) {
			EncounterScar sc{};
			sc.encounterId = 800u + i;
			sc.opponentEntityId = 999u;
			sc.timestampSec = float( i * 10u );
			sc.locationTagHash = 0x12340000u + i;
			sc.kind = static_cast<EncounterScarKind>( 1u + ( i % 8u ) );
			sc.setSeverity01( 0.8f );
			require( rWorld.recordNemesisScar( leader, sc ), "recordNemesisScar up to 32 must succeed" );
		}
		const NemesisProfile* np = rWorld.findNemesis( leader );
		require( np != nullptr && np->scarCount() == 32u, "NemesisProfile must retain all 32 scars" );

		const auto bytes = np->serializeBinary();
		NemesisProfile restored( 8u );
		auto dec = restored.deserializeFromBuffer( bytes );
		require( bool( dec ) && restored.scarCount() == 32u && restored.digest() == np->digest(),
				 "32-scar NemesisProfile must round-trip bit-exact through binary serialization" );
	}

	// Strict negative schema controls across all 3 subsystems!
	{
		// 1. Unknown key rejected
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "AI/Character/BeliefAndTheoryOfMind", R"({"unknown_typo_key": 42})" );
		auto r = BeliefAndTheoryOfMindConfig::loadDefaultConfig( neg );
		require( !r && r.error().code == ConfigErrorCode::UnknownKey,
				 "unknown key in BeliefAndTheoryOfMind must fail with UnknownKey" );
	}
	{
		// 2. Schema version mismatch rejected
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "AI/Character/RelationshipsAndNemesis", R"({"schema_version": 2})" );
		auto r = RelationshipsAndNemesisConfig::loadDefaultConfig( neg );
		require( !r && r.error().code == ConfigErrorCode::SchemaVersionMismatch,
				 "wrong schema_version must fail with SchemaVersionMismatch" );
	}
	{
		// 3. Zero cap range violation rejected
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "AI/Character/BeliefAndTheoryOfMind", R"({"max_beliefs_per_npc": 0})" );
		auto r = BeliefAndTheoryOfMindConfig::loadDefaultConfig( neg );
		require( !r && r.error().code == ConfigErrorCode::RangeViolation,
				 "max_beliefs_per_npc=0 must fail with RangeViolation" );
	}
	{
		// 4. Cross-field belief threshold inversion rejected
		ConfigRegistry neg;
		neg.setEngineOverrideJson(
			"AI/Character/BeliefAndTheoryOfMind",
			R"({"min_retained_confidence": 0.5, "dismiss_belief_confidence_threshold": 0.2})" );
		auto r = BeliefAndTheoryOfMindConfig::loadDefaultConfig( neg );
		require( !r && r.error().code == ConfigErrorCode::RangeViolation,
				 "min_retained_confidence > dismiss threshold must fail" );
	}
	{
		// 5. Inverted gaze omega hierarchy rejected
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "AI/Character/MicroBehaviorsAndPresence",
								   R"({"gaze": {"omega_eye_rad_s": 10.0, "omega_head_rad_s": 20.0}})" );
		auto r = MicroBehaviorsAndPresenceConfig::loadDefaultConfig( neg );
		require( !r && r.error().code == ConfigErrorCode::RangeViolation,
				 "omega_eye <= omega_head must fail with RangeViolation" );
	}
	{
		// 6. Inverted Hall proxemic ring order rejected
		ConfigRegistry neg;
		neg.setEngineOverrideJson(
			"AI/Character/MicroBehaviorsAndPresence",
			R"({"proxemics": {"intimate_radius_cm": 150.0, "personal_radius_cm": 120.0}})" );
		auto r = MicroBehaviorsAndPresenceConfig::loadDefaultConfig( neg );
		require( !r && r.error().code == ConfigErrorCode::RangeViolation,
				 "intimate_radius >= personal_radius must fail with RangeViolation" );
	}
	{
		// 7. Missing required key rejected
		auto parsed = parseConfigJson( R"({"schema_version": 1, "max_npcs": 64})", "inline_missing.json" );
		require( bool( parsed ), "valid json object" );
		auto r = RelationshipsAndNemesisConfig::fromConfig( parsed.value().asObject(), "inline_missing.json" );
		require( !r && r.error().code == ConfigErrorCode::MissingRequiredKey,
				 "missing required key must fail with MissingRequiredKey" );
	}
	std::printf( "[PASS] Mirrored configs, upward overrides (32 beliefs / 64 bonds / 32 scars) & 7 negative "
				 "schema controls\n" );
}

// ============================================================================
// 2. Subjective Beliefs, Telephone-Game Distortion, Deduction & Theory-of-Mind
// ============================================================================
void testBeliefsRumorDistortionAndTheoryOfMind() {
	ConfigRegistry registry;
	const BeliefAndTheoryOfMindConfig cfg = *BeliefAndTheoryOfMindConfig::loadDefaultConfig( registry ).value();
	BeliefAndTheoryOfMindWorld world( cfg );

	const uint32_t g0 =
		world.registerNpc( BeliefAgentDesc{ 101u, 102u, V3{ 0.f, 0.f, 0.f }, 0.f, 0.20f, 0.20f, 0.f } );
	const uint32_t g1 =
		world.registerNpc( BeliefAgentDesc{ 102u, 101u, V3{ 400.f, 0.f, 0.f }, 0.f, 0.20f, 0.20f, 0.f } );
	const uint32_t g2 =
		world.registerNpc( BeliefAgentDesc{ 103u, 0u, V3{ 800.f, 0.f, 0.f }, 0.f, 0.20f, 0.20f, 0.f } );
	const uint32_t g3 =
		world.registerNpc( BeliefAgentDesc{ 104u, 0u, V3{ 1200.f, 0.f, 0.f }, 0.f, 0.20f, 0.20f, 0.f } );
	const uint32_t skeptic =
		world.registerNpc( BeliefAgentDesc{ 105u, 0u, V3{ 300.f, 200.f, 0.f }, 0.f, 0.05f, 0.92f, 0.f } );
	const uint32_t paranoid =
		world.registerNpc( BeliefAgentDesc{ 106u, 0u, V3{ 300.f, -200.f, 0.f }, 0.f, 0.92f, 0.05f, 0.f } );
	const uint32_t distant =
		world.registerNpc( BeliefAgentDesc{ 107u, 0u, V3{ 9000.f, 0.f, 0.f }, 0.f, 0.20f, 0.20f, 0.f } );

	// A. Direct visual sighting stays exact (distortionHops = 0, uncertaintyCm = 0, no omniscient sharing!).
	const V3 exactHostilePos{ 1525.0f, -340.0f, 10.0f };
	require( world.recordBelief( g0, 777u, BeliefFactKind::HostileLocation, BeliefProvenance::SawDirectly,
								 exactHostilePos, 0.95f, 10.0f ),
			 "direct sighting record must succeed" );
	const SubjectiveBelief* b0 = world.findBelief( g0, 777u, BeliefFactKind::HostileLocation );
	require( b0 != nullptr, "witness must hold direct belief" );
	require( b0->distortionHops == 0u && b0->uncertaintyCm == 0u &&
				 b0->provenance == BeliefProvenance::SawDirectly,
			 "direct sighting must have 0 hops and 0 uncertainty" );
	require( b0->posX == exactHostilePos.x && b0->posY == exactHostilePos.y && b0->posZ == exactHostilePos.z,
			 "direct sighting position must be bit-exact" );
	require( world.findBelief( g1, 777u, BeliefFactKind::HostileLocation ) == nullptr,
			 "uninformed ally must NOT omnisciently know witness belief" );

	// B. Physical range gate blocks telepathic rumor sharing.
	const RelayResult outOfRange =
		world.relayBeliefToAlly( g0, distant, 777u, BeliefFactKind::HostileLocation, 11.0f, true );
	require( outOfRange.outcome == RelayOutcome::RejectedOutOfRange,
			 "relay beyond max_relay_range_cm must be rejected" );

	// C. 3-hop telephone game: g0 -> g1 -> g2 -> g3 increases positional uncertainty & drifts position.
	const RelayResult h1 = world.relayBeliefToAlly( g0, g1, 777u, BeliefFactKind::HostileLocation, 11.0f );
	const RelayResult h2 = world.relayBeliefToAlly( g1, g2, 777u, BeliefFactKind::HostileLocation, 12.0f );
	const RelayResult h3 = world.relayBeliefToAlly( g2, g3, 777u, BeliefFactKind::HostileLocation, 13.0f );
	require( h1.outcome == RelayOutcome::Accepted && h2.outcome == RelayOutcome::Accepted &&
				 h3.outcome == RelayOutcome::Accepted,
			 "3-hop neutral relay chain must succeed" );
	const SubjectiveBelief* b1 = world.findBelief( g1, 777u, BeliefFactKind::HostileLocation );
	const SubjectiveBelief* b2 = world.findBelief( g2, 777u, BeliefFactKind::HostileLocation );
	const SubjectiveBelief* b3 = world.findBelief( g3, 777u, BeliefFactKind::HostileLocation );
	require( b1 && b2 && b3, "all 3 hop receivers must hold belief" );
	require( b1->distortionHops == 1u && b2->distortionHops == 2u && b3->distortionHops == 3u,
			 "distortionHops must increment on each relay hop" );
	require( b0->uncertaintyCm < b1->uncertaintyCm && b1->uncertaintyCm < b2->uncertaintyCm &&
				 b2->uncertaintyCm < b3->uncertaintyCm,
			 "uncertaintyCm must strictly grow across 3 rumor hops" );
	const float drift3 = std::hypot( b3->posX - exactHostilePos.x, b3->posY - exactHostilePos.y );
	require( drift3 > 20.0f, "3-hop rumor position must accumulate measurable drift" );

	// D. Skeptic vs Paranoid divergence on weak brush-rustle / extinguished-light cue.
	require( world.recordBelief( g0, 888u, BeliefFactKind::ExtinguishedLight, BeliefProvenance::HeardCue,
								 V3{ 250.f, 50.f, 0.f }, 0.48f, 14.0f ),
			 "record weak heard cue" );
	const RelayResult skepRes =
		world.relayBeliefToAlly( g0, skeptic, 888u, BeliefFactKind::ExtinguishedLight, 14.5f );
	const RelayResult paraRes =
		world.relayBeliefToAlly( g0, paranoid, 888u, BeliefFactKind::ExtinguishedLight, 14.5f );
	require( skepRes.outcome == RelayOutcome::DismissedBySkeptic,
			 "skeptical guard must dismiss weak secondhand cue" );
	require( world.findStrongestBeliefForSubject( skeptic, 888u ) == nullptr,
			 "dismissed cue must not pollute skeptic belief bank" );
	require( paraRes.outcome == RelayOutcome::EscalatedByParanoia, "paranoid sentry must escalate weak cue" );
	const SubjectiveBelief* paraBelief = world.findBelief( paranoid, 888u, BeliefFactKind::AmbushSuspected );
	require( paraBelief != nullptr && ( paraBelief->flags & belief_flags::kEscalated ) != 0u &&
				 paraBelief->confidence01.value() > skepRes.transmittedBelief.confidence01.value() + 0.30f,
			 "paranoid sentry must hold escalated AmbushSuspected belief with much higher confidence" );

	// E. Missing-Ally roll-call deduction & clue-specific InvestigationTasks.
	const InvestigationTask beforeTimeout = world.evaluateDeductionsForAgent( g1, 10.0f, 0.0f );
	require( world.findBelief( g1, 101u, BeliefFactKind::MissingAlly ) == nullptr,
			 "no MissingAlly before buddy check-in timeout" );
	(void)beforeTimeout;

	// Use fresh guard pair with no hostile belief so CheckLastSeen triggers strictly from MissingAlly!
	const uint32_t patrolA =
		world.registerNpc( BeliefAgentDesc{ 201u, 202u, V3{ 100.f, 100.f, 0.f }, 0.f, 0.2f, 0.2f, 0.0f } );
	const uint32_t patrolB =
		world.registerNpc( BeliefAgentDesc{ 202u, 201u, V3{ 600.f, 150.f, 0.f }, 0.f, 0.2f, 0.2f, 0.0f } );
	(void)patrolB;
	const InvestigationTask calmTask = world.evaluateDeductionsForAgent( patrolA, 12.0f, 0.0f );
	require( calmTask.kind == InvestigationTaskKind::None, "no task before roll-call timeout" );

	const InvestigationTask missingTask = world.evaluateDeductionsForAgent( patrolA, 22.0f, 0.0f );
	const SubjectiveBelief* missingBel = world.findBelief( patrolA, 202u, BeliefFactKind::MissingAlly );
	require( missingBel != nullptr && missingBel->provenance == BeliefProvenance::InferredFromClue,
			 "overdue roll-call must synthesize InferredFromClue MissingAlly belief" );
	require( missingTask.kind == InvestigationTaskKind::CheckLastSeen && missingTask.subjectId == 202u,
			 "missing buddy must emit CheckLastSeen investigation task" );

	// Adding BloodOrTracks alongside MissingAlly escalates to SplitSearchSweep!
	require( world.recordBelief( patrolA, 901u, BeliefFactKind::BloodOrTracks, BeliefProvenance::SawDirectly,
								 V3{ 550.f, 140.f, 0.f }, 0.80f, 22.5f ),
			 "record blood tracks" );
	const InvestigationTask sweepTask = world.evaluateDeductionsForAgent( patrolA, 23.0f, 0.0f );
	require( sweepTask.kind == InvestigationTaskKind::SplitSearchSweep,
			 "MissingAlly + BloodOrTracks must escalate to SplitSearchSweep" );

	// Standalone tracks -> FollowTracks; standalone extinguished light -> RelightTorch.
	const uint32_t tracker =
		world.registerNpc( BeliefAgentDesc{ 203u, 0u, V3{ 0.f, 0.f, 0.f }, 0.f, 0.2f, 0.2f, 0.f } );
	require( world.recordBelief( tracker, 902u, BeliefFactKind::BloodOrTracks, BeliefProvenance::SawDirectly,
								 V3{ 120.f, 0.f, 0.f }, 0.75f, 1.0f ),
			 "record tracks" );
	require( world.evaluateDeductionsForAgent( tracker, 1.5f, 0.0f ).kind ==
				 InvestigationTaskKind::FollowTracks,
			 "BloodOrTracks must emit FollowTracks" );

	const uint32_t lamplighter =
		world.registerNpc( BeliefAgentDesc{ 204u, 0u, V3{ 0.f, 0.f, 0.f }, 0.f, 0.2f, 0.2f, 0.f } );
	require( world.recordBelief( lamplighter, 903u, BeliefFactKind::ExtinguishedLight,
								 BeliefProvenance::SawDirectly, V3{ 80.f, 0.f, 0.f }, 0.80f, 1.0f ),
			 "record extinguished light" );
	require( world.evaluateDeductionsForAgent( lamplighter, 1.5f, 0.0f ).kind ==
				 InvestigationTaskKind::RelightTorch,
			 "ExtinguishedLight must emit RelightTorch" );

	// F. 2nd-Order Theory-of-Mind facing rotation sweep!
	TargetKnowledgeQuery q{};
	q.observerEntityId = 101u;
	q.targetEntityId = 999u;
	q.observerPosCm = V3{ 800.f, 0.f, 0.f };
	q.targetEyePosCm = V3{ 0.f, 0.f, 160.f };

	// Facing directly toward observer (0 deg, unoccluded) -> Compromised!
	q.targetForwardDir = V3{ 1.f, 0.f, 0.f };
	q.isOccluded = false;
	const TargetKnowledgeEstimate facingDirect = world.estimateTargetKnowledge( q );
	require( facingDirect.hasTag( tom_tags::kMyPositionCompromised ) &&
				 !facingDirect.hasTag( tom_tags::kTargetUnawareOfMe ),
			 "direct unobstructed gaze must flag MyPositionCompromised" );

	// Facing 70 deg away (outside 52 deg primary FOV, inside 88 deg peripheral / 95 deg wait arc)
	q.targetForwardDir = V3{ std::cos( 70.0f * kBeliefDegToRad ), std::sin( 70.0f * kBeliefDegToRad ), 0.f };
	const TargetKnowledgeEstimate facingSide = world.estimateTargetKnowledge( q );
	require( !facingSide.hasTag( tom_tags::kMyPositionCompromised ) &&
				 facingSide.hasTag( tom_tags::kTargetUnawareOfMe ) &&
				 facingSide.hasTag( tom_tags::kWaitUntilTargetTurnsAway ),
			 "70 deg target facing must emit TargetUnawareOfMe + WaitUntilTargetTurnsAway" );

	// Facing 165 deg away (turned away) -> TargetUnawareOfMe only, WaitUntilTargetTurnsAway clears!
	q.targetForwardDir = V3{ std::cos( 165.0f * kBeliefDegToRad ), std::sin( 165.0f * kBeliefDegToRad ), 0.f };
	const TargetKnowledgeEstimate turnedAway = world.estimateTargetKnowledge( q );
	require( turnedAway.hasTag( tom_tags::kTargetUnawareOfMe ) &&
				 !turnedAway.hasTag( tom_tags::kWaitUntilTargetTurnsAway ) &&
				 !turnedAway.hasTag( tom_tags::kMyPositionCompromised ),
			 "165 deg turned away must emit TargetUnawareOfMe and clear WaitUntilTargetTurnsAway" );

	// Occluded behind cover while target stares straight at cover -> WaitUntilTargetTurnsAway!
	q.targetForwardDir = V3{ 1.f, 0.f, 0.f };
	q.isOccluded = true;
	const TargetKnowledgeEstimate inCoverWatched = world.estimateTargetKnowledge( q );
	require( inCoverWatched.hasTag( tom_tags::kTargetUnawareOfMe ) &&
				 inCoverWatched.hasTag( tom_tags::kWaitUntilTargetTurnsAway ) &&
				 !inCoverWatched.hasTag( tom_tags::kMyPositionCompromised ),
			 "occluded observer facing target gaze must emit WaitUntilTargetTurnsAway" );

	// Fake retreat viable when previously spotted and retreating in lure window.
	q.isOccluded = false;
	q.observerPreviouslySpotted = true;
	q.observerRetreating = true;
	const TargetKnowledgeEstimate fakeRetreat = world.estimateTargetKnowledge( q );
	require( fakeRetreat.hasTag( tom_tags::kFakeRetreatViable ),
			 "previously spotted retreating observer in lure window must flag FakeRetreatViable" );

	std::printf( "[PASS] Beliefs (0-hop exact, 3-hop drift %.1f cm, skeptic vs paranoid), missing-ally "
				 "deduction & Theory-of-Mind\n",
				 drift3 );
}

// ============================================================================
// 3. Dyadic Tragedy, Command Chain Succession & Nemesis Evolution + Binary IO
// ============================================================================
void testRelationshipsSuccessionAndNemesisEvolution() {
	ConfigRegistry registry;
	const RelationshipsAndNemesisConfig cfg =
		*RelationshipsAndNemesisConfig::loadDefaultConfig( registry ).value();
	RelationshipsAndNemesisWorld world( cfg );

	// Squad 1: Captain, undisciplined subordinate, disciplined subordinate, bonded Rival, unbonded bystander.
	const uint32_t captain =
		world.registerNpc( SocialAgentDesc{ 300u, 1u, command_rank::kCaptain, 0.85f, 0.80f, 0.90f } );
	const uint32_t weakSub =
		world.registerNpc( SocialAgentDesc{ 301u, 1u, command_rank::kTrooper, 0.25f, 0.30f, 0.40f } );
	const uint32_t firmSub =
		world.registerNpc( SocialAgentDesc{ 302u, 1u, command_rank::kTrooper, 0.82f, 0.70f, 0.85f } );
	const uint32_t rival =
		world.registerNpc( SocialAgentDesc{ 303u, 1u, command_rank::kTrooper, 0.78f, 0.85f, 0.55f } );
	const uint32_t bystander =
		world.registerNpc( SocialAgentDesc{ 304u, 2u, command_rank::kTrooper, 0.20f, 0.20f, 0.20f } );
	(void)captain;

	DyadicBond subToCap{};
	subToCap.otherEntityId = 300u;
	subToCap.affinity = 0.45f;
	subToCap.respect = 0.75f;
	subToCap.roleTag = BondRoleTag::Captain;
	require( world.setBond( weakSub, subToCap ), "set weakSub -> captain bond" );
	require( world.setBond( firmSub, subToCap ), "set firmSub -> captain bond" );

	DyadicBond rivalToCap{};
	rivalToCap.otherEntityId = 300u;
	rivalToCap.affinity = -0.20f;
	rivalToCap.respect = 0.65f;
	rivalToCap.roleTag = BondRoleTag::Rival;
	require( world.setBond( rival, rivalToCap ), "set rival -> captain bond" );

	// Mentor + Brave Protege + Timid Sibling
	const uint32_t mentor =
		world.registerNpc( SocialAgentDesc{ 400u, 3u, command_rank::kTrooper, 0.90f, 0.90f, 0.90f } );
	const uint32_t protege =
		world.registerNpc( SocialAgentDesc{ 401u, 3u, command_rank::kTrooper, 0.70f, 0.85f, 0.95f } );
	const uint32_t timidSibling =
		world.registerNpc( SocialAgentDesc{ 402u, 3u, command_rank::kTrooper, 0.40f, 0.20f, 0.80f } );
	(void)mentor;

	DyadicBond protegeToMentor{};
	protegeToMentor.otherEntityId = 400u;
	protegeToMentor.affinity = 0.90f;
	protegeToMentor.respect = 0.95f;
	protegeToMentor.debt = 0.60f;
	protegeToMentor.roleTag = BondRoleTag::Mentor;
	require( world.setBond( protege, protegeToMentor ), "set protege -> mentor bond" );

	DyadicBond siblingToMentor{};
	siblingToMentor.otherEntityId = 400u;
	siblingToMentor.affinity = 0.95f;
	siblingToMentor.roleTag = BondRoleTag::Sibling;
	require( world.setBond( timidSibling, siblingToMentor ), "set sibling -> mentor bond" );

	// A. Kill Captain (300) by Killer (999) -> weakSub fractures, Rival promoted to ActingCaptain,
	//    firmSub rallies under Rival, unbonded bystander unaffected!
	std::array<TragedyOutcome, 16> capOutcomes{};
	const size_t nCapOut = world.onEntityFallen( 300u, 999u, 50.0f, capOutcomes );
	require( nCapOut == 3u, "exactly 3 bonded individuals must react to Captain falling" );
	require( world.agent( weakSub ).reaction == EmotionalReaction::CommandFracture,
			 "undisciplined subordinate must fracture when Captain falls" );
	require( world.agent( rival ).reaction == EmotionalReaction::RivalPromotedToCaptain &&
				 world.agent( rival ).commandRank == command_rank::kActingCaptain,
			 "bonded Rival must be promoted to acting Captain" );
	require( world.agent( firmSub ).reaction == EmotionalReaction::SubordinateRallied &&
				 world.agent( firmSub ).actingLeaderEntityId == 303u,
			 "disciplined subordinate must rally under promoted Rival" );
	require( world.agent( bystander ).reaction == EmotionalReaction::None,
			 "unbonded bystander must remain completely unaffected" );

	// B. Kill Mentor (400) by Killer (999) -> brave Protege triggers VengeanceSurge + KilledPartner grudge,
	//    timid Sibling triggers GriefFlight!
	std::array<TragedyOutcome, 16> mentorOutcomes{};
	const size_t nMentorOut = world.onEntityFallen( 400u, 999u, 60.0f, mentorOutcomes );
	require( nMentorOut == 2u, "exactly 2 bonded individuals must react to Mentor falling" );
	require( world.agent( protege ).reaction == EmotionalReaction::VengeanceSurge,
			 "brave protege must trigger VengeanceSurge on Mentor death" );
	const DyadicBond* protegeGrudge = world.findBond( protege, 999u );
	require( protegeGrudge != nullptr && protegeGrudge->grudge.value() >= 0.60f &&
				 protegeGrudge->hasRole( BondRoleTag::KilledPartner ),
			 "protege must gain severe KilledPartner grudge against killer" );
	require( world.agent( timidSibling ).reaction == EmotionalReaction::GriefFlight,
			 "low-bravery sibling must trigger GriefFlight on tragedy" );

	// C. Emergent Nemesis Scar Evolution: BurnedByFire + ParriedOut -> FireproofCloak + AntiParryDelay + Rank!
	const uint32_t survivor = rival;
	const uint32_t locGate = hashRelationshipFactKey( "district.dockyard_gate" );
	const uint32_t locAlley = hashRelationshipFactKey( "district.clocktower_alley" );

	EncounterScar burnScar{};
	burnScar.encounterId = 101u;
	burnScar.opponentEntityId = 999u;
	burnScar.timestampSec = 120.0f;
	burnScar.locationTagHash = locGate;
	burnScar.kind = EncounterScarKind::BurnedByFire;
	burnScar.setSeverity01( 0.90f );
	require( world.recordNemesisScar( survivor, burnScar ), "record BurnedByFire scar" );

	EncounterScar parryScar{};
	parryScar.encounterId = 102u;
	parryScar.opponentEntityId = 999u;
	parryScar.timestampSec = 310.0f;
	parryScar.locationTagHash = locAlley;
	parryScar.kind = EncounterScarKind::ParriedOut;
	parryScar.setSeverity01( 0.85f );
	require( world.recordNemesisScar( survivor, parryScar ), "record ParriedOut scar" );

	const NemesisProfile* nem = world.findNemesis( survivor );
	require( nem != nullptr, "survivor must have NemesisProfile" );
	require( nem->hasTrait( nemesis_traits::kFireproofCloak ), "BurnedByFire must evolve FireproofCloak" );
	require( nem->hasTrait( nemesis_traits::kAntiParryDelay ), "ParriedOut must evolve AntiParryDelay" );
	require( nem->hasTrait( nemesis_traits::kGrudgeEnrage ), "combined scars must trigger GrudgeEnrage" );
	require( nem->nemesisRank >= 3u, "2 survived encounters + 2 distinct scars must elevate nemesisRank >= 3" );

	// Verify exact DialogueMemoryFacts reference encounter 101 & 102 + traits!
	std::array<DialogueMemoryFact, 16> memFacts{};
	const size_t nFacts = nem->emitDialogueMemoryFacts( memFacts );
	require( nFacts >= 6u, "must emit rank + 2 scar facts + >=3 counter-trait facts" );
	bool sawBurnFact = false, sawParryFact = false, sawFireproofFact = false, sawAntiParryFact = false;
	for ( size_t i = 0u; i < nFacts; ++i ) {
		const auto& f = memFacts[i];
		if ( f.factKeyHash == nemesis_dialogue_keys::kScarBurnedByFire && f.encounterId == 101u &&
			 f.locationTagHash == locGate )
			sawBurnFact = true;
		if ( f.factKeyHash == nemesis_dialogue_keys::kScarParriedOut && f.encounterId == 102u &&
			 f.locationTagHash == locAlley )
			sawParryFact = true;
		if ( f.factKeyHash == nemesis_dialogue_keys::kCounterFireproofCloak )
			sawFireproofFact = true;
		if ( f.factKeyHash == nemesis_dialogue_keys::kCounterAntiParryDelay )
			sawAntiParryFact = true;
	}
	require( sawBurnFact && sawParryFact && sawFireproofFact && sawAntiParryFact,
			 "DialogueMemoryFacts must accurately reference prior encounter IDs, locations & counter-traits" );

	// Zero-allocation binary serialization + bit-exact round-trip + corruption rejection!
	std::array<uint8_t, 512> wireBuf{};
	size_t written = 0u;
	const uint64_t serAllocs = measureAllocs( [&]() {
		auto sRes = nem->serializeToBuffer( wireBuf );
		require( bool( sRes ), "serializeToBuffer must succeed" );
		written = sRes.value();
	} );
	require( serAllocs == 0u, "serializeToBuffer must perform 0 heap allocations" );
	require( written == nem->serializedByteSize(), "written byte count must match serializedByteSize" );

	NemesisProfile restored( cfg.maxScarsPerNemesis );
	auto decRes = restored.deserializeFromBuffer( std::span<const uint8_t>( wireBuf.data(), written ) );
	require( bool( decRes ), "deserializeFromBuffer must succeed" );
	require( restored.digest() == nem->digest(), "deserialized NemesisProfile digest must be bit-exact" );
	require( restored.counterTraitsMask == nem->counterTraitsMask && restored.nemesisRank == nem->nemesisRank &&
				 restored.scarCount() == 2u,
			 "deserialized NemesisProfile fields must match exactly" );

	// Negative wire corruption tests (ready for AtomicSaveJournal integrity verification!).
	{
		std::vector<uint8_t> badCrc( wireBuf.begin(), wireBuf.begin() + ptrdiff_t( written ) );
		badCrc[12] ^= 0x01u;
		NemesisProfile tmp;
		auto r = tmp.deserializeFromBuffer( badCrc );
		require( !r && r.error() == NemesisSerializationError::ChecksumMismatch,
				 "1-bit flip must fail with ChecksumMismatch" );

		std::vector<uint8_t> trunc( wireBuf.begin(), wireBuf.begin() + ptrdiff_t( written - 4u ) );
		auto r2 = tmp.deserializeFromBuffer( trunc );
		require( !r2 && r2.error() == NemesisSerializationError::Truncated,
				 "truncated payload must fail with Truncated" );

		std::vector<uint8_t> trail( wireBuf.begin(), wireBuf.begin() + ptrdiff_t( written ) );
		trail.push_back( 0xAAu );
		auto r3 = tmp.deserializeFromBuffer( trail );
		require( !r3 && r3.error() == NemesisSerializationError::TrailingBytes,
				 "trailing bytes must fail with TrailingBytes" );

		std::vector<uint8_t> badMagic( wireBuf.begin(), wireBuf.begin() + ptrdiff_t( written ) );
		badMagic[0] ^= 0xFFu;
		auto r4 = tmp.deserializeFromBuffer( badMagic );
		require( !r4 && r4.error() == NemesisSerializationError::InvalidMagic,
				 "bad magic must fail with InvalidMagic" );
	}

	// Verify mercy path -> RespectfulDuelist!
	const uint32_t sparedFoe = firmSub;
	EncounterScar mercyScar{};
	mercyScar.encounterId = 103u;
	mercyScar.opponentEntityId = 999u;
	mercyScar.timestampSec = 400.0f;
	mercyScar.kind = EncounterScarKind::SparedMercifully;
	mercyScar.setSeverity01( 1.0f );
	require( world.recordNemesisScar( sparedFoe, mercyScar ), "record SparedMercifully scar" );
	const NemesisProfile* duelNem = world.findNemesis( sparedFoe );
	require( duelNem != nullptr && duelNem->hasTrait( nemesis_traits::kRespectfulDuelist ),
			 "SparedMercifully must evolve RespectfulDuelist" );

	std::printf( "[PASS] Dyadic tragedy, Captain succession, Mentor vengeance & Nemesis evolution (rank=%u, "
				 "%zu B wire, 0 allocs)\n",
				 unsigned( nem->nemesisRank ), written );
}

// ============================================================================
// 4. Gaze Choreography, Hall's Proxemics & Context-Driven Micro-Behaviors
// ============================================================================
void testGazeProxemicsAndMicroBehaviors() {
	ConfigRegistry registry;
	const MicroBehaviorsAndPresenceConfig cfg =
		*MicroBehaviorsAndPresenceConfig::loadDefaultConfig( registry ).value();
	MicroBehaviorsAndPresenceWorld world( cfg );

	// A. Staggered Gaze Saccade -> Head -> Torso at t = 60 ms!
	const uint32_t guard = world.registerNpc( 500u );
	GazeCandidate target{};
	target.targetId = 900u;
	target.targetYawRelRad = 45.0f * kPresenceDegToRad;
	target.targetPitchRad = 8.0f * kPresenceDegToRad;
	target.priority = GazePriority::TaskFocus;

	GazePoseOutput pose60{};
	const std::array<GazeCandidate, 1> singleTarget = { target };
	for ( int i = 0; i < 4; ++i ) // 4 * 15 ms = 60 ms
		pose60 = world.stepGaze( guard, singleTarget, 0.015f );

	require( std::abs( pose60.eyeYawRad ) > std::abs( pose60.headYawRad ) &&
				 std::abs( pose60.headYawRad ) > std::abs( pose60.torsoYawRad ) &&
				 std::abs( pose60.torsoYawRad ) > 0.001f,
			 "at t=60ms must satisfy |eyeYaw| > |headYaw| > |torsoYaw| > 0" );
	require( std::abs( pose60.eyeInHeadYawRad ) > std::abs( pose60.headYawRad ),
			 "at t=60ms saccadic eye-in-head deflection must lead head yaw" );

	// B. Polite Social Gaze-Aversion Timer + Immediate Threat Override & Blink Suppression!
	const uint32_t villager = world.registerNpc( 501u );
	GazeCandidate socialFace{};
	socialFace.targetId = 901u;
	socialFace.targetYawRelRad = 10.0f * kPresenceDegToRad;
	socialFace.priority = GazePriority::SocialGlance;
	socialFace.isSocialFace = true;

	GazePoseOutput socialOut{};
	bool aversionTriggered = false;
	const std::array<GazeCandidate, 1> socialArr = { socialFace };
	for ( int i = 0; i < 32; ++i ) { // 3.2 s > 2.6 s threshold
		socialOut = world.stepGaze( villager, socialArr, 0.10f );
		if ( socialOut.gazeAversionActive )
			aversionTriggered = true;
	}
	require( aversionTriggered, "social gaze aversion must trigger after threshold" );

	// Threat immediately overrides IdleScan & SocialGlance, cancels aversion, and suppresses blink!
	GazeCandidate idleCand{};
	idleCand.targetId = 902u;
	idleCand.targetYawRelRad = -35.0f * kPresenceDegToRad;
	idleCand.priority = GazePriority::IdleScan;

	GazeCandidate threatCand{};
	threatCand.targetId = 999u;
	threatCand.targetYawRelRad = 55.0f * kPresenceDegToRad;
	threatCand.priority = GazePriority::ImmediateThreat;

	const std::array<GazeCandidate, 3> contested = { idleCand, socialFace, threatCand };
	const GazePoseOutput threatOut = world.stepGaze( villager, contested, 0.02f );
	require( threatOut.activePriority == GazePriority::ImmediateThreat && threatOut.targetId == 999u,
			 "ImmediateThreat must override IdleScan and SocialGlance immediately" );
	require( threatOut.blinkSuppressed && !threatOut.blinkingNow && !threatOut.gazeAversionActive,
			 "ImmediateThreat must suppress blinking and cancel social gaze aversion" );

	// C. Hall's Proxemic Personal-Space Rings: Friend vs Intimidated Citizen vs Hostile Rival!
	const uint32_t citizen = world.registerNpc( 502u );
	const V2 selfPos{ 0.f, 0.f };
	const V2 selfFwd{ 1.f, 0.f };

	ProxemicNeighbor closeFriend{};
	closeFriend.entityId = 601u;
	closeFriend.posCm =
		V2{ 85.f, 0.f }; // Inside default 120cm personal ring, outside friend's ~60cm comfort ring!
	closeFriend.affinity = 0.90f;
	closeFriend.fear = 0.0f;
	closeFriend.dominance = 0.0f;
	const std::array<ProxemicNeighbor, 1> friendArr = { closeFriend };
	const ProxemicSolution friendSol = world.solveProxemics( citizen, selfPos, selfFwd, friendArr );
	const float friendSteerMag = std::hypot( friendSol.steerRepulsionMps.x, friendSol.steerRepulsionMps.y );
	require( friendSol.effectiveComfortRadiusCm < 80.0f && friendSteerMag < 1e-4f,
			 "high-affinity friend at 85cm must produce zero repulsion force" );
	require( friendSol.shoulderAngleRad > 0.30f, "friend stance must adopt relaxed open shoulder angle" );

	ProxemicNeighbor intimidatingEnforcer{};
	intimidatingEnforcer.entityId = 602u;
	intimidatingEnforcer.posCm = V2{ 130.f, 0.f }; // Approaching head-on along +X!
	intimidatingEnforcer.affinity = -0.10f;
	intimidatingEnforcer.fear = 0.85f;
	intimidatingEnforcer.dominance = 0.75f;
	const std::array<ProxemicNeighbor, 1> enforcerArr = { intimidatingEnforcer };
	const ProxemicSolution yieldSol = world.solveProxemics( citizen, selfPos, selfFwd, enforcerArr );
	require( yieldSol.effectiveComfortRadiusCm > 200.0f,
			 "fear + dominance must expand comfort radius into social ring" );
	require( yieldSol.steerRepulsionMps.x < -0.30f && std::abs( yieldSol.steerRepulsionMps.y ) > 0.25f,
			 "intimidated citizen must emit clear back-off + lateral right-of-way steering force" );
	require( yieldSol.yieldFactor01 > 0.80f && yieldSol.shoulderAngleRad > friendSol.shoulderAngleRad,
			 "intimidated citizen must yield right-of-way with turned shoulder posture" );

	ProxemicNeighbor rivalStare{};
	rivalStare.entityId = 603u;
	rivalStare.posCm = V2{ 110.f, 0.f };
	rivalStare.affinity = -0.80f;
	rivalStare.fear = 0.0f;
	rivalStare.dominance = 0.0f;
	const std::array<ProxemicNeighbor, 1> rivalArr = { rivalStare };
	const ProxemicSolution rivalSol = world.solveProxemics( citizen, selfPos, selfFwd, rivalArr );
	require( rivalSol.shoulderAngleRad == 0.0f,
			 "hostile non-fearful stance must square off shoulders (0 rad)" );

	// D. Context-Driven Micro-Behaviors: Cold Storm + Knee Injury + Fatigue + Cooldown Anti-Spam!
	const uint32_t sentry = world.registerNpc( 503u );
	MicroBehaviorContext stormCtx{};
	stormCtx.ambientTempK = 272.15f; // -1 C freezing cold
	stormCtx.rainIntensity01 = 0.85f;
	stormCtx.fatigue01 = 0.82f;
	stormCtx.alertLevel01 = 0.20f;
	stormCtx.personalityVolatility01 = 0.30f;
	stormCtx.injuryMask = injury_mask::kLegOrKnee;
	stormCtx.envFlags = presence_env_flags::kArmed;
	stormCtx.movementState = 0u;

	std::array<int, 10> emitCounts{};
	std::array<float, 10> lastEmitTime{};
	lastEmitTime.fill( -1000.0f );
	bool backToBackSpam = false;
	MicroBehaviorCue prevEmitted = MicroBehaviorCue::None;
	const float quantTolSec = float( world.cooldownStepMs() ) * 0.001f + 0.05f;

	for ( int step = 0; step < 260; ++step ) { // 26.0 seconds at 0.1 s steps
		const float t = float( step ) * 0.1f;
		const MicroBehaviorEmitResult em = world.stepMicroBehaviors( sentry, stormCtx, 0.1f );
		if ( em.emittedCue != MicroBehaviorCue::None ) {
			const uint8_t idx = static_cast<uint8_t>( em.emittedCue );
			if ( prevEmitted != MicroBehaviorCue::None )
				backToBackSpam = true;
			if ( emitCounts[idx] > 0 ) {
				const float elapsed = t - lastEmitTime[idx];
				const float minCd = cfg.microBehaviors.cueCooldownsSec[idx - 1u] - quantTolSec;
				require( elapsed >= minCd, "micro-behavior cue violated its per-cue cooldown!" );
			}
			++emitCounts[idx];
			lastEmitTime[idx] = t;
		}
		prevEmitted = em.emittedCue;
	}
	require( !backToBackSpam, "micro-behaviors must never spam on consecutive ticks" );
	require( emitCounts[uint8_t( MicroBehaviorCue::ShiftOffInjuredLeg )] >= 1,
			 "knee injury must emit ShiftOffInjuredLeg" );
	require( emitCounts[uint8_t( MicroBehaviorCue::RubColdHands )] >= 1,
			 "freezing temp must emit RubColdHands" );
	require( emitCounts[uint8_t( MicroBehaviorCue::WipeRainFromBrow )] >= 1,
			 "heavy rain must emit WipeRainFromBrow" );
	require( emitCounts[uint8_t( MicroBehaviorCue::WearySigh )] >= 1, "high fatigue must emit WearySigh" );

	// Interruption priority proof: low-priority RestlessFootTap interrupted by high-priority
	// ShiftOffInjuredLeg!
	const uint32_t fidgeter = world.registerNpc( 504u );
	MicroBehaviorContext idleCtx{};
	idleCtx.personalityVolatility01 = 0.85f;
	const MicroBehaviorEmitResult lowEm = world.stepMicroBehaviors( fidgeter, idleCtx, 0.1f );
	require( lowEm.emittedCue == MicroBehaviorCue::RestlessFootTap,
			 "high volatility stationary NPC must emit RestlessFootTap" );
	idleCtx.injuryMask = injury_mask::kLegOrKnee;
	const MicroBehaviorEmitResult highEm = world.stepMicroBehaviors( fidgeter, idleCtx, 0.1f );
	require( highEm.emittedCue == MicroBehaviorCue::ShiftOffInjuredLeg && highEm.interruptedPrevious,
			 "high-priority injury cue must cleanly interrupt low-priority RestlessFootTap" );

	std::printf(
		"[PASS] Gaze (t=60ms |eye|=%.1f deg > |head|=%.1f deg > |torso|=%.1f deg), Proxemics & Micro-Cues\n",
		std::abs( pose60.eyeYawRad ) * kPresenceRadToDeg, std::abs( pose60.headYawRad ) * kPresenceRadToDeg,
		std::abs( pose60.torsoYawRad ) * kPresenceRadToDeg );
}

// ============================================================================
// 5. Opt-In ECS Traits, 2,048-NPC 1T == 18T Determinism, 0 Allocs & Memory Audit
// ============================================================================
void testOptInDeterminismZeroAllocsAndMemoryAudit() {
	// A. Strictly opt-in Decima Entity traits proof!
	static_assert( engine::ecs::HasTrait<SubjectiveBeliefComponent, SubjectiveBeliefAgentTag> );
	static_assert( engine::ecs::HasTrait<RelationshipAgentComponent, DyadicRelationshipAgentTag> );
	static_assert( engine::ecs::HasTrait<MicroPresenceComponent, MicroPresenceAgentTag> );
	struct PlainPropComponent {
		uint32_t meshId = 0u;
	};
	static_assert( !engine::ecs::HasTrait<PlainPropComponent, SubjectiveBeliefAgentTag> );
	static_assert( !engine::ecs::HasTrait<PlainPropComponent, DyadicRelationshipAgentTag> );
	static_assert( !engine::ecs::HasTrait<PlainPropComponent, MicroPresenceAgentTag> );

	engine::ecs::Registry ecs;
	const engine::ecs::Entity propEnt = ecs.create();
	ecs.attach<PlainPropComponent>( propEnt, PlainPropComponent{ 42u } );
	const engine::ecs::Entity npcEnt = ecs.create();
	ecs.attach<SubjectiveBeliefComponent>( npcEnt, SubjectiveBeliefComponent{ 0u, 2u, 0u, 0u } );
	ecs.attach<RelationshipAgentComponent>( npcEnt, RelationshipAgentComponent{ 0u, 1u, kInvalidNemesisSlot } );
	ecs.attach<MicroPresenceComponent>( npcEnt, MicroPresenceComponent{ 0u, 0u, 0u } );
	require( !ecs.has<SubjectiveBeliefComponent>( propEnt ) &&
				 !ecs.has<RelationshipAgentComponent>( propEnt ) && !ecs.has<MicroPresenceComponent>( propEnt ),
			 "non-opted-in entity pays 0 B and holds no character AI components" );
	require( ecs.has<SubjectiveBeliefComponent>( npcEnt ) && ecs.has<RelationshipAgentComponent>( npcEnt ) &&
				 ecs.has<MicroPresenceComponent>( npcEnt ),
			 "opted-in entity cleanly composes all 3 character AI components" );

	// B. 2,048-NPC identical twin worlds for 1T vs 18T bit-exact determinism, 0 allocs & memory audit!
	constexpr uint32_t kNumNpcs = 2048u;
	ConfigRegistry registry;
	const BeliefAndTheoryOfMindConfig bCfg =
		*BeliefAndTheoryOfMindConfig::loadDefaultConfig( registry ).value();
	const RelationshipsAndNemesisConfig rCfg =
		*RelationshipsAndNemesisConfig::loadDefaultConfig( registry ).value();
	const MicroBehaviorsAndPresenceConfig pCfg =
		*MicroBehaviorsAndPresenceConfig::loadDefaultConfig( registry ).value();

	auto populateWorlds = [&]( BeliefAndTheoryOfMindWorld& bw, RelationshipsAndNemesisWorld& rw,
							   MicroBehaviorsAndPresenceWorld& pw, std::vector<TargetKnowledgeQuery>& tomQ,
							   std::vector<PresenceBatchInput>& presIn ) {
		bw.init( bCfg );
		rw.init( rCfg );
		pw.init( pCfg );
		tomQ.resize( kNumNpcs );
		presIn.resize( kNumNpcs );

		for ( uint32_t i = 0u; i < kNumNpcs; ++i ) {
			const uint32_t eid = 10000u + i;
			const uint32_t buddy = ( ( i % 8u ) == 0u ) ? ( eid + 1u ) : 0u;
			const float px = float( ( i % 64u ) * 180u );
			const float py = float( ( i / 64u ) * 180u );
			const uint32_t bSlot = bw.registerNpc( BeliefAgentDesc{
				eid,
				buddy,
				V3{ px, py, 0.f },
				float( i % 16u ) * 0.39f,
				0.15f + 0.05f * float( i % 12u ),
				0.15f + 0.05f * float( ( i * 5u ) % 12u ),
				( ( i % 16u ) == 0u ) ? 0.0f : 25.0f,
			} );

			const BeliefFactKind fk = static_cast<BeliefFactKind>( 1u + ( i % 6u ) );
			(void)bw.recordBelief( bSlot, 90000u + ( i % 32u ), fk,
								   ( i % 3u == 0u ) ? BeliefProvenance::SawDirectly
													: BeliefProvenance::HeardCue,
								   V3{ px + 300.f, py - 150.f, 0.f }, 0.55f + 0.04f * float( i % 10u ), 12.0f );

			const uint32_t rSlot = rw.registerNpc( SocialAgentDesc{
				eid,
				static_cast<uint16_t>( i / 16u ),
				( ( i % 16u ) == 0u ) ? command_rank::kCaptain : command_rank::kTrooper,
				0.30f + 0.06f * float( i % 11u ),
				0.25f + 0.06f * float( ( i * 3u ) % 12u ),
				0.50f + 0.04f * float( i % 10u ),
			} );

			DyadicBond bond{};
			bond.otherEntityId = 10000u + ( ( i + 1u ) % kNumNpcs );
			bond.affinity = -0.5f + 0.1f * float( i % 15u );
			bond.respect = 0.4f;
			bond.grudge = 0.25f + 0.05f * float( i % 10u );
			bond.roleTag = ( ( i % 16u ) == 1u ) ? BondRoleTag::Rival : BondRoleTag::Ally;
			(void)rw.setBond( rSlot, bond );

			if ( i < 12u ) {
				EncounterScar sc{};
				sc.encounterId = 500u + i;
				sc.opponentEntityId = 999u;
				sc.timestampSec = 100.f + float( i );
				sc.kind = static_cast<EncounterScarKind>( 1u + ( i % 8u ) );
				sc.setSeverity01( 0.8f );
				(void)rw.recordNemesisScar( rSlot, sc );
			}

			(void)pw.registerNpc( eid );

			TargetKnowledgeQuery tq{};
			tq.observerEntityId = eid;
			tq.targetEntityId = 999u;
			tq.observerPosCm = V3{ px, py, 0.f };
			tq.targetEyePosCm = V3{ px - 600.f, py - 200.f, 160.f };
			const float ang = float( i % 36u ) * 10.0f * kBeliefDegToRad;
			tq.targetForwardDir = V3{ std::cos( ang ), std::sin( ang ), 0.f };
			tq.isOccluded = ( ( i % 5u ) == 0u );
			tq.observerPreviouslySpotted = ( ( i % 7u ) == 0u );
			tq.observerRetreating = ( ( i % 11u ) == 0u );
			tomQ[i] = tq;

			PresenceBatchInput pin{};
			pin.selfPosCm = V2{ px, py };
			pin.selfForward = V2{ 1.f, 0.f };
			pin.primaryGaze = GazeCandidate{
				8000u + i,
				( -0.9f + 0.12f * float( i % 16u ) ),
				0.08f,
				0.9f,
				( ( i % 10u ) == 0u ) ? GazePriority::ImmediateThreat : GazePriority::SocialGlance,
				( ( i % 10u ) != 0u ),
			};
			pin.secondaryGaze = GazeCandidate{ 7000u + i, -0.4f, 0.0f, 0.5f, GazePriority::IdleScan, false };
			pin.hasNearestNeighbor = true;
			pin.nearestNeighbor = ProxemicNeighbor{
				10000u + ( ( i + 3u ) % kNumNpcs ),	   V2{ px + 95.f, py + 15.f },
				( ( i % 2u ) == 0u ) ? 0.80f : -0.25f, ( ( i % 2u ) == 0u ) ? 0.0f : 0.70f,
				( ( i % 2u ) == 0u ) ? 0.0f : 0.60f,
			};
			pin.microCtx.ambientTempK = ( ( i % 3u ) == 0u ) ? 273.15f : 289.15f;
			pin.microCtx.rainIntensity01 = ( ( i % 4u ) == 0u ) ? 0.75f : 0.0f;
			pin.microCtx.fatigue01 = 0.25f + 0.08f * float( i % 9u );
			pin.microCtx.alertLevel01 = 0.15f + 0.10f * float( i % 8u );
			pin.microCtx.personalityVolatility01 = 0.30f + 0.08f * float( i % 8u );
			pin.microCtx.injuryMask = ( ( i % 9u ) == 0u ) ? injury_mask::kLegOrKnee : injury_mask::kNone;
			pin.microCtx.envFlags = presence_env_flags::kArmed | presence_env_flags::kNearWall;
			presIn[i] = pin;
		}
	};

	BeliefAndTheoryOfMindWorld bw1, bw18;
	RelationshipsAndNemesisWorld rw1, rw18;
	MicroBehaviorsAndPresenceWorld pw1, pw18;
	std::vector<TargetKnowledgeQuery> tomQ1, tomQ18;
	std::vector<PresenceBatchInput> presIn1, presIn18;
	populateWorlds( bw1, rw1, pw1, tomQ1, presIn1 );
	populateWorlds( bw18, rw18, pw18, tomQ18, presIn18 );

	std::vector<InvestigationTask> tasks1( kNumNpcs ), tasks18( kNumNpcs );
	std::vector<TargetKnowledgeEstimate> tomOut1( kNumNpcs ), tomOut18( kNumNpcs );
	std::vector<PresenceBatchOutput> presOut1( kNumNpcs ), presOut18( kNumNpcs );

	// Warm up AllCoreTeam threads before measuring allocs & latency!
	const uint32_t hwThreads = allCoreTeam().maxThreads();
	allCoreTeam().parallelForDeterministic( 64u, []( size_t ) noexcept {}, hwThreads );

	// Steady-state 0-allocation + 1T vs 18T determinism across 10 ticks!
	constexpr int kSteps = 10;
	const uint64_t allocs1T = measureAllocs( [&]() {
		for ( int s = 0; s < kSteps; ++s ) {
			const float nowSec = 30.0f + float( s ) * 0.1f;
			bw1.evaluateBatch( nowSec, 0.1f, tomQ1, tasks1, tomOut1, 1u );
			rw1.stepBatch( 0.1f, 1u );
			pw1.stepBatch( presIn1, presOut1, 0.1f, 1u );
		}
	} );
	const uint64_t allocs18T = measureAllocs( [&]() {
		for ( int s = 0; s < kSteps; ++s ) {
			const float nowSec = 30.0f + float( s ) * 0.1f;
			bw18.evaluateBatch( nowSec, 0.1f, tomQ18, tasks18, tomOut18, hwThreads );
			rw18.stepBatch( 0.1f, hwThreads );
			pw18.stepBatch( presIn18, presOut18, 0.1f, hwThreads );
		}
	} );
	require( allocs1T == 0u && allocs18T == 0u,
			 "steady-state 2,048-NPC batch must perform ZERO heap allocations on both 1T and 18T" );

	// Bit-exact 1T == 18T parity across ALL THREE subsystems AND all output buffers!
	require( bw1.stateDigest() == bw18.stateDigest(), "BeliefAndTheoryOfMind 1T != 18T digest!" );
	require( rw1.stateDigest() == rw18.stateDigest(), "RelationshipsAndNemesis 1T != 18T digest!" );
	require( pw1.stateDigest() == pw18.stateDigest(), "MicroBehaviorsAndPresence 1T != 18T digest!" );
	require( std::memcmp( tasks1.data(), tasks18.data(), tasks1.size() * sizeof( InvestigationTask ) ) == 0,
			 "InvestigationTask outputs 1T != 18T!" );
	require(
		std::memcmp( tomOut1.data(), tomOut18.data(), tomOut1.size() * sizeof( TargetKnowledgeEstimate ) ) == 0,
		"TargetKnowledgeEstimate outputs 1T != 18T!" );
	require(
		std::memcmp( presOut1.data(), presOut18.data(), presOut1.size() * sizeof( PresenceBatchOutput ) ) == 0,
		"PresenceBatchOutput outputs 1T != 18T!" );

	// C. Memory Audit across 2,048 NPCs!
	const size_t beliefBytes = bw18.memoryFootprintBytes();
	const size_t relBytes = rw18.memoryFootprintBytes();
	const size_t presBytes = pw18.memoryFootprintBytes();
	const size_t totalBytes = beliefBytes + relBytes + presBytes;

	const double beliefBPerNpc = double( beliefBytes ) / double( kNumNpcs );
	const double relBPerNpc = double( relBytes ) / double( kNumNpcs );
	const double presBPerNpc = double( presBytes ) / double( kNumNpcs );
	const double combinedBPerNpc = double( totalBytes ) / double( kNumNpcs );
	const double ueRefCombined =
		double( bCfg.ueReferenceBytesPerNpc + rCfg.ueReferenceBytesPerNpc + pCfg.ueReferenceBytesPerNpc );
	const double ratioVsUe = ueRefCombined / combinedBPerNpc;

	require( presBPerNpc < 80.0, "MicroBehaviorsAndPresence must be < 80 B/NPC!" );
	require( combinedBPerNpc < 260.0, "Combined character AI memory must be < 260 B/NPC!" );
	require( ratioVsUe > 45.0, "Combined memory must be > 45x smaller than UE 5.9 baseline!" );

	// D. M5 Max 1T vs 18T Latency Telemetry (median over 40 frames of 2,048 NPCs)!
	constexpr int kBenchIters = 40;
	auto bench = [&]( uint32_t threads ) -> double {
		std::array<double, kBenchIters> samples{};
		for ( int it = 0; it < kBenchIters; ++it ) {
			const auto t0 = Clock::now();
			bw18.evaluateBatch( 40.0f + float( it ) * 0.016f, 0.016f, tomQ18, tasks18, tomOut18, threads );
			rw18.stepBatch( 0.016f, threads );
			pw18.stepBatch( presIn18, presOut18, 0.016f, threads );
			const auto t1 = Clock::now();
			samples[it] = std::chrono::duration<double, std::micro>( t1 - t0 ).count();
		}
		std::sort( samples.begin(), samples.end() );
		return samples[kBenchIters / 2];
	};

	const double us1T = bench( 1u );
	const double usNT = bench( hwThreads );
	const double speedup = us1T / std::max( 0.001, usNT );

	std::printf( "[PASS] 2,048-NPC 1T == %uT bit-exact determinism & 0 steady-state allocs\n", hwThreads );
	std::printf( "  Memory Audit (2,048 NPCs):\n" );
	std::printf( "    BeliefAndTheoryOfMind   : %zu B (%.2f B/NPC)\n", beliefBytes, beliefBPerNpc );
	std::printf( "    RelationshipsAndNemesis : %zu B (%.2f B/NPC)\n", relBytes, relBPerNpc );
	std::printf( "    MicroBehaviorsAndPresence: %zu B (%.2f B/NPC, budget < 80 B/NPC)\n", presBytes,
				 presBPerNpc );
	std::printf(
		"    COMBINED TOTAL          : %zu B (%.2f B/NPC, budget < 260 B/NPC -> %.1fx < UE 5.9 %.0f B/NPC)\n",
		totalBytes, combinedBPerNpc, ratioVsUe, ueRefCombined );
	std::printf( "  M5 Max Latency (2,048 NPCs combined step, median of %d frames):\n", kBenchIters );
	std::printf( "    1T = %.1f us | %uT = %.1f us (%.2fx speedup, %.3f us/NPC)\n", us1T, hwThreads, usNT,
				 speedup, usNT / double( kNumNpcs ) );
}

} // namespace

int main() {
	testConfigsOverridesAndNegativeControls();
	testBeliefsRumorDistortionAndTheoryOfMind();
	testRelationshipsSuccessionAndNemesisEvolution();
	testGazeProxemicsAndMicroBehaviors();
	testOptInDeterminismZeroAllocsAndMemoryAudit();
	std::printf( "ALL CharacterBeliefsNemesisPresenceTest CHECKS PASSED!\n" );
	return 0;
}
