#include "Game/Physics/Exposures.hpp"
#include "Resources/Generated/Matter.hpp"
#include <cstdio>
#include <source_location>

using namespace orra;
using namespace orra::physics;
namespace {
using End = impact::Departure::End;
constexpr float dt = SimulationTick;
constexpr float open = fall::sample.sampleSeconds;
void check( bool b, std::source_location where = std::source_location::current() ) {
	if ( !b )
		throw std::runtime_error( "Exposure interval at line " + std::to_string( where.line() ) );
}
field::Observer eye( V3 shift = {} ) {
	M4 camera{};
	camera.columns[0] = V4{ 1, 0, 0, 0 };
	camera.columns[1] = V4{ 0, 2, 0, 0 };
	camera.columns[2] = V4{ 0, 0, 0, 1 };
	camera.columns[3] = V4{ 0, 0, 2, 0 } + simd_mul( camera, simd_make_float4( shift, 0.f ) );
	return { shift, -shift, camera, false };
}
impact::Carrier lamp( uint64_t id = 1 ) {
	return { id,
			 83,
			 { 0, 0, 380 },
			 { 9.5f, 0, 0 },
			 18.f,
			 1.f,
			 resources::Matter::all[0].uuid,
			 { .68f, .4f, 1.70f },
			 324.f * std::numbers::pi_v<float>,
			 .4f };
}
template <class Test> void fails( Test f ) {
	try {
		f();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::runtime_error( "Accepted invalid exit" );
}
void controls() {
	field::Exposures samples;
	field::CarrierHistory history;
	std::array<FieldBatch, 4> result;
	std::array<impact::Carrier, 1> current = { lamp() };
	std::array<impact::Departure, 2> ends = {
		{ { lamp( 2 ), .5f, End::Expired }, { lamp( 3 ), .8f, End::Cover } } };
	samples.set( current, ends );
	check( samples.count() == 2 );
	check( samples.exposedAreaCm2( 0 ) == current[0].areaCm2 );
	fails( [&] { (void)samples.exposedAreaCm2( 3 ); } );
	check( samples.write( history, eye(), result ) == 3 );
	check( history.row( 83, 3 ) == 2 && samples.departure( 0 ) == nullptr );
	auto bad = ends;
	bad[1].fraction = 0;
	fails( [&] { samples.set( current, bad ); } );
	bad[1].fraction = 1.1f;
	fails( [&] { samples.set( current, bad ); } );
	bad[1].fraction = NAN;
	fails( [&] { samples.set( current, bad ); } );
	bad = ends;
	bad[1].carrier.id = 1;
	fails( [&] { samples.set( current, bad ); } );
	bad[1].carrier.id = 2;
	fails( [&] { samples.set( current, bad ); } );
	bad = ends;
	bad[0].end = End( 255 );
	fails( [&] { samples.set( current, bad ); } );
	check( samples.count() == 2 && samples.lights()[2].id == 3 );
	std::array<impact::Carrier, 128> full;
	for ( unsigned i = 0; i < full.size(); i++ )
		full[i] = lamp( i + 5 );
	fails( [&] { samples.set( full, ends ); } );
	samples.clear();
	check( samples.write( history, eye(), result ) == 0 );
	check( history.count() == 0 );
	const auto t = impact::Departure{ lamp(), 0.f, End::Contact };
	samples.set( {}, std::span( &t, 1 ) );
	check( !samples.write( history, eye(), result ) );
	auto newborn = lamp( 9 );
	newborn.trajectoryAgeSeconds = .0003f;
	const auto shortPath = impact::Departure{ newborn, .95f, End::Expired };
	samples.set( {}, std::span( &shortPath, 1 ) );
	check( samples.write( history, eye(), result ) == 1 );
	check( result[0].volume == 4u && std::abs( result[0].grain.w - .0003f ) < 1e-7f );
	check( std::abs( result[0].grain.y * result[0].lanes * open / newborn.areaCm2 - .0003f ) < 1e-7f );
}
void grid() {
	field::Exposures f;
	field::CarrierHistory history;
	std::array<FieldBatch, 2> packets{};
	float biggest = 0, excess = 0;
	unsigned trials = 0;
	for ( unsigned end = 0; end < 3; ++end )
		for ( unsigned mode = 0; mode < 4; ++mode )
			for ( unsigned steps : { 1u, 2u, 5u, 18u } ) {
				for ( unsigned j = 1; j <= 257; ++j ) {
					++trials;
					const float t = j == 257 ? .928401f : j / 256.f;
					const auto a = lamp( trials );
					auto b = a;
					const float elapsed = ( steps - 1 + t ) * dt;
					b.ageSeconds += elapsed;
					b.trajectoryAgeSeconds += elapsed;
					b.worldCm += a.velocityMps * ( 100.f * elapsed );
					auto initial = eye();
					auto next = eye( mode & 1 ? V3{ 2500, -2500, 0 } : V3{} );
					next.cut = mode & 2;
					f.set( std::span( &a, 1 ), {} );
					check( f.write( history, initial, packets ) == 1 );
					const auto start = packets[0];
					const auto departing = impact::Departure{ b, t, End( end ) };
					f.set( {}, std::span( &departing, 1 ) );
					check( f.write( history, next, packets ) == 1 );
					const auto& row = packets[0];
					check( f.departure( 0 )->end == End( end ) );
					check( start.seed == row.seed && row.centre.w == start.centre.w &&
						   row.grain.x == start.grain.x );
					const auto delay = ( 1.f - t ) * dt;
					const auto ideal = open - delay;
					float width = 0.f;
					check( simd_distance( row.centre.xyz + next.originCm, b.worldCm ) < .0003f );
					if ( !next.cut ) {
						check( row.volume == 5u && row.prior.w > 0 );
						check( simd_distance( row.sweep.xyz, b.worldCm ) < .0001f );
						check( std::abs( row.grain.w - delay / ( steps * dt ) ) < 1.e-5f );
						width = row.sweep.w * elapsed;
					} else {
						check( row.volume == 4u && row.sweep.w == 0 && row.prior.w < 0 );
						width = row.grain.w;
					}
					biggest = std::max( biggest, std::abs( width - ideal ) * 950.f );
					excess = std::max( excess, std::abs( row.grain.y * row.lanes / b.areaCm2 - ideal / open ) );
					check( std::abs( f.exposedAreaCm2( 0 ) / b.areaCm2 - ideal / open ) < .000001f );
					check( biggest < .0002f && excess < .000001f );
					f.set( {}, {} );
					check( f.lights().empty() && f.write( history, next, packets ) == 0 );
				}
			}
	printf( "Last exposure %u ending, age, camera, lag and origin cases, max trajectory %.9g cm, projected "
			"fraction %.9g\n",
			trials, biggest, excess );
}
} // namespace
int main() {
	controls();
	grid();
	printf( "ExposureEnd passed\n" );
}
