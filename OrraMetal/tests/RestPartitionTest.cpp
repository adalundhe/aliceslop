// Standalone owner clock. Define ORRA_REST_CHECKPOINT with CastTest linkage
// and run from the project root to exercise the real ORCP reader and writer.
#include "Game/Characters/Locomotion/Recovery.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
#ifdef ORRA_REST_CHECKPOINT
#include "Game/Enemies/Cast.hpp"
#include "Game/Enemies/Procession.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#endif

namespace {
using namespace orra;
using combat::Effect;
using impact::Injuries;
using impact::Record;

void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}

Record checkpoint( const Injuries& body, uint32_t version ) {
	Recovery state;
	state.damage = body.snapshot();
	check( state.valid() && state.damage.residual < 65536 && version == ( state.damage.residual ? 8u : 7u ),
		   "Unexpected checkpoint phase" );
#ifdef ORRA_REST_CHECKPOINT
	namespace fs = std::filesystem;
	auto folder = ( fs::temp_directory_path() / "orra-rest-XXXXXX" ).string();
	if ( !::mkdtemp( folder.data() ) )
		throw std::runtime_error( "Missing private checkpoint directory" );
	struct Scratch {
		fs::path folder;
		~Scratch() {
			std::error_code ec;
			fs::remove_all( folder, ec );
		}
	} scratch{ folder };
	const auto file = ( scratch.folder / "rest.orcp" ).string();
	struct Ledger {
		Cast cast;
		Procession world;
		Ledger() { cast.load(); }
	};
	static Ledger ledger;
	ledger.cast.save( file, &ledger.world, TravelState{ { 2690, 3370, 0 }, 0 }, &state );
	std::ifstream data( file, std::ios::binary );
	check( data.seekg( 4 ).get() == int( version ) &&
			   fs::file_size( file ) == ( version == 8 ? 51896u : 51892u ),
		   "Changed ORCP wire format" );
	std::optional<Recovery> restored;
	check( ledger.cast.restore( file, &ledger.world, &restored ) && restored == state, "Checkpoint mismatch" );
	return restored->damage;
#else
	// Rebuild only the persisted fields. A copied Injuries would also carry
	// the unpersisted rounding compensation and the previous rest decision.
	Record saved;
	const auto& v = state.damage.vitals;
	saved.vitals = { v.life, v.reclaim, v.reclaimTicks, v.quietTicks, v.remaining };
	if ( version == 8 )
		saved.residual = state.damage.residual;
	check( saved == state.damage, "Lost persisted fields" );
	return saved;
#endif
}

void expiry( Effect effect, uint32_t loss, float duration, uint32_t expected ) {
	Record seed;
	seed.vitals.lose( loss, effect, false );
	Injuries whole( seed ), split( seed );
	whole.setResting( false );
	split.setResting( false );
	// The final 1/32 s spans 3.75 local units. Once no work is due, none
	// of the subsequent fraction is available to a newly resting owner.
	whole.advance( duration + .03125f );
	split.advance( duration );
	for ( unsigned i = 0; i < 15; ++i )
		split.advance( 1.f / 480 );
	check( whole.vitals().life == expected && !whole.awake() && std::isinf( whole.nextVitalChange() ) &&
			   !whole.snapshot().residual && whole.snapshot() == split.snapshot() &&
			   whole.digest() == split.digest(),
		   "Pressure banked the fraction after expiry" );
	Injuries replay( checkpoint( whole, 7 ) );
	replay.setResting( false );
	for ( auto* body : { &whole, &split, &replay } ) {
		body->advance( 1.f );
		body->setResting( true );
		body->advance( 1.f / 480 );
		check( body->vitals().life == expected && body->snapshot().residual == 16384,
			   "Early gain after pressure" );
		body->advance( 1.f / 240 );
		body->advance( 1.f / 480 );
		check( body->vitals().life == expected + 3 && !body->snapshot().residual, "Missed first quiet unit" );
	}
	check( whole.digest() == split.digest() && replay.digest() == whole.digest(), "Replay diverged" );
}

void rounding() {
	Record seed;
	seed.vitals.life = 7000;
	seed.vitals.remaining[0] = 1;
	Injuries a( seed ), b( seed );
	a.setResting( false );
	b.setResting( false );
	// Both schedules last 1/72 s. The first rounds twice across expiry.
	a.advance( 1.f / 144 );
	a.advance( 1.f / 144 );
	b.advance( 1.f / 120 );
	b.advance( 1.f / 180 );
	check( a.vitals().life == 6998 && a.digest() == b.digest() && a.snapshot() == b.snapshot(),
		   "Expiry retained subunit rounding compensation" );
}

void earned() {
	Record seed;
	seed.vitals.lose( 1000, Effect::Poison, false );
	Injuries active( seed );
	active.advance( 6.03125f );
	check( active.vitals().life == 7569 && active.snapshot().residual == 49152, "Lost active time" );
	active.setResting( false );
	Injuries replay( checkpoint( active, 8 ) );
	replay.setResting( false );
	for ( auto* body : { &active, &replay } ) {
		body->advance( 2.f );
		body->setResting( true );
		body->advance( 1.f / 480 );
		check( body->vitals().life == 7572 && !body->snapshot().residual, "Explicit pause lost earned time" );
	}
	check( active.digest() == replay.digest(), "Recovered checkpoint diverged" );
}
} // namespace

int main() try {
	expiry( Effect::Poison, 1000, 6.f, 7560 );
	expiry( Effect::None, 1000, 4.f, 9000 );
	expiry( Effect::Vampirism, 10000, 12.f, 3 );
	rounding();
	earned();
	std::puts( "No pressure credit at expiry. Earned resting phase and checkpoint digest preserved." );
	return 0;
} catch ( const std::exception& error ) {
	std::fprintf( stderr, "%s\n", error.what() );
	return 1;
}
