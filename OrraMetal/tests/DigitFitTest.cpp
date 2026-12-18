#include "Game/Characters/Garments/PalmSeat.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace {
using namespace orra;
void require( bool x, const char* message ) {
	if ( !x )
		throw std::logic_error( message );
}
auto channels( const HandKey& a ) {
	std::array<float, 30> result{};
	for ( int d = 0; d < 5; ++d ) {
		result[5 * d] = a.base[d];
		result[5 * d + 1] = a.middle[d];
		result[5 * d + 2] = a.tip[d];
		result[5 * d + 3] = a.spread[d];
		result[5 * d + 4] = a.roll[d];
	}
	result[25] = a.grip;
	result[26] = a.cup;
	result[27] = a.oppose;
	result[28] = a.clear;
	result[29] = a.wrap;
	return result;
}
void validateProfiles() {
	digits::check();
	digits::checkSeats();
	auto arc = digits::roll( 1 );
	arc.turnRad = std::numeric_limits<float>::quiet_NaN();
	require( !digits::valid( arc ), "Nonfinite support rotation" );
	arc = digits::roll( 1 );
	arc.middleOpen = 1.1f;
	require( !digits::valid( arc ), "Finger release extrapolation" );
	arc = digits::roll( 0 );
	arc.orbitRad = 1.31f;
	require( !digits::valid( arc ), "Unbounded elbow orbit" );
	for ( int side = 0; side < 2; ++side ) {
		auto turn = [&]( double room, double t ) { return digits::passage( side, room, 29., 23., t ); };
		const double inward = turn( 19., 1. );
		require( turn( 19., 0. ) == 0. && turn( 52., 1. ) == 0. && turn( 110., 1. ) == 0.,
				 "Unoccupied passage claimed" );
		require( ( side ? inward < 0 : inward > 0 ) && std::abs( turn( 32., 1. ) ) < std::abs( inward ),
				 "Post side or clearance" );
		require( std::abs( turn( 23., 1. ) - turn( 23.01, 1. ) ) < 1.e-6 &&
					 std::abs( turn( 51.99, 1. ) ) < 1.e-6,
				 "Post entry kink" );
	}
	for ( int side = 0; side < 2; ++side ) {
		HandKey held{};
		digits::offer( held, digits::rung( side ), 1.f, 1.f );
		auto key = held;
		digits::unhook( key, side, 0.f );
		require( channels( key ) == channels( held ), "Premature unhook" );
		digits::unhook( key, side, 1.f );
		require( key.base[3] == held.base[3] && key.tip[3] == held.tip[3], "Lost bearing" );
		require( ( channels( key ) != channels( held ) ) == bool( side ), "Lost finger ownership" );
	}
	auto blank = resources::DigitPose::Load.data;
	blank.ring.y = std::numeric_limits<float>::quiet_NaN();
	require( !digits::valid( blank ), "Nonfinite fold" );
	blank = resources::DigitPose::Load.data;
	blank.thumb.y = .5f;
	require( !digits::valid( blank ), "Authored an absent joint" );
	blank = resources::DigitPose::Load.data;
	blank.thumbFan.z = 1.1f;
	require( !digits::valid( blank ), "Nonmonotone ownership" );
	auto lost = digits::seat( 0, false );
	lost.nearPose = {};
	require( !digits::valid( lost ), "Unresolved palm key" );
	lost = digits::seat( 1, true );
	lost.wristCm.z = 0.f;
	require( !digits::valid( lost ), "Lost wrist offset" );
	lost = digits::seat( 1, true );
	lost.lowOrbit = -.01f;
	require( !digits::valid( lost ), "Reversed elbow orbit" );
	lost.lowOrbit = std::numeric_limits<float>::quiet_NaN();
	require( !digits::valid( lost ), "Nonfinite elbow orbit" );
	lost.lowOrbit = 1.01f;
	require( !digits::valid( lost ), "Orbit beyond the hinge guide" );
	lost = digits::rung( 0 );
	lost.pressure = 0.f;
	require( !digits::valid( lost ), "Missing load range" );
	lost = digits::rung( 1 );
	lost.turn = std::numeric_limits<float>::infinity();
	require( !digits::valid( lost ), "Nonfinite seat heading" );
}
void transition( const auto& install ) {
	HandKey opened{};
	opened.clear = .32f;
	opened.oppose = -.29f;
	opened.wrap = .16f;
	opened.middle[2] = -.72f;
	opened.tip[1] = -.15f;
	auto at = [&]( float t, float p ) {
		auto a = opened;
		install( a, t, p );
		return channels( a );
	};
	auto first = channels( opened );
	require( at( 0, 1 ) == first && at( -1, .5f ) == first, "Free hand changed" );
	require( at( 1, 1 ) != at( 1, 0 ), "Load has no effect" );
	require( at( 1, -2 ) == at( 1, 0 ) && at( 2, 2 ) == at( 1, 1 ), "Unbounded demand" );
	for ( float p : { 0.f, .5f, 1.f } ) {
		auto prior = first, goal = at( 1, p );
		for ( unsigned i = 1; i <= 64; ++i ) {
			const float t = float( i ) / 64;
			const auto x = at( t, p );
			auto again = at( t, p );
			require( x == again, "Stateful projection" );
			for ( unsigned n = 0; n < x.size(); ++n ) {
				const float u = x[n], change = u - prior[n], span = goal[n] - first[n];
				require( std::isfinite( u ) && std::abs( u ) <= 1.f, "Unbounded channel" );
				require( span * change >= -1.e-7f, "Reversed digit on transfer" );
				require( std::abs( change ) <= 1.76f * std::abs( span ) / 64.f + 1.e-6f, "Step too large" );
			}
			prior = x;
		}
		require( prior == goal && at( 0, p ) == first, "Missed endpoint" );
		// Release the hand at several points during admission. Each
		// reversal has to visit the same samples in the opposite order.
		for ( int reverse : { 1, 9, 27, 43, 62, 64 } ) {
			std::array<decltype( first ), 65> forward;
			for ( int a = 0; a <= reverse; ++a )
				forward[a] = at( float( a ) / 64, p );
			for ( int a = reverse; a >= 0; --a ) {
				const auto released = at( float( a ) / 64, p );
				require( released == forward[a], "Interrupted path retained state" );
				for ( unsigned channel = 0; channel < released.size(); ++channel )
					require( ( released[channel] - first[channel] ) *
									 ( forward[reverse][channel] - released[channel] ) >=
								 -1.e-6f,
							 "Release overshoot" );
			}
			require( at( 0, p ) == first, "Interrupted hand stuck" );
		}
	}
}
} // namespace
int main() {
	try {
		validateProfiles();
		transition( []( HandKey& k, float w, float p ) {
			digits::offer( k, orra::resources::DigitPose::Carry.data, orra::resources::DigitPose::Load.data, w,
						   p );
		} );
		for ( int side : { 0, 1 } )
			for ( const auto& profile :
				  { digits::seat( side, false ), digits::seat( side, true ), digits::rung( side ) } ) {
				transition( [&]( HandKey& k, float w, float p ) { digits::offer( k, profile, w, p ); } );
			}
		for ( int i : { 0, 1 } ) {
			HandKey grasp{};
			digits::offer( grasp, digits::rung( i ), 1.f, 0.f );
			auto keys = channels( grasp );
			std::array<decltype( keys ), 65> toward;
			for ( int j = 0; j <= 64; ++j ) {
				auto current = grasp;
				digits::withdraw( current, i, float( j ) / 64 );
				toward[j] = channels( current );
			}
			require( toward.front() == keys && toward.back() != keys, "Stationary or missed release" );
			for ( int turn : { 1, 8, 37, 64 } ) {
				for ( int j = turn; j >= 0; --j ) {
					auto current = grasp;
					digits::withdraw( current, i, float( j ) / 64 );
					require( channels( current ) == toward[j], "Irreversible changes in free fingers" );
					if ( j )
						for ( unsigned k = 0; k < keys.size(); ++k )
							require( ( toward[j][k] - toward[j - 1][k] ) * ( toward[64][k] - keys[k] ) >=
										 -1.e-7f,
									 "Abrupt direction change" );
				}
			}
		}
		std::puts( "Digit ownership, pressure, range, recovery and resource rejection passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
