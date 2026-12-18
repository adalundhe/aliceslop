// Platform: how far the game steps its refresh rate and quality down when the machine runs hot or a frame runs long,
// and which of two saves made apart wins. The hardware codec needs Objective-C and the machine's own encoder, and the
// governor's reading of the machine's thermal state is left out: here the state is an input.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Platform/MediaCodecAndPlatformServices.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

using namespace engine::platform;

namespace {

// --- The governor -------------------------------------------------------------------------------------

// What the machine reports each frame: how long the frame took, how hot it is, and whether it runs on its battery.
struct Load {
	float frameTimeMs = 7.f;
	ThermalStateLevel thermalState = kThermalNominal;
	bool onBattery = false;
};

// The budget the governor sets, and what it keeps to decide the next one.
struct Governed {
	PlatformQualityBudget budget{};
	ThermalStateLevel activeQualityTier = kThermalNominal;
	float filteredFrameTimeMs = 0.f;
	double recoveryAccumulatedSec = 0.;
	uint64_t stepDownCount = 0, stepUpCount = 0;
};

// --- Two saves made apart -----------------------------------------------------------------------------

// Both devices began from one save (peer 1, revision 1). Apart, the local device (peer 1) saved so many times more and
// the remote one (peer 2) so many; each save claims its progress. The engine test's bytes, and one bit of the
// remote's may be damaged on the way. Without a policy of its own the config's is used.
struct Saves {
	uint32_t localSaves = 1, remoteSaves = 1;
	uint64_t localProgress = 420, remoteProgress = 850;
	uint64_t localTimestampSec = 1000, remoteTimestampSec = 900;
	bool overridePolicy = true;
	CloudConflictPolicy policy = CloudConflictPolicy::KeepHigherProgress;
	bool remoteDamaged = false;
};

const std::array<uint8_t, 16> baseBytes{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
const std::array<uint8_t, 16> localBytes{ 1, 2, 3, 4, 99, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
const std::array<uint8_t, 16> remoteBytes{ 1, 2, 3, 4, 5, 6, 7, 8, 77, 10, 11, 12, 13, 14, 15, 16 };

const orra::bench::Bound platform{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/Platform/MediaCodecAndPlatformServices.hpp";

	bind.at( header, "Thermal and frame-time refresh rate governor" )
		.config<MediaCodecAndPlatformServicesConfig>()
		.input<Load>()
		.limit( "frameTimeMs", 0., 100. )
		.make( []( const MediaCodecAndPlatformServicesConfig& config ) {
			return std::make_unique<ThermalAndProMotionGovernor>( config );
		} )
		.step( []( ThermalAndProMotionGovernor& governor, const Load& in, float dt ) {
			Governed out;
			out.budget = governor.update( in.thermalState, in.onBattery, in.frameTimeMs, double( dt ) );
			out.activeQualityTier = governor.activeQualityTier();
			out.filteredFrameTimeMs = governor.filteredFrameTimeMs();
			out.recoveryAccumulatedSec = governor.recoveryAccumulatedSec();
			out.stepDownCount = governor.stepDownCount();
			out.stepUpCount = governor.stepUpCount();
			return out;
		} )
		// A heavy scene from 2 to 5 s, then light frames again; the machine runs hot from 12 to 13 s.
		.over( "frameTimeMs", { { 0., 7. }, { 2., 7. }, { 2., 13. }, { 5., 13. }, { 5., 7. } } )
		.over( "thermalState", { { 0., 0. }, { 12., 0. }, { 12., 2. }, { 13., 2. }, { 13., 0. } } )
		.during( 16., 60. );

	bind.at( header, "Vector-clock resolution of two saves made apart", "CloudSave" )
		.config<MediaCodecAndPlatformServicesConfig>()
		.input<Saves>()
		.limit( "localSaves", 0, 100 )
		.limit( "remoteSaves", 0, 100 )
		.limit( "localProgress", 0, 100000 )
		.limit( "remoteProgress", 0, 100000 )
		.make( []( const MediaCodecAndPlatformServicesConfig& config ) { return CloudSaveConflictResolver( config ); } )
		.answer( []( const CloudSaveConflictResolver& resolver, const Saves& in ) {
			CloudSaveRecordView base{};
			base.authorPeerId = 1u;
			base.timestampUnixSec = 800u;
			base.progressScore = 100u;
			(void)vectorClockSetRevision( base.clock, 1u, 1u );
			base.payload = baseBytes;
			base.sealIntegrity();

			CloudSaveRecordView local = base;
			for ( uint32_t each = 0; each < in.localSaves; ++each )
				(void)vectorClockIncrement( local.clock, 1u );
			local.progressScore = in.localProgress;
			local.timestampUnixSec = in.localTimestampSec;
			local.payload = in.localSaves ? std::span<const uint8_t>( localBytes ) : std::span<const uint8_t>( baseBytes );
			local.sealIntegrity();

			CloudSaveRecordView remote = base;
			remote.authorPeerId = in.remoteSaves ? 2u : 1u;
			for ( uint32_t each = 0; each < in.remoteSaves; ++each )
				(void)vectorClockIncrement( remote.clock, 2u );
			remote.progressScore = in.remoteProgress;
			remote.timestampUnixSec = in.remoteTimestampSec;
			remote.payload = in.remoteSaves ? std::span<const uint8_t>( remoteBytes ) : std::span<const uint8_t>( baseBytes );
			remote.sealIntegrity();
			// The digest was sealed over the bytes that were sent; one bit of them changes after.
			std::array<uint8_t, 16> damaged = in.remoteSaves ? remoteBytes : baseBytes;
			if ( in.remoteDamaged ) {
				damaged[7] ^= 1u;
				remote.payload = damaged;
			}
			return resolver.resolve3Way( &base, local, remote,
										 in.overridePolicy ? std::optional<CloudConflictPolicy>( in.policy ) : std::nullopt );
		} )
		.sweep( "remoteProgress", 0, 1000 );
} };

} // namespace
