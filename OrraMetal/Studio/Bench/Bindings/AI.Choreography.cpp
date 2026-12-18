// AI, choreography: what sets an encounter off, and who walks where while it happens.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/Choreography/NpcPathAndBlockingSystem.hpp"
#include "Engine/AI/Choreography/UniversalTriggerSystem.hpp"

#include <array>
#include <span>
#include <string>
#include <vector>

using namespace engine::ai::choreography;
using engine::core::V3;

namespace {

// --- Triggers ----------------------------------------------------------------------------------------

// Whoever crosses the courtyard, what the guard thinks of it and what there is to hear.
struct Intruder {
	simd_float3 playerPosCm{ -600.f, 0.f, 0.f };
	float suspicion01 = 0.f, footstepDb = 30.f;
};

struct Rules {
	simd_float3 volumeHalfExtentsCm{ 100.f, 100.f, 100.f };
	float horizonSec = 1.f, minStaySec = .4f;
	float suspicionRise01 = .65f, suspicionFall01 = .30f;
	float minDb = 60.f, sustainedSec = 1.5f, strikeIntervalSec = 1.f;
};

struct Encounter {
	TriggerWorld world;
	FiredActionBuffer fired{ 64 };
	simd_float3 beforeCm{};
	// Where each rule is in the world's lists.
	uint32_t predicted = 0, entered = 0, stayed = 0, exited = 0, suspicious = 0, noisy = 0, strike = 0;

	explicit Encounter( const UniversalTriggerSystemConfig& config ) : world( config ) {}
};

struct Rule {
	std::string name;
	uint32_t fireCount = 0;
	bool latched = false, inPhase = false;
};

struct Fires {
	EncounterPhaseId phase{};
	uint32_t predictedFires = 0, enteredFires = 0, stayedFires = 0, exitedFires = 0;
	uint32_t suspicionFires = 0, noiseFires = 0, strikeFires = 0;
	uint64_t evaluatedRuleCount = 0, skippedInactivePhaseEvals = 0;
	std::vector<Rule> rules;
};

// --- Paths -------------------------------------------------------------------------------------------

struct Patrol {
	PathPlaybackMode mode = PathPlaybackMode::Loop;
	MovementGait gait = MovementGait::Walk;
	float dwellSec = 1.f, speedScale = 1.f;
	bool useSplineInterpolation = false;
};

struct Gate {
	bool gateOpened = false;
};

struct Walk {
	NpcPathAndBlockingSystem system;
	bool before = false;

	explicit Walk( const NpcPathAndBlockingConfig& config ) : system( config ) {}
};

struct Walking {
	simd_float3 posCm{};
	uint32_t currentKnotIdx = 0;
	float speedCmps = 0.f, yawRad = 0.f, distToGoalCm = 0.f, brakingAlpha01 = 0.f, dwellRemainingSec = 0.f;
	bool dwelling = false, waitingForSignal = false, warpWindowActive = false, pathCompleted = false;
	MovementGait gait{};
	NpcGesture gesture{};
	PlantFootHint suggestedPlantFoot{};
};

// The corners of the guard's round, in centimetres.
constexpr simd_float3 cornersCm[] = { { 0.f, 0.f, 0.f }, { 400.f, 0.f, 0.f }, { 400.f, 300.f, 0.f }, { 0.f, 300.f, 0.f } };

// --- Formation ---------------------------------------------------------------------------------------

struct Squad {
	FormationPreset preset = FormationPreset::Wedge;
	uint32_t members = 4;
	float spacingCm = 140.f, narrowCorridorThresholdCm = 220.f;
};

struct Corridor {
	float corridorWidthCm = 1000.f;
};

struct March {
	NpcPathAndBlockingSystem system;

	explicit March( const NpcPathAndBlockingConfig& config ) : system( config ) {}
};

struct Marcher {
	uint32_t actorId = 0;
	simd_float3 posCm{};
	float speedCmps = 0.f;
};

struct Formed {
	FormationPreset effectivePreset{};
	bool allInPosition = false;
	simd_float3 leaderPosCm{}, firstPosCm{}, secondPosCm{};
	std::vector<Marcher> actors;
};

[[nodiscard]] simd_float3 at( const ChoreographyActorState& actor ) {
	return { actor.posCm[0], actor.posCm[1], actor.posCm[2] };
}

const orra::bench::Bound choreography{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/Choreography/UniversalTriggerSystem.hpp", "Encounter triggers, hysteresis and phase changes" )
		.config<UniversalTriggerSystemConfig>()
		.input<Intruder>()
		.input<Rules>()
		.limit( "footstepDb", 0., 120. )
		.limit( "minDb", 0., 120. )
		.limit( "horizonSec", .05, 5. )
		.limit( "strikeIntervalSec", .1, 10. )
		.make( []( const UniversalTriggerSystemConfig& config, const Rules& in, const Intruder& first ) {
			Encounter made( config );
			auto& world = made.world;
			const SpatialVolume courtyard = SpatialVolume::makeBox(
				{ 0.f, 0.f, 0.f }, { in.volumeHalfExtentsCm.x, in.volumeHalfExtentsCm.y, in.volumeHalfExtentsCm.z } );
			made.beforeCm = first.playerPosCm;
			made.predicted = world.addTrigger( TriggerBuilder( "Crossing foreseen" )
												   .whenProjectedEnterVolume( courtyard, in.horizonSec )
												   .latched()
												   .thenFireSignal( "Foreseen" )
												   .build() );
			made.entered =
				world.addTrigger( TriggerBuilder( "Courtyard entered" ).whenEnterVolume( courtyard ).thenFireSignal( "In" ).build() );
			made.stayed = world.addTrigger( TriggerBuilder( "Stayed inside" )
												.whenStayInVolume( courtyard, in.minStaySec )
												.latched()
												.thenFireSignal( "Stayed" )
												.build() );
			made.exited =
				world.addTrigger( TriggerBuilder( "Courtyard left" ).whenExitVolume( courtyard ).thenFireSignal( "Out" ).build() );
			made.suspicious = world.addTrigger( TriggerBuilder( "Suspicion aroused" )
													.whenSuspicionAbove( in.suspicionRise01, 7 )
													.withHysteresis( in.suspicionRise01, in.suspicionFall01 )
													.latched()
													.thenFireSignal( "Suspicious" )
													.build() );
			world.addTrigger( TriggerBuilder( "Alarm raised" )
								  .inPhase( EncounterPhaseId::Ambient )
								  .whenSuspicionAbove( in.suspicionRise01, 7 )
								  .thenTransitionPhase( EncounterPhaseId::Suspicious )
								  .build() );
			made.noisy = world.addTrigger( TriggerBuilder( "Noise goes on" )
											   .inPhase( EncounterPhaseId::Suspicious )
											   .whenSoundHeard( in.minDb, engine::ai::senses::SensoryTag::Footstep )
											   .sustainedFor( in.sustainedSec )
											   .oneShot()
											   .thenTransitionPhase( EncounterPhaseId::CombatPhase1 )
											   .build() );
			made.strike = world.addTrigger( TriggerBuilder( "Strike" )
												.inPhase( EncounterPhaseId::Combat )
												.whenPeriodicInterval( in.strikeIntervalSec )
												.thenFireSignal( "Strike" )
												.build() );
			world.setInitialPhase( EncounterPhaseId::Ambient );
			world.prepareForExecution();
			return made;
		} )
		.step( []( Encounter& encounter, const Intruder& in, float dt ) {
			SpatialEntitySnapshot player;
			player.entityId = 1;
			const simd_float3 velCmps = ( in.playerPosCm - encounter.beforeCm ) / dt;
			encounter.beforeCm = in.playerPosCm;
			for ( int i = 0; i < 3; ++i ) {
				player.posCm[i] = in.playerPosCm[i];
				player.velCmps[i] = velCmps[i];
			}
			player.speedCmps = simd_length( velCmps );
			ActorPerceptionSnapshot guard;
			guard.actorId = 7;
			guard.suspicion01 = in.suspicion01;
			const SoundStimulusInput sound{
				0, 1, in.footstepDb, engine::ai::senses::toTagU16( engine::ai::senses::SensoryTag::Footstep ), 0, {} };
			TriggerEvalContext context;
			context.entities = std::span( &player, 1 );
			context.actorPerception = std::span( &guard, 1 );
			context.soundStimuli = std::span( &sound, 1 );
			encounter.world.step( dt, context, encounter.fired );
		} )
		.answer( []( const Encounter& encounter ) {
			const TriggerWorld& world = encounter.world;
			const auto fires = [&]( uint32_t rule ) { return world.ruleStates()[rule].fireCount; };
			Fires out{ world.currentPhase(),			fires( encounter.predicted ),  fires( encounter.entered ),
					   fires( encounter.stayed ),		fires( encounter.exited ),	   fires( encounter.suspicious ),
					   fires( encounter.noisy ),		fires( encounter.strike ),	   world.evaluatedRuleCount(),
					   world.skippedInactivePhaseEvals(), {} };
			for ( size_t i = 0; i < world.ruleCount(); ++i ) {
				const auto& state = world.ruleStates()[i];
				out.rules.push_back( { world.ruleNames()[i], state.fireCount, state.latched != 0, state.skippedInactivePhase == 0 } );
			}
			return out;
		} )
		// Straight through the courtyard, while suspicion wavers and the footsteps stop once and go on.
		.over( "playerPosCm.x", { { 0., -600. }, { 10., 900. } } )
		.over( "suspicion01", { { 0., .1 }, { 4., .7 }, { 5., .45 }, { 6., .72 }, { 7., .35 }, { 8., .78 }, { 9., .2 }, { 10., .7 } } )
		.over( "footstepDb", { { 5.5, 30. }, { 5.5, 68. }, { 6.1, 68. }, { 6.1, 30. }, { 7., 30. }, { 7., 68. }, { 12., 68. } } )
		.during( 12., 30. );

	bind.at( "OrraMetal/Engine/AI/Choreography/NpcPathAndBlockingSystem.hpp", "Patrol path, dwell, signal hold and arrival braking" )
		.config<NpcPathAndBlockingConfig>()
		.input<Patrol>()
		.input<Gate>()
		.limit( "speedScale", 0., 3. )
		.limit( "dwellSec", 0., 10. )
		.make( []( const NpcPathAndBlockingConfig& config, const Patrol& in ) {
			Walk made( config );
			const auto corner = []( size_t i ) { return V3{ cornersCm[i].x, cornersCm[i].y, cornersCm[i].z }; };
			NpcMovementPath path = NpcPathBuilder( "Round" )
									   .addWaypoint( corner( 0 ), in.gait )
									   .addWaypoint( corner( 1 ), in.gait, in.dwellSec, NpcGesture::InspectClue )
									   .addWaypoint( corner( 2 ), in.gait )
									   .withWaitForSignal( "GateOpened" )
									   .addWaypoint( corner( 3 ), in.gait )
									   .build();
			path.mode = in.mode;
			path.useSplineInterpolation = in.useSplineInterpolation;
			made.system.addPath( path );
			made.system.registerActor( 1, corner( 0 ) );
			made.system.assignPath( 1, hashId( "Round" ), 1, in.speedScale );
			return made;
		} )
		.step( []( Walk& walk, const Gate& in, float dt ) {
			if ( in.gateOpened && !walk.before )
				walk.system.notifySignal( hashId( "GateOpened" ) );
			walk.before = in.gateOpened;
			walk.system.step( dt, {} );
		} )
		.answer( []( const Walk& walk ) {
			const ChoreographyActorState& actor = *walk.system.findActor( 1 );
			const LocomotionWarpHint hint = actor.locomotionWarpHint();
			return Walking{ at( actor ),
							actor.currentKnotIdx,
							actor.speedCmps,
							actor.yawRad,
							hint.distToGoalCm,
							hint.brakingAlpha01,
							actor.dwellRemainingSec,
							actor.isDwelling(),
							actor.isWaitingForSignal(),
							hint.warpWindowActive != 0,
							actor.isPathCompleted(),
							actor.movementGait(),
							actor.activeGesture(),
							hint.suggestedPlantFoot };
		} )
		.figure( []( const Walk& walk ) {
			const ChoreographyActorState& actor = *walk.system.findActor( 1 );
			orra::bench::Figure out( "cm" );
			std::vector<orra::bench::Point> round;
			for ( const simd_float3& corner : cornersCm )
				round.push_back( { corner.x, corner.y } );
			round.push_back( round.front() );
			out.line( "quiet", round, "path" );
			out.line( "first", { { actor.posCm[0], actor.posCm[1] }, { actor.desiredTargetCm[0], actor.desiredTargetCm[1] } }, "goal" );
			out.dot( "first", { actor.posCm[0], actor.posCm[1] }, "guard" );
			return out;
		} )
		.over( "gateOpened", { { 0., 0. }, { 9., 1. } } )
		.during( 14., 30. );

	bind.at( "OrraMetal/Engine/AI/Choreography/NpcPathAndBlockingSystem.hpp", "Formation folding into a column in an alley", "Formation" )
		.config<NpcPathAndBlockingConfig>()
		.input<Squad>()
		.input<Corridor>()
		.limit( "members", 2, 12 )
		.limit( "corridorWidthCm", 50., 2000. )
		.make( []( const NpcPathAndBlockingConfig& config, const Squad& in ) {
			March made( config );
			auto& system = made.system;
			system.addPath( NpcPathBuilder( "March" ).linearOneShot().addWaypoint( { 4000.f, 0.f, 0.f }, MovementGait::Walk ).build() );
			system.registerActor( 1, { 400.f, 0.f, 0.f } );
			system.assignPath( 1, hashId( "March" ), 0, 1.f );
			FormationGroupDesc group;
			group.groupId = 1;
			group.leaderActorId = 1;
			group.preset = in.preset;
			group.spacingCm = in.spacingCm;
			group.catchUpSpeedScale = config.formationCatchUpSpeedScale;
			group.slowDownBandCm = config.formationSlowDownBandCm;
			group.narrowCorridorThresholdCm = in.narrowCorridorThresholdCm;
			for ( uint32_t i = 2; i < in.members + 2; ++i ) {
				system.registerActor( i, { 200.f, float( i ) * 40.f, 0.f } );
				group.members.push_back( { i, {} } );
			}
			system.addFormation( group );
			return made;
		} )
		.step( []( March& march, const Corridor& in, float dt ) {
			march.system.setFormationCorridorWidth( 1, in.corridorWidthCm );
			march.system.step( dt, {} );
		} )
		.answer( []( const March& march ) {
			const auto& group = *march.system.findFormation( 1 );
			Formed out{ group.effectivePreset, group.allInPosition != 0, at( *march.system.findActor( 1 ) ),
						at( *march.system.findActor( 2 ) ), at( *march.system.findActor( 3 ) ), {} };
			for ( const ChoreographyActorState& actor : march.system.actors() )
				out.actors.push_back( { actor.actorId, at( actor ), actor.speedCmps } );
			return out;
		} )
		// An open court, an alley a man and a half wide from four seconds to nine, and the open again.
		.over( "corridorWidthCm", { { 4., 1000. }, { 4., 160. }, { 9., 160. }, { 9., 1000. } } )
		.during( 14., 30. );
} };

} // namespace
