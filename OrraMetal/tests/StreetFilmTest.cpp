#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/Shelter.hpp"
#include "Game/City/City.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <thread>
namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = street_film;
constexpr float peak = FOrraPrecipitation::LiquidKgM2S( 1.f );
constexpr double dt = double( StreetFilm::intervals ) / SimulationHz;
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
void near( double actual, double expected, double tolerance, const char* reason ) {
	if ( !( std::abs( actual - expected ) <= tolerance ) ) {
		std::fprintf( stderr, "%s actual %.12g, expected %.12g +/- %.3g\n", reason, actual, expected,
					  tolerance );
		throw std::runtime_error( reason );
	}
}
struct Site {
	using Matter = City::Matter;
	using Source = City::Source;
	City::Parcel parcel{};
	std::vector<City::Boundary> bounds;
	std::vector<City::Outlet> ports;
	static constexpr float shelterFloorCm = -80;
	float coverX = 1.e7f;
	// Match the two independent published coordinate frames. Physical
	// boundaries use the low corner. Mesh vertices and inlets can use
	// the opposite corner on each negative axis.
	void page( int x, int y ) {
		parcel.x = x;
		parcel.y = y;
		parcel.origin = V3{ float( x + ( x < 0 ) ) * City::block, float( y + ( y < 0 ) ) * City::block, 0 };
	}
	void add( V3 centre, V3 half, bool receiver, Matter material = Matter::Stone ) {
		City::Boundary b{};
		b.centre = centre;
		b.half = half;
		b.streetReceiver = receiver;
		b.matter = material;
		bounds.push_back( b );
	}
	void road( float x0, float x1, float y0, float y1 ) {
		add( V3{ ( x1 + x0 ) * .5f, ( y0 + y1 ) * .5f, -12.f }, V3{ ( x1 - x0 ) * .5f, ( y1 - y0 ) * .5f, 12 },
			 true );
	}
	void inlet( V3 centre, float radius = 2, Source source = Source::Drain ) {
		City::Outlet p{};
		p.centre = centre;
		p.radiusCm = radius;
		p.source = source;
		p.id = uint32_t( ports.size() + 1 );
		ports.push_back( p );
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const { return ports; }
	template <class Fn> void forEachBoundary( StaticTile tile, const Fn& fn ) const {
		const V2 corner{ parcel.x * City::block, parcel.y * City::block };
		const V2 centre = tile.lowCm() + 50.f - corner;
		for ( unsigned i = 0; i < bounds.size(); ++i )
			if ( simd_all( simd_abs( centre - bounds[i].centre.xy ) <= bounds[i].half.xy + 50.f ) )
				fn( parcel, i, bounds[i] );
	}
	template <class Flat, class Pitched> void forEachShelter( Flat fn, Pitched ) const {
		if ( coverX < 1.e6f )
			fn( V2{ coverX, -1.e6f }, V2{ 1.e6f, 1.e6f }, 170.f, 0.f );
	}
};
struct Bed {
	float uphill{}, porosity{}, permeability{};
	street::Profile operator()( V2 p ) const {
		street::Profile bed{};
		bed.heightCm = p.x * uphill;
		bed.grade = V2{ uphill, 0 };
		bed.porosity = porosity;
		bed.permeabilityMmH = permeability;
		return bed;
	}
};
weather::Exposure air( float rain = 0.f, float humidity = 1.f, V3 wind = {}, float temperature = 18.f ) {
	weather::Exposure q;
	q.rain = rain;
	q.relativeHumidity = humidity;
	q.windMps = wind;
	q.airC = temperature;
	return q;
}
template <class Terrain = Bed>
void load( StreetFilm& w, const Site& site, Terrain terrain = {}, float seed = 0, V3 origin = {} ) {
	Shelter shelter;
	shelter.load( site, origin );
	w.setDomain( site, shelter, origin, seed, terrain );
}
StreetFilm pool( const Site& site, Bed bed = {}, float seed = 0 ) {
	StreetFilm w;
	load( w, site, bed, seed );
	w.setWeather( air(), earth );
	return w;
}
void ticks( StreetFilm& w, int n ) {
	while ( n-- > 0 )
		w.step();
}
void advance( StreetFilm& w, int solves = 1 ) {
	ticks( w, solves * StreetFilm::intervals );
}
void closed( const StreetFilm& w ) {
	const auto b = w.balance();
	require( b.storedM3 >= 0 && b.mobileM3 >= 0 && b.mobileM3 <= b.storedM3 + 1.e-14, "negative storage" );
	near( b.errorM3(), 0, 2.e-12, "street ledger" );
}

void terrain() {
	Site site;
	site.road( -100, 100, -100, 100 );
	site.add( V3{ 150, 0, -12 }, V3{ 50, 100, 12 }, false ); // flush stone with no street tag
	site.add( V3{ 25, 25, -.15f }, V3{ 24, 24, .15f }, false, City::Matter::Water );
	site.add( V3{ -25, -25, -100 }, V3{ 24, 24, 10 }, false, City::Matter::Water );
	site.add( V3{ -75, -25, 10 }, V3{ 12, 12, 10 }, false );
	auto w = pool( site );
	require( !w.sample( V3{ 125, 25, 0 } ).valid && !w.sample( V3{ 25, 25, 0 } ).valid, "duplicate receiver" );
	require( !w.sample( V3{ -75, -25, 0 } ).valid && w.sample( V3{ -25, -25, 0 } ).valid,
			 "wall or lower water mask" );
	require( !w.sample( V3{ -25, -25, 8 } ).valid && !w.sample( V3{ -25, -25, -1024 } ).valid,
			 "street Z leaked" );
	require( !w.deposit( V3{ 25, 25, 0 }, 1.e-5 ) && !w.deposit( V3{ 4000, 0, 0 }, 1. ) &&
				 !w.deposit( V3{ -25, -25, 0 }, -1.e-4 ),
			 "invalid discharge accepted" );
	near( w.balance().exposedM2, 3.5, 0, "street projected area" );
	const auto revision = w.revision(), hash = w.digest();
	int jobs = 0;
	for ( int i = 0; i < 100; ++i )
		w.step( [&]( size_t, const auto& ) { ++jobs; } );
	require( !jobs && !w.needsStep() && revision == w.revision() && w.digest() == hash, "dry schedule" );
	load( w, site, Bed{}, 1.f );
	require( revision == w.revision() && w.digest() == hash, "repeat stream reseeded a dry road" );
	bool rejected = false;
	try {
		load( w, site, Bed{ 0, -.1f, 1 } );
	} catch ( const std::domain_error& ) {
		rejected = true;
	}
	require( rejected && w.digest() == hash, "invalid profile partially changed support" );
	closed( w );
}

void catchment() {
	Site site;
	site.road( -100, 100, -100, 100 );
	site.coverX = 25; // 2.5 m² exposed including the half-open column
	auto w = pool( site );
	w.setWeather( air( 1 ), earth );
	const auto revision = w.revision();
	ticks( w, StreetFilm::intervals - 1 );
	require( w.revision() == revision && !w.balance().incidentM3, "premature hydraulic update" );
	w.step();
	near( w.balance().exposedM2, 2.5, 0, "partial sky sampling" );
	near( w.balance().incidentM3, 2.5 * peak * dt / 1000., 1.e-12, "partial projected receipt" );
	require( w.sample( V3{ 75, 25, 0 } ).wetness == 0, "roof leaked" );
	near( w.sample( V3{ 25, 25, 0 } ).retainedMm, peak * dt * .5, 1.e-9, "stratum receipt" );
	ticks( w, 4 );
	site.coverX = -200;
	load( w, site );
	near( w.balance().incidentM3, 2.5 * peak * ( dt + 4. / SimulationHz ) / 1000., 1.e-12,
		  "new roof stole old rain" );
	const auto before = w.balance().incidentM3;
	advance( w, 5 );
	require( !w.needsStep(), "covered receiver kept scheduling" );
	near( w.balance().incidentM3, before, 0, "closed roof caught water" );
	site.coverX = 200;
	load( w, site );
	w.setWeather( air( 1 ), V3{ 3, 0, -4 } );
	advance( w );
	near( w.balance().incidentM3, before + 4. * peak * .8 * dt / 1000., 1.e-12, "gravity exposure projection" );
	for ( V3 gravity : { V3{}, -earth, V3{ 9, 0, 0 } } ) {
		w.setWeather( air( 1 ), gravity );
		advance( w );
		near( w.balance().incidentM3, before + 4. * peak * .8 * dt / 1000., 1.e-12,
			  "non-downward rain reached ground" );
	}
	closed( w );
}

void rheology() {
	constexpr double n = .016, slope = .005;
	for ( double h : { .0004, .011 } ) {
		const double viscous = gravitySI * h * h * h * slope / ( 3. * sf::viscosity );
		const double manning = std::pow( h, 5. / 3. ) * std::sqrt( slope ) / n;
		const double q = std::min( viscous, manning ), normal = q + gravitySI * h * slope * dt;
		const double next = sf::resist( float( normal ), float( h ), float( gravitySI * n * n ), float( dt ) );
		near( next, q, q * 8.e-7, "steady film equilibrium" );
		near( sf::resist( float( -normal ), float( h ), float( gravitySI * n * n ), float( dt ) ), -next,
			  1.e-10, "reversed drag" );
		require( h < .001 ? viscous < manning : viscous > manning, "drag regime changed" );
		std::printf( "Film h %.3f mm equilibrium %.9f m/s\n", 1000. * h, next / h );
	}
	near( sf::resist( 1, 0, 1, 1 ), 0, 0, "dry face transported a source" );
}

void coveredEntrance() {
	Site site;
	site.road( -100, 200, 0, 50 );
	site.coverX = 0;
	auto exposed = pool( site, Bed{ -.02f } );
	const V3 source{ -25, 25, 0 }, threshold{ 25, 25, 0 };
	auto control = exposed;
	require( !control.hasPavingFilm(), "dry paving requested wet reflections" );
	require( exposed.deposit( source, .0025 ), "doorstep mass receipt" );
	require( exposed.sample( threshold ).valid && !exposed.sample( threshold ).wetness, "premature wetting" );
	const double initial = exposed.balance().storedM3;
	advance( exposed, 8 );
	const auto under = exposed.sample( threshold );
	require( exposed.hasPavingFilm(), "covered runoff lost the optical signal" );
	require( under.depthCm > 0 && under.velocityMps.x > 0 && under.wetness > 0,
			 "runoff failed to enter covered street" );
	near( exposed.balance().storedM3, initial, 1.e-14, "shelter removed arriving flow" );
	near( exposed.balance().incidentM3, 0, 0, "runoff became atmospheric input" );
	advance( control, 8 );
	require( !control.sample( threshold ).wetness && !control.needsStep(),
			 "dry entrance moved without a source" );
	site.add( V3{ 0, 25, 40 }, V3{ 2, 25, 40 }, false );
	auto wall = pool( site, Bed{ -.02f } );
	require( wall.deposit( source, .0025 ), "wall deposit" );
	advance( wall, 15 );
	near( wall.sample( threshold ).wetness, 0, 0, "thin wall failed to stop lateral runoff" );
	Site raised;
	raised.road( -100, 200, 0, 50 );
	raised.coverX = 0;
	auto uphill = pool( raised, Bed{ .04f } );
	require( uphill.deposit( source, .0025 ), "uphill deposit" );
	advance( uphill, 8 );
	near( uphill.sample( threshold ).wetness, 0, 0, "unsubmerged uphill lip passed flow" );
	near( uphill.balance().storedM3, initial, 1.e-14, "gravity created water" );
	closed( exposed );
	closed( wall );
	closed( uphill );
	std::printf( "Covered entrance %.6f mm at %.6f m/s, sheltered rain %.9f L\n", 10. * under.depthCm,
				 under.velocityMps.x, 1000. * exposed.balance().incidentM3 );
}

void pondStorage() {
	Site site;
	site.road( -50, 100, 0, 50 );
	const auto trough = []( V2 p ) {
		auto bed = Bed{}( p );
		bed.heightCm = p.x > 0 && p.x < 50 ? -.6f : 0.f;
		return bed;
	};
	StreetFilm w;
	load( w, site, trough );
	w.setWeather( air(), earth );
	const V3 low{ 25, 25, 0 }, west{ -25, 25, 0 }, east{ 75, 25, 0 };
	require( w.deposit( low, .00125 ), "pond deposit" );
	advance( w, 2 );
	near( w.sample( west ).wetness + w.sample( east ).wetness, 0, 0, "pocket spilled below crest" );
	require( !w.needsStep(), "static pocket kept running" );
	require( w.deposit( low, .00125 ), "overtopping deposit" );
	advance( w, 7 );
	require( w.sample( east ).wetness > 0, "raised surface failed to overtop" );
	near( w.sample( east ).depthCm, w.sample( west ).depthCm, 1.e-8, "asymmetric escape from symmetric basin" );
	near( w.sample( east ).velocityMps.x, -w.sample( west ).velocityMps.x, 1.e-8, "asymmetric flow direction" );
	closed( w );
	StreetFilm rest;
	load( rest, site, trough );
	rest.setWeather( air(), earth );
	for ( V3 p : { low, west, east } ) {
		const double mobile = .002 - .01 * trough( p.xy ).heightCm;
		const double retained = .001 * rest.source().data.baseRetentionMm;
		require( rest.deposit( p, ( mobile + retained ) * sf::area ), "level fixture" );
	}
	advance( rest, 8 );
	for ( V3 p : { low, west, east } ) {
		near( rest.sample( p ).depthCm + trough( p.xy ).heightCm, .2, 2.e-7, "lake at rest lost common level" );
		near( simd_length( rest.sample( p ).velocityMps ), 0, 1.e-8, "level surface acquired flow" );
	}
	auto flooded = rest;
	require( flooded.deposit( low, 1. ), "overflow deposit" );
	require( flooded.balance().overflowM3 > .98 && flooded.sample( low ).depthCm <= 5, "unbounded overflow" );
	closed( flooded );
	closed( rest );
}

// The game bank and the engineering bench use different integrators.
// Drive the same signed pressure experiment through the public film API.
void headGradient() {
	double worstSpeed = 0., worstDrift = 0., areaError = 0.;
	double weakest = 1.e9, strongest = 0.;
	for ( int axis = 0; axis < 2; ++axis )
		for ( int sign : { -1, 1 } )
			for ( int mode = 0; mode < 4; ++mode ) {
				Site site;
				if ( axis )
					site.road( 0, 50, -800, 800 );
				else
					site.road( -800, 800, 0, 50 );
				const auto z = [=]( V2 p ) { return -float( sign ) * p[axis] / 1024.f; };
				const auto slope = [=]( V2 p ) {
					auto bed = Bed{}( p );
					if ( mode != 1 ) {
						bed.heightCm = z( p );
						bed.grade[axis] = -float( sign ) / 1024.f;
					}
					return bed;
				};
				StreetFilm w;
				load( w, site, slope );
				w.setWeather( air(), mode == 3 ? V3{} : earth );
				const auto point = [=]( int i ) {
					V3 p{ 25, 25, 0 };
					p[axis] = float( 50 * i - 775 );
					return p;
				};
				auto initial = [&]( V3 p ) {
					return .01 + ( mode == 1 ? .01 : mode == 2 ? -.01 : 0. ) * z( p.xy );
				};
				const auto retained = .001 * w.source().data.baseRetentionMm;
				for ( int i = 0; i < 32; ++i ) {
					auto p = point( i );
					require( w.deposit( p, ( initial( p ) + retained ) * sf::area ), "Missing slope receiver" );
				}
				const double amount = w.balance().storedM3;
				advance( w );
				const auto speed = w.sample( point( 15 ) ).velocityMps;
				if ( mode < 2 ) {
					require( sign * speed[axis] > 0 && std::abs( speed[1 - axis] ) < 1.e-8,
							 "Initial acceleration across wrong face" );
				}
				ticks( w, 8 * SimulationHz - StreetFilm::intervals );
				closed( w );
				double upper = 0., lower = 0.;
				for ( int i = 0; i < 32; ++i ) {
					auto p = point( i );
					auto result = w.sample( p );
					require( result.valid && std::isfinite( result.depthCm ),
							 "Missing receiver after eight seconds" );
					double depth = .01 * result.depthCm;
					if ( mode >= 2 ) {
						worstSpeed = std::max( worstSpeed, double( simd_length( result.velocityMps ) ) );
						worstDrift = std::max( worstDrift, std::abs( depth - initial( p ) ) );
					}
					int ordinal = sign > 0 ? i : 31 - i;
					if ( ordinal < 5 )
						upper += depth - initial( p );
					if ( ordinal >= 27 )
						lower += depth - initial( p );
				}
				areaError = std::max( areaError, std::abs( w.balance().storedM3 - amount ) );
				if ( mode < 2 ) {
					require( upper < 0 && lower > 0, "Runoff failed the end-to-end grade test" );
					weakest = std::min( weakest, std::min( -upper, lower ) / 5. );
					strongest = std::max( strongest, std::max( -upper, lower ) / 5. );
				}
			}
	std::printf( "Bank 16 m, 8s, signed axes, mean end changes %.8g to %.8g mm, speed control %.8g m/s, drift "
				 "%.8g m, mass residual %.8g m3\n",
				 1000. * weakest, 1000. * strongest, worstSpeed, worstDrift, areaError );
	require( weakest > .0001 && worstSpeed < 1.e-6 && worstDrift < 1.e-7 && areaError < 1.e-9,
			 "Pressure or storage drift over a sloping lane" );
}

void momentum() {
	Site site;
	site.road( -100, 150, 0, 50 );
	auto make = [&]( float impulse, V3 wind, V3 g ) {
		auto w = pool( site );
		w.setWeather( air( 0, 1, wind ), g );
		for ( float x : { -75.f, -25.f, 25.f, 75.f, 125.f } ) {
			require( w.deposit( V3{ x, 25, 0 }, .001, x == 25 ? V3{ impulse, 0, -1 } : V3{} ),
					 "tangent wetting" );
		}
		advance( w );
		closed( w );
		return w;
	};
	const V3 at{ 25, 25, 0 };
	auto left = make( -.04f, {}, {} ), right = make( .04f, {}, {} ), still = make( 0, {}, {} );
	require( right.sample( at ).velocityMps.x > 0 && left.sample( at ).velocityMps.x < 0,
			 "landing momentum omitted" );
	near( right.sample( at ).velocityMps.x, -left.sample( at ).velocityMps.x, 1.e-7,
		  "tangent impulse symmetry" );
	near( simd_length( still.sample( at ).velocityMps ), 0, 0, "downward impulse created horizontal flow" );
	auto gust = make( 0, V3{ 13, 0, 0 }, earth );
	require( gust.sample( at ).velocityMps.x > 0, "wind had no effect on surface flow" );
	site.coverX = -200;
	auto sheltered = make( 0, V3{ 13, 0, 0 }, earth );
	near( simd_length( sheltered.sample( at ).velocityMps ), 0, 0, "wind through roof" );
	const float before = simd_length( right.sample( at ).velocityMps );
	advance( right, 120 );
	require( simd_length( right.sample( at ).velocityMps ) < before, "moving water did not lose momentum" );
	closed( right );
}

void sinks() {
	Site site;
	site.road( 0, 50, 0, 50 );
	const V3 centre{ 25, 25, 0 };
	const auto fill = [&]( Bed bed, weather::Exposure climate ) {
		auto w = pool( site, bed );
		w.setWeather( climate, earth );
		require( w.deposit( centre, .00125 ), "sink water" );
		return w;
	};
	auto saturated = fill( {}, air() );
	auto cool = fill( {}, air( 0, .5f ) );
	auto warm = fill( {}, air( 0, .5f, {}, 29 ) );
	auto windy = fill( {}, air( 0, .5f, V3{ 5, 0, 0 } ) );
	auto permeable = fill( Bed{ 0, .5f, 36 }, air() );
	for ( auto* w : { &saturated, &cool, &warm, &windy, &permeable } ) {
		advance( *w, 15 );
		closed( *w );
	}
	near( saturated.balance().evaporatedM3, 0, 0, "saturated humidity evaporated liquid" );
	require( windy.balance().evaporatedM3 > warm.balance().evaporatedM3 &&
				 warm.balance().evaporatedM3 > cool.balance().evaporatedM3 && cool.balance().evaporatedM3 > 0,
			 "drying insensitive to humidity, wind or temperature" );
	near( permeable.balance().infiltratedM3, .25 * .036 / 3600, 3.e-13, "permeability conversion" );
	Site roof = site;
	roof.coverX = -100;
	auto dry = pool( roof, Bed{ 0, .4f, 3600 } );
	require( dry.deposit( centre, .0001 ), "porous deposit" );
	require( dry.hasPavingFilm(), "retained film lost the optical signal" );
	advance( dry, 9 );
	require( !dry.hasPavingFilm(), "infiltrated film still requested reflections" );
	require( !dry.needsStep() && !dry.sample( centre ).wetness, "exhausted receiver did not sleep" );
	near( dry.balance().infiltratedM3, .0001, 1.e-13, "infiltration overdraft" );
	closed( dry );
	site.inlet( centre, 2, Site::Source::Hearth );
	auto sealed = fill( {}, air() );
	advance( sealed );
	near( sealed.balance().drainedM3, 0, 0, "non-drain was a sink" );
	for ( float radius : { 2.f, .15f } ) {
		site.ports.clear();
		site.inlet( centre, radius );
		auto w = fill( {}, air() );
		advance( w );
		const auto& law = w.source().data;
		const double h = .005 - .001 * law.baseRetentionMm, r = radius * .01;
		const double weir = law.weirDischarge * 2. * std::numbers::pi * r * h;
		const double orifice = law.orificeDischarge * std::numbers::pi * r * r;
		const double expected = dt * std::sqrt( 2. * gravitySI * h ) * std::min( weir, orifice );
		near( w.balance().drainedM3, expected, expected * 8.e-7, "grate head law" );
		require( radius > 1 ? weir < orifice : weir > orifice, "inlet regime unchanged" );
		closed( w );
		std::printf( "Drain radius %.3f cm, %.9f L/s\n", radius, w.balance().drainedM3 * 1000. / dt );
	}
}

void signedPages() {
	// Same road in the nine neighbouring publications. (0,-1) contains
	// the original failed strike. Keep its height, impulse and volume.
	unsigned count = 0;
	for ( int x : { -1, 0, 1 } )
		for ( int y : { -1, 0, 1 } ) {
			Site site;
			site.page( x, y );
			const V3 origin{ x * City::block, ( y + 1 ) * City::block, 0 };
			site.road( 800, 1000, 4700, 4900 );
			site.add( { 975, 4875, 20 }, { 24, 24, 20 }, false );
			const V3 centre{ 825, -225, 0 };
			site.inlet( ( origin - site.parcel.origin ) + centre );
			StreetFilm w;
			load( w, site, Bed{}, 0, origin );
			w.setWeather( air(), earth );
			near( w.balance().exposedM2, 3.75, 0, "physical road and obstruction shifted" );
			const V3 hit{ 844.4099f, -215.8701f, -0.f };
			constexpr double volume = 84.e-9;
			const V3 impulse = V3{ -1.306991f, 3.756187f, -5.270762f } * float( volume * sf::density );
			require( w.sample( hit ).valid && w.deposit( hit, volume, impulse ),
					 "supported street strike declined on signed page" );
			near( w.balance().dripM3, volume, 0, "signed page repeated or lost parcel" );
			require( w.sample( centre ).wetness > 0, "signed street receipt invisible" );
			require( !w.deposit( { 975, -125, 0 }, volume ) && !w.deposit( { 775, -225, 0 }, volume ) &&
						 !w.deposit( { 825, -225, 80 }, volume ),
					 "off-road receipt accepted" );
			require( w.deposit( centre, .00075 ), "signed street inflow refused" );
			advance( w );
			require( w.balance().drainedM3 > 0, "render-frame inlet lost its physical cell" );
			closed( w );
			++count;
		}
	std::printf( "Street accepted %u signed page receipts with matching barriers and inlets\n", count );
}

void renderAndStream() {
	Site site;
	site.page( 193, -129 );
	const V3 origin{ 967500, -645000, 0 };
	site.road( 2100, 2900, -400, 400 );
	auto make = [&] {
		StreetFilm w;
		load( w, site, Bed{ 0, .3f, 0 }, 1.f, origin );
		w.setWeather( air(), earth );
		return w;
	};
	auto w = make();
	const auto initial = w.balance();
	near( initial.initialM3, 64. * w.source().data.initialSupplySeconds * peak / 1000., 3.e-12,
		  "wet entrance supply" );
	near( initial.incidentM3, 0, 0, "seed became rain" );
	require( w.deposit( V3{ -25, 25, 0 }, .0002, V3{ .02f, 0, 0 } ), "distant receiver" );
	advance( w, 2 );
	const auto before = w.balance();
	const auto revision = w.revision();
	const V3 p{ -13.75f, 30.125f, 0 };
	const auto sample = w.sample( p );
	const V3 offset{ -2500, 5000, -900 };
	std::vector<V4> words( StreetFilm::maxWords, V4{ 7, 7, 7, 7 } );
	require( w.pack( std::span<V4>( words ).first( words.size() - 1 ), offset ) == 0 && words[0].x == 7,
			 "short write" );
	require( w.pack( words, offset ) == StreetFilm::maxWords, "packed size" );
	const auto visible = sf::sample( words.data(), p + offset );
	require( visible.valid && visible.wetness > 0 &&
				 !sf::sample( words.data(), p + offset + V3{ 0, 0, 20 } ).valid,
			 "render-origin eligibility" );
	near( visible.depthCm, sample.depthCm, 3.e-7, "GPU depth decoding" );
	near( visible.retainedMm, sample.retainedMm, 2.e-7, "GPU retained layer" );
	near( simd_distance( visible.velocityMps, sample.velocityMps ), 0, 2.e-6, "GPU velocity decoding" );
	require( w.revision() == revision, "pack invalidated submission" );
	const auto copy = w;
	const V3 shift{ 2500, -2500, 0 };
	load( w, site, Bed{ 0, .3f, 0 }, 1.f, origin + shift );
	require( w.revision() != revision, "rebase reused old submission" );
	const auto moved = w.sample( p - shift );
	near( moved.depthCm, sample.depthCm, 2.e-7, "overlap changed stored film" );
	near( simd_distance( moved.velocityMps, sample.velocityMps ), 0, 2.e-6, "overlap changed flow" );
	near( w.balance().storedM3, before.storedM3, 1.e-13, "overlap seeded twice" );
	near( w.balance().initialM3, before.initialM3, 0, "overlap added weather" );
	load( w, site, Bed{ 0, .3f, 0 }, 0, origin + V3{ 5000, 0, 0 } );
	near( w.balance().storedM3, 0, 0, "evicted cells persisted in resident sum" );
	near( w.balance().departedM3, before.storedM3, 1.e-12, "streamed-out mass lost" );
	near( copy.balance().storedM3, before.storedM3, 0, "snapshot aliased stream state" );
	closed( copy );
	closed( w );
}

void batch() {
	Site site;
	site.road( -550, 550, -850, 850 );
	auto serial = pool( site, Bed{ -.003f, .3f, .14f }, 1.f );
	const auto weather = air( .83f, .78f, V3{ 1.2f, -.3f, 0 } );
	serial.setWeather( weather, earth );
	serial.deposit( V3{ 225, -225, 0 }, .0014, V3{ -.34f, .16f, 0 } );
	auto reversed = serial, parallel = serial;
	int batches = 0;
	for ( int k = 0; k < 4 * StreetFilm::intervals; ++k ) {
		serial.step();
		reversed.step( [&]( size_t n, const auto& fn ) {
			for ( size_t i = n; i > 0; --i )
				fn( i - 1 );
		} );
		parallel.step( [&]( size_t n, const auto& fn ) {
			++batches;
			std::thread odd( [&] {
				for ( size_t i = 1; i < n; i += 2 )
					fn( i );
			} );
			for ( size_t i = 0; i < n; i += 2 )
				fn( i );
			odd.join();
		} );
		require( serial.digest() == reversed.digest() && serial.digest() == parallel.digest(),
				 "schedule affected stream digest" );
	}
	require( batches == 8, "active solves did not join exactly twice" );
	std::vector<V4> a( StreetFilm::maxWords ), b( a.size() ), c( a.size() );
	serial.pack( a );
	reversed.pack( b );
	parallel.pack( c );
	const auto bytes = a.size() * sizeof( V4 );
	require( !std::memcmp( a.data(), b.data(), bytes ) && !std::memcmp( a.data(), c.data(), bytes ),
			 "worker order affected rendering" );
	closed( serial );
	closed( parallel );
	std::printf( "Street schedule %d joins, %zu reserved bytes, residual %.9g m3\n", batches, bytes,
				 serial.balance().errorM3() );
}

void contactShear() {
	Site site;
	site.road( -150, 200, -100, 100 );
	const V3 centre{ 25, 25, 0 };
	const sf::Shear hit{ centre, V3{ .8f, -.6f, 0 }, .012f, 5.f, .5f };
	auto dry = pool( site );
	const auto noOp = [&]( StreetFilm& w, sf::Shear event ) {
		const auto before = w.digest(), packed = w.revision();
		const auto r = w.shear( event );
		require( !simd_length_squared( r.filmNs ) && !simd_length_squared( r.bodyNs ) && !r.lossJ &&
					 before == w.digest() && packed == w.revision(),
				 "dry or invalid shear mutated field" );
	};
	noOp( dry, hit );
	const double hold = .001 * dry.source().data.baseRetentionMm;
	require( dry.deposit( centre, .8 * hold * sf::area ), "bound film fixture" );
	noOp( dry, hit );
	auto bath = pool( site );
	constexpr double depth = .001;
	for ( int y = -2; y < 2; ++y )
		for ( int x = -3; x < 4; ++x )
			require( bath.deposit( centre + V3{ 50.f * x, 50.f * y, 0 }, ( hold + depth ) * sf::area ),
					 "shear fixture" );
	advance( bath );
	require( !bath.needsStep(), "uniform water failed to retire" );
	auto drive = hit;
	drive.postContactMps = { 0, 0, -2.f };
	noOp( bath, drive );
	drive = hit;
	drive.normalNs = 0;
	noOp( bath, drive );
	drive = hit;
	drive.inverseKg = -1;
	noOp( bath, drive );
	drive = hit;
	drive.footprintM2 = 0;
	noOp( bath, drive );
	drive = hit;
	drive.seconds = std::numeric_limits<float>::quiet_NaN();
	noOp( bath, drive );
	drive = hit;
	drive.postContactMps.x = std::numeric_limits<float>::infinity();
	noOp( bath, drive );
	drive = hit;
	drive.localCm.z = 10;
	noOp( bath, drive );
	auto solid = bath;
	const double initial = solid.balance().storedM3;
	const auto before = solid.revision();
	const auto r = solid.shear( hit );
	require( solid.revision() > before && solid.needsStep() && solid.digest() != bath.digest(),
			 "accepted shear absent from revision or digest" );
	require( simd_all( r.bodyNs == -r.filmNs ) && r.filmNs.z == 0 && r.lossJ > 0 &&
				 simd_dot( r.bodyNs, hit.postContactMps ) < 0,
			 "unbalanced contact reaction" );
	near( r.pressurePa, double( hit.normalNs ) / hit.footprintM2 / hit.seconds, .01, "nominal pressure" );
	near( r.coupledKg, sf::density * depth * hit.footprintM2, 1.e-8, "contact patch mass" );
	const double cellMass = sf::density * depth * sf::area;
	const auto film = solid.sample( centre );
	near( simd_length( film.velocityMps * float( cellMass ) - r.filmNs.xy ), 0, 2.e-9,
		  "momentum not visible at 120 Hz" );
	const double kinetic = .5 / hit.inverseKg * simd_length_squared( hit.postContactMps );
	const V3 bodyAfter = hit.postContactMps + hit.inverseKg * r.bodyNs;
	const double final = .5 / hit.inverseKg * simd_length_squared( bodyAfter ) +
						 .5 * cellMass * simd_length_squared( film.velocityMps );
	near( r.lossJ, kinetic - final, 1.3e-7, "loss omitted mixing or counted contact work twice" );
	near( solid.balance().storedM3, initial, 0, "shear created water" );
	// Independent midpoint integration of h(t) under a constant loaded disk.
	constexpr int n = 2048;
	constexpr double mu = resources::FluidResponse::QuayWater.data.viscosityPaS;
	const double radius2 = hit.footprintM2 / std::numbers::pi;
	const double inverse = hit.inverseKg + 1. / r.coupledKg;
	const double support = r.pressurePa / ( double( r.pressurePa ) - sf::density * earth.z * depth );
	double relative = 1.;
	for ( int j = 0; j < n; ++j ) {
		const double forceTime = solid.source().data.squeezeLoadFraction * hit.normalNs * ( j + .5 ) / n;
		const double gap =
			1. / std::sqrt( 1. / ( depth * depth ) +
							4. * forceTime / ( 3. * std::numbers::pi * mu * radius2 * radius2 ) );
		relative *= std::exp( -inverse * support * mu * hit.footprintM2 * hit.seconds / ( n * gap ) );
	}
	near( simd_length( r.filmNs ), ( 1. - relative ) / inverse, 2.e-9, "integrated wet slip drag" );
	drive = hit;
	drive.postContactMps = { film.velocityMps.x, film.velocityMps.y, -3 };
	noOp( solid, drive );
	drive.localCm.x += 19;
	noOp( solid, drive );
	drive = hit;
	drive.postContactMps = {};
	auto moving = solid;
	const auto pushed = moving.shear( drive );
	require( simd_dot( pushed.bodyNs.xy, film.velocityMps ) > 0 && pushed.lossJ > 0,
			 "moving sheet could not push back" );
	require( simd_length( moving.sample( centre ).velocityMps ) < simd_length( film.velocityMps ),
			 "stopped body accelerated sheet" );
	auto mirrored = bath;
	drive = hit;
	drive.postContactMps = -hit.postContactMps;
	const auto opposite = mirrored.shear( drive );
	require( simd_all( opposite.bodyNs == -r.bodyNs ) && opposite.lossJ == r.lossJ, "slip reversal biased" );
	// Changing a physical material does not alter pressure, inventory
	// or the equal-and-opposite rule. An open contact keeps Couette
	// shear but gains no extra traction from squeezing.
	auto response = bath.source().data;
	response.squeezeLoadFraction = 0;
	auto uuid = bath.source().uuid;
	uuid.bytes[1] ^= 1;
	const sf::Profile vented{ uuid, response };
	StreetFilm open( &vented );
	load( open, site );
	open.setWeather( air(), earth );
	require( open.deposit( centre, ( hold + depth ) * sf::area ), "vented bath" );
	const auto vent = open.shear( hit );
	near( vent.pressurePa, r.pressurePa, 0, "venting changed nominal pressure" );
	near( vent.coupledKg, r.coupledKg, 0, "venting invented mass" );
	require( vent.bodyNs.x < 0 && vent.bodyNs.x > r.bodyNs.x && simd_all( vent.bodyNs == -vent.filmNs ),
			 "sealed response persisted on vented contact" );
	auto weak = bath;
	drive = hit;
	drive.normalNs *= .01f;
	const auto light = weak.shear( drive );
	require( light.bodyNs.x < 0 && light.bodyNs.x > r.bodyNs.x, "normal pressure insensitive" );
	auto small = bath;
	drive = hit;
	drive.normalNs *= .25f;
	drive.footprintM2 *= .25f;
	const auto narrow = small.shear( drive );
	near( narrow.pressurePa, r.pressurePa, 0, "pressure changed at fixed load per area" );
	near( narrow.coupledKg, .25 * r.coupledKg, 1.e-8, "area did not govern coupled mass" );
	require( narrow.bodyNs.x > r.bodyNs.x, "smaller footprint at fixed pressure increased coupling" );
	auto large = bath;
	drive = hit;
	drive.footprintM2 = 5.f;
	near( large.shear( drive ).coupledKg, cellMass, 1.e-7, "coupling exceeded available cell" );
	std::vector<V4> packed( StreetFilm::maxWords );
	solid.pack( packed );
	require( simd_all( sf::sample( packed.data(), centre ).velocityMps == film.velocityMps ),
			 "render missed pending impulse" );
	auto replay = solid;
	advance( solid );
	advance( replay );
	require( solid.digest() == replay.digest(), "shear replay depended on field address" );
	require(
		solid.sample( centre + V3{ 50, 0, 0 } ).depthCm > solid.sample( centre - V3{ 50, 0, 0 } ).depthCm &&
			solid.sample( centre - V3{ 0, 50, 0 } ).depthCm > solid.sample( centre + V3{ 0, 50, 0 } ).depthCm,
		"reaction missing from neighbouring flow" );
	require( !bath.needsStep() && bath.sample( centre ).velocityMps.x == 0, "control changed under copy" );
	closed( solid );
	std::printf( "Sheet pressure %.6g Pa, patch %.9g kg, impulse %.9g Ns, weak %.9g Ns, loss %.9g J\n",
				 r.pressurePa, r.coupledKg, simd_length( r.filmNs ), simd_length( light.filmNs ), r.lossJ );
}

void couplingBounds() {
	Site site;
	site.road( -400, 400, -300, 300 );
	const V3 centre{ 25, 25, 0 };
	auto w = pool( site );
	const sf::Shear hit{ centre, V3{ .3f, -.4f, 0 }, .01f, 8.f, .25f };
	const double hold = .001 * w.source().data.baseRetentionMm;
	double previous = 0;
	for ( double h : { 1.e-8, 1.e-7, 1.e-6, 1.e-5 } ) {
		auto thin = w;
		require( thin.deposit( centre, ( hold + h ) * sf::area ), "thickness fixture" );
		const float before = thin.sample( centre ).depthCm;
		const auto r = thin.shear( hit );
		const float impulse = simd_length( r.bodyNs );
		require( impulse > previous && impulse <= .500002f * r.coupledKg && r.lossJ >= 0 &&
					 r.lossJ <= .250002 * r.coupledKg,
				 "mass-limited slip overshot" );
		const V3 body = hit.postContactMps + hit.inverseKg * r.bodyNs;
		require( simd_dot( body - r.filmNs / r.coupledKg, hit.postContactMps ) > -1.e-6f,
				 "thin-film relative velocity reversed" );
		near( thin.sample( centre ).depthCm, before, 0, "squeeze traction removed water" );
		previous = impulse;
		closed( thin );
	}
	require( w.deposit( centre, ( hold + .0001 ) * sf::area ), "receiver fixture" );
	auto driven = hit;
	driven.inverseKg = 0;
	driven.postContactMps = { 100, 100, 0 };
	driven.normalNs = 1.e8f;
	driven.footprintM2 = .25f;
	const auto r = w.shear( driven );
	require( simd_all( r.bodyNs == -r.filmNs ) && r.lossJ > 0 && r.filmNs.x > 0, "bounded kinematic transfer" );
	near( w.sample( centre ).velocityMps.x, sf::dx * .25f * 15.f, 2.e-6, "missing velocity cap" );
	near( w.sample( centre ).velocityMps.x, w.sample( centre ).velocityMps.y, 0,
		  "speed limiter rotated momentum" );
	const auto same = w.digest();
	const auto refused = w.shear( driven );
	require( simd_length( refused.bodyNs ) < 1.e-8f && ( w.digest() == same || refused.lossJ >= 0 ),
			 "saturated transfer added energy" );
	auto overlap = w;
	load( overlap, site, Bed{}, 0, V3{ 100, -100, 0 } );
	const V3 away = centre - V3{ 100, -100, 0 };
	require( simd_all( overlap.sample( away ).velocityMps == w.sample( centre ).velocityMps ),
			 "rebase lost pending shear" );
	advance( w );
	advance( overlap );
	for ( int x = -1; x <= 1; ++x )
		for ( int y = -1; y <= 1; ++y ) {
			const V3 d{ 50.f * x, 50.f * y, 0 };
			const auto a = w.sample( centre + d ), b = overlap.sample( away + d );
			require( a.depthCm == b.depthCm && simd_all( a.velocityMps == b.velocityMps ),
					 "rebase re-applied shear" );
		}
	closed( w );
	closed( overlap );
	// Same control volume, two equal and opposite deliveries before
	// the hydraulic boundary. There is no stale second kick.
	auto a = pool( site ), b = a;
	const auto litres = ( hold + .005 ) * sf::area;
	require( a.deposit( centre, .5 * litres, V3{ .03f, -.01f, 0 } ) &&
				 a.deposit( centre, .5 * litres, V3{ -.03f, .01f, 0 } ) && b.deposit( centre, litres ),
			 "double-transfer fixture" );
	near( simd_length( a.sample( centre ).velocityMps ), 0, 1.e-7, "opposite deposit did not cancel" );
	advance( a );
	advance( b );
	require( a.digest() == b.digest(), "cancelled deliveries left hidden momentum" );
	Site edge;
	edge.road( -50, 50, 0, 50 );
	edge.coverX = 0;
	auto rain = pool( edge, Bed{ -.02f } );
	const double held = double( float( .001f * rain.source().data.baseRetentionMm ) );
	require( rain.deposit( V3{ -25, 25, 0 }, held * sf::area ), "retained edge fixture" );
	rain.setWeather( air( 1 ), earth );
	ticks( rain, 3 );
	rain.setWeather( air(), earth );
	ticks( rain, StreetFilm::intervals - 3 );
	require( rain.needsStep(), "last rainfall skipped first flowing step" );
	advance( rain, 2 );
	closed( rain );
}

void localWakes() {
	Site site;
	site.road( -250, 250, -3100, 3100 );
	const V3 centre{ 25, 25, 0 }, far{ 25, 2825, 0 };
	auto w = pool( site );
	for ( int j = -4; j <= 4; ++j )
		require( w.deposit( centre + V3{ 0, 700.f * j, 0 }, .00001 ), "stationary pool" );
	int joins = 0, rows = 0;
	const auto solve = [&]() {
		joins = rows = 0;
		for ( int t = 0; t < StreetFilm::intervals; ++t )
			w.step( [&]( size_t n, const auto& fn ) {
				++joins;
				rows += int( n );
				for ( size_t i = n; i > 0; --i )
					fn( i - 1 );
			} );
	};
	solve();
	const int initialRows = rows;
	// All nine 40-micrometre stores lie below retention. Only their
	// storage update requires a join, the flux pass has no support.
	require( joins == 1 && rows >= 18 && !w.needsStep(), "retained rows requested face work" );
	const auto held = w.sample( far );
	const auto parked = w.digest(), rev = w.revision();
	solve();
	require( joins == 0 && w.digest() == parked && w.revision() == rev, "parked pools scheduled work" );
	require( w.deposit( centre, .001, V3{ .01f, 0, 0 } ), "isolated wake source" );
	solve();
	const int localRows = rows;
	require( !rows && !joins && w.needsStep(), "isolated wetting scheduled distant ponds" );
	require( w.sample( centre ).velocityMps.x > 0 && w.sample( far ).retainedMm == held.retainedMm,
			 "isolated wake moved remote pond" );
	w.setWeather( air( 0, .25f ), earth );
	solve();
	// Drying revisits every held band. The few mobile rows stay local.
	require( joins == 1 && rows >= initialRows && w.sample( far ).retainedMm < held.retainedMm,
			 "changed humidity failed to revisit distant water" );
	closed( w );
	std::printf( "Street wake distributed %d scheduled band rows, isolated %d, changed humidity %d\n",
				 initialRows, localRows, rows );

	Site strip;
	strip.road( -100, 150, 0, 50 );
	auto pulse = pool( strip );
	for ( int j = -2; j <= 2; ++j )
		require( pulse.deposit( centre + V3{ 50.f * j, 0, 0 }, .001 ), "pulse bath" );
	advance( pulse );
	require( !pulse.needsStep(), "uniform bath still moving" );
	auto control = pulse;
	pulse.setWeather( air(), V3{ 2, 0, 0 } );
	ticks( pulse, StreetFilm::intervals / 2 );
	pulse.setWeather( air(), V3{ -2, 0, 0 } );
	ticks( pulse, StreetFilm::intervals / 2 );
	near( simd_length( pulse.sample( centre ).velocityMps ), 0, 0, "zero mean moved the bath" );
	require( pulse.needsStep(), "mixed interval lost final pressure" );
	advance( pulse );
	require( pulse.sample( centre ).velocityMps.x < 0 && !control.needsStep() &&
				 !simd_length( control.sample( centre ).velocityMps ),
			 "final pressure or unchanged control lost" );
	closed( pulse );
}

void signedAddress() {
	Site edge;
	edge.road( -50, 0, -50, 0 );
	auto w = pool( edge );
	const V3 inside{ -.0001f, -.0001f, 0 };
	const V3 outside{ 0, -.0001f, 0 };
	require( w.deposit( inside, .00045, V3{ .005f, 0, 0 } ), "negative seam receipt" );
	const auto s = w.sample( inside );
	require( s.valid && s.depthCm > 0 && s.velocityMps.x > 0, "receipt and query straddled signed edge" );
	require( !w.sample( outside ).valid && !w.deposit( outside, .00001 ), "zero landed in negative cell" );
	std::vector<V4> words( StreetFilm::maxWords );
	w.pack( words );
	require( sf::sample( words.data(), inside ).valid && !sf::sample( words.data(), outside ).valid,
			 "CPU and rendering address differed at signed seam" );
	const auto r = w.shear( { inside, V3{ .8f, 0, 0 }, .012f, 3.f, .5f } );
	require( r.bodyNs.x < 0 && !simd_length( w.shear( { outside, V3{ .8f, 0, 0 }, .012f, 3.f, .5f } ).bodyNs ),
			 "surface drag coupled across seam" );
	const V4 origin{ -3900, -3900, 0, 1 };
	require( sf::cellAddress( origin, V3{ -3900, -3900, 0 } ).x == 0 &&
				 sf::cellAddress( origin, V3{ 3900, 3900, 0 } ).x < 0 &&
				 sf::cellAddress( origin, V3{ 0, 0, 4 } ).x < 0,
			 "half-open bounds changed" );
	closed( w );
}

// A solid 4 cm wall fits between two valid centres on opposite sides
// of a signed tile edge. Tests at the centres alone cannot expose
// accidental cross-wall mixing in the support or the renderer.
void wallSampling() {
	const auto site = []( bool horizontal, bool barrier ) {
		Site s;
		s.road( -100, 100, -100, 100 );
		s.coverX = -100;
		if ( barrier )
			s.add( V3{ 0, 0, 50 }, horizontal ? V3{ 100, 2, 50 } : V3{ 2, 100, 50 }, false );
		return s;
	};
	std::vector<V4> gpu( StreetFilm::maxWords );
	const V3 offset{ 600, -100, 23 };
	for ( bool horizontal : { false, true } ) {
		const auto point = [&]( float crossCm, float alongCm ) -> V3 {
			return horizontal ? V3{ alongCm, crossCm, 0 } : V3{ crossCm, alongCm, 0 };
		};
		const auto barrier = site( horizontal, true );
		auto closedRoad = pool( barrier ), openRoad = pool( site( horizontal, false ) );
		const auto compare = [&]( const StreetFilm& w, V3 p ) {
			const auto cpu = w.sample( p ), shader = sf::sample( gpu.data(), p + offset );
			require( cpu.valid && shader.valid && cpu.wetness == shader.wetness &&
						 cpu.retainedMm == shader.retainedMm && cpu.depthCm == shader.depthCm &&
						 cpu.exposedFraction == shader.exposedFraction && cpu.exposedMm == shader.exposedMm &&
						 simd_all( cpu.velocityMps == shader.velocityMps ),
					 "wall address diverged in submission" );
		};
		require( closedRoad.pack( gpu, offset ) == StreetFilm::maxWords, "unattached wall pack" );
		const auto dry = closedRoad.sample( point( -3, -3 ) );
		require( dry.valid && dry.retainedMm == 0 && dry.wetness == 0 && dry.depthCm == 0,
				 "empty wall changed dry receipt" );
		compare( closedRoad, point( -3, -3 ) );
		const auto supply = [&]( StreetFilm& w ) {
			for ( float k : { -25.f, 25.f } ) {
				require( w.deposit( point( -25, k ), .000014 * sf::area ), "retained source" );
				require( w.deposit( point( 25, k ), .002 * sf::area ), "mobile source" );
			}
		};
		supply( closedRoad );
		supply( openRoad );
		const auto unchanged = closedRoad.digest();
		require( closedRoad.pack( gpu, offset ) == StreetFilm::maxWords, "wall pack" );
		const auto left = closedRoad.sample( point( -25, -25 ) ), right = closedRoad.sample( point( 25, -25 ) );
		require( left.wetness > 0 && left.wetness < 1 && right.depthCm > 0, "wall test supply" );
		near( closedRoad.sample( point( -3, -3 ) ).exposedMm, .014, 1.e-8, "wall exposed a neighbouring film" );
		near( openRoad.sample( point( -3, -3 ) ).exposedMm,
			  .56 * .014 + .44 * openRoad.source().data.baseRetentionMm, 1.e-8, "open retained exposure" );
		for ( float along : { -25.f, -3.f, 3.f, 25.f } ) {
			const V3 a = point( -3, along ), b = point( 3, along );
			const auto indoor = closedRoad.sample( a ), outside = closedRoad.sample( b );
			require( indoor.wetness == left.wetness && indoor.retainedMm == left.retainedMm &&
						 indoor.depthCm == left.depthCm && outside.depthCm == right.depthCm &&
						 outside.retainedMm == right.retainedMm,
					 "thin wall coupled both sides" );
			compare( closedRoad, a );
			compare( closedRoad, b );
			const auto openA = openRoad.sample( a ), openB = openRoad.sample( b );
			near( openA.retainedMm, .56 * left.retainedMm + .44 * right.retainedMm, 1.e-8,
				  "open scalar support changed" );
			// The retained store exists on both sides. Mobile water
			// stops on the right. The old .56 * right.depthCm expectation
			// removed water here without adding any on the left.
			near( openB.depthCm, right.depthCm, 1.e-8, "open front lost mobile volume" );
			near( openA.depthCm, 0, 0, "retained store acquired free water" );
		}
		require( closedRoad.digest() == unchanged, "wall lookup changed physical inventory" );
		const auto nearLeft = closedRoad.sample( point( -3, -3 ) ),
				   nearRight = closedRoad.sample( point( 3, -3 ) );
		std::printf( "Wall %c wet %.9g closed %.9g open, depth %.9g closed %.9g open cm\n",
					 horizontal ? 'Y' : 'X', nearLeft.wetness, openRoad.sample( point( -3, -3 ) ).wetness,
					 nearRight.depthCm, openRoad.sample( point( 3, -3 ) ).depthCm );
		for ( float side : { -45.f, 45.f } ) {
			const auto a = closedRoad.sample( point( side, 5 ) ), b = openRoad.sample( point( side, 5 ) );
			require( a.retainedMm == b.retainedMm && a.depthCm == b.depthCm && a.wetness == b.wetness,
					 "unrelated support changed" );
		}
		// A changed pressure field can still create a wet gradient along a
		// wall. Preserve tangent interpolation in both directions.
		require( closedRoad.deposit( point( -25, 25 ), .00004 * sf::area ), "wall gradient" );
		near( closedRoad.sample( point( -3, -3 ) ).retainedMm, .014 + .44 * .04, 1.e-8,
			  "wall suppressed tangent" );
		const V3 shift{ -1200, 1000, 0 };
		const auto before = closedRoad.sample( point( -3, -3 ) );
		load( closedRoad, barrier, Bed{}, 0, shift );
		const auto after = closedRoad.sample( point( -3, -3 ) - shift );
		require( after.valid && before.wetness == after.wetness && before.retainedMm == after.retainedMm,
				 "wall changed at rebase" );
		closed( closedRoad );
		closed( openRoad );
	}
}
void wallCorners() {
	// T-junctions. Closing either edge on the far side of a 2x2 stencil
	// must remove the diagonal's contribution even if the near edges
	// are both open. Rotate over all near corners and all face masks.
	std::vector<V4> words( StreetFilm::maxWords );
	words[0] = V4{ -3900, -3900, 0, 1 };
	const auto slot = [&]( int node ) -> V4& {
		return words[1 + 77 + ( node & 1 ) + sf::width() * ( 77 + ( node >> 1 ) )];
	};
	for ( unsigned mask = 0; mask < 4; ++mask ) {
		for ( float mm : { 0.f, 1.e-13f, .014f, .14f, .2f, 20.f, 100.f } ) {
			const float lane = sf::markFaces( mm, mask );
			const auto decoded = sf::retention( lane );
			require( std::isfinite( lane ) && ( lane == 0 || std::isnormal( lane ) ) && decoded.mm == mm &&
						 decoded.blocked == mask,
					 "barrier lane alias or loss" );
		}
	}
	int blocked = 0, open = 0;
	for ( int origin = 0; origin < 4; ++origin ) {
		const V3 q{ origin & 1 ? 5.f : -5.f, origin & 2 ? 5.f : -5.f, 0 };
		for ( unsigned faces = 0; faces < 16; ++faces ) {
			// Bottom x, left y, top x, right y. The other three
			// corners have identical liquid except for the diagonal.
			for ( int k = 0; k < 4; ++k ) {
				const unsigned e = ( k & 1 ) ? 0u : ( ( faces >> ( k & 2 ) ) & 1u );
				const unsigned n = ( k & 2 ) ? 0u : ( ( faces >> ( ( k & 1 ) * 2 ) ) & 2u );
				const bool diagonal = k == ( origin ^ 3 );
				slot( k ) = V4{ diagonal ? .8f : .1f, sf::markFaces( diagonal ? .2f : .025f, e | n ),
								float( k ), float( -k ) };
			}
			const auto sample = sf::sample( words.data(), q );
			require( sample.valid && sample.velocityMps.x == origin && sample.velocityMps.y == -origin,
					 "corner momentum ownership" );
			near( sample.depthCm, .1 + ( faces ? 0 : .16 * .7 ), 3.e-8, "blocked diagonal contributed depth" );
			near( sample.retainedMm, .025 + ( faces ? 0 : .16 * .175 ), 8.e-9,
				  "blocked diagonal contributed retention" );
			if ( faces )
				++blocked;
			else
				++open;
		}
	}
	std::printf( "Wall corners %d blocked, %d unchanged, %zu words\n", blocked, open, words.size() );
}

// The reciprocal bend contains v(1−v^5), degree six. Use NIST DLMF
// Table 3.5.1 on each half-cell. The five points integrate through
// degree nine. Non-polynomial weights cancel on mirrored positions.
namespace reconstruction {
constexpr float nodes[] = { .0469100770306680f, .23076534494715845f, .5f, .7692346550528415f,
							.9530899229693320f };
constexpr double weights[] = { .11846344252809454, .23931433524968323, .28444444444444444, .23931433524968323,
							   .11846344252809454 };
constexpr int order = int( std::size( nodes ) );
static_assert( order == std::size( weights ) && 2 * order - 1 >= 6 );
struct Area {
	double freeCm{}, heldMm{};
	void add( sf::Sample s, double weight ) {
		freeCm += weight * s.depthCm;
		heldMm += weight * s.retainedMm;
	}
	double mobileM3() const { return freeCm * .01 * sf::area; }
	double totalM3() const { return mobileM3() + heldMm * .001 * sf::area; }
	template <class Sample> void cell( const Sample& read, V3 centre ) {
		for ( float x : { -1.f, 1.f } )
			for ( float y : { -1.f, 1.f } )
				for ( int i = 0; i < order; ++i )
					for ( int j = 0; j < order; ++j ) {
						const auto p = centre + V3{ 25.f * x * nodes[i], 25.f * y * nodes[j], 0 };
						add( read( p ), .25 * weights[i] * weights[j] );
					}
	}
};
void stencil() {
	std::vector<V4> packed( StreetFilm::maxWords );
	packed[0] = V4{ -3900, -3900, 0, 1 };
	const auto read = [&]( V3 p ) { return sf::sample( packed.data(), p ); };
	const auto slot = [&]( int k ) -> V4& {
		return packed[1 + 77 + ( k & 1 ) + sf::width() * ( 77 + ( k >> 1 ) )];
	};
	// Absent support carrying stale data, a dry receiver, bound only,
	// mobile only and both. Sweep every placement and all four cuts.
	double maxDepth = 0., maxHold = 0., seam = 0.;
	unsigned tested = 0, touches = 0;
	for ( int pattern = 0; pattern < 625; ++pattern )
		for ( int walls = 0; walls < 16; ++walls ) {
			int code = pattern;
			Area expected, actual;
			bool valid[4], mobile[4], held[4];
			for ( int k = 0; k < 4; ++k ) {
				const int mode = code % 5;
				code /= 5;
				valid[k] = mode > 0;
				mobile[k] = mode >= 3;
				held[k] = mode == 2 || mode == 4;
				const unsigned ex = ( k & 1 ) ? 0u : ( ( walls >> ( k & 2 ) ) & 1u );
				const unsigned ey = ( k & 2 ) ? 0u : ( ( walls >> ( ( k & 1 ) * 2 ) ) & 2u );
				const float cm = mobile[k] ? .03125f * ( 1 + 2 * k * k ) : 0.f;
				const float mm = held[k] ? .015625f * ( 5 - k ) : 0.f;
				expected.freeCm += cm;
				expected.heldMm += mm;
				slot( k ) = V4{ valid[k] ? cm : -1.f, sf::markFaces( valid[k] ? mm : 7.f, ex | ey ),
								float( k + 1 ), -2.f };
			}
			for ( int k = 0; k < 4; ++k )
				for ( int i = 0; i < order; ++i )
					for ( int j = 0; j < order; ++j ) {
						const V3 p{ ( k & 1 ? 25.f : -25.f ) * ( 1.f - nodes[i] ),
									( k & 2 ? 25.f : -25.f ) * ( 1.f - nodes[j] ), 0 };
						const auto s = read( p );
						require( s.valid == valid[k] && ( s.depthCm > 0 ) == mobile[k] &&
									 ( s.retainedMm > 0 ) == held[k] && s.depthCm >= 0 &&
									 s.depthCm <= .593751f && s.retainedMm >= 0 && s.retainedMm <= .078126f,
								 "Quad used an absent, dry or invisible layer" );
						require( mobile[k] ? simd_all( s.velocityMps == slot( k ).zw )
										   : !simd_any( s.velocityMps != V2{} ),
								 "Quad moved momentum outside its owner" );
						actual.add( s, weights[i] * weights[j] );
					}
			maxDepth = std::max( maxDepth, std::abs( actual.freeCm - expected.freeCm ) );
			maxHold = std::max( maxHold, std::abs( actual.heldMm - expected.heldMm ) );
			for ( int edge = 0; edge < 4; ++edge ) {
				if ( walls & ( 1 << edge ) )
					continue;
				const bool y = edge & 1;
				const int l = edge < 2 ? 0 : ( y ? 1 : 2 );
				const int r = l + ( y ? 2 : 1 );
				for ( float along : { 3.125f, 12.5f, 21.875f } ) {
					const auto at = [&]( float across ) {
						const float tangent = edge < 2 ? -along : along;
						return read( y ? V3{ tangent, across, 0 } : V3{ across, tangent, 0 } );
					};
					const auto a = at( -1.f / 131072 ), b = at( 1.f / 131072 );
					const auto exact = at( -0.f ), positive = at( 0.f );
					require( exact.valid == valid[r] && positive.valid == exact.valid &&
								 exact.depthCm == positive.depthCm && exact.retainedMm == positive.retainedMm,
							 "Signed zero changed half-open ownership" );
					if ( mobile[l] && mobile[r] )
						seam = std::max( seam, std::abs( double( b.depthCm ) - a.depthCm ) );
					if ( held[l] && held[r] )
						seam = std::max( seam, std::abs( double( b.retainedMm ) - a.retainedMm ) );
					++touches;
				}
			}
			++tested;
		}
	near( maxDepth, 0., 3.e-7, "Area of reconstructed mobile layer" );
	near( maxHold, 0., 5.e-8, "Area of reconstructed pore layer" );
	near( seam, 0., 6.e-6, "Common phase jumped at open edge" );
	std::printf( "Film reconstruction %u quads %u open touches, worst area %.8g cm %.8g mm seam %.8g\n", tested,
				 touches, maxDepth, maxHold, seam );
}

void reservoirBorders() {
	constexpr int last = sf::width() - 1;
	const V3 off{ -2500, 700, 23 };
	std::vector<V4> words( StreetFilm::maxWords, V4{ -1, 0, 0, 0 } );
	words.front() = simd_make_float4( off - V3{ 3900, 3900, 0 }, 1 );
	const auto read = [&]( V3 p ) { return sf::sample( words.data(), p + off ); };
	const auto centre = []( int i, int j ) -> V3 { return V3{ -3875.f + 50.f * i, -3875.f + 50.f * j, 0 }; };
	Area expected{};
	for ( int x : { 0, last } )
		for ( int y : { 0, last } ) {
			const int sx = x ? -1 : 1, sy = y ? -1 : 1;
			for ( int j = 0; j < 3; ++j ) {
				const int i = x + ( j == 1 ? sx : 0 ), k = y + ( j == 2 ? sy : 0 );
				const float cm = .011f * ( 1 + 2 * j + ( x ? 3 : 0 ) + ( y ? 5 : 0 ) );
				const float mm = .07f * ( 1 + j );
				words[1 + i + sf::width() * k] = V4{ cm, mm, 0, 0 };
				expected.freeCm += cm;
				expected.heldMm += mm;
			}
		}
	Area actual{};
	for ( int x : { 0, 1, last - 1, last } )
		for ( int y : { 0, 1, last - 1, last } )
			actual.cell( read, centre( x, y ) );
	near( actual.freeCm, expected.freeCm, 1.e-6, "Outer address lost mobile inventory" );
	near( actual.heldMm, expected.heldMm, 1.e-6, "Outer address lost retained inventory" );
	for ( int axis : { 0, 1 } ) {
		auto edge = centre( 0, 0 );
		edge[axis] = -3900.f;
		require( read( edge ).valid, "Closed low boundary missing" );
		edge[axis] -= .01f;
		require( !read( edge ).valid, "Outside low boundary extrapolated" );
		edge[axis] = 3900.f;
		require( !read( edge ).valid, "High boundary wrapped into grid" );
		edge[axis] -= .01f;
		require( read( edge ).valid, "Interior high boundary missing" );
	}
	std::printf( "Film border area residual %.7g m3, %zu words\n", actual.totalM3() - expected.totalM3(),
				 words.size() );
}
struct FourPages {
	using Source = Site::Source;
	using Matter = Site::Matter;
	std::array<Site, 4> page{};
	std::array<City::Parcel, 4> addresses{};
	FourPages() {
		for ( int k = 0; k < 4; ++k ) {
			const int x = k & 1 ? 0 : -1, y = k & 2 ? 0 : -1;
			page[k].page( x, y );
			const float a = x ? City::block - 100.f : 0.f, b = y ? City::block - 100.f : 0.f;
			page[k].road( a, a + 100, b, b + 100 );
			addresses[k] = page[k].parcel;
		}
	}
	template <class Fn> void forEachBoundary( StaticTile tile, const Fn& fn ) const {
		for ( const auto& p : page )
			p.forEachBoundary( tile, fn );
	}
	std::span<const City::Parcel> parcels() const { return addresses; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const { return {}; }
};
void pages() {
	const FourPages pages;
	Site roof;
	roof.coverX = 0;
	StreetFilm w;
	const Bed bed{ .00025f, 0, 0 };
	const auto enter = [&]( V3 origin, float seed ) {
		Shelter canopy;
		canopy.load( roof, origin );
		w.setDomain( pages, canopy, origin, seed, bed );
	};
	const V3 west{ -25, -25, 0 };
	const auto checkArea = [&]( V3 simulation, V3 render ) {
		const auto h = w.digest();
		std::vector<V4> words( StreetFilm::maxWords );
		require( w.pack( words, simulation - render ) == words.size(), "Short four-page film" );
		const auto read = [&]( V3 p ) {
			const auto physics = w.sample( p - simulation ), view = sf::sample( words.data(), p - render );
			require( physics.valid && view.valid, "Dropped support across a page corner" );
			near( view.depthCm, physics.depthCm, 3.e-6, "Published depth lost signed address" );
			near( view.retainedMm, physics.retainedMm, 1.e-6, "Published retention lost signed address" );
			return view;
		};
		Area sum;
		for ( int x = -2; x < 2; ++x )
			for ( int y = -2; y < 2; ++y )
				sum.cell( read, V3{ x * 50.f + 25, y * 50.f + 25, 0 } );
		const auto ledger = w.balance();
		near( sum.mobileM3(), ledger.mobileM3, 2.e-9, "Mobile page integral" );
		near( sum.totalM3(), ledger.storedM3, 2.e-9, "Gross page integral" );
		require( h == w.digest(), "Reconstruction mutated a physical packet" );
		return sum;
	};
	enter( {}, 0 );
	const double hold = .001 * w.source().data.baseRetentionMm;
	// A thin occupied cell at the negative corner. Paving is present
	// across both seams, but there is no liquid on the other side.
	const double incoming = sf::area * ( hold + .00003125 );
	require( w.deposit( west, incoming ), "Single wet cell missing" );
	const auto single = checkArea( {}, {} );
	const auto b = w.balance();
	near( single.mobileM3(), b.mobileM3, 2.e-12, "Single cell lost optical volume" );
	near( single.totalM3(), b.storedM3, 4.e-12, "Single cell lost optical storage" );
	const auto sole = w.sample( west );
	for ( int axis : { 0, 1 } )
		for ( float side : { -1.f, 1.f } ) {
			const auto edge = west + ( axis ? V3{ 0, side * 25, 0 } : V3{ side * 25, 0, 0 } );
			const auto normal = axis ? V3{ 0, side / 32.f, 0 } : V3{ side / 32.f, 0, 0 };
			const auto inside = w.sample( edge - normal ), outside = w.sample( edge + normal );
			require( inside.depthCm == sole.depthCm && inside.retainedMm == sole.retainedMm && outside.valid &&
						 !outside.wetness && !outside.depthCm,
					 "Shore crossed into dry paving" );
		}
	const V3 shift{ 2500, -2500, 0 }, view{ -500, 1100, 20 };
	enter( shift, 0 );
	checkArea( shift, view );
	std::printf( "Film single negative cell %.9g mL of %.9g mobile, %.9g mL of %.9g total\n",
				 1.e6 * single.mobileM3(), 1.e6 * b.mobileM3, 1.e6 * single.totalM3(), 1.e6 * b.storedM3 );
	w = StreetFilm{};
	enter( {}, 1 );
	require( w.balance().exposedM2 == 2 && w.sample( west ).depthCm > 0 &&
				 !w.sample( V3{ .03125f, -25, 0 } ).wetness,
			 "Roof moved across page boundary" );
	require( w.deposit( V3{ 25, -25, 0 }, .00024 ) && w.deposit( V3{ 25, 25, 0 }, .00001 ),
			 "Under-cover deposit refused" );
	const auto before = checkArea( {}, {} );
	enter( shift, 1 );
	const auto after = checkArea( shift, view );
	near( after.totalM3(), before.totalM3(), 2.e-9, "Roof rebase changed optical mass" );
	near( w.balance().incidentM3, 0., 0., "Inspection added rain" );
	w = StreetFilm{};
	enter( {}, 0 );
	for ( int x = -2; x < 2; ++x )
		for ( int y = -2; y < 2; ++y ) {
			const V3 p{ x * 50.f + 25, y * 50.f + 25, 0 };
			require( w.deposit( p, sf::area * ( hold + .01 * ( .25 - bed( p.xy ).heightCm ) ) ),
					 "Level trial depth" );
		}
	double crest = 0.;
	for ( float x : { -70.f, -50.f, -25.f, -.03125f, 0.f, .03125f, 13.75f, 50.f, 75.f } )
		for ( float y : { -50.f, -.03125f, 0.f, .03125f, 50.f } ) {
			const V3 p{ x, y, 0 };
			const double surface = w.sample( p ).depthCm + bed( p.xy ).heightCm;
			crest = std::max( crest, std::abs( surface - .25 ) );
		}
	near( crest, 0., 8.e-8, "Fully wet support ceased reproducing affine head" );
	checkArea( {}, view );
	std::printf( "Film signed pages, roof residual %.7g m3, slope residual %.7g cm\n",
				 after.totalM3() - before.totalM3(), crest );
}
} // namespace reconstruction

// Pore reservation belongs to the solved cell and precedes sampling.
// The display must not create mobile water, impulse or a time source.
void retainedExposure() {
	std::array<V4, 1> absent{};
	StreetFilm empty;
	require( empty.pack( absent ) == 1 && !sf::sample( absent.data(), V3{} ).valid,
			 "empty page read a trailer" );
	const auto& resource = resources::StreetFlow::Setts;
	const V3 left{ -25, -25, 0 }, right{ 25, -25, 0 }, roof{ 75, -25, 0 };
	const V3 shift{ -100, 300, 0 }, view{ 1200, -1300, 170 };
	const reconstruction::FourPages pages;
	unsigned samples = 0;
	for ( const float base : { 0.f, resource.data.baseRetentionMm, .125f } ) {
		auto d = resource.data;
		d.baseRetentionMm = base;
		auto uuid = resource.uuid;
		uuid.bytes[0] ^= base == 0 ? 2 : ( base == .125f ? 4 : 0 );
		const sf::Profile resourceCase{ uuid, d };
		StreetFilm w( &resourceCase );
		constexpr float p = .35f;
		const auto bed = [&]( V2 position ) { return Bed{ 0, position.x < 0 ? p : 0.f, 0 }( position ); };
		const auto enter = [&]( V3 origin, float cover ) {
			Site roofSite;
			roofSite.coverX = cover;
			Shelter canopy;
			canopy.load( roofSite, origin );
			w.setDomain( pages, canopy, origin, 0, bed );
		};
		enter( {}, 0 );
		const float reserve = d.porousRetentionMm * p;
		const auto add = [&]( V3 at, double mm, V3 push = {} ) {
			require( w.deposit( at, mm * .001 * sf::area, push ), "missing exposure receipt" );
		};
		const auto bound = [&]( sf::Sample water, float expected ) {
			require( water.valid && water.exposedMm >= 0 && water.exposedMm <= water.retainedMm &&
						 water.exposedMm <= base && water.exposedFraction >= 0 && water.exposedFraction <= 1,
					 "exposure bounds" );
			near( water.exposedMm, expected, 5.e-8, "exposed storage" );
			near( water.exposedFraction, base > 0 ? expected / base : 0.f, 8.e-7, "exposed fraction" );
			++samples;
		};
		bound( w.sample( left ), 0 );
		add( left, reserve );
		add( right, base + .5f );
		const auto pores = w.sample( left ), moving = w.sample( right );
		require( pores.retainedMm > 0 && !pores.depthCm && !pores.exposedMm && moving.depthCm > 0 &&
					 simd_all( moving.velocityMps == V2{} ),
				 "pore threshold or stagnant layer" );
		bound( pores, 0 );
		bound( moving, base );
		bound( w.sample( V3{ -.125f, -25, 0 } ), 0 );
		if ( base > 0 ) {
			add( left, .5 * base );
			bound( w.sample( left ), .5f * base );
			bound( w.sample( V3{ 0, -25, 0 } ), .75f * base );
			require( !w.sample( V3{ -.125f, -25, 0 } ).depthCm, "retention became mobile" );
			require( simd_all( w.column( left ).velocityMps == V2{} ), "bound water carried momentum" );
		}
		add( V3{ -25, 25, 0 }, reserve + base + .5f, V3{ -.001f, .0002f, 0 } );
		require( w.sample( V3{ -25, 25, 0 } ).velocityMps.x < 0, "lost mobile direction" );
		const auto before = w.balance();
		std::vector<V4> page( StreetFilm::maxWords );
		const auto compare = [&]( V3 origin ) {
			const auto hash = w.digest(), revision = w.revision();
			require( w.pack( page, origin - view ) == page.size() && page.front().w < 0 &&
						 page.back().x == base,
					 "profile extension" );
			for ( float x : { -125.f, -75.f, -25.f, -.125f, -0.f, .125f, 25.f, 75.f } )
				for ( float y : { -75.f, -25.f, -.125f, 0.f, .125f, 25.f } ) {
					const V3 world{ x, y, 0 };
					const auto a = w.sample( world - origin ), b = sf::sample( page.data(), world - view );
					require( a.valid == b.valid && a.depthCm == b.depthCm && a.retainedMm == b.retainedMm &&
								 a.wetness == b.wetness && simd_all( a.velocityMps == b.velocityMps ) &&
								 a.exposedFraction == b.exposedFraction && a.exposedMm == b.exposedMm,
							 "signed exposure moved" );
					if ( !a.valid || !a.retainedMm )
						require( !a.exposedMm && !a.exposedFraction, "absent repainted" );
					else
						bound( a, a.exposedMm );
				}
			require( !w.sample( roof - origin ).wetness && !w.sample( roof - origin ).exposedFraction,
					 "dry receiver under roof acquired water" );
			require( hash == w.digest() && revision == w.revision(), "display mutated water" );
		};
		compare( {} );
		const auto original = w.sample( left );
		enter( shift, 25 );
		compare( shift );
		const auto now = w.sample( left - shift );
		require( original.exposedMm == now.exposedMm && original.exposedFraction == now.exposedFraction,
				 "changing roof aperture moved bound water" );
		near( w.balance().exposedM2, 2.5, 0, "changed aperture area" );
		near( w.balance().storedM3, before.storedM3, 1.e-15, "exposure changed physical inventory" );
		closed( w );
		// Old pages have no trailer. Treat every emitter as legacy when the
		// original saturation sign is present, even with stale secondary lanes.
		std::vector<V4> legacy( page.begin(), page.end() - 1 );
		legacy.front().w = -legacy.front().w;
		for ( V3 world : { left, right, V3{ -25, 25, 0 } } ) {
			const auto old = sf::sample( legacy.data(), world - view ), current = w.sample( world - shift );
			require( old.valid && old.depthCm == current.depthCm && old.retainedMm == current.retainedMm &&
						 old.wetness == current.wetness && simd_all( old.velocityMps == current.velocityMps ) &&
						 !old.exposedMm && !old.exposedFraction,
					 "legacy page changed" );
		}
		// Draining a moving column to the sill repurposes the two lanes.
		// Refilling without an impulse must not launch trapped water.
		const V3 tap = right - shift;
		const double available = w.column( tap ).depthM * sf::area;
		require( w.lift( tap, available, []( double, V2 ) { return true; } ), "sill lift" );
		bound( w.sample( tap ), base );
		require( !w.column( tap ).depthM && simd_all( w.column( tap ).velocityMps == V2{} ), "sill velocity" );
		add( tap, .125 );
		require( w.column( tap ).depthM > 0 && simd_all( w.column( tap ).velocityMps == V2{} ),
				 "reservoir became impulse" );
		closed( w );
		std::printf(
			"Film exposure base %.6f mm, pores %.6f mm, displayed %.7f mm, mobile %.7f cm, residual %.7g m3\n",
			base, reserve, now.exposedMm, moving.depthCm, w.balance().errorM3() );
	}
	std::printf( "Film exposed %u samples, %zu words, three profiles\n", samples, StreetFilm::maxWords );
}

// An edge donor may wake a face stored in a different 2 m band. Run
// both signs, both axes and every layout on either side of the origin.
void faceOwners() {
	unsigned trials = 0;
	double smallest = 1;
	for ( int axis : { 0, 1 } )
		for ( float face : { -100.f, 0.f, 100.f } )
			for ( float toward : { -1.f, 1.f } ) {
				Site strip;
				V3 source{ 25, 25, 0 };
				source[axis] = face - toward * 25.f;
				auto target = source;
				target[axis] = face + toward * 25.f;
				const auto lo = simd_min( source, target ) - 25.f;
				const auto hi = simd_max( source, target ) + 25.f;
				strip.road( lo.x, hi.x, lo.y, hi.y );
				auto live = pool( strip );
				const double held = .001f * live.source().data.baseRetentionMm;
				const double seed = ( held - 1.e-6 ) * sf::area;
				require( live.deposit( source, seed ) && live.deposit( target, seed ),
						 "Retained pair missing" );
				advance( live );
				require( !live.needsStep() && !live.column( source ).depthM && !live.column( target ).depthM,
						 "Retained pair failed to park" );
				const auto baseline = live.digest();
				advance( live );
				require( live.digest() == baseline, "Dry wake changed retained rows" );
				V3 impulse{};
				impulse[axis] = toward * .02f;
				require( live.deposit( source, .003 * sf::area, impulse ) && live.needsStep(),
						 "Deposit failed to wake a parked owner" );
				auto moved = live;
				const V3 shift{ -300, 600, 0 };
				load( moved, strip, Bed{}, 0, shift );
				advance( live );
				advance( moved );
				const auto out = live.column( target );
				require( out.depthM > 0 && out.velocityMps[axis] * toward > 0,
						 "A fresh mobile edge did not reach its neighbour" );
				smallest = std::min( smallest, out.depthM );
				for ( V3 p : { source, target } ) {
					const auto a = live.column( p ), b = moved.column( p - shift );
					require( a.valid && b.valid && a.depthM == b.depthM &&
								 simd_all( a.velocityMps == b.velocityMps ),
							 "Rebase lost an incoming face or pending impulse" );
					require( live.lift( p, a.depthM * sf::area, []( double, V2 ) { return true; } ),
							 "Failed to remove a live mobile layer" );
				}
				// Even a dry former owner must clear its old discharge.
				advance( live, 2 );
				near( live.balance().mobileM3, 0, 1.e-16, "Old discharge recreated a dry donor" );
				require( !live.needsStep(), "Empty face woke an adjacent band indefinitely" );
				require( live.deposit( target, .002 * sf::area, -impulse ), "Reverse arrival declined" );
				advance( live );
				require( live.column( source ).depthM > 0 &&
							 live.column( source ).velocityMps[axis] * toward < 0,
						 "Old direction survived withdrawal" );
				closed( live );
				closed( moved );
				++trials;
			}

	// Wetting from the sky crosses the sill in the storage pass. It can
	// become a donor on the next hydraulic interval, never an interval early.
	Site road;
	road.road( -300, 300, -1500, 1500 );
	auto w = pool( road );
	const double held = .001f * w.source().data.baseRetentionMm;
	for ( int j = -2; j <= 2; ++j )
		require( w.deposit( V3{ 25.f, 25.f + 600.f * j, 0 }, ( held - .1e-6 ) * sf::area ),
				 "No exposed receiver" );
	advance( w );
	require( !w.needsStep(), "Held control requested idle work" );
	const auto count = [&] {
		unsigned calls = 0;
		for ( int t = 0; t < StreetFilm::intervals; ++t )
			w.step( [&]( size_t n, const auto& fn ) {
				++calls;
				while ( n )
					fn( --n );
			} );
		return calls;
	};
	w.setWeather( air( 1 ), earth );
	require( count() == 1 && w.column( V3{ 25, 25, 0 } ).depthM > 0, "New rain requested premature flow" );
	w.setWeather( air(), earth );
	require( count() == 2, "Rain crossing the sill failed to arm all face owners" );
	closed( w );
	std::printf( "Film face owners %u cases, least received %.7g mm, joined after crossing the sill\n", trials,
				 smallest * 1.e3 );
}

void sharedProfile() {
	Site site;
	site.road( -300, 750, -500, 500 );
	Shelter shelter;
	shelter.load( site, {} );
	StreetFilm w;
	w.setDomain( site, shelter, {}, 1.f );
	w.setWeather( air( .6f ), earth );
	const auto wet = w.sample( V3{ 575, 425, 0 } );
	const auto bed = street::profile( V2{ 575, 425 } );
	const auto& law = w.source().data;
	const double input = law.initialSupplySeconds * double( peak );
	const double retained =
		std::min( input, double( law.baseRetentionMm + law.porousRetentionMm * bed.porosity ) );
	near( wet.retainedMm, retained, 1.e-7, "shared street porosity" );
	near( wet.exposedMm,
		  std::clamp( retained - law.porousRetentionMm * bed.porosity, 0., double( law.baseRetentionMm ) ),
		  1.e-7, "shared bed exposure" );
	near( wet.depthCm, ( input - retained ) * .1, 2.e-8, "shared street storage" );
	advance( w, 4 );
	closed( w );
	const auto hash = w.digest();
	auto d = law;
	d.initialSupplySeconds = 0;
	auto uuid = w.source().uuid;
	uuid.bytes[0] ^= 1;
	const sf::Profile alternate{ uuid, d };
	StreetFilm other( &alternate );
	other.setDomain( site, shelter, {}, 1.f );
	require( !other.balance().initialM3 && other.digest() != hash && &other.source() == &alternate,
			 "street instance detached from authored profile" );
	d.roughnessN = -1;
	const sf::Profile bad{ uuid, d };
	bool rejected = false;
	try {
		StreetFilm invalid( &bad );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	require( rejected && w.digest() == hash, "invalid resource accepted or modified previous state" );
	StreetFilm empty;
	V4 word{ 1, 1, 1, 1 };
	require( empty.pack( { &word, 1 } ) == 1 && !sf::sample( &word, {} ).valid,
			 "missing domain rendered invented film" );
}
} // namespace
int main() {
	int failures = 0;
	const auto check = [&]( const char* name, void ( *run )() ) {
		try {
			run();
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "StreetFilmTest %s: %s\n", name, e.what() );
			++failures;
		}
	};
	check( "terrain", terrain );
	check( "catchment", catchment );
	check( "rheology", rheology );
	check( "coveredEntrance", coveredEntrance );
	check( "storage", pondStorage );
	check( "momentum", momentum );
	check( "headGradient", headGradient );
	check( "sinks", sinks );
	check( "signedPages", signedPages );
	check( "renderAndStream", renderAndStream );
	check( "batch", batch );
	check( "sharedProfile", sharedProfile );
	check( "retainedExposure", retainedExposure );
	check( "contactShear", contactShear );
	check( "couplingBounds", couplingBounds );
	check( "localWakes", localWakes );
	check( "faceOwners", faceOwners );
	check( "signedAddress", signedAddress );
	check( "wallSampling", wallSampling );
	check( "wallCorners", wallCorners );
	check( "wetStencil", reconstruction::stencil );
	check( "reservoirBorders", reconstruction::reservoirBorders );
	check( "fourPages", reconstruction::pages );
	if ( failures )
		return 1;
	std::puts( "Street film tests passed" );
}
