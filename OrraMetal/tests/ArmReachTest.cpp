#include "Rig.hpp"
#include "ArmReach.hpp"
#include "Cast.hpp"
#include "City.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
void require( bool ok, const char* message, int t = 0 ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( t ) );
}

void carriedAxis() {
	// The same motion with mirror grips and an independent bend plane.
	const FVector axis( 0, 0, 1 ), grip( .8, 0, .6 );
	const FQuat bend( { 0, 1, 0 }, 1.13 );
	for ( double side : { -1., 1. } ) {
		const double bound = 1.41 * side;
		FVector last{};
		for ( int i = -64; i <= 64; ++i ) {
			const FQuat sweep( axis, side * ( M_PI + i * .01 ) );
			const auto target = ( bend * sweep ).RotateVector( grip );
			for ( double w : { 0., .26, .7, 1. } ) {
				const FQuat bias( axis, side * .39 );
				const auto chain = bend * bias;
				auto arm = chain;
				auto hand = bias.Inverse() * sweep;
				auto before = hand;
				ArmReach::align( grip, axis, arm, hand, w, bound );
				const auto actual = ( arm * hand ).RotateVector( grip );
				require( ( actual - target ).Size() < 1.e-7, "attachment drift", i );
				require( ( arm.RotateVector( axis ) - bend.RotateVector( axis ) ).Size() < 1.e-7,
						 "elbow displaced", i );
				if ( w == 0 )
					require( ( arm | chain ) > .999999999 && ( hand | before ) > .999999999,
							 "inactive carry changed", i );
				if ( w == 1 ) {
					const auto radial = arm.RotateVector( grip );
					if ( i > -64 )
						require( ( radial - last ).Size() < .02, "radius changed side", i );
					last = radial;
					const auto axial = bend.Inverse() * arm;
					require( ( axial | FQuat( axis, bound ) ) > .999999, "wrong winding", i );
				}
			}
		}
	}
}

// Independent lengths, mirrored bases, and opposite quaternion signs.
// A position blend would shorten these links in the middle of the arc.
void overlap() {
	for ( double side : { -1., 1. } ) {
		const ArmReach::Pivots bind{ { 0, 0, 0 }, { 0, 4 * side, -24 }, { 11, 6 * side, -44 } };
		auto pose = [&]( double sign ) {
			const FVector root{ 4., sign * side * 9., 112. };
			const FQuat upper( { 0., 1., 0. }, .8 * sign );
			const auto fore = upper * FQuat( { 1., 0., 0. }, .61 * sign * side );
			const auto hand = fore * FQuat( { 0., 0., 1. }, .38 * sign );
			const auto bend = root + upper.RotateVector( bind.hinge - bind.upper );
			const auto tip = bend + fore.RotateVector( bind.wrist - bind.hinge );
			return ArmReach::Pose{ root, bend, tip, upper, fore, hand };
		};
		auto from = pose( -1. ), to = pose( 1. );
		auto mirror = to;
		mirror.upper = mirror.upper * -1.;
		mirror.hand = mirror.hand * -1.;
		auto last = from;
		for ( int i = 0; i <= 30; ++i ) {
			const auto current = from.toward( to, bind, i / 30. );
			const auto other = from.toward( mirror, bind, i / 30. );
			require( std::abs( ( current.bend - current.root ).Size() - ( bind.hinge - bind.upper ).Size() ) <
							 1.e-7 &&
						 std::abs( ( current.tip - current.bend ).Size() -
								   ( bind.wrist - bind.hinge ).Size() ) < 1.e-7,
					 "changed segment length", i );
			require( ( other.tip - current.tip ).Size() < 1.e-7 &&
						 std::abs( other.hand | current.hand ) > .9999999,
					 "opposite sign altered pose", i );
			require( std::abs( last.upper | current.upper ) > .999 &&
						 std::abs( last.hand | current.hand ) > .997,
					 "discontinuous rotation", i );
			last = current;
		}
		require( ( to.tip - last.tip ).Size() < 1.e-7, "last sample missed destination" );
	}
}

void directions() {
	// An alternate chain in another plane with a tighter envelope.
	const ArmReach reach{ .42, .65, .29, .09 };
	const FVector forward( 0, 0, 1 ), lateral( 1, 0, 0 );
	const FQuat quiet( lateral, .16 );
	require( ( reach.orient( quiet, forward, forward, 1. ) | quiet ) > .99999999, "quiet wrist changed" );
	const FQuat extreme( lateral, 1.5 );
	require( ( reach.orient( extreme, forward, forward, 0. ) | extreme ) > .99999999,
			 "inactive reach changed" );
	const FQuat left( lateral, M_PI - .001 ), right( lateral, M_PI + .001 );
	auto midpoint = [&]( FQuat q ) { return ArmReach::turn( FQuat::Identity, q, lateral, .5 ); };
	require( ( midpoint( left ) | midpoint( right ) ) > .99999 &&
				 ( midpoint( left ) | midpoint( left * -1. ) ) > .99999,
			 "reversed turn at opposition or sign swap" );
	for ( double side : { -1., 1. } ) {
		auto pole = reach.pole( forward, lateral, FVector( 0, side, 0 ), 1. );
		require( side * pole.Y < -.4 && std::abs( pole.Z ) < 1.e-8 && std::abs( pole.Size() - 1. ) < 1.e-8,
				 "mirrored pole" );
		auto opposed = reach.pole( forward, lateral, lateral, 1. );
		require( opposed.X > .99, "crossed the inward branch" );
		FQuat swing( lateral, side * 1.5 );
		auto turned = reach.orient( swing, forward, forward, 1. );
		const double angle = std::acos( std::clamp( forward | turned.RotateVector( forward ), -1., 1. ) );
		require( angle >= .29 && angle <= .381, "wrist limit" );
	}
}

constexpr V3 shoulder{ -1, -15.75f, 135.6f }, elbow{ -3.88f, -21.915f, 107.7f },
	wrist{ 8.015f, -26.673f, 88.668f };
V3 point( M4 m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz;
}
float angle( V3 u, V3 v ) {
	return std::atan2( simd_length( simd_cross( u, v ) ), simd_dot( u, v ) ) * float( 180. / M_PI );
}
struct Trace {
	float arm = 0, root = 0;
	float bend = 0, turn = 0, speed = 0, drift = 0, elbowAngle = 0, travel = 0, curlMin = 999, curlMax = 0;
	void add( const Rig& rig, const Rig& previous, int t, bool interrupted = false ) {
		auto w = point( rig.bones[5], wrist ), e = point( rig.bones[4], elbow ),
			 s = point( rig.bones[3], shoulder );
		const V3 aim = simd_mul( rig.bones[5], simd_make_float4( wrist - elbow, 0.f ) ).xyz;
		auto hand = simd_quaternion( rig.bones[5] ), before = simd_quaternion( previous.bones[5] );
		float rotation = 2.f *
						 std::acos( std::min( 1.f, std::abs( simd_dot( hand.vector, before.vector ) ) ) ) *
						 float( 180. / M_PI );
		require( std::isfinite( simd_length( w + e + s + aim ) + rotation ), "non-finite wrist", t );
		bend = std::max( bend, angle( aim, w - e ) );
		turn = std::max( turn, rotation );
		speed = std::max( speed, simd_distance( rig.digitCm( 0, 1, 3 ), previous.digitCm( 0, 1, 3 ) ) );
		const auto tip = []( const Rig& actor ) {
			return actor.digitCm( 0, 1, 3 ) - point( actor.bones[3], shoulder );
		};
		arm = std::max( arm, simd_distance( tip( rig ), tip( previous ) ) );
		root = std::max( root, simd_distance( point( rig.bones[0], V3{ 0, 0, 90 } ),
											  point( previous.bones[0], V3{ 0, 0, 90 } ) ) );
		drift = std::max( { drift, simd_distance( w, point( rig.bones[4], wrist ) ),
							simd_distance( e, point( rig.bones[3], elbow ) ) } );
		elbowAngle = std::max( elbowAngle, angle( e - s, w - e ) );
		travel = std::max( travel, w.z );
		if ( ( t >= 1020 && t <= 1160 ) || interrupted ) {
			const auto p = [&]( int j ) { return rig.digitCm( 0, 4, j ); };
			const auto curl = angle( p( 1 ) - p( 0 ), p( 2 ) - p( 1 ) );
			curlMin = std::min( curlMin, curl );
			curlMax = std::max( curlMax, curl );
		}
	}
	void report( int t ) const {
		printf( "start %d swing %.3f turn %.3f tip %.3f arm %.3f pelvis %.3f drift %.6f elbow %.3f high %.2f "
				"little PIP %.2f..%.2f\n",
				t, bend, turn, speed, arm, root, drift, elbowAngle, travel, curlMin, curlMax );
	}
};

void interrupt( Rig rig, const City& city, const Cast& cast, int start, int variation = 0 ) {
	Trace trace;
	auto replay = rig;
	for ( int i = 1; i <= 196; ++i ) {
		V2 wish{};
		Perception cue{};
		if ( i <= 58 ) {
			if ( variation == 2 ) {
				cue.target = 21;
				cue.markCm = { 310, -88, 160 };
				cue.fixed = true;
				cue.interest = 1;
			} else {
				wish = variation && i > 17 ? V2{ -.68f, -.41f } : V2{ .84f, .16f };
			}
		}
		auto previous = rig;
		rig.stepTick( wish, false, city, cast, false, false, cue );
		replay.stepTick( wish, false, city, cast, false, false, cue );
		require( rig.digest() == replay.digest(), "replay divergence", start + i );
		trace.add( rig, previous, start + i, true );
	}
	printf( "mode %d ", variation );
	trace.report( start );
	require( trace.turn < 8.f && trace.arm < 3.65f, "interrupted snap", start );
	require( trace.drift < .01f && point( rig.bones[5], wrist ).z < 118.f, "broken handoff", start );
}
} // namespace
int main() {
	carriedAxis();
	overlap();
	directions();
	orra::City city;
	city.stream( orra::V3{} );
	orra::Cast cast;
	orra::Rig rig;
	Trace trace;
	for ( int t = 1; t <= 1376; ++t ) {
		auto previous = rig;
		rig.stepTick( {}, false, city, cast );
		if ( t >= 908 )
			trace.add( rig, previous, t );
		if ( t == 1012 || t == 1096 || t == 1166 )
			interrupt( rig, city, cast, t );
		if ( t == 1096 ) {
			interrupt( rig, city, cast, t, 1 );
			interrupt( rig, city, cast, t, 2 );
		}
	}
	trace.report( 0 );
	require( trace.drift < .01f && trace.travel > 136.f && trace.elbowAngle < 145.f, "arm sockets or reach" );
	require( trace.bend < 40.f && trace.turn < 3.f && trace.speed < 1.30f, "snapped wrist" );
	require( trace.curlMax - trace.curlMin > 5.f, "rigid little finger" );
	return 0;
}
