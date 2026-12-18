#include "Game/Physics/RoofFlight.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Engine/Core/Jobs.hpp"
#include <cstdio>
#include <stdexcept>
#include <vector>
using namespace orra;
using namespace orra::physics;
namespace {
void require( bool test, const char* msg ) {
	if ( !test )
		throw std::runtime_error( msg );
}
struct Order {
	bool parallel = false;
	unsigned* jobs = nullptr;
	template <class Calculate> void operator()( size_t n, const Calculate& f ) const {
		if ( jobs )
			*jobs += unsigned( n );
		if ( parallel )
			require( jobs::parallelFor( n, 1, f ), "Cancelled roof test" );
		else
			for ( size_t i = n; i-- > 0; )
				f( i );
	}
};
struct Panel {
	float z = -1.e5f;
	float first( V3 a, V3 b, bool fromSky ) const {
		require( !fromSky, "Runnels must be able to leave a covered lip" );
		if ( a.z >= z && b.z < z )
			return ( a.z - z ) / ( a.z - b.z );
		return 1.f;
	}
};
struct Basin {
	struct Interface {
		V3 pointCm{}, currentMps{};
		uint64_t reach{};
		float fraction{};
	};
	float z = -1.e5f;
	double volumeM3 = 0;
	bool accept = true;
	Interface entry( V3 a, V3 b, float r ) const {
		if ( a.z - r >= z && b.z - r < z ) {
			float f = ( a.z - z - r ) / ( a.z - b.z );
			return { a + ( b - a ) * f - V3{ 0, 0, r }, {}, 7, f };
		}
		return {};
	}
	bool disturb( V3 point, V3, float r, double v ) {
		require( std::abs( point.z - z ) < .002f && r > 0 && v > 0, "Invalid water receipt" );
		if ( accept )
			volumeM3 += v;
		return accept;
	}
};
struct Sink {
	mutable double lower{}, streetM3{}, solidM3{};
	mutable V3 push{};
	bool paving = true, accepts = true;
	bool street( uint64_t id, V3 ) const { return id == 10 && paving; }
	bool film( V3, double v, V3 j ) const {
		if ( !accepts )
			return false;
		streetM3 += v;
		push += j;
		return true;
	}
	bool roof( V3 p, uint32_t from, double v ) const {
		require( from == 33, "Incoming lip lost" );
		if ( p.z < 40 || p.z > 50 )
			return false;
		lower += v;
		return true;
	}
	void solid( uint64_t, V3, V3 j, double v ) const {
		solidM3 += v;
		push += j;
	}
};
roof::Release emit( bool jet ) {
	roof::Release p{};
	p.source = 33;
	p.serial = 12;
	p.seed = 1152323;
	p.worldCm = { 0, 0, 100 };
	p.velocityMps = { 0, 0, -1 };
	p.ageS = 1. / SimulationHz;
	p.durationS = 1. / 15;
	p.aCm = { -20, 0, 100 };
	p.bCm = { 20, 0, 100 };
	p.along = .5f;
	p.strands = jet ? 3 : 1;
	p.runnel = jet;
	p.drops = jet ? 0 : 1;
	p.radiusCm = .16f;
	p.volumeM3 = jet ? 5.e-6 : ( 4.e-6 * std::numbers::pi / 3. ) * .16 * .16 * .16;
	return p;
}
roof::Ambient calm() {
	return { earth, {}, airDensityKgM3( 16, .75 ), {} };
}
Collider ground() {
	return { 10, { Geometry::Box, { 3000, 3000, 20 } }, { 0, 0, -20 } };
}
void sinks() {
	auto s = std::make_unique<RigidIndex>();
	auto box = ground();
	s->build( { &box, 1 } );
	for ( unsigned mode = 0; mode < 8; ++mode ) {
		roof::Flights batch;
		Basin b;
		Sink out;
		Panel roof;
		if ( mode == 1 || mode == 2 || mode == 3 || mode == 6 )
			b.z = mode == 2 ? 24 : 62;
		if ( mode == 1 || mode == 2 || mode == 4 )
			roof.z = 45;
		if ( mode == 5 )
			out.paving = false;
		if ( mode == 6 )
			b.accept = false;
		if ( mode == 7 )
			out.accepts = false;
		auto q = emit( true );
		require( batch.admit( q, {} ), "Valid strands denied" );
		require( batch.active().size() == 3, "Strands duplicated" );
		for ( int i = 0; i < 480 && !batch.active().empty(); ++i ) {
			batch.step( Order{}, calm(), *s, roof, b, out );
			require( std::abs( batch.account().errorM3() ) < 2.e-17, "Mass credit at transfer" );
		}
		const auto a = batch.account();
		require( batch.active().empty() && a.breaks == 3, "Jet never pinched or reached an interface" );
		require( a.sprayJ <= a.strikeJ && !a.limited, "Spray work budget" );
		const auto eq = [&]( double v ) { return std::abs( v - q.volumeM3 ) < 2.e-17; };
		switch ( mode ) {
			case 0:
				require( eq( out.streetM3 ) && a.sprays == 3 && a.street == 6 && out.push.z < 0,
						 "Mobile paving receipt and splash" );
				break;
			case 1:
			case 3:
				require( eq( b.volumeM3 ) && a.water == 3 && a.roof == 0, "Basin closer than deck and paving" );
				break;
			case 2:
			case 4:
				require( eq( out.lower ) && a.roof == 3 && a.water == 0, "Lower pitch not recharged" );
				break;
			case 5:
			case 7:
				require( eq( out.solidM3 ) && !a.sprays, "Non-receiving solid consumed twice" );
				break;
			case 6:
				require( eq( a.departedM3 ) && !b.volumeM3, "Declined basin release unaccounted" );
				break;
		}
	}
}
void phases() {
	auto s = std::make_unique<RigidIndex>();
	s->build( {} );
	Basin b;
	Sink out;
	Panel panel;
	unsigned jobs = 0;
	roof::Flights f;
	f.step( Order{ false, &jobs }, calm(), *s, panel, b, out );
	require( !jobs, "Dry scheduler advanced" );
	auto q = emit( false );
	q.ageS = .3 / SimulationHz;
	auto field = calm();
	field.gravityMps2 = {};
	field.windMps = q.velocityMps;
	for ( unsigned i = 0; i < 1029; ++i ) {
		++q.serial;
		q.seed = i;
		require( f.admit( q, {} ), "Drop refused" );
	}
	f.step( Order{ false, &jobs }, field, *s, panel, b, out );
	require( std::abs( f.active()[0].centreCm.z - 99.75f ) < .0001f && jobs > 1,
			 "Fractional release was replayed" );
	roof::Flights other = f;
	auto gust = calm();
	gust.windMps = { 7, -3, 0 };
	air_motion::Flow flow;
	flow.condition( gust.windMps, 1, true );
	for ( int i = 0; i < 24; ++i ) {
		flow.advance( 1. / SimulationHz );
		gust.eddy = flow.relative( {} );
		f.step( Order{}, gust, *s, panel, b, out );
		other.step( Order{ true }, gust, *s, panel, b, out );
		require( other.digest() == f.digest(), "Simultaneous results depend on dispatch order" );
	}
	require( f.active()[0].centreCm.x > 0 && f.active()[0].centreCm.y < 0, "No wind response" );
	auto r = f.active()[0];
	const V3 d = { -2500, 2500, 0 };
	other.shift( d );
	require( simd_length( ( other.active()[0].centreCm - d ) - r.centreCm ) < .0003f &&
				 simd_all( other.active()[0].trailCm == r.trailCm ),
			 "Shift changed path" );
	require( other.digest() != f.digest(), "Independent instance modified its source" );
	auto bad = q;
	bad.serial = 0;
	bool caught = false;
	try {
		f.admit( bad, {} );
	} catch ( const std::invalid_argument& ) {
		caught = true;
	}
	require( caught, "Missing identity accepted" );
}
void crowded() {
	roof::Flights full;
	auto q = emit( false );
	for ( unsigned i = 0; i < roof::Flights::capacity - 2; ++i ) {
		q.serial = i + 1;
		require( full.admit( q, {} ), "Capacity underestimated" );
	}
	auto r = emit( true );
	r.serial = roof::Flights::capacity;
	const auto old = full.account();
	require( !full.admit( r, {} ) && full.active().size() == roof::Flights::capacity - 2 &&
				 old.admittedM3 == full.account().admittedM3 && full.account().denied == 1,
			 "Partial admission charged a roof" );
	auto scene = std::make_unique<RigidIndex>();
	scene->build( {} );
	Basin b;
	b.z = 99.6f;
	Sink s;
	full.step( Order{ true }, calm(), *scene, Panel{}, b, s );
	require( full.active().empty() && std::abs( full.account().errorM3() ) < 1.e-14,
			 "Maximum load could not settle" );
	require( full.admit( r, {} ) && full.active().size() == 3, "Deferred source starved" );
	std::printf( "Roof tranche %u admitted, 1 denied atomically, remaining error %.12g m3\n",
				 full.account().peak, full.account().errorM3() );
}
} // namespace
int main() {
	sinks();
	phases();
	crowded();
	std::puts( "Runoff flight passed: capacity, pinching, spray budget, fractional birth, wind, parallel "
			   "order, rebase and 8 transfer charts" );
}
