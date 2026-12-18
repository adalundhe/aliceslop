#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/Shelter.hpp"
#include "Game/City/City.hpp"
#include "Engine/Core/Jobs.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <sys/resource.h>
#include <vector>

// Optional native load for engine work. Uses the resident City, support
// clips, weather column and StreetFilm. No GPU, actor or main-loop timing.
namespace {
using namespace orra;
using namespace orra::physics;
using Clock = std::chrono::steady_clock;
using Point = Clock::time_point;
using Phase = street_film::JoinPhase;
constexpr int stages = int( Phase::Merge );
constexpr auto components = std::array{ "setup", "pressure", "flux", "carriers", "exchange", "merge" };
static_assert( components.size() == stages );
double elapsed( Point a, Point b ) {
	return std::chrono::duration<double, std::milli>( b - a ).count();
}
struct Series {
	std::vector<double> ms;
	void add( double t ) { ms.push_back( t ); }
	void report( const char* name ) {
		if ( ms.empty() ) {
			printf( "%s calls=0\n", name );
			return;
		}
		std::sort( ms.begin(), ms.end() );
		double sum = 0.;
		for ( auto dt : ms )
			sum += dt;
		auto pct = [&]( size_t n ) { return ms[( n * ms.size() + 99 ) / 100 - 1]; };
		printf( "%s calls=%zu total_ms=%.6f median_ms=%.6f p95_ms=%.6f peak_ms=%.6f\n", name, ms.size(), sum,
				pct( 50 ), pct( 95 ), ms.back() );
	}
};
struct Timing {
	bool serial{};
	std::array<Series, stages> phases{};
	Series steps, join, publish, quiet;
	Point before, previous;
	unsigned state{};
	void observe( Phase f ) {
		const auto now = Clock::now();
		if ( unsigned( f ) != state )
			throw std::logic_error( "Unexpected street checkpoint" );
		if ( !state )
			before = now;
		else
			phases[state - 1].add( elapsed( previous, now ) );
		previous = now;
		if ( f == Phase::Merge ) {
			join.add( elapsed( before, now ) );
			state = 0;
		} else
			++state;
	}
	void report() {
		if ( state )
			throw std::logic_error( "Unfinished street join" );
		for ( int i = 0; i < stages; ++i )
			phases[i].report( components[i] );
		join.report( "solver" );
		steps.report( "joined_tick" );
		quiet.report( "other_tick" );
		publish.report( "copy" );
	}
};
struct Batch {
	Timing& log;
	void filmPhase( Phase p ) const { log.observe( p ); }
	template <class F> void operator()( size_t n, const F& job ) const {
		if ( log.serial ) {
			for ( size_t j = 0; j < n; ++j )
				job( j );
			return;
		}
		if ( !jobs::parallelFor( n, 1, job ) )
			throw std::runtime_error( "Incomplete street visit" );
	}
};
void require( bool ok, const char* what ) {
	if ( !ok )
		throw std::runtime_error( what );
}
int number( std::string_view s ) {
	int k{};
	auto r = std::from_chars( s.begin(), s.end(), k );
	require( r.ec == std::errc{} && r.ptr == s.end(), "Expected decimal integer" );
	return k;
}
uint64_t fold( uint64_t prior, uint64_t v ) {
	return std::rotl( prior ^ v, 13 ) * 0x9e3779b185ebca87ull;
}
struct Spec {
	int site = 9, order = 8, rainTicks = 240, steps = 360, climate = 104;
	bool serial{}, cold{}, forecast{};
	explicit Spec( int n, char** v ) {
		for ( int i = 1; i < n; i++ ) {
			std::string_view key = v[i];
			if ( key == "--serial" ) {
				serial = true;
				continue;
			}
			if ( key == "--forecast" ) {
				forecast = true;
				continue;
			}
			if ( key == "--dry-start" ) {
				cold = true;
				continue;
			}
			require( i + 1 < n, "Missing parameter" );
			int z = number( v[++i] );
			if ( key == "--site" )
				site = z;
			else if ( key == "--order" )
				order = z;
			else if ( key == "--rain-ticks" )
				rainTicks = z;
			else if ( key == "--ticks" )
				steps = z;
			else if ( key == "--climate" )
				climate = z;
			else
				throw std::invalid_argument( "Unknown street workload option" );
		}
		require( ( site == 9 || site == 0 ) && order >= 0 && order <= street_film::maximumSide() &&
					 !( order % 2 ) && rainTicks >= 0 && steps > 0 && steps <= SimulationHz * 120 &&
					 climate >= 0,
				 "Invalid film request" );
		require( !forecast || ( !cold && order > 0 ),
				 "Forecast needs a surveyed domain and its measured start" );
	}
};
void run( const Spec& s ) {
	auto location = s.site ? V3{ 10545, 2470, 0 } : V3{};
	auto origin = V3{ roundf( location.x / 2500 ) * 2500, roundf( location.y / 2500 ) * 2500, 0 };
	auto start = Clock::now();
	City city;
	city.stream( location );
	city.startWeather( s.climate );
	Shelter cover;
	cover.load( city, origin );
	auto ready = Clock::now();
	StreetFilm film( &resources::StreetFlow::Setts, liquids::Placement{ resources::LiquidFill::Temperate } );
	Timing timing{};
	timing.serial = s.serial;
	Batch batch{ timing };
	const auto prior = s.cold || s.forecast ? 0.f : city.climate( location, false ).wetness;
	const V3 g{ 0, 0, -9.80665f };
	if ( s.forecast )
		film.setForecastDomain( city, cover, origin, g, batch, s.order );
	else if ( s.order )
		film.setPavedDomain( city, cover, origin, prior, batch, s.order );
	else
		film.setDomain( city, cover, origin, prior, []( V2 v ) { return street::profile( v ); }, batch );
	auto settled = Clock::now();
	auto initial = film.balance();
	std::vector<V4> data( film.words() );
	field::Column column;
	if ( s.forecast ) {
		const auto& h = film.antecedent();
		printf( "forecast=1 rain_L=%.12g bypass_L=%.12g vapor_L=%.12g excess_L=%.12g initial_L=%.12g "
				"representative_free_L=%.12g residual_m3=%.12g\n",
				1.e3 * h.rainM3, 1.e3 * h.bypassM3, 1.e3 * h.vaporM3, 1.e3 * h.excessM3, 1.e3 * h.initialM3,
				1.e3 * initial.mobileM3, h.errorM3() );
		require( std::abs( h.errorM3() ) < 1.e-8, "Unbalanced initial weather input" );
	}
	printf( "site=%d order=%d climate=%d rain_ticks=%d ticks=%d serial=%d initialWet=%.7g stream_ms=%.5f "
			"cold_ms=%.5f packet_bytes=%zu exposed_m2=%.9g start_L=%.9g\n",
			s.site, s.order, s.climate, std::min( s.rainTicks, s.steps ), s.steps, int( s.serial ), prior,
			elapsed( start, ready ), elapsed( ready, settled ), data.size() * sizeof( V4 ), initial.exposedM2,
			initial.storedM3 * 1.e3 );
	uint64_t record = 0, series = 0;
	unsigned copies = 0;
	for ( int i = 0; i < s.steps; i++ ) {
		const auto cl = city.climate( location, false );
		const bool wet = i < s.rainTicks;
		weather::Exposure e;
		e.airC = cl.airC;
		e.relativeHumidity = cl.relativeHumidity;
		e.windMps = cl.windMps;
		e.rain = wet ? cl.liquid() : 0;
		column.condition( { e.windMps, g, wet ? cl.rain : 0.f, wet ? cl.sleet : 0.f, wet ? cl.snow : 0.f,
							e.airC, e.relativeHumidity, cl.storm } );
		column.integrate( 1. / SimulationHz );
		const size_t last = timing.join.ms.size();
		auto mark = Clock::now();
		film.setWeather( e, g, {}, {}, &column );
		if ( film.needsStep() )
			film.step( batch );
		auto end = Clock::now();
		( last == timing.join.ms.size() ? timing.quiet : timing.steps ).add( elapsed( mark, end ) );
		// Publish once at the display cadence. A separate read of every
		// word on each complete join is excluded from measurement.
		if ( ( i + 1 ) % 2 == 0 || i + 1 == s.steps ) {
			data.resize( film.words() );
			auto a = Clock::now();
			const auto count = film.pack( data );
			timing.publish.add( elapsed( a, Clock::now() ) );
			require( count == data.size(), "Short film upload" );
			copies++;
			if ( last != timing.join.ms.size() || i + 1 == s.steps ) {
				for ( auto v : data ) {
					auto bits = std::bit_cast<std::array<uint64_t, 2>>( v );
					record = fold( fold( record, bits[0] ), bits[1] );
				}
				series = fold( series, film.digest() );
			}
		}
		city.weatherFor( 1. / SimulationHz );
	}
	auto b = film.balance();
	auto z = film.transport();
	auto err = film.inventory().residual();
	auto energy = z.rainEnergy - z.crestEnergy - z.bubbleEnergy - z.swallowed;
	printf( "record=%016llx state=%016llx copies=%u joins=%zu rain_L=%.12g held_L=%.12g free_L=%.12g "
			"drained_L=%.12g vapor_L=%.12g through_L=%.12g\n",
			(unsigned long long)record, (unsigned long long)series, copies, timing.join.ms.size(),
			b.incidentM3 * 1000., ( b.storedM3 - b.mobileM3 ) * 1000., b.mobileM3 * 1000., b.drainedM3 * 1000.,
			b.evaporatedM3 * 1000., b.infiltratedM3 * 1000. );
	printf( "impact_J=%.10g radial_J=%.10g air_m3=%.10g detached_kg=%.10g residuals m3=%.6g kg=%.6g "
			"salt_kg=%.6g enthalpy_J=%.6g sediment_kg=%.6g gas_m3=%.6g impact_J=%.6g\n",
			z.rainEnergy, z.crestEnergy, z.gasLeft, z.detached, b.errorM3(), err.massKg, err.saltKg,
			err.enthalpyJ, z.errKg(), z.errM3(), energy );
	const auto& outlet = film.drainageBalance();
	printf( "pore_L=%.12g coating_L=%.12g slot_L=%.12g overland_L=%.12g returning_L=%.12g airborne_L=%.12g\n",
			1000. * b.poreM3, 1000. * b.surfaceCoatM3(), 1000. * outlet.throughM3, 1000. * outlet.overlandM3(),
			1000. * outlet.toRoadM3, 1000. * outlet.airborneM3 );
	require( b.poreM3 >= 0 && b.surfaceCoatM3() >= -1.e-9 && outlet.overlandM3() >= -1.e-9,
			 "overlapping surface charges" );
	timing.report();
	rusage u{};
	if ( !getrusage( RUSAGE_SELF, &u ) )
		printf( "maxrss_bytes=%ld\n", u.ru_maxrss );
	require( std::abs( b.errorM3() ) < 1.e-8 && std::abs( err.massKg ) < 1.e-6 &&
				 std::abs( err.saltKg ) < 1.e-8 && std::abs( err.enthalpyJ ) < .01 &&
				 std::abs( z.errKg() ) < 1.e-8 && std::abs( z.errM3() ) < 1.e-9 && std::abs( energy ) < 2.e-7,
			 "Unbalanced street workload" );
	if ( s.cold && !s.rainTicks )
		require( !b.storedM3 && !b.incidentM3 && !z.rainEnergy, "Dry shelter created a mobile layer" );
}
} // namespace
int main( int argc, char** argv ) {
	try {
		run( Spec( argc, argv ) );
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "StreetWorkload failed: %s\n", e.what() );
		return 2;
	}
}
