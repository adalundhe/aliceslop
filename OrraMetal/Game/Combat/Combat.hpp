#pragma once
#include "Game/Combat/CombatSample.hpp"
#include "Game/Combat/CombatMotion.hpp"
#include "Game/Combat/Admission.hpp"
#include "Game/Combat/Authority.hpp"
#include "Game/Combat/SyncedClash.hpp"
#include "Game/Characters/Nell/PlayerIntent.hpp"
#include "Game/Characters/Locomotion/Perception.hpp"
#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::combat {
// One edge per fixed tick. An explicit defence wins simultaneous intents.
// The idle sample cannot request another action, even with a held control.
inline Command read( const PlayerIntent& input, bool parry ) {
	if ( input.tap( ActionKey::GuardLeft ) )
		return Command::HighReturn;
	if ( input.tap( ActionKey::GuardRight ) )
		return Command::SideReturn;
	if ( parry )
		return Command::Return;
	if ( input.tap( ActionKey::Lunge ) )
		return Command::Lunge;
	if ( input.tap( ActionKey::Sweep ) )
		return Command::Sweep;
	if ( input.tap( ActionKey::Point ) )
		return Command::Point;
	if ( input.tap( ActionKey::BackCut ) )
		return Command::BackCut;
	return input.tap( ActionKey::Cut ) ? Command::Cut : Command::None;
}

inline uint8_t heldGuard( const PlayerIntent& input ) {
	return uint8_t( input.down( ActionKey::GuardLeft ) ) |
		   ( uint8_t( input.down( ActionKey::GuardRight ) ) << 1 );
}

// The same interval labels both the motion and the swept contact. All
// boundaries are inclusive simulation ticks. Cost and admission belong to combat policy.
struct Plan {
	int prepare, open, close, release, end;
};
constexpr Plan plan( Command a ) {
	static_assert( SimulationHz == 120 );
	switch ( a ) {
		case Command::Cut:
			return { 21, 26, 41, 56, 78 };
		case Command::BackCut:
			return { 24, 30, 47, 64, 88 };
		case Command::Sweep:
			return { 31, 36, 56, 73, 104 };
		case Command::Lunge:
			return { 22, 31, 48, 67, 98 };
		case Command::Point:
			return { 17, 22, 32, 45, 66 };
		case Command::Return:
			return { 10, 11, 26, 41, 68 };
		case Command::HighReturn:
			return { 13, 14, 29, 43, 74 };
		case Command::SideReturn:
			return { 9, 10, 23, 37, 64 };
		case Command::None:
			return {};
	}
	throw std::invalid_argument( "Unknown combat command" );
}

constexpr uint32_t moveIdOf( Command a ) noexcept {
	return ( a >= Command::Cut && a <= Command::SideReturn ) ? ( uint32_t( a ) - 1u )
															 : ::engine::combat::kInvalidMoveId;
}

constexpr ::engine::input::ActionId actionIdOf( Command a ) noexcept {
	return ( a >= Command::Cut && a <= Command::SideReturn )
			   ? static_cast<::engine::input::ActionId>( uint8_t( a ) )
			   : ::engine::input::kInvalidAction;
}

constexpr const char* moveNameOf( Command a ) noexcept {
	switch ( a ) {
		case Command::Cut:
			return "Cut";
		case Command::BackCut:
			return "BackCut";
		case Command::Sweep:
			return "Sweep";
		case Command::Lunge:
			return "Lunge";
		case Command::Point:
			return "Point";
		case Command::Return:
			return "Return";
		case Command::HighReturn:
			return "HighReturn";
		case Command::SideReturn:
			return "SideReturn";
		case Command::None:
			return "None";
	}
	return "None";
}

// Cancel-channel separation: kLinkBufferChannel marks the directed recovery-tail
// buffering window without early-canceling the active stroke; kCompletionLinkChannel
// holds the follow-up ComboBranch rules (neutral vs hit-confirmed) resolved via
// CombatInputBuffer; kReofferWindowChannel / kReofferBranchChannel govern the
// unanswered HighReturn <-> SideReturn re-offer window.
inline constexpr uint16_t kLinkBufferChannel = 0x0001u;
inline constexpr uint16_t kCompletionLinkChannel = 0x0002u;
inline constexpr uint16_t kReofferWindowChannel = 0x0004u;
inline constexpr uint16_t kReofferBranchChannel = 0x0008u;
inline constexpr int kBufferTicks = 16;
inline constexpr float kBufferTtlSec = ( float( kBufferTicks ) - 0.5f ) * SimulationTick;

constexpr ::engine::combat::ActionTimelineConfig saintOrraTimelineConfig() noexcept {
	::engine::combat::ActionTimelineConfig cfg{};
	cfg.nominalFps = uint32_t( SimulationHz );
	cfg.defaultInputBufferSec = float( kBufferTicks ) * SimulationTick;
	cfg.defaultHitConfirmCancelBonusFrames = 0.0f;
	cfg.maxMovesPerSet = 16u;
	cfg.maxBufferedInputs = uint32_t( ::engine::combat::kMaxBufferedInputs );
	cfg.maxSwingImmunityEntries = uint32_t( ::engine::combat::kMaxSwingImmunityEntries );
	return cfg;
}

// Canonical immutable Decima Resource<ActionMoveData> table at 120 Hz shared across
// all Saint Orra combatants (0 per-actor copy, 0 steady-state heap allocations).
inline const ::engine::combat::ActionMoveSet& saintOrraMoveSet() {
	static const ::engine::combat::ActionMoveSet moves = [] {
		::engine::combat::ActionMoveSet set( saintOrraTimelineConfig() );
		constexpr std::array<Command, 8> allCommands{
			Command::Cut,	Command::BackCut, Command::Sweep,	   Command::Lunge,
			Command::Point, Command::Return,  Command::HighReturn, Command::SideReturn,
		};
		for ( Command cmd : allCommands ) {
			const uint32_t id = moveIdOf( cmd );
			const Plan span = plan( cmd );
			const ActionDemand dem = actionDemand( cmd );
			::engine::combat::ActionMoveBuilder b( id, moveNameOf( cmd ), uint32_t( span.end ),
												   uint32_t( SimulationHz ) );
			b.windup( 0u, uint32_t( span.open ) );

			::engine::combat::ExertionProfile ex{};
			ex.startupCost = dem.cost;
			ex.activeCostPerSec = 0.0f;
			ex.whiffPenalty = 0.0f;
			ex.recoveryBreathRate = 0.0f;
			b.exertion( ex );

			if ( directed( cmd ) ) {
				b.activeHitbox( uint32_t( span.open ), uint32_t( span.close ) + 1u, 0u, 1u );
				b.recovery( uint32_t( span.close ) + 1u, uint32_t( span.end ) );
				b.cancelBranch( uint32_t( span.end - 14 ), uint32_t( span.end ), kLinkBufferChannel );

				::engine::combat::MotionWarpWindow warp{};
				warp.frames = ::engine::combat::FrameSpan{ uint16_t( span.prepare ), uint16_t( span.open ) };
				b.motionWarp( warp );

				const float rootMotionCm =
					simd_length( resources::NellMotion::all[size_t( id )].data.plantCm.xy );
				b.authoredMotion( rootMotionCm, MotionLimits{}.armCm + 90.0f );

				::engine::combat::MoveStrikeProfile sp{};
				sp.modality = cmd == Command::Sweep
								  ? ::engine::combat::HitModality::Sweep
							  : ( cmd == Command::Lunge || cmd == Command::Point )
								  ? ::engine::combat::HitModality::Thrust
								  : ::engine::combat::HitModality::Cut;
				sp.weapon = ::engine::combat::WeaponProfile::armingSword();
				sp.weapon.massKg = 1.63f;
				sp.weapon.effectiveArmCouplingKg = 0.0f;
				b.strike( sp );

				auto addBranch = [&]( Command next, uint8_t prio, bool requireHit ) {
					if ( next == Command::None )
						return;
					b.branchOnAction( actionIdOf( next ), moveIdOf( next ), prio, kCompletionLinkChannel,
									  requireHit );
				};
				addBranch( dem.either, 1u, false );
				addBranch( dem.hitA, 2u, true );
				addBranch( dem.hitB, 2u, true );
			} else {
				b.parryDeflect( uint32_t( span.open ), uint32_t( span.close ) + 1u );
				b.guard( uint32_t( span.open ), uint32_t( span.end ) );
				b.recovery( uint32_t( span.close ) + 1u, uint32_t( span.end ) );
				if ( cmd == Command::HighReturn ) {
					b.cancelBranch( uint32_t( span.close ), uint32_t( span.end ), kReofferWindowChannel );
					b.branchOnAction( actionIdOf( Command::SideReturn ), moveIdOf( Command::SideReturn ), 1u,
									  kReofferBranchChannel, false );
				} else if ( cmd == Command::SideReturn ) {
					b.cancelBranch( uint32_t( span.close ), uint32_t( span.end ), kReofferWindowChannel );
					b.branchOnAction( actionIdOf( Command::HighReturn ), moveIdOf( Command::HighReturn ), 1u,
									  kReofferBranchChannel, false );
				}
			}

			(void)set.registerMove( b.buildResource( resources::CombatAction::all[size_t( id )].uuid ) );
		}
		return set;
	}();
	return moves;
}

struct Admission {
	bool free, equipped, supported;
	float speedCmS, reserve, form, arms, legs;
	uint8_t held = 0;
	const Registry* entities = nullptr;
	Authority authority{};
	bool permits( Command c ) const { return authority.permits( c ) && ready( c, reserve, form, arms, legs ); }
};
// Only the simulation advances this state. The encounter acknowledges a
// defence on a later tick and remains the sole owner of actual impacts.
struct Sequence {
	Sequence() { timeline.configure( saintOrraTimelineConfig() ); }
	Sequence( const Sequence& ) = default;
	Sequence& operator=( const Sequence& ) = default;
	Sequence( Sequence&& ) = default;
	Sequence& operator=( Sequence&& ) = default;

	// A previous defence contributes motion only. Its cue, eligibility,
	// receipt and held authority can never transfer to the next gesture.
	struct Tail {
		Command move{};
		int age = 0, resultAge = 0;
		float side = 0, high = 0, breadth = 0;
	} tail;

	enum class Phase : uint8_t { Rest, Offer, Return, Empty, Interrupted, Play };
	Phase phase = Phase::Rest;
	Command move{}, queued{};
	uint32_t id = 0, stroke = 0;
	int age = 0, resultAge = 0, expires = 0;
	uint64_t observed = 0;
	uint8_t guard = 0;
	uint32_t blockSource = 0;
	// Presentation only. A voluntary guard with no perceived caller
	// never creates an involuntary catch. A later lost id cannot
	// retroactively change how a genuine offer was prepared.
	bool voluntary = false;
	std::optional<Performance> performance;
	const Trajectory& trajectory() const {
		if ( !performance )
			throw std::logic_error( "Missing directed trajectory" );
		return performance->base->data;
	}
	float side = 0, high = 0, breadth = 0;
	float gather = 0, extension = 0, answer = 0, fold = 0, settle = 0, sag = 0, loaded = 0;

	static float unit( float x ) { return ::engine::combat::clamp01( x ); }
	static float ease( float t, float a, float b ) {
		auto x = unit( ( t - a ) / ( b - a ) );
		return x * x * x * ( 10.f + x * ( 6.f * x - 15.f ) );
	}
	static float releaseGather( float t ) { return 1.f - ease( t, 25, 66 ); }
	static float arc( float t, float a, float b, float c, float d ) {
		return ease( t, a, b ) * ( 1.f - ease( t, c, d ) );
	}
	bool active() const { return phase != Phase::Rest; }
	bool awake( Command edge, uint8_t held ) const {
		return active() || edge != Command::None || held || guard || queued != Command::None;
	}
	bool linked() const { return tail.move != Command::None; }
	int rise() const { return plan( move ).prepare + 13; }
	// The next legal offer comes after a completed contact and the
	// receiving phase. Finish blending by that boundary, so repeating
	// a return never builds a history of animation states.
	static constexpr int receiveSteps = 16;
	int handoff() const {
		const auto span = plan( move );
		// An expired H/O offer can change direction before a successful
		// receipt reaches its recovery boundary.
		return std::min( span.close, span.open + receiveSteps );
	}
	// Both trajectories use one age. No separate timer, event stream or
	// advance of outgoing gameplay state during an overlap.
	Sequence outgoing() const {
		Sequence v;
		v.move = tail.move;
		v.side = tail.side;
		v.high = tail.high;
		v.breadth = tail.breadth;
		v.age = tail.age + age;
		v.resultAge = tail.resultAge ? tail.resultAge + age : 0;
		v.phase = v.resultAge ? Phase::Return : Phase::Offer;
		v.envelope();
		return v;
	}
	// Wrist targets need separate endpoint controls. Never feed the
	// trunk's already mixed load into either endpoint a second time.
	Sequence incoming() const {
		auto v = *this;
		v.tail = {};
		v.envelope();
		return v;
	}
	float turnSide() const {
		return linked() ? tail.side + ( side - tail.side ) * ease( age, 0, handoff() ) : side;
	}
	bool parrying() const { return returning( move ); }
	bool live() const {
		if ( move == Command::None || age < 0 )
			return false;
		uint16_t mask = 0u;
		if ( timelineSynced() ) {
			mask = timeline.currentWindowMask();
		} else if ( const auto* mv = saintOrraMoveSet().find( moveIdOf( move ) ) ) {
			mask = mv->windowMaskAtFrame( uint32_t( age ) );
		}
		return ::engine::combat::hasWindowFlag( mask,
												parrying() ? ::engine::combat::ActionWindowKind::ParryDeflect
														   : ::engine::combat::ActionWindowKind::ActiveHitbox );
	}
	const ::engine::combat::ActionTimelineInstance& actionTimeline() const noexcept { return timeline; }
	::engine::combat::MotionWarpResult evaluateMotionWarp( ::engine::combat::MotionWarpQuery q ) const {
		return timeline.evaluateCurrentWarp( saintOrraMoveSet(), q, saintOrraTimelineConfig() );
	}
	uint32_t eligible() const { return phase == Phase::Offer && live() ? id : 0; }
	bool acknowledged( const Perception& cue ) const {
		return eligible() && cue.target == id && cue.reply.returnedBy( id ) && cue.reply.serial() > observed &&
			   !cue.contact && !cue.press;
	}
	// Only the first pose after credit may take a new load. Losing
	// stance interrupts the offer without erasing a confirmed contact.
	bool received( const Perception& cue ) const {
		if ( resultAge != 1 || cue.target != id || !cue.reply.returnedBy( id ) ||
			 cue.reply.serial() != observed )
			return false;
		return phase == Phase::Return ||
			   ( phase == Phase::Interrupted && cue.guardImpact.serial == observed && cue.guardImpact.broken );
	}
	Sample sample() const { return { move, stroke, phase == Phase::Play && live(), guard }; }
	float clearance() const {
		return phase == Phase::Return ? 1.f - .93f * ease( float( resultAge ), 6, 54 ) : 1.f;
	}
	void visit( const auto& add ) const {
		add( uint8_t( phase ) );
		add( id );
		add( age );
		add( resultAge );
		add( uint32_t( observed ) );
		if ( observed >> 32 )
			add( uint32_t( observed >> 32 ) );
		for ( float v : { side, high, gather, extension, answer, fold, settle, sag, loaded } )
			add( v );
		if ( parrying() )
			add( breadth );
		if ( linked() ) {
			add( uint8_t( tail.move ) );
			add( tail.age );
			add( tail.resultAge );
			add( tail.side );
			add( tail.high );
			add( tail.breadth );
		}
		if ( voluntary )
			add( voluntary );
		if ( guard )
			add( guard );
		if ( blockSource )
			add( blockSource );
		if ( stroke || queued != Command::None || ( move != Command::None && move != Command::Return ) ) {
			add( stroke );
			add( uint8_t( move ) );
			add( uint8_t( queued ) );
			add( expires );
			add( performance && performance->state.landed );
			if ( performance )
				for ( auto byte : performance->base->uuid.bytes )
					add( byte );
		}
	}

	// Return just the cost of a newly accepted gesture. Empty gestures do
	// not acquire active frames by waiting for an exhausted limb to recover.
	float step( const Perception& cue, Command edge, Admission gate ) {
		ORRA_MARK_MODULE_RAN( "Combat/ActionTimeline" );
		const bool blocked = !gate.free || !gate.equipped;
		const bool hit = cue.contact > 0.f || cue.press > 0.f;
		// A receipt belongs to the previous pose. Settle it before a new
		// edge can retire that offer. Early or repeated samples stay spent.
		const bool answered = acknowledged( cue );
		const bool broken = answered && cue.guardImpact.serial == cue.reply.serial() && cue.guardImpact.broken;
		observed = std::max( observed, cue.reply.serial() );
		// Refuse impossible taps without starting an exhaustion gesture
		// or suppressing another held side. A link needs its own surface.
		if ( edge != Command::None && !gate.authority.permits( edge ) )
			edge = Command::None;
		if ( queued != Command::None && !gate.authority.permits( queued ) )
			clearBuffer();
		if ( !answered && reoffer( edge, cue, gate, blocked || hit ) ) {
			Tail old{ move, age, resultAge, side, high, breadth };
			finish();
			tail = old;
		}
		// The publisher settles wear first. Only an already-held side
		// may survive its block. A lingering pressure can maintain that
		// same hold, but cannot initiate a defence or earn another turn.
		const bool pressure =
			hit && blockSource && blockSource == cue.target && !cue.damage.count && cue.blocks.empty();
		// A sustained guard outlives its offer. Judge the committed batch
		// against the prior pose before release, a new edge or fresh effort
		// changes its sides. Pressure alone cannot start an interruption.
		if ( !active() && guard && hit && !cue.blocks.empty() && !cue.blocks.retained( guard ) )
			phase = Phase::Interrupted;
		const uint8_t held = hit ? gate.held & guard : gate.held;
		guard = 0;
		if ( held && !blocked && gate.supported && gate.speedCmS < 172.f && !directed( edge ) &&
			 edge != Command::Return && !directed( queued ) &&
			 ( !active() || ( phase == Phase::Offer && move != Command::Return ) ) ) {
			if ( ( held & 1 ) && gate.permits( Command::HighReturn ) )
				guard |= 1;
			if ( ( held & 2 ) && gate.permits( Command::SideReturn ) )
				guard |= 2;
		}
		if ( hit && !pressure && !cue.blocks.retained( guard ) )
			guard = 0;
		const bool absorbed = hit && guard;
		blockSource = absorbed ? ( pressure ? blockSource : cue.blocks.owner() ) : 0;
		if ( absorbed && phase == Phase::Offer )
			id = 0;
		if ( blocked || hit || broken || ( active() && !gate.supported ) ) {
			clearBuffer();
		} else if ( !active() ) {
			// Advance the Engine CombatInputBuffer TTL while idle.
			(void)timeline.step( SimulationTick, 1.0f, saintOrraMoveSet(), 1.0f );
			if ( queued != Command::None ) {
				if ( timeline.buffer().activeCount() == 0u )
					clearBuffer();
				else if ( expires > 0 )
					--expires;
			}
		} else if ( expires > 0 && --expires == 0 ) {
			clearBuffer();
		}
		if ( active() ) {
			const bool lost = !gate.authority.permits( move );
			if ( phase == Phase::Play && live() && cue.landedStroke == stroke ) {
				performance->state.landed = true;
				timeline.notifyHitConfirmed();
			}
			if ( answered ) {
				// Contact was redirected, even when the load consumed the
				// stance. Only a retained stance can chain another offer.
				timeline.notifyParryConfirmed();
				const V3 clashCm = simd_length_squared( cue.markCm ) > 1.f
									   ? cue.markCm
									   : V3{ 85.f, side * 12.f, 126.f + high * 24.f };
				const float clashYaw = ( clashCm.x * clashCm.x + clashCm.y * clashCm.y > 1.e-4f )
										   ? std::atan2( float( clashCm.y ), float( clashCm.x ) )
										   : 0.f;
				const V3 attackerCm{ clashCm.x + 85.f * std::cos( clashYaw ),
									 clashCm.y + 85.f * std::sin( clashYaw ), 0.f };
				(void)solveSyncedClash( clashCm, clashYaw, V3{}, 0.f, attackerCm,
										clashYaw + 3.14159265358979323846f, 0.5f );
				timeline.stopMove();
				phase = broken ? Phase::Interrupted : Phase::Return;
				guard = 0;
				resultAge = 0;
			} else if ( ( phase == Phase::Play && ( lost || blocked || hit || !gate.supported ) ) ||
						( phase == Phase::Offer &&
						  ( lost || blocked || !gate.supported || gate.speedCmS >= 172.f ||
							( hit && !absorbed ) || ( id && cue.challenger != id ) ) ) ) {
				timeline.stopMove();
				phase = Phase::Interrupted;
				guard = 0;
				resultAge = 0;
			}
			// Only a fresh directed edge in the recovery tail can carry
			// across. Defensive taps are never buffered.
			if ( !blocked && !hit && gate.supported && queued == Command::None && directed( edge ) &&
				 linkWindow() && canLinkBranch( edge ) )
				buffer( edge, true );
			(void)advance();
			return 0.f;
		}
		if ( blocked || absorbed )
			return 0.f;
		if ( !gate.supported ) {
			if ( directed( edge ) && !hit )
				buffer( edge, false );
			return 0.f;
		}
		if ( edge == Command::None )
			edge = queued;
		if ( edge == Command::None )
			return 0.f;
		clearBuffer();
		if ( returning( edge ) && ( ( edge == Command::Return && !cue.challenger ) || gate.speedCmS >= 172.f ) )
			return 0.f;
		if ( hit && directed( edge ) )
			return 0.f;
		const bool fresh = gate.permits( edge );
		if ( fresh && directed( edge ) )
			performance.emplace( bindPhrase( edge, gate.entities ) );
		move = edge;
		if ( parrying() ) {
			id = cue.challenger;
			voluntary = fresh && !hit && !id;
			side = cue.arrival == 0.f ? 1.f : cue.arrival;
			high = unit( 2.4f * cue.overhead );
			breadth = cue.breadth;
			phase = hit ? Phase::Interrupted : fresh ? Phase::Offer : Phase::Empty;
		} else {
			phase = fresh ? Phase::Play : Phase::Empty;
			if ( fresh ) {
				++stroke;
				if ( !stroke )
					++stroke;
			}
		}
		if ( phase == Phase::Offer || phase == Phase::Play )
			(void)timeline.startMove( moveIdOf( move ), saintOrraMoveSet() );
		else
			timeline.stopMove();
		return advance();
	}

private:
	::engine::combat::ActionTimelineInstance timeline{};

	bool timelineSynced() const noexcept {
		return !timeline.isIdle() && timeline.currentMoveId() == moveIdOf( move ) && age >= 0 &&
			   timeline.currentFrame() == uint32_t( age );
	}
	// After receiving the previous impulse a new edge may address any
	// visible caller. It buys a full new preparation, never another live
	// interval for the previous offer. An unanswered change of side is
	// narrower and stays with its original caller.
	bool reoffer( Command edge, const Perception& cue, Admission gate, bool blocked ) const {
		if ( !returning( edge ) || !parrying() || blocked || !gate.supported || gate.speedCmS >= 172.f || !id ||
			 !cue.challenger || cue.challenger != cue.target || !gate.permits( edge ) )
			return false;
		if ( phase == Phase::Return )
			return resultAge >= receiveSteps;
		if ( phase != Phase::Offer || cue.challenger != id || age < 0 )
			return false;
		const auto* mv = saintOrraMoveSet().find( moveIdOf( move ) );
		if ( !mv )
			return false;
		const uint32_t frame = timelineSynced() ? timeline.currentFrame() : uint32_t( age );
		if ( ( mv->activeCancelChannelsAtFrame( frame, 0.0f ) & kReofferWindowChannel ) == 0u )
			return false;
		::engine::combat::CombatInputBuffer probe;
		(void)probe.pushAction( actionIdOf( edge ), kBufferTtlSec, 1u );
		return probe.resolveAndConsumeBranch( *mv, kReofferBranchChannel, false, false, 1.0f ) >= 0;
	}
	bool linkWindow() const {
		if ( phase == Phase::Play ) {
			const auto* mv = saintOrraMoveSet().find( moveIdOf( move ) );
			if ( !mv || age < 0 )
				return false;
			if ( timelineSynced() ) {
				return ::engine::combat::hasWindowFlag( timeline.currentWindowMask(),
														::engine::combat::ActionWindowKind::CancelBranch ) &&
					   ( mv->activeCancelChannelsAtFrame( timeline.currentFrame(), 0.0f ) &
						 kLinkBufferChannel ) != 0u;
			}
			return ( mv->activeCancelChannelsAtFrame( uint32_t( age ), 0.0f ) & kLinkBufferChannel ) != 0u;
		}
		if ( phase == Phase::Interrupted )
			return resultAge >= 32;
		return false;
	}
	bool canLinkBranch( Command edge ) const {
		if ( phase != Phase::Play || !directed( edge ) )
			return false;
		const auto* mv = saintOrraMoveSet().find( moveIdOf( move ) );
		if ( !mv )
			return false;
		const bool hitConfirmed = timeline.isHitConfirmed() || ( performance && performance->state.landed );
		::engine::combat::CombatInputBuffer probe;
		(void)probe.pushAction( actionIdOf( edge ), kBufferTtlSec, 1u );
		return probe.resolveAndConsumeBranch( *mv, kCompletionLinkChannel, hitConfirmed,
											  timeline.isParryConfirmed(), 1.0f ) >= 0;
	}
	void clearBuffer() noexcept {
		timeline.buffer().clear();
		queued = Command::None;
		expires = 0;
	}
	void buffer( Command next, bool willStepTimelineThisTick ) noexcept {
		timeline.buffer().clear();
		const float ttlSec =
			( float( kBufferTicks ) + ( willStepTimelineThisTick ? 0.5f : -0.5f ) ) * SimulationTick;
		(void)timeline.buffer().pushAction( actionIdOf( next ), ttlSec, 1u );
		queued = next;
		expires = kBufferTicks;
	}
	void finish() {
		Sequence clean;
		clean.stroke = stroke;
		clean.observed = observed;
		clean.guard = guard;
		clean.blockSource = blockSource;
		clean.queued = queued;
		clean.expires = expires;
		clean.timeline.buffer() = timeline.buffer();
		*this = std::move( clean );
	}
	void blendTail() {
		if ( !linked() )
			return;
		if ( age >= handoff() ) {
			tail = {};
			return;
		}
		const auto old = outgoing();
		const float prior = 1.f - ease( age, 0, handoff() );
		auto follow = [&]( float& v, float from ) { v += ( from - v ) * prior; };
		follow( gather, old.gather );
		follow( extension, old.extension );
		follow( fold, old.fold );
		follow( loaded, old.loaded );
		follow( answer, old.answer );
		follow( settle, old.settle );
	}
	float advance() {
		if ( phase == Phase::Offer || phase == Phase::Play ) {
			if ( !timeline.isIdle() && timeline.currentMoveId() == moveIdOf( move ) ) {
				const auto stepOut = timeline.step( SimulationTick, 1.0f, saintOrraMoveSet(), 1.0f );
				if ( stepOut.moveCompleted ) {
					finish();
					return stepOut.exertionDelta;
				}
				age = int( timeline.currentFrame() );
				envelope();
				blendTail();
				return stepOut.exertionDelta;
			}
			++age;
			if ( age >= plan( move ).end ) {
				finish();
				return 0.f;
			}
			envelope();
			blendTail();
			return 0.f;
		}
		(void)timeline.step( SimulationTick, 1.0f, saintOrraMoveSet(), 1.0f );
		++age;
		++resultAge;
		if ( ( phase == Phase::Return && resultAge >= 85 ) ||
			 ( phase == Phase::Interrupted && resultAge >= 46 ) ||
			 ( phase == Phase::Empty && resultAge >= 63 ) ) {
			finish();
			return 0.f;
		}
		envelope();
		blendTail();
		return 0.f;
	}
	void envelope() {
		const float t = age, r = resultAge;
		sag = phase == Phase::Empty			? arc( t, 0, 19, 22, 62 )
			  : phase == Phase::Interrupted ? .78f * arc( r, 1, 13, 16, 45 )
											: 0.f;
		if ( !parrying() )
			return;
		if ( voluntary ) {
			gather = extension = fold = loaded = answer = settle = 0.f;
			return;
		}
		// Keep the original blind-side catch and its existing receipt
		// envelope. The two additional responses have their own targets.
		const bool returned = phase == Phase::Return;
		const float release = phase == Phase::Empty			? 0.f
							  : phase == Phase::Interrupted ? 1.f - ease( r, 0, 30 )
															: 1.f;
		loaded = returned ? arc( r, 0, 14, 16, 38 ) : 0.f;
		answer = returned ? arc( r, 8, 42, 45, 75 ) : 0.f;
		settle = returned ? arc( r, 25, 51, 54, 84 ) : phase == Phase::Offer ? arc( t, 27, 40, 41, 67 ) : 0.f;
		const float retain = returned ? arc( r, 0, 18, 28, 64 ) : 0.f;
		gather = release * ( 1.f - ( 1.f - ease( t, 0, 16 ) * releaseGather( t ) ) * ( 1.f - retain ) );
		extension = release * ( 1.f - ( 1.f - arc( t, 1, 21, 24, 59 ) ) * ( 1.f - .76f * retain ) );
		fold = release * ( 1.f - ( 1.f - arc( t, 0, 20, 25, 64 ) ) * ( 1.f - loaded ) );
	}
};
} // namespace orra::combat
