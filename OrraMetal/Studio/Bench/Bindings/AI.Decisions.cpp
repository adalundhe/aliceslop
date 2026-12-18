// AI, decisions: utility choice with hysteresis, an opponent's habits, bounded lookahead and small neural policies.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/TinyNeuralAI.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace engine::ai;

namespace {

// --- Utility -----------------------------------------------------------------------------------------

// The three actions of the engine's test, each scored by one axis through a straight line.
constexpr uint16_t attackId = 10, flankLeftId = 11, flankRightId = 12;

[[nodiscard]] UtilityActionSet threeActions( const UtilityAdaptiveAiConfig& config ) {
	UtilityActionSet set{};
	set.configureLimits( config );
	const auto add = [&]( uint16_t id, uint16_t goal, UtilityCounterTag tag, uint16_t axis ) {
		UtilityActionDef action{};
		action.configureLimits( config );
		action.actionId = id;
		action.htnGoalId = goal;
		action.counterTag = tag;
		action.addConsideration( axis, ResponseCurve::linear( 1.f, 0.f, 0.f ) );
		set.addAction( action );
	};
	add( attackId, 500, UtilityCounterTag::Feint, 0 );
	add( flankLeftId, 501, UtilityCounterTag::FlankLeft, 1 );
	add( flankRightId, 502, UtilityCounterTag::FlankRight, 2 );
	return set;
}

// What each action's axis reads: pressure on the target, and how open each flank is.
struct Axes {
	float pressure01 = .62f, flankLeftOpen01 = .60f, flankRightOpen01 = .30f;
};

[[nodiscard]] UtilityAxisContext axesOf( const Axes& in ) {
	UtilityAxisContext out{};
	out.set( 0, in.pressure01 );
	out.set( 1, in.flankLeftOpen01 );
	out.set( 2, in.flankRightOpen01 );
	return out;
}

struct Selector {
	UtilityScorer scorer;
	UtilityActionSet set;
	UtilitySelectorState state{};
	UtilityDecision decision{};

	explicit Selector( const UtilityAdaptiveAiConfig& config ) : scorer( config ), set( threeActions( config ) ) {}
};

struct Chosen {
	uint16_t actionId = 0, htnGoalId = 0;
	float finalScore = 0.f, rawScore = 0.f;
	bool switched = false, valid = false;
	float holdElapsedSec = 0.f;
	uint32_t switchCount = 0;
	// What it was weighed against: each action's own score, before the current one's hysteresis and momentum.
	float attackScore = 0.f, flankLeftScore = 0.f, flankRightScore = 0.f;
};

// What the player is seen to do, as how often a second.
struct Player {
	float dodgeLeftPerSec = 0.f, dodgeRightPerSec = 0.f, parryEarlyPerSec = 0.f, guardHoldPerSec = 0.f;
	float healUsePerSec = 0.f, rangedAttackPerSec = 0.f, distanceM = 2.f;
	bool newEncounter = false;
	float carryOver01 = .2f;
};

struct Watching {
	OpponentHabitModel habit{};
	UtilityScorer scorer;
	UtilityActionSet set;
	// Observations not yet made at the rates given.
	std::array<float, 6> owed{};
	bool before = false;

	explicit Watching( const UtilityAdaptiveAiConfig& config ) : scorer( config ), set( threeActions( config ) ) {
		habit.resetForNewEncounter( 100 );
	}
};

struct Adapted {
	TacticalCounterModifiers counters;
	uint32_t encounterId = 0, observationCount = 0;
	float confidence01 = 0.f, dodgeLeftEma = 0.f, dodgeActivityEma = 0.f, parrySpamEma = 0.f, parryEarlyBiasEma = 0.f;
	float healRateEma = 0.f, guardHeavyEma = 0.f;
	// The test's choice between two equally open flanks, made with the counters as they stand.
	uint16_t tieBreakActionId = 0;
	float flankLeftScore = 0.f, flankRightScore = 0.f;
};

struct Curve {
	ResponseCurveKind kind = ResponseCurveKind::Logistic;
	float slope = 10.f, exponent = 2.f, xShift = .5f, yShift = 0.f;
	float x01 = .5f;
};

struct Evaluated {
	// The scalar evaluation and the four-wide one the batch scorer uses, which the test holds to 2e-4.
	float scalar = 0.f, fourWide = 0.f;
};

// --- Lookahead ---------------------------------------------------------------------------------------

// The engine's test: the agent at the origin, an opponent along x behind a cover 0.7 m in front of them, or in
// the open ready to parry.
struct Duel {
	float opponentDistanceM = 4.2f, coverProtection01 = .72f;
	bool opponentInCover = true, coverDestructible = true, opponentParryReady = false;
	float selfHp01 = .9f, selfPosture01 = .9f, selfStamina01 = .9f;
	float opponentHp01 = .55f, opponentPosture01 = .75f, opponentStamina01 = .8f;
	uint32_t plyDepth = 3;
	uint64_t seed = 0xCAFE1234ull;
};

[[nodiscard]] AbstractEncounterState sceneOf( const Duel& in ) {
	AbstractEncounterState scene{};
	scene.unitCount = 2;
	scene.coverCount = in.opponentInCover ? 1 : 0;
	scene.activeAiIdx = 0;
	scene.primaryOpponentIdx = 1;
	scene.meleeTokens = 1;
	scene.heavyTokens = 1;
	scene.covers[0] = AbstractCover{ in.opponentDistanceM - .7f, 0.f, -1.f, 0.f, 1.f, in.coverProtection01, 1u,
									 uint8_t( in.coverDestructible ? 1 : 0 ), 0u };
	scene.units[0] = AbstractUnit{ 0.f, 0.f, 0.f, in.selfHp01, in.selfPosture01, in.selfStamina01, 0.f, 0.f, 0u,
								   kNoCoverSlot, uint8_t( AbstractUnit::kFlagAlive | AbstractUnit::kFlagHasToken ), 0u };
	scene.units[1] = AbstractUnit{ in.opponentDistanceM,
								   0.f,
								   kLookaheadPi,
								   in.opponentHp01,
								   in.opponentPosture01,
								   in.opponentStamina01,
								   0.f,
								   0.f,
								   1u,
								   in.opponentInCover ? uint8_t( 0 ) : kNoCoverSlot,
								   uint8_t( AbstractUnit::kFlagAlive | ( in.opponentParryReady ? AbstractUnit::kFlagParryReady : 0 ) ),
								   0u };
	return scene;
}

struct Considered {
	TacticalAction action{};
	bool legal = false;
	float greedyValue = 0.f, alphaBetaValue = 0.f, mctsMeanValue = 0.f;
	uint32_t mctsVisits = 0;
};

struct Looked {
	TacticalAction greedyBest{}, alphaBetaBest{}, mctsBest{};
	float greedyValue = 0.f, alphaBetaValue = 0.f, mctsValue = 0.f;
	uint32_t mctsVisits = 0, mctsNodesUsed = 0;
	std::vector<Considered> actions;
};

// --- Neural policies ---------------------------------------------------------------------------------

// No policy comes trained with the engine, so the weights are drawn as its test draws them: from a seed, by
// the test's own generator, at the test's scales times `weightScale`.
struct Weights {
	uint64_t seed = 0x20261216ull;
	float weightScale = 1.f;
	uint32_t hiddenWidth = 64;
};

struct Seeded {
	uint64_t seed = 0x20261216ull;
	float weightScale = 1.f;
	// The test's GRU is 32 wide, as wide as the fixed hidden state the footwork call takes.
	uint32_t gruWidth = 32;
};

class Draw {
public:
	explicit Draw( uint64_t seed ) : state_( seed ) {}
	[[nodiscard]] std::vector<float> many( size_t count, float scale ) {
		std::vector<float> out( count );
		for ( float& value : out ) {
			state_ += 0x9E3779B97F4A7C15ull;
			uint64_t z = state_;
			z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
			z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBull;
			z ^= z >> 31u;
			value = -scale + float( double( z >> 11u ) * ( 1. / double( 1ull << 53u ) ) ) * 2.f * scale;
		}
		return out;
	}

private:
	uint64_t state_;
};

void refuseUnless( const NeuralPolicyBuilder& builder ) {
	if ( !builder.ok() )
		throw std::invalid_argument(
			"NeuralPolicyBuilder refused the layers, as it does past max_neural_width, max_neural_layers or max_gru_hidden_dim" );
}

struct Policies {
	Fp32ReferencePolicy reference;
	NeuralPolicyResource int8, fp16;
	TinyNeuralEngine engine;

	explicit Policies( const TinyNeuralAiConfig& config ) : engine( config ) {}
};

struct Compared {
	uint32_t output = 0;
	float reference = 0.f, int8 = 0.f, fp16 = 0.f;
};

struct Inferred {
	float referenceOut0 = 0.f, int8Out0 = 0.f, fp16Out0 = 0.f;
	CombatFootworkAction footwork;
	uint32_t int8Bytes = 0, fp16Bytes = 0;
	std::vector<Compared> outputs;
};

// The FP32 reference and the INT8 policy each keep a hidden state of the GRU's own width; a second INT8 run keeps
// the fixed 32-wide `GruHiddenState`, as the engine's footwork call has to.
struct Recurrent {
	Fp32ReferencePolicy reference;
	NeuralPolicyResource int8;
	TinyNeuralEngine engine;
	DynamicGruHiddenState referenceHidden, int8Hidden;
	GruHiddenState fixedHidden{}, footworkHidden{};
	std::array<float, 8> referenceOut{}, int8Out{}, int8FixedOut{};
	CombatFootworkAction footwork{};

	Recurrent( const TinyNeuralAiConfig& config, uint32_t width )
		: engine( config ), referenceHidden( width ), int8Hidden( width ) {}
};

struct Paired {
	uint32_t output = 0;
	float reference = 0.f, int8 = 0.f, int8FixedState = 0.f;
};

struct Remembered {
	float referenceOut0 = 0.f, int8Out0 = 0.f, int8FixedStateOut0 = 0.f, referenceOut1 = 0.f, int8Out1 = 0.f;
	float referenceHidden0 = 0.f, int8Hidden0 = 0.f, referenceHidden1 = 0.f, int8Hidden1 = 0.f;
	CombatFootworkAction footwork;
	uint32_t int8Bytes = 0, fixedStateFloats = 0;
	std::vector<Paired> outputs;
};

// A held value, then a jump to another: two keys at one time.
void jump( std::vector<orra::bench::Key>& keys, double at, double from, double to ) {
	keys.push_back( { at, from } );
	keys.push_back( { at, to } );
}

const orra::bench::Bound decisions{ []( orra::bench::Bindings& bind ) {
	// The test's ±0.04 flicker between attack and the left flank for five seconds, then the left flank opens
	// decisively at 7 s, then the right flank opens wider at 11 s.
	std::vector<orra::bench::Key> pressure{ { 0., .62 } }, left{ { 0., .60 } };
	for ( int i = 0; i <= 20; ++i ) {
		pressure.push_back( { 1. + .25 * i, i % 2 ? .58 : .63 } );
		left.push_back( { 1. + .25 * i, i % 2 ? .63 : .58 } );
	}
	jump( pressure, 7., .63, .40 );
	jump( left, 7., .58, .92 );
	left.push_back( { 11., .92 } );
	left.push_back( { 11.5, .50 } );

	bind.at( "OrraMetal/Engine/AI/UtilityAdaptiveAI.hpp", "Utility action choice with hysteresis and momentum" )
		.config<UtilityAdaptiveAiConfig>()
		.input<Axes>()
		.make( []( const UtilityAdaptiveAiConfig& config ) { return std::make_unique<Selector>( config ); } )
		.step( []( Selector& selector, const Axes& in, float dt ) {
			selector.decision = selector.scorer.selectAction( selector.set, axesOf( in ), selector.state, dt );
		} )
		.answer( []( const Selector& selector, const Axes& in ) {
			const UtilityAxisContext axes = axesOf( in );
			const UtilityDecision& decision = selector.decision;
			return Chosen{ decision.actionId,
						   decision.htnGoalId,
						   decision.finalScore,
						   decision.rawScore,
						   decision.switched,
						   decision.valid,
						   selector.state.holdElapsedSec,
						   selector.state.switchCount,
						   selector.scorer.scoreAction( selector.set.actionAt( 0 ), axes ),
						   selector.scorer.scoreAction( selector.set.actionAt( 1 ), axes ),
						   selector.scorer.scoreAction( selector.set.actionAt( 2 ), axes ) };
		} )
		.over( "pressure01", pressure )
		.over( "flankLeftOpen01", left )
		.over( "flankRightOpen01", { { 0., .30 }, { 11., .30 }, { 11.5, .95 } } )
		.during( 14., 20. );

	bind.at( "OrraMetal/Engine/AI/UtilityAdaptiveAI.hpp", "Opponent habit model and fairness-capped counters", "Habits" )
		.config<UtilityAdaptiveAiConfig>()
		.input<Player>()
		.limit( "distanceM", .5, 30. )
		.limit( "carryOver01", 0., .35 )
		.make( []( const UtilityAdaptiveAiConfig& config ) { return std::make_unique<Watching>( config ); } )
		.step( []( Watching& watching, const UtilityAdaptiveAiConfig& config, const Player& in, float dt ) {
			if ( in.newEncounter && !watching.before )
				watching.habit.resetForNewEncounter( watching.habit.encounterId + 1, in.carryOver01 );
			watching.before = in.newEncounter;
			watching.habit.tickDecay( dt, config );
			const std::array<std::pair<float, ObservedPlayerAction>, 6> rates{ {
				{ in.dodgeLeftPerSec, ObservedPlayerAction::DodgeLeft },
				{ in.dodgeRightPerSec, ObservedPlayerAction::DodgeRight },
				{ in.parryEarlyPerSec, ObservedPlayerAction::ParryEarly },
				{ in.guardHoldPerSec, ObservedPlayerAction::GuardHold },
				{ in.healUsePerSec, ObservedPlayerAction::HealUse },
				{ in.rangedAttackPerSec, ObservedPlayerAction::RangedAttack },
			} };
			for ( size_t i = 0; i < rates.size(); ++i ) {
				watching.owed[i] += std::max( 0.f, rates[i].first ) * dt;
				for ( ; watching.owed[i] >= 1.f; watching.owed[i] -= 1.f )
					watching.habit.observeAction( rates[i].second, in.distanceM, config );
			}
		} )
		.answer( []( const Watching& watching, const UtilityAdaptiveAiConfig& config ) {
			const OpponentHabitModel& habit = watching.habit;
			const TacticalCounterModifiers counters = habit.computeCounterModifiers( config );
			UtilityAxisContext tie{};
			tie.set( 0, .20f );
			tie.set( 1, .65f );
			tie.set( 2, .65f );
			UtilitySelectorState fresh{};
			const UtilityDecision pick = watching.scorer.selectAction( watching.set, tie, fresh, 0.f, &counters );
			return Adapted{ counters,
							habit.encounterId,
							habit.observationCount,
							habit.confidence01,
							habit.dodgeLeftEma,
							habit.dodgeActivityEma,
							habit.parrySpamEma,
							habit.parryEarlyBiasEma,
							habit.healRateEma,
							habit.guardHeavyEma,
							pick.actionId,
							watching.scorer.scoreAction( watching.set.actionAt( 1 ), tie, &counters ),
							watching.scorer.scoreAction( watching.set.actionAt( 2 ), tie, &counters ) };
		} )
		// Eight seconds of dodging left and parrying early, as the test feeds it; a few heals at range; ten
		// seconds of dodging right instead; then nothing, while it fades; and a new encounter that carries a
		// fifth of it over. Two equal flanks go to the first action listed, so only the dodges to the right
		// move the tie-break.
		.over( "dodgeLeftPerSec", { { 0., 0. }, { 2., 0. }, { 2., 1. }, { 10., 1. }, { 10., 0. } } )
		.over( "parryEarlyPerSec", { { 0., 0. }, { 2., 0. }, { 2., 1. }, { 10., 1. }, { 10., 0. } } )
		.over( "healUsePerSec", { { 0., 0. }, { 14., 0. }, { 14., .5 }, { 20., .5 }, { 20., 0. } } )
		.over( "distanceM", { { 0., 2. }, { 14., 2. }, { 14., 8. }, { 20., 8. }, { 20., 2. } } )
		.over( "dodgeRightPerSec", { { 0., 0. }, { 24., 0. }, { 24., 1. }, { 34., 1. }, { 34., 0. } } )
		.over( "newEncounter", { { 0., 0. }, { 50., 0. }, { 50., 1. } } )
		.during( 64., 10. );

	bind.at( "OrraMetal/Engine/AI/UtilityAdaptiveAI.hpp", "Response curve shapes, scalar and four-wide", "Curves" )
		.input<Curve>()
		.limit( "x01", 0., 1. )
		.answer( []( const Curve& in ) {
			ResponseCurve curve{};
			curve.kind = in.kind;
			curve.slope = in.slope;
			curve.exponent = in.exponent;
			curve.xShift = in.xShift;
			curve.yShift = in.yShift;
			// The piecewise knots of the engine's test.
			curve.knotX = { 0.f, .3f, .7f, 1.f };
			curve.knotY = { .1f, .9f, .4f, 1.f };
			alignas( 16 ) const float xs[4] = { in.x01, in.x01, in.x01, in.x01 };
			alignas( 16 ) float ys[4]{};
			evaluateCurve4( curve, xs, ys );
			return Evaluated{ curve.evaluateScalar( in.x01 ), ys[0] };
		} )
		.sweep( "x01", 0., 1. );

	bind.at( "OrraMetal/Engine/AI/TacticalLookahead.hpp", "Greedy, alpha-beta and MCTS tactical lookahead" )
		.config<TacticalLookaheadConfig>()
		.input<Duel>()
		.limit( "opponentDistanceM", 1., 12. )
		.limit( "plyDepth", 1, 6 )
		.make( []( const TacticalLookaheadConfig& config ) { return std::make_unique<TacticalLookaheadPlanner>( config ); } )
		.answer( []( const TacticalLookaheadPlanner& planner, const Duel& in ) {
			const AbstractEncounterState scene = sceneOf( in );
			const TacticalPlanResult greedy = planner.planGreedy1Ply( scene );
			const TacticalPlanResult alphaBeta = planner.planAlphaBeta( scene, in.plyDepth );
			// One thread: the engine's test holds one and eighteen to the same bits.
			const TacticalPlanResult mcts = planner.planMcts( scene, in.seed, 1u, in.plyDepth );
			Looked out{ greedy.bestAction, alphaBeta.bestAction, mcts.bestAction, greedy.expectedValue, alphaBeta.expectedValue,
						mcts.expectedValue,	   mcts.totalVisits,	 mcts.totalNodesUsed, {} };
			for ( size_t a = 0; a < kTacticalActionCount; ++a )
				out.actions.push_back( { TacticalAction( a ), greedy.actionVisits[a] > 0, greedy.actionMeanValues[a],
										 alphaBeta.actionMeanValues[a], mcts.actionMeanValues[a], mcts.actionVisits[a] } );
			return out;
		} )
		.sweep( "plyDepth", 1., 6. );

	bind.at( "OrraMetal/Engine/AI/TinyNeuralAI.hpp", "INT8 and FP16 policy against its FP32 reference" )
		.config<TinyNeuralAiConfig>()
		.input<CombatFootworkObs>()
		.input<Weights>( "weights" )
		.limit( "weights.weightScale", .01, 8. )
		.limit( "weights.hiddenWidth", 1, 256 )
		.make( []( const TinyNeuralAiConfig& config, const Weights& in ) {
			Draw draw( in.seed );
			const uint16_t width = uint16_t( in.hiddenWidth );
			const float scale = in.weightScale;
			const auto w1 = draw.many( size_t( width ) * 16u, .35f * scale ), b1 = draw.many( width, .15f * scale );
			const auto w2 = draw.many( size_t( width ) * width, .25f * scale ), b2 = draw.many( width, .10f * scale );
			const auto w3 = draw.many( 8u * size_t( width ), .25f * scale ), b3 = draw.many( 8u, .05f * scale );
			auto made = std::make_unique<Policies>( config );
			made->reference.addLayer( { NeuralLayerKind::Dense, NeuralActivation::SiLU, 16u, width, w1, b1 } );
			made->reference.addLayer( { NeuralLayerKind::Dense, NeuralActivation::ReLU, width, width, w2, b2 } );
			made->reference.addLayer( { NeuralLayerKind::Dense, NeuralActivation::Tanh, width, 8u, w3, b3 } );
			const auto build = [&]( uint32_t id, NeuralQuantMode mode ) {
				NeuralPolicyBuilder builder( id, mode, config );
				builder.addDenseLayer( 16u, width, NeuralActivation::SiLU, w1, b1 )
					.addDenseLayer( width, width, NeuralActivation::ReLU, w2, b2 )
					.addDenseLayer( width, 8u, NeuralActivation::Tanh, w3, b3 );
				refuseUnless( builder );
				return builder.build();
			};
			made->int8 = build( 1u, NeuralQuantMode::Int8Symmetric );
			made->fp16 = build( 2u, NeuralQuantMode::Fp16 );
			return made;
		} )
		.answer( []( const Policies& policies, const CombatFootworkObs& in ) {
			std::array<float, 16> observation{};
			in.pack( observation );
			std::array<float, 8> reference{}, int8{}, fp16{};
			policies.reference.evaluate( observation, reference );
			policies.int8.evaluate( observation, int8 );
			policies.fp16.evaluate( observation, fp16 );
			Inferred out{ reference[0],
						  int8[0],
						  fp16[0],
						  policies.engine.evaluateCombatFootwork( policies.int8, in ),
						  uint32_t( policies.int8.memoryFootprintBytes() ),
						  uint32_t( policies.fp16.memoryFootprintBytes() ),
						  {} };
			for ( uint32_t k = 0; k < 8; ++k )
				out.outputs.push_back( { k, reference[k], int8[k], fp16[k] } );
			return out;
		} )
		.sweep( "distToTargetNorm", 0., 1. );

	bind.at( "OrraMetal/Engine/AI/TinyNeuralAI.hpp", "Recurrent GRU footwork policy through an approach", "Recurrent" )
		.config<TinyNeuralAiConfig>()
		.input<CombatFootworkObs>()
		.input<Seeded>( "weights" )
		.limit( "weights.weightScale", .01, 8. )
		.limit( "weights.gruWidth", 2, 128 )
		.make( []( const TinyNeuralAiConfig& config, const Seeded& in ) {
			// The test's recurrent policy: 16 inputs, a GRU (32 wide in the test), as many SiLU, 8 Tanh.
			Draw draw( in.seed );
			const float scale = in.weightScale;
			const uint16_t width = uint16_t( in.gruWidth );
			const size_t gates = 3u * width, joined = 16u + width;
			const auto wg = draw.many( gates * joined, .28f * scale ), bg = draw.many( gates, .10f * scale );
			const auto wd = draw.many( size_t( width ) * width, .30f * scale ), bd = draw.many( width, .08f * scale );
			const auto wo = draw.many( 8u * size_t( width ), .30f * scale ), bo = draw.many( 8u, .05f * scale );
			auto made = std::make_unique<Recurrent>( config, in.gruWidth );
			made->reference.addLayer( { NeuralLayerKind::Gru, NeuralActivation::Tanh, 16u, width, wg, bg } );
			made->reference.addLayer( { NeuralLayerKind::Dense, NeuralActivation::SiLU, width, width, wd, bd } );
			made->reference.addLayer( { NeuralLayerKind::Dense, NeuralActivation::Tanh, width, 8u, wo, bo } );
			NeuralPolicyBuilder builder( 3u, NeuralQuantMode::Int8Symmetric, config );
			builder.addGruLayer( 16u, width, wg, bg )
				.addDenseLayer( width, width, NeuralActivation::SiLU, wd, bd )
				.addDenseLayer( width, 8u, NeuralActivation::Tanh, wo, bo );
			refuseUnless( builder );
			made->int8 = builder.build();
			return made;
		} )
		.step( []( Recurrent& recurrent, const CombatFootworkObs& in, float ) {
			std::array<float, 16> observation{};
			in.pack( observation );
			recurrent.reference.evaluate( observation, recurrent.referenceOut, std::span<float>( recurrent.referenceHidden.h ) );
			recurrent.int8.evaluate( observation, recurrent.int8Out, std::span<float>( recurrent.int8Hidden.h ) );
			recurrent.int8.evaluate( observation, recurrent.int8FixedOut, &recurrent.fixedHidden );
			recurrent.footwork = recurrent.engine.evaluateCombatFootwork( recurrent.int8, in, &recurrent.footworkHidden );
		} )
		.answer( []( const Recurrent& recurrent ) {
			Remembered out{ recurrent.referenceOut[0],
							recurrent.int8Out[0],
							recurrent.int8FixedOut[0],
							recurrent.referenceOut[1],
							recurrent.int8Out[1],
							recurrent.referenceHidden.h[0],
							recurrent.int8Hidden.h[0],
							recurrent.referenceHidden.h[1],
							recurrent.int8Hidden.h[1],
							recurrent.footwork,
							uint32_t( recurrent.int8.memoryFootprintBytes() ),
							uint32_t( recurrent.fixedHidden.h.size() ),
							{} };
			for ( uint32_t k = 0; k < 8; ++k )
				out.outputs.push_back( { k, recurrent.referenceOut[k], recurrent.int8Out[k], recurrent.int8FixedOut[k] } );
			return out;
		} )
		// An opponent closes, swings twice, and backs away.
		.over( "distToTargetNorm", { { 0., .9 }, { 6., .25 }, { 12., .25 }, { 18., .9 } } )
		.over( "closingSpeedNorm", { { 0., 0. }, { 1., .6 }, { 6., .6 }, { 6.5, 0. }, { 12., 0. }, { 12.5, -.6 }, { 18., -.6 }, { 18.5, 0. } } )
		.over( "targetAttackPhase01", { { 0., 0. }, { 7., 0. }, { 8., .9 }, { 9., 0. }, { 10., 0. }, { 11., .9 }, { 12., 0. } } )
		.during( 24., 10. );
} };

} // namespace
