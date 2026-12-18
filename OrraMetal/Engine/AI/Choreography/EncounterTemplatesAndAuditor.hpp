#pragma once

#include "Engine/AI/Choreography/EncounterChoreographer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace engine::ai::choreography {

// ============================================================================
// Encounter Blueprint Factories & Author/Cook-Time Static Choreography Auditor
//
// - 5 Ready-to-Drop Codex Blueprint Factories:
//     1. createWalkAndTalkScene
//     2. createBoundingOverwatchSquad
//     3. createChangingOfTheGuard
//     4. createPredictiveStealthAmbush
//     5. createMultiPhaseBossChoreography
// - Cook-Time Static Encounter Auditor (`auditEncounterChoreography`):
//     * Deadlocked blocking barriers (waiting on unemitted signal or missing actor)
//     * Orphaned signal hashes (emitted with zero listeners, or listened with zero emitters)
//     * Unreachable phases & permanently disabled / unreachable triggers
//     * Infinite zero-cooldown trigger feedback loops (cycle detection!)
//     * Dangling path / mark / beat references
// ============================================================================

struct EncounterTemplatesAndAuditorConfig {
	uint32_t maxAuditIssues = 512u;
	uint32_t maxFeedbackCycleDepth = 16u;
	bool warnOnOrphanSignals = true;
	bool warnOnUnreachablePhases = true;
	bool errorOnDeadlockedBarriers = true;
	bool errorOnZeroCooldownFeedbackLoops = true;
	float defaultWalkAndTalkLeadCm = 135.0f;
	float defaultOverwatchBoundDistCm = 450.0f;
	float defaultGuardHandoverDurationSec = 2.5f;
	float defaultAmbushPredictiveHorizonSec = 1.2f;
	uint32_t defaultBossPhaseCount = 3u;

	[[nodiscard]] static engine::core::ConfigResult<EncounterTemplatesAndAuditorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EncounterTemplatesAndAuditorConfig cfg{};
		cfg.maxAuditIssues = r.requireUintAtLeast( "max_audit_issues", 1u );
		cfg.maxFeedbackCycleDepth = r.requireUintAtLeast( "max_feedback_cycle_depth", 2u );
		cfg.warnOnOrphanSignals = r.requireBool( "warn_on_orphan_signals" );
		cfg.warnOnUnreachablePhases = r.requireBool( "warn_on_unreachable_phases" );
		cfg.errorOnDeadlockedBarriers = r.requireBool( "error_on_deadlocked_barriers" );
		cfg.errorOnZeroCooldownFeedbackLoops = r.requireBool( "error_on_zero_cooldown_feedback_loops" );
		cfg.defaultWalkAndTalkLeadCm = r.requireFloatAtLeast( "default_walk_and_talk_lead_cm", 10.0f );
		cfg.defaultOverwatchBoundDistCm = r.requireFloatAtLeast( "default_overwatch_bound_dist_cm", 50.0f );
		cfg.defaultGuardHandoverDurationSec =
			r.requireFloatAtLeast( "default_guard_handover_duration_sec", 0.1f );
		cfg.defaultAmbushPredictiveHorizonSec =
			r.requireFloatAtLeast( "default_ambush_predictive_horizon_sec", 0.05f );
		cfg.defaultBossPhaseCount = r.requireUintAtLeast( "default_boss_phase_count", 1u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<EncounterTemplatesAndAuditorConfig>( std::move( st ).error() );
		return engine::core::configOk<EncounterTemplatesAndAuditorConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EncounterTemplatesAndAuditorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EncounterTemplatesAndAuditorConfig>(
			"AI/Choreography/EncounterTemplatesAndAuditor" );
	}
};

// ============================================================================
// 5 Ready-to-Drop Codex Blueprint Factories
// ============================================================================

struct WalkAndTalkSceneDesc {
	uint32_t pairId = 1u;
	uint32_t companionActorId = 10u;
	V3 startPosCm{ 120.0f, 0.0f, 0.0f };
	V3 endPosCm{ 1800.0f, 0.0f, 0.0f };
	V3 conversationEndCenterCm{ 1850.0f, 0.0f, 0.0f };
	float leadCm = 135.0f;
	float maxAheadCm = 280.0f;
	float playerStopPauseSec = 0.45f;
};

inline void createWalkAndTalkScene( EncounterChoreographer& choreo, const WalkAndTalkSceneDesc& desc,
									const EncounterTemplatesAndAuditorConfig& cfg = {} ) {
	const V3 mid{
		0.5f * ( desc.startPosCm.x + desc.endPosCm.x ),
		0.5f * ( desc.startPosCm.y + desc.endPosCm.y ),
		0.5f * ( desc.startPosCm.z + desc.endPosCm.z ),
	};
	(void)choreo.addPath( NpcPathBuilder( "WalkAndTalkGuidePath" )
							  .linearOneShot()
							  .useSpline( true )
							  .addWaypoint( desc.startPosCm, MovementGait::Walk )
							  .addWaypoint( mid, MovementGait::Walk )
							  .addWaypoint( desc.endPosCm, MovementGait::Walk )
							  .build() );

	// Stage-cheated conversational semi-circle destination mark
	BlockingMark endMark = BlockingMark::makeRelative(
		"WalkAndTalkConversationMark", RelativeAnchorKind::ConversationalSemiCircleCheatedToCamera, 120.0f,
		0.0f, BlockingPosture::Standing, NpcGesture::Converse );
	endMark.posCm = desc.conversationEndCenterCm;
	endMark.conversationSlotIdx = 0u;
	endMark.conversationSlotCount = 2u;
	(void)choreo.addBlockingMark( endMark );

	ChoreographyActorDesc comp{};
	comp.actorId = desc.companionActorId;
	comp.posCm = desc.startPosCm;
	comp.socialRank = 1u;
	comp.initialGait = MovementGait::Walk;
	(void)choreo.spawnActor( comp );

	WalkAndTalkDesc wt{};
	wt.pairId = desc.pairId;
	wt.companionActorId = desc.companionActorId;
	wt.guidePathHash = hashId( "WalkAndTalkGuidePath" );
	wt.desiredLeadCm = desc.leadCm > 0.0f ? desc.leadCm : cfg.defaultWalkAndTalkLeadCm;
	wt.maxAheadCm = desc.maxAheadCm;
	wt.playerStopPauseSec = desc.playerStopPauseSec;
	(void)choreo.addWalkAndTalk( wt );
}

struct BoundingOverwatchSquadDesc {
	uint32_t groupId = 1u;
	uint16_t squadId = 2u;
	std::vector<uint32_t> fireteamAIds{ 21u, 22u };
	std::vector<uint32_t> fireteamBIds{ 23u, 24u };
	V3 startOriginCm{ 0.0f, 0.0f, 0.0f };
	V3 objectivePosCm{ 2000.0f, 0.0f, 0.0f };
	float boundStepCm = 450.0f;
	uint32_t coverTiers = 3u;
};

inline void createBoundingOverwatchSquad( EncounterChoreographer& choreo,
										  const BoundingOverwatchSquadDesc& desc,
										  const EncounterTemplatesAndAuditorConfig& cfg = {} ) {
	const float dx = desc.objectivePosCm.x - desc.startOriginCm.x;
	const float dy = desc.objectivePosCm.y - desc.startOriginCm.y;
	const float len = std::max( 1.0f, std::hypot( dx, dy ) );
	const float ux = dx / len;
	const float uy = dy / len;
	const float rx = -uy;
	const float ry = ux;
	const float stepCm = desc.boundStepCm > 0.0f ? desc.boundStepCm : cfg.defaultOverwatchBoundDistCm;

	for ( size_t i = 0u; i < desc.fireteamAIds.size(); ++i ) {
		ChoreographyActorDesc a{};
		a.actorId = desc.fireteamAIds[i];
		a.posCm = V3{ desc.startOriginCm.x + rx * ( -80.0f - 90.0f * float( i ) ),
					  desc.startOriginCm.y + ry * ( -80.0f - 90.0f * float( i ) ), desc.startOriginCm.z };
		a.squadId = desc.squadId;
		a.socialRank = ( i == 0u ) ? 2u : 1u;
		a.initialGait = MovementGait::Sprint;
		(void)choreo.spawnActor( a );
	}
	for ( size_t i = 0u; i < desc.fireteamBIds.size(); ++i ) {
		ChoreographyActorDesc b{};
		b.actorId = desc.fireteamBIds[i];
		b.posCm = V3{ desc.startOriginCm.x + rx * ( 80.0f + 90.0f * float( i ) ),
					  desc.startOriginCm.y + ry * ( 80.0f + 90.0f * float( i ) ), desc.startOriginCm.z };
		b.squadId = desc.squadId;
		b.socialRank = 1u;
		b.initialGait = MovementGait::Sprint;
		(void)choreo.spawnActor( b );
	}

	BoundingOverwatchDesc ow{};
	ow.groupId = desc.groupId;
	ow.fireteamA = desc.fireteamAIds;
	ow.fireteamB = desc.fireteamBIds;
	ow.objectivePosCm = desc.objectivePosCm;
	for ( uint32_t t = 1u; t <= std::max( 1u, desc.coverTiers ); ++t ) {
		ow.coverPositionsCm.push_back( V3{
			desc.startOriginCm.x + ux * ( stepCm * float( t ) ),
			desc.startOriginCm.y + uy * ( stepCm * float( t ) ),
			desc.startOriginCm.z,
		} );
	}
	(void)choreo.addBoundingOverwatch( ow );
}

struct ChangingOfTheGuardDesc {
	uint32_t incomingGuardId = 31u;
	uint32_t outgoingGuardId = 32u;
	V3 postPosCm{ 500.0f, 0.0f, 0.0f };
	V3 barracksPosCm{ 0.0f, 0.0f, 0.0f };
	float shiftStartHour = 18.0f;
	float shiftEndHour = 19.0f;
	float handoverDurationSec = 2.5f;
};

inline void createChangingOfTheGuard( EncounterChoreographer& choreo, const ChangingOfTheGuardDesc& desc,
									  const EncounterTemplatesAndAuditorConfig& cfg = {} ) {
	(void)choreo.addBlockingMark( BlockingMark::makeStatic(
		"GuardPostMark", desc.postPosCm, 0.0f, BlockingPosture::Standing, NpcGesture::GuardPost ) );
	(void)choreo.addPath( NpcPathBuilder( "OffDutyBarracksPath" )
							  .linearOneShot()
							  .addWaypoint( desc.postPosCm, MovementGait::Walk )
							  .addWaypoint( desc.barracksPosCm, MovementGait::Walk, 0.0f, NpcGesture::IdleScan )
							  .build() );

	ChoreographyActorDesc inG{};
	inG.actorId = desc.incomingGuardId;
	inG.posCm = desc.barracksPosCm;
	inG.socialRank = 1u;
	(void)choreo.spawnActor( inG );

	ChoreographyActorDesc outG{};
	outG.actorId = desc.outgoingGuardId;
	outG.posCm = desc.postPosCm;
	outG.socialRank = 1u;
	outG.initialMarkHash = hashId( "GuardPostMark" );
	(void)choreo.spawnActor( outG );

	PairedBeatDesc pb{};
	pb.name = "GuardShiftHandover";
	pb.kind = PairedBeatKind::ChangingOfTheGuardHandover;
	pb.actorAId = desc.incomingGuardId;
	pb.actorBId = desc.outgoingGuardId;
	pb.targetMarkHash = hashId( "GuardPostMark" );
	pb.offDutyPathHash = hashId( "OffDutyBarracksPath" );
	pb.emitOnCompleteSignalHash = hashId( "GuardShiftCompleted" );
	pb.destinationCm = desc.postPosCm;
	pb.handoverDurationSec =
		desc.handoverDurationSec > 0.0f ? desc.handoverDurationSec : cfg.defaultGuardHandoverDurationSec;
	pb.autoStart = false;
	(void)choreo.addPairedBeat( pb );

	(void)choreo.addTrigger( TriggerBuilder( "TriggerGuardShift" )
								 .inPhase( EncounterPhaseId::Ambient )
								 .allOf()
								 .whenWorldTimeOfDay( desc.shiftStartHour, desc.shiftEndHour )
								 .oneShot()
								 .thenStartPairedBeat( "GuardShiftHandover" )
								 .build() );

	(void)choreo.addTrigger(
		TriggerBuilder( "AcknowledgeShiftComplete" )
			.inPhase( EncounterPhaseId::Ambient )
			.allOf()
			.whenSignal( "GuardShiftCompleted" )
			.oneShot()
			.thenEmitEventBusCue( "ShiftHandoverLogged", desc.incomingGuardId, desc.postPosCm )
			.build() );
}

struct PredictiveStealthAmbushDesc {
	uint32_t archerActorId = 41u;
	uint32_t backupArcherActorId = 42u;
	uint32_t flankerActorId = 43u;
	uint16_t squadId = 4u;
	V3 killZoneCenterCm{ 600.0f, 0.0f, 0.0f };
	float killZoneRadiusCm = 220.0f;
	V3 balconyMarkPosCm{ 900.0f, 400.0f, 350.0f };
	V3 doorwayMarkPosCm{ 750.0f, -260.0f, 0.0f };
	float predictiveHorizonSec = 1.2f;
};

inline void createPredictiveStealthAmbush( EncounterChoreographer& choreo,
										   const PredictiveStealthAmbushDesc& desc,
										   const EncounterTemplatesAndAuditorConfig& cfg = {} ) {
	choreo.triggers().setInitialPhase( EncounterPhaseId::Ambient );

	(void)choreo.addBlockingMark( BlockingMark::makeStatic(
		"BalconyLookout", desc.balconyMarkPosCm, -1.57f, BlockingPosture::Crouched, NpcGesture::CrouchCover ) );
	(void)choreo.addBlockingMark( BlockingMark::makeStatic(
		"DoorwayAmbush", desc.doorwayMarkPosCm, 1.57f, BlockingPosture::WallCover, NpcGesture::CrouchCover ) );

	(void)choreo.addPath( NpcPathBuilder( "AlleyFlankPath" )
							  .linearOneShot()
							  .addWaypoint( V3{ 750.0f, -260.0f, 0.0f }, MovementGait::Sprint )
							  .addWaypoint( desc.killZoneCenterCm, MovementGait::Sprint )
							  .build() );

	ChoreographyActorDesc archer{};
	archer.actorId = desc.archerActorId;
	archer.posCm = V3{ 950.0f, 550.0f, 350.0f };
	archer.squadId = desc.squadId;
	archer.roleTag = 1u; // Archer role tag
	archer.interruptionPolicy = InterruptionPolicy::ReassignVacatedRoleToAlly;
	(void)choreo.spawnActor( archer );

	ChoreographyActorDesc backup{};
	backup.actorId = desc.backupArcherActorId;
	backup.posCm = V3{ 1020.0f, 480.0f, 350.0f };
	backup.squadId = desc.squadId;
	backup.roleTag = 1u; // Backup Archer!
	backup.interruptionPolicy = InterruptionPolicy::ReassignVacatedRoleToAlly;
	(void)choreo.spawnActor( backup );

	ChoreographyActorDesc flanker{};
	flanker.actorId = desc.flankerActorId;
	flanker.posCm = V3{ 880.0f, -380.0f, 0.0f };
	flanker.squadId = desc.squadId;
	flanker.roleTag = 2u; // Flanker
	flanker.interruptionPolicy = InterruptionPolicy::ReassignVacatedRoleToAlly;
	(void)choreo.spawnActor( flanker );

	SyncedBlockingBeatDesc beat{};
	beat.name = "AmbushSetupBeat";
	beat.emitOnReadySignalHash = hashId( "AmbushPositionsReady" );
	beat.autoStart = false;
	beat.assignments.push_back( SyncedBeatAssignment{ desc.archerActorId, hashId( "BalconyLookout" ),
													  MovementGait::Sprint, NpcGesture::CrouchCover,
													  BlockingPosture::Crouched, 0ull, 0ull, 0u, 1u } );
	beat.assignments.push_back( SyncedBeatAssignment{
		desc.flankerActorId, hashId( "DoorwayAmbush" ), MovementGait::Sprint, NpcGesture::CrouchCover,
		BlockingPosture::WallCover, hashId( "AlleyFlankPath" ), 0ull, 0u, 2u } );
	(void)choreo.addSyncedBeat( beat );

	const float horizon =
		desc.predictiveHorizonSec > 0.0f ? desc.predictiveHorizonSec : cfg.defaultAmbushPredictiveHorizonSec;
	const SpatialVolume kz = SpatialVolume::makeSphere( desc.killZoneCenterCm, desc.killZoneRadiusCm );

	// Predictive intercept: starts ambush windup BEFORE target crosses threshold!
	(void)choreo.addTrigger(
		TriggerBuilder( "PredictiveAmbushWindup" )
			.inPhase( EncounterPhaseId::Ambient )
			.anyOf()
			.whenProjectedEnterVolume( kz, horizon )
			.whenPropDestroyed( hashId( "CourtyardLantern" ) )
			.oneShot()
			.withPriority( 100 )
			.thenTransitionPhase( EncounterPhaseId::Ambush )
			.thenStartSyncedBeat( "AmbushSetupBeat" )
			.thenAlertSquad( desc.squadId, engine::ai::AlertState::Combat, desc.killZoneCenterCm )
			.build() );

	(void)choreo.addTrigger(
		TriggerBuilder( "LaunchAmbushStrike" )
			.inPhase( EncounterPhaseId::Ambush )
			.allOf()
			.whenSignal( "AmbushPositionsReady" )
			.oneShot()
			.thenTransitionPhase( EncounterPhaseId::CombatPhase1 )
			.thenEmitEventBusCue( "AmbushStrikeLaunched", desc.flankerActorId, desc.killZoneCenterCm )
			.build() );
}

struct MultiPhaseBossDesc {
	uint32_t bossActorId = 51u;
	V3 arenaCenterCm{ 0.0f, 0.0f, 0.0f };
	V3 phase2PerchCm{ 600.0f, 0.0f, 0.0f };
	V3 phase3AltarCm{ -500.0f, 0.0f, 0.0f };
	float phase2HpThreshold = 0.65f;
	float phase3HpThreshold = 0.30f;
};

inline void createMultiPhaseBossChoreography( EncounterChoreographer& choreo, const MultiPhaseBossDesc& desc,
											  const EncounterTemplatesAndAuditorConfig& = {} ) {
	choreo.triggers().setInitialPhase( EncounterPhaseId::CombatPhase1 );

	(void)choreo.addBlockingMark( BlockingMark::makeStatic( "BossPhase2Perch", desc.phase2PerchCm, 3.14159f,
															BlockingPosture::LedgeReady,
															NpcGesture::CheckWeapon ) );
	(void)choreo.addBlockingMark( BlockingMark::makeStatic( "BossPhase3Altar", desc.phase3AltarCm, 0.0f,
															BlockingPosture::Standing, NpcGesture::IdleScan ) );

	ChoreographyActorDesc boss{};
	boss.actorId = desc.bossActorId;
	boss.posCm = desc.arenaCenterCm;
	boss.socialRank = 3u;
	boss.initialGait = MovementGait::StrafeReady;
	(void)choreo.spawnActor( boss );

	(void)choreo.addTrigger( TriggerBuilder( "BossEnterPhase2" )
								 .inPhase( EncounterPhaseId::CombatPhase1 )
								 .anyOf()
								 .whenHealthBelow( desc.phase2HpThreshold, desc.bossActorId )
								 .whenPartBroken( 1u, desc.bossActorId )
								 .oneShot()
								 .withPriority( 200 )
								 .thenTransitionPhase( EncounterPhaseId::CombatPhase2 )
								 .thenMoveToBlockingMark( desc.bossActorId, "BossPhase2Perch",
														  static_cast<int32_t>( MovementGait::Sprint ) )
								 .thenPlayAudioCue( "BossPhase2Roar", desc.phase2PerchCm )
								 .build() );

	(void)choreo.addTrigger( TriggerBuilder( "BossEnterPhase3" )
								 .inPhase( EncounterPhaseId::CombatPhase2 )
								 .anyOf()
								 .whenHealthBelow( desc.phase3HpThreshold, desc.bossActorId )
								 .whenPostureBroken( desc.bossActorId )
								 .oneShot()
								 .withPriority( 250 )
								 .thenTransitionPhase( EncounterPhaseId::CombatPhase3 )
								 .thenMoveToBlockingMark( desc.bossActorId, "BossPhase3Altar",
														  static_cast<int32_t>( MovementGait::Sprint ) )
								 .thenTriggerCameraZone( "BossFinaleCamera", 0.75f, 50 )
								 .build() );

	// Music-beat quantized signature strike scoped exclusively to CombatPhase3
	(void)choreo.addTrigger(
		TriggerBuilder( "BossFinaleBeatStrike" )
			.inPhase( EncounterPhaseId::CombatPhase3 )
			.allOf()
			.whenOnMusicBeat( 4.0f, 0.06f )
			.withCooldown( 2.0f )
			.thenEmitEventBusCue( "BossSignatureBeatStrike", desc.bossActorId, desc.phase3AltarCm )
			.build() );
}

// ============================================================================
// Cook-Time Static Encounter Auditor (`auditEncounterChoreography`)
// ============================================================================
enum class AuditIssueSeverity : uint8_t {
	Warning = 0u,
	Error = 1u,
};

enum class AuditIssueKind : uint8_t {
	DeadlockedBlockingBarrier = 0u,
	OrphanedSignalHash = 1u,
	UnreachablePhaseOrTrigger = 2u,
	InfiniteZeroCooldownFeedbackLoop = 3u,
	DanglingReference = 4u,
};

struct EncounterAuditIssue {
	AuditIssueSeverity severity = AuditIssueSeverity::Warning;
	AuditIssueKind kind = AuditIssueKind::OrphanedSignalHash;
	uint64_t subjectHash = 0ull;
	std::string subjectName{};
	std::string message{};
};

struct EncounterAuditReport {
	std::vector<EncounterAuditIssue> issues{};
	uint32_t errorCount = 0u;
	uint32_t warningCount = 0u;

	[[nodiscard]] bool passed() const noexcept { return errorCount == 0u; }
	[[nodiscard]] bool hasKind( AuditIssueKind k ) const noexcept {
		for ( const auto& i : issues ) {
			if ( i.kind == k )
				return true;
		}
		return false;
	}
	[[nodiscard]] uint32_t countKind( AuditIssueKind k ) const noexcept {
		uint32_t c = 0u;
		for ( const auto& i : issues ) {
			if ( i.kind == k )
				++c;
		}
		return c;
	}
};

[[nodiscard]] inline EncounterAuditReport
auditEncounterChoreography( const EncounterChoreographer& choreo,
							const EncounterTemplatesAndAuditorConfig& cfg = {} ) {
	EncounterAuditReport rep{};
	auto pushIssue = [&]( AuditIssueSeverity sev, AuditIssueKind kind, uint64_t hash, std::string subject,
						  std::string msg ) {
		if ( sev == AuditIssueSeverity::Error )
			++rep.errorCount;
		else
			++rep.warningCount;
		EncounterAuditIssue item{ sev, kind, hash, std::move( subject ), std::move( msg ) };
		if ( rep.issues.size() < cfg.maxAuditIssues ) {
			rep.issues.push_back( std::move( item ) );
		} else if ( sev == AuditIssueSeverity::Error ) {
			// Preserve critical Errors inside the bounded report by evicting the last Warning slot.
			for ( size_t i = rep.issues.size(); i > 0u; --i ) {
				if ( rep.issues[i - 1u].severity == AuditIssueSeverity::Warning ) {
					rep.issues[i - 1u] = std::move( item );
					break;
				}
			}
		}
	};

	const auto& tw = choreo.triggers();
	const auto& pb = choreo.pathing();
	const auto& rules = tw.rules();
	const auto& ruleNames = tw.ruleNames();
	const auto& conds = tw.conditions();
	const auto& acts = tw.actions();

	// 1. Collect all registered assets & all emitted / consumed signals
	std::unordered_set<uint64_t> knownPaths{};
	for ( const auto& p : pb.paths() )
		knownPaths.insert( p.pathHash );
	std::unordered_set<uint64_t> knownMarks{};
	for ( const auto& m : pb.marks() )
		knownMarks.insert( m.markHash );
	std::unordered_set<uint64_t> knownBeats{};
	for ( const auto& b : pb.syncedBeats() )
		knownBeats.insert( b.beatHash );
	std::unordered_set<uint64_t> knownPairedBeats{};
	for ( const auto& pairBeat : choreo.pairedBeats() )
		knownPairedBeats.insert( pairBeat.beatHash );
	std::unordered_set<uint32_t> knownActors{};
	for ( const auto& a : pb.actors() )
		knownActors.insert( a.actorId );

	std::unordered_set<uint64_t> emittedSignals{};
	std::unordered_set<uint64_t> consumedSignals{};
	std::unordered_set<uint64_t> enabledByActionRules{};

	for ( const auto& wp : pb.waypoints() ) {
		if ( wp.emitSignalHash != 0ull )
			emittedSignals.insert( wp.emitSignalHash );
		if ( wp.waitForSignalHash != 0ull )
			consumedSignals.insert( wp.waitForSignalHash );
	}
	for ( const auto& b : pb.syncedBeats() ) {
		if ( b.emitOnReadySignalHash != 0ull )
			emittedSignals.insert( b.emitOnReadySignalHash );
		if ( b.releaseSignalHash != 0ull )
			consumedSignals.insert( b.releaseSignalHash );
	}
	for ( const auto& pairBeat : choreo.pairedBeats() ) {
		if ( pairBeat.emitOnCompleteSignalHash != 0ull )
			emittedSignals.insert( pairBeat.emitOnCompleteSignalHash );
	}

	// Signal -> consuming rules map for cycle detection
	std::unordered_map<uint64_t, std::vector<uint32_t>> signalToConsumers{};

	for ( size_t r = 0u; r < rules.size(); ++r ) {
		const auto& rule = rules[r];
		for ( uint32_t c = 0u; c < rule.condCount; ++c ) {
			const auto& cond = conds[rule.condOffset + c];
			if ( cond.kind == TriggerConditionKind::ScriptedSignal && cond.targetHash != 0ull ) {
				consumedSignals.insert( cond.targetHash );
				signalToConsumers[cond.targetHash].push_back( static_cast<uint32_t>( r ) );
			}
		}
		if ( rule.rearmCondIdx != kInvalidIndex && rule.rearmCondIdx < conds.size() ) {
			const auto& rc = conds[rule.rearmCondIdx];
			if ( rc.kind == TriggerConditionKind::ScriptedSignal && rc.targetHash != 0ull )
				consumedSignals.insert( rc.targetHash );
		}
		for ( uint32_t a = 0u; a < rule.actionCount; ++a ) {
			const auto& act = acts[rule.actionOffset + a];
			if ( act.kind == TriggerActionKind::FireScriptedSignal && act.targetHash != 0ull ) {
				emittedSignals.insert( act.targetHash );
			} else if ( act.kind == TriggerActionKind::EnableOrDisableTrigger && act.paramInt0 != 0 ) {
				enabledByActionRules.insert( act.targetHash );
			} else if ( ( act.kind == TriggerActionKind::StartPath ||
						  act.kind == TriggerActionKind::JumpToWaypoint ) &&
						act.targetHash != 0ull && !knownPaths.contains( act.targetHash ) ) {
				pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, act.targetHash,
						   ruleNames[r], "trigger action references unregistered path hash" );
			} else if ( act.kind == TriggerActionKind::MoveToBlockingMark && act.targetHash != 0ull &&
						!knownMarks.contains( act.targetHash ) ) {
				pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, act.targetHash,
						   ruleNames[r], "trigger action references unregistered blocking mark hash" );
			} else if ( act.kind == TriggerActionKind::StartSyncedBeat && act.targetHash != 0ull &&
						!knownBeats.contains( act.targetHash ) ) {
				pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, act.targetHash,
						   ruleNames[r], "trigger action references unregistered synced beat hash" );
			} else if ( act.kind == TriggerActionKind::StartPairedBeat && act.targetHash != 0ull &&
						!knownPairedBeats.contains( act.targetHash ) ) {
				pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, act.targetHash,
						   ruleNames[r], "trigger action references unregistered paired beat hash" );
			}
		}
	}

	// 2. Check Deadlocked Blocking Barriers (SyncedBeats + Waypoint waitForSignal)
	for ( size_t b = 0u; b < pb.syncedBeats().size(); ++b ) {
		const auto& beat = pb.syncedBeats()[b];
		const std::string& bName = pb.syncedBeatNames()[b];
		if ( beat.releaseSignalHash != 0ull && !emittedSignals.contains( beat.releaseSignalHash ) ) {
			pushIssue( cfg.errorOnDeadlockedBarriers ? AuditIssueSeverity::Error : AuditIssueSeverity::Warning,
					   AuditIssueKind::DeadlockedBlockingBarrier, beat.releaseSignalHash, bName,
					   "synced blocking beat waits on release signal that no trigger/path/beat ever emits" );
		}
		for ( uint32_t i = 0u; i < beat.assignCount; ++i ) {
			const auto& asg = pb.beatAssignments()[beat.assignOffset + i];
			if ( !knownActors.contains( asg.actorId ) ) {
				pushIssue(
					cfg.errorOnDeadlockedBarriers ? AuditIssueSeverity::Error : AuditIssueSeverity::Warning,
					AuditIssueKind::DeadlockedBlockingBarrier, beat.beatHash, bName,
					"synced blocking beat references missing actor_id=" + std::to_string( asg.actorId ) );
			}
			if ( !knownMarks.contains( asg.markHash ) ) {
				pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, asg.markHash, bName,
						   "synced blocking beat references unregistered blocking mark" );
			}
		}
	}
	for ( size_t wi = 0u; wi < pb.waypoints().size(); ++wi ) {
		const auto& wp = pb.waypoints()[wi];
		if ( wp.waitForSignalHash != 0ull && !emittedSignals.contains( wp.waitForSignalHash ) ) {
			pushIssue( cfg.errorOnDeadlockedBarriers ? AuditIssueSeverity::Error : AuditIssueSeverity::Warning,
					   AuditIssueKind::DeadlockedBlockingBarrier, wp.waitForSignalHash,
					   "Waypoint#" + std::to_string( wi ),
					   "waypoint holds indefinitely waiting on signal that no trigger/path/beat ever emits" );
		}
	}
	for ( size_t pi = 0u; pi < choreo.pairedBeats().size(); ++pi ) {
		const auto& pairBeat = choreo.pairedBeats()[pi];
		const std::string pName = "PairedBeat#" + std::to_string( pi );
		if ( pairBeat.actorAId != 0u && !knownActors.contains( pairBeat.actorAId ) ) {
			pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, pairBeat.beatHash, pName,
					   "paired beat references unregistered actor_a_id=" +
						   std::to_string( pairBeat.actorAId ) );
		}
		if ( pairBeat.actorBId != 0u && !knownActors.contains( pairBeat.actorBId ) ) {
			pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, pairBeat.beatHash, pName,
					   "paired beat references unregistered actor_b_id=" +
						   std::to_string( pairBeat.actorBId ) );
		}
		if ( pairBeat.coverAllyActorId != 0u && !knownActors.contains( pairBeat.coverAllyActorId ) ) {
			pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, pairBeat.beatHash, pName,
					   "paired beat references unregistered cover_ally_actor_id=" +
						   std::to_string( pairBeat.coverAllyActorId ) );
		}
		if ( pairBeat.targetMarkHash != 0ull && !knownMarks.contains( pairBeat.targetMarkHash ) ) {
			pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, pairBeat.targetMarkHash,
					   pName, "paired beat references unregistered target blocking mark" );
		}
		if ( pairBeat.offDutyPathHash != 0ull && !knownPaths.contains( pairBeat.offDutyPathHash ) ) {
			pushIssue( AuditIssueSeverity::Error, AuditIssueKind::DanglingReference, pairBeat.offDutyPathHash,
					   pName, "paired beat references unregistered off-duty path" );
		}
	}

	// 3. Check Orphaned Signal Hashes (emitted with zero consumers OR consumed with zero emitters)
	if ( cfg.warnOnOrphanSignals ) {
		for ( uint64_t sig : emittedSignals ) {
			if ( !consumedSignals.contains( sig ) ) {
				pushIssue( AuditIssueSeverity::Warning, AuditIssueKind::OrphanedSignalHash, sig,
						   "Signal#" + std::to_string( sig ),
						   "signal is emitted but never consumed by any trigger, waypoint, or beat" );
			}
		}
		for ( uint64_t sig : consumedSignals ) {
			if ( !emittedSignals.contains( sig ) ) {
				pushIssue( AuditIssueSeverity::Warning, AuditIssueKind::OrphanedSignalHash, sig,
						   "Signal#" + std::to_string( sig ),
						   "signal is listened for but never emitted by any trigger, waypoint, or beat" );
			}
		}
	}

	// 4. Check Unreachable Phases & Permanently Disabled Triggers
	if ( cfg.warnOnUnreachablePhases ) {
		std::unordered_map<uint32_t, uint32_t> phaseParents{};
		for ( const auto& p : tw.phases() )
			phaseParents[p.phaseId] = p.parentPhaseId;

		std::unordered_set<uint32_t> reachablePhases{};
		auto markReachableWithParents = [&]( uint32_t pid ) {
			uint32_t cur = pid;
			for ( int d = 0; d < 8; ++d ) {
				reachablePhases.insert( cur );
				auto it = phaseParents.find( cur );
				if ( it == phaseParents.end() || it->second == toPhaseU32( EncounterPhaseId::Any ) ||
					 it->second == cur )
					break;
				cur = it->second;
			}
		};
		markReachableWithParents( tw.initialPhaseId() );

		// Fixed-point BFS over TransitionPhase actions
		bool changed = true;
		while ( changed ) {
			changed = false;
			for ( const auto& rule : rules ) {
				if ( rule.enabled == 0u && !enabledByActionRules.contains( rule.ruleHash ) )
					continue;
				const bool ruleActive = ( rule.scopePhaseId == toPhaseU32( EncounterPhaseId::Any ) ) ||
										reachablePhases.contains( rule.scopePhaseId );
				if ( !ruleActive )
					continue;
				for ( uint32_t a = 0u; a < rule.actionCount; ++a ) {
					const auto& act = acts[rule.actionOffset + a];
					if ( act.kind == TriggerActionKind::TransitionPhase &&
						 !reachablePhases.contains( act.paramUint0 ) ) {
						markReachableWithParents( act.paramUint0 );
						changed = true;
					}
				}
			}
		}

		for ( size_t r = 0u; r < rules.size(); ++r ) {
			const auto& rule = rules[r];
			if ( rule.scopePhaseId != toPhaseU32( EncounterPhaseId::Any ) &&
				 !reachablePhases.contains( rule.scopePhaseId ) ) {
				pushIssue( AuditIssueSeverity::Warning, AuditIssueKind::UnreachablePhaseOrTrigger,
						   rule.ruleHash, ruleNames[r],
						   "trigger is scoped to phase " + std::to_string( rule.scopePhaseId ) +
							   " which is unreachable from initial phase" );
			}
			if ( rule.enabled == 0u && !enabledByActionRules.contains( rule.ruleHash ) ) {
				pushIssue( AuditIssueSeverity::Warning, AuditIssueKind::UnreachablePhaseOrTrigger,
						   rule.ruleHash, ruleNames[r],
						   "trigger starts disabled and no EnableOrDisableTrigger action ever enables it" );
			}
		}
	}

	// 5. Detect Infinite Zero-Cooldown Trigger Feedback Loops (Iterative Tarjan SCC — exact for any cycle
	// length)
	auto isUnboundedLoopCandidate = [&]( uint32_t rIdx ) noexcept -> bool {
		const auto& rule = rules[rIdx];
		return rule.enabled != 0u && rule.cooldownSec <= 0.0f && rule.maxFireCount == 0u &&
			   rule.latchState == 0u;
	};

	std::vector<std::vector<uint32_t>> adj( rules.size() );
	for ( size_t r = 0u; r < rules.size(); ++r ) {
		if ( !isUnboundedLoopCandidate( static_cast<uint32_t>( r ) ) )
			continue;
		const auto& rule = rules[r];
		for ( uint32_t a = 0u; a < rule.actionCount; ++a ) {
			const auto& act = acts[rule.actionOffset + a];
			if ( act.kind == TriggerActionKind::FireScriptedSignal ) {
				if ( auto it = signalToConsumers.find( act.targetHash ); it != signalToConsumers.end() ) {
					for ( uint32_t dst : it->second ) {
						if ( isUnboundedLoopCandidate( dst ) )
							adj[r].push_back( dst );
					}
				}
			}
		}
	}

	const uint32_t nRules = static_cast<uint32_t>( rules.size() );
	constexpr uint32_t kUnvisited = 0xFFFFFFFFu;
	std::vector<uint32_t> disc( nRules, kUnvisited );
	std::vector<uint32_t> low( nRules, 0u );
	std::vector<uint8_t> onStack( nRules, 0u );
	std::vector<uint32_t> tarjanStack{};
	tarjanStack.reserve( nRules );
	struct TarjanFrame {
		uint32_t u = 0u;
		size_t edgeIdx = 0u;
	};
	std::vector<TarjanFrame> callStack{};
	callStack.reserve( nRules );
	uint32_t nextDisc = 0u;

	for ( uint32_t start = 0u; start < nRules; ++start ) {
		if ( disc[start] != kUnvisited || adj[start].empty() )
			continue;
		disc[start] = low[start] = nextDisc++;
		tarjanStack.push_back( start );
		onStack[start] = 1u;
		callStack.push_back( TarjanFrame{ start, 0u } );

		while ( !callStack.empty() ) {
			auto& fr = callStack.back();
			const uint32_t u = fr.u;
			if ( fr.edgeIdx < adj[u].size() ) {
				const uint32_t v = adj[u][fr.edgeIdx++];
				if ( disc[v] == kUnvisited ) {
					disc[v] = low[v] = nextDisc++;
					tarjanStack.push_back( v );
					onStack[v] = 1u;
					callStack.push_back( TarjanFrame{ v, 0u } );
				} else if ( onStack[v] != 0u ) {
					low[u] = std::min( low[u], disc[v] );
				}
			} else {
				if ( low[u] == disc[u] ) {
					std::vector<uint32_t> scc{};
					for ( ;; ) {
						const uint32_t w = tarjanStack.back();
						tarjanStack.pop_back();
						onStack[w] = 0u;
						scc.push_back( w );
						if ( w == u )
							break;
					}
					bool isCycle = ( scc.size() >= 2u );
					if ( !isCycle && scc.size() == 1u ) {
						for ( uint32_t dst : adj[u] ) {
							if ( dst == u ) {
								isCycle = true;
								break;
							}
						}
					}
					if ( isCycle ) {
						const uint32_t repNode = *std::min_element( scc.begin(), scc.end() );
						pushIssue( cfg.errorOnZeroCooldownFeedbackLoops ? AuditIssueSeverity::Error
																		: AuditIssueSeverity::Warning,
								   AuditIssueKind::InfiniteZeroCooldownFeedbackLoop, rules[repNode].ruleHash,
								   ruleNames[repNode],
								   "infinite zero-cooldown trigger feedback cycle detected (SCC size=" +
									   std::to_string( scc.size() ) + ", rule='" + ruleNames[repNode] + "')" );
					}
				}
				callStack.pop_back();
				if ( !callStack.empty() ) {
					const uint32_t parent = callStack.back().u;
					low[parent] = std::min( low[parent], low[u] );
				}
			}
		}
	}

	return rep;
}

} // namespace engine::ai::choreography
