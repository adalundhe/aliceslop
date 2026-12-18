// Core: what the typed units do to a number.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/Units.hpp"

namespace units = engine::units;

namespace {

// --- Units -------------------------------------------------------------------------------------------------

// The engine test's 405 degrees, which is 45 in a turn and 45 either side of ahead.
struct Angle {
	float angleDeg = 405.f;
};

struct Wrapped {
	float wrap180Deg = 0.f, wrap360Deg = 0.f, radians = 0.f, wrapPiRad = 0.f, wrapTwoPiRad = 0.f;
};

// The engine test's six decibels down, which is half the amplitude.
struct Level {
	float levelDb = -6.f, floorDb = -144.f;
};

struct Gain {
	float linearGain = 0.f, roundTripDb = 0.f;
};

const orra::bench::Bound bound{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/Units.hpp", "Angle wrapping into half-open ranges" )
		.input<Angle>()
		.limit( "angleDeg", -3600., 3600. )
		.answer( []( const Angle& in ) {
			const units::Degrees angle( in.angleDeg );
			const units::Radians turned = angle.toRadians();
			return Wrapped{ angle.wrap180().raw(), angle.wrap360().raw(), turned.raw(), turned.wrapPi().raw(),
							turned.wrapTwoPi().raw() };
		} )
		.sweep( "angleDeg", -720., 720. );

	bind.at( "OrraMetal/Engine/Core/Units.hpp", "Decibel and linear gain conversion with a floor", "Gain" )
		.input<Level>()
		.limit( "levelDb", -400., 60. )
		.limit( "floorDb", -400., 0. )
		.answer( []( const Level& in ) {
			const units::LinearGain gain = units::Decibels( in.levelDb ).toLinearGain();
			return Gain{ gain.raw(), gain.toDecibels( in.floorDb ).raw() };
		} )
		.sweep( "levelDb", -180., 12. );
} };

} // namespace
