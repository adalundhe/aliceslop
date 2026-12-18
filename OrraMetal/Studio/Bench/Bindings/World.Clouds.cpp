// World: how much light comes through a cloud and off it, what shape its layer has, and the flashes inside a storm.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/Clouds/NubisClouds.hpp"

#include <cmath>
#include <numbers>

using namespace engine::world::clouds;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;

// --- Light in a cloud --------------------------------------------------------------------------------

// A place in a cloud: how much of it lies towards the sun, and the angle between the eye's ray and the sun.
struct Lit {
	float opticalDepth = 1.2f, sunAngleDeg = 8.f;
};

// The functions the cloud kernel shares with the CPU, each by its own name.
struct Energy {
	float henyeyGreenstein = 0.f, dualLobePhase = 0.f, beerLambert = 0.f, powder = 0.f;
	float multiScatterEnergy = 0.f, lightEnergy = 0.f;
};

// --- The layer ---------------------------------------------------------------------------------------

struct Level {
	float heightFrac = .3f;
};
struct Profile {
	float heightGradient = 0.f;
	// The same from the bottom of the layer to its top.
	std::vector<float> byHeight;
};

// --- A storm -----------------------------------------------------------------------------------------

// A flash inside a thunderhead, as the engine's own test sets one off.
struct Storm {
	NubisWeatherPreset preset = NubisWeatherPreset::Superstorm;
	bool strike = false;
	simd_float3 boltPosM{ 4400.f, 0.f, 2400.f }, boltHdrColor{ 18.f, 22.f, 36.f };
	float boltRadiusM = 1600.f, boltIntensity01 = 1.f;
};

struct Sky {
	NubisCloudSystem system;
	bool struck = false;
};

// What the kernel is handed for a frame, of the storm and its flashes.
struct Flashes {
	float timeSec = 0.f;
	uint32_t activeBolts = 0;
	float firstBoltIntensity01 = 0.f;
	bool superstorm = false;
	float coverage = 0.f, precipitation = 0.f, cloudType = 0.f, windSpeedMps = 0.f, windTopShearM = 0.f;
};

const orra::bench::Bound clouds{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/World/Clouds/NubisClouds.hpp";
	const char* shared = "OrraMetal/Engine/World/Clouds/NubisClouds.h";
	bind.at( header, "Cloud phase, powder and multi-scatter energy by sun angle" )
		.also( shared )
		.config<NubisCloudConfig>()
		.input<Lit>()
		.limit( "opticalDepth", 0., 32. )
		.limit( "sunAngleDeg", 0., 180. )
		.answer( []( const Lit& in, const NubisCloudConfig& config ) {
			const float cosTheta = std::cos( in.sunAngleDeg * radians );
			return Energy{ nubisHenyeyGreenstein( cosTheta, kNubisForwardG ),
						   nubisDualLobePhase( cosTheta ),
						   nubisBeerLambert( in.opticalDepth ),
						   nubisPowder( in.opticalDepth ),
						   nubisMultiScatterEnergy( in.opticalDepth, cosTheta, config.powderStrength, config.silverLiningBoost ),
						   nubisLightEnergy( in.opticalDepth, cosTheta, config.powderStrength ) };
		} )
		.sweep( "sunAngleDeg", 0., 180. );

	bind.at( header, "Cloud layer density profile by height and type", "Height profile" )
		.also( shared )
		.config<NubisCloudConfig>()
		.input<Level>()
		.limit( "heightFrac", 0., 1. )
		.answer( []( const Level& in, const NubisCloudConfig& config ) {
			Profile out;
			out.heightGradient = nubisHeightGradient( in.heightFrac, config.cloudType );
			constexpr int steps = 64;
			for ( int i = 0; i <= steps; ++i )
				out.byHeight.push_back( nubisHeightGradient( float( i ) / float( steps ), config.cloudType ) );
			return out;
		} )
		.line( "byHeight", "heightFrac", 0., 1. )
		.sweep( "heightFrac", 0., 1. );

	bind.at( header, "Weather presets and lightning flash decay in a storm", "Lightning" )
		.config<NubisCloudConfig>()
		.input<Storm>()
		.limit( "boltPosM", -100000., 100000. )
		.limit( "boltHdrColor", 0., 100. )
		.limit( "boltRadiusM", 0., 20000. )
		.limit( "boltIntensity01", 0., 1. )
		.make( []( const NubisCloudConfig& config, const Storm& in ) {
			Sky made;
			made.system.config() = config;
			made.system.applyPreset( in.preset );
			return made;
		} )
		.step( []( Sky& sky, const Storm& in, float dt ) {
			if ( in.strike && !sky.struck )
				(void)sky.system.addLightningBolt( in.boltPosM, in.boltRadiusM, in.boltHdrColor, in.boltIntensity01 );
			sky.struck = in.strike;
			sky.system.tick( dt );
		} )
		// By value, a call has its own copy: making a frame's parameters moves the system on by a frame.
		.answer( []( Sky sky ) {
			const NubisCloudConfig& now = sky.system.config();
			const NubisParams frame = sky.system.makeFrameParams( NubisCameraFrame{}, NubisLightingState{} );
			return Flashes{ sky.system.currentTimeSec(), sky.system.lightningCount(), frame.bolts[0].colorIntensity.w,
							( frame.frameAndFlags.w & kNubisFlagSuperstorm ) != 0u, now.coverage, now.precipitation,
							now.cloudType, now.windSpeedMps, now.windTopShearM };
		} )
		.over( "strike", { { 0., 0. }, { .5, 1. }, { .6, 0. }, { 1.5, 1. }, { 1.6, 0. }, { 1.7, 1. }, { 1.8, 0. } } )
		.during( 3., 60. );
} };

} // namespace
