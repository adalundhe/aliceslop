#pragma once

// Hundreds of fights at once, without pictures, to see how long they last and whether the enemies behave.

#include "Bench.hpp"
#include "Engine/AI/AiArenaHarness.hpp"

#include <algorithm>
#include <cmath>

namespace orra::bench {

class ArenaLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return {
			"arena", "Fight arena",
			"the headless arena: a batch of fights between one player and a squad, with the faults it watches "
			"for.",
			"OrraMetal/Engine/AI/AiArenaHarness.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.choice( "scenario", scenario_,
					  { "SquadSkirmish", "StealthPatrol", "BossDuel", "MoraleRoutAndRally" },
					  "The kind of fight." );
		knobs.whole( "fights", fights_, 8, 1024, "How many to run. Each starts from a number of its own." );
		knobs.whole( "seed", seed_, 0, 1'000'000,
					 "The number they all start from. The same one gives the same fights." );
		knobs.whole( "enemies", enemies_, 1, int64_t( ::engine::ai::kArenaMaxAgentsPerEncounter ),
					 "How many the player faces." );
		knobs.number( "enemyLife", enemyLife_, 1., 2000., "Each enemy's life." );
		knobs.number( "enemyDamage", enemyDamage_, 0., 200., "What one of their attacks takes." );
		knobs.number( "enemySpeedMps", enemySpeed_, .5, 12., "How fast they move." );
		knobs.number( "playerLife", playerLife_, 1., 2000., "The player's life." );
		knobs.number( "playerDps", playerDps_, 0., 500., "What the player takes off in a second." );
		knobs.number( "playerSpeedMps", playerSpeed_, .5, 12., "How fast the player moves." );
		knobs.number( "attackRangeM", range_, .5, 12., "How near an attack must be." );
		knobs.number( "staggerSeconds", stagger_, 0., 3.,
					  "The wait between one enemy's turn to attack and the next." );
		knobs.whole( "attackTogether", together_, 1, 8, "How many may attack at once." );
	}

	void changed() override {
		using namespace ::engine::ai;
		AiArenaHarnessConfig rules;
		rules.maxSimultaneousAttacks = uint32_t( together_ );
		AiArenaHarness arena( rules );
		ArenaEncounterSpec fight;
		fight.scenario = scenario_ == "StealthPatrol"		 ? ArenaScenarioKind::StealthPatrol
						 : scenario_ == "BossDuel"			 ? ArenaScenarioKind::BossDuel
						 : scenario_ == "MoraleRoutAndRally" ? ArenaScenarioKind::MoraleRoutAndRally
															 : ArenaScenarioKind::SquadSkirmish;
		fight.enemyCount = uint32_t( enemies_ );
		fight.enemyMaxHp = float( enemyLife_ );
		fight.enemyAttackDamage = float( enemyDamage_ );
		fight.enemyMoveSpeedMps = float( enemySpeed_ );
		fight.playerMaxHp = float( playerLife_ );
		fight.playerDps = float( playerDps_ );
		fight.playerMoveSpeedMps = float( playerSpeed_ );
		fight.attackRangeM = float( range_ );
		fight.tokenStaggerSec = float( stagger_ );
		// One thread: the bench shares the machine with the game.
		report_ =
			arena.runBatch( uint32_t( fights_ ), uint64_t( seed_ ) * 0x9e3779b97f4a7c15ull + 1u, fight, 1u );
		lengths_.clear();
		spare_.clear();
		for ( const ArenaEncounterOutcome& each : arena.lastOutcomes( uint32_t( fights_ ) ) ) {
			lengths_.push_back( each.timeToKillSec );
			if ( each.winner == ArenaWinner::Player )
				spare_.push_back( each.playerRemainingHp );
		}
		std::sort( lengths_.begin(), lengths_.end() );
		std::sort( spare_.begin(), spare_.end() );
	}

	void results( Json& out ) const override {
		const auto percent = [this]( uint32_t count ) {
			return rounded( report_.totalEncounters ? 100. * count / report_.totalEncounters : 0., 10. );
		};
		// The share of fights that are over by each moment: how steep it is says how alike they are.
		Curve over{ "Over by then", {} };
		for ( size_t i = 0; i < lengths_.size(); i += std::max<size_t>( 1, lengths_.size() / 60 ) )
			over.points.push_back( { lengths_[i], double( i + 1 ) / double( lengths_.size() ) } );
		if ( !lengths_.empty() )
			over.points.push_back( { lengths_.back(), 1. } );
		Json charts =
			Json::array().push( chart( "How long a fight lasts", "Seconds", "Share over", { over } ) );
		if ( spare_.size() > 1 ) {
			Curve left{ "Life left", {} };
			for ( size_t i = 0; i < spare_.size(); i += std::max<size_t>( 1, spare_.size() / 60 ) )
				left.points.push_back( { double( i ) / double( spare_.size() - 1 ), spare_[i] } );
			charts.push( chart( "Life left after a win, closest first", "Share of wins", "Life", { left } ) );
		}
		Json faults = Json::object()
						  .set( "stuck", report_.stuckCount )
						  .set( "dithering", report_.oscillatingCount )
						  .set( "allAtOnce", report_.dogpileCount )
						  .set( "neverAttacks", report_.pacingStallCount )
						  .set( "runsAndReturns", report_.brokenRallyCount )
						  .set( "brokenNumbers", report_.nonFiniteCount );
		out.set( "playerWinsPercent", percent( report_.playerWins ) )
			.set( "enemyWinsPercent", percent( report_.aiWins ) )
			.set( "drawsPercent", percent( report_.draws ) )
			.set( "unfinishedPercent", percent( report_.timeouts ) )
			.set( "halfOverBySeconds", rounded( report_.p50TtkSec, 100. ) )
			.set( "mostOverBySeconds", rounded( report_.p90TtkSec, 100. ) )
			.set( "faultyPercent", percent( report_.totalDefectEncounters ) )
			.set( "faults", std::move( faults ) )
			.set( "timesRealTime", rounded( report_.realtimeMultiplier, 1. ) )
			.set( "charts", std::move( charts ) );
	}

private:
	std::string scenario_ = "SquadSkirmish";
	int64_t fights_ = 256, seed_ = 1, enemies_ = 4, together_ = 2;
	double enemyLife_ = 45., enemyDamage_ = 11., enemySpeed_ = 4.2, playerLife_ = 100., playerDps_ = 26.,
		   playerSpeed_ = 4.8, range_ = 2.2, stagger_ = .4;
	::engine::ai::ArenaBatchReport report_;
	std::vector<double> lengths_, spare_;
};

} // namespace orra::bench
