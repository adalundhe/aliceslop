#include "Game/Combat/UpperReturn.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>

using namespace orra::combat::upper;
namespace {
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
template <typename T> void equal( T a, T b ) {
	using Fields = std::array<float, sizeof( T ) / sizeof( float )>;
	const auto x = std::bit_cast<Fields>( a ), y = std::bit_cast<Fields>( b );
	for ( unsigned i = 0; i < x.size(); ++i )
		require( std::abs( x[i] - y[i] ) < .0001f, "Curve channel lost, swapped or nonfinite" );
}
} // namespace
int main() {
	// One independently sampled descent joins the same crest and starts
	// from the same rest. A held pose is a read-only operation.
	equal( sample( 0 ), Frame{} );
	equal( sample( 0, 1 ), Frame{} );
	equal( sample( 1 ), sample( 1, 1 ) );
	equal( ready( 0 ), Partner{} );
	equal( ready( 0, 1 ), Partner{} );
	equal( ready( 1 ), ready( 1, 1 ) );
	equal( collected( 0 ), Collection{} );
	const auto held = collected( 1 );
	equal( collected( 2 ), held );
	equal( collected( -1 ), Collection{} );
	const auto& lesson = orra::resources::NellCollect::all;
	static_assert( std::size( lesson ) == 121 );
	for ( unsigned i = 0; i < std::size( lesson ); ++i ) {
		equal( collected( float( i ) / 120.f ), lesson[i].data );
		equal( collected( 1 ), held );
	}
	const auto gathering = collected( .5f );
	require( gathering.littleMiddle > gathering.indexMiddle && gathering.thumbWrap < gathering.ringMiddle &&
				 held.cup > 0.f && held.thumbOppose > 0.f && held.releaseGrip < 0.f &&
				 held.carryForwardCm < 0.f && held.supportHeightCm > 0.f,
			 "Missing thumb, stagger or independent arm settle" );
	const auto hands = ready( 1 );
	require( hands.gather == 1 && hands.rightTurnDeg < 0 && hands.leftTurnDeg > 0 && hands.quietGrip > 0 &&
				 hands.quietGrip < hands.firmGrip && hands.leftWidthCm < 0 && hands.rightWidthCm > 0,
			 "Lost the leading shoulder or opposite hand" );
	bool overlap = false;
	auto apex = sample( 1 );
	require( apex.stepBackCm > 0 && apex.stepOpenCm > 0 && apex.sinkCm > 0 &&
				 apex.leftRiseCm > apex.rightRiseCm && apex.highCollarCm > apex.openCollarCm,
			 "No distinct hand goals, transfer or opening" );
	require( !apex.flightCm && !apex.pitchDeg, "Held boot still in flight" );
	bool different = false;
	for ( int i = 0; i <= 60; ++i ) {
		float phase = i / 60.f;
		auto rise = sample( phase ), release = sample( phase, 1 );
		equal( rise, track[i].data );
		equal( release, track[120 - i].data );
		const auto& other = orra::resources::NellReady::all;
		const auto in = ready( phase ), out = ready( phase, 1 );
		equal( in, other[i].data );
		equal( out, other[120 - i].data );
		overlap |= std::abs( in.gather - out.gather ) > .12f;
		equal( ready( 1 ), hands );
		different |= std::abs( rise.shiftCm - release.shiftCm ) > .1f;
		equal( sample( 1 ), apex );
	}
	require( overlap, "Opposite hand mirrored its rise" );
	require( different, "Release is the reversed rise" );
	for ( int i = 0; i <= 1200; ++i ) {
		const float t = i / 1200.f;
		const auto fold = collected( t );
		for ( float f :
			  { fold.cup,		  fold.thumbRoot,	 fold.thumbEnd,		fold.thumbWrap,	  fold.thumbClear,
				fold.thumbOppose, fold.thumbFan,	 fold.indexBase,	fold.indexMiddle, fold.indexEnd,
				fold.middleBase,  fold.middleMiddle, fold.middleEnd,	fold.ringBase,	  fold.ringMiddle,
				fold.ringEnd,	  fold.littleBase,	 fold.littleMiddle, fold.littleEnd,	  fold.indexRoll,
				fold.middleRoll,  fold.ringRoll,	 fold.littleRoll } )
			require( f >= 0.f && f <= 1.f, "Invalid curled finger control" );
		for ( float exit : { 0.f, .5f, 1.f } ) {
			const auto quiet = ready( t, exit );
			require( quiet.gather >= 0 && quiet.gather <= 1 && quiet.quietGrip >= 0 && quiet.quietGrip <= 1 &&
						 quiet.firmGrip >= 0 && quiet.firmGrip <= 1,
					 "Invalid hand recruitment" );
		}
		auto pose = sample( t < .5f ? 2 * t : 2 * ( 1 - t ), t > .5f );
		require( pose.flightCm >= -.0001f, "Negative foot clearance" );
		if ( pose.flightCm < .01f ) {
			const bool home = std::abs( pose.stepBackCm ) < .0001f;
			const auto endpoint = home ? Frame{} : apex;
			require( std::abs( pose.stepBackCm - endpoint.stepBackCm ) < .0001f &&
						 std::abs( pose.stepOpenCm - endpoint.stepOpenCm ) < .0001f &&
						 std::abs( pose.stepTurnDeg - endpoint.stepTurnDeg ) < .0001f,
					 "Changing a planted boot mark" );
		}
	}
	unsigned rejected = 0;
	for ( float value : { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() } ) {
		try {
			sample( value );
		} catch ( const std::invalid_argument& ) {
			++rejected;
		}
		try {
			sample( .5f, value );
		} catch ( const std::invalid_argument& ) {
			++rejected;
		}
	}
	for ( float value : { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() } ) {
		try {
			collected( value );
		} catch ( const std::invalid_argument& ) {
			++rejected;
		}
		try {
			ready( value );
		} catch ( const std::invalid_argument& ) {
			++rejected;
		}
		try {
			ready( .5f, value );
		} catch ( const std::invalid_argument& ) {
			++rejected;
		}
	}
	require( rejected == 10, "Invalid time reached curve lookup" );
	std::puts( "Upper return   121 samples, 26 + 17 + 34 channels, 1201 boot and finger checks, 10 invalid "
			   "times rejected" );
}
