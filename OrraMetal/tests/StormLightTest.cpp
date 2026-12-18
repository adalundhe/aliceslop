#include "Game/Lighting/Response.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace orra;
using namespace orra::lighting;

namespace {
void expect( bool b ) {
	assert( b );
}
void checkShape( const StrikeLight& strike ) {
	expect( simd_equal( strike.branch[0].node[0].xyz, V3{} ) );
	expect( simd_equal( strike.branch[7].node[8].xyz, V3{ 0, 0, strike.source.w } ) );
	for ( unsigned i = 0; i < 12; ++i ) {
		const auto& b = strike.branch[i];
		for ( unsigned j = 0; j <= 8; ++j ) {
			auto p = b.node[j];
			expect( std::isfinite( simd_reduce_add( p ) ) );
			expect( p.w >= 0.f && p.w <= 1.f );
			expect( simd_length( p.xyz - b.sphere.xyz ) <= b.sphere.w + .02f );
			expect( p.z >= 0.f && p.z <= strike.source.w );
			if ( j )
				expect( i < 8 ? p.z > b.node[j - 1].z : p.w < b.node[j - 1].w );
		}
		if ( i > 0 && i < 8 )
			expect( simd_equal( b.node[0], strike.branch[i - 1].node[8] ) );
		if ( i >= 8 ) {
			bool attached = false;
			for ( unsigned k = 0; k < 8; ++k )
				for ( auto p : strike.branch[k].node )
					attached |= simd_equal( p.xyz, b.node[0].xyz );
			expect( attached && b.node[8].w == 0.f );
		}
	}
}
void test() {
	Registry world;
	auto camera = world.create(), subject = world.create();
	attachLight( world, camera, subject );
	auto exterior = weather::Sky::at( 0 ).outside( {} );
	auto sample = [&]() {
		return resolveLight( world, camera, subject, { 1.f }, { { 0, 0, 0 } }, { exterior, {} } );
	};
	auto clear = sample();
	expect( clear && clear.value().sensor.changes == 1 );
	Channel span;
	StrikeLight idle{};
	constexpr float base = weather::Sky::cloudBaseCm;
	expect( simd_equal( span.project( idle, clear.value().sensor.light.discharge, {}, {}, base ), V4{} ) );
	// During the acoustic tail the source remains valid, with no optical work.
	exterior.strikeId = 71;
	exterior.strikeCm = { 23, 17, 0 };
	exterior.storm = .87f;
	expect( sample().value().sensor.changes == 1 && !span.builds() );
	exterior.lightning = .5f;
	auto pulse = sample();
	expect( pulse && pulse.value().sensor.changes == 2 && pulse.value().receiver.changes == 1 );
	auto previous = pulse.value().sensor.light;
	expect( simd_equal( previous.direct, clear.value().sensor.light.direct ) );
	expect( previous.exposure == clear.value().sensor.light.exposure );
	const auto& d = resources::StormLight::CloudToGround.data;
	expect( simd_equal( previous.discharge.flux.incident, d.incident * .5f ) );
	for ( unsigned i = 0; i < 4000; ++i )
		expect( sample().value().sensor.changes == 2 );
	for ( int i = 0; i < 6; ++i ) {
		auto old = exterior;
		if ( i == 0 )
			exterior.strikeId = 0;
		if ( i == 1 )
			exterior.strikeCm.y = NAN;
		if ( i == 2 )
			exterior.lightning = 1.01f;
		if ( i == 3 )
			exterior.lightning = NAN;
		if ( i == 4 )
			exterior.storm = INFINITY;
		if ( i == 5 )
			exterior.storm = -.0001f;
		auto r = sample();
		expect( !r && std::get<LightError>( r.error() ) == LightError::InvalidSky );
		exterior = old;
		expect( sample().value().sensor.changes == 2 );
	}
	for ( unsigned i = 0; i < 1024; ++i ) {
		exterior.strikeId = 1 + i;
		exterior.strikeCm = { float( 1049 * i ) - 509100.f, float( 707 * i ) - 480095.f, float( i % 93 ) };
		exterior.lightning = float( 1 + i % 100 ) * .01f;
		auto s = sample().value().sensor.light.discharge;
		StrikeLight a{}, b{}, c{};
		V3 receiver = { 12, -1500, 240 }, other = { -6500, 2500, 0 };
		auto axis = span.project( a, s, {}, receiver, base );
		expect( span.builds() == 1 + i );
		checkShape( a );
		expect( std::abs( simd_length( axis.xyz ) - 1.f ) < .00001f && axis.w > 0.f );
		s.level *= .8f;
		auto moved = span.project( b, s, other, receiver - other, base );
		expect( simd_equal( moved, axis ) );
		expect( simd_equal( a.source.xyz, b.source.xyz + other ) );
		expect( std::memcmp( a.branch, b.branch, sizeof a.branch ) == 0 );
		expect( span.builds() == 1 + i );
		auto copy = span;
		auto saved = copy.project( c, s, {}, receiver, base );
		expect( simd_equal( saved, axis ) && std::memcmp( a.branch, c.branch, sizeof a.branch ) == 0 );
		if ( i ) {
			auto old = span.project( idle, {}, {}, {}, base );
			expect( simd_equal( old, V4{} ) && !idle.incident.w );
		}
	}
	auto a = resources::StormLight::CloudToGround.data;
	a.mistReturn = INFINITY;
	const Resource<Emission> bad{ resources::StormLight::CloudToGround.uuid, a };
	bool refused = false;
	try {
		Channel invalid( bad );
	} catch ( const std::invalid_argument& ) {
		refused = true;
	}
	expect( refused );
	std::printf( "Storm response. %llu events, 4000 held deliveries, 6 invalid inputs, fork continuity, copies "
				 "and signed rebases. View %zu B. Lights %zu B.\n",
				 static_cast<unsigned long long>( span.builds() ), sizeof( View ), sizeof( LocalShadows ) );
}
} // namespace
int main() {
	test();
}
