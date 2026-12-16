#include "Combat/UpperReturn.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>

using namespace orra::combat::upper;
namespace {
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
using Fields = std::array<float, 26>;
void equal( Frame a, Frame b ) {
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
		different |= std::abs( rise.shiftCm - release.shiftCm ) > .1f;
		equal( sample( 1 ), apex );
	}
	require( different, "Release is the reversed rise" );
	for ( int i = 0; i <= 1200; ++i ) {
		const float t = i / 1200.f;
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
	require( rejected == 4, "Invalid time reached curve lookup" );
	std::puts( "Upper return   121 samples, 26 channels, 1201 boot checks, 4 invalid times rejected" );
}
