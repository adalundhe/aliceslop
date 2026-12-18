#include "Game/Physics/BenchPacket.hpp"
#include "Game/Physics/Boundary.hpp"
#include "Game/Physics/World.hpp"
#include "Game/Physics/RoofFlight.hpp"
#include "Game/Physics/Members.hpp"
#include "Game/Physics/FracturePersistence.hpp"
#include "Game/Physics/Submission.hpp"
#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/RigidMass.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <stdexcept>

using namespace orra;
using namespace orra::physics;
namespace {
// Copy exactly the production pair for independent simulation snapshots.
struct TestWorld : World {
	Registry registry;
	void stream( const City& city, V3 p ) { World::stream( city, p, registry ); }
	void advance( const Interface& i ) { World::advance( i, registry ); }
	void add( const Body& b ) { World::add( b, registry ); }
	bool push( uint64_t id, V3 f, V3 at ) { return World::push( id, f, at, registry ); }
};
using Clock = std::chrono::steady_clock;
const impact::Events empty;
const weather::Exposure still;
void check( bool pass, const char* why ) {
	if ( !pass )
		throw std::runtime_error( why );
}
void load( TestWorld& w, City& city, V3 p ) {
	city.stream( p );
	w.stream( city, p );
	check( w.report().scenery > 0 && w.report().scenery + w.report().fixed < 2048,
		   "Missing district or over budget" );
}
template <class T> void timings( const char* name, T& world, weather::Exposure exposure, int ticks ) {
	std::vector<double> time;
	time.reserve( ticks );
	for ( int i = 0; i < ticks; ++i ) {
		auto start = Clock::now();
		world.advance( { {}, empty, empty, exposure } );
		auto stop = Clock::now();
		time.push_back( std::chrono::duration<double, std::milli>( stop - start ).count() );
	}
	std::sort( time.begin(), time.end() );
	const auto& s = world.report();
	printf( "%s n=%d tick CPU ms p50 %.4f p95 %.4f max %.4f particles %u bodies %u denied %u\n", name, ticks,
			time[ticks / 2], time[ticks * 95 / 100], time.back(), s.particles, s.free,
			world.particles().denied() );
}
void rooftops() {
	for ( V3 focus : { V3{}, V3{ 12500, 2517, 0 }, V3{ -3800, -1200, 0 } } ) {
		City city;
		TestWorld w;
		const bool dry = focus.x < 0.f;
		city.startWeather( dry ? 2180 : 104 );
		load( w, city, focus );
		std::vector<double> time;
		const auto run = [&]( TestWorld& world, V3 position ) {
			const auto air = city.climate( position, false );
			const auto local = city.exposure( position );
			weather::Exposure external;
			external.windMps = air.windMps;
			external.airC = air.airC;
			external.relativeHumidity = air.relativeHumidity;
			external.rain = air.liquid();
			world.advance( { {},
							 empty,
							 empty,
							 local,
							 air.sleet,
							 air.snow,
							 air.rain,
							 &external,
							 air.wetness,
							 air.snowCover,
							 &city,
							 air.storm } );
		};
		for ( unsigned i = 0; i < 360; ++i ) {
			city.weatherFor( 1. / SimulationHz );
			auto start = Clock::now();
			run( w, focus );
			time.push_back( std::chrono::duration<double, std::milli>( Clock::now() - start ).count() );
			const auto r = w.catchmentBalance();
			const auto& f = w.runoffAccount();
			check( std::abs( r.shedM3 - f.admittedM3 ) < 1.e-10 && std::abs( f.errorM3() ) < 1.e-9 &&
					   std::abs( r.errorM3() ) < 1.e-8,
				   "Roof, flight and destination budgets disagree" );
			check( std::abs( f.filmM3 - w.filmBalance().dripM3 ) < 1.e-9 &&
					   std::abs( r.receivedM3 - f.roofM3 ) < 1.e-9,
				   "Uncredited or duplicate roof receipt" );
			if ( i == 97 ) {
				auto snapshot = w;
				run( w, focus );
				run( snapshot, focus );
				check( snapshot.digest() == w.digest(), "Wind, release or landing differs after replay" );
			}
		}
		auto r = w.catchmentBalance();
		auto a = w.runoffAccount();
		std::sort( time.begin(), time.end() );
		std::printf( "Roof world %.0f received %.8f m3 shed %.8f, in motion %.8f, paving %.8f channel %.8f "
					 "roof %.8f other %.8f retired %.8f. %llu breaks %llu spray, peak %u denied %llu limited "
					 "%llu. Time median %.4f p95 %.4f max %.4f ms\n",
					 focus.x, r.incidentM3, a.admittedM3, a.transitM3, a.filmM3, a.waterM3, a.roofM3, a.solidM3,
					 a.departedM3, (unsigned long long)a.breaks, (unsigned long long)a.sprays, a.peak,
					 (unsigned long long)a.denied, (unsigned long long)a.limited, time[180], time[341],
					 time.back() );
		if ( dry ) {
			check( r.incidentM3 == 0 && !a.accepted && !a.peak && w.runoff().empty(),
				   "Dry eave emitted water" );
		} else {
			check( r.incidentM3 > 0 && a.accepted && a.peak && a.breaks && !a.denied && !a.limited,
				   "Wet eave failed" );
			check( a.sprayJ <= a.strikeJ && a.sprayM3 <= a.admittedM3, "Unpaid secondary discharge" );
			if ( focus.x == 0 )
				check( a.filmM3 > 0 && a.sprays, "Street eaves never delivered to the paving" );
			check( !w.runoff().empty(), "No flight for rebase" );
			auto before = w.runoff().front();
			const auto old = w.originCm();
			load( w, city, focus + V3{ 2550, 0, 0 } );
			check( simd_any( w.originCm() != old ) && !w.runoff().empty() && w.runoff()[0].id == before.id &&
					   simd_length( ( w.runoff()[0].centreCm - before.centreCm ) - ( old - w.originCm() ) ) <
						   .002f,
				   "Rebase moved detached water" );
		}
	}
}

void districts( City& city ) {
	TestWorld w;
	unsigned largest = 0;
	for ( V3 p :
		  { V3{}, V3{ 1249, -1249, 0 }, V3{ 1251, -1251, 0 }, V3{ 1060, 7620, 0 }, V3{ 2500, 7500, 0 },
			V3{ 2300, 2500, -1024 }, V3{ 3660, 2500, -1024 }, V3{ 3660, 7500, -1024 }, V3{ -2400, -2350, 0 },
			V3{ 198400, 348130, 384 }, V3{ 550000, -300000, 0 }, V3{ -999945, 749941, 0 } } ) {
		load( w, city, p );
		printf( "Stream %.0f %.0f %.0f cm geometry %u fixed %u\n", p.x, p.y, p.z, w.report().scenery,
				w.report().fixed );
		largest = std::max( largest, w.report().scenery );
		unsigned reference = 0;
		for ( const auto& cell : city.parcels() ) {
			if ( cell.lod > 1 )
				continue;
			uint32_t raw = 0;
			for ( const auto& b : city.boundaries( cell ) ) {
				const auto ordinal = raw++;
				const auto oldAddress = uint64_t( ( cell.y + 150 ) * 400 + cell.x + 200 );
				const auto historic = ( uint64_t( 1 ) << 60 ) | ( oldAddress << 32 ) | ( ordinal + 1u );
				check( boundaryId( cell, ordinal ) == historic, "Boundary identity migration" );
				if ( b.matter == City::Matter::Water )
					continue;
				auto q = b.centre + ( V3{ cell.x * City::block, cell.y * City::block, 0 } - w.originCm() );
				auto h = b.half;
				if ( !simd_any( simd_abs( q.xy ) - h.xy > 3900.f ) && q.z - h.z <= 2650 &&
					 q.z + h.z >= -1600 ) {
					++reference;
					const auto fixture = boundaryCollider( cell, ordinal, b, w.originCm() );
					auto page = w.surfaces();
					auto match = std::lower_bound( page.begin(), page.end(), historic,
												   []( const auto& c, uint64_t id ) { return c.id < id; } );
					check( match != page.end() && match->id == historic && simd_all( match->positionCm == q ) &&
							   simd_all( fixture.positionCm == q ) && simd_all( fixture.shape.halfCm == h ) &&
							   fixture.material == match->material && fixture.friction == match->friction,
						   "Boundary chart disagrees with world" );
				}
			}
		}
		check( w.surfaces().size() == reference, "Metre grid lost or repeated scenery" );
		for ( size_t i = 1; i < w.surfaces().size(); ++i )
			check( w.surfaces()[i - 1].id < w.surfaces()[i].id, "Tile iteration changed ownership order" );
		Shelter geometry;
		geometry.load( city, w.originCm() );
		for ( int k = 0; k < 512; ++k ) {
			const V3 world =
				p + V3{ float( ( k * 2333 ) % 6007 - 3003 ) + .31f, float( ( k * 509 ) % 4973 - 2456 ) + .13f,
						float( ( k * 67 ) % 1203 - 90 ) + .23f };
			check( geometry.blocked( world - w.originCm() ) == city.climate( world ).sheltered,
				   "Canopy and weather disagree" );
		}
		if ( p.z < 0 ) {
			const auto f = w.fluid( p - w.originCm() );
			check( f.valid && std::abs( f.depthCm - .1f ) < .003f, "Collector water mismatch" );
		}
		w.advance( { {}, empty, empty, still } );
		check( !w.report().births && !w.report().free, "Streaming manufactured an impact" );
	}
	printf( "Max static %u\n", largest );
}
void arrivals( City& city, float reach = 0.f ) {
	TestWorld w;
	load( w, city, {} );
	w.setGravity( {} );
	Body b;
	b.id = ( 5ull << 60 ) + 119;
	b.material = Material::Iron;
	b.shape = { Geometry::Sphere, { 5, 5, 5 } };
	b.densityKgM3 = substance( b.material ).densityKgM3;
	b.positionCm = { -15, 0, 115 };
	b.velocityMps = { 12, 0, 0 };
	b.friction = 0;
	b.restitution = .3f;
	w.add( b );
	Probe target{ ( 2ull << 60 ) + 941, { 0, 0, 115 }, 5, 0, false, 132, 6 };
	// The same witness must be reachable half-way between the
	// centre and the old high endpoint. The lower end stays above grade.
	const auto tangent = target.localCm;
	target.localCm.z -= reach * .5f;
	target.halfSpineCm = reach;
	auto step = [&]( TestWorld& q ) { q.advance( { { &target, 1 }, empty, empty, still } ); };
	TestWorld control = w;
	control.advance( { {}, empty, empty, still } );
	auto unexpected = []( const Arrival& ) { throw std::logic_error( "Unexpected physical delivery" ); };
	check( !control.deliver( unexpected ), "Empty world action" );
	step( w );
	TestWorld replay = w;
	const auto digest = w.digest();
	Arrival first;
	auto receive = [&]( const Arrival& a ) {
		first = a;
		check( !w.deliver( unexpected ), "Nested duplicate" );
	};
	check( w.deliver( receive ) == 1 && !w.deliver( unexpected ), "Lost or duplicate recipient" );
	check( first.instance == 132 && first.site == target.id && first.source == b.id && first.serial &&
			   first.part == 6 && !first.chart && !first.appliedToRecipient &&
			   first.material == Material::Iron && first.cause == Arrival::Cause::Dynamic,
		   "Wrong owner or material" );
	const float mass = 4.f / 3.f * 3.14159265f * .05f * .05f * .05f * b.densityKgM3;
	const auto end = w.bodies().front().velocityMps;
	check( simd_distance( first.worldCm, w.originCm() + V3{ -5, 0, 115 } ) < .02f &&
			   std::abs( first.fraction - .5f ) < .001f && first.normal.x > .999f &&
			   std::abs( first.relativeMps.x + 12 ) < .0001f && first.impulseNs.x > 0 &&
			   simd_length( first.impulseNs + mass * ( end - b.velocityMps ) ) < .002f &&
			   first.dissipatedJ > 0 && first.slidingJ == 0 && first.recipientJ == .5 * first.dissipatedJ &&
			   first.receiverRadiusCm == 5 && first.sourceShape.kind == Geometry::Sphere &&
			   simd_distance( first.sourceCentreCm, w.originCm() + V3{ -10, 0, 115 } ) < .01f &&
			   simd_distance( first.receiverCentreCm, w.originCm() + tangent ) < .001f &&
			   std::abs( first.dissipatedJ - .5 * mass * ( 144. - simd_length_squared( end ) ) ) < .02,
		   "Receiver sign or work" );
	check( w.digest() == digest, "Listener fed back into physics" );
	check( replay.deliver( [&]( const Arrival& a ) {
		check( a.serial == first.serial && a.fraction == first.fraction &&
				   simd_all( a.impulseNs == first.impulseNs ),
			   "Changed snapshot contact" );
	} ) == 1,
		   "Lost snapshot receipt" );
	step( w );
	check( !w.deliver( unexpected ), "Repeated separating contact" );
	std::printf( "Arrival %.6f at %.3f cm, %.5f N s, %.5f J\n", first.fraction, first.worldCm.x,
				 first.impulseNs.x, first.dissipatedJ );
}
void sheet( City& city ) {
	TestWorld world;
	load( world, city, {} );
	const V3 side{ 2520, 0, 60 };
	const bool vertical = world.rainBlocked( side + V3{ 0, 0, 1350 }, side );
	const bool oblique = world.rainBlocked( side + .38f * V3{ 1200, 0, 600 }, side );
	const bool entering = world.rainBlocked( side + 1350.f * simd_normalize( V3{ 1200, 0, 600 } ), side );
	std::printf( "Gallery passage vertical %d side %d source %d\n", vertical, oblique, entering );
	const bool emptyGrade = world.filmBalance().exposedM2 <= 0;
	check( !emptyGrade, "No exposure on dry city grade" );
	const auto zero = world.filmRevision();
	auto quiet = world;
	quiet.advance( { {}, empty, empty, still } );
	check( world.filmRevision() == zero && quiet.filmRevision() == zero, "Quiet sheet generated a change" );
	weather::Exposure rain = still;
	rain.rain = 1.f;
	rain.relativeHumidity = 1.f;
	for ( int i = 0; i < 64; ++i )
		world.advance( { {}, empty, empty, rain } );
	const auto b = world.filmBalance();
	const double mass = FOrraPrecipitation::LiquidKgM2S( 1. ) * b.exposedM2 * ( 64. / SimulationHz );
	check( std::abs( b.incidentM3 * 1000. - mass ) < 1.e-5 * mass && std::abs( b.errorM3() ) < 1.e-8 &&
			   world.filmRevision() > zero,
		   "Duplicate or missing exterior water" );
	check( !quiet.filmBalance().incidentM3, "Borrowed wetness across snapshots" );
	V3 offset{ 1250, -625, 193 };
	std::vector<V4> dst( StreetFilm::maxWords );
	auto digest = world.digest();
	check( world.packFilm( dst, offset ) == dst.size() && world.digest() == digest,
		   "Packing sheet mutated state" );
	unsigned wet = 0, inside = 0;
	for ( int x = -11; x < 12; ++x )
		for ( int y = -14; y < 15; ++y ) {
			const V3 p{ 50.f * x + 25, 50.f * y + 25, 0 };
			auto a = world.streetWater( p );
			auto c = street_film::readFilm( dst.data() + 1, dst[0], p - offset );
			check( a.valid == c.valid &&
					   ( !a.valid || ( a.depthCm == c.depthCm && a.retainedMm == c.retainedMm &&
									   a.wetness == c.wetness && simd_all( a.velocityMps == c.velocityMps ) ) ),
				   "Rebased sheet sample" );
			if ( a.valid ) {
				++inside;
				wet += a.wetness > 0;
			}
			check( !world.streetWater( p + V3{ 0, 0, 80 } ).valid, "Floating wet contact" );
		}
	check( inside && wet, "Exposed grade stayed dry" );
	std::printf(
		"Street sheet %u/%u wet, area %.3f m2 %.9f m3 direct %.9f retained %.9f mobile %.12f m3 error\n", wet,
		inside, b.exposedM2, b.incidentM3, b.storedM3, b.mobileM3, b.errorM3() );
}
void solids( City& city ) {
	TestWorld w;
	load( w, city, {} );
	timings( "Empty district", w, still, 240 );
	check( !w.packSurfaces( {} ).count && !w.report().marks, "Clear floor gained a mark" );
	auto undisturbed = w;
	Body a;
	a.id = ( 5ull << 60 ) + 8;
	a.shape = { Geometry::Sphere, { 6, 6, 6 } };
	a.velocityMps = { 0, 0, -71 };
	a.positionCm = { 0, 0, 19 };
	a.material = Material::Iron;
	a.densityKgM3 = substance( a.material ).densityKgM3;
	w.add( a );
	w.advance( { {}, empty, empty, still } );
	check( w.bodies().front().positionCm.z >= 5.99f, "World floor tunnelling" );
	const V3 shift = { 1300, -2400, 93 };
	auto face = w.packSurfaces( {} ), moved = w.packSurfaces( shift );
	const auto& original = w.report();
	{
		Submission history;
		SurfaceDraw layers{};
		std::vector<ParticleInstance> instances( Submission::capacity );
		const auto digest = w.digest();
		for ( auto view : { V3{}, shift, V3{} } ) {
			const auto draws = w.submit( history, instances, view, false, &layers );
			check( layers.volumeBase == draws.opaque && layers.page.count == face.count,
				   "Receiver page changed with observing camera" );
			unsigned town = 0, object = 0;
			for ( unsigned i = 0; i < layers.page.count; ++i ) {
				if ( layers.page.spare[0] & ( 1u << i ) ) {
					++town;
					check( layers.frameSlot[i] == 0, "Moving chart attached to town" );
				} else {
					++object;
					const auto slot = layers.frameSlot[i];
					check( slot > 0 && slot <= draws.opaque, "Moving mark lost or in incorrect pass" );
					const auto& at = instances[slot - 1];
					check( simd_length( at.centre.xyz + view - w.originCm() - w.bodies().front().positionCm ) <
							   .002f,
						   "Body mark bound to different rendered object" );
				}
			}
			check( town && object && w.digest() == digest,
				   "Receiver page changed simulation or lost contact endpoint" );
		}
	}
	const float mass = sphereKg( 6, a.densityKgM3 );
	const double budget = .5 * mass * simd_length_squared( a.velocityMps + earth * SimulationTick );
	check( original.marks >= 2 && face.count == moved.count && face.count > 1 && original.surfaceWorkJ > 0 &&
			   original.surfaceWorkJ <= budget * 1.001 && !original.blockedMarks,
		   "Surface response exceeded contact budget" );
	for ( unsigned i = 0; i < face.count; ++i ) {
		const auto& stamp = face.rows[i];
		auto p = stamp.centreRadiusCm.xyz;
		check( simd_length( p - shift - moved.rows[i].centreRadiusCm.xyz ) < .002f, "Moved stain chart" );
		check( ( surfaceCandidates( face, p ) & ( 1u << i ) ) != 0, "Lost receiver in upload" );
	}
	std::printf( "Surface work %.5f J of %.5f J incoming, %u patches\n", original.surfaceWorkJ, budget,
				 original.marks );
	// At 71 m/s, with the stone's restitution, the first arc
	// alone lasts a little over 2 seconds. Measure the whole series
	// of decaying flights and give the island a second of quiet.
	const float bounce = std::max( a.restitution, substance( Material::Limestone ).restitution );
	const float ideal = -a.velocityMps.z * bounce;
	const float rebound = w.bodies().front().velocityMps.z;
	check( std::abs( rebound - ideal ) < .1f, "Rebound differs from material" );
	const float airtime = 2.f * ideal / ( gravityMps2 * ( 1.f - bounce ) );
	printf( "Collision rebound %.3f m/s, total predicted flight %.3f s\n", rebound, airtime );
	timings( "Sleep", w, still, int( std::ceil( ( airtime + 1.f ) * SimulationHz ) ) );
	check( w.bodies().front().asleep, "Supported sphere did not sleep" );
	const auto active = w.report().rigidSteps;
	check( w.report().fixedBuilds == 1 && !w.report().dynamicBuilds, "Unneeded collision index rebuild" );
	// Open drains can run even in clear weather. Compare with the same district
	// at the same instants without the sphere, including what reaches Metal.
	const auto toSleep = w.report().step - undisturbed.report().step;
	for ( uint64_t i = 0; i < toSleep; ++i )
		undisturbed.advance( { {}, empty, empty, still } );
	for ( int i = 0; i < 120; ++i ) {
		w.advance( { {}, empty, empty, still } );
		undisturbed.advance( { {}, empty, empty, still } );
		check( w.report().rigidSteps == active && w.bodies().front().asleep &&
				   undisturbed.report().rigidSteps == 0,
			   "Resting island advanced" );
		check( w.report().step == undisturbed.report().step &&
				   w.report().waterSteps == undisturbed.report().waterSteps &&
				   w.waterRevision() == undisturbed.waterRevision() &&
				   w.benchRevision() == undisturbed.benchRevision() &&
				   w.filmRevision() == undisturbed.filmRevision(),
			   "Sleeping sphere changed hydraulic activity" );
	}
	{
		auto samePacket = [&]( size_t capacity, auto pack ) {
			std::vector<V4> actual( capacity ), control( capacity );
			const auto n = pack( w, actual );
			return n && n <= capacity && n == pack( undisturbed, control ) &&
				   !std::memcmp( actual.data(), control.data(), n * sizeof( V4 ) );
		};
		check( samePacket( FluidWorld::maxWords,
						   []( const World& sim, auto& out ) { return sim.packWater( out, {} ); } ),
			   "Resting sphere changed water presentation" );
		check( samePacket( bench_skin::capacity,
						   []( const World& sim, auto& out ) { return sim.packBench( out, {} ); } ),
			   "Resting sphere changed interceptor presentation" );
	}
	TestWorld gravityChange = w;
	gravityChange.setGravity( { 0, 0, 4 } );
	gravityChange.advance( { {}, empty, empty, still } );
	check( gravityChange.bodies()[0].velocityMps.z > 0, "Changed field failed to wake island" );
	TestWorld other = w;
	check( w.push( a.id, { 1, 0, 1 }, w.bodies().front().positionCm ), "Missed impulse" );
	check( w.digest() != other.digest() && other.bodies().front().asleep, "Body shared between copies" );
	w.setGravity( { 0, 0, 3 } );
	w.advance( { {}, empty, empty, still } );
	check( w.bodies().front().velocityMps.z > 0, "Gravity field not applied" );
	try {
		w.setGravity( { NAN, 0, 0 } );
		throw std::runtime_error( "Nonfinite gravity accepted" );
	} catch ( const std::invalid_argument& ) {
	}
	weather::Exposure rain;
	rain.rain = 1;
	rain.windMps = { .4f, 2.f, 0 };
	TestWorld sheltered = other;
	weather::Exposure local;
	local.sheltered = true;
	for ( int k = 0; k < 120; ++k )
		sheltered.advance( { {}, empty, empty, local, 0, 0, 1, &rain } );
	check( sheltered.report().births > 100, "Indoor view erased exterior rain" );
	timings( "Rain", other, rain, 480 );
	check( other.report().births > 1100 && other.report().contacts > 0 && !other.particles().denied(),
		   "Rain source capacity" );
}
void fractureDelivery( City& city ) {
	TestWorld w;
	load( w, city, {} );
	auto linked = w.fixtures();
	auto it = std::find_if( linked.begin(), linked.end(), []( const Collider& c ) {
		return c.material == Material::Chip && simd_length( c.positionCm ) < 500;
	} );
	check( it != linked.end(), "No nearby brittle element" );
	const Collider panel = *it;
	const Entity attached = w.member( panel.id );
	check( w.registry.get<Fastening>( attached ) && w.registry.get<Mechanical>( attached ) &&
			   !w.registry.get<Motion>( attached ),
		   "Missing structural components" );
	check( w.registry.size() == w.fixtures().size(), "Static tiles became entities" );
	const V3 n = simd_act( simd_quaternion( panel.rotation ), V3{ 0, -1, 0 } );
	Probe p{ ( 2ull << 60 ) + 77, panel.positionCm + n * ( panel.shape.halfCm.y + 2.5f ), 2, 2 };
	auto push = [&]( TestWorld& a ) { a.advance( { { &p, 1 }, empty, empty, still } ); };
	push( w );
	check( w.report().broken == 0, "First sample swept" );
	auto miss = w;
	p.localCm -= n * 2.5f;
	push( w );
	check( w.report().broken > 0 && w.report().particles > 0 && w.report().free > 0,
		   "No coupled release or effect" );
	check( w.member( panel.id ) == attached && !w.registry.get<Fastening>( attached ) &&
			   w.registry.get<Motion>( attached ) && miss.registry.get<Fastening>( attached ),
		   "Broken component lifetime or shared snapshot" );
	auto replay =
		attached.send( Detach{ w.bodies().front() } ).run( Context<MechanicsSpace>{ w.registry, {} } );
	check( !replay || !replay.value().allowed, "Repeated structural release" );
	p.localCm += n * 5.f;
	push( miss );
	check( miss.report().broken == 0 && !miss.report().particles, "Separating sample broke link" );
	auto repeat = w;
	Submission frames;
	std::vector<ParticleInstance> out( Submission::capacity );
	std::vector<V4> water( FluidWorld::maxWords );
	for ( unsigned tick = 0; tick < 250; ++tick ) {
		w.advance( { {}, empty, empty, still } );
		repeat.advance( { {}, empty, empty, still } );
		if ( tick % 3 == 0 ) {
			auto a = w.submit( frames, out, {}, tick == 0 );
			check( a.opaque + a.transparent ==
					   w.fixtures().size() + w.bodies().size() + w.particles().active().size(),
				   "Missing submitted member" );
			check( w.packWater( water, {} ) != 0, "No fluid header" );
		}
		if ( w.digest() != repeat.digest() ) {
			fprintf( stderr, "First world divergence %u\n", tick );
			throw std::runtime_error( "Observing render changed world" );
		}
		for ( const auto& b : w.bodies() )
			check( b.positionCm.z >= -.2f && simd_length( b.velocityMps ) < 100, "Escape from collision" );
	}
	check( w.report().contacts > 0, "No secondary impact" );
	const auto departed = w.member( panel.id );
	check( !w.bodies().empty() && w.registry.get<detached::Layer>( departed ), "Detached component missing" );
	const auto row =
		std::find_if( w.bodies().begin(), w.bodies().end(), [&]( const Body& b ) { return b.id == panel.id; } );
	check( row != w.bodies().end(), "Detached component has no solver row" );
	const auto saved = *row;
	const auto count = unsigned( w.bodies().size() );
	load( w, city, V3{ 15000, 0, 0 } );
	check( w.report().parked == count && !w.report().pending && !w.registry.alive( departed ) &&
			   !w.member( panel.id ) && w.bodies().empty(),
		   "Leaving region retained a live collision" );
	check( !w.push( panel.id, V3{ .3f, 0, 0 }, {} ), "Inactive piece accepted force" );
	auto dormantCopy = w;
	w.advance( { {}, empty, empty, still } );
	dormantCopy.advance( { {}, empty, empty, still } );
	load( w, city, {} );
	load( dormantCopy, city, {} );
	const auto restored = w.member( panel.id );
	check( restored && restored != departed && !w.registry.alive( departed ) && !w.report().pending &&
			   !w.report().parked && w.bodies().size() == count && dormantCopy.digest() == w.digest(),
		   "Retirement changed replay or revived a handle" );
	const auto* motion = w.registry.get<Motion>( restored );
	check( motion && motion->state.id == panel.id && simd_all( motion->state.positionCm == saved.positionCm ) &&
			   simd_all( motion->state.rotation == saved.rotation ) &&
			   simd_all( motion->state.velocityMps == saved.velocityMps ) &&
			   simd_all( motion->state.angularRadS == saved.angularRadS ) &&
			   motion->state.wetness == saved.wetness && w.registry.get<detached::Layer>( restored ) &&
			   !w.registry.get<Fastening>( restored ) &&
			   bool( w.registry.get<surface::Layer>( restored ) ) == bool( surface::finish( saved.material ) ),
		   "Detached piece changed while inactive or lost coating" );
	check( w.push( panel.id, V3{ .002f, 0, 0 }, saved.positionCm ), "Restored piece rejected force" );
	for ( auto& b : w.fixtures() )
		check( b.id != panel.id, "Respawned a broken piece" );
	printf( "World break %u free at release, %llu emitted, %u contacts\n", w.report().broken,
			(unsigned long long)w.report().births, w.report().contacts );
}
void basin( City& city ) {
	int x = 1;
	while ( x < 190 && !City::hasBasin( x, 0 ) )
		++x;
	check( x < 190, "Missing basin" );
	TestWorld w;
	V3 open{ City::block * x + 1760, 2517, 0 };
	load( w, city, open );
	unsigned canopyHits = 0;
	for ( float dx : { 0.f, 740.f, 1350.f } ) {
		const auto p = open + V3{ dx, 0, -57 };
		const bool roof = w.rainBlocked( p + V3{ 0, 0, 1350 }, p );
		check( roof == ( dx == 740.f ), "Weather path did not respect physical bridge" );
		canopyHits += roof;
	}
	std::printf( "Vertical quay: %u of 3 blocked, page %zu B\n", canopyHits, w.rainPage().size_bytes() );
	const auto local = open - w.originCm();
	{
		auto wind = w;
		weather::Exposure exterior;
		exterior.windMps = { 13, 3, 0 };
		WaterHistory history;
		std::vector<V4> words( FluidWorld::maxWords );
		const auto version = wind.waterRevision();
		// A bank directory is static geometry. Require still water on either
		// side of the first upload, then check for real wind transfer below.
		check( !history.active(), "Basin history started in motion" );
		const auto initial = wind.packWater( words, open, &history, true );
		const auto header = words.front();
		check( initial > 1 && !history.active() && wind.waterRevision() == version && header.x > 0 &&
				   header.y == 0 && header.z == 0 && header.w < 0 && -header.w >= 1 + 3 * header.x &&
				   -header.w < initial,
			   "Invalid still bank packet" );
		const auto extension = words[size_t( -header.w )];
		check( extension.x == 0 && extension.y == 0 && extension.z > 0 && extension.z < initial &&
				   wind.waterWind( local - V3{ 0, 0, 57 } ).variance == 0 && wind.waterBoundCm() == 0,
			   "Calm basin has a moving surface" );
		for ( size_t i = 0; i < size_t( header.x ); ++i )
			check( words[1 + i * 3].w == 0, "Calm basin published a moving grid" );
		for ( int i = 0; i < 120; ++i )
			wind.advance( { {}, empty, empty, still, 0, 0, 0, &exterior } );
		const auto stamp = wind.digest();
		const auto size = wind.packWater( words, open, &history, false );
		check( size > 1 && history.active() && wind.waterRevision() != version,
			   "No wind transfer across shelter boundary" );
		check( wind.packWater( words, open + V3{ 200, 300, 0 }, &history, false ) == size &&
				   stamp == wind.digest(),
			   "Repeated submission fed wind back into simulation" );
		const auto left = wind.waterWind( local - V3{ 0, 0, 57 } );
		const auto below = wind.waterWind( local + V3{ 740, 0, -57 } );
		const auto right = wind.waterWind( local + V3{ 1350, 0, -57 } );
		printf( "Wind variance (west,bridge,east) %.8g %.8g %.8g\n", left.variance, below.variance,
				right.variance );
		check( left.variance > 0 && right.variance > 0 && below.variance == 0 && below.energyJm2 == 0,
			   "Shelter field covers the river or exposes the bridge" );
		printf( "Wind history %zu words after 1 s\n", size );
	}
	const auto water = w.fluid( local );
	check( water.valid && std::abs( water.depthCm + 57 ) < .001f, "Basin top" );
	auto through = sweepSphere( local + V3{ 0, 0, 140 }, local - V3{ 0, 0, 185 }, 3, w.surfaces() );
	check( !through.b, "Walking barrier blocks free material" );
	auto deck = local + V3{ 740, 0, 0 };
	auto supported = sweepSphere( deck + V3{ 0, 0, 140 }, deck - V3{ 0, 0, 185 }, 3, w.surfaces() );
	check( supported.b && std::abs( supported.pointCm.z ) < .02f, "No physical bridge" );
	Body b;
	b.id = ( 5ull << 60 ) | 7;
	b.shape = { Geometry::Sphere, { 8, 8, 8 } };
	b.positionCm = local;
	b.material = Material::Wood;
	b.densityKgM3 = substance( b.material ).densityKgM3;
	w.add( b );
	b.id++;
	b.positionCm.x += 130;
	b.material = Material::Iron;
	b.densityKgM3 = substance( b.material ).densityKgM3;
	w.add( b );
	timings( "Basin", w, still, 720 );
	float height = w.bodies()[0].positionCm.z, bed = w.bodies()[1].positionCm.z;
	printf( "Basin low-density centre %.4f cm, iron centre %.4f cm\n", height, bed );
	check( height > -65 && height < -49 && std::abs( bed + 249 ) < .25f,
		   "Density did not separate float from sink" );
}
} // namespace
int main() {
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	City city;
	districts( city );
	rooftops();
	arrivals( city );
	arrivals( city, 60.f );
	sheet( city );
	solids( city );
	fractureDelivery( city );
	basin( city );
	std::puts( "World integration passed" );
}
