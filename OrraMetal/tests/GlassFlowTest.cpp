#include "Lighting/FrontGlass.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace orra;
using namespace orra::wet_lens;
const auto& base = resources::CoverGlass::ClearFilter;
constexpr V3 gravity{ 0.f, 0.f, -9.80665f };
constexpr float dt = 1.f / 120.f;
void hood() {
	auto a = base.data;
	assert( a.hoodMm > 0.f );
	const float edge = a.hoodHalfHeightMm - .5f;
	assert( passesHood( a, V2{ 0, edge }, V2{}, 1, .5f ) );
	assert( !passesHood( a, V2{ 0, edge + .0001f }, V2{}, 1, .5f ) );
	assert( passesHood( a, V2{ 0, edge }, V2{ 0, 1 }, 1, .5f ) );
	assert( !passesHood( a, V2{ 0, -edge }, V2{ 0, 1 }, 1, .5f ) );
	assert( !passesHood( a, V2{ 0, edge }, V2{}, 0, .5f ) );
	assert( !passesHood( a, V2{ 0, edge }, V2{}, -1, .5f ) );
	// The entire oblique cross section has to pass, including its far rim.
	const float glancing = a.hoodHalfWidthMm - a.hoodMm - .6f;
	assert( !passesHood( a, V2{ -glancing, 0 }, V2{ 1, 0 }, 1, .5f ) );
	assert( passesHood( a, V2{ glancing, 0 }, V2{ 1, 0 }, 1, .5f ) );
	a.hoodMm = 0.f;
	assert( passesHood( a, V2{ -glancing, 0 }, V2{ 1, 0 }, 1, .5f ) );
	for ( float bad : { 0.f, -1.f, float( NAN ), float( INFINITY ) } ) {
		a = base.data;
		a.coverPupilMm = bad;
		bool failed = false;
		try {
			(void)Coating::from( a );
		} catch ( const std::invalid_argument& ) {
			failed = true;
		}
		assert( failed );
	}
}
void spectrum() {
	for ( auto b : physics::field::rainBins ) {
		physics::field::Arrival rain{ { -5.f, 0.f, -2.f }, b.radiusMm * .1f, 1.f, 1.f };
		double vol = 0, previous = 0;
		constexpr int n = 8192;
		for ( int j = 0; j < n; ++j ) {
			double r = arrivalRadiusMm( rain, b.indexNo, ( j + .5 ) / n );
			assert( r >= b.leftMm - 1.e-6 && r <= b.rightMm + 1.e-6 && r >= previous );
			vol += r * r * r;
			previous = r;
		}
		assert( std::abs( vol / n / std::pow( b.radiusMm, 3. ) - 1. ) < 1.e-6 );
		rain.kgM2S = 0;
		assert( arrivalRadiusMm( rain, b.indexNo, .5 ) == 10.f * rain.radiusCm );
	}
}
void compare( float speed ) {
	const auto& a = base.data;
	auto open = a;
	open.hoodMm = 0.f;
	open.recoverySeconds = 0.f;
	const Resource<Design> bare{ base.uuid, open };
	Registry world;
	auto camera = world.create();
	auto plain = world.create();
	attach( world, camera, { 749, 8, 23 } );
	attach( world, plain, { 749, 8, 23 }, bare );
	physics::field::Column air;
	auto glass = mount( {}, V3{ 1, 0, 0 }, a );
	air.condition( { { -speed, 0, 0 }, gravity, 1, 0, 0, 12, .87f } );
	uint64_t accepted = 0, covered = 0;
	unsigned shapes = 0, coast = 0, stays = 0;
	for ( unsigned tick = 0; tick < 90 * 120; ++tick ) {
		const bool roof = tick >= 60 * 120;
		air.integrate( dt );
		for ( auto eye : { camera, plain } )
			expose( world, eye, air, gravity, glass, dt, false, roof, []( V3, V3 ) { return false; } );
		const auto& f = read( world, camera ).film();
		const auto& g = read( world, plain ).film();
		assert( f.wait == g.wait && g.sum.impacts == f.sum.impacts + f.sum.sheltered );
		for ( unsigned i = 0; i < f.contacts.used; ++i ) {
			const auto& event = f.contacts.events[i];
			bool found = false;
			for ( unsigned j = 0; j < g.contacts.used; ++j ) {
				const auto& other = g.contacts.events[j];
				if ( event.fraction != other.fraction )
					continue;
				assert( event.diameterMm == other.diameterMm && event.volumeMm3 == other.volumeMm3 &&
						event.normalMps == other.normalMps && event.across == other.across &&
						event.radial == other.radial );
				found = true;
			}
			assert( found );
		}
		assert( !f.contacts.excess && !g.contacts.excess );
		accepted += f.contacts.used;
		assert( accepted == f.sum.impacts );
		for ( unsigned i = 0; i < f.count; ++i ) {
			const auto& b = f.beads[i];
			const float v = simd_length( b.velocity );
			if ( b.age > .2f && v == 0.f )
				++stays;
			if ( b.age > .05f && v > 1.f )
				++coast;
			const float stretch = simd_length( b.stretch );
			assert( stretch <= 1.92001f );
			if ( stretch > .2f )
				++shapes;
		}
		if ( tick == 60 * 120 - 1 )
			covered = accepted;
		if ( roof )
			assert( accepted == covered && !f.contacts.used );
		for ( const Film& film : { std::cref( f ), std::cref( g ) } ) {
			const auto& s = film.sum;
			if ( tick % 120 && tick + 1 < 120 * 90 )
				continue;
			const double drift = std::abs( film.storedMm3() + s.dryMm3 + s.lostMm3 - s.caughtMm3 );
			assert( !s.overflows && s.impacts == s.merges + s.departures + s.evaporated + film.count &&
					drift < .000001 + .00005 * s.caughtMm3 );
		}
	}
	const auto& f = read( world, camera ).film();
	std::printf( "Wind %.2f, %llu hits, %llu sheltered, %llu exits, %llu joins. %u pinned, %u mobile, %u "
				 "deformed samples.\n",
				 speed, accepted, f.sum.sheltered, f.sum.departures, f.sum.merges, stays, coast, shapes );
	assert( accepted >= 6 && accepted <= 12 && f.sum.sheltered && f.sum.departures && coast && shapes );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	hood();
	spectrum();
	compare( 4.f );
	compare( 9.f );
}
