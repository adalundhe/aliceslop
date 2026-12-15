#pragma once
#include "Resources/Generated/CombatVitality.hpp"
#include <limits>
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

namespace orra::combat {
// Values are authored game points and local time units. Never charge a
// muscle, advance a movement or infer an affliction from a particle.
enum class Effect : uint8_t { None, Poison, Vampirism, Curse, Chill, Count };
enum class Guard : uint8_t { Open, Covered, Blocked, Broken, Turned };
struct Outcome {
	uint32_t lost = 0;
	Guard guard = Guard::Open;
	Effect applied = Effect::None;
};

struct Vitality {
	// ORCP 7 measures remaining time in 1/120 seconds. This is a wire
	// unit and a points scale, independent of the physical sample rate.
	static constexpr uint32_t rate = 120, subdivisions = 65536;
	static constexpr const auto& rules = resources::CombatVitality::Standard.data;
	static constexpr uint32_t full = 10000, window = rules.windowUnits, delay = rules.delayUnits;
	static constexpr std::array<uint32_t, 4> durations{ rules.poisonUnits, rules.vampirismUnits,
														rules.curseUnits, rules.chillUnits };
	static_assert( durations.size() + 1 == unsigned( Effect::Count ) );
	// Validate the credit, deadline and aggregate arithmetic before admitting a profile.
	static_assert( window > 0 && delay >= window && window <= UINT32_MAX / full );
	static_assert( rules.openDivisor > 0 && rules.vampirismDivisor > 0 && rules.vampirismCap <= full );
	static_assert( rules.poisonUnits > 0 && rules.vampirismUnits > 0 && rules.curseUnits > 0 &&
				   rules.chillUnits > 0 );
	static_assert( rules.poisonLossPerUnit > 0 && rules.vampirismLossPerUnit > 0 &&
				   uint64_t( full ) + rules.poisonLossPerUnit + rules.vampirismLossPerUnit <= UINT32_MAX );
	static_assert( uint64_t( rules.poisonUnits ) * rules.poisonLossPerUnit +
					   uint64_t( rules.vampirismUnits ) * rules.vampirismLossPerUnit <=
				   UINT32_MAX );
	static_assert( rules.chillGainPerUnit > 0 && rules.chillGainPerUnit <= rules.quietGainPerUnit &&
				   uint64_t( full ) * rules.quietGainPerUnit + full <= UINT32_MAX );
	static constexpr size_t wordCount = 4 + durations.size();
	uint32_t life = full, reclaim = 0, reclaimTicks = 0, quietTicks = 0;
	std::array<uint32_t, durations.size()> remaining{};

	bool operator==( const Vitality& ) const = default;
	void visit( auto&& f ) { fields( *this, f ); }
	void visit( auto&& f ) const { fields( *this, f ); }
	bool valid() const {
		if ( life > full || reclaim > full - life || reclaimTicks > window || quietTicks > delay ||
			 bool( reclaim ) != bool( reclaimTicks ) ||
			 ( reclaim && ( !life || quietTicks != delay - window + reclaimTicks ) ) )
			return false;
		for ( size_t i = 0; i < remaining.size(); ++i )
			if ( remaining[i] > durations[i] )
				return false;
		return true;
	}
	bool affected( Effect e ) const { return e != Effect::None && remaining.at( unsigned( e ) - 1 ) != 0; }
	bool depleted() const { return !life; }
	uint32_t recoverable() const { return reclaim * reclaimTicks / window; }
	// Ordinary reply credit. The bonus depends on actual opposing loss
	// and a matching cleanse spends the opportunity without restoring life.
	uint32_t usableCredit() const { return regainDenied() ? 0 : recoverable(); }

	// Only a new committed hit opens credit, and only for its actual loss.
	// A later hit replaces that opportunity. Refreshes never stack rates.
	uint32_t lose( uint32_t points, Effect effect, bool blocked ) {
		if ( effect >= Effect::Count )
			throw std::invalid_argument( "Invalid contact effect" );
		if ( effect != Effect::None ) {
			const unsigned i = unsigned( effect ) - 1;
			remaining[i] = durations[i];
		}
		const uint32_t amount = std::min( life, points );
		if ( points )
			quietTicks = delay;
		if ( !amount )
			return 0;
		life -= amount;
		reclaim = life ? ( blocked ? amount : amount / rules.openDivisor ) : 0;
		reclaimTicks = reclaim ? window : 0;
		return amount;
	}
	// An acknowledged turn or directed contact can spend this window once.
	// Vampirism adds a limited share of points actually taken from the target.
	struct Gain {
		uint32_t restored = 0;
		Effect cleansed = Effect::None;
	};
	Gain redeem( uint32_t taken, bool turned, Effect resonance ) {
		// Returning a spell of the same kind exchanges the opportunity
		// to regain life for release from just that affliction.
		if ( life && turned && affected( resonance ) ) {
			remaining[unsigned( resonance ) - 1] = 0;
			reclaim = reclaimTicks = 0;
			return { 0, resonance };
		}
		if ( ( !taken && !turned ) || regainDenied() )
			return {};
		const uint32_t bonus =
			affected( Effect::Vampirism ) ? std::min( rules.vampirismCap, taken / rules.vampirismDivisor ) : 0;
		const uint32_t gain = std::min( full - life, recoverable() + bonus );
		life += gain;
		reclaim = reclaimTicks = 0;
		if ( life == full )
			quietTicks = 0;
		return { gain, Effect::None };
	}
	uint32_t reply( uint32_t taken, bool turned, Effect resonance = Effect::None ) {
		return redeem( taken, turned, resonance ).restored;
	}
	// Earliest change of regime. Between deadlines the net rate is
	// constant. Zero means the recipient has no outstanding work.
	uint32_t nextChange( bool resting = true ) const {
		uint32_t next = 0;
		auto due = [&]( uint32_t n ) {
			if ( n && ( !next || n < next ) )
				next = n;
		};
		for ( auto n : remaining )
			due( n );
		due( quietTicks );
		due( reclaimTicks );
		const auto drain = drained( affected( Effect::Poison ), affected( Effect::Vampirism ) );
		if ( drain && life )
			due( ( life + drain - 1 ) / drain );
		if ( !drain && !quietTicks && life < full && ( resting || !life ) ) {
			const uint32_t gain = affected( Effect::Chill ) ? rules.chillGainPerUnit : rules.quietGainPerUnit;
			due( life ? ( full - life + gain - 1 ) / gain : 1u );
		}
		return next;
	}
	// The quiet interval and effects overlap. Aggregate any number of
	// whole steps exactly, including the final draining and chilled tick.
	void advance( uint32_t ticks, bool resting = true ) {
		if ( !ticks )
			return;
		const auto duration = [&]( Effect e ) { return remaining[unsigned( e ) - 1]; };
		const auto poison = duration( Effect::Poison ), hunger = duration( Effect::Vampirism );
		const auto drain = drained( std::min( ticks, poison ), std::min( ticks, hunger ) );
		life -= std::min( life, drain );
		const auto wait = std::max( { quietTicks, poison, hunger } );
		// Once every drain and the quiet delay has ended, permit a
		// single get-up quantum even if the threat still surrounds us.
		// A positive balance never passively refills under pressure.
		if ( ticks > wait && ( resting || !life ) ) {
			const auto steps = std::min( resting ? full : 1u, ticks - wait );
			const auto slow = std::min( steps, std::max( wait, duration( Effect::Chill ) ) - wait );
			life = std::min( full,
							 life + rules.quietGainPerUnit * ( steps - slow ) + rules.chillGainPerUnit * slow );
		}
		auto expire = [=]( auto& value ) { value -= std::min( value, ticks ); };
		for ( auto& n : remaining )
			expire( n );
		expire( quietTicks );
		expire( reclaimTicks );
		if ( !reclaimTicks || !life )
			reclaim = reclaimTicks = 0;
	}

private:
	bool regainDenied() const { return !life || affected( Effect::Curse ); }
	static constexpr uint32_t drained( uint32_t poison, uint32_t hunger ) {
		return rules.poisonLossPerUnit * poison + rules.vampirismLossPerUnit * hunger;
	}
	static void fields( auto& self, auto& f ) {
		f( self.life );
		f( self.reclaim );
		f( self.reclaimTicks );
		f( self.quietTicks );
		for ( auto& value : self.remaining )
			f( value );
	}
};
} // namespace orra::combat
