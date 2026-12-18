// Physical input at the same immutable boundary as the normal contact
// consumer. First response is derived from the settled transfer, never
// from the intended action or the requested direction alone.
#include "Game/Physics/FlightCourse.hpp"
#include "Game/Physics/Arrivals.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace orra;
namespace {
void check( bool ok, const char* what ) {
	if ( !ok )
		throw std::runtime_error( what );
}
Perception transfer( V3 p, V3 n, float speed, uint64_t sequence = 1 ) {
	impact::Hit h{};
	h.serial = sequence;
	h.source = 75;
	h.recipient = impact::nell;
	h.shape = { impact::Object::Stone, impact::Action::Strike, 13.f, { 19, 16 } };
	const V3 site = V3{ 0, 0, 112 } - 10.f * n;
	h.contact = { p + site, n, n * speed, {}, .5f };
	h.site = { site, -n, anatomy::Thorax };
	Perception out;
	out.damage.add( h );
	return out;
}
constexpr double dt = SimulationTick, g = physics::gravityCm;
void step( Rig& r, const City& city, const Cast& cast, const Perception& cue = {}, V2 aim = {} ) {
	r.stepTick( aim, false, city, cast, false, false, cue );
}
V3 dv( const Rig& r ) {
	const auto& q = r.injuryEvents();
	check( q.size() == 1, "Missing physical input" );
	return q.begin()->response.transfer.impulseNs * ( 100.f / float( r.supportedMassKg() ) );
}
void near( double a, double b, double tolerance, const char* why ) {
	if ( !( std::abs( a - b ) <= tolerance ) ) {
		std::fprintf( stderr, "%s: %.12g vs %.12g\n", why, a, b );
		throw std::runtime_error( why );
	}
}
void vertical( const City& city, const Cast& cast, V3 n ) {
	Rig actor;
	step( actor, city, cast );
	auto cue = transfer( actor.position, n, 6.f );
	step( actor, city, cast, cue );
	const auto d = dv( actor );
	check( std::abs( d.z ) > 10, "Weak test input" );
	if ( n.z < 0 ) {
		check( !actor.airborne() && !actor.touchdown() && actor.position.z == 0 && actor.verticalCmps() == 0,
			   "Support admitted downward travel or self-arrival" );
		return;
	}
	near( actor.position.z, ( d.z - .5 * g * dt ) * dt, .00001, "First lift" );
	near( actor.verticalCmps(), d.z - g * dt, .0001, "First velocity" );
	const float lateral = simd_length( d.xy );
	near( actor.speed, lateral, .0001, "Lift removed a tangent" );
	check( actor.airborne() && !actor.supportedForSave() && actor.supportZ() == 0, "Grounded during lift" );
	auto cut = actor;
	cut.position = V3{ 0, 120, 0 };
	step( cut, city, cast );
	check( !cut.airborne() && !cut.touchdown() && !cut.verticalCmps(), "Lift crossed a station" );
	auto repeat = actor;
	auto steering = actor;
	unsigned count = 1;
	while ( actor.airborne() && count < 240 ) {
		const auto old = actor.position;
		step( actor, city, cast );
		step( steering, city, cast, {}, V2{ -1, 0 } );
		step( repeat, city, cast, cue );
		++count;
		near( simd_distance( steering.position, actor.position ), 0, .00004, "Voluntary thrust off floor" );
		near( simd_distance( repeat.position, actor.position ), 0, .00004, "Repeated transfer" );
		check( repeat.injuryEvents().empty(), "Duplicate injury" );
		near( actor.speed, lateral, .0001, "Air brake" );
		const double t = dt * count;
		near( actor.position.z, std::max( 0., ( d.z - .5 * g * t ) * t ), .0002, "Air trace" );
		if ( !actor.airborne() ) {
			const auto& land = actor.touchdown();
			check( land && land.fraction >= 0 && land.fraction <= 1, "No crossing time" );
			near( ( double( count ) - 1 + land.fraction ) * dt, 2 * d.z / g, .000002, "Arrival time" );
			near( land.relativeMps.z, -.01 * d.z, .000005, "Pre-impact velocity" );
			near( land.massKg, actor.supportedMassKg(), .0001, "Landing ignored mass" );
			near( simd_distance( land.pointCm.xy, old.xy + land.fraction * ( actor.position.xy - old.xy ) ), 0,
				  .00001, "Arrival position" );
			physics::Arrivals batch;
			constexpr uint64_t support = 0x1000000200000007ull, site = 0x200000000000ffffull;
			batch.landing( impact::nell, site, support, physics::Material::Limestone, land );
			auto one = [&]( const physics::Arrival& a ) {
				check( a.appliedToRecipient && !a.chart && a.part == UINT8_MAX && a.source == support &&
						   a.site == site && a.cause == physics::Arrival::Cause::Landing,
					   "False chart or payment" );
				near( a.impulseNs.z, -land.massKg * land.relativeMps.z, .00005, "Vertical impulse" );
				near( a.dissipatedJ, .5 * land.massKg * land.relativeMps.z * land.relativeMps.z, .00001,
					  "Landing energy" );
				near( simd_length( a.impulseNs.xy ), 0, 0, "Double-paid traction" );
			};
			check( batch.deliver( one ) == 1 && !batch.deliver( one ), "Landing redelivered" );
			std::printf( "Ground lift %.6f cm/s, tangent %.5f, landing %.8f s, pre-catch %.6f m/s\n", d.z,
						 lateral, ( count - 1 + land.fraction ) * dt, land.relativeMps.z );
		}
	}
	check( count > 3 && count < 240 && actor.touchdown() && actor.supportedForSave(), "No return to ground" );
	step( actor, city, cast );
	check( !actor.touchdown(), "Landing persisted" );
}
void directed( const City& city, const Cast& cast ) {
	Rig r;
	for ( unsigned i = 0; i < 120 && !r.airborne(); ++i )
		r.stepTick( {}, false, city, cast, i == 0 );
	check( r.airborne(), "No commanded release" );
	for ( unsigned i = 0; i < 8; ++i )
		step( r, city, cast );
	const float pre = r.verticalCmps();
	const float z = r.position.z;
	auto high = r, low = r;
	double times[2]{};
	for ( unsigned i = 0; i < 2; ++i ) {
		auto& actor = i ? high : low;
		step( actor, city, cast, transfer( actor.position, V3{ 0, 0, i ? 1.f : -1.f }, 5.f ) );
		const float start = pre + dv( actor ).z;
		near( actor.verticalCmps(), start - dt * g, .0001, "In-flight impulse" );
		near( actor.position.z, z + ( start - .5 * g * dt ) * dt, .00004, "In-flight travel" );
		unsigned count = 1;
		while ( actor.airborne() && count < 250 ) {
			step( actor, city, cast );
			++count;
		}
		check( count < 250 && actor.touchdown(), "Lost altered flight" );
		times[i] = ( count - 1 + actor.touchdown().fraction ) * dt;
		near( times[i], ( start + std::sqrt( start * start + 2 * g * z ) ) / g, .000005,
			  "Altered flight length" );
	}
	check( times[0] < times[1], "Opposite impulses landed together" );
	std::printf( "Commanded flight remaining %.7f and %.7f s after opposite transfers\n", times[0], times[1] );
}
} // namespace
int main() {
	City city;
	city.stream( {} );
	const Cast cast{};
	for ( auto direction : { V3{ 0, 0, -1 }, V3{ 0, 0, 1 }, V3{ .6f, 0, .8f }, V3{ 0, -.8f, .6f } } )
		vertical( city, cast, direction );
	directed( city, cast );
}
