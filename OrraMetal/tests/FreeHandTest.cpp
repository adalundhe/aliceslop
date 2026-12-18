#include "Game/Characters/Garments/FreeHand.hpp"
#include "Game/Characters/Garments/PalmSeat.hpp"
#include <array>
#include <cstdio>
#include <limits>

namespace {
using namespace orra;
void require( bool condition, const char* reason ) {
	if ( !condition )
		throw std::logic_error( reason );
}
auto values( const HandKey& h ) {
	std::array<float, 30> row{};
	for ( int i = 0; i < 5; ++i ) {
		row[i] = h.base[i];
		row[5 + i] = h.middle[i];
		row[10 + i] = h.tip[i];
		row[15 + i] = h.spread[i];
		row[20 + i] = h.roll[i];
	}
	row[25] = h.grip;
	row[26] = h.cup;
	row[27] = h.oppose;
	row[28] = h.clear;
	row[29] = h.wrap;
	return row;
}
void wrist( int side ) {
	const auto& raw = OrraGlove::Bones[side][2][1].X;
	const V3 axis = simd_normalize( V3{ float( raw.X ), float( raw.Y ), float( raw.Z ) } );
	auto forearm = simd_matrix4x4( simd_quaternion( 1.17f, simd_normalize( V3{ 1, -2, 1 } ) ) );
	forearm.columns[3] = V4{ 16, -8, 123, 1 };
	for ( auto theta : { -.76f, -.24f, 0.f, .49f, .72f } ) {
		auto hand = simd_mul( forearm, simd_matrix4x4( simd_quaternion( theta, axis ) ) );
		hand.columns[3] = V4{ -1, 12, 80, 1 };
		const float x = digits::extension( side, forearm, hand );
		require( std::abs( x - std::sin( theta ) ) < 2.e-5f, "Signed wrist angle changed with transport" );
	}
}
void freeSweep( int side ) {
	const auto& bind = skeleton::side<FVector>( side );
	const auto axis = ( bind.wrist - bind.elbow ).GetSafeNormal();
	const auto& middle = OrraGlove::Bones[side][2][1];
	const auto ray = ( middle.Head - bind.wrist ).GetSafeNormal();
	const auto across = ( middle.X - ray * ( middle.X | ray ) ).GetSafeNormal();
	const auto source = FQuat( axis, .48 ) * FQuat( across, -.34 );
	auto at = [&]( FQuat q, double share, double height ) {
		return digits::flightWrist( side, q, share, .97, height );
	};
	require( ( at( source, 0., .8 ) - source ).SizeSquared() == 0., "Unclaimed wrist changed" );
	for ( double height : { -.5, .85 } ) {
		auto angle = height > 0 ? digits::handFit.stepHighWristDeg : digits::handFit.stepReachWristDeg;
		auto guide = FQuat( across, -angle * M_PI / 180. ).RotateVector( ray );
		auto end = at( source, 1., height );
		require( ( end.RotateVector( guide ) - axis ).Size() < 1.e-6, "Wrist lost the measured ray" );
		auto prior = source;
		for ( int i = 1; i <= 32; ++i ) {
			const auto share = i / 32.;
			const auto q = at( source, share, height );
			const auto axial = FQuat( axis, -.68 );
			const auto transported = at( axial * source, share, height );
			require( std::abs( q.SizeSquared() - 1. ) < 1.e-8 && ( prior | q ) > .998,
					 "Jump discontinuity in transported wrist" );
			require( std::abs( transported | ( axial * q ) ) > 1. - 1.e-8, "Lost forearm turn" );
			prior = q;
		}
	}
}
void lowReach( int side ) {
	const double sign = side ? -1. : 1.;
	const auto& bind = skeleton::side<FVector>( side );
	const auto arm = ( bind.elbow - bind.shoulder ).GetSafeNormal();
	const auto shaft = ( bind.wrist - bind.elbow ).GetSafeNormal();
	const FQuat elbow = FQuat::FindBetweenNormals( shaft, arm );
	const FQuat source( shaft, -.38 );
	auto solve = [&]( double level, double moving, double exchange, double rate ) {
		return digits::LowWrist{ level, moving, exchange, rate }.aim( side, source, elbow );
	};
	require( ( solve( 0., .8, sign, 1. ) - source ).SizeSquared() == 0., "Gait in a low frame" );
	require( ( solve( .4, 0., sign, 1. ) - source ).SizeSquared() == 0., "Rest claimed on descent" );
	const auto full = solve( 1., 1., sign, 0. );
	const auto half = solve( .5, .5, sign, 0. );
	require( std::abs( full | half ) > 1. - 1.e-8, "Repeated descent share" );
	const auto travel = solve( .5, 1., sign, 0. );
	require( std::abs( travel | FQuat::Slerp( source, full, .5 ) ) > 1. - 1.e-8, "Lost gait handoff" );
	const auto& middle = OrraGlove::Bones[side][2][1];
	const auto ray = ( middle.Head - bind.wrist ).GetSafeNormal();
	const auto across = ( middle.X - ray * ( middle.X | ray ) ).GetSafeNormal();
	auto aligned = [&]( FQuat q, double desired ) {
		const auto aim = FQuat( across, -desired * M_PI / 180. ).RotateVector( ray );
		return ( q.RotateVector( aim ) - shaft ).Size() < 1.e-6;
	};
	require( aligned( full, digits::handFit.lowReachWristDeg ) &&
				 aligned( solve( 1., 1., -sign, 0. ), digits::handFit.lowOuterWristDeg ),
			 "Leading and free arms lost their reach" );
	for ( double slope : { -1., 1. } ) {
		const auto target = solve( 1., 1., sign, slope );
		const double angle = digits::handFit.lowReachWristDeg + slope * digits::handFit.lowTransferDeg;
		require( aligned( target, angle ), "Reversal did not follow low velocity" );
	}
}
void transfer( int side ) {
	namespace pose = resources::DigitPose;
	HandKey authored{};
	digits::offer( authored, pose::Carry.data, pose::Load.data, 1.f, .65f );
	const float sign = side ? 1.f : -1.f;
	const digits::Carriage active{ .8f, 2.3f, .58f, -.21f * sign, .22f * sign };
	const auto read = [&]( float w, float bend, digits::Carriage c ) {
		auto key = authored;
		digits::loose( key, side, w, bend, c );
		return key;
	};
	const auto first = values( authored );
	auto lead = authored, trail = authored;
	digits::inFlight( lead, side, 0.f, .8f, .5f, -.6f );
	require( values( lead ) == first, "Unclaimed step changed the free hand" );
	digits::inFlight( lead, side, 1.f, .1f, .85f, .42f );
	digits::inFlight( trail, side, 1.f, .1f, .4f, -.42f );
	for ( int i = 1; i < 5; ++i )
		require( lead.middle[i] < trail.middle[i], "Lost elbow and travel response" );
	digits::offer( lead, pose::Carry.data, pose::Load.data, 1.f, .65f );
	require( values( lead ) == first, "Step changed an occupied grip" );
	const auto loose = read( 1.f, 0.f, active );
	require( values( read( 0.f, .65f, active ) ) == first, "Listening or full support changed" );
	require( values( loose ) != first, "No free shape" );
	const auto closing = read( 1.f, .48f, active );
	const auto opening = read( 1.f, -.48f, active );
	auto reciprocal = active;
	reciprocal.lateral *= -1.f;
	const auto outward = read( 1.f, 0.f, reciprocal );
	for ( int i = 1; i < 5; ++i ) {
		require( closing.middle[i] > opening.middle[i], "Lost wrist coupling" );
		require( outward.middle[i] < loose.middle[i], "Lost receiving side" );
	}
	require( loose.middle[0] == 0.f && loose.roll[0] == 0.f, "Invented thumb joint" );
	auto carrying = loose;
	digits::passing( carrying, .9f, 1.f );
	digits::passing( carrying, 0.f, 0.f );
	require( values( carrying ) == values( loose ), "Occupied or distant socket affected pose" );
	for ( int turn : { 1, 13, 37, 61, 64 } ) {
		std::array<std::array<float, 30>, 65> outbound;
		for ( int i = 0; i <= turn; ++i ) {
			const float f = i / 64.f;
			auto key = read( f, .42f, active );
			digits::passing( key, f, 0.f );
			for ( auto value : values( key ) )
				require( std::isfinite( value ) && std::abs( value ) <= 1.f, "Free pose out of range" );
			outbound[i] = values( key );
			digits::offer( key, pose::Carry.data, pose::Load.data, 1.f, .65f );
			require( values( key ) == first, "Occupied endpoint retained free shape" );
		}
		for ( int i = turn; i >= 0; --i ) {
			const float f = i / 64.f;
			auto key = read( f, .42f, active );
			digits::passing( key, f, 0.f );
			require( values( key ) == outbound[i], "Interrupted release failed to retrace" );
		}
	}
	HandKey supported = loose, control{};
	digits::offer( supported, digits::rung( side ), 1.f, .7f );
	digits::offer( control, digits::rung( side ), 1.f, .7f );
	require( values( supported ) == values( control ), "Loaded rung retained free shape" );
}
} // namespace
int main() {
	try {
		digits::check();
		digits::checkSeats();
		auto invalid = digits::handFit;
		invalid.foldLeft = {};
		require( !digits::valid( invalid ), "Unresolved left digit pose" );
		invalid = digits::handFit;
		invalid.passing = {};
		require( !digits::valid( invalid ), "Unresolved socket pose" );
		invalid = digits::handFit;
		invalid.socket = 0;
		require( !digits::valid( invalid ), "Zero socket span" );
		invalid = digits::handFit;
		invalid.lowTransferDeg = -1.f;
		require( !digits::valid( invalid ), "Negative low transfer" );
		invalid = digits::handFit;
		invalid.stepHighWristDeg = std::numeric_limits<float>::quiet_NaN();
		require( !digits::valid( invalid ), "Nonfinite wrist offset" );
		invalid = digits::handFit;
		invalid.stepReach = -1.f;
		require( !digits::valid( invalid ), "Reversed flight response" );
		invalid = digits::handFit;
		invalid.descentSeconds = std::numeric_limits<float>::quiet_NaN();
		require( !digits::valid( invalid ), "Nonfinite descent rate" );
		for ( int side : { 0, 1 } ) {
			wrist( side );
			freeSweep( side );
			lowReach( side );
			transfer( side );
		}
		std::puts( "Wrist sign, transfer, receiving side and support isolation passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
