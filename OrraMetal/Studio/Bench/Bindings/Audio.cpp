// Audio: where a sound is heard to come from.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Audio/HrtfAmbisonics.hpp"

using namespace engine::audio;

namespace {

struct Direction {
	// Straight ahead is 0, and the left is 90.
	float azimuthDeg = 60.f, elevationDeg = 0.f;
};

// One impulse at each ear, a value for each tap of the filter.
struct Ears {
	std::vector<float> left, right;
};

const orra::bench::Bound audio{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Audio/HrtfAmbisonics.hpp", "Minimum-phase HRIR pair by source direction" )
		.config<HrtfAmbisonicsConfig>()
		.input<Direction>()
		.limit( "azimuthDeg", -180., 180. )
		.limit( "elevationDeg", -90., 90. )
		.make( []( const HrtfAmbisonicsConfig& config ) {
			HrtfAmbisonicsDecoder made;
			made.init( config );
			return made;
		} )
		.answer( []( const HrtfAmbisonicsDecoder& decoder, const Direction& in ) {
			const float azimuth = in.azimuthDeg * float( M_PI ) / 180.f, elevation = in.elevationDeg * float( M_PI ) / 180.f;
			Ears out;
			out.left.resize( decoder.tapCount() );
			out.right.resize( decoder.tapCount() );
			decoder.queryDirectHrir( { std::cos( elevation ) * std::cos( azimuth ),
									   std::cos( elevation ) * std::sin( azimuth ), std::sin( elevation ) },
									 out.left.data(), out.right.data() );
			return out;
		} );
} };

} // namespace
