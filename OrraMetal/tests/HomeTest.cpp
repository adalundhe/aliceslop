// Link as for DoveTest and RatTest. These are observer inputs, not
// locomotion traces. All admissions require real streamed supports.
#include "Game/Wildlife/DovePose.hpp"
#include "Game/Wildlife/RatPose.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
namespace {
constexpr double dt = 1. / SimulationHz;
const Visibility full( matrix_identity_float4x4 );
void draw( const Object&, uint32_t, uint32_t ) {}

template <class Population> struct Walk {
	Registry world;
	Population residents;
	void step( const City& city, V3 p, float speed, double elapsed = dt ) {
		residents.observe( world, city, p, speed, elapsed );
	}
	void compare( Walk& copy, City& city, V3 p, float speed ) {
		city.stream( p );
		residents.observeTicks( world, city, p, speed, 1 );
		copy.step( city, p, speed, dt * .5 );
		copy.step( city, p, speed, dt * .5 );
		assert( residents.digest( world ) == copy.residents.digest( copy.world ) );
		assert( world.size() == copy.world.size() );
	}
};

// Displace the pair once, then approach the landing. Carry a real
// second flight and the first landing's soil over a territory reversal.
void pair( City& city, int x, int y, bool alongX, float sign, float speed ) {
	using namespace doves;
	city.sky = weather::Sky::at( 0, true );
	city.sky.daylight = 1;
	const V3 base{ x * City::block, y * City::block, 0 };
	const V3 centre = base + V3{ 2500, 2500, 0 };
	city.stream( centre );
	Walk<Flock> walk;
	auto& flock = walk.residents;
	auto& world = walk.world;
	flock.locate( world, city, centre );
	const size_t slot = ( unsigned( x ) & 1 ) * 4 + ( unsigned( y ) & 1 ) * 2;
	auto bird = [&]() { return flock.state( world, slot ); };
	const V3 grain = bird().site[Grain];
	walk.step( city, grain, 0 );
	assert( bird().active() );
	for ( int j = 0; j < 400 && bird().active(); ++j )
		walk.step( city, grain, 0 );
	assert( !bird().active() && bird().from != Grain );
	walk.step( city, bird().site[bird().from], 0, 30 * dt );
	assert( bird().active() && bird().altitude() > 0 );
	const Entity old = flock.birds[slot];
	const auto before = world.get<doves::Memory>( old )->instance;
	assert( before.mutation.landings == 1 && before.mutation.soil > 0 );

	Mesh mesh;
	Plumage plumage;
	plumage.build( mesh );
	doves::History frames;
	frames.prepare( world, flock, base, false );
	auto present = [&]( bool colour ) {
		frames.submit( full, true, colour, plumage.wingStart, uint32_t( mesh.indices.size() ), draw );
	};
	present( false );
	assert( !frames.entries[slot].seen );
	present( true );
	frames.prepare( world, flock, base + V3{ 2500, 0, 0 }, false );
	assert( frames.entries[slot].valid );
	present( true );

	const V3 out = alongX ? V3{ sign, 0, 0 } : V3{ 0, sign, 0 };
	V3 seam = centre;
	const int axis = alongX ? 0 : 1;
	seam[axis] = base[axis] +
				 ( alongX ? flock.settings.territoryOffsetXCm : flock.settings.territoryOffsetYCm ) +
				 sign * City::block;
	auto mirror = walk;
	const int n = int( ceilf( 12.f * SimulationHz / speed ) );
	unsigned age = bird().age;
	bool away = false, back = false;
	for ( int i = -n; i <= 3 * n; ++i ) {
		const V3 p = seam + out * ( ( n - std::abs( i - n ) ) * speed * SimulationTick );
		walk.compare( mirror, city, p, speed );
		assert( world.size() == flock.count && flock.count <= Flock::capacity );
		const auto e = flock.birds[slot];
		if ( !e || bird().id != before.state.id ) {
			assert( !world.alive( old ) && !back );
			away = true;
			city.sky.daylight = 0;
			continue;
		}
		if ( away && !back ) {
			assert( e != old );
			back = true;
			// Even without drawing the intervening district, no prior
			// frame is valid for a new generation with the same bird id.
			frames.prepare( world, flock, base, false );
			assert( !frames.entries[slot].valid );
		}
		++age;
		assert( bird().active() && bird().age == age );
		const auto& now = world.get<doves::Memory>( e )->instance;
		assert( now.mutation.landings == 1 && now.mutation.soil == before.mutation.soil );
	}
	assert( away && back );
}

void runner( City& city, V3 start, float sign, float speed, bool exposed ) {
	using namespace rats;
	city.sky = weather::Sky::at( 0, true );
	city.stream( start );
	const auto t = Track::near( start ).value();
	assert( t.clear( city ) );
	assert( city.shelteredAt( t.food ) == !exposed );
	const V3 west = t.food - V3{ 1200, 0, 0 };
	assert( Track::near( west ).value().key() == t.key() );
	assert( !Track::near( t.food - V3{ 1271, 0, 0 } ) );
	Walk<Runway> walk;
	auto& path = walk.residents;
	auto& world = walk.world;
	walk.step( city, west, speed );
	assert( path.owner && !path.due( city, west ) );
	const auto old = path.owner;
	walk.step( city, t.food - V3{ 141, 0, 0 }, speed, 10.25 * dt );
	assert( path.state( world ).state.walking() && path.remainder == 250000 );
	Mesh mesh;
	rats::Model model;
	model.build( mesh );
	rats::History frames;
	frames.prepare( world, path, t.food, false );
	frames.submit( full, true, false, model, draw );
	assert( !frames.seen );
	frames.submit( full, true, true, model, draw );
	auto mirror = walk;
	bool away = false, back = false;
	auto clock = path.state( world ).state.clock;
	const float stride = speed * SimulationTick;
	for ( int i = 0; i <= int( ceilf( 469 / stride ) ); ++i ) {
		const float distance = 1540 - std::abs( 32 - i * stride );
		const V3 p = t.food + V3{ sign * distance, 0, 0 };
		walk.compare( mirror, city, p, speed );
		if ( !path.owner ) {
			assert( !world.alive( old ) && !world.size() && !path.digest( world ) && !back );
			away = true;
			city.sky.precipitation = 1;
			continue;
		}
		assert( world.size() == 1 && path.remainder == 250000 );
		const auto& a = path.state( world );
		++clock;
		assert( a.state.clock == clock );
		if ( away && !back ) {
			back = true;
			assert( path.owner != old && ( a.mutation.damp > 0 ) == exposed );
			frames.prepare( world, path, t.food, false );
			assert( !frames.valid );
		}
	}
	assert( away && back );
}

// A full second marker separates exit and re-entry. Replay begins
// with a copied cold state and returns by the same signed route.
void galleries( City& city ) {
	using namespace rats;
	city.sky = weather::Sky::at( 0, true );
	const V3 a = Track::near( V3{ -987700, -727500, -1024 } ).value().food;
	const V3 b = Track::near( a + V3{ City::block, 0, 0 } ).value().food;
	city.stream( a );
	Walk<Runway> walk;
	walk.step( city, a, 0, 15 * dt );
	auto& path = walk.residents;
	const auto first = path.state( walk.world ).state;
	assert( first.walking() );
	city.stream( b );
	walk.step( city, b, 0, 22 * dt );
	assert( path.state( walk.world ).state.track.key() != first.track.key() );
	auto mirror = walk;
	walk.compare( mirror, city, a, 540 );
	assert( path.state( walk.world ).state.clock == first.clock + 1 );
	walk.compare( mirror, city, b, 540 );
	assert( path.state( walk.world ).state.clock == 23 );
}
} // namespace

int main() {
	City city;
	city.stream( V3{} );
	Walk<rats::Runway> dry;
	for ( int i = 0; i < 2000; i += 5 )
		dry.step( city, V3{ float( i ), 0, 0 }, 540 );
	assert( !dry.world.size() && !dry.residents.digest( dry.world ) );
	pair( city, 2, 0, false, 1, 118 );
	pair( city, 2, 0, false, -1, 720 );
	pair( city, -199, 3, true, 1, 540 );
	pair( city, -199, 3, true, -1, 118 );
	// Both surface markers have the same elevation. Only the first lies
	// under its loading gallery when rain begins during the absence.
	runner( city, V3{ 10545, 2470, 0 }, -1, 118, false );
	runner( city, V3{ 10545, 2470, 0 }, 1, 720, false );
	runner( city, V3{ 510545, 2470, 0 }, -1, 118, true );
	runner( city, V3{ 510545, 2470, 0 }, 1, 720, true );
	runner( city, V3{ -987700, -727500, -1024 }, 1, 118, false );
	runner( city, V3{ -987700, -727500, -1024 }, -1, 540, false );
	galleries( city );
	std::printf( "Flock %zu B, runway %zu B\n", sizeof( doves::Flock ), sizeof( rats::Runway ) );
}
