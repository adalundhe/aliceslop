// Analytic controls on local storage. PhysicsTest and JumpStairsTest
// separately check the streaming city, landing selection and geometry.
#include "Game/Physics/Support.hpp"
#include <cstdio>
#include <limits>

using namespace orra;
using namespace orra::physics;
V3 City::collide( V3 from, V3 to, float ) const {
	if ( from.x <= 100.f )
		to.x = std::min( 100.f, to.x );
	return to;
}
V3 Cast::collide( V3 from, V3 to, float ) const {
	if ( from.y <= 100.f )
		to.y = std::min( 100.f, to.y );
	return to;
}
float City::landingFloor( V3, V2 p ) const {
	return p.x < -99.f ? 18.f : 0.f;
}
float City::ceiling( V3 p, float ) const {
	return p.y < -85.f ? 175.f : 1000.f;
}

namespace {
void require( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}
void ballistics() {
	for ( double g : { 981., 162., 2450. } )
		for ( double speed : { 0., .01, 30., 98.1, 210., 450. } ) {
			const double direct = 2. * speed / g;
			auto landing = flightInterval( 0, speed, 0, 10000., direct + .017, g );
			require( landing.landed && std::abs( landing.firstFloorS - direct ) < 1.e-10 &&
						 std::abs( landing.descendingCmps + speed ) < 1.e-8,
					 "Lost exact landing time or velocity" );
			auto apex = flightInterval( 0, speed, 0, 10000., .5 * direct, g );
			require( std::abs( apex.heightCm - .5 * speed * speed / g ) < 1.e-8 &&
						 std::abs( apex.velocityCmps ) < 1.e-7,
					 "Apex on wrong trajectory" );
		}
	auto ceiling = flightInterval( 20, 400, 0, 31, .04 );
	require( ceiling.capped && !ceiling.landed && ceiling.heightCm < 31 && ceiling.velocityCmps < 0,
			 "Stopped clock at ceiling" );
	auto both = flightInterval( 0, 120, 0, .2, .1 );
	require( both.capped && both.landed && both.heightCm == 0 && both.velocityCmps == 0,
			 "Two boundaries in one interval" );
	auto drift = flightInterval( 1, -2, 0, 100, .4, 0 );
	require( !drift.landed && std::abs( drift.heightCm - .2 ) < 1.e-12, "Zero gravity" );
	require( std::abs( timeToFloor( 1.e-7, -1.e4 ) - 1.e-11 ) < 1.e-18, "Descending cancellation" );
}
void movement() {
	City city;
	Cast cast;
	Registry world;
	const auto character = world.create();
	SupportRequest q;
	q.massKg = 60.f;
	q.supportMask = 3;
	const auto request = character.send( q );
	const Context<SupportRequest::Services> services{ world, { city, cast } };
	auto missing = request.run( services );
	require( !missing && std::get<Delivery>( missing.error() ) == Delivery::Unhandled,
			 "Missing foot accepted" );
	attachSupport( world, character );
	auto resolve = [&]( const auto& r ) { return resolveSupport( world, character, r, city, cast ); };
	auto still = request.run( services );
	require( still && still.value().supported && still.value().peakSupportN > 580.f &&
				 simd_all( still.value().velocityCmps == V3{} ),
			 "Standing support" );
	SupportRequest broken = q;
	broken.massKg = std::numeric_limits<float>::quiet_NaN();
	require( !character.send( broken ).run( services ), "Invalid body supported" );
	const auto stop = [&]( float wet, float snow, uint8_t mask ) {
		auto input = q;
		input.wet = wet;
		input.snow = snow;
		input.supportMask = mask;
		input.deltaCmps = { 80, 60, 0 };
		float last = 101;
		double work = 0.;
		V2 residual{};
		for ( int i = 0; i < 160; ++i ) {
			const auto out = resolve( input );
			float speed = simd_length( out.velocityCmps );
			require( speed <= last && simd_dot( out.velocityCmps, V3{ .8f, .6f, 0 } ) >= -.0001f,
					 "Friction reversed travel" );
			if ( i == 0 )
				require( std::abs( speed - 100 ) < .0001f, "Lost initial push" );
			work += out.supportWorkJ;
			residual += out.counterNs.xy;
			last = speed;
			if ( !speed ) {
				require( std::abs( work - 30. ) < .0003 && simd_length( residual + V2{ 48, 36 } ) < .0004f,
						 "Support work or impulse drift" );
				return simd_length( out.reachedCm );
			}
			input.velocityCmps = out.velocityCmps;
			input.deltaCmps = {};
			input.slipCmps = out.slipCmps;
			input.fromCm = out.reachedCm;
			input.residueCm = out.residueCm;
		}
		throw std::runtime_error( "Never recovered from push" );
	};
	const auto dry = stop( 0, 0, 3 ), damp = stop( 1, 0, 3 ), snow = stop( 0, 1, 3 ), roll = stop( 0, 0, 32 );
	require( dry < damp && damp < snow && roll > dry, "Missed material or support change" );
	auto run = q;
	run.velocityCmps = { 480, 0, 0 };
	run.desiredDeltaCm = { 480 * SimulationTick, 0, 0 };
	run.deltaCmps = { 40, 0, 0 };
	require( resolve( run ).velocityCmps.x == 520, "Aligned push erased" );
	run.deltaCmps = { -40, 0, 0 };
	require( resolve( run ).velocityCmps.x == 440, "Counter motion erased" );
	run.fromCm = { 99.5f, 0, 0 };
	run.deltaCmps = { 0, 24, 0 };
	auto hit = resolve( run );
	require( hit.blocked && hit.reachedCm.x == 100 && hit.velocityCmps.x == 0 && hit.velocityCmps.y == 24,
			 "Wall removed the tangent or left normal momentum" );
	auto edge = onSupport( city, cast, V3{ -98, 0, 0 }, V3{ -102, 0, 0 }, 28, .65f );
	require( edge.blocked && !edge.supported && edge.reachedCm.x == -98, "Unsafe surface change admitted" );
	auto release = q;
	release.supportMask = 0;
	release.launchCmps = 98.1f;
	release.velocityCmps = { 105, 0, 0 };
	release.desiredDeltaCm = { -2, 1, 0 };
	float peak = 0;
	for ( int i = 0; i < 26; ++i ) {
		if ( i == 7 )
			release.deltaCmps = { -40, 8, 0 };
		if ( i == 24 )
			release.supportMask = 3;
		auto answer = resolve( release );
		peak = std::max( peak, answer.reachedCm.z );
		if ( i < 24 )
			require( answer.peakSupportN == 0.f && answer.velocityCmps.x == ( i < 7 ? 105 : 65 ) &&
						 !answer.supported,
					 "Active thrust in air" );
		if ( i == 25 )
			require( answer.supported && answer.reachedCm.z == 0 && answer.velocityCmps.z == 0,
					 "Unresolved catch" );
		release.fromCm = answer.reachedCm;
		release.velocityCmps = answer.velocityCmps;
		release.launchCmps = 0;
		release.deltaCmps = {};
	}
	require( std::abs( peak - 4.905f ) < .001f, "Wrong flight height" );
	auto copy = world;
	world.destroy( character );
	require( !request.run( services ) && bool( request.run( { copy, { city, cast } } ) ),
			 "Stale or snapshot delivery" );
	std::printf( "60 kg push, work 30 J. Stop dry %.3f wet %.3f snow %.3f rolling %.3f cm, apex %.3f cm\n", dry,
				 damp, snow, roll, peak );
}
} // namespace
int main() {
	ballistics();
	movement();
}
