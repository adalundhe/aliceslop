#pragma once

#include "Engine/AI/Choreography/NpcPathAndBlockingSystem.hpp"
#include "Engine/AI/Choreography/UniversalTriggerSystem.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::ai::choreography {

// ============================================================================
// EncounterChoreographer — Unified Codex-Friendly Runtime Facade, Graceful
// Interruption & Dynamic Role Reassignment, Multi-Actor Paired Beats,
// 18-Core Deterministic Batch Update & Strict RFC 8259 JSON Encounter Loader
// ============================================================================

struct EncounterChoreographerConfig {
	uint32_t maxCascadeDepth = 4u;
	uint32_t maxActors = 1024u;
	uint32_t maxEmittedSignalsPerStep = 512u;
	uint32_t maxEmittedCuesPerStep = 512u;
	uint32_t maxPairedBeats = 64u;
	uint32_t maxInterruptionSnapshots = 256u;
	float reassignmentSearchRadiusCm = 4000.0f;
	uint32_t parallelMinActors = 64u;
	uint32_t workerThreads = 0u; // 0 = auto all cores
	bool enableEventBusBridge = true;
	bool strictJsonEncounterValidation = true;

	[[nodiscard]] static engine::core::ConfigResult<EncounterChoreographerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EncounterChoreographerConfig cfg{};
		cfg.maxCascadeDepth = r.requireUintAtLeast( "max_cascade_depth", 1u );
		cfg.maxActors = r.requireUintAtLeast( "max_actors", 1u );
		cfg.maxEmittedSignalsPerStep = r.requireUintAtLeast( "max_emitted_signals_per_step", 1u );
		cfg.maxEmittedCuesPerStep = r.requireUintAtLeast( "max_emitted_cues_per_step", 1u );
		cfg.maxPairedBeats = r.requireUintAtLeast( "max_paired_beats", 1u );
		cfg.maxInterruptionSnapshots = r.requireUintAtLeast( "max_interruption_snapshots", 1u );
		cfg.reassignmentSearchRadiusCm = r.requireFloatAtLeast( "reassignment_search_radius_cm", 50.0f );
		cfg.parallelMinActors = r.requireUintAtLeast( "parallel_min_actors", 1u );
		cfg.workerThreads = r.requireUintAtLeast( "worker_threads", 0u );
		cfg.enableEventBusBridge = r.requireBool( "enable_event_bus_bridge" );
		cfg.strictJsonEncounterValidation = r.requireBool( "strict_json_encounter_validation" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<EncounterChoreographerConfig>( std::move( st ).error() );
		return engine::core::configOk<EncounterChoreographerConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EncounterChoreographerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EncounterChoreographerConfig>( "AI/Choreography/EncounterChoreographer" );
	}
};

struct ChoreographyBundleConfig {
	UniversalTriggerSystemConfig triggers{};
	NpcPathAndBlockingConfig pathing{};
	EncounterChoreographerConfig choreographer{};

	[[nodiscard]] static engine::core::ConfigResult<ChoreographyBundleConfig>
	loadAllFromRegistry( engine::core::ConfigRegistry& registry ) {
		ChoreographyBundleConfig out{};
		auto t = UniversalTriggerSystemConfig::loadDefaultConfig( registry );
		if ( !t )
			return engine::core::configErr<ChoreographyBundleConfig>( std::move( t ).error() );
		auto p = NpcPathAndBlockingConfig::loadDefaultConfig( registry );
		if ( !p )
			return engine::core::configErr<ChoreographyBundleConfig>( std::move( p ).error() );
		auto c = EncounterChoreographerConfig::loadDefaultConfig( registry );
		if ( !c )
			return engine::core::configErr<ChoreographyBundleConfig>( std::move( c ).error() );
		out.triggers = *t.value();
		out.pathing = *p.value();
		out.choreographer = *c.value();
		return engine::core::configOk<ChoreographyBundleConfig>( std::move( out ) );
	}
};

// ============================================================================
// Graceful Interruption & Dynamic Role Reassignment
// ============================================================================
enum class InterruptionPolicy : uint8_t {
	AbortCleanly = 0u,
	PauseAndResumeAtMark = 1u,
	ResumeNearestUncompleted = 2u,
	ReassignVacatedRoleToAlly = 3u,
	ImproviseFallback = 4u,
};

struct ActorResumeSnapshot {
	uint32_t actorId = 0u;
	uint64_t savedPathHash = 0ull;
	uint64_t savedMarkHash = 0ull;
	uint32_t savedKnotIdx = 0u;
	ActorChoreoMode savedMode = ActorChoreoMode::Idle;
	InterruptionPolicy policy = InterruptionPolicy::AbortCleanly;
	uint8_t active = 0u;
	uint8_t pad = 0u;
};

struct RoleReassignmentRecord {
	uint32_t vacatedActorId = 0u;
	uint32_t replacementActorId = 0u;
	uint64_t markOrPathHash = 0ull;
	uint32_t beatIdx = kInvalidIndex;
};

// ============================================================================
// Multi-Actor Paired Beats (Carry Heavy, Guard Handover, Drag Wounded Ally)
// ============================================================================
enum class PairedBeatKind : uint8_t {
	CarryHeavyLockstep = 0u,
	ChangingOfTheGuardHandover = 1u,
	DragWoundedAllyToCover = 2u,
};

struct PairedBeatDesc {
	std::string name{};
	uint64_t beatHash = 0ull;
	PairedBeatKind kind = PairedBeatKind::ChangingOfTheGuardHandover;
	uint32_t actorAId = 0u;			 // Front carrier / Incoming guard / Rescuer
	uint32_t actorBId = 0u;			 // Rear carrier / Outgoing guard / Wounded ally
	uint32_t coverAllyActorId = 0u;	 // Optional 3rd covering ally for DragWoundedAllyToCover
	uint64_t targetMarkHash = 0ull;	 // Handover post mark or cover drag destination
	uint64_t offDutyPathHash = 0ull; // Outgoing guard departure path
	uint64_t emitOnCompleteSignalHash = 0ull;
	V3 destinationCm{ 0.0f, 0.0f, 0.0f };
	float pairSpacingCm = 130.0f;
	float handoverDurationSec = 2.5f;
	bool autoStart = true;
};

struct PairedBeatRuntime {
	uint64_t beatHash = 0ull;
	PairedBeatKind kind = PairedBeatKind::ChangingOfTheGuardHandover;
	uint8_t phase = 0u; // 0 = approach, 1 = paired/handover active, 2 = completed
	uint8_t active = 0u;
	uint8_t completed = 0u;
	uint32_t actorAId = 0u;
	uint32_t actorBId = 0u;
	uint32_t coverAllyActorId = 0u;
	uint64_t targetMarkHash = 0ull;
	uint64_t offDutyPathHash = 0ull;
	uint64_t emitOnCompleteSignalHash = 0ull;
	V3 destinationCm{ 0.0f, 0.0f, 0.0f };
	float pairSpacingCm = 130.0f;
	float handoverDurationSec = 2.5f;
	float phaseTimerSec = 0.0f;
};

// ============================================================================
// Spawn Actor Descriptor & Per-Step Inputs
// ============================================================================
struct ChoreographyActorDesc {
	uint32_t actorId = 0u;
	V3 posCm{ 0.0f, 0.0f, 0.0f };
	float yawRad = 0.0f;
	uint16_t squadId = 0u;
	uint16_t factionId = 1u;
	uint8_t socialRank = 1u;
	uint8_t roleTag = 0u;
	MovementGait initialGait = MovementGait::Walk;
	InterruptionPolicy interruptionPolicy = InterruptionPolicy::ReassignVacatedRoleToAlly;
	uint64_t initialPathHash = 0ull;
	uint64_t initialMarkHash = 0ull;
};

struct EncounterStepInput {
	std::span<const SpatialEntitySnapshot> externalEntities{};
	std::span<const engine::ai::senses::SensoryObservation> sensoryObservations{};
	std::span<const ActorPerceptionSnapshot> actorPerception{};
	std::span<const SoundStimulusInput> soundStimuli{};
	std::span<const ScentStimulusInput> scentStimuli{};
	std::span<const TouchStimulusInput> touchStimuli{};
	std::span<const TasteStimulusInput> tasteStimuli{};
	std::span<const BrokenPartEventInput> brokenParts{};
	std::span<const uint64_t> destroyedProps{};
	std::span<const uint64_t> firedEventTypeIds{};
	std::span<const uint64_t> signals{};
	std::span<const uint8_t> nodeGraphBooleans{};
	WeatherSnapshot weather{};
	DynamicStagingContext staging{};
	float worldTimeOfDayHours = 12.0f;
	float musicClockSec = 0.0f;
	float musicBpm = 120.0f;
};

// ============================================================================
// EncounterChoreographer Class
// ============================================================================
class EncounterChoreographer {
	EncounterChoreographerConfig cfg_{};
	TriggerWorld triggers_{};
	NpcPathAndBlockingSystem pathing_{};

	// Pre-allocated zero-alloc step buffers
	FiredActionBuffer firedActions_{};
	std::vector<SpatialEntitySnapshot> spatialScratch_{};
	std::vector<uint64_t> currentSignals_{};
	std::vector<uint64_t> nextCascadeSignals_{};
	std::vector<uint64_t> deferredSignals_{};
	std::vector<uint64_t> stepEmittedSignals_{};
	std::vector<ChoreographyCueEvent> stepEmittedCues_{};
	std::vector<ChoreographyAlertEvent> stepEmittedAlerts_{};

	// Interruption & Role Reassignment
	std::vector<InterruptionPolicy> actorPolicies_{};
	std::vector<ActorResumeSnapshot> resumeSnapshots_{};
	std::vector<RoleReassignmentRecord> reassignments_{};

	// Paired Beats
	std::vector<PairedBeatRuntime> pairedBeats_{};
	std::vector<std::string> pairedBeatNames_{};

	void pushUnique( std::vector<uint64_t>& vec, uint64_t h ) noexcept {
		if ( h == 0ull )
			return;
		for ( uint64_t v : vec ) {
			if ( v == h )
				return;
		}
		if ( vec.size() < vec.capacity() )
			vec.push_back( h );
	}

	[[nodiscard]] InterruptionPolicy policyForActor( uint32_t actorId ) const noexcept {
		const uint32_t slot = pathing_.findActorSlot( actorId );
		if ( slot != kInvalidIndex && slot < actorPolicies_.size() )
			return actorPolicies_[slot];
		return InterruptionPolicy::ReassignVacatedRoleToAlly;
	}

	void applyFiredActions( std::span<const FiredActionRecord> fired, engine::events::EventBus* eventBus ) {
		for ( const auto& rec : fired ) {
			const TriggerAction& a = rec.action;
			switch ( a.kind ) {
				case TriggerActionKind::StartPath:
					(void)pathing_.assignPath( a.targetActorId, a.targetHash,
											   static_cast<uint32_t>( std::max( 0, a.paramInt0 ) ),
											   a.paramFloat0 > 0.0f ? a.paramFloat0 : 1.0f );
					break;
				case TriggerActionKind::JumpToWaypoint:
					(void)pathing_.jumpToWaypoint( a.targetActorId, a.targetHash,
												   static_cast<uint32_t>( std::max( 0, a.paramInt0 ) ) );
					break;
				case TriggerActionKind::MoveToBlockingMark:
					(void)pathing_.moveToBlockingMark( a.targetActorId, a.targetHash, a.paramInt0 );
					break;
				case TriggerActionKind::AssignFormation:
					(void)pathing_.assignFormationPreset( static_cast<uint32_t>( std::max( 0, a.paramInt0 ) ),
														  static_cast<FormationPreset>( a.paramInt1 ),
														  a.paramUint0 );
					break;
				case TriggerActionKind::SetGait:
					pathing_.setActorGait( a.targetActorId, static_cast<MovementGait>( a.paramInt0 ) );
					break;
				case TriggerActionKind::PlayGesture:
					pathing_.setActorGesture( a.targetActorId, static_cast<NpcGesture>( a.paramInt0 ),
											  a.paramFloat0 );
					break;
				case TriggerActionKind::SwitchStance:
					pathing_.setActorPosture( a.targetActorId, static_cast<BlockingPosture>( a.paramInt0 ) );
					break;
				case TriggerActionKind::AlertSquad: {
					const auto lvl = static_cast<engine::ai::AlertState>( a.paramInt0 );
					pathing_.setSquadAlertState( a.paramUint0, lvl );
					ChoreographyAlertEvent ev{};
					ev.squadId = a.paramUint0;
					ev.sourceActorId = a.targetActorId;
					ev.alertPosCm[0] = a.posCm[0];
					ev.alertPosCm[1] = a.posCm[1];
					ev.alertPosCm[2] = a.posCm[2];
					ev.suspicionBoost = a.paramFloat0;
					ev.alertState = lvl;
					if ( stepEmittedAlerts_.size() < stepEmittedAlerts_.capacity() )
						stepEmittedAlerts_.push_back( ev );
					if ( eventBus && cfg_.enableEventBusBridge )
						(void)eventBus->tryPublish<ChoreographyAlertEvent>( 0ull, engine::events::kGlobalDomain,
																			ev, engine::ecs::Entity{} );
					break;
				}
				case TriggerActionKind::FireScriptedSignal: {
					pushUnique( nextCascadeSignals_, a.targetHash );
					pushUnique( stepEmittedSignals_, a.targetHash );
					pathing_.notifySignal( a.targetHash );
					if ( eventBus && cfg_.enableEventBusBridge ) {
						ChoreographySignalEvent sev{ a.targetHash, rec.ruleHash, a.targetActorId,
													 a.paramFloat0 };
						(void)eventBus->tryPublish<ChoreographySignalEvent>(
							0ull, engine::events::kGlobalDomain, sev, engine::ecs::Entity{} );
					}
					break;
				}
				case TriggerActionKind::SetBlackboardFloat:
					// Already applied inside TriggerWorld::step()
					break;
				case TriggerActionKind::EmitEventBusCue:
				case TriggerActionKind::TriggerCameraZone:
				case TriggerActionKind::PlayAudioCue: {
					ChoreographyCueEvent cue{};
					cue.cueHash = a.targetHash;
					cue.ruleHash = rec.ruleHash;
					cue.actorId = a.targetActorId;
					cue.targetId = a.paramUint0;
					cue.posCm[0] = a.posCm[0];
					cue.posCm[1] = a.posCm[1];
					cue.posCm[2] = a.posCm[2];
					cue.param0 = a.paramFloat0;
					cue.param1 = a.paramFloat1;
					cue.flags = static_cast<uint32_t>( a.kind );
					if ( stepEmittedCues_.size() < stepEmittedCues_.capacity() )
						stepEmittedCues_.push_back( cue );
					if ( eventBus && cfg_.enableEventBusBridge )
						(void)eventBus->tryPublish<ChoreographyCueEvent>( 0ull, engine::events::kGlobalDomain,
																		  cue, engine::ecs::Entity{} );
					break;
				}
				case TriggerActionKind::EnableOrDisableTrigger:
				case TriggerActionKind::TransitionPhase:
					// Already applied inside TriggerWorld::step()
					break;
				case TriggerActionKind::StartSyncedBeat:
					(void)pathing_.startSyncedBeat( a.targetHash );
					break;
				case TriggerActionKind::SwitchOverwatchMode:
					pathing_.switchOverwatchMode( a.paramUint0, a.paramInt0 );
					break;
				case TriggerActionKind::StartPairedBeat:
					(void)startPairedBeat( a.targetHash );
					break;
			}
		}
	}

	void stepPairedBeats( float dtSec ) noexcept {
		for ( auto& pb : pairedBeats_ ) {
			if ( pb.active == 0u || pb.completed != 0u )
				continue;
			auto* a = pathing_.findActorMutable( pb.actorAId );
			auto* b = pathing_.findActorMutable( pb.actorBId );
			if ( !a || !b )
				continue;

			switch ( pb.kind ) {
				case PairedBeatKind::CarryHeavyLockstep: {
					a->mode = static_cast<uint8_t>( ActorChoreoMode::PairedBeat );
					b->mode = static_cast<uint8_t>( ActorChoreoMode::PairedBeat );
					const float speed = pathing_.config().gaitSpeedSneakCmps * 0.85f;
					const float dx = pb.destinationCm.x - a->posCm[0];
					const float dy = pb.destinationCm.y - a->posCm[1];
					const float dist = std::hypot( dx, dy );
					if ( dist <= pathing_.config().defaultArrivalRadiusCm ) {
						pb.phase = 2u;
						pb.completed = 1u;
						pb.active = 0u;
						pushUnique( stepEmittedSignals_, pb.emitOnCompleteSignalHash );
						pushUnique( nextCascadeSignals_, pb.emitOnCompleteSignalHash );
						pathing_.notifySignal( pb.emitOnCompleteSignalHash );
					} else {
						const float step = std::min( dist, speed * dtSec );
						const float ux = dx / dist;
						const float uy = dy / dist;
						a->posCm[0] += ux * step;
						a->posCm[1] += uy * step;
						a->yawRad = std::atan2( uy, ux );
						// Rear carrier stays lockstep `pairSpacingCm` behind front carrier
						b->posCm[0] = a->posCm[0] - ux * pb.pairSpacingCm;
						b->posCm[1] = a->posCm[1] - uy * pb.pairSpacingCm;
						b->posCm[2] = a->posCm[2];
						b->yawRad = a->yawRad;
						a->speedCmps = speed;
						b->speedCmps = speed;
					}
					break;
				}

				case PairedBeatKind::ChangingOfTheGuardHandover: {
					V3 markPos = pb.destinationCm;
					if ( const auto* rm = pathing_.resolvedMark( pb.targetMarkHash ) )
						markPos = rm->posCm;
					if ( pb.phase == 0u ) {
						// Incoming guard A walks to handover mark where outgoing guard B holds GuardPost
						a->mode = static_cast<uint8_t>( ActorChoreoMode::PairedBeat );
						b->mode = static_cast<uint8_t>( ActorChoreoMode::PairedBeat );
						b->gesture = static_cast<uint8_t>( NpcGesture::GuardPost );
						const float dx = markPos.x - a->posCm[0];
						const float dy = markPos.y - a->posCm[1];
						const float dist = std::hypot( dx, dy );
						const float spd = pathing_.config().gaitSpeedWalkCmps;
						if ( dist <= pb.pairSpacingCm ) {
							pb.phase = 1u;
							pb.phaseTimerSec = 0.0f;
							a->gesture = static_cast<uint8_t>( NpcGesture::SaluteHandover );
							b->gesture = static_cast<uint8_t>( NpcGesture::SaluteHandover );
						} else {
							const float step = std::min( dist, spd * dtSec );
							a->posCm[0] += ( dx / dist ) * step;
							a->posCm[1] += ( dy / dist ) * step;
							a->yawRad = std::atan2( dy, dx );
						}
					} else if ( pb.phase == 1u ) {
						// Face each other during handover ritual
						a->yawRad = std::atan2( b->posCm[1] - a->posCm[1], b->posCm[0] - a->posCm[0] );
						b->yawRad = std::atan2( a->posCm[1] - b->posCm[1], a->posCm[0] - b->posCm[0] );
						pb.phaseTimerSec += dtSec;
						if ( pb.phaseTimerSec >= pb.handoverDurationSec ) {
							pb.phase = 2u;
							pb.completed = 1u;
							pb.active = 0u;
							// Incoming guard takes post; outgoing guard departs on off-duty path!
							a->posCm[0] = markPos.x;
							a->posCm[1] = markPos.y;
							a->posCm[2] = markPos.z;
							a->gesture = static_cast<uint8_t>( NpcGesture::GuardPost );
							a->mode = static_cast<uint8_t>( ActorChoreoMode::HoldingMark );
							if ( pb.offDutyPathHash != 0ull )
								(void)pathing_.assignPath( pb.actorBId, pb.offDutyPathHash, 0u, 1.0f );
							pushUnique( stepEmittedSignals_, pb.emitOnCompleteSignalHash );
							pushUnique( nextCascadeSignals_, pb.emitOnCompleteSignalHash );
							pathing_.notifySignal( pb.emitOnCompleteSignalHash );
						}
					}
					break;
				}

				case PairedBeatKind::DragWoundedAllyToCover: {
					V3 coverPos = pb.destinationCm;
					if ( const auto* rm = pathing_.resolvedMark( pb.targetMarkHash ) )
						coverPos = rm->posCm;
					if ( pb.coverAllyActorId != 0u ) {
						if ( auto* cov = pathing_.findActorMutable( pb.coverAllyActorId ) ) {
							cov->posture = static_cast<uint8_t>( BlockingPosture::WallCover );
							cov->gesture = static_cast<uint8_t>( NpcGesture::SuppressiveFire );
						}
					}
					a->mode = static_cast<uint8_t>( ActorChoreoMode::PairedBeat );
					b->mode = static_cast<uint8_t>( ActorChoreoMode::PairedBeat );
					if ( pb.phase == 0u ) {
						// Rescuer A sprints to wounded ally B
						const float dx = b->posCm[0] - a->posCm[0];
						const float dy = b->posCm[1] - a->posCm[1];
						const float dist = std::hypot( dx, dy );
						const float spd = pathing_.config().gaitSpeedJogCmps;
						if ( dist <= 80.0f ) {
							pb.phase = 1u;
							a->gesture = static_cast<uint8_t>( NpcGesture::DragAlly );
							b->posture = static_cast<uint8_t>( BlockingPosture::Prone );
						} else {
							const float step = std::min( dist, spd * dtSec );
							a->posCm[0] += ( dx / dist ) * step;
							a->posCm[1] += ( dy / dist ) * step;
							a->yawRad = std::atan2( dy, dx );
						}
					} else if ( pb.phase == 1u ) {
						// Drag wounded ally B behind cover in lockstep
						const float dx = coverPos.x - a->posCm[0];
						const float dy = coverPos.y - a->posCm[1];
						const float dist = std::hypot( dx, dy );
						const float dragSpd = pathing_.config().gaitSpeedWoundedLimpCmps;
						if ( dist <= pathing_.config().defaultMarkToleranceCm ) {
							pb.phase = 2u;
							pb.completed = 1u;
							pb.active = 0u;
							a->posture = static_cast<uint8_t>( BlockingPosture::WallCover );
							b->posCm[0] = coverPos.x;
							b->posCm[1] = coverPos.y;
							pushUnique( stepEmittedSignals_, pb.emitOnCompleteSignalHash );
							pushUnique( nextCascadeSignals_, pb.emitOnCompleteSignalHash );
							pathing_.notifySignal( pb.emitOnCompleteSignalHash );
						} else {
							const float step = std::min( dist, dragSpd * dtSec );
							const float ux = dx / dist;
							const float uy = dy / dist;
							a->posCm[0] += ux * step;
							a->posCm[1] += uy * step;
							b->posCm[0] = a->posCm[0] - ux * 65.0f;
							b->posCm[1] = a->posCm[1] - uy * 65.0f;
						}
					}
					break;
				}
			}
		}
	}

	// Internal strict JSON enum parsers for loadEncounterFromJson
	[[nodiscard]] static bool parseGaitString( std::string_view s, MovementGait& out ) noexcept {
		if ( s == "Sneak" )
			out = MovementGait::Sneak;
		else if ( s == "Walk" )
			out = MovementGait::Walk;
		else if ( s == "BriskWalk" )
			out = MovementGait::BriskWalk;
		else if ( s == "Jog" )
			out = MovementGait::Jog;
		else if ( s == "Sprint" )
			out = MovementGait::Sprint;
		else if ( s == "CrouchWalk" )
			out = MovementGait::CrouchWalk;
		else if ( s == "StrafeReady" )
			out = MovementGait::StrafeReady;
		else if ( s == "WoundedLimp" )
			out = MovementGait::WoundedLimp;
		else if ( s == "Fly3D" )
			out = MovementGait::Fly3D;
		else
			return false;
		return true;
	}

	[[nodiscard]] static bool parseGestureString( std::string_view s, NpcGesture& out ) noexcept {
		if ( s == "None" )
			out = NpcGesture::None;
		else if ( s == "IdleScan" )
			out = NpcGesture::IdleScan;
		else if ( s == "LeanWall" )
			out = NpcGesture::LeanWall;
		else if ( s == "WarmHands" )
			out = NpcGesture::WarmHands;
		else if ( s == "InspectClue" )
			out = NpcGesture::InspectClue;
		else if ( s == "CheckWeapon" )
			out = NpcGesture::CheckWeapon;
		else if ( s == "Converse" )
			out = NpcGesture::Converse;
		else if ( s == "GuardPost" )
			out = NpcGesture::GuardPost;
		else if ( s == "CrouchCover" )
			out = NpcGesture::CrouchCover;
		else if ( s == "YieldStep" )
			out = NpcGesture::YieldStep;
		else if ( s == "SuppressiveFire" )
			out = NpcGesture::SuppressiveFire;
		else if ( s == "PauseLookBack" )
			out = NpcGesture::PauseLookBack;
		else if ( s == "SaluteHandover" )
			out = NpcGesture::SaluteHandover;
		else if ( s == "DragAlly" )
			out = NpcGesture::DragAlly;
		else
			return false;
		return true;
	}

	[[nodiscard]] static bool parsePostureString( std::string_view s, BlockingPosture& out ) noexcept {
		if ( s == "Standing" )
			out = BlockingPosture::Standing;
		else if ( s == "Crouched" )
			out = BlockingPosture::Crouched;
		else if ( s == "Leaning" )
			out = BlockingPosture::Leaning;
		else if ( s == "Seated" )
			out = BlockingPosture::Seated;
		else if ( s == "Prone" )
			out = BlockingPosture::Prone;
		else if ( s == "WallCover" )
			out = BlockingPosture::WallCover;
		else if ( s == "LedgeReady" )
			out = BlockingPosture::LedgeReady;
		else
			return false;
		return true;
	}

	[[nodiscard]] static bool parseSensoryTagString( std::string_view s,
													 engine::ai::senses::SensoryTag& out ) noexcept {
		using engine::ai::senses::SensoryTag;
		if ( s == "None" )
			out = SensoryTag::None;
		else if ( s == "Footstep" )
			out = SensoryTag::Footstep;
		else if ( s == "Voice" )
			out = SensoryTag::Voice;
		else if ( s == "WeaponImpact" )
			out = SensoryTag::WeaponImpact;
		else if ( s == "Smoke" )
			out = SensoryTag::Smoke;
		else if ( s == "Blood" )
			out = SensoryTag::Blood;
		else if ( s == "FireNearby" )
			out = SensoryTag::FireNearby;
		else if ( s == "Rustle" )
			out = SensoryTag::Rustle;
		else
			return false;
		return true;
	}

	[[nodiscard]] static bool parseAlertStateString( std::string_view s,
													 engine::ai::AlertState& out ) noexcept {
		using engine::ai::AlertState;
		if ( s == "Unaware" )
			out = AlertState::Unaware;
		else if ( s == "Curious" )
			out = AlertState::Curious;
		else if ( s == "Investigating" )
			out = AlertState::Investigating;
		else if ( s == "Alert" )
			out = AlertState::Alert;
		else if ( s == "Combat" )
			out = AlertState::Combat;
		else if ( s == "Search" )
			out = AlertState::Search;
		else if ( s == "Return" )
			out = AlertState::Return;
		else
			return false;
		return true;
	}

	[[nodiscard]] static bool parsePhaseString( std::string_view s, uint32_t& out ) noexcept {
		if ( s == "Any" )
			out = toPhaseU32( EncounterPhaseId::Any );
		else if ( s == "Ambient" )
			out = toPhaseU32( EncounterPhaseId::Ambient );
		else if ( s == "Suspicious" )
			out = toPhaseU32( EncounterPhaseId::Suspicious );
		else if ( s == "Escalation" )
			out = toPhaseU32( EncounterPhaseId::Escalation );
		else if ( s == "Ambush" )
			out = toPhaseU32( EncounterPhaseId::Ambush );
		else if ( s == "Combat" )
			out = toPhaseU32( EncounterPhaseId::Combat );
		else if ( s == "CombatPhase1" )
			out = toPhaseU32( EncounterPhaseId::CombatPhase1 );
		else if ( s == "CombatPhase2" )
			out = toPhaseU32( EncounterPhaseId::CombatPhase2 );
		else if ( s == "CombatPhase3" )
			out = toPhaseU32( EncounterPhaseId::CombatPhase3 );
		else if ( s == "Rout" )
			out = toPhaseU32( EncounterPhaseId::Rout );
		else if ( s == "Aftermath" )
			out = toPhaseU32( EncounterPhaseId::Aftermath );
		else
			return false;
		return true;
	}

public:
	explicit EncounterChoreographer( const ChoreographyBundleConfig& bundle = {} ) { configure( bundle ); }

	void configure( const ChoreographyBundleConfig& bundle ) {
		cfg_ = bundle.choreographer;
		triggers_.configure( bundle.triggers );
		pathing_.configure( bundle.pathing );
		firedActions_.reserve( bundle.triggers.maxFiredActionsPerStep );
		spatialScratch_.reserve( std::max( bundle.triggers.maxSpatialEntities, cfg_.maxActors + 64u ) );
		currentSignals_.reserve( cfg_.maxEmittedSignalsPerStep );
		nextCascadeSignals_.reserve( cfg_.maxEmittedSignalsPerStep );
		deferredSignals_.reserve( cfg_.maxEmittedSignalsPerStep );
		stepEmittedSignals_.reserve( cfg_.maxEmittedSignalsPerStep );
		stepEmittedCues_.reserve( cfg_.maxEmittedCuesPerStep );
		stepEmittedAlerts_.reserve( 128u );
		actorPolicies_.reserve( cfg_.maxActors + 16u );
		resumeSnapshots_.reserve( cfg_.maxInterruptionSnapshots );
		reassignments_.reserve( 64u );
		pairedBeats_.reserve( cfg_.maxPairedBeats );
		pairedBeatNames_.reserve( cfg_.maxPairedBeats );
	}

	// Facade Registration Methods
	uint32_t addPath( const NpcMovementPath& path ) { return pathing_.addPath( path ); }
	uint32_t addBlockingMark( const BlockingMark& mark ) { return pathing_.addBlockingMark( mark ); }
	uint32_t addSyncedBeat( const SyncedBlockingBeatDesc& desc ) { return pathing_.addSyncedBeat( desc ); }
	uint32_t addFormation( const FormationGroupDesc& desc ) { return pathing_.addFormation( desc ); }
	uint32_t addWalkAndTalk( const WalkAndTalkDesc& desc ) { return pathing_.addWalkAndTalk( desc ); }
	uint32_t addBoundingOverwatch( const BoundingOverwatchDesc& desc ) {
		return pathing_.addBoundingOverwatch( desc );
	}
	uint32_t addTrigger( const TriggerRuleDesc& desc ) { return triggers_.addTrigger( desc ); }

	uint32_t addPairedBeat( const PairedBeatDesc& desc ) {
		PairedBeatRuntime rt{};
		rt.beatHash = desc.beatHash != 0ull ? desc.beatHash : hashId( desc.name );
		rt.kind = desc.kind;
		rt.actorAId = desc.actorAId;
		rt.actorBId = desc.actorBId;
		rt.coverAllyActorId = desc.coverAllyActorId;
		rt.targetMarkHash = desc.targetMarkHash;
		rt.offDutyPathHash = desc.offDutyPathHash;
		rt.emitOnCompleteSignalHash = desc.emitOnCompleteSignalHash;
		rt.destinationCm = desc.destinationCm;
		rt.pairSpacingCm = desc.pairSpacingCm;
		rt.handoverDurationSec = desc.handoverDurationSec;
		rt.active = desc.autoStart ? 1u : 0u;
		const uint32_t idx = static_cast<uint32_t>( pairedBeats_.size() );
		pairedBeats_.push_back( rt );
		pairedBeatNames_.push_back( desc.name );
		return idx;
	}

	bool startPairedBeat( uint64_t beatHash ) noexcept {
		for ( auto& pb : pairedBeats_ ) {
			if ( pb.beatHash == beatHash ) {
				pb.active = 1u;
				pb.completed = 0u;
				pb.phase = 0u;
				pb.phaseTimerSec = 0.0f;
				return true;
			}
		}
		return false;
	}

	uint32_t spawnActor( const ChoreographyActorDesc& desc ) {
		const uint32_t id =
			desc.actorId != 0u ? desc.actorId : static_cast<uint32_t>( pathing_.actorCount() + 1u );
		const uint32_t slot = pathing_.registerActor( id, desc.posCm, desc.yawRad, desc.squadId, desc.factionId,
													  desc.socialRank, desc.roleTag );
		if ( slot == kInvalidIndex )
			return kInvalidIndex;
		pathing_.setActorGait( id, desc.initialGait );
		if ( slot >= actorPolicies_.size() )
			actorPolicies_.resize( static_cast<size_t>( slot ) + 1u,
								   InterruptionPolicy::ReassignVacatedRoleToAlly );
		actorPolicies_[slot] = desc.interruptionPolicy;
		if ( spatialScratch_.capacity() < pathing_.actorCount() + 64u )
			spatialScratch_.reserve( pathing_.actorCount() + 64u );
		if ( desc.initialPathHash != 0ull )
			(void)pathing_.assignPath( id, desc.initialPathHash, 0u, 1.0f );
		else if ( desc.initialMarkHash != 0ull )
			(void)pathing_.moveToBlockingMark( id, desc.initialMarkHash,
											   static_cast<int32_t>( desc.initialGait ) );
		return id;
	}

	// Graceful Interruption & Dynamic Role Reassignment
	bool notifyActorInterrupted( uint32_t actorId, InterruptionPolicy policy,
								 uint64_t fallbackMarkOrPathHash = 0ull ) noexcept {
		auto* act = pathing_.findActorMutable( actorId );
		if ( !act )
			return false;

		switch ( policy ) {
			case InterruptionPolicy::AbortCleanly:
				act->mode = static_cast<uint8_t>( ActorChoreoMode::Idle );
				act->flags &= ~( ChoreographyActorState::kFlagAtMark | ChoreographyActorState::kFlagDwelling |
								 ChoreographyActorState::kFlagWaitingSignal );
				pushUnique( deferredSignals_, hashId( "ActorChoreographyAborted" ) );
				return true;

			case InterruptionPolicy::PauseAndResumeAtMark:
			case InterruptionPolicy::ResumeNearestUncompleted: {
				// Save resume snapshot in zero-alloc slot
				ActorResumeSnapshot* slot = nullptr;
				for ( auto& snap : resumeSnapshots_ ) {
					if ( snap.actorId == actorId || snap.active == 0u ) {
						slot = &snap;
						break;
					}
				}
				if ( !slot && resumeSnapshots_.size() < resumeSnapshots_.capacity() ) {
					resumeSnapshots_.push_back( ActorResumeSnapshot{} );
					slot = &resumeSnapshots_.back();
				}
				if ( slot ) {
					slot->actorId = actorId;
					slot->savedPathHash = act->activePathHash;
					slot->savedMarkHash = act->activeMarkHash;
					slot->savedKnotIdx = act->currentKnotIdx;
					slot->savedMode = act->choreoMode();
					slot->policy = policy;
					slot->active = 1u;
				}
				act->mode = static_cast<uint8_t>( ActorChoreoMode::Idle );
				return true;
			}

			case InterruptionPolicy::ReassignVacatedRoleToAlly: {
				const uint64_t vacatedMark = act->activeMarkHash;
				const uint64_t vacatedPath = act->activePathHash;
				const uint32_t vacatedBeat = act->activeBeatIdx;
				const uint16_t squadId = act->squadId;
				const uint8_t roleTag = act->roleTag;
				V3 targetPos = act->positionCm();
				if ( vacatedMark != 0ull ) {
					if ( const auto* rm = pathing_.resolvedMark( vacatedMark ) )
						targetPos = rm->posCm;
				}
				act->flags |= ChoreographyActorState::kFlagIncapacitated;
				act->mode = static_cast<uint8_t>( ActorChoreoMode::Idle );

				// Find best healthy, unassigned ally (matching squad+roleTag preferred, then nearest!)
				uint32_t bestAllyId = 0u;
				float bestScore = 1e30f;
				for ( const auto& cand : pathing_.actors() ) {
					if ( cand.actorId == actorId || cand.isIncapacitated() )
						continue;
					if ( squadId != 0u && cand.squadId != squadId )
						continue;
					if ( cand.activeBeatIdx != kInvalidIndex && cand.activeBeatIdx == vacatedBeat )
						continue;
					const float dist = std::hypot( cand.posCm[0] - targetPos.x, cand.posCm[1] - targetPos.y );
					if ( dist > cfg_.reassignmentSearchRadiusCm )
						continue;
					// Strong preference for matching roleTag and currently Idle / FollowingPath
					float score = dist;
					if ( roleTag != 0u && cand.roleTag == roleTag )
						score -= 10000.0f;
					if ( cand.choreoMode() == ActorChoreoMode::Idle )
						score -= 2000.0f;
					if ( score < bestScore ) {
						bestScore = score;
						bestAllyId = cand.actorId;
					}
				}
				if ( bestAllyId == 0u )
					return false;

				bool reassigned = false;
				if ( vacatedBeat != kInvalidIndex ) {
					reassigned = pathing_.reassignBeatActor( vacatedBeat, actorId, bestAllyId );
				} else if ( vacatedMark != 0ull ) {
					reassigned = pathing_.moveToBlockingMark( bestAllyId, vacatedMark,
															  static_cast<int32_t>( MovementGait::Sprint ) );
				} else if ( vacatedPath != 0ull ) {
					reassigned = pathing_.assignPath( bestAllyId, vacatedPath, act->currentKnotIdx, 1.0f );
				}
				if ( reassigned ) {
					if ( reassignments_.size() < reassignments_.capacity() ) {
						reassignments_.push_back( RoleReassignmentRecord{
							actorId, bestAllyId, vacatedMark != 0ull ? vacatedMark : vacatedPath,
							vacatedBeat } );
					}
					pushUnique( deferredSignals_, hashId( "RoleReassigned" ) );
					pushUnique( stepEmittedSignals_, hashId( "RoleReassigned" ) );
				}
				return reassigned;
			}

			case InterruptionPolicy::ImproviseFallback: {
				if ( fallbackMarkOrPathHash != 0ull ) {
					if ( !pathing_.moveToBlockingMark( actorId, fallbackMarkOrPathHash ) )
						(void)pathing_.assignPath( actorId, fallbackMarkOrPathHash, 0u, 1.0f );
				}
				return true;
			}
		}
		return false;
	}

	bool resumeActorChoreography( uint32_t actorId ) noexcept {
		for ( auto& snap : resumeSnapshots_ ) {
			if ( snap.active != 0u && snap.actorId == actorId ) {
				snap.active = 0u;
				if ( snap.policy == InterruptionPolicy::PauseAndResumeAtMark && snap.savedMarkHash != 0ull )
					return pathing_.moveToBlockingMark( actorId, snap.savedMarkHash );
				if ( snap.savedPathHash != 0ull )
					return pathing_.assignPath( actorId, snap.savedPathHash, snap.savedKnotIdx, 1.0f );
				if ( snap.savedMarkHash != 0ull )
					return pathing_.moveToBlockingMark( actorId, snap.savedMarkHash );
			}
		}
		return false;
	}

	void emitSignal( std::string_view signalName ) noexcept {
		pushUnique( deferredSignals_, hashId( signalName ) );
	}
	void emitSignalHash( uint64_t sigHash ) noexcept { pushUnique( deferredSignals_, sigHash ); }

	void prepareForExecution() {
		triggers_.prepareForExecution();
		if ( spatialScratch_.capacity() < pathing_.actorCount() + 64u )
			spatialScratch_.reserve( pathing_.actorCount() + 64u );
	}

	// Unified Single-Thread or 18-Core Deterministic Step (1T == 18T Bit-Exact, 0 Allocs!)
	void step( float dtSec, const EncounterStepInput& input, engine::events::EventBus* eventBus = nullptr ) {
		stepBatchParallel( dtSec, input, cfg_.workerThreads == 0u ? 1u : cfg_.workerThreads, eventBus );
	}

	void stepBatchParallel( float dtSec, const EncounterStepInput& input, uint32_t requestedThreads = 0u,
							engine::events::EventBus* eventBus = nullptr ) {
		stepEmittedSignals_.clear();
		stepEmittedCues_.clear();
		stepEmittedAlerts_.clear();

		// 1. Auto-detect fallen/incapacitated actors from perception inputs -> apply interruption policy!
		for ( const auto& ap : input.actorPerception ) {
			if ( ap.fallen != 0u || ap.healthRatio <= 0.0f ) {
				const auto* act = pathing_.findActor( ap.actorId );
				if ( act && !act->isIncapacitated() &&
					 ( act->activeMarkHash != 0ull || act->activePathHash != 0ull ||
					   act->activeBeatIdx != kInvalidIndex ) ) {
					(void)notifyActorInterrupted( ap.actorId, policyForActor( ap.actorId ) );
				}
			}
		}

		// 2. Build zero-alloc spatial entity snapshot list
		spatialScratch_.clear();
		for ( const auto& ext : input.externalEntities ) {
			if ( spatialScratch_.size() < spatialScratch_.capacity() )
				spatialScratch_.push_back( ext );
		}
		for ( const auto& a : pathing_.actors() ) {
			if ( spatialScratch_.size() >= spatialScratch_.capacity() )
				break;
			SpatialEntitySnapshot snap{};
			snap.entityId = a.actorId;
			snap.factionBit = a.factionId < 32u ? ( 1u << a.factionId ) : 1u;
			snap.posture = a.posture;
			snap.posCm[0] = a.posCm[0];
			snap.posCm[1] = a.posCm[1];
			snap.posCm[2] = a.posCm[2];
			snap.velCmps[0] = a.velCmps[0];
			snap.velCmps[1] = a.velCmps[1];
			snap.velCmps[2] = a.velCmps[2];
			snap.forwardDir[0] = std::cos( a.yawRad );
			snap.forwardDir[1] = std::sin( a.yawRad );
			snap.forwardDir[2] = 0.0f;
			snap.speedCmps = a.speedCmps;
			spatialScratch_.push_back( snap );
		}

		// 3. Gather initial signals (external + deferred from previous step)
		currentSignals_.clear();
		for ( uint64_t s : input.signals ) {
			pushUnique( currentSignals_, s );
			pathing_.notifySignal( s );
		}
		for ( uint64_t s : deferredSignals_ ) {
			pushUnique( currentSignals_, s );
			pathing_.notifySignal( s );
		}
		deferredSignals_.clear();

		// 4. Trigger evaluation + bounded signal cascade loop
		for ( uint32_t depth = 0u; depth < cfg_.maxCascadeDepth; ++depth ) {
			nextCascadeSignals_.clear();
			TriggerEvalContext evalCtx{};
			evalCtx.entities = spatialScratch_;
			evalCtx.sensoryObservations = input.sensoryObservations;
			evalCtx.actorPerception = input.actorPerception;
			evalCtx.soundStimuli = input.soundStimuli;
			evalCtx.scentStimuli = input.scentStimuli;
			evalCtx.touchStimuli = input.touchStimuli;
			evalCtx.tasteStimuli = input.tasteStimuli;
			evalCtx.brokenParts = input.brokenParts;
			evalCtx.destroyedProps = input.destroyedProps;
			evalCtx.firedEventTypeIds = input.firedEventTypeIds;
			evalCtx.activeSignals = currentSignals_;
			evalCtx.formationsInPosition = pathing_.formationsInPosition();
			evalCtx.nodeGraphBooleans = input.nodeGraphBooleans;
			evalCtx.weather = input.weather;
			evalCtx.camera = input.staging.camera;
			evalCtx.worldTimeOfDayHours = input.worldTimeOfDayHours;
			evalCtx.musicClockSec = input.musicClockSec;
			evalCtx.musicBpm = input.musicBpm;
			evalCtx.evaluateSpatialEdges = ( depth == 0u );

			triggers_.step( depth == 0u ? dtSec : 0.0f, evalCtx, firedActions_, requestedThreads );
			applyFiredActions( firedActions_.span(), eventBus );

			if ( nextCascadeSignals_.empty() )
				break;
			currentSignals_.clear();
			for ( uint64_t s : nextCascadeSignals_ )
				pushUnique( currentSignals_, s );
		}

		// 5. Step Pathing, Dynamic Relative Blocking, Doorway Etiquette, Formations, Walk-and-Talk & Overwatch
		pathing_.step( dtSec, input.staging, requestedThreads );

		// 6. Step Multi-Actor Paired Beats
		nextCascadeSignals_.clear();
		stepPairedBeats( dtSec );

		// 7. Collect post-step waypoint/mark/beat signals & run one zero-dt arrival reaction pass!
		for ( uint64_t s : pathing_.emittedSignals() ) {
			pushUnique( stepEmittedSignals_, s );
			pushUnique( nextCascadeSignals_, s );
			pathing_.notifySignal( s );
		}
		if ( !pathing_.waypointArrivals().empty() || !pathing_.markArrivals().empty() ||
			 !nextCascadeSignals_.empty() ) {
			TriggerEvalContext postCtx{};
			postCtx.entities = spatialScratch_;
			postCtx.actorPerception = input.actorPerception;
			postCtx.activeSignals = nextCascadeSignals_;
			postCtx.waypointArrivals = pathing_.waypointArrivals();
			postCtx.blockingMarkArrivals = pathing_.markArrivals();
			postCtx.formationsInPosition = pathing_.formationsInPosition();
			postCtx.nodeGraphBooleans = input.nodeGraphBooleans;
			postCtx.weather = input.weather;
			postCtx.camera = input.staging.camera;
			postCtx.worldTimeOfDayHours = input.worldTimeOfDayHours;
			postCtx.musicClockSec = input.musicClockSec;
			postCtx.musicBpm = input.musicBpm;
			postCtx.evaluateSpatialEdges = false;

			triggers_.step( 0.0f, postCtx, firedActions_, requestedThreads );
			nextCascadeSignals_.clear();
			applyFiredActions( firedActions_.span(), eventBus );
			for ( uint64_t s : nextCascadeSignals_ )
				pushUnique( deferredSignals_, s );
		}
	}

	// ========================================================================
	// Strict RFC 8259 JSON Encounter Loader (Fluent C++ <-> JSON Exact Parity!)
	// ========================================================================
	[[nodiscard]] engine::core::ConfigResult<engine::fx::Unit>
	loadEncounterFromJson( std::string_view jsonText, std::string_view sourcePath = "<encounter.json>" ) {
		auto docRes = engine::core::parseConfigJson( jsonText, sourcePath );
		if ( !docRes )
			return engine::core::configErr<engine::fx::Unit>( std::move( docRes ).error() );
		if ( !docRes.value().isObject() ) {
			return engine::core::configErr<engine::fx::Unit>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::TypeMismatch,
										   std::string( sourcePath ),
										   {},
										   1u,
										   1u,
										   "encounter root JSON value must be an object" } );
		}

		const auto& rootObj = docRes.value().asObject();
		engine::core::ConfigReader r( rootObj, sourcePath );
		(void)r.requireSchemaVersion( 1u );

		// Stage all parsed objects locally so validation or capacity failures leave live state untouched.
		bool hasStagedInitialPhase = false;
		uint32_t stagedInitialPhase = 0u;
		std::vector<NpcMovementPath> stagedPaths{};
		std::vector<BlockingMark> stagedMarks{};
		std::vector<ChoreographyActorDesc> stagedActors{};
		std::vector<TriggerRuleDesc> stagedTriggers{};

		if ( rootObj.contains( "initial_phase" ) ) {
			const std::string pStr = r.requireString( "initial_phase", false );
			uint32_t pid = 0u;
			if ( r.ok() && !parsePhaseString( pStr, pid ) ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "initial_phase",
						"unknown phase name '" + pStr + "'" );
			} else if ( r.ok() ) {
				hasStagedInitialPhase = true;
				stagedInitialPhase = pid;
			}
		}

		// Paths
		if ( rootObj.contains( "paths" ) ) {
			r.requireObjectArray( "paths", 0u, 100000u, [&]( size_t, engine::core::ConfigReader& pr ) {
				const std::string pName = pr.requireString( "name", false );
				NpcPathBuilder pb( pName );
				const std::string modeStr = pr.requireString( "mode", false );
				if ( modeStr == "LinearOneShot" )
					pb.linearOneShot();
				else if ( modeStr == "Loop" )
					pb.loop();
				else if ( modeStr == "PingPong" )
					pb.pingPong();
				else if ( modeStr == "WeightedBranching" )
					pb.weightedBranching();
				else if ( pr.ok() )
					pr.fail( engine::core::ConfigErrorCode::RangeViolation, "mode",
							 "invalid path mode '" + modeStr + "'" );

				pr.requireObjectArray( "waypoints", 1u, 100000u, [&]( size_t, engine::core::ConfigReader& wr ) {
					const auto pos = wr.requireVec3As<V3>( "pos_cm" );
					const std::string gStr = wr.requireString( "gait", false );
					MovementGait gait = MovementGait::Walk;
					if ( wr.ok() && !parseGaitString( gStr, gait ) )
						wr.fail( engine::core::ConfigErrorCode::RangeViolation, "gait",
								 "unknown gait '" + gStr + "'" );
					pb.addWaypoint( pos, gait );
					const float rad = wr.requireFloatAtLeast( "arrival_radius_cm", 1.0f );
					pb.withArrivalRadius( rad );
					const float dwell = wr.requireFloatAtLeast( "dwell_sec", 0.0f );
					pb.withDwell( dwell );
					const std::string gestStr = wr.requireString( "gesture", false );
					NpcGesture gest = NpcGesture::None;
					if ( wr.ok() && !parseGestureString( gestStr, gest ) )
						wr.fail( engine::core::ConfigErrorCode::RangeViolation, "gesture",
								 "unknown gesture '" + gestStr + "'" );
					pb.withGesture( gest );
					const std::string emitSig = wr.requireString( "emit_signal", true );
					if ( !emitSig.empty() )
						pb.withEmitSignal( emitSig );
					const std::string waitSig = wr.requireString( "wait_for_signal", true );
					if ( !waitSig.empty() )
						pb.withWaitForSignal( waitSig );
				} );
				if ( pr.ok() )
					stagedPaths.push_back( pb.build() );
			} );
		}

		// Blocking Marks
		if ( rootObj.contains( "blocking_marks" ) ) {
			r.requireObjectArray( "blocking_marks", 0u, 100000u, [&]( size_t, engine::core::ConfigReader& mr ) {
				const std::string mName = mr.requireString( "name", false );
				const auto pos = mr.requireVec3As<V3>( "pos_cm" );
				const float yaw = mr.requireFloat( "facing_yaw_rad", -100.0f, 100.0f );
				const std::string postStr = mr.requireString( "posture", false );
				BlockingPosture post = BlockingPosture::Standing;
				if ( mr.ok() && !parsePostureString( postStr, post ) )
					mr.fail( engine::core::ConfigErrorCode::RangeViolation, "posture",
							 "unknown posture '" + postStr + "'" );
				const std::string gestStr = mr.requireString( "gesture", false );
				NpcGesture gest = NpcGesture::None;
				if ( mr.ok() && !parseGestureString( gestStr, gest ) )
					mr.fail( engine::core::ConfigErrorCode::RangeViolation, "gesture",
							 "unknown gesture '" + gestStr + "'" );
				const float tol = mr.requireFloatAtLeast( "arrival_tolerance_cm", 1.0f );
				if ( mr.ok() )
					stagedMarks.push_back( BlockingMark::makeStatic( mName, pos, yaw, post, gest, tol ) );
			} );
		}

		// Actors
		if ( rootObj.contains( "actors" ) ) {
			r.requireObjectArray( "actors", 0u, 100000u, [&]( size_t, engine::core::ConfigReader& ar ) {
				ChoreographyActorDesc ad{};
				ad.actorId = ar.requireUintAtLeast( "actor_id", 1u );
				ad.posCm = ar.requireVec3As<V3>( "pos_cm" );
				ad.yawRad = ar.requireFloat( "yaw_rad", -100.0f, 100.0f );
				ad.squadId = static_cast<uint16_t>( ar.requireUint( "squad_id", 0u, 65535u ) );
				ad.factionId = static_cast<uint16_t>( ar.requireUint( "faction_id", 0u, 31u ) );
				const std::string gStr = ar.requireString( "gait", false );
				if ( ar.ok() && !parseGaitString( gStr, ad.initialGait ) )
					ar.fail( engine::core::ConfigErrorCode::RangeViolation, "gait",
							 "unknown gait '" + gStr + "'" );
				const std::string pName = ar.requireString( "initial_path", true );
				if ( !pName.empty() )
					ad.initialPathHash = hashId( pName );
				const std::string mName = ar.requireString( "initial_mark", true );
				if ( !mName.empty() )
					ad.initialMarkHash = hashId( mName );
				if ( ar.ok() )
					stagedActors.push_back( ad );
			} );
		}

		// Triggers
		if ( rootObj.contains( "triggers" ) ) {
			r.requireObjectArray( "triggers", 0u, 100000u, [&]( size_t, engine::core::ConfigReader& tr ) {
				const std::string tName = tr.requireString( "name", false );
				TriggerBuilder tb( tName );
				const std::string combStr = tr.requireString( "combinator", false );
				const uint32_t minK = tr.requireUintAtLeast( "min_k", 1u );
				const float maxGap = tr.requireFloatAtLeast( "max_gap_sec", 0.01f );
				if ( combStr == "AllOf" )
					tb.allOf();
				else if ( combStr == "AnyOf" )
					tb.anyOf();
				else if ( combStr == "NoneOf" )
					tb.noneOf();
				else if ( combStr == "OrderedSequence" )
					tb.orderedSequence( maxGap );
				else if ( combStr == "AtLeastKOfN" )
					tb.atLeastKOfN( minK );
				else if ( tr.ok() )
					tr.fail( engine::core::ConfigErrorCode::RangeViolation, "combinator",
							 "unknown combinator '" + combStr + "'" );

				const std::string phStr = tr.requireString( "phase", false );
				uint32_t pid = 0u;
				if ( tr.ok() && !parsePhaseString( phStr, pid ) )
					tr.fail( engine::core::ConfigErrorCode::RangeViolation, "phase",
							 "unknown phase '" + phStr + "'" );
				tb.inPhaseId( pid );
				tb.withDebounce( tr.requireFloatAtLeast( "debounce_sec", 0.0f ) );
				tb.withCooldown( tr.requireFloatAtLeast( "cooldown_sec", 0.0f ) );
				tb.withMaxFireCount( tr.requireUintAtLeast( "max_fire_count", 0u ) );
				tb.withPriority( tr.requireInt( "priority", -100000, 100000 ) );
				tb.enabled( tr.requireBool( "enabled" ) );

				tr.requireObjectArray( "conditions", 1u, 1024u, [&]( size_t, engine::core::ConfigReader& cr ) {
					const std::string kindStr = cr.requireString( "kind", false );
					const std::string targetName = cr.requireString( "target_name", true );
					const uint32_t actorId = cr.requireUintAtLeast( "actor_id", 0u );
					const float p0 = cr.requireFloat( "param0", -1e9f, 1e9f );
					const std::string tagStr = cr.requireString( "tag", true );
					if ( kindStr == "PropDestroyed" ) {
						tb.whenPropDestroyed( hashId( targetName ) );
					} else if ( kindStr == "SoundHeard" ) {
						engine::ai::senses::SensoryTag st = engine::ai::senses::SensoryTag::None;
						if ( !tagStr.empty() && cr.ok() && !parseSensoryTagString( tagStr, st ) )
							cr.fail( engine::core::ConfigErrorCode::RangeViolation, "tag",
									 "unknown sensory tag '" + tagStr + "'" );
						tb.whenSoundHeard( p0, st, actorId );
					} else if ( kindStr == "SightSpotted" ) {
						tb.whenSightSpotted( p0, actorId );
					} else if ( kindStr == "SuspicionAbove" ) {
						tb.whenSuspicionAbove( p0, actorId );
					} else if ( kindStr == "ScriptedSignal" ) {
						tb.whenSignal( targetName );
					} else if ( kindStr == "AfterDelaySec" ) {
						tb.whenAfterDelay( p0 );
					} else if ( kindStr == "BlockingMarkReached" ) {
						tb.whenBlockingMarkReached( targetName, actorId );
					} else if ( cr.ok() ) {
						cr.fail( engine::core::ConfigErrorCode::RangeViolation, "kind",
								 "unsupported JSON condition kind '" + kindStr + "'" );
					}
				} );

				tr.requireObjectArray( "actions", 1u, 1024u, [&]( size_t, engine::core::ConfigReader& ar ) {
					const std::string kindStr = ar.requireString( "kind", false );
					const uint32_t actorId = ar.requireUintAtLeast( "actor_id", 0u );
					const std::string targetName = ar.requireString( "target_name", true );
					const uint32_t squadOrPhase = ar.requireUintAtLeast( "param_uint", 0u );
					const float p0 = ar.requireFloat( "param_float", -1e9f, 1e9f );
					const auto pos = ar.requireVec3As<V3>( "pos_cm" );
					if ( kindStr == "MoveToBlockingMark" ) {
						tb.thenMoveToBlockingMark( actorId, targetName,
												   static_cast<int32_t>( MovementGait::Sprint ) );
					} else if ( kindStr == "StartPath" ) {
						tb.thenStartPath( actorId, targetName, 0, p0 > 0.0f ? p0 : 1.0f );
					} else if ( kindStr == "AlertSquad" ) {
						engine::ai::AlertState lvl = engine::ai::AlertState::Combat;
						if ( !targetName.empty() && ar.ok() && !parseAlertStateString( targetName, lvl ) )
							ar.fail( engine::core::ConfigErrorCode::RangeViolation, "target_name",
									 "unknown alert state '" + targetName + "'" );
						tb.thenAlertSquad( squadOrPhase, lvl, pos, p0 );
					} else if ( kindStr == "FireScriptedSignal" ) {
						tb.thenFireSignal( targetName, p0 );
					} else if ( kindStr == "TransitionPhase" ) {
						uint32_t nextPhase = squadOrPhase;
						if ( !targetName.empty() && ar.ok() && !parsePhaseString( targetName, nextPhase ) )
							ar.fail( engine::core::ConfigErrorCode::RangeViolation, "target_name",
									 "unknown target phase '" + targetName + "'" );
						tb.thenTransitionPhaseId( nextPhase );
					} else if ( kindStr == "EmitEventBusCue" ) {
						tb.thenEmitEventBusCue( targetName, actorId, pos, p0 );
					} else if ( ar.ok() ) {
						ar.fail( engine::core::ConfigErrorCode::RangeViolation, "kind",
								 "unsupported JSON action kind '" + kindStr + "'" );
					}
				} );

				if ( tr.ok() )
					stagedTriggers.push_back( tb.build() );
			} );
		}

		// Complete strict schema/unknown-key validation BEFORE mutating live choreographer state.
		if ( cfg_.strictJsonEncounterValidation ) {
			if ( auto st = r.finishStrict(); !st )
				return engine::core::configErr<engine::fx::Unit>( std::move( st ).error() );
		} else if ( !r.ok() ) {
			return engine::core::configErr<engine::fx::Unit>( *r.error() );
		}

		// Pre-validate fixed capacity bounds BEFORE committing any staged items.
		auto capacityErr = [&]( std::string keyPath, std::string msg ) {
			return engine::core::configErr<engine::fx::Unit>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, std::string( sourcePath ), std::move( keyPath ),
				1u, 1u, std::move( msg ) } );
		};
		const auto& pCfg = pathing_.config();
		const auto& tCfg = triggers_.config();
		if ( !pCfg.autoGrowCapacity ) {
			if ( pathing_.pathCount() + stagedPaths.size() > pCfg.maxPaths )
				return capacityErr( "paths", "staged paths exceed max_paths capacity" );
			for ( size_t i = 0u; i < stagedPaths.size(); ++i ) {
				if ( stagedPaths[i].waypoints.size() > pCfg.maxWaypointsPerPath )
					return capacityErr( "paths[" + std::to_string( i ) + "].waypoints",
										"path waypoint count exceeds max_waypoints_per_path capacity" );
			}
			if ( pathing_.markCount() + stagedMarks.size() > pCfg.maxBlockingMarks )
				return capacityErr( "blocking_marks",
									"staged blocking marks exceed max_blocking_marks capacity" );
			if ( pathing_.actorCount() + stagedActors.size() > pCfg.maxActors )
				return capacityErr( "actors", "staged actors exceed max_actors capacity" );
		}
		if ( !tCfg.autoGrowCapacity ) {
			if ( triggers_.ruleCount() + stagedTriggers.size() > tCfg.maxTriggers )
				return capacityErr( "triggers", "staged triggers exceed max_triggers capacity" );
		}

		// Atomic commit: all validations and capacity checks succeeded.
		if ( hasStagedInitialPhase )
			triggers_.setInitialPhaseId( stagedInitialPhase );
		for ( const auto& path : stagedPaths )
			(void)addPath( path );
		for ( const auto& mark : stagedMarks )
			(void)addBlockingMark( mark );
		for ( const auto& actor : stagedActors )
			(void)spawnActor( actor );
		for ( const auto& trig : stagedTriggers )
			(void)addTrigger( trig );

		return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// Accessors & Telemetry
	[[nodiscard]] TriggerWorld& triggers() noexcept { return triggers_; }
	[[nodiscard]] const TriggerWorld& triggers() const noexcept { return triggers_; }
	[[nodiscard]] NpcPathAndBlockingSystem& pathing() noexcept { return pathing_; }
	[[nodiscard]] const NpcPathAndBlockingSystem& pathing() const noexcept { return pathing_; }
	[[nodiscard]] const EncounterChoreographerConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] std::span<const uint64_t> stepEmittedSignals() const noexcept { return stepEmittedSignals_; }
	[[nodiscard]] std::span<const ChoreographyCueEvent> stepEmittedCues() const noexcept {
		return stepEmittedCues_;
	}
	[[nodiscard]] std::span<const ChoreographyAlertEvent> stepEmittedAlerts() const noexcept {
		return stepEmittedAlerts_;
	}
	[[nodiscard]] std::span<const RoleReassignmentRecord> reassignments() const noexcept {
		return reassignments_;
	}
	[[nodiscard]] const PairedBeatRuntime* findPairedBeat( uint64_t beatHash ) const noexcept {
		for ( const auto& pb : pairedBeats_ ) {
			if ( pb.beatHash == beatHash )
				return &pb;
		}
		return nullptr;
	}
	[[nodiscard]] const std::vector<PairedBeatRuntime>& pairedBeats() const noexcept { return pairedBeats_; }

	// Exact per-actor memory footprint audit (must stay << 350 B/actor)
	[[nodiscard]] size_t memoryBytesPerActor() const noexcept {
		return sizeof( ChoreographyActorState ) + sizeof( NpcPathAndBlockingSystem::PerActorStepEvent ) +
			   sizeof( SpatialEntitySnapshot ) + sizeof( InterruptionPolicy ) + sizeof( uint32_t ) * 2u;
	}
};

} // namespace engine::ai::choreography
