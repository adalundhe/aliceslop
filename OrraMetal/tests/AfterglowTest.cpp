#include "Game/Physics/Afterglow.hpp"
#include "Game/Physics/CarrierHistory.hpp"
#include "Resources/Generated/Matter.hpp"
#include <cstdio>
namespace {
using namespace orra;
using namespace orra::physics;
using namespace orra::physics::light_transfer;
void require( bool condition, const char* why ) {
	if ( !condition )
		throw std::runtime_error( why );
}
constexpr auto& spec = resources::Afterglow::Air.data;
constexpr auto idA = impact::nell;
constexpr auto idB = 315u;
struct Fixture {
	Registry world;
	Entity first = world.create(), second = world.create();
	Scatter lights;
	Fixture() {
		require( world.bind( idA, first ) && world.bind( idB, second ), "Cannot bind chart" );
		attachCharacter( world, first, idA );
		attachCharacter( world, second, idB );
	}
};
impact::Event receipt( uint64_t token = 41, uint32_t owner = idA ) {
	impact::Hit hit;
	hit.source = 56;
	hit.recipient = owner;
	hit.serial = token;
	hit.contact = { { 100, 52, 34 }, { 0, 0, -1 }, { 1, 2, -8 }, {}, .625f };
	hit.site = { { 1, 2, 3 }, { 0, 0, 1 }, 5 };
	hit.shape = { impact::Object::Porcelain, impact::Action::Strike, 1.4f, { 8, 8 },
				  combat::Effect::None,		 impact::Delivery::Spell };
	hit.carrier = { token + 300,
					18.f,
					324.f * std::numbers::pi_v<float>,
					resources::Matter::all[0].uuid,
					{ 1.5f, 2, -8 },
					{ .68f, .4f, 1.7f } };
	impact::Injuries state;
	impact::Events events;
	events.begin( state, SimulationTick );
	const auto* paid = events.apply( state, hit, { impact::Medium::Textile, 4, 1, 1 } );
	require( paid && paid->response.effective() && paid->response.transfer.moving(), "No actual paid receipt" );
	return *paid;
}
constexpr auto clear = []( V3, V3, float ) { return false; };
void custody() {
	Fixture f;
	auto e = receipt();
	const auto message = f.first.send( Quench::settled( f.first, e, true ) );
	const auto plan = message.zip( message ).run( Context<Medium>{ f.world, { 1 } } );
	require( plan && !f.lights.digest() && !f.world.get<Sink>( f.first )->instance.state.serial,
			 "Read changed state" );
	const auto held = message.run( Context<Medium>{ f.world, { 1 } } );
	require( bool( held ), "Expected proposal" );
	auto newer = receipt( 42 );
	newer.response = {};
	newer.response.transfer = e.response.transfer;
	newer.response.outcome.guard = combat::Guard::Turned;
	newer.hit.contact.fraction = .75f;
	require( f.lights.accept( f.world, newer, false ), "Deflection didn't settle" );
	require( !f.lights.commit( f.world, held.value() ), "Old proposal crossed mutation" );
	const auto patient = e.hit.digest();
	const float J = e.response.transfer.energyJ;
	require( f.lights.accept( f.world, e, true ), "Lost earlier arrival" );
	require( !f.lights.accept( f.world, e, true ) && !f.lights.accept( f.world, newer, false ),
			 "Duplicated release" );
	require( f.world.get<ParticleSource>( f.first )->consumed == 0, "Touched debris journal" );
	require( e.hit.digest() == patient && e.response.transfer.energyJ == J, "Mutated receipt" );
	require( f.lights.accept( f.world, receipt( 41, idB ), true ), "Serial must be per recipient" );
	const auto more = f.second.send( Quench::settled( f.second, receipt( 44, idB ), true ) )
						  .run( Context<Medium>{ f.world, { 1 } } );
	require( bool( more ), "Prior plan" );
	beginTransfers( f.world );
	require( !f.lights.commit( f.world, more.value() ), "Plan crossed station" );
	require( f.lights.accept( f.world, receipt( 1, idB ), true ), "New journal reused old credit" );
	require( !f.lights.accept( f.world, receipt( 1, idB ), true ), "Restart paid twice" );
	auto saved = f.lights.digest();
	auto bad = receipt( 68 );
	for ( int i = 0; i < 13; ++i ) {
		auto b = bad;
		switch ( i ) {
			case 0:
				b.hit.carrier = {};
				break;
			case 1:
				b.hit.recipient = 1229;
				break;
			case 2:
				b.hit.carrier.areaCm2 *= 2;
				break;
			case 3:
				b.hit.contact.normal.z = 1;
				break;
			case 4:
				b.hit.carrier.velocityMps.x = NAN;
				break;
			case 5:
				b.hit.contact.fraction = -.5f;
				break;
			case 6:
				b.hit.serial = 0;
				break;
			case 7:
				b.response = {};
				break;
			case 8:
				b.hit.carrier.emittedRGB.y = -.1f;
				break;
			case 9:
				b.hit.carrier.material = {};
				break;
			case 10:
				b.response.outcome.guard = combat::Guard::Turned;
				break;
			case 11:
				b.hit.shape.delivery = impact::Delivery::Contact;
				break;
			case 12:
				b.response.transfer.normalNs = 0;
				break;
		}
		require( !f.lights.accept( f.world, b, false ) && f.lights.digest() == saved,
				 "Rejected record changed optical state" );
	}
	auto detached = f.second.send( Quench::settled( f.second, receipt( 12, idB ), true ) )
						.run( Context<Medium>{ f.world, { 2 } } );
	require( bool( detached ), "Detached plan" );
	require( f.world.destroy( f.second ) && !f.lights.commit( f.world, detached.value() ),
			 "Stale receiver committed" );
	puts( "Typed receipts, one deflection, delayed payment, shared serial, station, stale and 13 invalid "
		  "controls" );
}
void momentum() {
	Fixture f;
	auto e = receipt();
	auto& q = e.hit.contact;
	require( f.lights.accept( f.world, e, false ), "Start" );
	const auto& a = f.lights.account();
	require( a.accepted == 1 && f.lights.view().size() == spec.packets, "Incomplete group" );
	const V3 boundary = e.hit.carrier.velocityMps - q.velocityMps;
	double area = 0;
	const auto total = e.hit.carrier.emittedRGB;
	V3 contrast{};
	for ( auto c : f.lights.view() ) {
		area += c.areaCm2;
		require( simd_all( c.worldCm == q.pointCm ) && c.ageSeconds == 0 && c.velocityMps.z > 0 &&
					 simd_length( c.velocityMps - boundary ) < simd_length( q.velocityMps ),
				 "Unpaid displacement or wrong side" );
		contrast += c.emittedRGB * c.areaCm2;
	}
	require( std::abs( area - a.launchedCm2 ) < 1.e-4 && std::abs( area - a.offeredCm2 * spec.split ) < .0003 &&
				 simd_distance( total * float( area ), contrast ) < .001f,
			 "Area or RGB lost" );
	const auto source = f.lights.view().front();
	Fixture replay = f;
	const V3 wind = { -.2f, .1f, 0 };
	const float elapsed = SimulationTick * ( 1.f - q.fraction );
	const float m = spec.relaxationS * ( 1.f - std::exp( -elapsed / spec.relaxationS ) );
	const V3 exact = q.pointCm + 100.f * ( wind * elapsed + ( source.velocityMps - wind ) * m );
	unsigned checks = 0;
	f.lights.advance( wind, [&]( V3 start, V3 stop, float from ) {
		require( simd_all( start == q.pointCm ) && stop.z > start.z && from == q.fraction,
				 "Incorrect time-of-impact segment" );
		++checks;
		return false;
	} );
	replay.lights.advance( wind, clear );
	require( checks == spec.packets && f.lights.digest() == replay.lights.digest(), "Replay changed" );
	auto c = f.lights.view().front();
	require( std::abs( c.ageSeconds - elapsed ) < 1.e-6f && c.trajectoryAgeSeconds == c.ageSeconds &&
				 simd_distance( c.worldCm, exact ) < .0001f,
			 "Shutter before birth or drag excursion" );
	auto fork = f.lights;
	fork.frame( { -4600, 8780, 0 } );
	const auto emitted = [&]( const auto& group ) {
		double power = 0;
		for ( auto p : group.view() )
			power += p.areaCm2 * simd_length( p.emittedRGB );
		return power;
	};
	double was = emitted( f.lights );
	for ( unsigned j = 0; j < 40; ++j ) {
		f.lights.advance( wind, clear );
		replay.lights.advance( wind, clear );
		fork.advance( wind, clear );
		const auto now = emitted( f.lights );
		require( f.lights.digest() == replay.lights.digest() && f.lights.view().size() == fork.view().size() &&
					 now <= was,
				 "New energy or lost branch" );
		for ( unsigned k = 0; k < f.lights.view().size(); ++k )
			require( simd_distance( f.lights.view()[k].worldCm, fork.view()[k].worldCm ) < .02f,
					 "Rebase changed absolute position" );
		was = now;
	}
	require( !f.lights.active() && a.retired == spec.packets && !a.occluded, "Failed to retire" );
	Fixture blocked;
	require( blocked.lights.accept( blocked.world, e, true ), "Delayed group" );
	blocked.lights.advance( {}, [&]( V3 start, V3 end, float from ) {
		require( from == 0.f && end.z > start.z, "Borrowed invalid trace interval" );
		return true;
	} );
	require( !blocked.lights.active() && blocked.lights.account().occluded == spec.packets,
			 "Travelled beyond cover" );
	printf(
		"Source %.7f cm2, split %.7f cm2 over %u paths, %.6f ms first exposure, blocked %llu, retired %llu\n",
		a.offeredCm2, a.launchedCm2, spec.packets, double( elapsed ) * 1000,
		(unsigned long long)blocked.lights.account().occluded, (unsigned long long)a.retired );
}
void capacity() {
	Fixture f;
	constexpr auto n = field::CarrierHistory::capacity / spec.packets;
	unsigned accepted = 0;
	for ( unsigned i = 0; i < n + 2; ++i )
		accepted += f.lights.accept( f.world, receipt( 1 + i ), false );
	require( accepted == n && f.lights.account().rejected == 2 && f.lights.view().size() == n * spec.packets,
			 "Partial capacity" );
	f.lights.advance( {}, []( V3, V3, float ) { return true; } );
	require( !f.lights.accept( f.world, receipt( n + 1 ), false ) && !f.lights.active(),
			 "Revived refused source" );
	require( f.lights.accept( f.world, receipt( 99 ), false ) &&
				 !f.lights.accept( f.world, receipt( 23 ), false ),
			 "Old serial replay" );
	printf( "Bounded receipt history, %u admitted groups, 2 explicit refusals, stable after expiry\n",
			accepted );
}
} // namespace
int main() {
	custody();
	momentum();
	capacity();
}
