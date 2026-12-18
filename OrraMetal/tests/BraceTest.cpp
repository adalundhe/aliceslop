// Dry Bell Street. Receipt sampled AFTER both fixed-step actors move.
// Read the loaded scalp, glove, sole and skirt positions, not the limits in Brace.
#include "Game/Runtime/Observe.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Garments/DressMotion.hpp"
#include "Game/City/Tape.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>
using namespace orra;
namespace {
constexpr float dt = 1.f / 120.f;
void require( bool ok, const char* message, int i = -1 ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( i ) );
}
#include "tests/ReceiptSurface.inl"
// Signed distance to the same 39-bubble proxy that authored first touch.
// The actual wrinkled palm mesh may differ; review that separately on film.
float padGap( const Procession& game, V3 crown ) {
	float nearest = 1e4f;
	for ( const auto& actor : game.visible ) {
		if ( actor.action != 21 )
			continue;
		bool second = actor.phase > 1.f;
		float t = actor.phase - float( second );
		for ( int side = 0; side < 2; ++side ) {
			if ( applause::stroke( side, second ) != applause::Stroke::Press || !actor.aim.caught[side] )
				continue;
			for ( auto p : applause::hull( side, t, second, actor.aim ).points ) {
				auto world = actor.pos + applause::local( p.at, -actor.yaw );
				nearest = std::min( nearest, simd_distance( world, crown ) - p.radius );
			}
		}
	}
	return nearest;
}
#include "tests/PalmMeasure.inl"
void commands( const City& city ) {
	Cast cast;
	Perception shove{};
	shove.target = 1;
	shove.serial = 17;
	shove.contact = .8f;
	shove.travel = shove.impulse = V2{ -1, 0 };
	auto bad = shove;
	bad.serial = 48;
	require( !bad.valid(), "Paving steers Nell" );
	bad = shove;
	bad.press = 1;
	require( !bad.valid(), "A vertical press translated the planted support" );
	Rig turn, reference;
	for ( int i = 0; i < 26; ++i ) {
		V2 wish{ 0, .7f };
		turn.stepTick( wish, false, city, cast, false, false, shove );
		reference.stepTick( wish, false, city, cast );
		require( std::abs( turn.yaw - reference.yaw ) < .01f, "Travel took heading away from player", i );
	}
	require( turn.yaw > .3f && turn.position.y > 0, "Player lost lateral input" );
	for ( bool jump : { false, true } ) {
		Rig r;
		for ( int i = 0; i < 90; ++i )
			r.stepTick( V2{ 1, 0 }, true, city, cast );
		Rig free = r;
		r.stepTick( V2{ 1, 0 }, true, city, cast, jump, !jump, shove );
		free.stepTick( V2{ 1, 0 }, true, city, cast, jump, !jump );
		require( jump || r.dashing(), "Dash input blocked" );
		for ( int i = 0; i < 31; ++i ) {
			r.stepTick( V2{ 1, 0 }, true, city, cast, false, false, shove );
			free.stepTick( V2{ 1, 0 }, true, city, cast );
			require( simd_distance( r.position, free.position ) < 1.f && std::abs( r.yaw - free.yaw ) < .01f,
					 "Incoming travel redirected a committed action", i );
		}
		require( !jump || r.airborne(), "Jump input blocked" );
	}
}
void run() {
	separatedFingers();
	PalmMeasure pressureSample;
	auto fixture = std::make_shared<Nell>();
	auto& nell = *fixture;
	nell.load();
	auto eye = std::make_shared<EyeStudy>();
	eye->baseline = nell.prepareEyes( eye.get() );
	const auto surfaces = combat::ReceivingSkin::fit( fixture );
	Sample sample( nell );
	City city;
	city.stream( V3{} );
	Cast cast;
	cast.load();
	Procession game;
	game.load();
	game.prepareContact( *surfaces );
	game.review( 21 );
	Rig r;
	r.attachEyes( eye );
	r.attachDress( nell.dress );
	r.attachSettings( nell.settings );
	r.attachSurfaces( surfaces );
	game.step( 0, r.position );
	cast.step( 0, r.position, city );
	game.RegisterContact( cast );
	unsigned prior = 0;
	int contacts = 0, at = -1000, first = -1;
	float floor = 1e4f, minGap = 1e4f, maxWrist = 0, slip = 0, maxYaw = 0, maxKnee = 0, maxSocket = 0,
		  lowest = 1e4f, settle = -1e4f;
	float soles = 1e4f, minArms = 1e4f, maxTravel = 0, maxStep = 0;
	V3 prevWrist[2]{}, foot[2]{};
	float trim = 1e4f, above = -1e4f, low = 1e4f, freeLift = 1e4f;
	int lowArmTick = -1, highArmTick = -1, fastArmTick = -1;
	float scalpZ = 0, scalpXY = 0;
	for ( int i = 0; i < 754; ++i ) {
		auto cue = perceive( r, city, cast, game );
		require( cue.valid(), "Invalid live perception", i );
		if ( cue.contact > 0 && cue.serial != prior ) {
			++contacts;
			pressureSample.event = i;
			std::printf( "Receipt tick %d event %u body %.3f travel %.3f, %.3f press %.3f\n", i,
						 unsigned( cue.serial ), cue.contact, cue.travel.x, cue.travel.y, cue.press );
			if ( cue.press > 0 && at < 0 )
				at = i;
			else if ( first < 0 )
				first = i;
		}
		prior = cue.serial;
		auto old = r.position;
		r.stepTick( V2{}, false, city, cast, false, false, cue );
		game.step( dt, r.position, receiver( r ) );
		// The new sweep is visible one tick before Nell perceives it.
		if ( game.handSound() && game.handSound() != prior )
			pressureSample.event = i + 1;
		cast.step( dt, r.position, city );
		game.RegisterContact( cast );
		int age = i - at;
		maxYaw = std::max( maxYaw, std::abs( r.yaw ) );
		maxTravel = std::max( maxTravel, simd_length( r.position.xy ) );
		maxStep = std::max( maxStep, simd_distance( r.position, old ) );
		V3 hips = pt( r.bones[0], V3{ 0, 0, 86 } );
		float knee = 0;
		for ( int k = 0; k < 2; ++k ) {
			int arm = 3 + 3 * k, leg = 9 + 3 * k;
			float s = k ? 1.f : -1.f;
			V3 elbow = { -3.88f, 21.915f * s, 107.7f }, wrist = { 8.015f, 26.673f * s, 88.668f };
			V3 hip = { 0, 8.8f * s, 86 }, patella = { 1.2f, 8.8f * s, 49.3f }, ankle = { -.8f, 8.8f * s, 10 };
			auto a = pt( r.bones[leg], hip ), b = pt( r.bones[leg], patella ),
				 c = pt( r.bones[leg + 2], ankle );
			knee = std::max(
				knee,
				acosf( std::clamp( simd_dot( simd_normalize( b - a ), simd_normalize( c - b ) ), -1.f, 1.f ) ) *
					float( 180. / M_PI ) );
			auto w = pt( r.bones[arm + 2], wrist ) + r.position;
			if ( i >= 1 && simd_distance( w, prevWrist[k] ) > maxWrist ) {
				maxWrist = simd_distance( w, prevWrist[k] );
				fastArmTick = i;
			}
			prevWrist[k] = w;
			for ( int j = 0; j < 2; ++j ) {
				auto socket = [&]( int id, V3 p ) {
					return simd_distance( pt( r.bones[id], p ), pt( r.bones[id + 1], p ) );
				};
				maxSocket = std::max( { maxSocket, socket( arm + j, j ? wrist : elbow ),
										socket( leg + j, j ? ankle : patella ) } );
			}
			if ( age == 0 )
				foot[k] = r.position + c;
			if ( age >= 0 && age <= 72 )
				slip = std::max( slip, simd_distance( r.position + c, foot[k] ) );
		}
		if ( age >= 0 && age <= 72 )
			maxKnee = std::max( maxKnee, knee );
		bool log = age == 0 || age == 6 || age == 12 || age == 18 || age == 24 || age == 30 || age == 36 ||
				   age == 48 || age == 66 || age == 96 || age == 120;
		if ( pressureSample.wants( i ) || log || ( age >= 0 && age <= 96 && age % 3 == 0 ) ||
			 ( first >= 0 && i - first <= 70 && ( i - first ) % 6 == 0 ) || ( i % 36 == 0 && at < 0 ) ) {
			Bounds b = sample.measure( nell, r, i + 1 );
			pressureSample.inspect( game, b, r, i );
			auto difference = r.crownWorldCm() - ( r.position + b.crown );
			scalpZ = std::max( scalpZ, std::abs( float( difference.z ) ) );
			scalpXY = std::max( scalpXY, simd_length( difference.xy ) );
			trim = std::min( trim, b.trimGap );
			above = std::max( above, b.trimHigh );
			low = std::min( low, b.trimLow );
			if ( age >= 18 && age <= 36 ) {
				if ( b.palm[0].z - hips.z < freeLift ) {
					freeLift = b.palm[0].z - hips.z;
					highArmTick = i;
				}
				if ( std::min( float( b.palm[0].z ), float( b.palm[1].z ) ) - hips.z < minArms )
					lowArmTick = i;
			}
			minGap = std::min( minGap, b.spacing );
			floor = std::min( floor, b.hem );
			soles = std::min( { soles, b.sole[0], b.sole[1] } );
			if ( age >= 18 && age <= 36 ) {
				lowest = std::min( lowest, float( b.crown.z ) );
				minArms = std::min( { minArms, float( b.palm[0].z - hips.z ), float( b.palm[1].z - hips.z ) } );
			}
			if ( age >= 96 )
				settle = std::max( settle, float( b.crown.z ) );
			if ( log || ( first >= 0 && i - first <= 54 && ( i - first ) % 12 == 0 ) ) {
				auto gap = padGap( game, r.position + b.crown );
				std::printf( "tick %d age %.3fs root (%.1f,%.1f) crown (%.1f,%.1f,%.1f) hip %.1f knee %.1f "
							 "palm Z %.1f/%.1f glove high %.1f/%.1f proxy gap %.1f, hem %.2f soles %.2f/%.2f "
							 "press hull d %.2f\n",
							 i, log ? age * dt : ( i - first ) * dt, r.position.x, r.position.y, b.crown.x,
							 b.crown.y, b.crown.z, hips.z, knee, b.palm[0].z, b.palm[1].z, b.tip[0], b.tip[1],
							 b.spacing, b.hem, b.sole[0], b.sole[1], gap );
			}
		}
	}
	std::printf( "Contacts %d press %d yaw %.5f rad travel %.2f cm, peak root/wrist cm/tick %.3f/%.3f, socket "
				 "%.5f, press ankle drift %.5f, knee %.2f deg. Crown min %.2f recover %.2f, low glove above "
				 "hip %.2f, glove gap proxy %.2f, hem %.3f sole %.3f cm.\n",
				 contacts, at, maxYaw, maxTravel, maxStep, maxWrist, maxSocket, slip, maxKnee, lowest, settle,
				 minArms, minGap, floor, soles );
	std::printf( "Trim %zu sites above crown %.3f, floor %.3f, head proxy gap %.3f, free arm lift %.3f cm.\n",
				 sample.trim.size(), above, low, trim, freeLift );
	std::printf( "84-point NP01 scalp vs all loaded head skin, max Z %.4f cm, contact centre XY %.4f cm.\n",
				 scalpZ, scalpXY );
	std::fflush( stdout );
	require( scalpZ < .18f && scalpXY < 4.f, "Crown estimate missed skin" );
	require( contacts >= 4 && at >= 0 && first >= 0, "Lost a real hand event" );
	require( maxYaw < .001f && maxTravel > 5.f && maxStep < 2.f, "Recoil steered, froze or teleported Nell" );
	require( lowest > 112.f && lowest < 137.f && settle > 152.f, "Missing load or recovery" );
	require( slip < .5f && maxSocket < .1f, "Boot slip or joint disconnection under pressure" );
	require( freeLift > 40.f, "Free glove fell short of cheek", highArmTick );
	require( minArms > 15.f, "Lower glove dropped into the pleats", lowArmTick );
	require( maxWrist < 7.f, "Discontinuous wrist", fastArmTick );
	require( floor > -.15f && soles > -.55f, "Cloth or shoe crossed floor" );
	require( !sample.trim.empty() && minGap > 0 && trim > 0 && low > 0,
			 "Glove or trim penetrated the head proxy or paving" );
	pressureSample.finish();
	commands( city );
}
} // namespace
int main() {
	try {
		run();
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "BraceTest: %s\n", e.what() );
		return 1;
	}
}
