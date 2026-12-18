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
void check( bool ok, const char* message, int tick ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at sample " + std::to_string( tick ) );
}
struct Plant {
	V3 point{}, bind{};
	bool fixed = false;
};
struct Trial {
	ActionKey kind;
	int direction;
	bool sprint;
	bool cancel = false;
};
void run( const Study& study, const City& city, const Cast& cast, Trial trial ) {
	Rig r;
	study.bind( r );
	const float a = trial.direction * float( M_PI / 4. );
	const V2 target{ cosf( a ), sinf( a ) };
	Controls controls;
	Sink sink;
	controls.start( 0, 0 );
	const auto at = []( int t ) { return ( t + .5 ) / 120.; };
	auto press = [&]( ActionKey key, int n ) {
		const auto code = controls.profile.actionBindings[unsigned( key )];
		controls.key( at( n ), code, true );
		controls.key( at( n + 1 ), code, false );
	};
	if ( trial.sprint ) {
		controls.stick( at( 150 ), 0, 1 );
		controls.shift( at( 150 ), true );
		controls.shift( at( 220 ), false );
	}
	controls.stick( at( 220 ), target.y, target.x );
	press( trial.kind, 220 );
	controls.stick( at( 222 ), 0, 0 );
	if ( trial.cancel )
		press( ActionKey::Crouch, 226 );
	auto cursor = r.changes().subscribe();
	int begin = -1, end = -1, requests = 0;
	unsigned lifts = 0, arrivals = 0;
	V2 origin{}, destination{};
	float drift = 0, gap = 0;
	Plant plant[2]{};
	for ( int n = 0; n < 510; ++n ) {
		check( controls.due( ( n + 1 ) / 120., n ) == uint64_t( n + 1 ), "missed fixed interval", n );
		auto key = controls.consume( n, sink );
		const auto prior = r.position;
		r.stepTick( worldWish( 0, key.forward, key.side ), key.sprint, city, cast, key.jump, key.dash, {},
					key.parry, key.intent );
		unsigned accepted = 0;
		for ( const auto& event : cursor.take( r.changes() ) ) {
			if ( event.key != trial.kind )
				continue;
			using enum player::Change;
			switch ( event.kind ) {
				case Press:
					++requests;
					break;
				case Begin:
					check( begin < 0 && !trial.cancel, "duplicate or cancelled movement", n );
					begin = n;
					origin = prior.xy;
					break;
				case Lift:
					check( !( lifts & event.sides ), "repeated lift", n );
					lifts |= event.sides;
					break;
				case Plant:
					check( !( arrivals & event.sides ), "repeated touchdown", n );
					accepted = event.sides;
					arrivals |= accepted;
					break;
				case End:
					check( begin >= 0 && end < 0, "unmatched recovery", n );
					end = n;
					destination = prior.xy;
					break;
				default:
					break;
			}
		}
		check( cursor.take( r.changes() ).empty(), "event consumed twice", n );
		if ( begin < 0 || end >= 0 )
			continue;
		for ( int i = 0; i < 2; ++i ) {
			const int k = 11 + 3 * i;
			if ( accepted & ( 1u << i ) ) {
				float near = 1.e5f;
				for ( const auto& p : boot::tread ) {
					const V3 bind{ float( p.x ), i ? p.right : p.left, float( p.z ) };
					auto v = world( r, point( r, k, bind ) );
					if ( v.z < near ) {
						near = v.z;
						plant[i] = { v, bind, true };
					}
				}
			}
			if ( !plant[i].fixed )
				continue;
			const auto material = world( r, point( r, k, plant[i].bind ) );
			gap = std::max( gap, std::abs( material.z - r.supportZ() ) );
			drift = std::max( drift, simd_length( material.xy - plant[i].point.xy ) );
			check( std::isfinite( material.z ) && gap < .16f, "missing received tread", n );
			check( drift < .1f, "world slide after plant", n );
		}
	}
	check( requests == 1 && !r.evading(), "request lifecycle", 509 );
	if ( trial.cancel ) {
		check( begin < 0 && end < 0 && !arrivals, "cancelled movement still landed", 509 );
		return;
	}
	check( begin >= 220 && begin < 320 && end > begin && lifts && arrivals == 3, "incomplete contact path",
		   509 );
	const auto travel = destination - origin;
	const float gained = simd_dot( travel, target );
	const float lateral = simd_dot( travel, V2{ -target.y, target.x } );
	check( gained > 0 && std::abs( lateral ) < gained * .27f, "lost requested direction", end );
	std::printf( "command %u heading %d begin %d end %d travel %.3f lateral %.3f gap %.4f slip %.5f\n",
				 unsigned( trial.kind ), trial.direction, begin, end, gained, lateral, gap, drift );
}
} // namespace
int main() {
	try {
		Study study;
		City city;
		city.stream( {} );
		Cast cast;
		using enum ActionKey;
		run( study, city, cast, { Roll, 0, false } );
		run( study, city, cast, { Roll, 0, true } );
		run( study, city, cast, { Roll, 3, true } );
		run( study, city, cast, { Roll, 6, true } );
		run( study, city, cast, { Step, 5, true } );
		run( study, city, cast, { Roll, 4, true, true } );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
