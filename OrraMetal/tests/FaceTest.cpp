// Verify the same sparse arrays, simulation state and rendered histories.
// No fixtures are substituted for the full head or for the wet margins.
#include "Game/Runtime/Observe.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/FacialContact.hpp"
#include "Game/City/Tape.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
using namespace orra;
namespace {
void require( bool ok, const char* why, int tick = -1 ) {
	if ( !ok )
		throw std::runtime_error( std::string( why ) + " at tick " + std::to_string( tick ) );
}
V3 station( const Rig& rig, int bone, V3 p ) {
	return simd_mul( rig.bones[bone], simd_make_float4( p, 1.f ) ).xyz;
}
uint64_t stamp( const Rig& r ) {
	return poseStamp( r.bones, r.muscles, r.skirt, r.hair, r.face, r.neckline, r.hands );
}
struct Landmarks {
	std::array<unsigned, FaceChannels> best{}, counts{};
	std::array<float, FaceChannels> peak{};
	unsigned normal = 0;
	explicit Landmarks( const Nell& nell ) {
		require( nell.mesh.vertices.size() == nell.faceMap.size(), "Missing sparse range" );
		for ( unsigned id = 0; id < nell.faceMap.size(); ++id ) {
			auto range = nell.faceMap[id];
			const auto& v = nell.mesh.vertices[id];
			if ( v.uv.w > 0 && v.uv.w != 4 )
				require( !range, "Facial row escaped onto the body" );
			if ( v.p.w == 12 )
				require( !range, "Globe acquired skin" );
			if ( v.p.w == 5 && v.uv.w == 4 && v.uv.z <= -812 )
				require( !range, "Upper dental insert moved" );
			int prev = -1;
			for ( unsigned j = 0; j < faceCount( range ); ++j ) {
				auto& d = nell.fields.at( faceStart( range ) + j );
				int k = d.layer;
				require( k > prev && k < FaceChannels && k != 0 && k != 13, "Invalid or duplicated channel" );
				prev = k;
				if ( k >= ContactLead )
					require( ( v.p.w == 11 || v.p.w == 13 ) && v.uv.w == 4, "Lip work on non-facial site" );
				else if ( k >= 56 )
					require( v.p.w == 14 && v.c.w == -2, "Lash turn on non-fibre site" );
				++counts[k];
				normal += bool( d.nx || d.ny || d.nz );
				float norm = simd_length( V3{ float( d.x ), float( d.y ), float( d.z ) } );
				if ( norm > peak[k] ) {
					peak[k] = norm;
					best[k] = id;
				}
			}
		}
		require( normal > 1000, "No area response" );
		for ( int k = 1; k < FaceChannels; ++k ) {
			if ( k == 13 )
				continue;
			require( counts[k] > 0, "Unbound channel", k );
			auto id = best[k];
			auto& v = nell.mesh.vertices[id];
			auto range = nell.faceMap[id];
			FacePose isolated{};
			isolated.channel[k / 4][k % 4] = 1.f;
			V3 a = v.n.xyz, b = a;
			auto live = flexSite( isolated, range, nell.fields.data(), v.p.xyz, V3{}, true, a );
			auto missing = flexSite( isolated, 0, nell.fields.data(), v.p.xyz, V3{}, true, b );
			require( std::abs( simd_distance( live, missing ) - .0001f * peak[k] ) < .000022f &&
						 simd_distance( live, missing ) > .0001f,
					 "Dropped active field went undetected", k );
			require( std::isfinite( simd_length( a ) ), "Invalid area correction", k );
		}
	}
	float displacement( const Nell& nell, int layer, const FacePose& pose ) const {
		auto id = best[layer];
		auto& v = nell.mesh.vertices[id];
		V3 n = v.n.xyz;
		auto p = flexSite( pose, nell.faceMap[id], nell.fields.data(), v.p.xyz, V3{}, true, n );
		return simd_distance( p, v.p.xyz ) * 10.f;
	}
};

Perception event( int frame ) {
	Perception cue{};
	if ( frame < 24 || frame >= 180 )
		return cue;
	cue.target = 111;
	cue.markCm = V3{ 215, 114, 172 };
	cue.interest = .92f;
	if ( frame >= 64 && frame < 96 )
		cue.loom = ( frame - 63 ) / 32.f;
	if ( frame >= 96 ) {
		cue.serial = 33;
		cue.contact = std::max( 0.f, 1.f - ( frame - 96 ) * ( 5.5f / 120.f ) );
		cue.impulse = V2{ -.8f, .6f };
		cue.press = frame < 124 ? 1.f : 0.f;
	}
	return cue;
}
#include "tests/LipContactTest.inl"
#include "tests/LabialWitness.inl"
void run() {
	Nell nell;
	nell.load();
	auto study = std::make_shared<EyeStudy>();
	auto last = nell.faceMap.back();
	nell.faceMap.pop_back();
	bool rejected = false;
	try {
		nell.prepareEyes( study.get() );
	} catch ( const std::runtime_error& ) {
		rejected = true;
	}
	require( rejected, "Missing sparse stream did not stop eye attachment" );
	nell.faceMap.push_back( last );
	study->baseline = nell.prepareEyes( study.get() );
	require( study->ready(), "Incomplete eye extraction" );
	Landmarks landmarks( nell );
	Rig r;
	auto field = study->controls.back();
	study->controls.pop_back();
	rejected = false;
	try {
		r.attachEyes( study );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	require( rejected, "Incomplete wet rim accepted" );
	study->controls.push_back( field );
	r.attachEyes( study );
	City city;
	city.stream( V3{} );
	const Cast cast;
	Rig replay = r, quiet = r;
	LipWitness lips( nell );
	LabialWitness turns( lips );
	lips.delivery( study->lips );
	float brow = 0, lip = 0, cheek = 0, cord = 0, opening = 0, seal = 40, fresh = 0, sink = 0, arm = 0,
		  foot = 0, turn = 0;
	float peakPressure = 0;
	int contact = 0;
	for ( int i = 0; i < 940; ++i ) {
		auto cue = event( i );
		r.stepTick( V2{}, false, city, cast, false, false, cue );
		replay.stepTick( V2{}, false, city, cast, false, false, cue );
		quiet.stepTick( V2{}, false, city, cast );
		lips.check( quiet.face, i + 1 );
		turns.pose( quiet.face, i + 1 );
		turns.pose( r.face, i + 1 );
		if ( i == 124 )
			lips.press( r.face, i + 1 );
		if ( i % 2 )
			replay.pose( ( i + 1 ) / 120.f );
		require( stamp( r ) == stamp( replay ) && r.digest() == replay.digest(),
				 "Cadence-dependent muscle or optical state", i );
		if ( i < 24 )
			require( stamp( r ) == stamp( quiet ) && r.face.gate.x == 0, "Quiet take overridden", i );
		if ( i == 96 ) {
			auto miss = r;
			auto before = stamp( r );
			miss.face.gate.y += .1f;
			require( stamp( miss ) != before, "Skipped face in pose stamp" );
			miss = r;
			miss.face.globe[0].x += .1f;
			require( stamp( miss ) != before, "Skipped gaze in pose stamp" );
		}
		if ( i >= 96 && i < 132 ) {
			seal = std::min( { seal, float( r.eyes.film[0].z ), float( r.eyes.film[1].z ) } );
			if ( r.eyes.film[0].z < 1.5f && r.eyes.film[1].z < 1.5f )
				++contact;
		}
		if ( i >= 124 && i < 239 )
			fresh = std::max( fresh, float( r.eyes.film[0].x ) );
		if ( i < 240 ) {
			brow = std::max( brow, landmarks.displacement( nell, 36, r.face ) );
			lip = std::max( lip, landmarks.displacement( nell, 33, r.face ) );
			cheek = std::max( cheek, landmarks.displacement( nell, 40, r.face ) );
			cord = std::max( cord, landmarks.displacement( nell, 51, r.face ) );
			opening = std::max( opening, float( r.eyes.film[0].z ) );
			peakPressure = std::max( peakPressure, simd_reduce_max( r.face.stress ) );
			turn = std::max( turn, simd_distance( r.eyes.axis[0].xyz, quiet.eyes.axis[0].xyz ) );
		}
		auto waist = V3{ 0, 0, 86 };
		sink = std::max( sink, float( station( quiet, 0, waist ).z - station( r, 0, waist ).z ) );
		for ( int side = 0; side < 2; ++side ) {
			float sign = side ? 1.f : -1.f;
			int base = 3 + 3 * side;
			auto end = V3{ -.8f, 8.8f * sign, 10 };
			foot = std::max(
				foot, simd_distance( station( r, 11 + 3 * side, end ), station( quiet, 11 + 3 * side, end ) ) );
			V3 elbow = { -3.88f, 21.915f * sign, 107.7f }, wrist = { 8.015f, 26.673f * sign, 88.668f };
			for ( int k = 0; k < 2; ++k ) {
				auto p = k ? wrist : elbow;
				auto gap = [&]( const Rig& rig ) {
					return simd_distance( station( rig, base + k, p ), station( rig, base + k + 1, p ) );
				};
				arm = std::max( arm, std::abs( gap( r ) - gap( quiet ) ) );
			}
			auto a = r.eyes.axis[side];
			require( std::abs( simd_length( a ) - 1.f ) < .0001f, "Unnormalised gaze", i );
			for ( int j = 0; j < 2; ++j ) {
				const auto& line = r.eyes.line[2 * side + j];
				for ( int k = 1; k < 41; ++k )
					require( line[k].y > line[k - 1].y && std::isfinite( simd_length( line[k] ) ),
							 "Broken wet rim", i );
			}
		}
	}
	for ( int t = 941; t <= 1320; ++t ) {
		quiet.stepTick( V2{}, false, city, cast );
		lips.check( quiet.face, t );
		turns.pose( quiet.face, t );
	}
	lips.finish();
	std::printf(
		"Nell links %zu, GPU %zu bytes. Peak motion mm brow %.3f lip %.3f cheek %.3f neck %.3f. "
		"Aperture %.3f..%.3f mm, sealed ticks %d, post-release film %.3f, axis delta %.3f, pressure %.3f. "
		"Pelvis drop %.3f cm, socket drift %.5f cm, ankle delta %.5f cm.\n",
		nell.fields.size(), nell.fields.size() * sizeof( FaceDelta ) + nell.faceMap.size() * sizeof( uint32_t ),
		brow, lip, cheek, cord, seal, opening, contact, fresh, turn, peakPressure, sink, arm, foot );
	std::fflush( stdout );
	require( seal < 1.5f && seal > -1.5f && contact > 1 && opening > 7 && fresh > .32f,
			 "Unconvincing optical recovery" );
	require( brow > .46f && lip > .65f && cheek > .28f && cord > .07f && turn > .09f && peakPressure > .58f,
			 "Lost live expression" );
	require( sink > 26.f && sink < 32.f && arm < .001f && foot < .1f, "Support discontinuity" );
	require( r.face.gate.w < .0001f && r.face.gate.y < .0002f && r.face.gate.z < .0002f, "Stuck fixation" );
	auto invalid = event( 100 );
	invalid.serial = 48;
	rejected = false;
	try {
		r.stepTick( V2{}, false, city, cast, false, false, invalid );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	require( rejected, "Paving impact treated as bodily contact" );
	// Exercise the actual selected actor, flight and collision probe.
	Procession game;
	game.load();
	game.review( 21 );
	Rig witness;
	game.step( 0, witness.position );
	float visual = 0, loom = 0;
	int hits = 0;
	uint8_t prior = 0;
	for ( int i = 0; i < 720; ++i ) {
		auto cue = perceive( witness, city, cast, game );
		require( cue.valid(), "Invalid encounter observation", i );
		if ( ( game.handSound() & 0xf0 ) == 48 )
			require( !cue.contact, "Paving event advanced contact", i );
		if ( cue.contact > 0 && cue.serial != prior )
			++hits;
		prior = cue.serial;
		visual = std::max( visual, cue.interest );
		loom = std::max( loom, cue.loom );
		game.step( 1.f / 120.f, witness.position );
	}
	std::printf( "Observed Applause interest %.3f loom %.3f distinct bodily events %d\n", visual, loom, hits );
	require( visual > .25f && loom > .1f && hits > 0, "Encounter sensor did not see the actual hand" );
}
} // namespace
int main() {
	try {
		run();
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "FaceTest: %s\n", e.what() );
		return 1;
	}
}
