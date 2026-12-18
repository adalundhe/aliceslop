#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/RoofDrip.hpp"
#include "Game/Physics/RainAtlas.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Game/Physics/RoofFlight.hpp"
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace roof_tests {
using namespace orra;
using namespace orra::physics;
namespace rf = roof;
constexpr V3 g{ 0, 0, -9.81f };
constexpr double tick = 1. / 120.;
constexpr double peakMps = FOrraPrecipitation::LiquidKgM2S( 1 ) / rf::rho;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
void near( double got, double expected, double tolerance, const char* why ) {
	if ( !( std::abs( got - expected ) <= tolerance ) ) {
		std::fprintf( stderr, "%s got %.14g, expected %.14g +/- %.2g\n", why, got, expected, tolerance );
		throw std::runtime_error( why );
	}
}
void closes( const rf::Balance& b ) {
	near( b.errorM3(), 0., 2.e-12 * ( 1. + b.incidentM3 + b.receivedM3 + b.initialM3 ), "unaccounted water" );
	check( b.storedM3 + 1.e-12 >= b.lipM3 + b.delayedM3, "negative panel storage" );
}
struct Site {
	City::Parcel parcel{};
	std::vector<City::Drip> lips;
	weather::Climate sky{};
	uint64_t changes{ 1 };
	float exteriorY{ 1.e7f };
	Site( int n = 1 ) {
		sky.relativeHumidity = 1;
		for ( int i = 0; i < n; ++i ) {
			const auto x = float( i ) * 56.f;
			// Idealized prior rectangular outlet. Its geometry remains a control.
			const V3 a{ x - 25, -384.5f, 250.5f };
			lips.push_back( { a,
							  a + V3{ 50, 0, 0 },
							  .56f * 3.88f,
							  uint32_t( i + 1 ),
							  { 0, -388, 64 },
							  { x - 28, -385, 282 },
							  { 56, 0, 0 },
							  { x, -579, 314 } } );
		}
	}
	void weather( float rain, float wet = 1, float rh = 1 ) {
		sky.rain = rain;
		sky.wetness = wet;
		sky.relativeHumidity = rh;
		++changes;
	}
	uint64_t weatherRevision() const { return changes; }
	weather::Climate climate( V3 worldCm, bool respectCover ) const {
		check( !respectCover && worldCm.y <= exteriorY, "weather sampled on sheltered hem" );
		return sky;
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Drip> drips( const City::Parcel& ) const { return lips; }
};
struct Run {
	Registry world;
	rf::Catchments roofs;
	Site city;
	std::vector<rf::Release> sent;
	explicit Run( int n = 1 ) : city( n ) {}
	void load() {
		roofs.stream( world, city );
		step( 0. );
	}
	void step( double seconds = tick, V3 gravity = g ) {
		roofs.advance( world, city, seconds, gravity, [&]( const rf::Release& r ) {
			check( r.source && r.serial && r.durationS > 0 && r.durationS <= rf::periodS + 1.e-10 &&
					   r.ageS >= 0 && r.ageS <= seconds + 1.e-12 && r.volumeM3 > 0 && r.radiusCm > 0,
				   "invalid release" );
			check( r.runnel == ( r.drops == 0 ) && r.strands >= 1 && r.strands <= 3, "invalid regime" );
			for ( unsigned i = 0; i < r.strands; ++i ) {
				const auto p = rf::strand( r, i );
				check( simd_dot( p - r.aCm, p - r.bCm ) <= 1.e-5f, "strand outside hem" );
			}
			check( simd_all( rf::strand( r, 0 ) == r.worldCm ), "missing primary strand" );
			sent.push_back( r );
			return true;
		} );
		closes( roofs.balance() );
	}
	const rf::Roof& first() const {
		const rf::Roof* found = nullptr;
		world.each<rf::Drip>( [&]( Entity, const rf::Drip& d ) {
			if ( d.lip.state.id == 1 )
				found = &d.lip;
		} );
		check( found, "missing primary roof" );
		return *found;
	}
};
void laws() {
	const double diameter = .0016, outer = .00211, accel = 9.81;
	const double product = rf::rho * accel * diameter * outer / ( 2. * rf::tension );
	const auto critical = [&]( bool running ) {
		const auto trace =
			graph::LipFlow::evaluate( { 0.f, float( product ), float( outer / diameter ), running, .8f, 0.f } );
		return std::sqrt( ( running ? .8 : 1. ) * trace.critical * rf::tension / ( rf::rho * diameter ) );
	};
	const double onset = critical( false ), stop = critical( true );
	near( onset, .33, .02, "onset outside 1.6 mm nozzle series" );
	near( stop, .29, .02, "recession outside nozzle series" );
	const auto weber = float( rf::rho * .31 * .31 * diameter / rf::tension );
	for ( bool present : { false, true } ) {
		const auto flow = graph::LipFlow::evaluate(
			{ weber, float( product ), float( outer / diameter ), present, .8f, 110.f } );
		check( flow.runnel == present && flow.second && flow.third,
			   "hysteresis switched without threshold crossing" );
	}
	const double drop = rf::dropVolume( .5 * outer, accel );
	check( drop > 3.e-8 && drop < rf::pi * outer * rf::tension / ( rf::rho * accel ),
		   "unphysical slow detachment" );
	check( rf::dropVolume( .5 * outer, accel * .25 ) > drop && std::isinf( rf::dropVolume( .5 * outer, 0 ) ),
		   "gravity independent drip" );
	const rf::Flow f{ 10., 1., 0., 1., 4., 9.81, 1. };
	const double initial = .0005;
	const double h = std::pow( std::pow( initial / f.areaM2, -2. / 3. ) + ( 2. / 3. ) * f.gain * 150., -1.5 );
	const double q1 = initial - rf::drain( initial, 150., f );
	const double q2 = initial - rf::drain( initial, 70., f );
	near( q1, h * f.areaM2, 1.e-16, "unforced Manning solution" );
	near( q1, q2 - rf::drain( q2, 80., f ), 1.e-16, "drain step partition" );
	check( rf::drain( 1.e-12, tick, f ) > 0, "tiny film cancellation" );
	std::printf( "Roof nozzle onset %.6f, recede %.6f m/s, %.6f uL capillary hold\n", onset, stop,
				 1.e9 * drop );
}
void controls() {
	Run r;
	r.load();
	const auto hash = r.roofs.digest();
	for ( int i = 0; i < 120; ++i )
		r.step();
	check( !r.roofs.needsStep() && r.sent.empty() && r.roofs.digest() == hash, "dry idle work" );
	r.city.weather( 1, 0 );
	r.city.exteriorY = -500;
	r.step( .75 );
	auto dry = r.roofs.balance();
	near( dry.incidentM3, .75 * peakMps * dry.exposedM2, 1.e-14, "rain scaled by exposure twice" );
	check( !dry.initialM3 && !dry.shedM3, "dry start creates drips before storage fills" );
	r.step( .5, V3{} );
	r.step( .5, -g );
	near( r.roofs.balance().incidentM3, dry.incidentM3, 1.e-15, "inverted rain on upper skin" );
	Run half;
	half.city.lips.front().areaM2 *= .5f;
	half.city.weather( 1, 0 );
	half.load();
	half.step( .75 );
	near( half.roofs.balance().incidentM3, .5 * dry.incidentM3, 1.e-14, "partial cover projection" );
	Run mixed;
	mixed.city.weather( 0, 0 );
	mixed.city.sky.sleet = .35f;
	mixed.city.sky.snow = .5f;
	mixed.load();
	mixed.step( .75 );
	near( mixed.roofs.balance().incidentM3,
		  .75 * dry.exposedM2 * FOrraPrecipitation::LiquidKgM2S( mixed.city.sky.liquid() ) / rf::rho, 1.e-14,
		  "phase weights applied twice" );
	Run blocked;
	blocked.city.weather( 1 );
	blocked.city.lips.clear();
	blocked.load();
	blocked.step( 1. );
	check( blocked.sent.empty() && !blocked.roofs.balance().storedM3, "covered roof invented source" );
}
void widths() {
	Run r;
	r.load();
	const auto original = r.first().state;
	const auto& law = r.first().base->data;
	auto wide = original;
	wide.a.x = wide.top.x;
	wide.b.x = wide.top.x + wide.span.x;
	auto narrow = original;
	narrow.a.x = -4.5f;
	narrow.b.x = 4.5f;
	auto masked = narrow;
	masked.areaM2 *= .25f;
	const auto a = rf::geometry( wide, g, law );
	const auto b = rf::geometry( narrow, g, law );
	const auto c = rf::geometry( masked, g, law );
	check( rf::valid( wide ) && rf::valid( narrow ) && rf::valid( masked ), "invalid width control" );
	near( b.sheetWidthM, .56, 1.e-15, "release trim changed sheet width" );
	near( b.outletWidthM, .09, 1.e-15, "ignored release aperture" );
	near( b.gain, a.gain, 0., "outlet geometry throttled the full pitch" );
	near( c.gain, b.gain, 0., "cover shrank the drainage path" );
	near( rf::drain( .002, .2, a ), rf::drain( .002, .2, b ), 0., "flow depended on outlet trim" );
	const auto oldGain = [&]( const rf::Lip& skin ) {
		const double grade = -double( simd_dot( g, skin.uphill ) ) / simd_length( skin.uphill.xy );
		return ( .01 * simd_length( skin.b - skin.a ) ) * std::sqrt( grade / 9.81 ) /
			   ( rf::planM2( skin ) * law.roughnessN );
	};
	near( oldGain( wide ), a.gain, 0., "unchanged rectangular roof drifted" );
	near( oldGain( narrow ) / b.gain, 9. / 56., 1.e-15, "missing narrow-outlet counterexample" );
	auto skew = narrow;
	skew.uphill.x = 120.f;
	const auto d = rf::geometry( skew, g, law );
	near( d.sheetWidthM * std::hypot( 3.88, 1.2 ), d.areaM2, 5.e-7, "skew path projects wrong area" );
	check( d.gain < b.gain && d.head == b.head, "skew path gained energy" );
	auto steep = narrow;
	steep.uphill.z *= 2;
	const auto e = rf::geometry( steep, g, law );
	near( e.gain, b.gain * std::sqrt( 2. ), 1.e-14, "lost slope dependence" );
	near( e.head, b.head * 2., 0., "head measured on the horizontal projection" );
	const auto neutral = rf::geometry( narrow, {}, law );
	check( !neutral.gain && !neutral.head, "zero gravity accelerated a film" );
	const auto solve = [&]( const rf::Lip& l ) {
		auto instance = r.first();
		instance.state = l;
		instance.variant = rf::traits( instance.variant.key, l, law );
		instance.mutation = {};
		r.city.weather( 1 );
		const auto forcing = rf::exposure( r.city.sky, g, law );
		auto init = rf::route( instance, forcing, 0., 0. );
		instance.mutation = init.next;
		const auto result = rf::route( instance, forcing, rf::periodS, 0. );
		return std::pair( init, result );
	};
	const auto [initialWide, servedWide] = solve( wide );
	const auto [initialNarrow, servedNarrow] = solve( narrow );
	const auto [initialMasked, servedMasked] = solve( masked );
	near( initialNarrow.initialM3, initialWide.initialM3, 0., "narrow outlet inflated seeded depth" );
	near( servedNarrow.next.roofM3, servedWide.next.roofM3, 0., "outlet recharged panel storage" );
	check( initialMasked.initialM3 < initialNarrow.initialM3, "covered stock overfilled" );
	near( servedMasked.incidentM3, .25 * servedNarrow.incidentM3, 1.e-18, "sky area not applied once" );
	check( servedWide.offer && servedNarrow.offer && servedNarrow.next.delayed.runnel,
		   "narrow outlet starved under rain" );
	near( servedWide.next.delayed.volumeM3, servedNarrow.next.delayed.volumeM3, 1.e-16,
		  "release changed mass" );
	check( simd_length( servedNarrow.next.delayed.velocityMps ) >
			   simd_length( servedWide.next.delayed.velocityMps ),
		   "convergence did not affect jet speed" );
	std::printf( "Roof pitch K %.8f, rejected narrow K %.8f, widths %.3f %.3f m, skew %.6f m\n", b.gain,
				 oldGain( narrow ), b.sheetWidthM, b.outletWidthM, d.sheetWidthM );
}

void apertures() {
	Run r( 14 );
	// Vary the capture and release surfaces independently. Probe the
	// extreme trims and clearances of the published awning range.
	// The City test checks the actual construction and material keys.
	const size_t n = r.city.lips.size();
	for ( size_t i = 0; i < n; ++i ) {
		auto& l = r.city.lips[i];
		const float t = float( i ) / float( n - 1 );
		const float w = .5f * std::lerp( 9.f, 19.f, t );
		const V3 tongue = l.top + .5f * l.spanCm +
						  V3{ std::lerp( -2.4f, 2.4f, t ), .5f + std::lerp( 2.4f, 5.6f, t ),
							  -.5f - std::lerp( 57.5f, 66.5f, t ) };
		l.a = tongue - V3{ w, 0, 0 };
		l.b = tongue + V3{ w, 0, 0 };
	}
	r.city.weather( 1 );
	r.city.exteriorY = -500;
	r.load();
	const auto init = r.roofs.balance();
	const double area = n * double( r.city.lips.front().areaM2 );
	near( init.exposedM2, area, 1.e-12, "tongue width reduced collecting area" );
	for ( int step = 0; step < 240; ++step )
		r.step();
	std::array<bool, 14> seen{};
	unsigned strands = 0;
	double low = 1.e9, high = 0;
	for ( const auto& p : r.sent ) {
		const auto k = size_t( p.source - 1 );
		const auto& l = r.city.lips.at( k );
		check( p.runnel && simd_all( p.aCm == l.a ) && simd_all( p.bCm == l.b ) && p.worldCm.z == l.a.z &&
				   p.worldCm.z >= 215.f && p.worldCm.z <= 224.f,
			   "release left its surveyed aperture" );
		const double v = simd_length( p.velocityMps );
		const double potential = .01 * double( l.top.z + l.uphill.z - l.a.z ) * -g.z;
		check( .5 * v * v <= potential * ( 1. + 2.e-6 ) && p.velocityMps.z < 0, "hem created launch work" );
		const auto span = simd_distance( l.a, l.b );
		const auto spacing =
			2. * rf::pi * std::sqrt( 2. * rf::tension / ( rf::rho * -g.z ) ) * rf::standard.data.groupSpacing;
		check( p.strands <= unsigned( std::ceil( .01 * span / spacing ) ), "aperture overfilled" );
		strands += p.strands;
		low = std::min( low, v );
		high = std::max( high, v );
		seen.at( k ) = true;
	}
	check( std::all_of( seen.begin(), seen.end(), []( bool b ) { return b; } ), "missing aperture events" );
	const auto final = r.roofs.balance();
	near( final.incidentM3, 2. * area * peakMps, 1.e-14, "narrow aperture duplicated rain" );
	std::printf( "Roof trimmed %zu releases %u strands, launch %.6f..%.6f m/s, %.8f L shed\n", r.sent.size(),
				 strands, low, high, 1000. * final.shedM3 );
}

void runnels() {
	Run r( 14 );
	r.city.exteriorY = -500;
	r.city.weather( 1 );
	r.load();
	const auto b = r.roofs.balance();
	check( b.initialM3 > 0 && b.incidentM3 == 0 && r.sent.empty(), "initial inventory treated as flux" );
	r.load();
	near( r.roofs.balance().storedM3, b.initialM3, 0., "duplicate seed" );
	std::array<V3, 14> loc{};
	std::array<unsigned, 14> count{};
	std::array<unsigned, 8> phases{};
	unsigned traces = 0;
	double sum = 0.;
	for ( int k = 0; k < 240; ++k ) {
		const auto prior = r.sent.size();
		r.step();
		phases[size_t( k ) % 8] += unsigned( r.sent.size() - prior );
	}
	for ( const auto& p : r.sent ) {
		const auto i = p.source - 1;
		check( p.runnel && p.velocityMps.y >= 0 && p.velocityMps.z < 0,
			   "steady jet turned upstream or pulsed" );
		check( simd_length_squared( p.velocityMps ) <= 2.f * 9.81f * .956f, "launch above gross energy" );
		if ( count[i] )
			check( simd_all( loc[i] == p.worldCm ), "runnel jumped to another outlet" );
		++count[i];
		loc[i] = p.worldCm;
		traces += p.strands;
		sum += p.volumeM3;
	}
	check( std::count_if( phases.begin(), phases.end(), []( unsigned n ) { return n > 0; } ) >= 5,
		   "synchronous release bands" );
	for ( auto n : count )
		check( n == 30, "missed hydraulic deadline" );
	check( traces > r.sent.size(), "high flow never splits" );
	const auto after = r.roofs.balance();
	near( sum, after.shedM3, 1.e-14, "strands create mass" );
	near( after.incidentM3, 2. * b.exposedM2 * peakMps, 1.e-14, "hem catchment mass" );
	near( sum, after.incidentM3, .05 * after.incidentM3, "steady state deviates from incident supply" );
	std::printf( "Roof folds %zu admitted, %u strands, %zu phases, %.8f L supply, %.8f L shed\n", r.sent.size(),
				 traces, size_t( 8 - std::count( phases.begin(), phases.end(), 0u ) ), 1000. * after.incidentM3,
				 1000. * sum );
}
void trickle() {
	Run r;
	r.city.weather( .005f );
	r.load();
	for ( int i = 0; i < 6; ++i )
		r.step( 1. );
	check( r.sent.size() > 4 && r.sent.size() < 30, "weak rain lost discrete timing" );
	bool distinct = false;
	for ( const auto& p : r.sent ) {
		check( !p.runnel && p.drops == 1 && p.strands == 1, "weak supply became continuous flow" );
		const double radius = p.radiusCm * .01;
		near( ( 4. / 3. ) * rf::pi * radius * radius * radius, p.volumeM3, 1.e-13,
			  "drop volume and radius disagree" );
		distinct |= simd_any( p.worldCm != r.sent.front().worldCm );
	}
	check( distinct, "weak drops collapse to one point" );
	std::printf( "Roof weak supply %zu separate drops in six seconds\n", r.sent.size() );
}

void receipts() {
	Run r;
	r.city.weather( 1 );
	r.load();
	rf::Release offer{};
	const auto refuse = [&]( const rf::Release& p ) {
		if ( !offer.source )
			offer = p;
		check( p.volumeM3 == offer.volumeM3 && p.serial == offer.serial && p.seed == offer.seed,
			   "refused packet changed" );
		return false;
	};
	r.roofs.advance( r.world, r.city, .3, g, refuse );
	const auto pending = r.roofs.balance();
	closes( pending );
	check( pending.denied >= 4 && !pending.accepted && pending.delayedM3 == offer.volumeM3,
		   "denial loses water" );
	const auto retained = r.first().mutation;
	auto markers = r.city.lips;
	r.city.lips.clear();
	r.load();
	r.step( .5 );
	near( r.roofs.balance().incidentM3, pending.incidentM3, 0., "parked roof collected rain" );
	r.city.lips = markers;
	r.load();
	near( r.first().mutation.delayed.volumeM3, retained.delayed.volumeM3, 0., "re-entry lost pending release" );
	r.step( .4 );
	check( r.sent.size() > 2 && r.sent[0].seed == offer.seed && r.sent[0].serial == offer.serial &&
			   r.sent[0].volumeM3 == offer.volumeM3 && r.sent[1].serial == offer.serial + 1,
		   "duplicate receipt or lost retry" );
	near( r.roofs.balance().initialM3, pending.initialM3, 0., "re-entering roof reseeded" );
	const auto beforeDry = r.roofs.balance();
	const auto stock = beforeDry.storedM3;
	const auto incident = r.roofs.balance().incidentM3;
	r.city.weather( 0, 0, .05f );
	r.city.sky.airC = 32;
	r.city.sky.windMps = { 13, 0, 0 };
	const size_t old = r.sent.size();
	r.step( 1. );
	check( r.sent.size() > old && r.roofs.balance().evaporatedM3 > 0, "abrupt dry-weather shutoff" );
	const auto instance = r.first();
	const auto geom = rf::geometry( instance.state, g, instance.base->data );
	const auto climate = rf::exposure( r.city.sky, g, instance.base->data );
	const double rate = climate.flux.dryMps * geom.areaM2;
	const double tipRate = climate.flux.dryMps * geom.outletWidthM * geom.fallM;
	const auto& profile = instance.base->data;
	const double radius = .5 * instance.variant.edgeM * profile.wettedDiameterMm / profile.edgeDiameterMm;
	const double hold = rf::dropVolume( radius, geom.normal );
	check( rate > 0 && tipRate > 0, "missing aerodynamic loss" );
	for ( int i = 0; i < 600; ++i )
		r.step( 1. );
	const auto retainedAt601 = r.roofs.balance();
	const double consumed = retainedAt601.shedM3 - beforeDry.shedM3;
	check( stock - consumed > 601. * rate, "fixture lost partial-dry phase" );
	near( retainedAt601.storedM3, stock - consumed - 601. * rate, 2.e-13,
		  "retention ignored aerodynamic rate" );
	const double panelRemaining = retainedAt601.storedM3 - retainedAt601.lipM3;
	check( panelRemaining <= instance.variant.retentionM3 && retainedAt601.lipM3 < hold,
		   "unresolved mobile inventory" );
	const int bound = int( std::ceil( panelRemaining / rate + retainedAt601.lipM3 / tipRate ) ) + 1;
	int dryAt = 601;
	while ( r.roofs.needsStep() && dryAt < 601 + bound ) {
		r.step( 1. );
		++dryAt;
	}
	std::printf( "Roof dry flux %.10f L/s, at 601 s %.9f L, settled by %d s\n", 1000. * rate,
				 1000. * retainedAt601.storedM3, dryAt );
	const auto final = r.roofs.balance();
	near( final.incidentM3, incident, 0., "late rain after shutoff" );
	near( final.storedM3, 0., 1.e-13, "undrainable stock" );
	check( !r.roofs.needsStep() && final.storedM3 < stock, "dry roof still updating" );
	std::printf( "Roof retry %llu denied, %.7f mL held, %.7f mL evaporated\n",
				 (unsigned long long)pending.denied, 1.e6 * pending.delayedM3, 1.e6 * final.evaporatedM3 );
}
void receiving() {
	Run r( 2 );
	r.city.parcel.origin = { -2500, -3700, 200 };
	r.load();
	const auto m = r.first().state;
	check( simd_all( m.rainCm == r.city.parcel.origin + r.city.lips[0].rainCm ), "exterior centroid changed" );
	const auto hit = m.top + .3f * m.uphill + .7f * m.span;
	check( r.roofs.receiver( r.world, hit, 2 ) == 1, "upper skin not found" );
	check( !r.roofs.receiver( r.world, hit, 1 ) && !r.roofs.receiver( r.world, hit - V3{ 0, 0, 5 }, 2 ) &&
			   !r.roofs.receiver( r.world, hit + m.uphill, 2 ),
		   "self-hit or wall became inlet" );
	check( !r.roofs.deposit( r.world, 0, .001 ) && !r.roofs.deposit( r.world, 1, -.001 ) &&
			   !r.roofs.deposit( r.world, 1, std::numeric_limits<double>::quiet_NaN() ),
		   "invalid receipt" );
	check( r.roofs.deposit( r.world, 1, .002 ), "second roof declined" );
	check( r.roofs.needsStep(), "secondary inflow failed to wake" );
	r.step( .25 );
	check( !r.sent.empty() && r.sent.front().source == 1, "downstream receiver got stuck" );
	auto b = r.roofs.balance();
	near( b.receivedM3, .002, 0., "secondary intake" );
	near( b.incidentM3, 0., 0., "double-counted rain" );
	r.step( 1., {} );
	near( b.shedM3, r.roofs.balance().shedM3, 0., "zero-g leak" );
	const auto old = r.first().mutation;
	const V3 shift{ 5000, -5000, 0 };
	r.city.parcel.origin += shift;
	for ( auto& l : r.city.lips ) {
		l.a -= shift;
		l.b -= shift;
		l.top -= shift;
		l.rainCm -= shift;
	}
	r.load();
	check( r.first().mutation.total() == old.total() && r.first().state == m, "origin shift corruption" );
	r.step( .5 );
	check( r.roofs.balance().shedM3 > b.shedM3, "gravity did not resume drainage" );
}
void deterministicSchedule( int n ) {
	Run a( n ), b( n );
	a.city.weather( .72f );
	b.city = a.city;
	std::reverse( b.city.lips.begin(), b.city.lips.end() );
	a.load();
	b.load();
	for ( int i = 0; i < 88; ++i ) {
		if ( i == 50 ) {
			a.city.weather( .08f );
			b.city.weather( .08f );
		}
		a.step();
		check( jobs::parallelFor( 1, 1, [&]( size_t ) { b.step(); } ), "nested roof schedule cancelled" );
		check( a.roofs.digest() == b.roofs.digest(), "join order changed digest" );
	}
	check( !a.sent.empty() && a.sent.size() == b.sent.size(), "schedule changed releases" );
	for ( size_t i = 0; i < a.sent.size(); ++i ) {
		const auto& x = a.sent[i];
		const auto& y = b.sent[i];
		check( x.source == y.source && x.seed == y.seed && x.volumeM3 == y.volumeM3 && x.ageS == y.ageS &&
				   simd_all( x.worldCm == y.worldCm ) && simd_all( x.velocityMps == y.velocityMps ),
			   "unstable packet order" );
	}
	Run c = a;
	a.step( .3 );
	c.step( .3 );
	check( a.roofs.digest() == c.roofs.digest(), "replay snapshot diverged" );
	c.roofs.clear( c.world );
	check( !c.roofs.size() && a.roofs.size() == size_t( n ), "shared snapshot ownership" );
	std::printf( "Roof sorted replay %zu packets across %d lips\n", a.sent.size(), n );
}
void determinism() {
	deterministicSchedule( 64 );
	deterministicSchedule( 144 );
}
void indexedEdges() {
	// Oblique negative-coordinate sheets share a diagonal and can stack.
	// A higher layer wins by distance, coincident layers by source order.
	Registry world;
	rf::Catchments map;
	const V3 a{ -100, -100, 100 }, e{ 200, 100, 0 }, u{ -100, 200, 50 };
	auto make = []( uint32_t id, V3 base, V3 edge, V3 rise ) {
		const V3 tip = base - V3{ 0, 0, .5f };
		return rf::Lip{ tip, tip + edge, rise, base, edge, base + .5f * ( edge + rise ), 1.f, id };
	};
	const auto low = make( 8, a, e, u ), same = make( 3, a, e, u ), peer = make( 11, a + e, e, u ),
			   top = make( 15, a + V3{ 0, 0, 8 }, e, u );
	std::array<rf::Lip, 4> markers{ peer, low, top, same };
	map.publish( world, markers );
	const V3 edge = a + e + .5f * u, centre = a + .5f * ( e + u );
	check( map.receiver( world, edge, 0 ) == 3 && map.receiver( world, edge, 3 ) == 8,
		   "edge tie changed stable source order" );
	check( map.receiver( world, centre + V3{ 0, 0, 7.5f }, 0, 10 ) == 15, "stacked roof lost nearest surface" );
	check( map.receiver( world, a, 0, 0 ) == 3 && map.receiver( world, a + u, 0, 0 ) == 3 &&
			   map.receiver( world, a + 2.f * e + u, 0, 0 ) == 11,
		   "signed tile edge dropped" );
	check( !map.receiver( world, a + .8f * V3{ -100, 0, 0 }, 0, 100 ) &&
			   !map.receiver( world, centre + V3{ 0, 0, 2 }, 3 ),
		   "box substituted for skin" );
	std::reverse( markers.begin(), markers.end() );
	map.publish( world, markers );
	check( map.receiver( world, edge, 0 ) == 3, "stream reordered coincident panels" );
	const auto moved = make( 3, a + V3{ 0, 1500, 0 }, e, u );
	map.publish( world, { &moved, 1 } );
	check( !map.receiver( world, edge, 0 ) && map.receiver( world, edge + V3{ 0, 1500, 0 }, 0 ) == 3,
		   "stale relocation row" );
	const auto longPanel = make( 1, a, V3{ 100, 70000, 0 }, V3{ -100, 40000, 20 } );
	map.publish( world, { &longPanel, 1 } );
	check( map.receiver( world, longPanel.rainCm, 0 ) == 1, "long roof lost support" );
	map.clear( world );
	check( !map.receiver( world, longPanel.rainCm, 0 ), "cleared row still answered" );
}

void invalid() {
	Run r;
	r.city.weather( 1 );
	r.load();
	auto& l = r.city.lips[0];
	l.areaM2 *= 2;
	bool rejected = false;
	try {
		r.load();
	} catch ( const std::domain_error& ) {
		rejected = true;
	}
	check( rejected, "bad projected area accepted" );
	l.areaM2 *= .5f;
	r.city.lips.push_back( l );
	rejected = false;
	try {
		r.load();
	} catch ( const std::logic_error& ) {
		rejected = true;
	}
	check( rejected && r.roofs.size() == 1, "duplicate markers accepted" );
	r.city.lips.resize( 513 );
	rejected = false;
	try {
		r.load();
	} catch ( const std::length_error& ) {
		rejected = true;
	}
	check( rejected && r.roofs.size() == 1, "silent overflow" );
	Entity e{};
	r.world.each<rf::Drip>( [&]( Entity id, const rf::Drip& ) { e = id; } );
	const auto ver = r.first().mutation.version;
	const auto pending = e.send( rf::Supply{ 1, ver, rf::periodS, 0 } );
	const auto invalid = e.send( rf::Supply{ 1, ver, rf::periodS * 2, 0 } );
	const auto air = rf::exposure( r.city.sky, g, rf::standard.data );
	check( !invalid.run( Context<rf::Conditions>{ r.world, air } ), "invalid effect executed" );
	r.step();
	check( !pending.run( Context<rf::Conditions>{ r.world, air } ), "stale effect executed" );
	auto data = rf::standard.data;
	data.captureMm = .7f;
	auto id = rf::standard.uuid;
	id.bytes[2] ^= 2;
	const rf::Profile alt{ id, data };
	auto a = r.first().state;
	rf::Catchments q;
	Registry world;
	q.publish( world, { &a, 1 }, alt );
	q.advance( world, r.city, 0., g, []( const rf::Release& ) { return false; } );
	check( q.balance().initialM3 > r.roofs.balance().initialM3, "ignored alternate retention" );
	data.edgeDiameterMm = 0;
	check( !rf::valid( data ), "zero-diameter pin accepted" );
}
void flightReceipt() {
	Run r;
	r.city.weather( 1 );
	r.load();
	r.step( 1. );
	r.step( 1. );
	check( !r.sent.empty(), "missing drain delivery" );
	const FluidBox basin{ 55, { -20, -20, -.1f }, { 20, 20, 0 } };
	FluidWorld water;
	check( water.setWater( { &basin, 1 } ), "drip landing pad" );
	const double empty = water.balance().liquidM3;
	water.setRain( 0 );
	const auto initial = water.digest();
	const auto& first = r.sent[0];
	check( !water.disturb( { 100, 0, 0 }, { 0, 0, -.001f }, first.radiusCm, first.volumeM3 ) &&
			   !water.disturb( { 0, 0, 82 }, { 0, 0, -.001f }, first.radiusCm, first.volumeM3 ) &&
			   !water.disturb( { 0, 0, 0 }, {}, 0.f, first.volumeM3 ) &&
			   !water.disturb( { 0, 0, 0 }, {}, first.radiusCm, -1. ) && water.digest() == initial,
		   "refused flight changed water" );
	for ( const auto& event : r.sent ) {
		const V3 p{ 0, 0, water.sample( {} ).surfaceCm };
		const auto impulse = V3{ 0, 0, -2 } * float( event.volumeM3 * rf::rho );
		check( water.disturb( p, impulse, event.radiusCm, event.volumeM3 ), "valid roof packet missed liquid" );
		water.step( g );
	}
	auto liquid = water.balance();
	near( liquid.incidentM3, 0., 0., "roof rain recounted by atmosphere" );
	near( liquid.rainM3 + liquid.runoffM3, r.roofs.balance().shedM3, 1.e-13, "lost accepted flight volume" );
	near( liquid.anomalyM3, liquid.rainM3, 1.e-9, "landing changed volume without retention" );
	check( liquid.liquidM3 > empty, "roof influx lost" );
	// Fill the remainder past the available receiver capacity. The source
	// still transfers once when the excess leaves by its overflow.
	check( water.disturb( { 0, 0, water.sample( {} ).surfaceCm }, {}, 1.f, .00025 ),
		   "full receiver did not route overflow" );
	water.step( g );
	liquid = water.balance();
	near( liquid.rainM3 + liquid.runoffM3, r.roofs.balance().shedM3 + .00025, 1.e-13,
		  "overflow receipt split" );
	check( liquid.runoffM3 > 0, "bounded destination lost overflow" );
	std::printf( "Roof flight %.9f L transferred, receiver %.9f L retained, %.9f L overflow\n",
				 1000. * r.roofs.balance().shedM3, 1000. * liquid.rainM3, 1000. * liquid.runoffM3 );
}

// Independent signed deck fixture. The first 64 cm in plan are the
// only source of direct rain. A canopy may continue under another roof.
struct Deck : Site {
	struct Face {
		V3 a, e, u;
		bool triangle;
	};
	std::vector<Face> faces;
	float sign;
	explicit Deck( float direction, V3 origin = {} ) : Site( 0 ), sign( direction ) {
		parcel.origin = origin;
		const V3 low{ -320, -620, 100 }, span{ 128, 0, 0 }, rise{ 0, 64 * sign, 32 };
		const V3 start = low - V3{ 0, .5f * sign, .5f };
		lips.push_back( { start, start + span, .8192f, 31, rise, low, span, low + .5f * ( rise + span ) } );
		add( 0, 0, 128, 64 );
	}
	V3 world( float x, float run ) const {
		return parcel.origin + lips[0].top + V3{ x, sign * run, .5f * run };
	}
	void add( float x, float run, float w, float h, float gap = 0, float tilt = 0, bool triangle = false ) {
		auto a = world( x, run );
		a.z += gap;
		faces.push_back( { a, V3{ w, 0, 0 }, V3{ 0, sign * h, .5f * h + tilt }, triangle } );
	}
	static constexpr float shelterFloorCm = -80;
	template <class Box, class Plane> void forEachShelter( Box, Plane put ) const {
		for ( const auto& f : faces ) {
			const auto e = f.e, u = f.u;
			const float d = e.x * u.y - e.y * u.x;
			put( f.a, V2{ u.y, -u.x } / d, V2{ -e.y, e.x } / d, V2{ e.z, u.z }, f.triangle );
		}
	}
};
void shielded() {
	unsigned checks = 0;
	for ( float sign : { -1.f, 1.f } )
		for ( V3 origin : { V3{}, V3{ 967500, -645000, 0 } } ) {
			Deck deck( sign, origin );
			deck.add( 0, 64, 32, 32 );
			deck.add( 0, 96, 32, 32 );
			deck.add( 0, 80, 32, 32 );
			deck.add( 32, 128, 32, 32 );	 // touches only at the corner
			deck.add( 32, 64.125f, 32, 30 ); // separate despite a small gap
			deck.add( 32, 64, 32, 30, .015625f );
			deck.add( 32, 64, 32, 30, 0, .015625f );
			deck.add( 64, 64, 32, 16 );
			deck.add( 96, 64, 32, 32, 0, 0, true );
			deck.faces.push_back( deck.faces[1] ); // duplicated optical panel
			Registry world;
			rf::Catchments field;
			field.stream( world, deck );
			const auto id = deck.lips[0].id;
			const auto see = [&]( float x, float run ) {
				++checks;
				return field.receiver( world, deck.world( x, run ) - origin, 77, 1.f, V3{}, origin );
			};
			check( see( 16, 0 ) == id && see( 16, 64 ) == id && see( 16, 96 ) == id && see( 16, 128 ) == id &&
					   see( 16, 128.125f ) == 0,
				   "Flush join, ends or direct surface" );
			check( !see( 48, 72 ) && !see( 48, 136 ) && !see( 32, 136 ) && !see( 16, 144 ),
				   "Gap, tilt or point bridged a disconnected roof" );
			check( see( 32, 112 ) == id && see( 80, 72 ) == id && !see( 80, 81 ) && see( 100, 84 ) == id &&
					   !see( 116, 84 ) && see( 128, 32 ) == id,
				   "Triangle or perpendicular aperture lost" );
			const auto digest = field.digest();
			std::reverse( deck.faces.begin(), deck.faces.end() );
			field.stream( world, deck );
			check( field.digest() == digest && see( 16, 112 ) == id,
				   "Reordered overlapping panels changed the receiver" );
			check( !field.receiver( world, deck.world( 16, 112 ), id ), "Own runoff recirculated" );
			const auto normal = simd_normalize( V3{ 0, -sign * .5f, 1 } );
			for ( float run : { 32.f, 112.f } ) {
				const V3 p = deck.world( 16, run ) - origin;
				check( field.receiver( world, p, 77, 1, normal, origin ) == id,
					   "Aligned, upward solid lost a matching roof" );
				check( !field.receiver( world, p, 77, 1, -normal, origin ) &&
						   !field.receiver( world, p, 77, 1, V3{ 1, 0, 0 }, origin ) &&
						   !field.receiver( world, p, 77, 1, simd_normalize( normal + V3{ .001f, 0, 0 } ),
											origin ) &&
						   !field.receiver( world, p + V3{ 0, 0, .015625f }, 77, 1, normal, origin ) &&
						   !field.receiver( world, p - V3{ 0, 0, .015625f }, 77, 1, normal, origin ),
					   "Nearby ledge, underside or wall credited a roof" );
			}
			const auto decline = []( const rf::Release& ) { return false; };
			field.advance( world, deck, 0, g, decline );
			check( !field.needsStep() && field.balance().initialM3 == 0., "Dry roof awake" );
			const auto parked = field.balance();
			auto old = deck.faces;
			deck.faces.clear();
			field.stream( world, deck );
			check( !field.needsStep() && see( 16, 32 ) == id && !see( 16, 112 ),
				   "Gone shelter left an active extension" );
			deck.faces = old;
			field.stream( world, deck );
			check( !field.needsStep() && see( 16, 112 ) == id && field.balance().storedM3 == parked.storedM3,
				   "Restoring cover changed supply" );
			constexpr double parcel = 2.e-6;
			check( field.deposit( world, id, parcel ) && field.needsStep(),
				   "Secondary arrival failed to wake" );
			deck.weather( 1.f, 0.f );
			field.advance( world, deck, tick, g, decline );
			const auto q = field.balance();
			check( q.initialM3 == 0 && q.receivedM3 == parcel && q.exposedM2 == double( deck.lips[0].areaM2 ),
				   "Double sky supply" );
			near( q.incidentM3, tick * peakMps * q.exposedM2, 1.e-17, "Extra rain on hidden roof" );
			closes( q );
			// A lower-ID duplicate may be the origin of the current drop.
			// Resolve ties once and exclude that origin before the transfer.
			auto overlap = deck.lips[0];
			overlap.id = 12;
			deck.lips.push_back( overlap );
			field.stream( world, deck );
			check( see( 16, 112 ) == 12 && field.receiver( world, deck.world( 16, 112 ), 12 ) == id,
				   "Unstable hidden tie" );
			std::reverse( deck.lips.begin(), deck.lips.end() );
			field.stream( world, deck );
			check( see( 16, 112 ) == 12, "Tie depended on source order" );
			closes( field.balance() );
		}
	std::printf( "Roof continuous coverage %u signed queries. Vents, tilt, shared corners and rain passed\n",
				 checks );
}

struct Sequence {
	template <class Run> void operator()( size_t count, const Run& execute ) const {
		for ( size_t i = 0; i < count; ++i )
			execute( i );
	}
};
struct ArrivalSink {
	Registry& owner;
	rf::Catchments& catchments;
	V3 origin;
	mutable unsigned panels{}, contacts{}, solids{};
	mutable uint32_t destination{};
	mutable double received{}, terminal{};
	bool street( uint64_t, V3 ) const { return false; }
	bool film( V3, double, V3 ) const { throw std::runtime_error( "Pitch fed paving" ); }
	bool roof( V3 hit, uint32_t source, double m3, V3 normal = {} ) const {
		if ( simd_any( normal != V3{} ) )
			++contacts;
		else
			++panels;
		const auto id = catchments.receiver( owner, hit, source, 1.f, normal, origin );
		if ( !id || !catchments.deposit( owner, id, m3 ) )
			return false;
		destination = id;
		received += m3;
		return true;
	}
	void solid( uint64_t, V3, V3, double m3 ) const {
		++solids;
		terminal += m3;
	}
};
// A separating moving witness must not pay an upper face even when
// both the position and the upward normal coincide with that face.
struct Separating {
	V3 point, up;
	Collision sweepSphere( V3, V3, float, uint32_t, uint64_t, float, float ) const {
		return { 0, 19, point, up, up * 2.f, {}, .5f };
	}
};
void transfer() {
	enum Route { Sky, UnderSky, Direct, Underside, Wall, Step, Tilt, Leaving };
	unsigned received = 0, refused = 0;
	FluidWorld water;
	const auto emptyWater = water.digest();
	auto scene = std::make_unique<RigidIndex>();
	for ( float sign : { -1.f, 1.f } )
		for ( const auto origin : { V3{}, V3{ 967500, -645000, 0 } } ) {
			Deck deck( sign, origin );
			deck.add( 0, 64, 128, 64 );
			Registry owner;
			rf::Catchments field;
			field.stream( owner, deck );
			field.advance( owner, deck, 0, g, []( const rf::Release& ) { return false; } );
			Deck air = deck;
			air.faces.clear();
			Shelter screen;
			rain_path::Atlas roof, clear;
			screen.load( deck, origin );
			roof.publish( screen, {} );
			screen.load( air, origin );
			clear.publish( screen, {} );
			for ( float run : { 32.f, 80.f } ) {
				const V3 q = deck.world( 44, run ) - origin, n = simd_normalize( V3{ 0, -sign * .5f, 1 } );
				for ( Route mode : { Sky, UnderSky, Direct, Underside, Wall, Step, Tilt, Leaving } ) {
					const bool canopy = mode == Sky || mode == UnderSky;
					const bool up = mode == UnderSky || mode == Underside;
					const V3 face = mode == Wall   ? V3{ 1, 0, 0 }
									: mode == Tilt ? simd_normalize( n + V3{ .001f, 0, 0 } )
												   : n;
					const V3 normal = up ? -face : face;
					const V3 contact = q + ( mode == Step ? V3{ 0, 0, .015625f } : V3{} );
					Collider collider{ 19, { Geometry::Box, { 12, 12, 3 } }, contact - normal * 3.f };
					collider.rotation = simd_normalize( V4{ -face.y, face.x, 0, 1.f + face.z } );
					if ( mode == Wall ) {
						collider.rotation = identity;
						collider.shape.halfCm = { 3, 12, 12 };
					}
					if ( canopy )
						scene->build( {} );
					else
						scene->build( { &collider, 1 } );
					rf::Release r{};
					r.worldCm = origin + contact + normal * 2.f;
					r.velocityMps = normal * ( -4.f );
					r.source = 99;
					r.serial = 12;
					r.seed = 1082;
					r.drops = 3;
					r.radiusCm = .15f;
					r.volumeM3 = r.drops * ( 4.e-6 * rf::pi / 3. ) * std::pow( double( r.radiusCm ), 3 );
					r.ageS = tick;
					r.durationS = rf::periodS;
					rf::Flights flights;
					check( flights.admit( r, origin ), "Flight refused" );
					const auto before = field.balance();
					ArrivalSink sink{ owner, field, origin };
					const rf::Ambient weather{ {}, {}, airDensityKgM3( 16, .75f ), {} };
					if ( mode == Leaving )
						flights.step( Sequence{}, weather, Separating{ q, n }, clear, water, sink );
					else
						flights.step( Sequence{}, weather, *scene, canopy ? roof : clear, water, sink );
					const auto& b = flights.account();
					const auto after = field.balance();
					check( b.errorM3() == 0 && b.admittedM3 == r.volumeM3 && b.solidM3 == sink.terminal &&
							   b.roofM3 == sink.received && b.roof == bool( sink.destination ) &&
							   b.solid == sink.solids && before.incidentM3 == after.incidentM3,
						   "Per-drop volume charged twice" );
					if ( mode == Sky || mode == Direct ) {
						check( sink.destination == 31 && b.roofM3 == r.volumeM3 &&
								   sink.panels == ( mode == Sky ) && sink.contacts == ( mode == Direct ) &&
								   !sink.solids && flights.active().empty(),
							   "Lost downward crossing" );
						near( after.receivedM3 - before.receivedM3, r.volumeM3, 1.e-18,
							  "Missing source receipt" );
						++received;
					} else {
						check( b.roof == 0 && after.receivedM3 == before.receivedM3,
							   "Adjacent, underside or departing contact fed a roof" );
						if ( mode == UnderSky )
							check( !sink.panels && !sink.contacts && b.transitM3 == r.volumeM3,
								   "Shelter captured its underside" );
						else
							check( sink.terminal == r.volumeM3 && sink.solids == 1 && !sink.panels &&
									   sink.contacts == ( mode == Step || mode == Tilt ),
								   "Non-receiving solid lost its only receipt" );
						++refused;
					}
					closes( after );
				}
			}
		}
	check( water.digest() == emptyWater, "Dry water field changed" );
	std::printf( "Roof sweeps %u canopy or aligned arrivals, %u excluded, signed and rebased\n", received,
				 refused );
}

void parkedLimit() {
	Run r( 512 );
	r.city.weather( 0, 1 );
	r.load();
	auto original = r.roofs.balance();
	for ( unsigned p = 0; p < 2; ++p ) {
		for ( auto& l : r.city.lips )
			l.id += 512;
		r.load();
	}
	near( r.roofs.balance().departedM3, original.initialM3, 1.e-12, "untracked eviction stock" );
	check( r.roofs.size() == 512 && r.roofs.balance().storedM3 > original.storedM3,
		   "parked inventory missing" );
}
} // namespace roof_tests
int main() {
	using namespace roof_tests;
	int failures = 0;
	const auto run = [&]( const char* label, void ( *test )() ) {
		try {
			test();
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "RoofDripTest %s %s\n", label, e.what() );
			++failures;
		}
	};
	run( "laws", laws );
	run( "controls", controls );
	run( "widths", widths );
	run( "apertures", apertures );
	run( "runnels", runnels );
	run( "trickle", trickle );
	run( "receipts", receipts );
	run( "receiving", receiving );
	run( "determinism", determinism );
	run( "indexedEdges", indexedEdges );
	run( "invalid", invalid );
	run( "flightReceipt", flightReceipt );
	run( "shielded", shielded );
	run( "transfer", transfer );
	run( "parkedLimit", parkedLimit );
	if ( failures )
		return 1;
	std::puts( "Roof drip tests passed" );
	return 0;
}
