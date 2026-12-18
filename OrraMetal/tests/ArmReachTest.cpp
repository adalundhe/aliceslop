#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/ArmReach.hpp"
#include "Game/Graphs/Generated/FloorTransfer.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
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

void loadedFlight() {
	const auto& p = resources::CarriedReach::Nell.data;
	auto bad = p;
	bad.flightFoldRad = .7f;
	require( !ArmReach::valid( bad ), "excessive elbow turn" );
	bad = p;
	bad.flightClearRad = -.02f;
	require( !ArmReach::valid( bad ), "inverted room" );
	auto flip = []( FVector v ) { return FVector( v.X, -v.Y, v.Z ); };
	auto mirror = [&]( ArmReach::Arc goal ) { return ArmReach::Arc{ flip( goal.hand ), flip( goal.pole ) }; };
	for ( const auto& goal : { ArmReach::Arc{ { 11., 21., 39. }, { -.9, .8, -.5 } },
							   ArmReach::Arc{ { 17., 10., -24. }, { -1.2, .74, -.95 } },
							   ArmReach::Arc{ { 4., 50., 0. }, { -1., .73, -.65 } } } ) {
		for ( int j = -8; j <= 8; ++j ) {
			const FVector direction( std::cos( j * M_PI / 8 ), std::sin( j * M_PI / 8 ), 0. );
			auto last = ArmReach::carry( goal, direction, 1., 1., 1., p );
			double peak = 0.;
			for ( int k = 0; k <= 104; ++k ) {
				const auto frame = graph::FloorTransfer::evaluate( { float( k ) / 104.f, false } );
				const double shift = 1. - frame.lead - frame.trail;
				const auto free = ArmReach::carry( goal, direction, 1., 0., shift, p );
				require( ( free.hand - goal.hand ).SizeSquared() == 0. &&
							 ( free.pole - goal.pole ).SizeSquared() == 0.,
						 "changed unoccupied arm", k );
				const auto loaded = ArmReach::carry( goal, direction, 1., 1., shift, p );
				const auto opposite = ArmReach::carry( mirror( goal ), flip( direction ), -1., 1., shift, p );
				require( ( flip( loaded.hand ) - opposite.hand ).Size() < 1.e-8 &&
							 ( flip( loaded.pole ) - opposite.pole ).Size() < 1.e-8,
						 "asymmetric load convention", k );
				require( std::abs( loaded.hand.Size() - goal.hand.Size() ) < 1.e-8 &&
							 std::abs( ( loaded.pole | loaded.hand ) - ( goal.pole | goal.hand ) ) < 1.e-8,
						 "changed reach or bend plane conditioning", k );
				const double delta = ( loaded.hand - goal.hand ).Size();
				if ( !k || k == 104 ) {
					const auto received = ArmReach::carry( goal, direction, 1., 1., k ? -1. : 1., p );
					require( ( received.hand - loaded.hand ).SizeSquared() == 0., "incomplete support exchange",
							 k );
				}
				peak = std::max( peak, delta );
				require( ( loaded.hand - last.hand ).Size() < 2.1 && ( loaded.pole - last.pole ).Size() < .11,
						 "discontinuous load interpolation", k );
				last = loaded;
			}
			require( peak > 1., "carrying arc was absent" );
		}
	}
}

void foldedReach() {
	const auto& p = resources::CarriedReach::Nell.data;
	auto bad = p;
	bad.spanTurnRad = -1;
	require( !ArmReach::valid( bad ), "inverted pivot" );
	for ( double side : { -1., 1. } ) {
		const FVector shoulder( 2.14, side * 14.44, 93.75 ), elbow( -8.77, side * 35.63, 77.72 ),
			wrist( 2.69, side * 35.46, 57.85 );
		const FVector end( 53.96, -side * 12.32, 13.17 );
		auto pose = [&]( double u, FVector span ) {
			return ArmReach::carriage( shoulder, wrist, span, side, u, p );
		};
		const auto load = end - wrist;
		require( ( pose( 0., load ) | FQuat::Identity ) == 1., "fold overrode stance" );
		auto last = FQuat::Identity;
		for ( int i = 0; i <= 192; ++i ) {
			// Compress, reverse, hold under low headroom and rise fully.
			const double u =
				std::min( { i / 48., 1., std::max( .87, ( 96. - i ) / 32. ), ( 192. - i ) / 48. } );
			const auto turn = pose( u, load );
			auto at = [&]( FVector v ) { return shoulder + turn.RotateVector( v - shoulder ); };
			require( std::abs( ( at( elbow ) - at( wrist ) ).Size() - ( elbow - wrist ).Size() ) < 1.e-7 &&
						 std::abs( ( at( end ) - at( wrist ) ).Size() - load.Size() ) < 1.e-7,
					 "fold changed arm or attachment", i );
			require( ( last | turn ) > .999, "abrupt folded turn", i );
			// The turn shares the shoulder--wrist axis. Measure the actual
			// angle instead of guessing clearance from a nominal dress.
			require( ( at( wrist ) - wrist ).Size() < 1.e-7, "carriage translated wrist", i );
			const auto line = ( shoulder - wrist ).GetSafeNormal();
			auto tangent = [&]( FVector v ) {
				return ( v - line * simd_dot( v.xyz(), line.xyz() ) ).GetSafeNormal();
			};
			const auto a = tangent( load ), b = tangent( at( end ) - wrist );
			const double angle = std::atan2( simd_dot( line.xyz(), simd_cross( a.xyz(), b.xyz() ) ),
											 simd_dot( a.xyz(), b.xyz() ) );
			require( std::abs( angle - side * u * p.spanTurnRad ) < 1.e-7, "wrong carried rotation", i );
			if ( u == 1. )
				require( side * at( end ).Y > 23., "inward span at full compression", i );
			last = turn;
		}
		require( ( last | FQuat::Identity ) == 1., "fold retained at rest" );
		for ( auto q : { pose( 1., {} ), pose( 1., { 0., side, 0. } ),
						 ArmReach::carriage( wrist, wrist, load, side, 1., p ) } )
			require( ( q | FQuat::Identity ) == 1., "unloaded or degenerate arm received carried turn" );
	}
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

// The instantaneous wrist can pass directly through the pole hint. Its
// projection has zero length there. The final task still has a usable
// plane, so both directions of travel must be continuous and reversible.
void shoulderCrossing() {
	for ( double sign : { -1., 1. } ) {
		constexpr double upper = 28.8, fore = 22.94, span = 34.;
		const double onAxis = ( upper * upper - fore * fore + span * span ) / ( 2. * span );
		const double radius = std::sqrt( upper * upper - onAxis * onAxis );
		const FVector hint( 1., 0., 0. );
		const FVector final( 0., 0., 1. );
		const FVector rest( 0., sign, 0. );
		const auto point = [&]( double amount ) {
			const double angle = M_PI * ( amount - .5 );
			const FVector axis( std::cos( angle ), 0., std::sin( angle ) );
			const auto elbow = ArmReach::guide( axis, rest, final, hint, amount );
			require( std::abs( elbow | axis ) < 1.e-7 && std::abs( elbow.Size() - 1. ) < 1.e-7,
					 "invalid swivel" );
			const auto bend = axis * onAxis + elbow * radius;
			require( std::abs( bend.Size() - upper ) < 1.e-7 &&
						 std::abs( ( axis * span - bend ).Size() - fore ) < 1.e-7,
					 "changed arm span" );
			const auto free = ArmReach::guide( axis, rest, final, hint, 0. );
			require( ( free - rest ).Size() < 1.e-8, "idle elbow moved" );
			if ( amount == 1. )
				require( ( elbow - hint ).Size() < 1.e-7, "missed stable target" );
			return bend;
		};
		FVector last = point( 0. );
		for ( int k = 1; k <= 384; ++k ) {
			const double t = ( k <= 192 ? k : 384 - k ) / 192.;
			auto bend = point( t );
			require( ( bend - last ).Size() < .8, "elbow flipped through a straight crossing", k );
			last = bend;
		}
		const auto degenerate = ArmReach::guide( final, rest, final, final, 1. );
		const auto reversed = ArmReach::guide( final, rest, -final, hint, 1. );
		const auto opposed = ArmReach::guide( final, rest, final, -rest, .5 );
		require( ( degenerate - rest ).Size() < 1.e-7 && ( reversed - rest ).Size() < 1.e-7 &&
					 ( opposed - rest ).Size() < 1.e-7,
				 "ambiguous guide reversed elbow" );
	}
}

void localSupport() {
	for ( double sign : { -1., 1. } ) {
		const FVector root{ 3., 16. * sign, 120. }, upper{ -4., 8. * sign, -26. },
			lower{ 11., 4. * sign, -18. };
		const FVector offset{ 22., 3. * sign, -6. };
		const auto flex = FQuat( FVector( 0., 1., 0. ), .37 );
		const ArmReach::Pose arm{ root, root + upper, root + upper + lower, FQuat::Identity, FQuat::Identity,
								  flex };
		auto mark = [&]( const ArmReach::Pose& p ) { return p.tip + p.hand.RotateVector( offset ); };
		auto links = [&]( const ArmReach::Pose& p ) {
			require( ( p.root - root ).Size() < 1.e-7 &&
						 ( p.bend - p.root - p.upper.RotateVector( upper ) ).Size() < 1.e-6 &&
						 ( p.tip - p.bend - p.fore.RotateVector( lower ) ).Size() < 1.e-6,
					 "Support moved a socket" );
			require(
				( p.hand.RotateVector( offset ) - p.fore.RotateVector( flex.RotateVector( offset ) ) ).Size() <
					1.e-6,
				"Support moved wrist bend" );
		};
		// Move an independent sphere into the middle of a forearm
		// and into a palm. Test both sides of approach and release
		// with the same material links as the plane test.
		const FVector away = FVector( 0., 18. * sign, 4. ).GetSafeNormal();
		for ( double advance : { -6., 4. } ) {
			auto previous = arm;
			const auto contact = arm.tip + lower.GetSafeNormal() * advance;
			constexpr double radius = 6., thickness = 2., end = 5.;
			for ( int i = -60; i <= 60; ++i ) {
				const double gap = .05 * std::abs( i ) - 1.5;
				const ArmReach::Ovoid sphere{ contact - away * ( radius + thickness + gap ),
											  FQuat( FVector( 0., 1., 0. ), .81 ),
											  { radius, radius, radius } };
				const auto p = ArmReach::clearBody( arm, sphere, { thickness, thickness, thickness, end } );
				links( p );
				const auto ray = p.tip - p.bend;
				const auto axis = ray.GetSafeNormal();
				const auto at = std::clamp( ( sphere.centre - p.bend ) | axis, 0., ray.Size() + end );
				const auto separation = ( p.bend + axis * at - sphere.centre ).Size() - radius - thickness;
				require( separation >= -1.e-5, "Forearm inside moving sphere", i );
				require( gap < .5 || ( p.tip - arm.tip ).SizeSquared() == 0., "Clear reach moved", i );
				require( ( p.tip - previous.tip ).Size() < .15 && ( p.bend - previous.bend ).Size() < .15,
						 "Moving surface broke joint continuity", i );
				previous = p;
			}
		}
		for ( const FVector normal : { FVector( 0., 0., 1. ), FVector( -.64, -.48 * sign, .60 ) } ) {
			const auto site = mark( arm );
			auto last = arm;
			for ( int i = -90; i <= 90; ++i ) {
				const double h = 1.5 - std::abs( i ) * .05;
				const ArmReach::Plane plane{ normal, ( site | normal ) + h };
				const auto p = ArmReach::support( arm, offset, plane, 1. );
				const auto change = mark( p ) - site;
				const auto gap = ( mark( p ) | normal ) - plane.level - 1.;
				links( p );
				require( gap > -1.e-6 && ( change - normal * ( change | normal ) ).Size() < 1.e-6,
						 "Surface not obeyed", i );
				require( h <= 0. || gap < 1.e-6, "Loose support", i );
				require( h > -2. || change.Size() < 1.e-8, "Quiet reach changed", i );
				require( ( mark( last ) - mark( p ) ).Size() <= .05001 && ( last.bend - p.bend ).Size() < .1,
						 "Support continuity", i );
				last = p;
			}
			links( ArmReach::locate( arm, offset, normal * 400. ) );
			links( ArmReach::locate( arm, offset, root ) );
		}
	}
}

void pivotLine() {
	const auto& c = resources::CarriedReach::Nell.data;
	auto bad = c;
	bad.softRad = bad.fullRad;
	require( !ArmReach::valid( bad ), "Invalid coupling accepted" );
	for ( double sign : { -1., 1. } ) {
		const auto radial = FVector( 12., 5. * sign, -19. ).GetSafeNormal();
		const ArmReach::Mount mount{ FVector( 64., 0., -11. ).GetSafeNormal(), FVector( 11., -3. * sign, -10. ),
									 radial, sign };
		auto angle = [&]( const ArmReach::Pose& p ) {
			return std::acos(
				std::clamp( p.hand.RotateVector( radial ) | ( p.tip - p.bend ).GetSafeNormal(), -1., 1. ) );
		};
		const FVector root{ 1., 7. * sign, 120. }, bend{ -1., 19. * sign, 98. };
		const FVector lower{ 22., 0., 3. };
		const auto arm = FQuat::FindBetweenVectors( radial, lower );
		const ArmReach::Pose base{ root, bend, bend + lower, FQuat::Identity, arm, FQuat::Identity };
		auto previous = base;
		for ( int j = 0; j <= 100; ++j ) {
			const double t = j * .01;
			auto to = ArmReach::around( base, mount, c, t );
			for ( double d : { 0., 40., -9. } ) {
				auto marker = [&]( const ArmReach::Pose& x ) {
					return x.tip + x.hand.RotateVector( mount.offset + mount.axis * d );
				};
				require( ( marker( to ) - marker( base ) ).Size() < 1.e-7, "Held line moved", j );
			}
			require( ( to.bend - to.root - to.upper.RotateVector( bend - root ) ).Size() < 1.e-6 &&
						 ( to.tip - to.bend - to.fore.RotateVector( radial ) * lower.Size() ).Size() < 1.e-6,
					 "Broken arm orbit", j );
			require( ( to.tip - previous.tip ).Size() < .12 && ( to.bend - previous.bend ).Size() < .15,
					 "Arc discontinuity", j );
			previous = to;
		}
		require( angle( previous ) + .12 < angle( base ), "Excess wrist bend" );
		auto quiet = base;
		quiet.hand = arm;
		require( ( ArmReach::around( quiet, mount, c, 1 ).tip - quiet.tip ).Size() < 1.e-8,
				 "Neutral carry moved" );
		// When the reach is exhausted, no pivot has clearance.
		auto straight = base;
		straight.bend = straight.root + FVector( 25., 0, 0 );
		straight.tip = straight.bend + FVector( 22., 0, 0 );
		require( ( ArmReach::around( straight, mount, c, 1 ).tip - straight.tip ).Size() < 1.e-8,
				 "Straight arm lengthened" );
	}
}

void sharedArc() {
	for ( double sign : { -1., 1. } ) {
		const FVector along( 8. * sign, 0., 0. ), across( 0., 4., -2. ), zero{};
		auto same = []( FVector a, FVector b ) { return ( a - b ).Size() < 1.e-7; };
		require( same( ArmReach::combine( along, along, 0. ), along * 1.75 ) &&
					 same( ArmReach::combine( along, along, .5 ), along * 1.875 ) &&
					 same( ArmReach::combine( along, along, 1. ), along * 2. ),
				 "shared wrist motion lost existing support" );
		require( same( ArmReach::combine( across, along, 0. ), across + along ) &&
					 same( ArmReach::combine( along, -along, 0. ), zero ) &&
					 same( ArmReach::combine( zero, zero, 0. ), zero ) &&
					 same( ArmReach::combine( zero, along, 0. ), along ) &&
					 same( ArmReach::combine( along, zero, 0. ), along ),
				 "independent wrist path changed" );
		for ( int j = 0; j <= 64; ++j ) {
			const double t = j / 64.;
			const auto passive = ( along + across ) * ( 1. - t ), task = along * t;
			const auto correction = passive + task - ArmReach::combine( passive, task, 0. );
			require( std::abs( correction | across ) < 1.e-7 && correction.Size() <= .25 * task.Size() + 1.e-7,
					 "lost lateral clearance", j );
		}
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
	loadedFlight();
	foldedReach();
	carriedAxis();
	overlap();
	shoulderCrossing();
	sharedArc();
	pivotLine();
	localSupport();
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
