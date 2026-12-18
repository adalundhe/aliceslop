#include "Game/Runtime/Checkpoint.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Procession.hpp"
#include <cmath>
#include <cstdio>
#include <unistd.h>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace orra;
namespace fs = std::filesystem;

namespace {
void check( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}

struct Scratch {
	fs::path directory;
	Scratch() {
		auto name = ( fs::temp_directory_path() / "orra-checkpoint-XXXXXX" ).string();
		check( ::mkdtemp( name.data() ) != nullptr, "Cannot create checkpoint test directory" );
		directory = name;
	}
	~Scratch() {
		std::error_code error;
		fs::remove_all( directory, error );
	}
};

std::string bytes( const std::string& file ) {
	std::ifstream input( file, std::ios::binary );
	check( input.good(), "Cannot read test checkpoint" );
	return { std::istreambuf_iterator<char>( input ), {} };
}

void failedAsync( const fs::path& path, City& city, Cast& cast ) {
	Rig rig;
	Procession procession;
	cast.step( 0, rig.position, city );
	Checkpoint writer( path.string() );
	// A directory in the position of a regular file forces a real rename failure.
	check( fs::create_directory( path ), "Could not place checkpoint obstruction" );
	writer.stepAsync( rig, cast, procession, true );
	auto& lane = jobs::globalScheduler();
	lane.wait( lane.submitIO( [] {} ) );
	fs::remove( path );
	check( writer.needsService(), "Idle play missed a completed write" );
	bool observed = false;
	try {
		writer.stepAsync( rig, cast, procession );
	} catch ( const std::system_error& ) {
		observed = true;
	}
	check( observed && !fs::exists( path ), "A later checkpoint swallowed failed async I/O" );
	check( writer.needsService(), "Idle play missed a failed write" );
	writer.stepAsync( rig, cast, procession );
	writer.flush();
	check( !writer.needsService(), "A successful retry remained pending" );
	check( !bytes( path.string() ).empty(), "A failed async checkpoint lost its pending victory" );
}

void jump( const std::string& file, City& city, Cast& cast, bool exitInFlight ) {
	Rig rig;
	rig.yaw = .35f;
	Procession procession;
	Checkpoint checkpoint( file );
	cast.step( 0, rig.position, city );
	checkpoint.finish( rig, cast, procession );
	const auto original = bytes( file );
	TravelState lastSupport{ rig.position, rig.yaw };
	int airTicks = 0;
	for ( int tick = 0; tick < 240; ++tick ) {
		rig.stepTick( { .8f, .6f }, false, city, cast, tick == 0 );
		cast.step( 1.f / 120, rig.position, city );
		if ( rig.airborne() && ++airTicks == 1 ) {
			// Inject a real campaign crossing into the ledger. Cast is clean,
			// so only the single victory edge can trigger the landing save.
			Procession::VictoryBits won;
			won.set( 64196 );
			procession.RestoreCampaignVictories( won );
			check( !cast.dirty(), "Unexpected timer or witness save" );
			checkpoint.step( rig, cast, procession, true );

			Checkpoint replay = checkpoint;
			replay = {};
			replay.step( rig, cast, procession, true );
			replay.finish( rig, cast, procession );
			check( !replay.enabled(), "Replay still owns the campaign" );

			bool rejected = false;
			try {
				Checkpoint( file ).finish( rig, cast, procession );
			} catch ( const std::logic_error& ) {
				rejected = true;
			}
			check( rejected, "Invented a resume point for an unobserved takeoff" );
		}
		checkpoint.step( rig, cast, procession );
		if ( rig.airborne() ) {
			check( bytes( file ) == original, "Checkpoint changed during flight" );
			if ( exitInFlight && airTicks == 12 ) {
				checkpoint.finish( rig, cast, procession );
				break;
			}
		} else if ( airTicks )
			break;
		else
			lastSupport = { rig.position, rig.yaw };
	}
	check( airTicks >= 12 && rig.airborne() == exitInFlight, "Jump did not reach the expected boundary" );
	check( simd_length( lastSupport.positionCm.xy ) > 1 &&
			   simd_distance( rig.position.xy, lastSupport.positionCm.xy ) > 1,
		   "Jump did not distinguish spawn, takeoff and travel" );
	const TravelState expected = exitInFlight ? lastSupport : TravelState{ rig.position, rig.yaw };
	Procession loaded;
	std::optional<Recovery> recovery;
	const auto saved = cast.restore( file, &loaded, &recovery );
	check( recovery == rig.recovery(), "Deferred victory saved stale fatigue" );
	check( loaded.victories() == 1 && loaded.CampaignVictories().test( 64196 ), "Lost airborne victory" );
	check( saved && simd_equal( saved->positionCm, expected.positionCm ) &&
			   saved->yawRadians == expected.yawRadians,
		   "Wrong resume position or facing" );
	const auto p = saved->positionCm;
	cast.step( 0, p, city );
	check( city.canStand( p ) && simd_equal( cast.collide( p, p, 28 ), p ),
		   "Unsupported or obstructed resume point" );
}

// Sample travel from the last support and physiology from the exit tick.
// Repeated zero-tick exits must leave both the clock and every reservoir intact.
Rig restart( const std::string& file, Cast& cast, TravelState support, const Recovery& expected ) {
	const auto original = bytes( file );
	Rig rig;
	for ( int pass = 0; pass < 2; ++pass ) {
		Procession loaded;
		std::optional<Recovery> saved;
		const auto travel = cast.restore( file, &loaded, &saved );
		check( travel && simd_equal( travel->positionCm, support.positionCm ) &&
				   travel->yawRadians == support.yawRadians,
			   "Moved the restart point" );
		check( saved == expected, "Lost recovery state on exit" );
		rig = Rig( *saved );
		rig.position = travel->positionCm;
		rig.yaw = travel->yawRadians;
		check( !rig.dashing() && !rig.longJump() && !rig.airborne() && rig.speed == 0 &&
				   rig.supportActivation() == 0 && rig.supportEnergyJ() == 0,
			   "Restarted with live momentum" );
		check( rig.recovery() == expected && rig.breath == expected.breath && rig.flush == expected.skinFlush &&
				   rig.burstReserve() == expected.burst,
			   "Restart changed physiology before the first tick" );
		Checkpoint checkpoint( file );
		checkpoint.step( rig, cast, loaded );
		checkpoint.finish( rig, cast, loaded );
		check( bytes( file ) == original, "Zero-tick save changed campaign bytes" );
	}
	return rig;
}

constexpr V2 ahead{ 1, 0 };
// Let an actual forearm contact age through takeoff. Travel rolls back
// to support on exit. Neither the local loss nor its mark may roll back.
void injured( const std::string& file, City& city, Cast& cast ) {
	impact::Hit hit;
	hit.serial = 1;
	hit.source = 64;
	hit.recipient = impact::nell;
	hit.shape = { impact::Object::Palm, impact::Action::Strike, 24.f, { 25, 18 } };
	hit.contact = { { 2, 0, 104 }, { 1, 0, 0 }, { 6, 2, 0 }, {}, .375f };
	hit.site = { { -3, -24, 103 }, { -1, 0, 0 }, 4 };
	impact::Injuries expected;
	check( expected.receive( hit, { impact::Medium::Skin, 9.f } ).effective(), "Missing contact" );
	Recovery seed;
	seed.damage = expected.snapshot();
	Rig rig( seed );
	Procession procession;
	Checkpoint checkpoint( file );
	TravelState support{ rig.position, rig.yaw };
	cast.step( 0, rig.position, city );
	checkpoint.step( rig, cast, procession );
	int air = 0;
	for ( int tick = 0; tick < 120 && air < 12; ++tick ) {
		rig.stepTick( ahead, false, city, cast, tick == 0 );
		cast.step( 1.f / 120, rig.position, city );
		checkpoint.step( rig, cast, procession );
		expected.advance( 1.f / 120 );
		if ( rig.airborne() )
			++air;
		else
			support = { rig.position, rig.yaw };
	}
	const auto spent = rig.recovery();
	check( air == 12 && spent.burst < seed.burst && spent.damage == expected.snapshot() &&
			   spent.damage.surface.front().age > 0 && spent.damage.parts[4].inhibition > 0,
		   "Missing airborne exertion or injury progression" );
	checkpoint.finish( rig, cast, procession );
	auto resumed = restart( file, cast, support, spent );
	resumed.stepTick( {}, false, city, cast );
	expected.advance( 1.f / 120 );
	check( resumed.recovery().damage == expected.snapshot(), "Injury changed course after restart" );
}

void interrupted( const std::string& file, City& city, Cast& cast, bool link ) {
	Rig rig;
	Procession procession;
	Checkpoint checkpoint( file );
	TravelState support{};
	Recovery atSupport;
	int chargeAge = 0;
	float delay = 0.f;
	int air = 0;
	cast.step( 0, rig.position, city );
	for ( int n = 0; n < 300; ++n ) {
		const float before = rig.burstReserve();
		const bool running = n >= 24;
		rig.stepTick( running ? ahead : V2{}, running, city, cast, link && n == 149, n == 122 );
		cast.step( 1.f / 120, rig.position, city );
		checkpoint.step( rig, cast, procession );
		if ( n == 122 || ( link && n == 149 ) ) {
			delay = rig.recovery().refillDelay;
			check( delay >= .47f, "Missing refill delay at commitment" );
			chargeAge = 0;
		} else
			++chargeAge;
		if ( n == 122 )
			check( rig.dashing() && std::abs( before - rig.burstReserve() - .25f ) < .001f,
				   "Burst never committed" );
		if ( !rig.airborne() ) {
			support = { rig.position, rig.yaw };
			atSupport = rig.recovery();
		}
		if ( ( !link && n == 135 ) || ( link && rig.airborne() && ++air == 12 ) )
			break;
	}
	const auto spent = rig.recovery();
	check( link ? air == 12 && rig.longJump() && !rig.dashing() && spent != atSupport : rig.dashing(),
		   "Exit missed the active movement" );
	// Takeoff is aligned to a support, so the linked preparation may
	// exhaust the delay before the twelfth airborne tick.
	const float left = std::max( 0.f, delay - float( chargeAge ) / 120.f );
	check( std::abs( spent.refillDelay - left ) < 2e-6f, "Delay changed with flight state" );
	check( spent.burstDebt > .19f && spent.breath > 0 && spent.skinFlush > 0 && spent.fuelUsed > 0 &&
			   spent.paths[0].rapidFatigued > 0,
		   "Missing live exertion" );
	checkpoint.finish( rig, cast, procession );
	auto resumed = restart( file, cast, support, spent );
	auto idle = resumed;
	idle.stepTick( {}, false, city, cast );
	const bool locked = left >= 1.f / 120.f;
	check( ( locked ? idle.burstReserve() == spent.burst : idle.burstReserve() > spent.burst ) &&
			   std::abs( idle.recovery().refillDelay - std::max( 0.f, left - 1.f / 120.f ) ) < 2e-6f,
		   "Missing refill delay on restart" );
	resumed.stepTick( ahead, true, city, cast, true );
	check( !resumed.longJump() && std::abs( spent.burst - resumed.burstReserve() - .155f ) < .001f,
		   "Restart gave a free linked jump" );
}

void exhausted( const std::string& file, City& city, Cast& cast ) {
	// Same empty lane as DashTest. Keep actors out of the re-entry gate.
	const Cast clear;
	Rig rig;
	for ( int n = 0; n <= 120 + 3 * 180; ++n ) {
		const bool press = n >= 120 && ( n - 120 ) % 180 == 0;
		rig.stepTick( ahead, true, city, clear, false, press );
		if ( press )
			check( rig.dashing(), "Depletion setup missed a burst" );
	}
	const auto spent = rig.recovery();
	check( spent.burst < .25f && spent.burstDebt > .79f, "Depletion did not reach both refusal gates" );
	Checkpoint( file ).finish( rig, cast, Procession{} );
	auto denied = restart( file, cast, { rig.position, rig.yaw }, spent );
	// Isolate the debt veto by restoring the short reserve in one control.
	auto control = denied.recovery();
	control.burst = 1;
	Rig debtOnly( control );
	control.burstDebt = 0;
	Rig available( control );
	debtOnly.position = available.position = denied.position;
	for ( int n = 0; n < 120 && denied.speed <= 270; ++n )
		for ( auto* r : { &denied, &debtOnly, &available } )
			r->stepTick( ahead, true, city, clear );
	for ( auto* r : { &denied, &debtOnly, &available } ) {
		check( r->speed > 260, "Did not requalify for a dash" );
		auto noInput = *r;
		noInput.stepTick( ahead, true, city, clear );
		r->stepTick( ahead, true, city, clear, false, true );
		if ( r == &available )
			check( r->dashing(), "Control could not dash on restart" );
		else
			check( !r->dashing() && r->digest() == noInput.digest() && r->recovery() == noInput.recovery(),
				   "Refused burst changed post-restart movement or physiology" );
	}
}

void capacity( const City& city, const Cast& cast ) {
	Recovery state;
	state.paths.back().rapidActive = .6;
	state.paths.back().rapidFatigued = .5;
	bool rejected = false;
	try {
		(void)Rig( state );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	check( rejected, "Rig accepted an overfilled cohort" );

	// Synthetic peripheral exhaustion with a full burst reserve isolates
	// cached path capacity from the slower whole-body channels.
	for ( auto& p : state.paths )
		p = { 0, .95, 0, .95, 0, 0 };
	Rig limited( state ), fresh;
	auto tiredJump = limited, freshJump = fresh;
	tiredJump.stepTick( ahead, false, city, cast, true );
	freshJump.stepTick( ahead, false, city, cast, true );
	check( tiredJump.burstReserve() == 1 && freshJump.burstReserve() < 1, "First jump ignored local fatigue" );

	// A single sprint tick queues a stance command before UpdateEffort.
	// At the first delayed response the weaker muscle needs more recruitment
	// but stores less elastic energy. Subsequent commands receive no input.
	for ( int n = 0; n < 8; ++n ) {
		for ( auto* r : { &limited, &fresh } )
			r->stepTick( n == 0 ? ahead : V2{}, n == 0, city, cast );
		if ( fresh.supportActivation() > 0 )
			break;
	}
	check( fresh.supportActivation() > 0 && limited.supportActivation() > fresh.supportActivation() &&
			   limited.supportEnergyJ() < fresh.supportEnergyJ(),
		   "First support command ignored fatigue" );
}
} // namespace

int main() {
	Scratch scratch;
	City city;
	city.stream( {} );
	Cast cast;
	cast.load();
	failedAsync( scratch.directory / "async.orcp", city, cast );
	jump( ( scratch.directory / "exit.orcp" ).string(), city, cast, true );
	jump( ( scratch.directory / "land.orcp" ).string(), city, cast, false );
	injured( ( scratch.directory / "injured.orcp" ).string(), city, cast );
	interrupted( ( scratch.directory / "burst.orcp" ).string(), city, cast, false );
	interrupted( ( scratch.directory / "linked.orcp" ).string(), city, cast, true );
	exhausted( ( scratch.directory / "depleted.orcp" ).string(), city, cast );
	capacity( city, cast );
	std::puts(
		"Checkpoint preserved travel, victories, exertion and injuries through exit, reload and re-entry." );
}
