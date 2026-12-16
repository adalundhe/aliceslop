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
		a.halfPassMm3 = bad;
		bool blocked = false;
		try {
			(void)Coating::from( a );
		} catch ( const std::invalid_argument& ) {
			blocked = true;
		}
		assert( blocked );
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
			assert( !s.overflows &&
					s.impacts + s.pinches == s.merges + s.departures + s.evaporated + film.count &&
					drift < .000001 + .00005 * s.caughtMm3 );
		}
	}
	const auto& f = read( world, camera ).film();
	std::printf( "Wind %.2f, %llu hits, %llu sheltered, %llu exits, %llu joins. %u pinned, %u mobile, %u "
				 "deformed samples.\n",
				 speed, accepted, f.sum.sheltered, f.sum.departures, f.sum.merges, stays, coast, shapes );
	assert( accepted >= 12 && accepted <= 36 && f.sum.sheltered && f.sum.departures && coast && shapes );
}

// The same advancing contact can first flatten, then draw out a trace,
// then depart. Do not treat its trace as an additional incoming drop.
void runAndCollect() {
	const auto& a = base.data;
	const auto coat = Coating::from( a );
	Film f{};
	Bead incoming{};
	incoming.mm3 = .72f;
	incoming.position = { -2.f, -3.f };
	incoming.velocity = { 1.f, 42.f };
	incoming.signature = 0x1057;
	incoming.impact = { 2.4f, .050f };
	receiveDrop( f, incoming, a, coat );
	const float initial = f.beads[0].radiusMm;
	float largest = initial;
	float longest = 1.f;
	double waterAtPeak = 0.;
	double smear = 0.;
	float advance = 0.f;
	for ( unsigned i = 0; i < 360; ++i ) {
		move( f, a, coat, V2{ 0.f, 9.80665f }, dt, 0.f );
		assert( f.sum.impacts == 1 && !f.sum.merges && !f.sum.overflows && !f.contacts.used &&
				!f.sum.traceLimits );
		assert( std::abs( f.storedMm3() + f.sum.lostMm3 - .72 ) < .00001 );
		if ( !f.count )
			break;
		auto& b = f.beads[0];
		const float s = 1.f + simd_length( b.stretch );
		longest = std::max( longest, s * s );
		advance = b.position.y - incoming.position.y;
		largest = std::max( largest, b.radiusMm );
		smear = std::max( smear, f.trail.volume() );
		if ( i == 4 )
			waterAtPeak = f.trail.volume();
	}
	assert( largest > initial * 2.f && longest > 2.f && advance > 2.f );
	assert( waterAtPeak == 0. && smear > 0. && f.sum.recoveredMm3 == 0. );
	// Only a different bead covering the whole section takes up the deposited film.
	Film pool{};
	pool.trail.used = 1;
	auto& q = pool.trail.marks[0];
	q = { { -.05f, 0.f }, { .05f, 0.f }, .10f, .03f, .0004f, .01f, 7u };
	Bead visitor{};
	visitor.position = { 2.f, 0.f };
	visitor.velocity = { 10.f, -3.f };
	visitor.mm3 = .3f;
	visitor.source = 17;
	shape( visitor, a, coat );
	const V2 before = visitor.velocity * visitor.mm3;
	const double total = visitor.mm3 + pool.trail.volume();
	collectTrace( pool, visitor );
	assert( pool.trail.used == 1 && pool.sum.recoveredMm3 == 0. );
	visitor.position = {};
	visitor.source = 7;
	collectTrace( pool, visitor );
	assert( pool.trail.used == 1 && pool.sum.recoveredMm3 == 0. );
	visitor.source = 17;
	collectTrace( pool, visitor );
	assert( pool.trail.used == 0 && pool.sum.recoveredMm3 > 0. );
	assert( simd_length( before - visitor.velocity * visitor.mm3 ) < .000001f );
	assert( std::abs( visitor.mm3 - total ) < .0000001 );
	auto v = visitor;
	v.signature = 23;
	v.impact.toPeak = .1f;
	v.age = .2f;
	v.position = { .13f, .04f };
	pool.trail.used = Furrow::count;
	drawOut( pool, v, {}, dt, a, coat );
	assert( v.mm3 == visitor.mm3 && pool.sum.traceLimits == 1 );
	std::printf( "Contact radius %.4f to %.4f mm, longest aspect %.3f, travel %.2f mm, peak trace %.5f mm3. "
				 "Pickup %.5f mm3.\n",
				 initial, largest, longest, advance, smear, pool.sum.recoveredMm3 );
}
// A lobed contact has both protruding fingers and dry gaps. A circular
// collision surrogate misses the former and fills the latter.
void transferAtEdge() {
	Bead drop{}, visitor{};
	drop.radiusMm = 1.f;
	drop.age = .043f;
	drop.cosine = .995f;
	drop.impact = { 2.15f, drop.age };
	visitor.cosine = .75f;
	visitor.radiusMm = .016f;
	unsigned hit = 0, gap = 0;
	double worstArea = 0., worstSlope = 0.;
	for ( unsigned k = 1; k < 36; ++k ) {
		drop.signature = ( k * 657u ) % 32767u + 1u;
		const unsigned mark = impression( drop );
		double area = 0.;
		float high = 1.f, low = 1.f;
		V2 peak{}, trough{};
		for ( unsigned j = 0; j < 2048; ++j ) {
			const float t = j * ( 2.f * pi / 2048.f );
			const auto q = rimAt( t, mark );
			const float slope = ( rimAt( t + .001f, mark ).radius - rimAt( t - .001f, mark ).radius ) / .002f;
			worstSlope = std::max( worstSlope, std::abs( double( q.derivative ) - slope ) );
			assert( q.radius > .46f && q.radius < 1.53f );
			area += q.radius * q.radius / 2048.;
			if ( q.radius > high ) {
				high = q.radius;
				peak = V2{ std::cos( t ), std::sin( t ) };
			}
			if ( q.radius < low ) {
				low = q.radius;
				trough = V2{ std::cos( t ), std::sin( t ) };
			}
		}
		worstArea = std::max( worstArea, std::abs( area - 1. ) );
		assert( high > 1.1f && low < .90f );
		visitor.position = peak * ( high - .023f );
		assert( shareLine( drop, visitor ) && shareLine( visitor, drop ) );
		++hit;
		visitor.position = trough * ( low + .054f );
		assert( !shareLine( drop, visitor ) && !shareLine( visitor, drop ) );
		++gap;
		// Neither endpoint overlaps. A real sweep must still meet.
		const V2 across{ 6.f, .4f };
		visitor.position = .5f * across;
		assert( !shareLine( visitor, drop ) && shareLine( drop, visitor, across ) &&
				shareLine( visitor, drop, -across ) );
		visitor.position.y += 2.f;
		assert( !shareLine( drop, visitor, across ) );
	}
	assert( worstArea < .000002 && worstSlope < .002 );
	std::printf( "Lobes %u contacts and %u dry gaps. Worst area error %.8g, derivative %.6g. Forward and "
				 "reverse sweeps agree.\n",
				 hit, gap, worstArea, worstSlope );
}
// There are no other drops in this control. The rear of the contact
// can lag motion without building a trail on an undisturbed pane.
void pressThenRelease() {
	const auto& a = base.data;
	const auto coat = Coating::from( a );
	Film wet{}, still{};
	Bead d{};
	d.mm3 = .20115714f;
	d.signature = 0x7b55;
	d.impact = { 2.85f, .054f };
	d.velocity = { 3.f, 39.f };
	receiveDrop( wet, d, a, coat );
	d.impact = { 1.f, 0.f };
	d.velocity = {};
	receiveDrop( still, d, a, coat );
	float peak = 0.f, late = 0.f, furthest = 0.f;
	unsigned remaining = 0;
	for ( unsigned j = 0; j < 300; ++j ) {
		const V2 load{ 0.f, 9.80665f };
		move( wet, a, coat, load, dt, 0.f );
		move( still, a, coat, V2{}, dt, 0.f );
		assert( still.count == 1 && !still.trail.used && simd_length( still.beads[0].pinningMm ) == 0.f );
		assert( wet.count == 1 && !wet.sum.traceLimits && !wet.contacts.used && !wet.sum.merges );
		const auto& b = wet.beads[0];
		assert( std::abs( wet.storedMm3() + wet.sum.lostMm3 - d.mm3 ) < .000001f );
		peak = std::max( peak, b.radiusMm );
		if ( j < 6 )
			assert( !wet.trail.used );
		if ( j == 6 ) {
			remaining = wet.trail.used;
			assert( remaining > 0 );
			for ( unsigned k = 0; k < remaining; ++k ) {
				const auto& edge = wet.trail.marks[k];
				assert( edge.source == b.source );
				furthest = std::max( furthest, simd_length( edge.first - b.position ) );
			}
		}
		if ( j == 108 )
			late = wetShape( b ).stretch;
	}
	auto& moving = wet.beads[0];
	assert( peak > 1.f && furthest > 1.f && late > 1.7f && moving.pinningMm.y > 0.f );
	const float accrued = simd_length( moving.pinningMm );
	moving.velocity = {};
	for ( unsigned k = 0; k < 3 * 120; ++k )
		move( wet, a, coat, V2{}, dt, 0.f );
	assert( simd_length( wet.beads[0].pinningMm ) < .02f * accrued );
	assert( wetShape( wet.beads[0] ).stretch < 1.05f && !wet.trail.used );
	std::printf( "Recoil deposits %u, farthest %.4f mm, later aspect %.3f, residual lag %.7f mm. Stationary "
				 "control leaves a clear path.\n",
				 remaining, furthest, late * late, simd_length( wet.beads[0].pinningMm ) );
}
// Whole-camera path including incident direction and sky visibility.
// Count only first arrivals. A detached tip is water from a previous hit.
void severity( float wind ) {
	const auto& a = base.data;
	constexpr unsigned minute = 60 * 120;
	const auto stand = mount( {}, V3{ 1, 0, 0 }, a );
	const auto open = []( V3, V3 ) { return false; };
	const auto roof = []( V3, V3 ) { return true; };
	unsigned prior = 0;
	for ( float rain : { 0.f, .06f, .25f, .5f, .8f, 1.f } ) {
		Registry world;
		auto camera = world.create();
		attach( world, camera, { 1896, 0, 0x46524f4e54454cULL } );
		physics::field::Column air;
		air.condition( { { -wind, 1.8f, 0 }, gravity, rain, 0, 0, 12, .87f } );
		unsigned count = 0;
		for ( unsigned tick = 0; tick < minute * 2; ++tick ) {
			air.integrate( dt );
			expose( world, camera, air, gravity, stand, dt, tick == 0, false, open );
			const auto& film = read( world, camera ).film();
			count += film.contacts.used;
			assert( film.sum.impacts == count && !film.contacts.excess && !film.sum.overflows &&
					!film.sum.traceLimits );
		}
		for ( unsigned tick = 0; tick < 120 * 4; ++tick ) {
			air.integrate( dt );
			if ( tick < 120 * 2 )
				expose( world, camera, air, gravity, stand, dt, false, true, open );
			else
				expose( world, camera, air, gravity, stand, dt, false, false, roof );
			const auto& film = read( world, camera ).film();
			assert( !film.contacts.used && !film.following && film.sum.impacts == count );
		}
		std::printf( "Lens rain %.2f, wind %.1f, %.1f contacts/min over 120s, blocked 0.\n", rain, wind,
					 count * .5 );
		assert( rain > 0.f ? count > prior : count == 0 );
		prior = count;
	}
	Catchment bins{};
	bins[0].kgM2S = FOrraPrecipitation::LiquidKgM2S( 1.f );
	assert( pumpRate( bins, 0.f ) == 0. && pumpRate( bins, 1.f ) == 1. );
	assert( std::abs( pumpRate( bins, .125f ) - .125 ) < 1.e-6 );
	bins[0].kgM2S *= .25f;
	assert( std::abs( pumpRate( bins, 1.f ) - .4 ) < 1.e-6 );
	assert( pumpRate( {}, 1.f ) == 0. );
}
void duration( float wind ) {
	const auto& a = base.data;
	Registry world;
	auto camera = world.create();
	attach( world, camera, { 1896, 0, 0x46524f4e54454cULL } );
	physics::field::Column air;
	const auto stand = mount( {}, V3{ 1, 0, 0 }, a );
	auto start = [&]( float rain, float airC, float humidity ) {
		air.condition( { { -wind, 1.8f, 0 }, gravity, rain, 0, 0, airC, humidity } );
	};
	start( 1, 12, .87f );
	constexpr unsigned minute = 60 * 120;
	unsigned count = 0, peak = 0, total = 0, lo = ~0u, hi = 0;
	double gap = 0., last = -1.;
	bool uneven = false, paired = false, quiet = false;
	for ( unsigned i = 0; i < 15 * minute; ++i ) {
		if ( i == 12 * minute )
			start( 0, 23, .5f );
		const bool roof = i >= 12 * minute || ( i >= 11 * minute && i % 1200 < 600 );
		air.integrate( dt );
		expose( world, camera, air, gravity, stand, dt, false, roof, []( V3, V3 ) { return false; } );
		const auto& f = read( world, camera ).film();
		assert( !f.sum.overflows && !f.sum.traceLimits && !f.contacts.excess );
		assert( f.contacts.used <= 1 && ( !roof || !f.contacts.used ) );
		if ( f.contacts.used ) {
			const double now = ( i + double( f.contacts.events[0].fraction ) ) / 120.;
			if ( last >= 0. ) {
				const double delta = now - last;
				assert( delta + .001 >= .062 * a.recoverySeconds * ( 1. - a.intervalVariation ) );
				paired |= delta < 1.;
				quiet |= delta > 1.75 * a.recoverySeconds;
				uneven |= gap > 0. && std::abs( gap - delta ) > 1.;
				gap = delta;
			}
			last = now;
			++count;
			++total;
		}
		assert( total == f.sum.impacts );
		if ( i % 2 ) {
			Packet p{};
			p.project( read( world, camera ), { 3840, 2160 }, 3840, 61.44, 457, 1.333f );
			peak = std::max( peak, p.visible );
		}
		if ( i % minute + 1 == minute ) {
			if ( i < 11 * minute ) {
				lo = std::min( lo, count );
				hi = std::max( hi, count );
			}
			count = 0;
			const auto& s = f.sum;
			assert( std::abs( f.storedMm3() + s.dryMm3 + s.lostMm3 - s.caughtMm3 ) <
					.00005 * s.caughtMm3 + .000001 );
			assert( s.impacts + s.pinches == s.merges + s.departures + s.evaporated + f.count );
		}
	}
	const auto& f = read( world, camera ).film();
	assert( lo >= 12 && hi <= 36 && uneven && paired && quiet );
	if ( f.count || f.trail.used ) {
		std::printf( "Drying failure wind %.2f, %u beads, %u marks.\n", wind, f.count, f.trail.used );
		for ( unsigned i = 0; i < f.count; ++i ) {
			const auto& b = f.beads[i];
			std::printf( "Remaining tag %u age %.4f s %.8f mm3, pos mm %.4f %.4f, speed %.5f mm/s\n",
						 b.signature, b.age, b.mm3, b.position.x, b.position.y, simd_length( b.velocity ) );
		}
	}
	assert( !f.count && !f.trail.used && !active( read( world, camera ), air ) );
	std::printf( "Wind %.1f full minutes %u..%u. Wet peak %u, %u first contacts. No sheltered admissions or "
				 "stuck water.\n",
				 wind, lo, hi, peak, total );
}

// Exercise a physical deposit, the wet rim, the detached tips and
// later interaction. Do not count a collision with the glass as a
// collision between different arrivals.
void breakup() {
	const auto& a = base.data;
	const auto coat = Coating::from( a );
	const V2 load{ 0.f, 9.80665f };
	unsigned broken = 0, joins = 0, spread = 0;
	double worst = 0.;
	for ( unsigned shapeNo = 1; shapeNo <= 48; ++shapeNo ) {
		const float r = .32f + float( shapeNo % 9 ) * .035f;
		Bead drop{};
		drop.signature = 1u + ( 0x293du * shapeNo ) % 32767;
		drop.position = { -2.f, -3.f };
		drop.velocity = { 5.f, 42.f };
		drop.mm3 = sphere * r * r * r;
		drop.impact = Impact::water( r, 7.f, a, coat );
		drop.impact.toPeak += .088f;
		Film f{};
		receiveDrop( f, drop, a, coat );
		const float initial = f.beads[0].radiusMm;
		float widest = 0.f;
		bool followed = false;
		for ( unsigned i = 0; i < 240; ++i ) {
			const auto prior = f.sum.pinches;
			move( f, a, coat, load, dt, 0.f );
			assert( !f.contacts.used && f.sum.impacts == 1 && f.sum.merges == f.sum.reunions );
			assert( !f.sum.overflows && !f.sum.traceLimits );
			assert( 1 + f.sum.pinches == f.sum.merges + f.sum.departures + f.count );
			worst = std::max( worst, std::abs( f.sum.caughtMm3 - f.sum.lostMm3 - f.storedMm3() ) );
			if ( f.count )
				widest = std::max( widest, f.beads[0].radiusMm );
			if ( prior != f.sum.pinches ) {
				assert( !prior && i * dt < drop.impact.toPeak && ( i + 1 ) * dt >= drop.impact.toPeak );
				assert( f.count > 1 && f.trail.used && f.beads[0].mm3 > .70f * drop.mm3 );
				++broken;
				for ( unsigned j = 1; j < f.count; ++j ) {
					const auto& q = f.beads[j];
					assert( q.satellite && q.source == 1 && q.mm3 > 0 && q.age == 0 && !q.impact.weber );
					assert( simd_dot( q.runoutMm, q.position - f.beads[0].position ) > 0 );
					for ( unsigned k = 0; k < j; ++k )
						assert( !shareLine( q, f.beads[k] ) );
					bool stem = false;
					for ( unsigned k = 0; k < f.trail.used; ++k )
						stem |= simd_all( f.trail.marks[k].last == q.position ) &&
								f.trail.marks[k].source == q.source;
					assert( stem );
				}
			}
			for ( unsigned j = 0; j < f.count; ++j ) {
				const auto& q = f.beads[j];
				if ( !q.satellite || q.age <= .006f || q.age > .028f )
					continue;
				for ( unsigned k = 0; k < f.trail.used; ++k ) {
					const auto& t = f.trail.marks[k];
					if ( simd_all( q.position == t.last ) && simd_length( t.first - t.last ) > .02f )
						followed = true;
				}
			}
		}
		assert( widest > 1.5f * initial );
		joins += f.sum.reunions;
		spread += followed;
		// With the same geometry and water but no normal impulse,
		// or without adhesive retention, no water breaks away.
		for ( bool noAdhesion : { false, true } ) {
			auto material = a;
			auto quiet = drop;
			if ( noAdhesion )
				material.retention = 0.f;
			else
				quiet.impact = Impact::water( r, .1f, material, coat );
			auto c = Coating::from( material );
			Film single{};
			receiveDrop( single, quiet, material, c );
			for ( unsigned i = 0; i < 72; ++i )
				move( single, material, c, V2{}, dt, 0.f );
			assert( !single.sum.pinches && single.count == 1 );
		}
	}
	std::printf( "Incoming group broken %u spread %u joins %u worst %.9g.\n", broken, spread, joins, worst );
	assert( broken && spread && joins && worst < .00001 );
	// A separate arrival on an existing footprint remains a collision
	// between two original drops even if one of them is already at rest.
	Film pair{};
	Bead seed{};
	seed.signature = 71;
	seed.mm3 = .23f;
	receiveDrop( pair, seed, a, coat );
	seed.position.x = .2f;
	receiveDrop( pair, seed, a, coat );
	assert( pair.sum.impacts == 2 && !pair.sum.pinches && pair.sum.merges == 1 && !pair.sum.reunions );
	assert( pair.count == 1 && std::abs( pair.storedMm3() - .46 ) < .0000001 );
	std::printf( "Rim tests 48 supplied, %u split, %u wet branches in motion, %u rejoined. Independent pair "
				 "separated in accounting. Max drift %.8g mm3.\n",
				 broken, spread, joins, worst );
}

// Integrate the exact boundary against the conservative spatial bounds.
// Confirm its wet head and trailing contact on both sides of a turn,
// checking the analytic inverse against the original contact point.
void curvedPath() {
	Bead q{};
	q.signature = 0x69ab;
	q.cosine = .83f;
	q.radiusMm = .7f;
	q.mm3 = .3f;
	q.stretch = { 0.f, 1.4f };
	const ContactLine straight( q );
	const V2 rear = straight.at( -.5f * pi );
	q.pinningMm = { 0.f, 2.f };
	assert( simd_all( ContactLine( q ).at( -.5f * pi ) == rear ) );
	for ( float sign : { -1.f, 1.f } ) {
		q.pinningMm = { sign * 1.6f, 2.f };
		ContactLine turn( q );
		V2 tail = turn.at( -.5f * pi );
		assert( sign * tail.x < sign * rear.x - .015f && std::abs( tail.y - rear.y ) < .00001f );
		for ( unsigned i = 0; i < 180; i++ ) {
			const float t = 2.f * pi * float( i ) / 180.f;
			const V2 ds = simd_normalize( turn.at( t + .0008f ) - turn.at( t - .0008f ) );
			const V2 n = turn.outward( t );
			assert( std::abs( simd_dot( n, ds ) ) < .005f && n.x * ds.y - n.y * ds.x > .999f );
		}
	}
	const auto& a = base.data;
	auto coat = Coating::from( a );
	Film trail{};
	double worst = 0;
	unsigned narrowed = 0;
	for ( unsigned i = 0; i < 16; i++ ) {
		const float r = .03f + .009f * i;
		const float h = r * ( .035f + .037f * i );
		const float water = 4.f / 3.f * r * h * 2.f;
		trail.trail.marks[trail.trail.used++] = { { 0, 0 }, { 2, 0 }, r, h, water, 0.f };
	}
	const double stored = trail.storedMm3();
	for ( unsigned j = 0; j < 300; ++j )
		drain( trail, 1.f / 120.f, a, coat );
	for ( unsigned i = 0; i < trail.trail.used; i++ ) {
		const auto& r = trail.trail.marks[i];
		const double wet = 4. / 3. * r.wetHeight() * r.wetRadius() * 2.;
		worst = std::max( worst, std::abs( wet / r.mm3 - 1. ) );
		narrowed += r.fraction < .999f;
		assert( r.fraction <= 1.f && r.fraction > 0.f );
	}
	assert( narrowed && narrowed < 16 && std::abs( stored - trail.storedMm3() ) < 1.e-9 && worst < 1.e-5 );
	std::printf( "Moving rear, signed normal and straight controls. %u/16 trails narrowed, residual %.7g.\n",
				 narrowed, worst );
}
void ribbon() {
	double inverse = 0., bend = 0., area = 0., across = 0., behind = 0.;
	unsigned checks = 0;
	for ( unsigned i = 0; i < 32; ++i ) {
		const float angle = float( i ) * 2.f * pi / 32.f;
		const V2 axis{ std::cos( angle ), std::sin( angle ) };
		Bead b{};
		b.cosine = .68f;
		b.radiusMm = .641f;
		b.pinningMm = V2{ .31f, -.59f } * float( i % 4 );
		b.signature = unsigned( ( i * 15227u ) % 32767u ) + 1;
		b.impact.toPeak = .095f;
		for ( float age : { .01f, .095f, .151f, .25f, .53f } ) {
			b.age = age;
			for ( float s : { 0.f, .055f, .39f, .97f, 1.89f } ) {
				b.stretch = s * axis;
				const ContactLine line( b );
				const auto wet = runner( line.foot, line.mark );
				const float outer = singleRange( b );
				double integral = 0;
				const unsigned n = 2048;
				V2 previous = line.at( 0.f );
				for ( unsigned sample = 1; sample <= n; ++sample ) {
					const float t = float( sample ) * 2.f * pi / n;
					const V2 p = line.at( t );
					integral += double( previous.x ) * p.y - double( previous.y ) * p.x;
					previous = p;
					const V2 d = simd_normalize( p );
					assert( simd_length( p ) < outer + .00001f );
					assert( simd_dot( p, d ) <= reachMm( line, d ) + .00001f );
					for ( V2 bound : { V2{ -.8f, .6f }, V2{ .6f, .8f }, V2{ 1.f, 0.f } } )
						assert( simd_dot( p, bound ) <= reachMm( line, bound ) + .00001f );
					const V2 q = V2{ std::cos( t ), std::sin( t ) } * rimAt( t, line.mark ).radius;
					const float u = runnerFrom( wet, simd_dot( p, line.axis ) / b.radiusMm );
					const float v =
						runnerSlope( wet, u ) * ( simd_dot( p, line.side ) / b.radiusMm - turnAt( wet, u ) );
					inverse = std::max( inverse, double( simd_length( u * line.axis + v * line.side - q ) ) );
					const auto at = [&]( float k ) {
						const float w = k * simd_dot( q, line.axis );
						return b.radiusMm *
							   ( runnerAt( wet, w ) * line.axis +
								 line.side * ( k * simd_dot( q, line.side ) / runnerSlope( wet, w ) +
											   turnAt( wet, w ) ) );
					};
					assert( line.contains( at( .998f ) ) && !line.contains( at( 1.002f ) ) );
					const float step = .002f;
					const float difference =
						( runnerSlope( wet, u + step ) - runnerSlope( wet, u - step ) ) / ( 2.f * step );
					if ( std::abs( u ) > step )
						bend = std::max( bend, double( std::abs( difference - runnerBend( wet, u ) ) ) );
					++checks;
				}
				area = std::max( area, std::abs( .5 * integral / ( pi * b.radiusMm * b.radiusMm ) - 1. ) );
				if ( age > .52f && s > 1.8f ) {
					across += double( line.foot.stretch ) / wet.front;
					behind += -runnerAt( wet, -1.f );
				}
			}
		}
	}
	std::printf( "Travel shape %u contour points. Max inverse %.8g change in slope %.8g area %.8g. Head width "
				 "%.3f x linear, rear extent %.3f radii.\n",
				 checks, inverse, bend, area, across / 32., behind / 32. );
	assert( inverse < 2.e-5 && bend < .0015 && area < .00025 );
}

// A cap sliding across a resting deposit must keep its two old
// wet footprints at first touch, including the smaller outer lip.
// Reverse the encounter and check both the geometric and volume
// centres, the complete relaxation, and a third incoming contact.
void connected() {
	const auto& design = base.data;
	const auto coat = Coating::from( design );
	double moment = 0., wet = 0., water = 0., closing = 0.;
	unsigned spans = 0, outside = 0, histories = 0;
	for ( unsigned az = 0; az < 24; ++az ) {
		const float angle = az * pi / 12.f;
		const V2 axis = V2{ std::cos( angle ), std::sin( angle ) };
		Bead big{}, small{};
		big.signature = 239;
		small.signature = 837;
		big.mm3 = .31f;
		small.mm3 = .011f + .001f * ( az % 6 );
		big.age = .9f;
		small.age = .6f;
		big.impact.ratio = small.impact.ratio = 1.f;
		small.satellite = true;
		big.source = small.source = 1;
		shape( big, design, coat );
		shape( small, design, coat );
		float lo = 0.f, hi = 2.f * ( big.radiusMm + small.radiusMm );
		for ( int i = 0; i < 18; ++i ) {
			float u = .5f * ( lo + hi );
			small.position = axis * u;
			if ( shareLine( big, small ) )
				lo = u;
			else
				hi = u;
		}
		small.position = axis * ( lo - .002f );
		assert( shareLine( big, small ) );
		for ( bool reverse : { false, true } ) {
			Bead bead = reverse ? small : big;
			join( bead, reverse ? big : small, design, coat );
			assert( bead.neck.seconds > 0.f );
			float prior = 1.e3f, load = small.mm3 + 1.e-6f;
			for ( int step = 0; step < 128; ++step ) {
				bead.age = bead.neck.seconds * ( float( step ) / 128.f );
				shape( bead, design, coat );
				Bead a, b;
				assert( lobes( bead, a, b ) );
				const float span = simd_length( a.position - b.position );
				assert( span <= prior && b.mm3 <= load );
				prior = span;
				load = b.mm3;
				assert( shareLine( a, b ) );
				if ( step == 0 ) {
					assert( a.signature == big.signature && b.signature == small.signature );
					closing = std::max( closing, double( simd_length( a.position - big.position ) ) );
					closing = std::max( closing, double( simd_length( b.position - small.position ) ) );
					closing = std::max( closing, std::abs( double( b.radiusMm ) - small.radiusMm ) );
					Bead visitor = small;
					visitor.position += axis * ( 1.47f * small.radiusMm );
					auto aggregate = bead;
					aggregate.neck = {};
					if ( !shareLine( aggregate, visitor ) && shareLine( b, visitor ) ) {
						assert( shareLine( bead, visitor ) && shareLine( visitor, bead ) );
						++outside;
					}
				}
				const V2 p = ( a.mm3 * a.position + b.mm3 * b.position ) / bead.mm3;
				moment = std::max( moment, double( simd_length( p - bead.position ) ) );
				water = std::max( water, std::abs( double( a.mm3 ) + b.mm3 - bead.mm3 ) );
				wet =
					std::max( wet, std::abs( double( std::hypot( a.radiusMm, b.radiusMm ) ) - bead.radiusMm ) );
				assert( a.cosine > 0.f && b.cosine > 0.f && a.cosine < 1.f && b.cosine < 1.f );
				assert( rangeMm( bead ) + .00001f >=
						singleRange( a ) + simd_length( a.position - bead.position ) );
				assert( rangeMm( bead ) + .00001f >=
						singleRange( b ) + simd_length( b.position - bead.position ) );
				++spans;
			}
			bead.age = bead.neck.seconds;
			Bead l, r;
			assert( !lobes( bead, l, r ) );
			++histories;
		}
	}
	std::printf( "Connected %u histories, %u intervals. First touch %.8g mm centre drift %.8g mm "
				 "volume %.8g mm3 equivalent radius %.8g mm. %u contacts outside aggregate.\n",
				 histories, spans, closing, moment, water, wet, outside );
	assert( closing < 2.e-5 && moment < 2.e-6 && wet < 2.e-6 && water < 2.e-7 && outside > 0 );
}

// A piece of the same rim can be caught while it still has a
// moving edge. Check the contour itself on both sides of contact.
// Remove the elapsed sheet time to reproduce the previous jump.
void gathering() {
	const auto& a = base.data;
	const auto coat = Coating::from( a );
	double error = 0., volume = 0., reset = 0., jump = 0.;
	unsigned linked = 0, joins = 0, gaps = 0;
	for ( unsigned k = 0; k < 32; ++k ) {
		const float theta = 2.f * pi * k / 32;
		V2 ray{ std::cos( theta ), std::sin( theta ) };
		Bead head{}, tip{};
		head.signature = 1u + ( 2369u * k + 17u ) % 32767u;
		head.source = tip.source = 1;
		head.mm3 = .37f + .08f * float( k % 7 );
		head.stretch = V2{ -.45f, 1.35f };
		head.impact = { 1.59f, .088f, 718.f, { -.28f, .66f } };
		head.age = .093f + .011f * float( k % 9 );
		tip.signature = 1u + ( 8137u * k + 108u ) % 32767u;
		tip.mm3 = head.mm3 * ( .012f + .004f * float( k % 7 ) );
		tip.satellite = true;
		tip.impact.ratio = 1.f;
		tip.age = head.age - .088f;
		tip.stretch = .44f * ray;
		shape( head, a, coat );
		shape( tip, a, coat );
		float lo = 0, hi = rangeMm( head ) + rangeMm( tip );
		for ( unsigned it = 0; it < 18; ++it ) {
			tip.position = .5f * ( lo + hi ) * ray;
			if ( shareLine( head, tip ) )
				lo = .5f * ( lo + hi );
			else
				hi = .5f * ( lo + hi );
		}
		tip.position = ray * ( lo - .006f );
		assert( shareLine( head, tip ) );
		for ( bool first : { true, false } ) {
			Bead combined = first ? head : tip;
			join( combined, first ? tip : head, a, coat );
			assert( combined.age == 0.f && combined.peakTime() == 0.f && !combined.impact.weber );
			Bead one, two;
			assert( lobes( combined, one, two ) );
			assert( impression( one ) == impression( head ) && impression( two ) == impression( tip ) );
			Bead restart = one;
			restart.carriedSeconds = restart.impact.toPeak = 0.f;
			auto distance = []( const Bead& q, const Bead& r ) {
				ContactLine x( q ), y( r );
				double worst = 0.;
				for ( unsigned j = 0; j < 144; ++j ) {
					const float t = 2.f * pi * j / 144.f;
					worst = std::max(
						worst, double( simd_length( q.position + x.at( t ) - r.position - y.at( t ) ) ) );
				}
				return worst;
			};
			error = std::max( { error, distance( one, head ), distance( two, tip ) } );
			reset = std::max( reset, distance( restart, head ) );
			++joins;
			for ( unsigned i = 1; i < 48; ++i ) {
				combined.age = combined.neck.seconds * float( i ) / 48.f;
				shape( combined, a, coat );
				Bead old = one;
				assert( lobes( combined, one, two ) );
				volume = std::max( volume, std::abs( double( one.mm3 ) + two.mm3 - combined.mm3 ) );
				jump = std::max( jump, distance( one, old ) );
				if ( shareLine( one, two ) )
					++linked;
				else
					++gaps;
			}
		}
	}
	std::printf( "Gathering %u joins, gap %u linked %u. Touch %.7g mm, deleted clock %.6g mm. Step %.7g mm "
				 "volume error %.6g mm3.\n",
				 joins, gaps, linked, error, reset, jump, volume );
	assert( joins == 64 && error < 4.e-5 && reset > .4 && volume < 2.e-7 && !gaps );
}

// Integrate the shutter across two independent histories. Deleting
// the outgoing paths must reproduce the missing part of the contact.
void junction() {
	const auto& a = base.data;
	const auto coat = Coating::from( a );
	const float shutter = physics::fall::sample.sampleSeconds;
	unsigned controls = 0;
	double worst = 0.;
	for ( unsigned pair : { 1u, 2u } )
		for ( unsigned step = 0; step <= 16; ++step ) {
			Filter glass{ { &base, {}, { 36, 0, 42 } } };
			auto& f = glass.glass.state;
			f.revision = 1;
			f.count = 1;
			auto& b = f.beads[0];
			b.signature = 47;
			b.source = 1;
			b.age = .6f;
			b.mm3 = .2f;
			b.impact.ratio = 1.f;
			shape( b, a, coat );
			Bead tip = b;
			tip.position.x = b.radiusMm * .6f;
			tip.mm3 = .023f;
			tip.age = pair == 1 ? 0.f : .023f;
			tip.signature = 146;
			tip.source = pair == 1 ? 2 : b.source;
			tip.satellite = pair == 2;
			shape( tip, a, coat );
			if ( pair == 1 )
				receiveDrop( f, tip, a, coat );
			else {
				f.beads[f.count++] = tip;
				move( f, a, coat, {}, shutter, 0.f );
			}
			assert( f.count == 1 && f.sum.merges == 1 && f.closing.used == pair );
			const double water = f.storedMm3();
			const float fraction = float( step ) / 16.f;
			if ( step )
				move( f, a, coat, {}, fraction * shutter, 0.f );
			auto weight = [&] {
				Packet p{};
				p.project( glass, { 1920, 1080 }, 1920, 30.72f, 457, 1.333f );
				double w = 0.;
				for ( unsigned i = 0; i < p.samples; ++i )
					if ( !( p.tiles.material[i] & 0x80000000u ) )
						w += 1. - double( p.tiles.absent[i] ) / 65535.;
				return w;
			};
			const auto h = stamp( f );
			const auto expected = fraction + double( pair ) * ( 1. - fraction );
			const auto complete = weight();
			worst = std::max( worst, std::abs( complete - expected ) );
			const auto saved = f.closing;
			f.closing.used = 0;
			const auto missing = weight();
			assert( std::abs( missing - fraction ) < .00005 );
			if ( step < 16 ) {
				assert( stamp( f ) != h && missing < complete );
				++controls;
			}
			f.closing = saved;
			assert( stamp( f ) == h && std::abs( f.storedMm3() - water ) < .000001 );
			move( f, a, coat, {}, shutter, 0.f );
			assert( f.closing.used == 0 && std::abs( weight() - 1. ) < .00005 );
			assert( !f.contacts.used && !f.sum.traceLimits );
		}
	std::printf( "Junction shutter residual %.8g. %u incomplete exposures caught.\n", worst, controls );
	assert( controls == 32 && worst < .00008 );
}

// The candidate sequence is separate from a spatial sample. A
// site change cannot reseed the timing, mutate the past, or project
// old wet glass back onto the street.
void locations() {
	const auto& a = base.data;
	auto open = a;
	open.hoodMm = 0;
	open.recoverySeconds = 0;
	const Resource<Design> inlet{ base.uuid, open };
	Registry world;
	auto l = world.create(), r = world.create(), repeat = world.create();
	for ( auto entity : { l, r, repeat } )
		attach( world, entity, { 1896, 0, 0x46524f4e54454cULL }, inlet );
	Catchment rain{};
	rain[0].relativeMps = { -5.f, 0.f, -2.f };
	rain[0].dropsM2S = 1000;
	rain[0].radiusCm = .045f;
	V3 site{ 317.f, -15.f, 146.f };
	unsigned observed = 0, seats = 0;
	for ( unsigned i = 0; i < 720; ++i ) {
		for ( auto entity : { l, r, repeat } ) {
			auto pos = site;
			if ( entity == r )
				pos.y += 2.f * physics::rain_path::pitchCm;
			FilmStep f{ mount( pos, V3{ 1, 0, 0 }, a ), {}, gravity, dt, 12.f, .7f, false, true };
			commit( world, entity, f, rain );
		}
		const auto& x = read( world, l ).film();
		const auto& y = read( world, r ).film();
		assert( stamp( x ) == stamp( read( world, repeat ).film() ) );
		assert( x.wait == y.wait && x.contacts.used == y.contacts.used );
		for ( unsigned j = 0; j < x.contacts.used; ++j ) {
			const auto& u = x.contacts.events[j];
			const auto& v = y.contacts.events[j];
			assert( u.fraction == v.fraction && u.normalMps == v.normalMps && u.volumeMm3 == v.volumeMm3 );
			++observed;
			seats += std::abs( u.across - v.across ) > .02f;
		}
	}
	assert( observed > 8 && seats > observed / 2 &&
			stamp( read( world, l ).film() ) != stamp( read( world, r ).film() ) );
	std::printf( "%u identical incident times, speeds and volumes on two receivers. Different seats, "
				 "repeatable at source.\n",
				 observed );
}

// Hold size, incidence and substrate fixed. A single repeated
// geometry or a global skew of the fall fails these paired controls.
// Every drag direction must start at the same force threshold for
// a given wet footprint. Above threshold, the in-plane slip and
// resisting acceleration obey the same two-axis momentum balance.
void breakAway() {
	auto a = base.data;
	const auto coat = Coating::from( a );
	float worst = 0.f;
	unsigned count = 0;
	for ( unsigned i = 1; i <= 64; ++i ) {
		Bead b{};
		b.signature = 1u + ( i * 10391u ) % 32767u;
		b.mm3 = .129f;
		b.impact.ratio = 1.f;
		shape( b, a, coat );
		const float m = ( .002f * b.radiusMm ) / ( density * 1.e-9f * b.mm3 );
		const float mu = m * coat.retention * ( .41f + .74f * wetVariation( b.signature, 7u ) );
		const float lane = wetVariation( b.signature, 8u );
		const float heading = 1.77f * ( lane - .5f ) + .31f * std::sin( 6.28f * lane );
		const V2 cross = { std::cos( heading ), -std::sin( heading ) };
		const V2 axis = { -cross.y, cross.x };
		const float drag = a.drag * a.viscosityPaS * m * ( .58f + .43f * wetVariation( b.signature, 10u ) );
		const float q = wetVariation( b.signature, 9u );
		const V2 k = { drag, drag * ( 1.f + 5.5f * q * q ) };
		for ( float time : { 1.f / 120, 1.f / 240, .0003f } ) {
			const V2 response = { -std::expm1( -k.x * time ) / k.x, -std::expm1( -k.y * time ) / k.y };
			for ( int n = 0; n < 32; ++n ) {
				const float angle = pi * n / 16.f;
				V2 force = { std::cos( angle ), std::sin( angle ) };
				auto low = b;
				slide( low, a, coat, .999f * mu * force, time );
				assert( simd_all( low.velocity == 0.f ) && simd_all( low.position == 0.f ) );
				for ( float factor : { 1.01f, 1.6f, 20.f } ) {
					auto high = b;
					const V2 load = force * ( factor * mu );
					slide( high, a, coat, load, time );
					assert( simd_dot( high.velocity, load ) > 0.f && simd_dot( high.position, load ) > 0.f );
					const V2 v = high.velocity * .001f;
					const V2 acceleration =
						simd_dot( v, axis ) / response.x * axis + simd_dot( v, cross ) / response.y * cross;
					worst = std::max( worst, simd_length( acceleration + mu * simd_normalize( v ) - load ) /
												 simd_length( load ) );
					++count;
				}
			}
		}
	}
	std::printf( "Anisotropic release %u moving controls. Worst relative acceleration residual %.9g.\n", count,
				 worst );
	assert( worst < .00002f );
}
// Track individual branches down to their deposited film. Each branch
// is already part of the parent receipt. Test finite travel, an
// independently arrested peer and sub-shutter support on a level plate.
void secondary() {
	const auto& a = base.data;
	const auto coat = Coating::from( a );
	unsigned shortRun = 0, longRun = 0, marked = 0, joins = 0, bent = 0;
	float furthest = 0.f;
	double worst = 0.;
	for ( unsigned i = 0; i < 128; ++i ) {
		Film f{};
		Bead b{};
		b.mm3 = .37f + .64f * ( float( i % 11 ) / 10.f );
		b.signature = 1u + ( 571u * i + 93u ) % 32767u;
		b.impact = { 2.28f, .091f, 708.f, { .12f, .68f } };
		b.age = b.impact.toPeak;
		receiveDrop( f, b, a, coat );
		breakRim( f, f.beads[0], a, coat, V2{ 0.f, 9.8f } );
		Film before = f;
		for ( unsigned age = 0; age < 78; ++age ) {
			move( f, a, coat, {}, dt, 0.f );
			assert( f.sum.impacts == 1 && !f.contacts.used && !f.sum.traceLimits && !f.sum.overflows );
			assert( f.sum.impacts + f.sum.pinches == f.count + f.sum.merges + f.sum.departures );
			worst = std::max( worst, std::abs( f.storedMm3() + f.sum.lostMm3 - f.sum.caughtMm3 ) );
			for ( unsigned j = 0; j < f.count; ++j ) {
				const auto& q = f.beads[j];
				if ( !q.satellite || q.age > dt * 1.1f || f.sum.merges )
					continue;
				for ( unsigned k = 1; k < before.count; ++k ) {
					const auto& from = before.beads[k];
					if ( from.signature != q.signature )
						continue;
					assert( simd_length( q.position + wetAdvance( q, -dt ) - from.position ) < .00001f );
				}
			}
		}
		joins += f.sum.reunions;
		if ( f.sum.merges )
			continue;
		for ( unsigned j = 1; j < f.count; ++j ) {
			const auto& q = f.beads[j];
			const auto& from = before.beads[j];
			assert( q.source == 1 && q.satellite && q.signature == from.signature );
			const auto delta = q.position - from.position;
			const float distance = simd_length( delta );
			furthest = std::max( furthest, distance );
			shortRun += distance < .9f;
			if ( distance < 2.f )
				continue;
			++longRun;
			const float cross = std::abs( delta.x * from.runoutMm.y - delta.y * from.runoutMm.x );
			bent += cross > .25f * distance * simd_length( from.runoutMm );
			bool seen = false;
			for ( unsigned k = 0; k < f.trail.used; ++k ) {
				const auto& t = f.trail.marks[k];
				seen |= t.source == 1 && t.height > 0.f && simd_length( t.last - q.position ) < 1.f &&
						simd_length( t.last - from.position ) > 1.f;
			}
			marked += seen;
		}
	}
	std::printf( "Secondary short %u long %u bent %u still wet %u max %.4f mm, same-source joins %u, water "
				 "error %.8g.\n",
				 shortRun, longRun, bent, marked, furthest, joins, worst );
	assert( shortRun && longRun && bent && marked && worst < 2.e-5 );
}
void courses() {
	auto a = base.data;
	const auto coat = Coating::from( a );
	const V2 down = { 0.f, 9.80665f };
	unsigned left = 0, right = 0, straight = 0, rear = 0;
	unsigned count[4]{}, upper[2]{}, lower[2]{};
	double worst = 0., deflection = 0.;
	for ( unsigned i = 0; i < 128; ++i ) {
		Bead b{};
		b.mm3 = .39f;
		b.signature = 1u + ( ( 5591u * i + 14253u ) % 32767u );
		b.source = 1;
		b.velocity = { 0.f, 12.f };
		shape( b, a, coat );
		// Static surface variation can take energy but cannot move
		// an isolated resting drop, or speed one up on a level glass.
		auto horizontal = b;
		for ( unsigned j = 0; j < 9; ++j ) {
			const float speed = simd_length( horizontal.velocity );
			slide( horizontal, a, coat, {}, dt );
			assert( simd_length( horizontal.velocity ) <= speed + 1.e-5f );
		}
		horizontal.velocity = {};
		auto parked = horizontal.position;
		slide( horizontal, a, coat, {}, dt );
		assert( simd_all( horizontal.position == parked ) );
		for ( unsigned j = 0; j < 108; ++j ) {
			const auto v = b.velocity;
			b.age += dt;
			slide( b, a, coat, down, dt );
			advanceLine( b, v, down, a, coat, dt );
			assert( b.velocity.y >= 0 );
		}
		const float angle = std::atan2( b.position.x, b.position.y ) * 180.f / pi;
		if ( angle < -8.f )
			++left;
		else if ( angle > 8.f )
			++right;
		else
			++straight;
		deflection = std::max( deflection, std::abs( double( angle ) ) );
		rear += simd_length( b.pinningMm ) > .25f;
		// Only reverse the tangent. If the contact fans are radial,
		// all four hemisphere counts will be independent of this sign.
		for ( unsigned side = 0; side < 2; ++side ) {
			Film film{};
			Bead seed{};
			seed.mm3 = .33f;
			seed.signature = b.signature;
			seed.source = 1;
			seed.impact = { 2.1f, .077f, 510.f };
			seed.impact.incidence = { 0.f, side ? .82f : -.82f };
			seed.age = seed.impact.toPeak;
			shape( seed, a, coat );
			film.beads[film.count++] = seed;
			breakRim( film, film.beads[0], a, coat );
			assert( !film.contacts.used && film.count == film.sum.pinches + 1 );
			++count[std::min( 3u, film.count - 1 )];
			worst = std::max( worst, std::abs( film.storedMm3() - double( seed.mm3 ) ) );
			for ( unsigned k = 1; k < film.count; ++k ) {
				assert( film.beads[k].satellite && film.beads[k].source == seed.source );
				if ( film.beads[k].position.y < 0.f )
					++upper[side];
				else
					++lower[side];
			}
		}
	}
	std::printf( "Matched drops left %u straight %u right %u, max %.3f degrees, rear held %u. Split 0/1/2/3+ "
				 "%u/%u/%u/%u. Reversed upper %u/%u lower %u/%u. Water error %.9g mm3.\n",
				 left, straight, right, deflection, rear, count[0], count[1], count[2], count[3], upper[0],
				 upper[1], lower[0], lower[1], worst );
	assert( left && right && straight && rear );
	assert( count[0] && count[1] && count[2] && count[3] );
	assert( upper[0] > upper[1] && lower[1] > lower[0] && worst < 1.e-6 );
}
// Arrival groups change the waiting times, not the rain stream or the
// total recovery budget. A roof or cut closes an unfinished group.
void stagger() {
	const auto& a = base.data;
	const auto coat = Coating::from( a );
	auto seed = Variation::at( base.uuid, 1896, 0, 0x46524f4e54454cULL );
	const Mount glass = mount( {}, V3{ 1.f, 0.f, 0.f }, a );
	unsigned seen[3]{};
	for ( unsigned i = 0; i < 96; ++i ) {
		Film film{};
		film.sum.impacts = i;
		holdNext( a, film, seed );
		assert( film.following < 3 );
		++seen[film.following];
		if ( !film.following )
			continue;
		const double expected = film.guardSeconds + film.deferredSeconds;
		assert( film.guardSeconds < expected );
		Film partial = film;
		double sum = 0.;
		for ( unsigned j = 0; j < 3; ++j ) {
			sum += partial.guardSeconds;
			if ( !partial.following )
				break;
			++partial.sum.impacts;
			holdNext( a, partial, seed );
		}
		double total = 0.;
		for ( unsigned j = 1; j <= film.following + 1; ++j )
			total += ( 1. + a.intervalVariation * ( 2. * seed.unit( 8, i + j ) - 1. ) ) * a.recoverySeconds;
		assert( std::abs( sum - total ) < 1.e-7 );
		for ( bool cut : { false, true } ) {
			auto stop = film;
			double moved = 0;
			supply( stop, a, coat, { glass, {}, gravity, dt, 12.f, .87f, cut, true }, Catchment{}, seed,
					[&]( float part ) { moved += part; } );
			assert( !stop.contacts.used && !stop.following && !stop.deferredSeconds &&
					stop.guardSeconds == expected );
			assert( moved == dt && stop.sum.impacts == i );
		}
	}
	assert( seen[0] && seen[1] && seen[2] );
	std::printf( "Openings %u single %u pairs %u triples. Quiet storage, roof and cut controls passed.\n",
				 seen[0], seen[1], seen[2] );
}

} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	stagger();
	severity( 4.f );
	severity( 9.f );
	breakAway();
	secondary();
	courses();
	junction();
	curvedPath();
	ribbon();
	connected();
	gathering();
	breakup();
	locations();
	hood();
	spectrum();
	compare( 4.f );
	compare( 9.f );
	runAndCollect();
	transferAtEdge();
	pressThenRelease();
	duration( 4.f );
	duration( 9.f );
}
