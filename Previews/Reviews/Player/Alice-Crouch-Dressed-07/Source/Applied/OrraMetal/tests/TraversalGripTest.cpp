#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Garments/DressMotion.hpp"
#include "Game/Characters/Nell/PlayerRoute.hpp"
#include "Game/Runtime/StartMark.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "Game/City/Tape.hpp"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <memory>
#include <string>
#include <string_view>
using namespace orra;
namespace {
struct Study {
	Nell nell;
	std::shared_ptr<EyeStudy> eye = std::make_shared<EyeStudy>();
	std::shared_ptr<const StrandStudy> strands;
	Study() {
		nell.load();
		eye->baseline = nell.prepareEyes( eye.get() );
		Groom g;
		g.load( nell.mesh );
		strands = g.study;
	}
	void bind( Rig& r ) const {
		r.attachEyes( eye );
		r.attachDress( nell.dress );
		r.attachSettings( nell.settings );
		r.attachStrands( strands );
	}
};
struct Sink {
	bool portrait = false;
	float yaw = 0, pitch = 0, zoom = 1;
	void setPortrait( bool v ) { portrait = v; }
	void reviewMark( uint16_t ) { throw std::runtime_error( "unexpected review" ); }
	void answer() { throw std::runtime_error( "unexpected answer" ); }
};
V3 point( const Rig& r, int k, V3 bind ) {
	return simd_mul( r.bones[k], simd_make_float4( bind, 1.f ) ).xyz;
}
V3 world( const Rig& r, V3 p ) {
	float c = std::cos( r.yaw ), s = std::sin( r.yaw );
	return r.position + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
}
float angle( V3 a, V3 b ) {
	return float( 180. / M_PI ) * std::atan2( simd_length( simd_cross( a, b ) ), simd_dot( a, b ) );
}
void check( bool ok, const char* reason, int tick ) {
	if ( !ok )
		throw std::runtime_error( std::string( reason ) + " at sample " + std::to_string( tick ) );
}
struct Case {
	const char* route;
	V2 stick; // rightward, forward
	unsigned expected;
};
void exercise( const Study& study, Case test ) {
	Rig actor;
	study.bind( actor );
	const auto start = PlayerStart::station( StartMark::Pew );
	actor.position = start.cm;
	actor.yaw = start.yaw;
	City city;
	city.stream( actor.position );
	Cast cast;
	Controls inputs;
	Sink sink;
	PlayerRoute( test.route ).enqueue( inputs );
	if ( simd_length_squared( test.stick ) > 0.f ) {
		inputs.stick( 180.5 / 120., test.stick.x, test.stick.y );
		inputs.stick( 182.5 / 120., 0.f, 0.f );
	}
	int received = -1, letGo = -1, done = -1;
	auto cursor = actor.changes().subscribe();
	M4 prior[2]{};
	float bendPeak = 0, spinPeak = 0;
	for ( int n = 0; n <= 388; ++n ) {
		check( inputs.due( ( n + 1 ) / 120., n ) == uint64_t( n + 1 ), "timestamp skipped", n );
		const auto key = inputs.consume( n, sink );
		actor.stepTick( worldWish( 0, key.forward, key.side ), key.sprint, city, cast, key.jump, key.dash, {},
						key.parry, key.intent );
		for ( const auto& e : cursor.take( actor.changes() ) ) {
			if ( e.key != ActionKey::Traverse )
				continue;
			using enum player::Change;
			if ( e.kind == Grip ) {
				check( test.expected && received < 0 && e.sides == test.expected, "wrong hand acquired", n );
				received = n;
			}
			if ( e.kind == ReleaseGrip ) {
				check( received >= 0 && letGo < 0 && n > received && e.sides == test.expected,
					   "unmatched hand release", n );
				letGo = n;
			}
			if ( e.kind == End ) {
				check( letGo >= 0 && n > letGo && done < 0, "lost support recovery", n );
				done = n;
			}
		}
		check( cursor.take( actor.changes() ).empty(), "duplicate transition", n );
		for ( int i = 0; i < 2; ++i ) {
			const auto& b = skeleton::side( i );
			const int a = 3 + i * 3;
			if ( received >= 0 && ( letGo < 0 || n <= letGo + 32 ) ) {
				const V3 wrist = point( actor, a + 2, b.wrist );
				const V3 elbow = point( actor, a + 1, b.elbow );
				check( simd_distance( wrist, point( actor, a + 1, b.wrist ) ) < .01f &&
						   simd_distance( elbow, point( actor, a, b.elbow ) ) < .01f,
					   "broken wrist or elbow pivot", n );
				const auto held =
					simd_mul( actor.bones[a + 2], simd_make_float4( b.wrist - b.elbow, 0.f ) ).xyz;
				const float bend = angle( held, wrist - elbow );
				const auto& fore = actor.bones[a + 1];
				float trace = 0;
				for ( int j = 0; j < 3; ++j )
					trace += simd_dot( fore.columns[j].xyz, prior[i].columns[j].xyz );
				const float turn =
					std::acos( std::clamp( .5f * ( trace - 1.f ), -1.f, 1.f ) ) * float( 180. / M_PI );
				// Regression limits include the unsupported peel. Neither threshold
				// is a physiological claim or a substitute for real-time review.
				check( bend < 75.f, "released hand folds back", n );
				check( turn < 12.f, "abrupt turn of the lower sleeve", n );
				bendPeak = std::max( bendPeak, bend );
				spinPeak = std::max( spinPeak, turn );
				check( city.room( world( actor, wrist ) - V3{ 0, 0, 1 }, 1.5f, 2.f ), "wrist entered cap", n );
				check( city.room( world( actor, actor.digitCm( i, 1, 3 ) ) - V3{ 0, 0, .25f }, .35f, .5f ),
					   "index entered cap", n );
			}
			prior[i] = actor.bones[a + 1];
		}
	}
	if ( test.expected )
		check( received >= 0 && letGo > received && done > letGo, "unobserved vault route", 388 );
	else
		check( received < 0 && letGo < 0, "acquisition through the back of the route", 388 );
	std::printf( "%s hand %u interval %d..%d recovered %d bend %.3f turn %.3f\n", test.route, test.expected,
				 received, letGo, done, bendPeak, spinPeak );
}
} // namespace
int main() {
	try {
		Study study;
		exercise( study, { "vault", {}, 1 } );
		exercise( study, { "vault-free", {}, 1 } );
		exercise( study, { "vault-free", { -.47f, .77f }, 2 } );
		exercise( study, { "vault-free", { .77f, -.47f }, 0 } );
	} catch ( const std::exception& error ) {
		std::fprintf( stderr, "%s\n", error.what() );
		return 1;
	}
}
