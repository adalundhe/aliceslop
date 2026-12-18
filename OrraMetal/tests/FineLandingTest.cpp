#include "Game/Physics/Coating.hpp"
#include "Game/Physics/Particles.hpp"
#include <cstdio>
#include <memory>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
constexpr uint64_t support = ( 5ull << 60 ) | 127;
void need( bool condition, const char* why ) {
	if ( !condition )
		throw std::logic_error( why );
}
struct Trial {
	District district;
	Registry registry;
	Members members;
	RigidWorld world;
	RigidIndex index;
	FluidWorld empty;
	Particles packets;
	Coating coat;
	Coating::Commit commit{ coat, district, world, members, registry };
	weather::Exposure air{};
	float incomingKg{};
	Trial( float closing, float slip, float wet, uint64_t seed = 294, bool rotating = false ) {
		// Exactly one constituent packet. In still relative air and
		// zero gravity, all relative motion at impact is prescribed.
		const V3 down{ 0, 0, -1 };
		packets.emit( { seed, Material::Dust, { 1, 1, 2 }, down, down, .00005f, .1f, 0 } );
		need( packets.active().size() == 1, "Expected one dust packet" );
		const auto& q = packets.active().front();
		incomingKg = q.massKg();
		air.windMps = q.velocityMps;
		Body b;
		b.id = support;
		b.material = rotating ? Material::Wood : Material::Limestone;
		b.shape.halfCm = { 50, 50, 1 };
		b.densityKgM3 = substance( b.material ).densityKgM3;
		b.velocityMps = q.velocityMps + V3{ -slip, 0, closing };
		const float separationCm = .25f * 100.f * SimulationTick * closing;
		b.positionCm = q.positionCm - V3{ 0, 0, 1 + q.radiusCm + separationCm };
		if ( rotating ) {
			// Spin on Z, with the witness ten centimetres from the axis.
			// Centre motion has zero relative slip at this point.
			b.positionCm.x -= 10.f;
			b.velocityMps.x = q.velocityMps.x;
			b.angularRadS.z = slip / .1f;
		}
		b.wetness = wet;
		members.reserve( registry );
		world.add( b );
		members.add( registry, b, V3{} );
		index.build( {}, world.bodies() );
	}
	void fire( const auto& deposit ) { packets.step( index, empty, air, V3{}, nullptr, nullptr, deposit ); }
};
float physical( float closing, float slip, float wet, uint64_t seed = 294, bool rotating = false ) {
	auto study = std::make_unique<Trial>( closing, slip, wet, seed, rotating );
	auto& t = *study;
	// Control without adsorption. Surviving packets keep the same
	// solid collision response after the accepted mass is removed.
	auto control = t.packets;
	control.step( t.index, t.empty, t.air, V3{} );
	t.fire( t.commit );
	const auto& profile = sf::settled::profile( FieldKind::Dust )->data;
	const float limit = profile.captureMps * std::lerp( 1.f, profile.wetBinding, wet );
	const float ratio = ( closing * closing + profile.obliquity * slip * slip ) / ( limit * limit );
	const float expected = std::clamp( 4.f / 3.f * ( 1.f - ratio ), 0.f, 1.f );
	const auto& service = t.coat.service;
	const double fraction = t.coat.heldKg / t.incomingKg;
	need( service.all.hits == 1 && !service.saturated && !service.invalid && !service.storage &&
			  std::abs( fraction - expected ) < 5.e-5,
		  "Capture ignored relative incidence" );
	need( bool( t.coat.ledger.size() ) == ( expected > 0 ) &&
			  service.nonsticking == unsigned( expected == 0 ) && service.all.offeredKg == t.incomingKg &&
			  service.all.takenKg == t.coat.heldKg,
		  "Wrong dust ownership" );
	double remaining = 0;
	for ( const auto& q : t.packets.active() ) {
		need( control.active().size() == 1 && simd_all( control.active().front().velocityMps == q.velocityMps ),
			  "Repeated tangential response" );
		remaining += q.massKg();
	}
	need( std::abs( remaining + t.coat.heldKg - t.incomingKg ) < 3.e-6 * t.incomingKg, "Packet mass mismatch" );
	std::printf(
		"Fine collision %s %.3f normal, %.3f slip m/s, wet %.3f, %.9g kg, retained %.8g, expected %.8g\n",
		rotating ? "rotating wood" : "moving limestone", closing, slip, wet, t.incomingKg, fraction, expected );
	return float( fraction );
}
void controls() {
	auto old = std::make_unique<Trial>( 4, 0, 0 );
	old->fire( [&]( uint64_t receiver, V3 place, float kg ) { return old->commit( receiver, place, kg ); } );
	need( old->packets.active().empty() && old->coat.heldKg == old->incomingKg, "Old response not reproduced" );
	need( physical( 4, 0, 0 ) == 0 && physical( 4, 0, 1 ) == 0, "Fast dust did not rebound" );
	need( physical( .1f, 0, 0 ) == 1 && physical( .1f, 0, 1 ) == 1, "Gentle dust changed" );
	need( physical( .1f, 1.2f, 0 ) == 0 && physical( .1f, 1.2f, 1 ) > 0, "Oblique slip ignored" );
	need( physical( .1f, 1.2f, 0, 294, true ) == 0 && physical( .1f, 1.2f, 1, 294, true ) > 0,
		  "Angular slip lost" );
	need( physical( .6f, 0, 0 ) == 0 && physical( .6f, 0, 1 ) > 0, "Film ignored" );
	const auto a = physical( .3f, 0, 0, 197 ), b = physical( .3f, 0, 0, 3982 );
	need( a > 0 && a < 1 && std::abs( a - b ) < .00005, "Optical packet size contaminated grain adhesion" );
}
} // namespace
int main() {
	controls();
	std::puts( "Fine landing passed" );
	return 0;
}
