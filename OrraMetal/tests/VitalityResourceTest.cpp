// Freeze the authored Standard policy against the pre-resource results.
// CastTest owns the ORCP envelope and checksum. No save files are opened here.
#include "Game/Combat/Injuries.hpp"
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
using namespace orra;
using combat::Effect;
using combat::Vitality;
using impact::Injuries;
using impact::Record;
namespace profile = resources::CombatVitality;
constexpr Uuid standard{
	{ 0x9d, 0x86, 0x0d, 0xdd, 0xf5, 0x85, 0x4e, 0xae, 0x98, 0x1e, 0x7b, 0x23, 0x85, 0x3e, 0xcd, 0x54 } };
static_assert( profile::find( standard ) == &profile::Standard && !profile::find( Uuid{} ) );
static_assert( &Vitality::rules == &profile::Standard.data );
static_assert( Vitality::rate == 120 && Vitality::subdivisions == 65536 && Vitality::wordCount == 8 );

void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}

// Literal ORCP 7 words in wire order. ORCP 8 adds a separate residual.
using Words = std::array<uint32_t, 8>;
Words words( const Record& state ) {
	Words result{};
	size_t i = 0;
	state.vitals.visit( [&]( uint32_t v ) { result.at( i++ ) = v; } );
	check( i == result.size(), "Missing vitality word" );
	return result;
}
void resume() {
	Record seed;
	seed.vitals.lose( 2003, Effect::Poison, false );
	for ( auto tag : { Effect::Vampirism, Effect::Curse, Effect::Chill } )
		seed.vitals.lose( 0, tag, false );
	check( words( seed ) == Words{ 7997, 1001, 240, 480, 720, 1440, 960, 600 }, "Initial profile" );
	Injuries live( seed ), whole( seed );
	live.setResting( false );
	whole.setResting( false );
	live.advance( 239.f / 120 );
	live.advance( 1.f / 240 );
	live.advance( 1.f / 480 );
	constexpr Words saved{ 7280, 1001, 1, 241, 481, 1201, 721, 361 };
	const auto before = live.snapshot();
	check( words( before ) == saved && before.residual == 49152 && before.vitals.recoverable() == 4,
		   "Last quarter of credit" );
	Record reloaded;
	size_t i = 0;
	reloaded.vitals.visit( [&]( uint32_t& v ) { v = saved.at( i++ ); } );
	reloaded.residual = 49152;
	check( reloaded == before && reloaded.valid(), "Mixed effect save order" );
	Injuries copy( reloaded );
	copy.setResting( false );
	check( copy.digest() == live.digest() && copy.nextVitalChange() == 1. / 480, "Projected deadline" );
	for ( float dt :
		  { -1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() } ) {
		try {
			copy.advance( dt );
			throw std::logic_error( "Accepted invalid dt" );
		} catch ( const std::invalid_argument& ) {
			check( copy.digest() == live.digest() && copy.snapshot() == before, "Rejected dt changed state" );
		}
	}
	live.advance( 1.f / 480 );
	copy.advance( 1.f / 480 );
	whole.advance( 2.f );
	check( words( copy.snapshot() ) == Words{ 7277, 0, 0, 240, 480, 1200, 720, 360 } &&
			   !copy.snapshot().residual && copy.digest() == live.digest() && copy.digest() == whole.digest(),
		   "Mixed effect credit expiry" );
	// Poison takes 1440 points and Vampirism another 1440. The final
	// draining unit earns no quiet gain. Threat is restored by the owner.
	copy.advance( 10.f );
	live.advance( 4.f );
	live.advance( 6.f );
	check( copy.digest() == live.digest() && words( copy.snapshot() ) == Words{ 5117 } && !copy.awake(),
		   "Split drain expiry" );
	copy.advance( 1.f );
	check( copy.vitals().life == 5117, "Pressure granted passive recovery" );
	copy.setResting( true );
	copy.advance( 1.f / 120 );
	check( copy.vitals().life == 5120, "Quiet owner did not resume" );

	// One 144 Hz interval is 54613 and one third subdivisions. Only the
	// rounded phase is on disk. A second interval can expose that loss.
	Injuries fractional( seed );
	fractional.advance( 1.f / 144 );
	const auto rounded = fractional.snapshot();
	check( rounded.residual == 54613 && words( rounded ) == words( seed ), "Rounded save phase" );
	Injuries restored( rounded );
	check( std::abs( restored.nextVitalChange() - fractional.nextVitalChange() ) <= .5 / ( 120 * 65536 ),
		   "Restore drift exceeded half a subdivision" );
	fractional.advance( 1.f / 144 );
	restored.advance( 1.f / 144 );
	check( restored.vitals() == fractional.vitals() &&
			   std::abs( int( restored.snapshot().residual ) - int( fractional.snapshot().residual ) ) <= 1,
		   "Restore drift exceeded one subdivision" );
}

void repayment() {
	// End pressure just before Chill expires. The next two units must
	// award 1 and 3 respectively even while Curse still denies replies.
	Vitality quiet;
	quiet.lose( 2003, Effect::Chill, false );
	quiet.lose( 0, Effect::Curse, false );
	quiet.advance( 599, false );
	quiet.advance( 2 );
	check( quiet.life == 8001 && quiet.remaining[2] == 359 && !quiet.remaining[3],
		   "Quiet gain across chilled expiry" );
	for ( bool blocked : { false, true } ) {
		Vitality v;
		v.lose( 0, Effect::Vampirism, false );
		v.lose( 2003, Effect::None, blocked );
		v.advance( 239 );
		const unsigned credit = blocked ? 8u : 4u;
		struct Case {
			unsigned taken, bonus;
		};
		for ( auto c :
			  { Case{ 2, 0 }, Case{ 3, 1 }, Case{ 1499, 499 }, Case{ 1500, 500 }, Case{ 10000, 500 } } ) {
			auto trial = v;
			check( trial.reply( c.taken, false ) == credit + c.bonus && !trial.reclaim &&
					   trial.life == 7758 + credit + c.bonus && trial.valid(),
				   "Credit rounding or Vampirism cap" );
		}
		v.lose( 0, Effect::Curse, false );
		const auto prior = v;
		check( !v.reply( 1500, false ) && !v.reply( 0, true, Effect::Chill ) && v == prior,
			   "Curse or mismatched return consumed credit" );
		check( !v.reply( 0, true, Effect::Curse ) && !v.affected( Effect::Curse ) && v.remaining[1] == 1201 &&
				   !v.reclaim && !v.reclaimTicks && v.life == 7758,
			   "Matching return must spend credit and clear only Curse" );
		check( v.reply( 1500, false ) == 500 && v.life == 8258 && v.valid(), "Reused spent credit" );
	}
}
} // namespace

int main() {
	resume();
	repayment();
}
