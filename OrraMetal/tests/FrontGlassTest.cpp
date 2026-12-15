#include "Lighting/FrontGlass.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace orra;
using namespace orra::wet_lens;
using physics::field::Column;
constexpr V3 gravity{ 0, 0, -9.80665f }, axis{ 1, 0, 0 };
constexpr float dt = 1.f / 120.f;

// A fixture for the earlier fluorinated sample from Li et al. retains
// the independent high-angle and unshaded arrival tests.
Design fluorinated() {
	auto d = resources::CoverGlass::ClearFilter.data;
	d.advancingDeg = 122.f;
	d.recedingDeg = 110.f;
	d.retention = .59f;
	d.drag = 63.f;
	d.hoodMm = 0.f;
	d.coverPupilMm = 3.f;
	d.recoverySeconds = 0.f;
	return d;
}
const auto design = fluorinated();
const auto coat = Coating::from( design );

void geometry() {
	double areaError = 0, shiftError = 0, momentError = 0;
	unsigned cases = 0;
	// Independent vertical strips through two disks. Integrate the
	// longitudinal first and polar second moments directly.
	for ( double r : { .32, .63, 1.6, 3.4 } )
		for ( double p : { .2, .65, 2.25, 7.5, 14. } )
			for ( int step = 0; step <= 73; ++step ) {
				const double d = ( r + p ) * step / 72.;
				const auto o = overlap( float( p ), float( r ), float( d ) );
				assert( o.fraction >= 0 && o.fraction <= 1 && o.shiftMm >= 0 && o.shiftMm <= r + 1.e-6 &&
						o.momentMm2 >= 0 );
				const double lo = std::max( d - p, -r ), hi = std::min( r, d + p );
				if ( hi <= lo + 1.e-8 ) {
					assert( o.fraction < 1.e-6f );
					continue;
				}
				constexpr int n = 4096;
				const double width = ( hi - lo ) / n;
				double a = 0., x = 0., polar = 0.;
				for ( int i = 0; i < n; ++i ) {
					const double t = lo + width * ( i + .5 );
					const double h = std::sqrt( std::min( r * r - t * t, p * p - ( t - d ) * ( t - d ) ) );
					const double strip = 2. * h * width;
					a += strip;
					x += t * strip;
					polar += ( t * t + h * h / 3. ) * strip;
				}
				const double mean = x / a;
				++cases;
				areaError = std::max( areaError, std::abs( o.fraction - a / ( std::numbers::pi * p * p ) ) );
				shiftError = std::max( shiftError, std::abs( o.shiftMm - mean ) );
				momentError = std::max( momentError, std::abs( o.momentMm2 - ( polar / a - mean * mean ) ) );
			}
	std::printf( "%u aperture integrals. Peak fraction %.7g, offset %.7g mm, variance %.7g mm²\n", cases,
				 areaError, shiftError, momentError );
	assert( areaError < 2.e-5 && shiftError < .0002 && momentError < .0004 );
}
void impactLaw( const Design& design ) {
	const auto coat = Coating::from( design );
	float largest = 0.f;
	for ( float r : { .24f, .52f, .97f, 1.83f } ) {
		float previous = 0.f;
		for ( unsigned n = 0; n <= 1500; ++n ) {
			const float speed = .01f * n;
			const auto hit = Impact::water( r, speed, design, coat );
			assert( hit.ratio >= 1.f && hit.ratio >= previous - .00002f );
			assert( hit.toPeak >= 0.f && hit.toPeak < .04f );
			previous = hit.ratio;
			const float we = density * .002f * r * speed * speed / design.tensionNm;
			if ( we >= 30.f ) {
				const float re = density * .002f * r * speed / design.viscosityPaS;
				const double B = hit.ratio * coat.foot * std::cbrt( double( sphere ) );
				const double lhs = B * B *
								   ( 3. * ( 1. - std::cos( double( pi ) * design.advancingDeg / 180. ) ) +
									 .7 * we * std::sqrt( ( B - 1. ) / re ) );
				// When an equilibrium wet footprint already exceeds the
				// solution, no additional spread is required. Check the
				// inequality at that bound and equality everywhere else.
				const double residual = lhs / ( 12. + .5 * we ) - 1.;
				if ( hit.ratio == 1.f )
					assert( residual >= -.00003 );
				else
					largest = std::max( largest, float( std::abs( residual ) ) );
			}
			if ( n % 37 )
				continue;
			Bead b{ {}, {}, sphere * r * r * r, 0, 0, 0, hit };
			const float rest = coat.foot * std::cbrt( b.mm3 );
			const float settled = hit.toPeak + 13.f * recoilTime( b, design, coat );
			for ( float time : { 0.f, hit.toPeak * .5f, hit.toPeak, .003f, .025f, .32f, settled } ) {
				b.age = time;
				shape( b, design, coat );
				const double h = b.radiusMm * std::sqrt( ( 1. - b.cosine ) / ( 1. + b.cosine ) );
				const double volume = std::numbers::pi * h * ( 3. * b.radiusMm * b.radiusMm + h * h ) / 6.;
				assert( std::isfinite( volume ) && std::abs( volume - b.mm3 ) < .002 * b.mm3 );
				assert( b.radiusMm >= rest - .00001f && b.radiusMm <= hit.ratio * rest + .00001f );
				if ( time == hit.toPeak )
					assert( std::abs( b.radiusMm - hit.ratio * rest ) < .00001f );
				if ( time == settled || ( time == .32f && design.recedingDeg > 90.f ) )
					assert( b.radiusMm == rest );
			}
		}
	}
	std::printf( "Normal incidence 6004 samples, maximum relative energy residual %.8g\n", largest );
	assert( largest < .00003f );
}
void transport() {
	assert( coat.retention > .007f && coat.retention < .009f );
	for ( float volume : { .03f, .24f, 3.5f, 30.f, 46.f } )
		for ( float age : { 0.f, .002f, .013f, .12f } ) {
			Bead s{ {}, {}, volume, age };
			shape( s, design, coat );
			const float h = std::sqrt( ( 1.f - s.cosine ) / ( 1.f + s.cosine ) ) * s.radiusMm;
			const float v = pi * h * ( 3.f * s.radiusMm * s.radiusMm + h * h ) / 6.f;
			assert( std::abs( v - volume ) < volume * .00001f );
		}
	Bead pinned{ {}, {}, .2f }, mobile{ {}, {}, 16.f };
	shape( pinned, design, coat );
	shape( mobile, design, coat );
	for ( int i = 0; i < 60; ++i ) {
		slide( pinned, design, coat, V2{ 0, 9.81f }, dt );
		slide( mobile, design, coat, V2{ 0, 9.81f }, dt );
	}
	assert( simd_all( pinned.position == 0.f ) && mobile.position.y > 40.f );
	Film shared;
	receiveDrop( shared, { { 0, -4 }, { 0, 910 }, 8.f }, design, coat );
	receiveDrop( shared, { { 0, 0 }, {}, .2f }, design, coat );
	move( shared, design, coat, V2{ 0, 9.81f }, dt, 0.f );
	assert( shared.count == 1 && shared.sum.merges == 1 && std::abs( shared.storedMm3() - 8.2 ) < 1.e-5 );
	Film dry;
	receiveDrop( dry, { {}, {}, .2f }, design, coat );
	for ( int i = 0; i < 120 && dry.count; ++i )
		move( dry, design, coat, {}, dt, 1.f );
	assert( dry.count == 0 && std::abs( dry.sum.dryMm3 - .2 ) < 1.e-6 );
}

struct Trial {
	Registry world;
	Entity camera;
	Column air;
	Mount frame = mount( {}, axis, design );
	Trial() {
		camera = world.create();
		static const Resource<Design> plate{ resources::CoverGlass::ClearFilter.uuid, design };
		attach( world, camera, { 749, 8, 23 }, plate );
		air.condition( { { -4, 0, 0 }, gravity, 1, 0, 0, 12, .87f } );
	}
	const Film& wet() const { return read( world, camera ).film(); }
	void next( bool roof = false, bool wall = false ) {
		expose( world, camera, air, gravity, frame, dt, false, roof, [&]( V3, V3 ) { return wall; } );
	}
};
void arrivalTime() {
	Trial trial;
	const auto& mounted = read( trial.world, trial.camera );
	const auto& tag = mounted.glass.variant;
	auto random = Variation::at( mounted.glass.base->uuid, tag.seed, tag.owner, tag.key );
	constexpr float r = .93f;
	const float normal = 5.f;
	Catchment flux{};
	flux[0] = { { -normal, 0, 0 }, r * .1f, 1.f, 0 };
	const double dose = dt * double( design.outerMm ) * design.outerMm * pi * 1.e-6;
	for ( float f : { 0.f, .001f, .1f, .25f, .5f, .75f, .999f, 1.f } ) {
		auto glass = mounted;
		auto& film = glass.glass.state;
		film.wait = dose * ( 1. - f );
		if ( f == 1.f )
			film.wait = 1.e-14;
		FilmStep step{ trial.frame, {}, {}, dt, 20.f, 1.f };
		supply( film, design, coat, step, flux, random, [&]( float seconds ) {
			if ( seconds > 0.f )
				move( film, design, coat, {}, seconds, 0.f );
		} );
		assert( film.count == 1 && std::abs( film.beads[0].age - f * dt ) < 1.e-7f );
		assert( film.contacts.used == 1 && !film.contacts.excess );
		const auto& arrived = film.contacts.events[0];
		assert( std::abs( arrived.fraction - ( 1.f - f ) ) < 1.e-6f );
		assert( std::abs( arrived.diameterMm - 2 * r ) < 1.e-6f && arrived.normalMps == normal );
		assert( std::abs( arrived.volumeMm3 - film.beads[0].mm3 ) < 1.e-5f );
		assert( std::abs( arrived.across ) <= arrived.radial && arrived.radial <= 1.f );
		supply( film, design, coat, step, Catchment{}, random, []( float ) {} );
		assert( !film.contacts.used && film.count == 1 );
		film.beads[0].position = {};
		Packet frame;
		frame.project( glass, { 3840, 2160 }, 3840, 864, 457, 1.333f );
		double weight = 0.;
		for ( unsigned k = 0; k < frame.samples; ++k )
			weight += 1. - double( frame.tiles.absent[k] ) / 65535.;
		assert( std::abs( weight - f ) < .00005 && frame.samples <= 4 );
	}
	auto slow = Impact::water( r, .2f, design, coat );
	auto fast = Impact::water( r, 7.f, design, coat );
	assert( fast.ratio > slow.ratio * 1.8f );
	std::printf( "Exposure end and sub-interval impacts resolved. r=%.2f mm spreads %.3f and %.3f\n", r,
				 slow.ratio, fast.ratio );
}
void exposure() {
	Trial trial;
	for ( int i = 0; i < 240; ++i )
		trial.next( i < 120, i >= 120 );
	assert( trial.wet().count == 0 && trial.wet().sum.impacts == 0 );
	auto version = stamp( trial.wet() );
	const auto request = trial.camera.send( Expose{ { trial.frame, {}, gravity, dt, 20, .8f } } );
	assert( stamp( trial.wet() ) == version );
	Catchment corrupt{};
	corrupt[1].dropsM2S = -.5f;
	const auto failure = request.run( Context<Catchment>{ trial.world, corrupt } );
	assert( !failure && stamp( trial.wet() ) == version );
	auto snapshot = trial;
	snapshot.world.destroy( trial.camera );
	const Catchment empty{};
	const auto denied = request.run( Context<Catchment>{ snapshot.world, empty } );
	assert( !denied && std::get<Delivery>( denied.error() ) == Delivery::Stale );
	const auto blank = snapshot.world.create();
	const auto absent = blank.send( Expose{} ).run( Context<Catchment>{ snapshot.world, empty } );
	assert( !absent && std::get<Delivery>( absent.error() ) == Delivery::Unhandled );
	clear( trial.world, trial.camera );
	assert( stamp( trial.wet() ) == 0 );
	Trial slow = trial;
	unsigned most = 0, meaningful = 0;
	for ( int i = 0; i < 7200; ++i ) {
		trial.next();
		most = std::max( most, trial.wet().count );
		if ( i % 4 == 3 ) {
			for ( int k = 0; k < 4; ++k )
				slow.next();
			assert( stamp( trial.wet() ) == stamp( slow.wet() ) );
		}
		if ( i % 11 == 0 ) {
			Packet packet;
			const V2 screen{ 3840, 2160 };
			packet.project( read( trial.world, trial.camera ), screen, 3840, 864, 457, 1.333f );
			meaningful += packet.visible > 0;
			// Cell boundaries and internal points cannot lose a droplet.
			for ( unsigned j = 0; j < packet.samples; ++j ) {
				const auto cap = packet.caps[j];
				for ( int k = 0; k < 33; ++k ) {
					const float angle = 2.f * pi * ( k + .5f ) / 33.f;
					const V2 direction = { std::cos( angle ), std::sin( angle ) };
					const auto foot = unpackFoot( packet.tiles.outline[j], cap.w );
					const V2 axis = { foot.x, foot.y }, transverse = { -foot.y, foot.x };
					const float u = direction.x, v = direction.y;
					const V2 edge = axis * ( foot.stretch * u + foot.bow * ( v * v - foot.mean ) ) +
									transverse * ( v / foot.stretch );
					const V2 pos = cap.xy + .999f * ( cap.z * edge + packet.scale.z * simd_normalize( edge ) );
					const V2 uv = .5f + pos / packet.scale.xy;
					if ( simd_any( uv < 0.f ) || simd_any( uv >= 1.f ) )
						continue;
					const unsigned cell =
						unsigned( uv.y * float( rows ) ) * columns + unsigned( uv.x * float( columns ) );
					assert( packet.tiles.present[cell] & ( 1u << ( j / 32 ) ) );
					assert( packet.tiles.mask[cell][j / 32] & ( 1u << ( j % 32 ) ) );
				}
			}
		}
	}
	const auto& f = trial.wet();
	const auto& s = f.sum;
	const double drift = std::abs( f.storedMm3() + s.dryMm3 + s.lostMm3 - s.caughtMm3 );
	std::printf( "60 s full rain. %llu hits, %llu merges, %llu left, %llu capacity, %u peak. %.5f / %.5f mm³, "
				 "residual %.6g, visible %u\n",
				 (unsigned long long)s.impacts, (unsigned long long)s.merges, (unsigned long long)s.departures,
				 (unsigned long long)s.overflows, most, f.storedMm3(), s.caughtMm3, drift, meaningful );
	assert( s.impacts > 200 && s.merges > 1 && s.departures > 1 && s.overflows == 0 && meaningful > 100 &&
			drift < .00005 * s.caughtMm3 );
	auto hits = s.impacts;
	for ( int i = 0; i < 240; ++i )
		trial.next( true );
	assert( trial.wet().sum.impacts == hits );
	Trial dry;
	dry.air.condition( { {}, gravity, 0, 0, 0, 15, .5f } );
	for ( int i = 0; i < 120; ++i )
		dry.next();
	assert( stamp( dry.wet() ) == 0 );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	geometry();
	impactLaw( design );
	impactLaw( resources::CoverGlass::ClearFilter.data );
	arrivalTime();
	transport();
	exposure();
}
