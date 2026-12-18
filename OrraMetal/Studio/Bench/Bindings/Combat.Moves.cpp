// Combat: moves by their frames, from the button to the blade, and whether a set of them is fair.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/CombatInspector.hpp"

using namespace engine::combat;
using engine::core::Uuid;
using engine::input::ActionId;
using engine::input::ContextPolicy;
using engine::input::InputActionSystem;
using engine::input::InputBindingProfile;
using engine::input::InputSource;
using engine::input::KeyCode;
using engine::input::RawInputSnapshot;
using engine::input::StandardContext;
using engine::input::TriggerKind;

namespace {

// --- The timeline -------------------------------------------------------------------------------------

constexpr std::array<ActionId, 3> watched{ 1u, 2u, 3u };
constexpr std::array<uint8_t, 3> priorities{ 2u, 3u, 9u };

// What a player holds down, and what the fight says back to the timeline.
struct Hands {
	bool light = false, heavy = false, parry = false;
	bool hitConfirmed = false;
	float localTimeScale = 1.f, armCapacity01 = 1.f;
};

// The windows of the first slash of the engine's own test, in frames at 60 a second.
struct Slash {
	uint32_t windupFrames = 7, activeFrames = 5, totalFrames = 26;
	uint32_t cancelFromFrame = 14, cancelToFrame = 22;
};

// The moves of that test: a slash that goes on into another, into a finisher once it has hit, or into a deflect.
struct Fighter {
	ActionMoveSet moves;
	ActionTimelineInstance timeline;
	InputActionSystem input;

	Fighter( const ActionTimelineConfig& config, const Slash& slash ) : moves( config ) {
		MoveStrikeProfile light;
		light.baseDamage = 26.f;
		light.postureDamage = 20.f;
		light.blockstunFrames = 8u;
		light.capsuleRadiusCm = 2.f;
		MoveStrikeProfile heavy = light;
		heavy.baseDamage = 48.f;
		heavy.postureDamage = 42.f;
		const uint32_t activeTo = slash.windupFrames + slash.activeFrames;
		(void)moves.registerMove( ActionMoveBuilder( 1u, "LightSlash1", slash.totalFrames, config.nominalFps )
									  .windup( 0u, slash.windupFrames )
									  .activeHitbox( slash.windupFrames, activeTo, 0u )
									  .cancelBranch( slash.cancelFromFrame, slash.cancelToFrame, 1u )
									  .cancelBranch( activeTo, slash.cancelToFrame, 2u )
									  .recovery( activeTo, slash.totalFrames )
									  .strike( light )
									  .authoredMotion( 80.f, 130.f )
									  .branchOnAction( watched[0], 2u, priorities[0], 1u, false )
									  .branchOnAction( watched[1], 3u, priorities[1], 2u, true )
									  .branchOnAction( watched[2], 4u, priorities[2], 3u, false )
									  .buildResource( Uuid{} ) );
		(void)moves.registerMove( ActionMoveBuilder( 2u, "LightSlash2", 28u, config.nominalFps )
									  .windup( 0u, 8u )
									  .activeHitbox( 8u, 13u, 0u )
									  .recovery( 13u, 28u )
									  .strike( light )
									  .authoredMotion( 70.f, 130.f )
									  .buildResource( Uuid{} ) );
		(void)moves.registerMove( ActionMoveBuilder( 3u, "HitConfirmFinisher", 34u, config.nominalFps )
									  .windup( 0u, 10u )
									  .activeHitbox( 10u, 16u, 0u )
									  .hyperArmor( 8u, 18u )
									  .recovery( 16u, 34u )
									  .strike( heavy )
									  .authoredMotion( 100.f, 155.f )
									  .buildResource( Uuid{} ) );
		(void)moves.registerMove( ActionMoveBuilder( 4u, "QuickDeflect", 20u, config.nominalFps )
									  .parryDeflect( 1u, 6u )
									  .guard( 1u, 14u )
									  .recovery( 14u, 20u )
									  .buildResource( Uuid{} ) );
		timeline.configure( config );

		InputBindingProfile profile;
		auto* context = profile.addContext( static_cast<uint16_t>( StandardContext::Gameplay ), 100,
											ContextPolicy::ConsumeBoundInputs );
		const std::array<KeyCode, 3> keys{ KeyCode::E, KeyCode::R, KeyCode::Q };
		for ( size_t i = 0; i < watched.size(); ++i )
			context->addBinding( { watched[i], TriggerKind::Pressed, InputSource::key( keys[i] ), {}, 0.f,
								   config.defaultInputBufferSec, priorities[i], true } );
		input.setProfile( profile );
		input.pushContext( static_cast<uint16_t>( StandardContext::Gameplay ) );
	}
};

// One step of the timeline, with its windows by their names. Standing idle there is no move.
struct Played {
	std::optional<uint32_t> moveId;
	std::string move;
	uint32_t currentFrame = 0;
	bool windup = false, activeHitbox = false, parryDeflect = false, guard = false;
	bool hyperArmor = false, cancelBranch = false, recovery = false;
	bool branchedToNewMove = false, moveCompleted = false;
	uint32_t bufferedInputs = 0;
	float exertionDelta = 0.f;
	std::vector<ActionWindow> windows;
};

// --- The blade ----------------------------------------------------------------------------------------

// One step of a swing about the hilt, and somebody thin standing in its way.
struct Swing {
	float fromYawDeg = -60.f, toYawDeg = 60.f;
	float bladeLengthCm = 95.f, heightCm = 110.f;
	float dtSec = 1.f / 60.f;
};

struct Target {
	simd_float3 posCm{ 65.f, 0.f, 110.f };
	float halfHeightCm = 20.f, radiusCm = 1.5f;
};

[[nodiscard]] WeaponSocketPose poseAt( const Swing& swing, float yawDeg ) {
	const float yaw = yawDeg * float( M_PI ) / 180.f;
	return { { 0.f, 0.f, swing.heightCm },
			 { std::cos( yaw ) * swing.bladeLengthCm, std::sin( yaw ) * swing.bladeLengthCm, swing.heightCm },
			 { 0.f, 0.f, std::sin( .5f * yaw ), std::cos( .5f * yaw ) } };
}

struct Struck {
	bool hit = false;
	float toi = 0.f, bladeFraction01 = 0.f;
	simd_float3 worldHitPosCm{}, impactNormal{}, weaponVelMps{};
};

// --- The audit ----------------------------------------------------------------------------------------

// A slash that can be cancelled into itself, and a deflect.
struct Authored {
	uint32_t startupFrames = 8, activeFrames = 5, totalFrames = 28;
	uint32_t hitstunFrames = 14, blockstunFrames = 8;
	uint32_t cancelFromFrame = 16, cancelToFrame = 24;
	uint32_t parryFrames = 5;
	float baseDamage = 28.f, maxStrideStretch = 1.35f;
};

// A MoveFrameDataRow, as a person compares moves by it.
struct Row {
	std::string name;
	uint32_t startupFrames = 0, activeFrames = 0, recoveryFrames = 0, totalFrames = 0;
	int32_t advantageOnHit = 0, advantageOnBlock = 0;
	uint32_t parryWindowFrames = 0, cancelWindowFrames = 0;
	float damagePerHit = 0.f, posturePerHit = 0.f, dps = 0.f;
};

// The slash's row of the table as numbers for a chart, and then the whole table.
struct Audited {
	int32_t advantageOnHit = 0, advantageOnBlock = 0;
	float dps = 0.f;
	uint32_t errorCount = 0;
	std::vector<AuditFinding> findings;
	std::vector<Row> frameData;
};

const orra::bench::Bound combat{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Combat/ActionTimeline.hpp", "Frame windows, input buffer and combo cancels" )
		.config<ActionTimelineConfig>()
		.input<Hands>()
		.input<Slash>( "slash" )
		.limit( "localTimeScale", 0., 2. )
		.limit( "slash.windupFrames", 1, 30 )
		.limit( "slash.activeFrames", 1, 20 )
		.limit( "slash.totalFrames", 2, 90 )
		.limit( "slash.cancelFromFrame", 0, 90 )
		.limit( "slash.cancelToFrame", 1, 90 )
		.make( []( const ActionTimelineConfig& config, const Slash& slash ) { return Fighter( config, slash ); } )
		.step( []( Fighter& fighter, const Hands& in, const ActionTimelineConfig& config, float dt ) {
			RawInputSnapshot raw{};
			raw.setKey( KeyCode::E, in.light );
			raw.setKey( KeyCode::R, in.heavy );
			raw.setKey( KeyCode::Q, in.parry );
			fighter.input.update( raw, dt );
			ActionTimelineInstance& timeline = fighter.timeline;
			// Standing idle, a press begins the first move. During one it is buffered, and the timeline does the rest.
			if ( timeline.isIdle() && fighter.input.action( watched[0] ).triggered )
				(void)timeline.startMove( 1u, fighter.moves );
			else
				timeline.buffer().ingestFromInputSystem( fighter.input, watched, priorities, config.defaultInputBufferSec );
			if ( in.hitConfirmed )
				timeline.notifyHitConfirmed();
			const ActionStepOutput out = timeline.step( dt, in.localTimeScale, fighter.moves, in.armCapacity01 );
			const auto open = [&]( ActionWindowKind kind ) { return hasWindowFlag( out.activeWindowMask, kind ); };
			Played played;
			played.currentFrame = out.currentFrame;
			played.windup = open( ActionWindowKind::Windup );
			played.activeHitbox = open( ActionWindowKind::ActiveHitbox );
			played.parryDeflect = open( ActionWindowKind::ParryDeflect );
			played.guard = open( ActionWindowKind::Guard );
			played.hyperArmor = open( ActionWindowKind::HyperArmor );
			played.cancelBranch = open( ActionWindowKind::CancelBranch );
			played.recovery = open( ActionWindowKind::Recovery );
			played.branchedToNewMove = out.branchedToNewMove;
			played.moveCompleted = out.moveCompleted;
			played.bufferedInputs = timeline.buffer().activeCount();
			played.exertionDelta = out.exertionDelta;
			if ( const ActionMoveData* move = fighter.moves.find( out.currentMoveId ) ) {
				played.moveId = out.currentMoveId;
				played.move = move->moveName();
				played.windows = move->windows;
			}
			return played;
		} )
		// Two light presses are a combo of two. After a hit, the heavy one is the finisher.
		.over( "light", { { 0., 0. }, { .1, 1. }, { .15, 0. }, { .28, 1. }, { .33, 0. }, { 1.2, 1. }, { 1.25, 0. } } )
		.over( "hitConfirmed", { { 0., 0. }, { 1.34, 1. }, { 1.36, 0. } } )
		.over( "heavy", { { 0., 0. }, { 1.36, 1. }, { 1.41, 0. } } )
		.during( 1.6, 60. );

	bind.at( "OrraMetal/Engine/Combat/ActionTimeline.hpp", "Motion-warp stride and yaw clamps by target distance", "Warp" )
		.config<ActionTimelineConfig>()
		.input<MotionWarpQuery>( [] {
			// The step of the engine's own test, with eight frames of the window left.
			MotionWarpQuery start;
			start.authoredRootDeltaCm = { 10.f, 0.f, 0.f };
			start.targetPosCm = { 150.f, 15.f, 0.f };
			start.hasTarget = true;
			start.remainingWarpSec = 8.f / 60.f;
			return start;
		}() )
		.input<MotionWarpWindow>( "window", [] {
			MotionWarpWindow start;
			start.frames = { 2u, 10u };
			start.desiredStopDistCm = 80.f;
			return start;
		}() )
		.limit( "window.maxStrideStretch", 0., 4. )
		.limit( "window.minStrideScale", 0., 1. )
		.limit( "window.maxSlopeDeg", 0., 89. )
		.answer( []( const MotionWarpQuery& query, const MotionWarpWindow& window, const ActionTimelineConfig& config ) {
			return evaluateMotionWarp( window, query, config );
		} )
		.sweep( "targetPosCm.x", 20., 300. );

	bind.at( "OrraMetal/Engine/Combat/ActionTimeline.hpp", "Swept weapon hitbox time of impact", "Sweep" )
		.config<ActionTimelineConfig>()
		.input<Swing>()
		.input<MoveStrikeProfile>( "strike", [] {
			MoveStrikeProfile start;
			start.capsuleRadiusCm = 2.f;
			return start;
		}() )
		.input<Target>( "target" )
		.limit( "fromYawDeg", -180., 180. )
		.limit( "toYawDeg", -180., 180. )
		.limit( "strike.capsuleRadiusCm", .5, 30. )
		.answer( []( const Swing& swing, const MoveStrikeProfile& strike, const Target& target,
					 const ActionTimelineConfig& config ) {
			const simd_float3 half{ 0.f, 0.f, target.halfHeightCm };
			const std::array<HurtboxVolume, 1> hurtboxes{ HurtboxVolume{
				{ 42u, 1u }, 100u, HitZone::Torso, target.posCm - half, target.posCm + half, target.radiusCm, true } };
			SwingHitImmunity<> immunity;
			immunity.setCapacity( config.maxSwingImmunityEntries );
			std::array<SweptHitResult, 4> hits{};
			Struck out;
			if ( sweepWeaponHitbox( poseAt( swing, swing.fromYawDeg ), poseAt( swing, swing.toYawDeg ), strike, swing.dtSec,
									hurtboxes, immunity, hits, config.defaultSweepSubsteps ) ) {
				const SweptHitResult& hit = hits[0];
				out = { true, hit.toi, hit.bladeFraction01, hit.worldHitPosCm, hit.impactNormal, hit.weaponVelMps };
			}
			return out;
		} )
		.sweep( "target.posCm.x", 5., 110. );

	bind.at( "OrraMetal/Engine/Combat/CombatInspector.hpp", "Frame data and balance audit of a move set" )
		.config<CombatInspectorConfig>()
		.input<Authored>()
		.limit( "startupFrames", 0, 30 )
		.limit( "activeFrames", 1, 20 )
		.limit( "totalFrames", 2, 90 )
		.limit( "blockstunFrames", 0, 60 )
		.limit( "parryFrames", 1, 19 )
		.answer( []( const Authored& in, const CombatInspectorConfig& config ) {
			MoveStrikeProfile strike;
			strike.baseDamage = in.baseDamage;
			strike.hitstunFrames = uint16_t( in.hitstunFrames );
			strike.blockstunFrames = uint16_t( in.blockstunFrames );
			MotionWarpWindow warp;
			warp.frames = { 0u, uint16_t( std::max( 1u, in.startupFrames ) ) };
			warp.maxStrideStretch = in.maxStrideStretch;
			const uint32_t activeTo = in.startupFrames + in.activeFrames;
			ActionMoveBuilder slash( 1u, "Slash", in.totalFrames );
			if ( in.startupFrames )
				slash.windup( 0u, in.startupFrames );
			slash.activeHitbox( in.startupFrames, activeTo, 0u )
				.cancelBranch( in.cancelFromFrame, in.cancelToFrame, 1u )
				.recovery( activeTo, in.totalFrames )
				.strike( strike )
				.motionWarp( warp )
				.branchOnAction( watched[0], 1u, 1u, 1u );
			ActionMoveSet moves;
			(void)moves.registerMove( slash.buildResource( Uuid{} ) );
			(void)moves.registerMove( ActionMoveBuilder( 2u, "Deflect", 20u )
										  .parryDeflect( 1u, 1u + in.parryFrames )
										  .recovery( 1u + in.parryFrames, 20u )
										  .buildResource( Uuid{} ) );
			const BalanceAuditReport report = CombatBalanceAuditor( config ).auditMoveSet( moves );
			Audited out;
			out.advantageOnHit = report.frameData.front().advantageOnHit;
			out.advantageOnBlock = report.frameData.front().advantageOnBlock;
			out.dps = report.frameData.front().dps;
			out.errorCount = uint32_t( report.errorCount() );
			out.findings = report.findings;
			for ( const MoveFrameDataRow& row : report.frameData )
				out.frameData.push_back( { row.name, row.startupFrames, row.activeFrames, row.recoveryFrames, row.totalFrames,
										   row.advantageOnHit, row.advantageOnBlock, row.parryWindowFrames,
										   row.cancelWindowFrames, row.damagePerHit, row.posturePerHit, row.dps } );
			return out;
		} )
		.sweep( "hitstunFrames", 0, 45 );
} };

} // namespace
