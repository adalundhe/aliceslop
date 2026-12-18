// A loaded, deformed skin, two histories and a matched dry control.
#include "Game/Characters/Nell/SkinRun.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>

using namespace orra;

void require( bool ok, const char* error ) {
	if ( !ok )
		throw std::runtime_error( error );
}

uint64_t fingerprint( const film::Runs& r ) {
	uint64_t h = 14695981039346656037ULL;
	r.visit( [&]( double v ) { h = ( h ^ std::bit_cast<uint64_t>( v ) ) * 1099511628211ULL; } );
	return h;
}
void submittedCaps() {
	FilmTracks outside{};
	for ( V3 p : { V3{ 0.f, -9.f, 147.f }, V3{ 0.f, 1.f, 143.f }, V3{ 0.f, 11.f, 166.f } } )
		film::mark( outside, 0, p, p, .2f );
	for ( auto mask : outside.cells )
		require( mask == 0, "off-chart cap marked a tile" );
	film::mark( outside, 1, V3{ 0.f, -9.f, 143.f }, V3{ 0.f, -7.8f, 144.2f }, .02f );
	require( outside.cells[0] == 2, "inbound segment lost at chart origin" );
	film::History history;
	FilmTracks first{}, next{};
	V4 a{ 5.f, -4.03f, 151.99f, .095f }, b{ 5.f, 2.12f, 158.44f, .09f };
	first.lines[0].points[0] = a;
	next.lines[0].points[0] = b;
	history.pair( first, true );
	require( simd_all( first.prior[0] == a ), "cut leaked a different cap" );
	{
		FilmTracks draw = next;
		history.pair( draw, false );
		require( draw.prior[0].w == 0.f, "inspection submitted a cap" );
	}
	history.commit( first );
	for ( unsigned attempt = 0; attempt < 3; attempt++ ) {
		FilmTracks draw = next;
		history.pair( draw, false );
		require( simd_all( draw.prior[0] == a ), "prior cap advanced on a query" );
		for ( unsigned y : { 3u, 4u } )
			for ( unsigned x : { 1u, 2u } )
				require( draw.cells[y * FilmColumns + x] & 1u, "excluded departing cap on a tile edge" );
		require( simd_all( draw.lines[0].points[0] == b ), "changed current cap" );
	}
	FilmTracks reset = next;
	history.pair( reset, true );
	require( simd_all( reset.prior[0] == b ), "cut reused old projection" );
	require( !reset.cells[3u * FilmColumns + 1u], "old tile retained on a cut" );
	history.commit( next );
	FilmTracks after{};
	history.pair( after, false );
	require( simd_all( after.prior[0] == b ), "lost outgoing tip when coat cleared" );
	history.commit( after );
	FilmTracks clean{}, empty{};
	history.pair( clean, false );
	require( !std::memcmp( &clean, &empty, sizeof clean ), "stale previous cap" );
}
int main() {
	submittedCaps();
	auto NellMesh = std::make_shared<Nell>();
	NellMesh->load( "AliceSlop/Content/Orra/" );
	auto eyes = std::make_shared<EyeStudy>();
	eyes->baseline = NellMesh->prepareEyes( eyes.get() );
	auto skin = combat::ReceivingSkin::fit( NellMesh );
	Rig rig;
	const auto instant = std::chrono::steady_clock::now();
	film::Runs rain;
	bool reject = false;
	try {
		rain.attach( {} );
	} catch ( const std::invalid_argument& ) {
		reject = true;
	}
	require( reject, "accepted missing film surface" );
	rain.attach( skin );
	const double build =
		std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - instant ).count();
	const auto& contact = *rain.contact;
	std::printf( "Fitted bins %zu %.3f ms %.3f MiB\n", contact.indices.size(), build,
				 ( sizeof contact + contact.indices.size() * sizeof( uint32_t ) ) / 1048576. );
	require( !contact.locate( { 9.f, 150.f } ) && !contact.locate( { -8.1f, 154.f } ) &&
				 !contact.locate( { .1f, 142.5f } ) && !contact.locate( { .1f, 166.f } ) &&
				 !contact.locate( { NAN, 155.f } ),
			 "film on an unbound point" );
	film::Runs repeat = rain, dry = rain, noDrops = rain;
	weather::Coating wet{}, clean{}, covered{};
	weather::Exposure air{}, quiet{};
	auto unpack = [&]() {
		auto pose = combat::ReceivingPose::capture( rig.bones, rig.hands, rig.face, rig.eyes,
													rig.listeningSample(), rig.yokeWeight, rig.neckline );
		pose.carried = rig.carried;
		return pose;
	};
	bool missingLids = false;
	try {
		(void)unpack();
	} catch ( const std::runtime_error& ) {
		missingLids = true;
	}
	require( missingLids, "film fit accepted missing moving lid margin" );
	rig.attachEyes( eyes );
	const auto initial = unpack();
	for ( float t : { -.01f, NAN, .02f } ) {
		bool stopped = false;
		try {
			rain.step( wet, initial, t );
		} catch ( const std::invalid_argument& ) {
			stopped = true;
		}
		require( stopped, "invalid simulation step accepted" );
	}
	unsigned sites = 0, crossings = 0, tracks = 0, measured = 0, moving = 0, geometry = 0, late = 0, entry = 0;
	float maxDistance = 0, maxIdentity = 0, maxChord = 0, maxRun = 0;
	auto clock = std::chrono::steady_clock::now();
	const auto unchanged = fingerprint( dry );
	constexpr float dt = 1.f / 120.f;
	for ( unsigned tick = 0; tick < 1080; ++tick ) {
		auto pose = unpack();
		// Move the fitted head on a turn. Rerendering at any cadence must
		// not advance the runoff or move it to a different triangle.
		if ( tick > 260 && tick < 570 ) {
			float t = .23f * std::sin( float( tick - 260 ) * .0175f ), s = std::sin( t ), c = std::cos( t );
			M4 tilt = matrix_identity_float4x4;
			tilt.columns[1] = { 0, c, s, 0 };
			tilt.columns[2] = { 0, -s, c, 0 };
			tilt.columns[3] = { 0, 155.f * s, 155.f * ( 1.f - c ), 1 };
			pose.head = simd_mul( tilt, pose.head );
		}
		air.rain = tick >= 60 && tick < 364 ? 1.f : 0.f;
		air.sheltered = tick >= 364 && tick < 650;
		air.spray = tick >= 672 && tick < 756 ? .75f : 0.f;
		quiet.sheltered = true;
		wet.advance( air, dt, .10f );
		clean.advance( quiet, dt, .10f );
		const auto pre = rain;
		const auto weatherKey = wet.digest();
		rain.step( wet, pose, dt );
		if ( repeat.needed( wet ) )
			repeat.step( wet, pose, dt );
		dry.step( clean, pose, dt );
		covered.water = .9f;
		covered.drops = .8f;
		covered.local = quiet;
		noDrops.step( covered, pose, dt );
		require( !dry.active() && !noDrops.active() && fingerprint( dry ) == unchanged &&
					 fingerprint( noDrops ) == unchanged,
				 "new mobile water without present rain or spray" );
		require( weatherKey == wet.digest(), "optical detail changed supply" );
		require( fingerprint( rain ) == fingerprint( repeat ), "conditional advance diverged" );
		if ( !air.rain && !air.spray )
			require( rain.ordinal == pre.ordinal, "source persisted under shelter" );
		FilmTracks a{}, b{};
		rain.draw( a );
		if ( tick % 3 == 0 ) {
			rain.draw( b );
			require( !std::memcmp( &a, &b, sizeof a ), "repeated submission changed film" );
		}
		repeat.draw( b );
		require( !std::memcmp( &a, &b, sizeof a ), "different observation rate changed packed lines" );
		for ( unsigned i = 0; i < FilmRuns; ++i ) {
			const auto& r = rain.lines[i];
			const auto& old = pre.lines[i];
			if ( r.moving() ) {
				const auto& site = r.lead;
				const auto& f = skin->faces.at( site.face );
				const auto w = site.bary;
				require( simd_all( w >= V3{} ) && std::abs( w.x + w.y + w.z - 1.f ) < 1.e-5f,
						 "bad barycentric coordinates" );
				const auto point =
					skin->bind( f.v[0] ) * w.x + skin->bind( f.v[1] ) * w.y + skin->bind( f.v[2] ) * w.z;
				maxIdentity = std::max( maxIdentity, simd_distance( point, site.bind ) );
				require( simd_distance( point, site.bind ) < 1.e-4f, "left submitted triangle" );
				for ( auto v : f.v )
					require( skin->material( v ) == 11, "track on mouth or eye" );
				if ( old.moving() && r.age > old.age ) {
					float d = simd_distance( site.bind, old.lead.bind );
					maxDistance = std::max( maxDistance, d );
					require( d <= .30001f, "support jump" );
					crossings += ( old.lead.face != site.face );
					moving += d > .01f;
				}
				if ( r.count )
					maxRun = std::max( maxRun, simd_distance( site.bind, r.trail[r.count - 1] ) );
				auto basis = contact.basis( site, pose );
				if ( basis ) {
					++geometry;
					for ( unsigned j = 1; j < 3; ++j ) {
						V3 delta = skin->at( f.v[j], pose ) - skin->at( f.v[0], pose );
						V3 back = skin->bind( f.v[j] ) - skin->bind( f.v[0] );
						float error = simd_distance( back, basis.rest( delta ) );
						require( error < .0005f, "wrong deformed tangent" );
					}
				}
				++sites;
				if ( tick < 364 )
					++entry;
				if ( tick > 364 && tick < 510 )
					++late;
				if ( tick >= 672 )
					++tracks;
			}
			const auto& points = a.lines[i].points;
			if ( points[0].w > 0 ) {
				++measured;
				for ( unsigned j = 0; j < FilmSamples && points[j].w > 0; ++j ) {
					V3 end = points[j].xyz, begin = j ? points[j - 1].xyz : end;
					maxChord = std::max( maxChord, simd_distance( end, begin ) );
					for ( unsigned k = 0; k < 5; ++k ) {
						const V2 uv = film::Sheet::uv( begin + ( end - begin ) * ( .25f * k ) );
						const unsigned cell = unsigned( uv.y * .5f ) * FilmColumns + unsigned( uv.x * .5f );
						require( cell < std::size( a.cells ) && ( a.cells[cell] & ( 1u << i ) ),
								 "trail clipped by acceleration mask" );
					}
				}
			}
		}
	}
	const double ms =
		std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - clock ).count();
	std::printf( "Sites %u shaded %u posed %u triangle crossings %u moved %u "
				 "active rain %u after shelter %u spray %u. "
				 "Maximum step %.4f cm, chord %.4f cm, trail %.4f cm, rest error "
				 "%.7f cm. Tests %.2fms\n",
				 sites, measured, geometry, crossings, moving, entry, late, tracks, maxDistance, maxChord,
				 maxRun, maxIdentity, ms );
	require( measured > 700 && moving > 180 && geometry > 200 && crossings > 140 && entry && late && tracks &&
				 maxRun > .65f,
			 "missing optical displacement" );
	require( !rain.active() && !repeat.active(), "never settled after loss of supply" );
	FilmTracks empty{}, end{};
	rain.draw( end );
	require( !std::memcmp( &empty, &end, sizeof end ), "stale tracks following drain" );
}
