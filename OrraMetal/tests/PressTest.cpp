#include "Game/Physics/Press.hpp"
#include <cstdio>
#include <stdexcept>

using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( msg );
}
void close( double a, double b, double tolerance, const char* msg ) {
	if ( !( std::abs( a - b ) <= tolerance ) ) {
		std::fprintf( stderr, "%s observed %.12g expected %.12g tolerance %.12g\n", msg, a, b, tolerance );
		throw std::runtime_error( msg );
	}
}
constexpr V3 target{ 25, 25, 0 };
struct Road {
	using Matter = City::Matter;
	using Source = City::Source;
	City::Parcel parcel{};
	City::Boundary bound{};
	Road() {
		bound.centre = { 0, 0, -12 };
		bound.half = { 500, 500, 12 };
		bound.streetReceiver = true;
		bound.matter = Matter::Stone;
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const { return {}; }
	template <class Fn> void forEachBoundary( StaticTile tile, const Fn& f ) const {
		if ( simd_all( simd_abs( tile.lowCm() + 50.f ) < 600.f ) )
			f( parcel, 0u, bound );
	}
	bool blocked( V3 ) const { return false; }
};
StreetFilm pool( float depthCm, V3 shift = {} ) {
	StreetFilm w;
	const Road site;
	w.setDomain( site, site, shift, 0, []( V2 ) { return street::Profile{}; } );
	weather::Exposure air{};
	air.airC = 16;
	air.relativeHumidity = .75;
	w.setWeather( air, { 0, 0, -9.81f } );
	if ( depthCm > 0 )
		for ( float x : { 0.f, 50.f } )
			check( w.deposit( target + V3{ x, 0, 0 } - shift,
							  street_film::area *
								  ( double( depthCm ) * .01 + .001 * w.source().data.baseRetentionMm ) ),
				   "No deposit" );
	return w;
}
Mesh plates() {
	Mesh m;
	for ( int part : { 5, 6 } )
		for ( float h : { .125f, .75f } ) {
			uint32_t j = uint32_t( m.vertices.size() );
			for ( auto d : { V2{ -5, -5 }, V2{ 5, -5 }, V2{ 5, 5 }, V2{ -5, 5 } } ) {
				Vertex v{};
				v.p = V4{ d.x, d.y, h, 0 };
				v.uv = V4{ 0, 0, -1, float( part ) };
				m.vertices.push_back( v );
			}
			for ( uint32_t it : { 0u, 1u, 2u, 2u, 3u, 0u, 2u, 1u, 0u } )
				m.indices.push_back( j + it );
		}
	return m;
}
M4 frame( float x, float h ) {
	auto a = matrix_identity_float4x4;
	a.columns[3] = V4{ x, 25, h - .125f, 1 };
	return a;
}
struct Binding {
	Registry registry;
	Entity entity;
	Binding() {
		entity = registry.create();
		tread::bind( registry, entity, plates(), { 5, 6 }, resources::TreadResponse::Welted );
	}
	tread::Pose at( float x, float z, V3 origin = {} ) const {
		auto a = frame( x, z ), b = frame( 25.f, 8.f );
		a.columns[3].xyz -= origin;
		b.columns[3].xyz -= origin;
		return { { a, b }, origin, entity, true };
	}
	auto collect( const StreetFilm& film, M4 a, M4 b, unsigned side = 0 ) const {
		return entity.send( tread::Inspect{ side } )
			.run( Context<tread::Previous>{ registry, { film, a, b } } );
	}
};
void geometry() {
	Binding data;
	auto film = pool( .1f );
	auto model = data.registry.get<tread::Outsole>( data.entity );
	check( model, "Missing press surface" );
	const auto& left = model->shape.state->sole[0];
	close( left.areaM2(), .01, 2.e-9, "Double contact with lining" );
	check( left.points.size() == 6400 && left.faces == 6, "Lower-envelope tesselation" );
	auto result = data.collect( film, frame( 25, 1 ), frame( 25, -1 ) );
	check( result && result.value().count == 1, "Tunnelling through thin layer" );
	const auto& q = result.value().patches[0];
	close( q.footprintM2, .01, 2.e-9, "Projected contact area" );
	close( q.start, .45, 4.e-7, "Time of entry" );
	close( q.sweptM3, .00001, 1.e-11, "Swept volume" );
	check( !data.collect( film, frame( 25, 1 ), frame( 25, -1 ), 2 ), "Bad binding admitted" );
	auto cross = data.collect( film, frame( 48, 1 ), frame( 52, -1 ) );
	check( cross && cross.value().count == 2, "Signed moving patch lost a face" );
	double volume = 0;
	for ( unsigned k = 0; k < 2; ++k )
		volume += cross.value().patches[k].sweptM3;
	close( volume, .00001, 2.e-11, "Cell seam duplicated liquid" );
	for ( auto segment :
		  { std::pair{ frame( 25, -1 ), frame( 25, 1 ) }, std::pair{ frame( 25, 2 ), frame( 25, .2f ) },
			std::pair{ frame( 25, .06f ), frame( 25, .06f ) },
			std::pair{ frame( 25, 2 ), frame( 250, -1 ) } } ) {
		auto still = data.collect( film, segment.first, segment.second );
		check( still && still.value().count == 0, "Lifting, dry clearance, hold or cut displaced water" );
	}
	auto ctrl = plates();
	ctrl.indices.resize( ctrl.indices.size() / 2 );
	bool missing = false;
	try {
		(void)tread::fit( ctrl, { 5, 6 }, resources::TreadResponse::Welted.data );
	} catch ( const std::runtime_error& ) {
		missing = true;
	}
	check( missing, "Missing shoe silently replaced" );
	data.registry.destroy( data.entity );
	check( !data.collect( film, frame( 25, 1 ), frame( 25, -1 ) ), "Expired support accepted" );
}

void dryAndRetained() {
	auto empty = pool( 0 );
	check( empty.column( target ).valid && empty.column( target ).depthM == 0, "Paving witness" );
	Binding setup;
	const V2 mass{ 1.5f, 1.5f };
	auto noWork = [&]() {
		const auto h = empty.digest(), rev = empty.revision();
		tread::Sweep state;
		roof::Flights spray;
		for ( float z : { .87f, -.1f, -.1f, .54f } )
			state.commit( setup.registry, setup.at( 25, z ), empty, spray, mass, 9.81f );
		check( !state.total.contacts && !state.total.pairs && spray.active().empty(),
			   "Dry or retained-only spray" );
		check( rev == empty.revision() && h == empty.digest(), "False wake on dry material" );
	};
	noWork();
	check( empty.deposit( target, 1.e-6 ), "Retained wetting" );
	check( empty.sample( target ).wetness > 0 && empty.column( target ).depthM == 0,
		   "Storage and pool confused" );
	noWork();
}
void work() {
	Binding setup;
	const V2 mass{ 1.5f, 1.5f };
	auto w = pool( .2f );
	const auto before = w.balance();
	auto req = setup.at( 25, 1.45f );
	auto end = setup.at( 25, -.25f );
	roof::Flights spray;
	tread::Sweep state;
	state.commit( setup.registry, req, w, spray, mass, 9.81f );
	check( spray.active().empty(), "Initial pose emitted liquid" );
	auto copy = state;
	auto registry = setup.registry;
	auto film = w;
	state.commit( setup.registry, end, w, spray, mass, 9.81f );
	const auto& r = state.total;
	check( r.contacts == 1 && r.pairs == 1 && r.ejectedM3 > 0 && r.launchJ > 0 && r.boundaryNs.z < 0,
		   "No paid jet pair" );
	check( r.launchJ <= r.workJ && r.ejectedM3 <= r.displacedM3 && r.displacedM3 <= r.sweptM3,
		   "Unfunded motion" );
	const auto after = w.balance();
	close( after.errorM3(), 0, 1.e-14, "Surface lost mass" );
	close( before.mobileM3 - after.mobileM3, r.ejectedM3, 1.e-14, "Debit exceeds mobile volume" );
	close( before.storedM3 - before.mobileM3, after.storedM3 - after.mobileM3, 1.e-14,
		   "Porous retention lifted" );
	close( spray.account().errorM3(), 0, 1.e-14, "Transfer lost flight" );
	close( after.ejectedM3, spray.account().fromFilmM3, 1.e-14, "Transfer omitted receipt" );
	const auto pair = spray.active();
	check( pair.size() == 2 && pair[0].id != pair[1].id && pair[0].serial == pair[1].serial,
		   "Discontinuous launch" );
	V3 net{};
	double work = 0;
	for ( auto p : pair ) {
		check( p.phase == roof::Phase::Spray && p.velocityMps.z > 0 && p.centreCm.z > p.radiusCm &&
				   p.start > 0 && p.start <= 1,
			   "Invalid ejection" );
		const double m = p.volumeM3 * roof::liquidKgM3;
		net += p.velocityMps * float( m );
		work += .5 * m * simd_length_squared( p.velocityMps ) + m * 9.81 * .01 * p.radiusCm +
				300. * roof::tensionNm * p.volumeM3 / p.radiusCm;
	}
	close( work, r.launchJ, 1.e-8, "Surface energy unaccounted" );
	close( simd_length( net + r.boundaryNs ), 0, 1.e-8, "Asymmetric splash momentum" );
	roof::Flights replay;
	copy.commit( registry, end, film, replay, mass, 9.81f );
	check( w.digest() == film.digest() && spray.digest() == replay.digest(), "Snapshot replay" );
	const auto h = w.digest();
	for ( unsigned i = 0; i < 6; ++i )
		state.commit( setup.registry, end, w, spray, mass, 9.81f );
	check( state.total.pairs == 1 && h == w.digest(), "A resting plate sprayed again" );
	auto moved = pool( .2f );
	const V3 d{ 100, -100, 0 };
	tread::Sweep shifted;
	roof::Flights second;
	shifted.commit( setup.registry, setup.at( 25, 1.45f ), moved, second, mass, 9.81f );
	const Road road;
	moved.setDomain( road, road, d, 0, []( V2 ) { return street::Profile{}; } );
	shifted.commit( setup.registry, setup.at( 25, -.25f, d ), moved, second, mass, 9.81f );
	check( second.active().size() == 2, "Transferred work lost across origin" );
	close( shifted.total.ejectedM3, r.ejectedM3, 1.e-12, "Origin changed volume" );
	close( simd_distance( second.active()[1].centreCm + d, pair[1].centreCm ), 0, .0001, "Origin moved jet" );
	std::printf( "Film %.6g mL swept %.6g squeezed %.6g mL paid %.8g of %.8g J, reaction %.7g Ns\n",
				 r.sweptM3 * 1.e6, r.displacedM3 * 1.e6, r.ejectedM3 * 1.e6, r.launchJ, r.workJ,
				 r.boundaryNs.z );
}
// Fixtures for signed pressure flux. One independent narrow vertical
// or horizontal curb crosses a face without hiding either cell centre.
struct CurbRoad : Road {
	int wall = -1;
	template <class Fn> void forEachBoundary( StaticTile tile, const Fn& f ) const {
		Road::forEachBoundary( tile, f );
		if ( wall < 0 )
			return;
		City::Boundary lip{};
		lip.centre = V3{};
		lip.half = wall ? V3{ 500, .0625f, 8 } : V3{ .0625f, 500, 8 };
		lip.matter = Matter::Stone;
		f( parcel, 1u, lip );
	}
};
constexpr float g = 9.81f;
constexpr double rho = street_film::density, area = street_film::area;
auto flatBed = []( V2 ) { return street::Profile{}; };
StreetFilm fieldAt( int wall = -1, V3 origin = {}, float wet = 0.f ) {
	CurbRoad site;
	site.wall = wall;
	StreetFilm w;
	w.setDomain( site, site, origin, wet, flatBed );
	weather::Exposure weather{};
	weather.airC = 16;
	weather.relativeHumidity = .75f;
	w.setWeather( weather, V3{ 0, 0, -g } );
	return w;
}
void fill( StreetFilm& w, V3 p, double hM = .002, V3 impulse = {} ) {
	const double hold = .001 * w.source().data.baseRetentionMm;
	check( w.deposit( p, area * ( hM + hold ), impulse ), "Failed to load receiver" );
}
street_film::Squeeze load( V3 cell, V3 centre ) {
	return { cell, centre, .01, 1.e-5, .01, g, SimulationTick };
}
void closingContact() {
	auto centred = pool( .2f );
	auto isolated = fieldAt();
	fill( isolated, target );
	auto next = load( target, target );
	const auto h = isolated.digest(), rev = isolated.revision();
	auto untouched = isolated.squeeze( next );
	check( !untouched.routedM3 && h == isolated.digest() && rev == isolated.revision(),
		   "Subcell press teleported into disconnected dry neighbours" );
	auto checkIneligible = [&]( street_film::Squeeze q ) {
		check( !isolated.squeeze( q ).routedM3 && isolated.digest() == h && isolated.revision() == rev,
			   "Invalid pressure mutated storage" );
	};
	auto bad = next;
	bad.centreCm.x = 90;
	checkIneligible( bad );
	bad = next;
	bad.availableJ = NAN;
	checkIneligible( bad );
	bad = next;
	bad.gravity = -g;
	checkIneligible( bad );
	bad = next;
	bad.seconds = 0;
	checkIneligible( bad );
	bad = next;
	bad.mobileM3 = -1.;
	checkIneligible( bad );
	auto dry = fieldAt();
	const auto dryKey = dry.digest();
	check( !dry.squeeze( next ).routedM3 && dryKey == dry.digest() && !dry.needsStep(),
		   "Dry pressure changed activity" );

	Binding path;
	roof::Flights flight;
	tread::Sweep drive;
	const auto before = centred.digest(), revision = centred.revision();
	const V3 other{ 75, 25, 0 };
	const auto depth = centred.column( other ).depthM;
	const auto drop = centred.balance().dripM3;
	for ( float z : { .1875f, .0625f } )
		drive.commit( path.registry, path.at( 25, z ), centred, flight, V2{ 1.5f, 1.5f }, g );
	const auto& r = drive.total;
	check( r.contacts == 1 && !r.pairs && !r.ejectedM3 && !r.viscousJ && flight.active().empty(),
		   "Slow closure launched drops or booked friction" );
	close( r.sweptM3, .0000125, 1.e-10, "Plate sweep" );
	close( r.displacedM3, 2.95255e-6, 1.e-10, "Pressure model" );
	check( r.routedM3 > 0 && r.routedM3 < r.displacedM3 && r.sheetWorkJ > 0 && r.sheetWorkJ <= r.workJ &&
			   !r.retainedM3 && centred.digest() != before && centred.revision() != revision,
		   "Pressure changed a counter only" );
	close( ( centred.column( other ).depthM - depth ) * area, r.routedM3, 1.e-14,
		   "Missing first face response" );
	close( centred.balance().dripM3, drop, 0, "Pressure counted as rain" );
	close( centred.balance().errorM3(), 0, 1.e-14, "Closure continuity" );
	std::printf( "Pressure slow %.7f mL moved, %.6f uL across wet face, %.9g J potential\n",
				 1.e6 * r.displacedM3, 1.e9 * r.routedM3, r.sheetWorkJ );
}
void pressureEdges() {
	for ( int axis : { 0, 1 } )
		for ( float sign : { -1.f, 1.f } )
			for ( bool blocked : { false, true } ) {
				V3 a{ -25, -25, 0 };
				a[axis] = sign * 25;
				auto b = a, edge = a;
				b[axis] = -a[axis];
				edge[axis] = sign * .5f;
				auto w = fieldAt( blocked ? axis : -1 );
				fill( w, a, .002, V3{ .05f, -.04f, 0 } );
				const auto before = w.balance();
				const auto hash = w.digest(), rev = w.revision();
				const auto originalVelocity = w.column( a ).velocityMps;
				auto moved = w;
				const V3 shift{ 100, -100, 0 };
				CurbRoad site;
				site.wall = blocked ? axis : -1;
				moved.setDomain( site, site, shift, 0, flatBed );
				check( w.column( a ).valid && w.column( b ).valid, "Thin curb removed whole support" );
				const auto row = w.squeeze( load( a, edge ) );
				const auto shifted = moved.squeeze( load( a - shift, edge - shift ) );
				close( row.routedM3, shifted.routedM3, 1.e-14, "Signed seam changed across shift" );
				if ( blocked ) {
					check( !row.routedM3 && !w.sample( b ).wetness && hash == w.digest() && rev == w.revision(),
						   "Subcell curb leaked pressure" );
					continue;
				}
				check( row.routedM3 > 0 && row.routedM3 == row.retainedM3 && w.sample( b ).wetness > 0 &&
						   !w.column( b ).depthM,
					   "Dry shoulder did not capture approaching rim" );
				close( simd_length( row.supportNs - originalVelocity * float( rho * row.retainedM3 ) ), 0,
					   1.e-9, "Pinned water did not pay the support" );
				close( simd_distance( originalVelocity, w.column( a ).velocityMps ), 0, 1.e-7,
					   "Departure accelerated source" );
				close( before.mobileM3 - w.balance().mobileM3, row.retainedM3, 1.e-14, "Retention debit" );
				close( w.balance().storedM3, before.storedM3, 1.e-14, "Signed pressure lost mass" );
			}

	const V3 other{ 75, 25, 0 };
	auto q = load( target, V3{ 49.9f, 25, 0 } );
	for ( double room : { 0., 1.e-7 } ) {
		auto w = fieldAt();
		fill( w, target );
		const double max = .001 * w.source().data.maximumDepthMm * area;
		check( w.deposit( other, max - room ), "Full road" );
		const auto h = w.digest();
		auto r = w.squeeze( q );
		close( r.routedM3, room, 1.e-14, "Full receiver borrowed capacity" );
		close( w.balance().errorM3(), 0, 1.e-14, "Full receiver balance" );
		check( !w.balance().overflowM3 && ( room || w.digest() == h ), "Full pressure overflow" );
	}
	// A ledge needs positive head. Loading cannot move water to
	// the opposite side just because it falls inside the rim.
	auto ledge = fieldAt();
	CurbRoad level;
	ledge.setDomain( level, level, {}, 0,
					 []( V2 p ) { return street::Profile{ p.x >= 50 ? 6.f : 0.f, 0, 0, {} }; } );
	fill( ledge, target );
	const auto cold = ledge.digest();
	q.availableJ = .001;
	check( !ledge.squeeze( q ).routedM3 && cold == ledge.digest(), "Climbed an unpaid step" );
	q.availableJ = .01;
	const auto uphill = ledge.squeeze( q );
	check( uphill.routedM3 > 0 && uphill.workJ > 0 && uphill.workJ <= q.availableJ, "Paid head vanished" );

	auto w = pool( .2f );
	q.availableJ = 1.e-10;
	auto tiny = w.squeeze( q );
	check( tiny.workJ > 0 && tiny.workJ <= q.availableJ && tiny.routedM3 < 1.e-7,
		   "Uphill work exceeded pressure budget" );
}

void equalOpposites() {
	// A single loaded cell and two loaded cells sharing an edge.
	for ( float mid : { 25.f, 50.f } ) {
		auto w = fieldAt();
		for ( int i = -1; i <= 2; ++i )
			for ( int j = -1; j <= 1; ++j )
				fill( w, target + V3{ 50.f * i, 50.f * j, 0 } );
		const auto before = w.balance();
		const auto baseline = w.column( target ).depthM;
		Binding path;
		roof::Flights flight;
		tread::Sweep drive;
		for ( float z : { .1875f, .0625f } )
			drive.commit( path.registry, path.at( mid, z ), w, flight, V2{ 1.5f, 1.5f }, g );
		const auto& r = drive.total;
		check( r.contacts == ( mid == 25.f ? 1u : 2u ) && !r.pairs && r.routedM3 > 0 && !r.retainedM3 &&
				   r.sheetWorkJ <= r.workJ && r.routedM3 < r.displacedM3,
			   "Multiple pressure patches changed the source budget" );
		double mx = 0., my = 0.;
		for ( int i = -1; i <= 2; ++i )
			for ( int j = -1; j <= 1; ++j ) {
				const auto place = target + V3{ 50.f * i, 50.f * j, 0 };
				const auto value = w.column( place );
				const double moved = ( value.depthM - baseline ) * area;
				mx += ( place.x - mid ) * moved;
				my += ( place.y - 25.f ) * moved;
				check( simd_all( value.velocityMps == V2{} ), "Static pressure introduced net velocity" );
			}
		close( mx, 0., 1.e-13, "Symmetric patch drifted east" );
		close( my, 0., 1.e-13, "Symmetric patch drifted north" );
		close( w.balance().storedM3, before.storedM3, 1.e-14, "Multiple patches lost fluid" );
		const V3 left{ -25, 25, 0 };
		check( w.column( left ).depthM > baseline, "Outer wet edge remained motionless" );
		std::vector<V4> words( StreetFilm::maxWords );
		check( w.pack( words ) == words.size(), "Short pressure pack" );
		const auto optical = street_film::readFilm( words.data() + 1, words.front(), left );
		close( optical.depthCm, 100. * w.column( left ).depthM, 2.e-8, "Optical depth did not follow volume" );
		auto replay = w;
		for ( int t = 0; t < StreetFilm::intervals; ++t ) {
			w.step();
			replay.step();
		}
		check( replay.digest() == w.digest(), "Sheet replay diverged" );
		close( w.balance().errorM3(), 0., 1.e-14, "Delayed pressure leakage" );
	}
}
struct Inventory {
	double joules{};
	V3 momentum{};
};
double norm2( V3 v ) {
	return double( v.x ) * v.x + double( v.y ) * v.y + double( v.z ) * v.z;
}
Inventory localEnergy( const StreetFilm& w, const roof::Flights& spray ) {
	Inventory result;
	for ( V3 place : { target, V3{ 75, 25, 0 } } ) {
		auto c = w.column( place );
		const double mass = c.depthM * area * rho;
		const auto velocity = simd_make_float3( c.velocityMps, 0 );
		result.momentum += float( mass ) * velocity;
		result.joules += .5 * mass * ( norm2( velocity ) + g * c.depthM );
	}
	for ( const auto& p : spray.active() ) {
		check( p.phase == roof::Phase::Spray, "Unexpected separate spray owner" );
		const double mass = p.volumeM3 * rho;
		result.momentum += float( mass ) * p.velocityMps;
		result.joules += mass * ( .5 * norm2( p.velocityMps ) + g * .01 * p.centreCm.z +
								  300. * roof::tensionNm / ( rho * p.radiusCm ) );
	}
	return result;
}
void slidingAndEjection() {
	Binding shoe;
	for ( bool limited : { false, true } ) {
		auto w = pool( .2f );
		const V3 other{ 75, 25, 0 };
		check( w.deposit( target, 1.e-6, V3{ -.032f, .024f, 0 } ) &&
				   w.deposit( other, 1.e-6, V3{ .019f, -.011f, 0 } ),
			   "Sliding patch supply" );
		roof::Flights spray;
		const auto before = localEnergy( w, spray );
		const auto oldVolume = w.balance();
		auto read = shoe.collect( w, frame( 43, 1.45f ), frame( 45, -.25f ) );
		check( read && read.value().count == 1, "One loaded sliding patch" );
		const auto& patch = read.value().patches.front();
		const auto velocity = patch.moment * float( .01 / ( patch.footprintM2 * SimulationTick ) );
		auto law = resources::TreadResponse::Welted.data;
		if ( limited )
			law.breakupFraction = 1.f;
		tread::Result r{};
		uint64_t sequence = 0;
		tread::press( w, spray, read.value(), law, 1.5f, g, 7, sequence, r );
		check( r.contacts == 1 && r.pairs == 1 && r.ejectedM3 > 0 && r.ejectedM3 < r.displacedM3 &&
				   r.ejectedM3 + r.routedM3 <= r.displacedM3 && r.launchJ + r.sheetWorkJ <= r.workJ + 1.e-12,
			   "Accepted packet reused displacement or launch energy" );
		if ( limited )
			close( r.launchJ + r.sheetWorkJ, r.workJ, 1.e-12, "Finite surface head absent from ejection cap" );
		else
			check( r.routedM3 > 0 && r.sheetLossJ > 0 && r.viscousJ > 0,
				   "Moving pressure lost the lateral component" );
		const auto after = localEnergy( w, spray );
		const V3 support = r.boundaryNs + simd_make_float3( r.supportNs, 0 );
		const double net = simd_length( after.momentum + support - before.momentum );
		close( net, 0., 4.e-8, "Moving patch horizontal or airborne recoil" );
		const double supplied = -double( velocity.x ) * r.boundaryNs.x - double( velocity.y ) * r.boundaryNs.y;
		const double work = supplied + r.launchJ + r.sheetWorkJ - r.sheetLossJ - r.viscousJ;
		const double error = after.joules - before.joules - work;
		close( error, 0., 1.e-8, "Whole patch mechanical energy" );
		close( w.balance().storedM3 + spray.account().fromFilmM3, oldVolume.storedM3, 1.e-14,
			   "Moving patch water budget" );
		std::printf( "Moving pressure %s, routed %.7g mL, ejected %.7g mL, error %.7g Ns %.7g J\n",
					 limited ? "work limited" : "partial", 1.e6 * r.routedM3, 1.e6 * r.ejectedM3, net, error );
	}
}
void wetForcing() {
	auto w = fieldAt( -1, {}, 1.f );
	const auto initial = w.column( target );
	const double h =
		w.source().data.initialSupplySeconds * double( FOrraPrecipitation::LiquidKgM2S( 1 ) ) / rho -
		.001 * w.source().data.baseRetentionMm;
	close( initial.depthM, h, 1.e-10, "Exposed initial supply" );
	Binding shoe;
	tread::Sweep loaded;
	roof::Flights spray;
	const auto delivered = w.balance().dripM3;
	for ( float z : { .0135f, .001f } )
		loaded.commit( shoe.registry, shoe.at( 45, z ), w, spray, V2{ 1.5f, 1.5f }, g );
	const auto& row = loaded.total;
	check( row.routedM3 > 0 && !row.pairs && !row.ejectedM3 && !row.retainedM3 &&
			   w.balance().dripM3 == delivered,
		   "Exposed thin sheet missed a low-speed wet edge" );
	close( w.balance().errorM3(), 0., 1.e-12, "Exposed film ledger" );
	std::printf( "Exposure %.7f mm, branch moved %.8g uL, routed %.8g uL\n", 1000. * initial.depthM,
				 1.e9 * row.displacedM3, 1.e9 * row.routedM3 );
}
void porousPavement() {
	// Keep the actual street profile and the normal starting exposure.
	// Bright pore water cannot launch a jet. An accepted supply can
	// unlock the very same contact, without another weather advance.
	Binding shoe;
	for ( float side : { -1.f, 1.f } ) {
		StreetFilm w;
		const Road road;
		w.setDomain( road, road, {}, 1.f );
		const V3 donor = side * V3{ 475, 475, 0 };
		const V3 receiver = donor - V3{ 50.f * side, 0, 0 };
		const auto material = street::profile( donor.xy );
		const auto& law = w.source().data;
		const double retentionMm = law.baseRetentionMm + law.porousRetentionMm * material.porosity;
		const double supplyMm = 1000. * FOrraPrecipitation::LiquidKgM2S( 1 ) * law.initialSupplySeconds / rho;
		check( w.column( donor ).valid && w.column( receiver ).valid && w.sample( donor ).wetness > 0 &&
				   !w.column( donor ).depthM && retentionMm > supplyMm,
			   "Missing retained-only wet paving" );
		auto at = [&]( float height ) {
			auto pose = frame( 455.f * side, height );
			pose.columns[3].y = donor.y;
			return pose;
		};
		const auto inspect = [&] { return shoe.collect( w, at( .1875f ), at( .0625f ) ); };
		const auto start = w.digest();
		const auto retained = inspect();
		check( retained && !retained.value().count && start == w.digest(),
			   "Wet paving counted retained volume as free water" );
		const double localM3 = .002 * area;
		check( w.deposit( donor, localM3 ), "Additional runoff refused" );
		const auto a = w.balance();
		const auto wet = inspect();
		check( wet && wet.value().count == 1, "Same paving missed a new mobile layer" );
		close( w.column( donor ).depthM, .001 * ( supplyMm - retentionMm ) + localM3 / area, 1.e-10,
			   "Pore intake before sheet launch" );
		const auto prior = w.column( receiver ).depthM;
		roof::Flights spray;
		tread::Result report{};
		uint64_t serial = 0;
		tread::press( w, spray, wet.value(), resources::TreadResponse::Welted.data, 1.5f, g, 7, serial,
					  report );
		const auto b = w.balance();
		check( report.routedM3 > 0 && !report.pairs && !report.ejectedM3 && report.sheetWorkJ <= report.workJ &&
				   b.dripM3 == a.dripM3 && b.incidentM3 == a.incidentM3,
			   "Paving failed to route new supply" );
		check( w.column( receiver ).depthM > prior || report.retainedM3 > 0, "No receiver debit" );
		close( b.storedM3, a.storedM3, 1.e-14, "Runoff pressure changed inventory" );
		close( b.errorM3(), 0., 1.e-12, "Runoff ledger" );
		std::printf( "Paving %+.0f supply %.6f mm held %.6f mm, new supply %.3f mL, routed %.6g uL\n", side,
					 supplyMm, retentionMm, 1.e6 * localM3, 1.e9 * report.routedM3 );
	}
}
void loadedFlow() {
	porousPavement();
	closingContact();
	pressureEdges();
	equalOpposites();
	slidingAndEjection();
	wetForcing();
	std::puts( "Signed, sealed, retained, simultaneous, sliding, saturation and pressure controls passed" );
}

void fullCapacity() {
	auto w = pool( .2f );
	const auto ok = []( double, V2 ) { return true; };
	const auto digest = w.digest();
	check( !w.lift( target, .005, ok ) && !w.lift( target, -.01, ok ) && !w.lift( target, NAN, ok ) &&
			   !w.lift( target, .0001, []( double, V2 ) { return false; } ) && w.digest() == digest,
		   "Refusal or impossible withdrawal changed film" );
	check( w.deposit( target, 1.e-5, V3{ .001f, -.004f, 0 } ), "Driven film" );
	auto v = w.column( target ).velocityMps;
	check( simd_length( v ) > 0, "No advection" );
	check( w.lift( target, .00002,
				   [&]( double m, V2 u ) { return std::abs( m - .00002 ) < 1.e-14 && simd_all( u == v ); } ),
		   "Rejected withdrawal" );
	close( simd_distance( w.column( target ).velocityMps, v ), 0, 1.e-7, "Advection changed on withdrawal" );
	close( w.balance().errorM3(), 0, 1.e-14, "Storage imbalance" );
	roof::Flights pool;
	roof::Release offer{};
	offer.volumeM3 = 1.e-8;
	offer.radiusCm = .1f;
	offer.durationS = SimulationTick;
	offer.drops = 1;
	offer.source = 13;
	for ( uint32_t i = 1; i < roof::Flights::capacity; ++i ) {
		offer.serial = i;
		check( pool.admit( offer, {} ), "Fixture overflow" );
	}
	tread::Sweep step;
	Binding setup;
	auto before = w.balance();
	for ( float z : { 1.45f, -.25f } )
		step.commit( setup.registry, setup.at( 25, z ), w, pool, { 1.5f, 1.5f }, 9.81f );
	check( step.total.routedM3 > 0 && !step.total.launchJ && step.total.sheetWorkJ <= step.total.workJ &&
			   std::abs( w.balance().storedM3 - before.storedM3 ) < 1.e-14,
		   "Refused flight suppressed pressure flow or spent launch energy" );
	check( pool.active().size() == roof::Flights::capacity - 1 && step.total.blocked == 1 &&
			   !step.total.pairs && pool.account().sheetLimited == 1 &&
			   w.balance().ejectedM3 == before.ejectedM3,
		   "Half pair at capacity" );
	// Reuse the already saturated flight queue. Measure the second
	// event in its moving sheet frame. Earlier parcels are untouched.
	auto press = setup.collect( w, frame( 43, 1.45f ), frame( 45, -.25f ) );
	check( press && press.value().count == 1, "Missing refusal sweep" );
	auto& z = press.value().patches[0];
	V3 u = z.moment * float( .01 / ( z.footprintM2 * SimulationTick ) );
	roof::Flights empty;
	const auto start = localEnergy( w, empty );
	tread::Result result{};
	uint64_t serial = 0;
	tread::press( w, pool, press.value(), resources::TreadResponse::Welted.data, 1.5f, g, 9, serial, result );
	const auto stop = localEnergy( w, empty );
	const auto support = result.boundaryNs + simd_make_float3( result.supportNs, 0 );
	check( result.blocked == 1 && !serial && result.routedM3 > 0 && !result.launchJ && !result.ejectedM3 &&
			   pool.active().size() == roof::Flights::capacity - 1,
		   "Refused moving jet consumed a portion" );
	const double boundary = -double( u.x ) * support.x - double( u.y ) * support.y;
	const double work = boundary + result.sheetWorkJ - result.sheetLossJ - result.viscousJ;
	close( simd_length( stop.momentum + support - start.momentum ), 0., 4.e-8, "Refused jet momentum error" );
	close( stop.joules - start.joules, work, 1.e-8, "Refused jet left a launch charge" );
	std::printf( "Denied moving pressure %.7g mL across wet face, debit %.7g J\n", 1.e6 * result.routedM3,
				 result.launchJ );
}
} // namespace
int main() {
	geometry();
	dryAndRetained();
	work();
	fullCapacity();
	loadedFlow();
	std::puts( "Lower envelope, seam, active depth, withdrawal, rest, replay and pressure controls passed" );
}
