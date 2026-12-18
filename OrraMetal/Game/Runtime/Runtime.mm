#import <AppKit/AppKit.h>
#import <GameController/GameController.h>
#import <CoreHaptics/CoreHaptics.h>
#import <MetalKit/MetalKit.h>
#import <ImageIO/ImageIO.h>
#import <QuartzCore/QuartzCore.h>
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/SceneCamera.hpp"
#include "Game/Characters/Nell/FilmTracks.h"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Garments/FibreDensity.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/LashGroom.hpp"
#include "Game/Characters/Nell/FineGroom.hpp"
#include "Game/Characters/Nell/Ornament.hpp"
#include "Game/City/LiveSurface.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/Characters/Locomotion/Guidance.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Combat/ImpactLog.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Runtime/MetalPipelines.hpp"
#include "Game/Runtime/GlassArchive.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Engine/Telemetry/Frontier/FramePassTelemetryAndSceneHost.hpp"
#include "Engine/Diagnostics/BenchmarkBaselineStore.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Runtime/Residency.hpp"
#include "Game/Characters/Nell/PlayerSchedule.hpp"
#include "Game/Lighting/Daylight.hpp"
#include "Game/Characters/Nell/EyeField.hpp"
#include "Game/Runtime/Observe.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Game/Physics/World.hpp"
#include "Game/Physics/ContactTrace.hpp"
#include "Game/Physics/Submission.hpp"
#include "Game/Physics/FieldView.hpp"
#include "Game/Physics/AirHistory.hpp"
#include "Game/Physics/RunoffHistory.hpp"
#include "Game/Physics/Exposures.hpp"
#include "Game/Lighting/Weather/OpticalRain.h"
#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/BenchPacket.hpp"
#include "Game/Runtime/Capture.hpp"
#include "Game/Runtime/Shot.hpp"
#include "Game/City/Quarry.hpp"
#include "Game/City/SurfaceMaps.hpp"
#include "Game/Runtime/FrameStats.hpp"
#include "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.hpp"
#include "Game/Characters/Nell/ActorHistory.hpp"
#include "Game/City/Weather.hpp"
#include "Game/Wildlife/DovePose.hpp"
#include "Game/Wildlife/RatPose.hpp"
#include "Game/City/YewWind.hpp"
#include "Game/Environment/HungIron.hpp"
#include "Game/Environment/GasService.hpp"
#include "Game/City/SurfaceMarks.hpp"
#include "Game/Characters/Nell/ActorPose.hpp"
#include "Game/Runtime/ExportStats.hpp"
#include "Game/Runtime/TestRoute.hpp"
#include "Game/Characters/Nell/PlayerRoute.hpp"
#include "Game/Combat/ParryRoute.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Runtime/LightGrid.hpp"
#include "Game/Visibility/LightBins.hpp"
#include "Game/Runtime/Visibility.hpp"
#include "Game/Visibility/RenderTiles.hpp"
#include "Game/Visibility/Skyline.hpp"
#include "Game/Visibility/CasterBounds.hpp"
#include "Game/Visibility/GasAtlas.hpp"
#include "Game/Lighting/Bake/Bounce.hpp"
#include "Game/Lighting/Sky/Visibility.hpp"
#include "Game/Lighting/ChannelFlux.hpp"
#include "Game/Lighting/LayerHistory.h"
#include "Game/Lighting/Response.hpp"
#include "Game/Lighting/ParticleTable.hpp"
#include "Game/Lighting/Rays/Media.h"
#include "Game/Lighting/Rays/LiquidRoutes.hpp"
#include "Game/Lighting/Rays/RayPrograms.hpp"
#include "Game/Lighting/Rays/StreetRays.hpp"
#include "Game/Lighting/Updates.hpp"
#include "Lighting/FrontGlass.hpp"
#include "Game/Lighting/Operating.hpp"
#include "Game/Lighting/Survey.hpp"
#include "Game/Lighting/Weather/Shelter.hpp"
#include "Game/Audio/Sound.hpp"
#include "Game/Runtime/Controls.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Runtime/Checkpoint.hpp"
#include "Game/Runtime/Remote.hpp"
#include "Game/Runtime/RenderSettings.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <stdexcept>
#include <filesystem>
#include <numeric>
#include <optional>
#include <mach/mach.h>

using namespace orra;
using std::string;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using Tex = id<MTLTexture>;
using Buf = id<MTLBuffer>;
using Pipeline = id<MTLRenderPipelineState>;
using Encoder = id<MTLRenderCommandEncoder>;
using Command = id<MTLCommandBuffer>;
constexpr float kPi = 3.141592654f;
static V4 vec( V3 p, float w ) {
	return { p.x, p.y, p.z, w };
}
static M4 matrix( V4 a, V4 b, V4 c, V4 d ) {
	return simd_matrix( a, b, c, d );
}
static M4 translate( V3 p, float yaw ) {
	float c = cosf( yaw ), s = sinf( yaw );
	return matrix( V4{ c, s, 0, 0 }, V4{ -s, c, 0, 0 }, V4{ 0, 0, 1, 0 }, vec( p, 1 ) );
}
static M4 lightProjection( V3 eye, V3 focus, float scale, float aspect, float near, float far, V2 jitter = {} ) {
	V3 f = simd_normalize( focus - eye );
	const V3 up = std::abs( f.z ) > .9999f ? V3{ 0, 1, 0 } : V3{ 0, 0, 1 };
	V3 r = simd_normalize( simd_cross( up, f ) ), u = simd_cross( f, r );
	M4 view = simd_transpose( matrix( vec( r, -simd_dot( r, eye ) ), vec( u, -simd_dot( u, eye ) ),
									  vec( f, -simd_dot( f, eye ) ), V4{ 0, 0, 0, 1 } ) );
	// Floating-point reversed Z. Keep nearby surfaces at 1 and the far
	// plane at 0, including the shadow map and the reconstruction pass.
	float q = -near / ( far - near );
	return simd_mul( matrix( V4{ scale, 0, 0, 0 }, V4{ 0, scale * aspect, 0, 0 },
							 V4{ jitter.x, jitter.y, q, 1 }, V4{ 0, 0, -far * q, 0 } ),
					 view );
}
// Orthographic reversed depth fitted to a local 56 m square. Snap
// perpendicular to moonlight in whole shadow texels to stabilize pans.
static M4 moonCamera( V3 target, V3 light, float resolution, float span = 5600.f ) {
	V3 forward = -light;
	// A discharge can occur directly overhead. The ordinary lunar and
	// solar maps keep their established orientation.
	V3 axisUp = std::abs( forward.z ) > .9999f ? V3{ 0, 1, 0 } : V3{ 0, 0, 1 };
	V3 side = simd_normalize( simd_cross( axisUp, forward ) );
	V3 up = simd_cross( forward, side );
	auto axis = [&]( V3 dir ) {
		float texel = span / resolution;
		float centre = roundf( simd_dot( dir, target ) / texel ) * texel;
		return vec( dir, -centre ) * ( 2.f / span );
	};
	return simd_transpose( matrix( axis( side ), axis( up ),
								   vec( light, 3600.f - simd_dot( light, target ) ) / 8400.f,
								   V4{ 0, 0, 0, 1 } ) );
}
static void need( bool ok, const string& why, NSError* e = nil ) {
	if ( !ok )
		throw std::runtime_error( why + ( e ? string( " — " ) + e.localizedDescription.UTF8String : "" ) );
}
static double seconds( Clock::time_point from ) {
	return std::chrono::duration<double>( Clock::now() - from ).count();
}
static size_t mem() {
	task_vm_info_data_t info{};
	mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
	return task_info( mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count ) == KERN_SUCCESS
			   ? info.phys_footprint
			   : 0;
}
struct Batch {
	Buf vertices = nil, indices = nil;
	uint32_t count = 0;
};

namespace game::orra::runtime {

// The automatic policy uses the measured threaded traversal on this target.
// An explicit hardware request is validated against the actual Metal device.
[[nodiscard]] static std::optional<::orra::RayMode> raySelection( std::string_view name ) {
	using ::orra::RayMode;
	if ( name == "software" || name == "auto" )
		return RayMode::Software;
	if ( name == "hardware" )
		return RayMode::Hardware;
	if ( name == "off" )
		return RayMode::Off;
	return std::nullopt;
}

struct RuntimeConfig {
	int32_t defaultWidth = 3840;
	int32_t defaultHeight = 2160;
	int32_t windowWidth = 1280;
	int32_t windowHeight = 720;
	uint32_t defaultMsaaSamples = 4u;
	uint32_t preferredFps = 60u;
	float renderOriginSnapCm = 2500.f;
	simd_float4 contactRadius{};
	simd_float4 contactResponse{};
	simd_float4 contactFade{};
	float exposureCompensation = 0.48f;
	float initialYawRad = 3.131592654f;
	float initialPitchRad = 0.048f;
	float portraitPitchRad = 0.048f;
	float travelPitchRad = 0.128f;
	uint32_t shadowGasSize = 3072u;
	uint32_t shadowMoonSize = 2048u;
	uint32_t shadowWindowSize = 1536u;
	uint32_t shadowNearSize = 768u;
	uint32_t shadowStormSize = 1536u;
	::orra::RayMode rayBackend{};
	bool bakedLighting = true;

	[[nodiscard]] static ::engine::core::ConfigResult<RuntimeConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		RuntimeConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.defaultWidth = r.requireInt( "default_width", 320, 8192 );
		cfg.defaultHeight = r.requireInt( "default_height", 180, 8192 );
		cfg.windowWidth = r.requireInt( "window_width", 320, 8192 );
		cfg.windowHeight = r.requireInt( "window_height", 180, 8192 );
		cfg.defaultMsaaSamples = r.requireUint( "default_msaa_samples", 1u, 8u );
		if ( cfg.defaultMsaaSamples & ( cfg.defaultMsaaSamples - 1u ) )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "default_msaa_samples",
					"Expected a power-of-two sample count supported by the device" );
		cfg.preferredFps = r.requireUint( "preferred_fps", 24u, 240u );
		cfg.renderOriginSnapCm = r.requireFloat( "render_origin_snap_cm", 100.f, 50000.f );
		cfg.contactRadius = {
			r.requireFloat( "contact_inner_cm", 0.001f, 100000.0f ),
			r.requireFloat( "contact_outer_cm", 0.001f, 100000.0f ),
			r.requireFloat( "contact_min_px", 1.0f, 8192.0f ),
			r.requireFloat( "contact_max_px", 1.0f, 8192.0f ) };
		cfg.contactResponse = {
			r.requireFloat( "contact_depth_start_cm", 0.0f, 100000.0f ),
			r.requireFloat( "contact_depth_end_cm", 0.001f, 100000.0f ),
			r.requireFloat( "contact_horizon_bias", 0.0f, 1.0f ),
			r.requireFloat( "contact_strength", 0.0f, 1.0f ) };
		cfg.contactFade = {
			r.requireFloat( "contact_fade_start_cm", 0.0f, 100000.0f ),
			r.requireFloat( "contact_fade_end_cm", 0.001f, 100000.0f ),
			r.requireFloat( "contact_fade_start_px", 0.0f, 8192.0f ),
			r.requireFloat( "contact_fade_end_px", 0.001f, 8192.0f ) };
		if ( cfg.contactRadius.x > cfg.contactRadius.y || cfg.contactRadius.z > cfg.contactRadius.w ||
			 cfg.contactResponse.x >= cfg.contactResponse.y || cfg.contactFade.x >= cfg.contactFade.y ||
			 cfg.contactFade.z >= cfg.contactFade.w )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "contact_outer_cm",
					"Expected ordered contact radii, projection bounds, depth rejection and fade intervals" );
		cfg.exposureCompensation = r.requireFloat( "exposure_compensation", 0.01f, 16.f );
		cfg.initialYawRad = r.requireFloat( "initial_yaw_rad", -6.3f, 6.3f );
		cfg.initialPitchRad = r.requireFloat( "initial_pitch_rad", -1.5f, 1.5f );
		cfg.portraitPitchRad = r.requireFloat( "portrait_pitch_rad", -1.5f, 1.5f );
		cfg.travelPitchRad = r.requireFloat( "travel_pitch_rad", -1.5f, 1.5f );
		cfg.shadowGasSize = r.requireUint( "shadow_gas_size", 256u, 8192u );
		cfg.shadowMoonSize = r.requireUint( "shadow_moon_size", 256u, 8192u );
		cfg.shadowWindowSize = r.requireUint( "shadow_window_size", 256u, 8192u );
		cfg.shadowNearSize = r.requireUint( "shadow_near_size", 128u, 4096u );
		cfg.shadowStormSize = r.requireUint( "shadow_storm_size", 256u, 8192u );
		if ( const auto mode = raySelection( r.requireString( "ray_backend", false ) ) )
			cfg.rayBackend = *mode;
		else
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "ray_backend",
					"Choose auto, off, software or hardware rays" );
		cfg.bakedLighting = r.requireBool( "baked_lighting" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<RuntimeConfig>( std::move( status ).error() );
		return ::engine::core::configOk<RuntimeConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const RuntimeConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<RuntimeConfig>( "Runtime/Runtime" );
	}
};

// Each distinct command interval is simulated once while recording. The
// listener observes the completed command just like the export verifier.
// An input-only tape loaded from disk has no such first observation.
struct CommandCapture {
	std::vector<::orra::InputFrame> inputs;
	std::optional<::orra::SoundListener> listener;
	std::vector<::orra::SoundMix> sound;
	size_t size() const noexcept { return inputs.size(); }
	void hear( const auto& game ) {
		// A paused orbit after the last command must not repan a partial picture.
		if ( listener )
			sound.push_back( listener->Scene( game.city, game.rig.position, inputs.back().yaw, game.chime,
											  game.impacts, game.filterTrack ) );
	}
	void finish( auto& game ) {
		need( game.log == this, "Recording owner mismatch" );
		game.log = nullptr;
		if ( inputs.size() % ::orra::recording::ticksPerFrame )
			hear( game );
	}
};
enum SaintOrraGpuStage : unsigned {
	StageSurfacePoseCompute = 0u,
	StageShadowPrimaryV = 1u,
	StageShadowPrimaryF = 2u,
	StageShadowOpposedV = 3u,
	StageShadowOpposedF = 4u,
	StageShadowMoonV = 5u,
	StageShadowMoonF = 6u,
	StageShadowNearMoonV = 7u,
	StageShadowNearMoonF = 8u,
	StageShadowStormV = 9u,
	StageShadowStormF = 10u,
	StageShadowWindowV = 11u,
	StageShadowWindowF = 12u,
	StageShadowNearWindowV = 13u,
	StageShadowNearWindowF = 14u,
	StageShortHairClearBlit = 15u,
	StageShortHairAreaCompute = 16u,
	StageShortHairResolveCompute = 17u,
	StageStreetOpaqueV = 18u,
	StageStreetOpaqueF = 19u,
	StageFibreIntegrationV = 20u,
	StageFibreIntegrationF = 21u,
	StageDermalReturnV = 22u,
	StageDermalReturnF = 23u,
	StageTemporalReprojV = 24u,
	StageTemporalReprojF = 25u,
	StageWetLensCoverV = 26u,
	StageWetLensCoverF = 27u,
	StageWetLensIncidentV = 28u,
	StageWetLensIncidentF = 29u,
	StageWetLensMipBlit = 30u,
	StageWetLensFluxV = 31u,
	StageWetLensFluxF = 32u,
	StageWetLensDisplayV = 33u,
	StageWetLensDisplayF = 34u,
	StageOpticsFrontierCompute = 35u,
	StageDisplayPresentV = 36u,
	StageDisplayPresentF = 37u,
	StageDisplayCopyBlit = 38u,
	StageShadowCacheCopyBlit = 39u,
	SaintOrraGpuStageCount = 40u
};

static std::array<::engine::telemetry::frontier::ExtendedPassStage, SaintOrraGpuStageCount>
makeSaintOrraGpuStageCatalog() noexcept {
	using K = ::engine::telemetry::frontier::ExtendedPassStageKind;
	using C = ::engine::telemetry::frontier::ExtendedPassStageCategory;
	return { {
		{ "Surface.PoseSkin.Compute", K::Compute, C::HairFibre },
		{ "Shadow.Primary.Vertex", K::Vertex, C::Shadows },
		{ "Shadow.Primary.Fragment", K::Fragment, C::Shadows },
		{ "Shadow.Opposed.Vertex", K::Vertex, C::Shadows },
		{ "Shadow.Opposed.Fragment", K::Fragment, C::Shadows },
		{ "Shadow.Moon.Vertex", K::Vertex, C::Shadows },
		{ "Shadow.Moon.Fragment", K::Fragment, C::Shadows },
		{ "Shadow.NearMoon.Vertex", K::Vertex, C::Shadows },
		{ "Shadow.NearMoon.Fragment", K::Fragment, C::Shadows },
		{ "Shadow.Storm.Vertex", K::Vertex, C::Shadows },
		{ "Shadow.Storm.Fragment", K::Fragment, C::Shadows },
		{ "Shadow.Window.Vertex", K::Vertex, C::Shadows },
		{ "Shadow.Window.Fragment", K::Fragment, C::Shadows },
		{ "Shadow.NearWindow.Vertex", K::Vertex, C::Shadows },
		{ "Shadow.NearWindow.Fragment", K::Fragment, C::Shadows },
		{ "ShortHair.Clear.Blit", K::Blit, C::BlitResolve },
		{ "ShortHair.Area.Compute", K::Compute, C::HairFibre },
		{ "ShortHair.Resolve.Compute", K::Compute, C::HairFibre },
		{ "StreetOpaque.Vertex", K::Vertex, C::VisibilityOpaque },
		{ "StreetOpaque.Fragment", K::Fragment, C::VisibilityOpaque },
		{ "FibreIntegration.Vertex", K::Vertex, C::HairFibre },
		{ "FibreIntegration.Fragment", K::Fragment, C::HairFibre },
		{ "DermalReturn.Vertex", K::Vertex, C::DermalSubsurface },
		{ "DermalReturn.Fragment", K::Fragment, C::DermalSubsurface },
		{ "TemporalReproj.Vertex", K::Vertex, C::TemporalReconstruction },
		{ "TemporalReproj.Fragment", K::Fragment, C::TemporalReconstruction },
		{ "WetLens.Cover.Vertex", K::Vertex, C::WetLensRefraction },
		{ "WetLens.Cover.Fragment", K::Fragment, C::WetLensRefraction },
		{ "WetLens.Incident.Vertex", K::Vertex, C::WetLensRefraction },
		{ "WetLens.Incident.Fragment", K::Fragment, C::WetLensRefraction },
		{ "WetLens.MipPyramid.Blit", K::Blit, C::BlitResolve },
		{ "WetLens.Flux.Vertex", K::Vertex, C::WetLensRefraction },
		{ "WetLens.Flux.Fragment", K::Fragment, C::WetLensRefraction },
		{ "WetLens.Display.Vertex", K::Vertex, C::WetLensRefraction },
		{ "WetLens.Display.Fragment", K::Fragment, C::WetLensRefraction },
		{ "Optics.CinemaFrontier.Compute", K::Compute, C::OpticsPostProcess },
		{ "Display.Present.Vertex", K::Vertex, C::Display },
		{ "Display.Present.Fragment", K::Fragment, C::Display },
		{ "Display.DrawableCopy.Blit", K::Blit, C::BlitResolve },
		{ "Shadow.StaticCacheCopy.Blit", K::Blit, C::BlitResolve },
	} };
}

} // namespace game::orra::runtime

struct Engine {
	StartMark startMark = StartMark::Street;
	std::optional<PlayerRoute> exercise;
	struct Report {
		uint16_t requested = 0, seen = 0, last = 0;
		float peak = 0, low = 1e5f, high = -1e5f;
		void observe( const Rig& r, const Controls::Command& c, uint64_t at ) {
			requested |= c.intent.pressed;
			const auto doing = r.actions();
			seen |= doing;
			float hip = simd_mul( r.bones[0], V4{ 0, 0, 86, 1 } ).z;
			if ( !std::isfinite( hip ) )
				throw std::runtime_error( "Nonfinite pelvis in input route" );
			low = std::min( low, hip );
			high = std::max( high, hip );
			peak = std::max( peak, r.speed );
			if ( doing != last || c.intent.pressed )
				fprintf(
					stderr,
					"Action tick %llu request %03x, active %03x, feet %.1f %.1f %.1f hip %.1f speed %.1f\n", at,
					c.intent.pressed, doing, r.position.x, r.position.y, r.position.z, hip, r.speed );
			last = doing;
		}
		// Read the committed fixed tick. A review can compare a crest,
		// start or brake without making it the input to a future sample.
		static void posture( const Rig& r, const Controls::Command& c, uint64_t at ) {
			auto pitch = []( V3 axis ) {
				return std::atan2( axis.z, simd_length( axis.xy ) ) * ( 180.f / float( M_PI ) );
			};
			const auto hip = simd_mul( r.bones[0], V4{ 0, 0, 86, 1 } ).xyz;
			const auto head = simd_mul( r.bones[2], V4{ 0, 0, 151.8f, 1 } ).xyz;
			const float chest = pitch( r.bones[1].columns[0].xyz );
			const float look = pitch( r.bones[2].columns[0].xyz );
			if ( !std::isfinite( chest ) || !std::isfinite( look ) || !std::isfinite( head.z ) )
				throw std::runtime_error( "Invalid posture sample" );
			fprintf( stderr,
					 "Posture %llu %.6f %.6f %d %u %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %d %d\n", at,
					 c.forward, c.side, int( c.sprint ), unsigned( r.actions() ), r.position.x, r.position.y,
					 r.speed, hip.z, head.z, head.x - hip.x, chest, look, r.phase, int( c.dash ),
					 int( r.dashing() ) );
		}
		void finish( const Rig& r ) const {
			fprintf( stderr,
					 "Player route requests %03x committed %03x hip %.1f..%.1f cm speed %.1f cm/s end %.2f "
					 "%.2f %.2f\n",
					 requested, seen, low, high, peak, r.position.x, r.position.y, r.position.z );
			need( !( requested & ~seen ), "A requested action never entered its committed phase" );
			need( peak > 0.f || seen, "Inert player route" );
			need( !r.airborne() && r.speed < 1.f, "Player route did not return to supported rest" );
		}
	} report;

	NSString* receipt = nil;
	string assetDigest, saveTape;
	::game::orra::runtime::CommandCapture* log = nullptr;
	int answers = 0;
	std::shared_ptr<FrameStats> stats;
	// The Rig constructs and evaluates a rest pose. Bind the session first.
	static std::shared_ptr<::engine::core::ConfigRegistry> startSession() {
		using namespace ::engine::core;
		auto registry = ::game::orra::runtime::projectRegistry( &Shot::identify );
		const auto* team = requireConfigOrThrow( AllCoreRuntimeConfig::loadDefaultConfig( *registry ) );
		const auto* jobs = requireConfigOrThrow( ::engine::jobs::JobsConfig::loadDefaultConfig( *registry ) );
		::engine::physics::collision::qbvh4Settings( requireConfigOrThrow(
			::engine::physics::collision::Qbvh4Config::loadDefaultConfig( *registry ) ) );
		auto& workers = allCoreTeam( team );
		auto& scheduler = ::engine::jobs::globalScheduler( jobs );
		fprintf( stderr, "Worker team %u threads, barrier spin %llu us, task scheduler %zu threads\n",
				 workers.maxThreads(), (unsigned long long)workers.barrierSpinUsValue(),
				 scheduler.threadCount() );
		return registry;
	}
	std::shared_ptr<::engine::core::ConfigRegistry> configRegistry = startSession();
	// One registry per session, captured before the first rest pose. All
	// copies used for film, audio and input playback keep these same values.
	template <class Profile> Profile sessionConfig() {
		return *::engine::core::requireConfigOrThrow( Profile::loadDefaultConfig( *configRegistry ) );
	}
	using Options = ::game::orra::runtime::RuntimeConfig;
	using FrameProfile = ::game::orra::runtime::FrameStatsConfig;
	using SoundProfile = ::game::orra::audio::SoundProfile;
	using Pipelines = ::game::orra::runtime::MetalPipelines;
	using Constant = Pipelines::Constant;
	using Constants = Pipelines::Constants;
	using FibrePass = Pipelines::FibrePass;
	const ::engine::streaming::ShaderStreamerConfig shaderConfig =
		sessionConfig<::engine::streaming::ShaderStreamerConfig>();
	std::shared_ptr<Pipelines> pipelines;
	std::optional<::game::orra::runtime::GlassArchive> glassArchive;
	bool openedArchive = false;
	double openArchiveMs = 0.;
    ::game::orra::lighting::SceneCamera cameraRig{ *configRegistry };
	using TemporalProfile = ::engine::render::frontier::MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig;
	const TemporalProfile temporalProfile = sessionConfig<TemporalProfile>();
    ::engine::camera::CameraOpticsPipeline cinema;
    ::engine::camera::cinema_frontier::MultiElementLensPipeline objective;
    ::engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline emulsion;
    uint64_t uploadedLens = 0;
	const Options runtimeConfig = sessionConfig<Options>();
	const ::game::orra::runtime::SharedConfig sharedConfig = sessionConfig<::game::orra::runtime::SharedConfig>();
	const Checkpoint::Journal storageConfig = sessionConfig<Checkpoint::Journal>();
	const ::engine::telemetry::ProfilerConfig profileSettings =
		sessionConfig<::engine::telemetry::ProfilerConfig>();
	const ::engine::core::platform::ModuleAdoptionAndPlatformConfig platformConfig =
		*::engine::core::requireConfigOrThrow(
			::engine::core::platform::loadModuleAdoptionAndPlatformConfig( *configRegistry ) );
	const ::engine::telemetry::frontier::FramePassTelemetryConfig telemetryConfig =
		sessionConfig<::engine::telemetry::frontier::FramePassTelemetryConfig>();
	const ::engine::diagnostics::benchmarks::BenchmarkBaselineStoreConfig baselineStoreConfig =
		*::engine::core::requireConfigOrThrow(
			::engine::diagnostics::benchmarks::loadBenchmarkBaselineStoreConfig( *configRegistry ) );
	const Controls::Profile inputConfig{ *configRegistry };
	const FrameProfile frameConfig = sessionConfig<FrameProfile>();
	const SoundProfile soundConfig{ *configRegistry };
	std::shared_ptr<::engine::telemetry::Profiler> profiler =
		std::make_shared<::engine::telemetry::Profiler>( profileSettings );
	std::shared_ptr<::engine::telemetry::frontier::ExtendedLivePassClock<
		::game::orra::runtime::SaintOrraGpuStageCount>>
		passClock;
	std::shared_ptr<::engine::telemetry::frontier::CanonicalCpuSubScopeClock> cpuScopeClock;
	::game::orra::runtime::MetalSubmissions submissions{ profiler, CACurrentMediaTime() };
	id<MTLDevice> gpu;
	id<MTLCommandQueue> queue;
	id<MTLLibrary> library;
	Pipeline shadow, streetDepth, brows, down, lashes, fibreLight, orderVolumes, temporal, display, dermalReturn, skyPass;
	Pipeline wetDisplay, coverPass, collectPass, incidentPass;
	Tex lensScene = nil, lensFlux = nil, lensDome = nil;
	Buf coverFrames[3]{};
	dispatch_semaphore_t coverReady[3]{};
	unsigned coverSlot = 0;
	bool filterCut = true;
	unsigned wetPictures = 0, maxVisible = 0;
	Pipeline opaque[SurfaceDomains]{};
	Pipeline prepass[SurfaceDomains]{};
	struct JointPrograms {
		Pipeline depth = nil, colour = nil, prepass = nil;
	};
	JointPrograms articulated[std::size( articulatedRigs )]{};
	struct SurfaceSpan {
		SurfaceDomain domain;
		uint32_t first, count;
	};
	std::vector<SurfaceSpan> characterSpans;
	Pipeline filaments[RibbonModes]{};
	id<MTLDepthStencilState> writeDepth, equalDepth, readDepth, noDepth;
	Batch nell, actors, hair, ghosts, farHair;
	Buf strandDyes, lashRows, lashSeeds, browRows, browRings, downRows;
    unsigned browCount=0,browIndices=0,downCount=0;
	unsigned lashCount = 0;
	RibbonLayout ribbons;
	unsigned hairStage = 0;
	struct Masonry : Batch {
		lighting::RayPrograms programs;
	};
	pages::Streets<Masonry> streets;
	Skyline<Masonry> skyline;
	Pipeline untraced, charged, chargedPlain;
	// Two extra programs isolated to the street. A uniform branch inside
	// a ray query still has to accommodate the channel's live values.
	Pipeline streetSurface( bool queries ) const {
		if ( view.bolt.w > 0.f )
			return queries ? charged : chargedPlain;
		return queries ? opaque[StreetDomain] : untraced;
	}
	uint64_t plainIndices = 0, queryIndices = 0, materialBatches = 0;
	CasterBounds casterBounds;
	bake::Cache lightCache;
	std::shared_ptr<const bake::Atlas> atlas;
	bool inspectMaterials = false;
	bool baked = runtimeConfig.bakedLighting;
	uint32_t streetIndices = 0;
	bool fullDistrict = false, profile = false;
	std::array<Command, 6> stages{};
	uint64_t streamChanges = 0, newParcels = 0, uploadBytes = 0, lightBytes = 0;
	double worstStreamMs = 0;
	uint64_t submittedTriangles[4]{};
	Buf performance, neck, faceLinks, faceFields;
	LiveSurface surface;
	LidHistory lidHistory{};
	std::shared_ptr<const EyeStudy> eyeStudy;
	std::shared_ptr<const DressStudy> dressStudy;
	std::shared_ptr<const SettingStudy> settingStudy;
	std::shared_ptr<const combat::ReceivingSkin> contactSkin;
	struct GasGrid {
		City::Cell cell{};
		V3 origin{};
		Buf offsets = nil, lamps = nil, ids = nil, transfer = nil;
		Tex bounce = nil, gas = nil, cover = nil, heavens = nil;
		fixture::Palette palette{};
		lighting::Receiver receiver{};
		fixture::Operating supply{};
		Buf altered = nil;
		Buf emitters() const { return altered ? altered : lamps; }
	} district, lastDistrict;
	lighting::Views visiblePages;
	StreetRays rays;
	std::optional<RayMode> rayPreference;
	lighting::DistrictMedia opticalMedium = lighting::medium();
	lighting::LiquidPublisher opticalPublisher;
	lighting::LiquidRoutes liquidRoutes;
	environment::Sluices<Batch> sluices;
	const char* rayBackend() const {
		switch ( rays.mode() ) {
			case RayMode::Off:
				return "off";
			case RayMode::Software:
				return "software";
			case RayMode::Hardware:
				return "hardware";
		}
		throw std::logic_error( "Invalid ray backend" );
	}
	Buf opticalMaterials = nil;
	M4 staticClip{};
	uint64_t receiverChanges = 0;
	NeckFrames cervical{};
	TempleFrames temples{};
	CrownField crownField;
	std::shared_ptr<const StrandStudy> strandStudy;
	StrandHistory strandHistory;
	Buf strandLinks = nil;
	static constexpr unsigned kGuideSlots = 5u;
	static constexpr unsigned kMaxHairSpans = 16u;
	Buf guideFrames[kGuideSlots]{};
	uint64_t guideSlotLastSubmit[kGuideSlots]{};
	std::shared_ptr<std::atomic<uint64_t>> guideCompletedSubmit = std::make_shared<std::atomic<uint64_t>>( 0ull );
	uint64_t guideSubmitCounter = 0;
	unsigned guideNowSlot = 0;
	unsigned guidePriorSlot = 0;
	uint64_t guideNowGen = 0;
	uint64_t guidePriorGen = 0;
	Buf activeGuideBuffer = nil;
	Buf activePriorGuideBuffer = nil;
	size_t activeGuideBytes = 0;
	id<MTLComputePipelineState> hizL1Pipe = nil, hizL2Pipe = nil;
	id<MTLComputePipelineState> cullHairPipes[RibbonModes]{};
	Tex hizL1 = nil, hizL2 = nil;
	Buf culledHairIndices = nil;
	Buf hairIndirectArgs = nil;
	Buf hairIndirectTemplate = nil;
	Tex crowns[3]{}, lengths[3]{};
    id<MTLComputePipelineState> shortArea, resolveShortArea, scatterCrown, resolveCrown;
    Buf shortBins, crownBins, crownSamplesBuf, crownBaseBuf, lengthsBaseBuf;
    uint32_t crownSampleCount = 0;
    bool crownHasLengths = false;
    unsigned crownRequiredFrames = 0;
	unsigned nextCrown = 0;
	struct StaticShadowCache {
		Tex depth = nil;
		M4 projection{};
		V3 origin{};
		uint64_t streamChanges = ~0ull;
		bool fullDistrict = false;
		bool valid = false;
	};
	StaticShadowCache shadowCachePrimary{}, shadowCacheOpposed{}, shadowCacheMoon{}, shadowCacheWindow{};
	HandHistory handHistory{};
	SettingHistory settingHistory{};
	ClothFrames clothFrames;
	std::array<Tex, Shot::textures.size()> maps;
	quarry::Surfaces architecture;
	Tex nearMoon, nearWindow, stormDepth;
	lighting::Channel channel;
	float submittedPulse = 0.f;
	Tex dischargeMap() const { return view.bolt.w > 0.f ? stormDepth : moonDepth; }
	Tex depth, depthLight, otherLight, moonDepth, windowDepth, color, flow, pigment, coverage, fibreDirection,
		nearPath, farLight, farPath, history[2], result;
	Tex sampleDepth, sampleColor, sampleFlow, sampleSkin, skinLight;
	unsigned samples = runtimeConfig.defaultMsaaSamples;
	int width = 0, height = 0;
	unsigned frame = 0, stride = 0;
	View view{};
	V2 sampleOffsetPx{};
	LocalShadows localShadows{};
	Registry entities;
	Entity playerEntity{}, cameraEntity{};
	Residency residency;
	player::Schedule playerWork;
	Rig rig;
	Cast cast{ sessionConfig<WitnessSettings>() };
	City city{ sessionConfig<::game::orra::city::CityConfig>() };
	Procession procession;
	weather::Residents residents;
	doves::Flock flock{ *configRegistry };
	gas::Service gasService;
	doves::Plumage plumage;
	doves::History doveHistory;
	Batch doveMesh;
	rats::Runway runway{ *configRegistry };
	rats::Model ratModel;
	rats::History ratHistory;
	Batch ratMesh;
	yew::Grove<Batch> yews;
	bool rainTest = false;
	ReplyChime chime;
	combat::ImpactTrack impacts;
	ambience::FilterTrack filterTrack;
	int wristView = 0;
	bool palmView = false, nailView = false;
	bool review = false, planningAudio = false, study = false, detail = false;
	int studySite = -1;
	uint64_t siteTick = 0;
	int diagnostic = 0;
	int firstStill = 0, pastLastStill = 0;
	bool lightSurvey = false;
	static constexpr const char* progress = "Saved/OrraMetal/Progress.orcp";
	Checkpoint checkpoint;
	void answer() {
		if ( log )
			++answers;
		const int before = procession.victories();
		if ( procession.current() >= 0 )
			procession.interact( rig.position );
		else
			cast.interact( rig.position );
		checkpoint.stepAsync( rig, cast, procession, procession.victories() != before );
	}
	float yaw = runtimeConfig.initialYawRad, pitch = runtimeConfig.initialPitchRad, zoom = 0, pupil = 1;
	float cameraLevelCm = 0;
	struct CameraSamples {
		uint64_t blended = 0, constrained = 0, endpoints = 0;
	} cameraSamples;
	uint64_t ticks = 0;
	bool logCut = false, failed = false;
	V3 origin{}, renderedOrigin{};
	float compensation = runtimeConfig.exposureCompensation;
	bool cut = true, portrait = true;
	uint64_t witnessStamp() const {
		return residents.digest() ^ cast.digest() ^ procession.motionDigest() ^ procession.dismissalDigest() ^
			   chime.digest() ^ std::rotl( player::Viewfinder::read( entities, cameraEntity ).digest(), 37 ) ^
			   std::rotl( playerWork.digest( entities, playerEntity ), 23 ) ^ flock.digest( entities ) ^
			   std::rotl( gasService.digest(), 17 ) ^ std::rotl( dynamics.digest(), 11 ) ^
			   std::rotl( runway.digest( entities ), 7 ) ^
			   std::rotl( wet_lens::stamp( wet_lens::read( entities, cameraEntity ).film() ), 45 );
	}
#include "Game/Physics/Render.inl"
	// Match the leased snapshots consumed by chartedGeometry, including
	// cuts and rebases. A cached larger hull remains conservative.
	float drawnWaterBound() const {
		const auto& page = physicsPages[physicsSlot];
		return std::max( page.waterBoundCm, page.priorBoundCm );
	}
	ActorHistory actorHistory;
	film::History filmHistory;
	GallerySubmission drifts;
	uint32_t focusId = 0;
	string place = "Bell Street";
	static constexpr MTLPixelFormat rgba = MTLPixelFormatRGBA16Float;
	static constexpr MTLPixelFormat z32 = MTLPixelFormatDepth32Float;
	static constexpr MTLPixelFormat finalFormat = MTLPixelFormatBGRA8Unorm;

	Pipeline make( NSString* vs, NSString* ps, std::initializer_list<MTLPixelFormat> formats, bool z,
				   FibrePass fibre = FibrePass::None, unsigned sampleCount = 1,
				   const Constants& vertices = {}, const Constants& fragments = {} ) {
		return pipelines->render( vs, ps, formats, z, fibre, sampleCount, vertices, fragments );
	}
	template <class T> Buf makeBuffer( const std::vector<T>& data, NSString* name ) {
		size_t bytes = data.size() * sizeof( T );
		need( bytes && bytes <= gpu.maxBufferLength, string( name.UTF8String ) + " invalid buffer length" );
		Buf b = [gpu newBufferWithBytes:data.data() length:bytes options:MTLResourceStorageModeShared];
		need( b, "GPU allocation failed" );
		b.label = name;
		return b;
	}
	template <class T> Buf upload( std::vector<T>& data, NSString* name ) {
		Buf b = makeBuffer( data, name );
		std::vector<T>().swap( data );
		return b;
	}
	void uploadStrands( Groom& g ) {
		const size_t n = g.study->samples.size();
		need( n && n * sizeof( StrandFrame ) <= gpu.maxBufferLength, "Invalid guide count" );
		strandLinks = upload( g.links, @"Material station and subdivision per knot" );
		for ( unsigned i = 0; i < kGuideSlots; ++i ) {
			guideFrames[i] = [gpu newBufferWithLength:n * sizeof( StrandFrame )
											  options:MTLResourceStorageModeShared];
			need( guideFrames[i] && guideFrames[i].contents, "Strand upload allocation" );
			guideFrames[i].label = @"Rotating single-frame strand guides";
			guideSlotLastSubmit[i] = 0;
		}
		guideNowSlot = 0;
		guidePriorSlot = 0;
		guideNowGen = 0;
		guidePriorGen = 0;
		fprintf( stderr, "Hair %zu guides, %zu stations, %u fine roots, %zu bytes of bindings and poses\n",
				 g.study->curves.size(), n, g.rootCurves,
				 size_t( strandLinks.length ) + kGuideSlots * size_t( guideFrames[0].length ) );
	}
	void waitForGuideSlot( unsigned slot ) {
		const uint64_t needed = guideSlotLastSubmit[slot];
		if ( needed == 0 || guideCompletedSubmit->load( std::memory_order_acquire ) >= needed )
			return;
		const auto start = Clock::now();
		while ( guideCompletedSubmit->load( std::memory_order_acquire ) < needed ) {
			if ( seconds( start ) > 10.0 )
				throw std::runtime_error( "Timed out awaiting strand upload" );
			std::this_thread::yield();
		}
	}
	void prepareGuideFrames() {
		const auto now = strandHistory.current(), prior = strandHistory.previous();
		const auto bytes = now.size_bytes();
		need( bytes && bytes == prior.size_bytes() && bytes == guideFrames[0].length, "Incomplete strand sample" );
		const uint64_t nowG = strandHistory.currentGeneration();
		const uint64_t priorG = strandHistory.previousGeneration();
		uint64_t uploadedBytes = 0;

		if ( guideNowGen != 0 && guideNowGen == nowG && guidePriorGen == priorG ) {
			// Exact same current & prior strand frames already resident on GPU: 0 B upload!
		} else if ( guideNowGen != 0 && priorG == guideNowGen && nowG != guideNowGen ) {
			// Normal motion frame: prior is ALREADY in guideFrames[guideNowSlot]! Upload ONLY now (50% cut!).
			const unsigned nextSlot = ( guideNowSlot + 1u ) % kGuideSlots;
			waitForGuideSlot( nextSlot );
			std::memcpy( guideFrames[nextSlot].contents, now.data(), bytes );
			guidePriorSlot = guideNowSlot;
			guideNowSlot = nextSlot;
			guidePriorGen = priorG;
			guideNowGen = nowG;
			uploadedBytes = bytes;
		} else if ( priorG == nowG ) {
			// Camera cut or first frame where prior == now: upload once and alias both bindings!
			const unsigned nextSlot = ( guideNowSlot + 1u ) % kGuideSlots;
			waitForGuideSlot( nextSlot );
			std::memcpy( guideFrames[nextSlot].contents, now.data(), bytes );
			guideNowSlot = nextSlot;
			guidePriorSlot = nextSlot;
			guideNowGen = nowG;
			guidePriorGen = priorG;
			uploadedBytes = bytes;
		} else {
			// Non-consecutive history jump: upload both prior and now into consecutive free slots.
			const unsigned pSlot = ( guideNowSlot + 1u ) % kGuideSlots;
			const unsigned nSlot = ( pSlot + 1u ) % kGuideSlots;
			waitForGuideSlot( pSlot );
			waitForGuideSlot( nSlot );
			std::memcpy( guideFrames[pSlot].contents, prior.data(), bytes );
			std::memcpy( guideFrames[nSlot].contents, now.data(), bytes );
			guidePriorSlot = pSlot;
			guideNowSlot = nSlot;
			guidePriorGen = priorG;
			guideNowGen = nowG;
			uploadedBytes = 2ull * bytes;
		}

		activeGuideBuffer = guideFrames[guideNowSlot];
		activePriorGuideBuffer = guideFrames[guidePriorSlot];
		activeGuideBytes = bytes;
		if ( cpuScopeClock && cpuScopeClock->initialized() && uploadedBytes > 0 ) {
			cpuScopeClock->recordCpuUploadBytes( uploadedBytes );
		}
	}
	void bindStrands( Command cmd, id<MTLRenderCommandEncoder> e ) {
		const uint64_t submitId = ++guideSubmitCounter;
		guideSlotLastSubmit[guideNowSlot] = submitId;
		guideSlotLastSubmit[guidePriorSlot] = submitId;
		auto completed = guideCompletedSubmit;
		[cmd addCompletedHandler:^( id<MTLCommandBuffer> ) {
		  uint64_t prev = completed->load( std::memory_order_relaxed );
		  while ( prev < submitId &&
				  !completed->compare_exchange_weak( prev, submitId, std::memory_order_release,
													 std::memory_order_relaxed ) ) {
		  }
		}];
		[e setVertexBuffer:strandLinks offset:0 atIndex:4];
		[e setVertexBuffer:activeGuideBuffer offset:0 atIndex:8];
		[e setVertexBuffer:activePriorGuideBuffer offset:0 atIndex:9];
	}
	void uploadCrown( const Groom& g ) {
        static_assert( CrownSide == 64 );
		shortArea = pipelines->compute( @"shortArea" );
		resolveShortArea = pipelines->compute( @"resolveShortArea" );
		scatterCrown = pipelines->compute( @"scatterCrownField" );
		resolveCrown = pipelines->compute( @"resolveCrownField" );
        constexpr size_t bytes = size_t( 3 ) * CrownSide * CrownSide * CrownSide * sizeof( uint32_t );
        shortBins = [gpu newBufferWithLength:bytes options:MTLResourceStorageModePrivate];
        need( shortBins, "Short-hair shadow accumulation" );
        shortBins.label = @"Short-hair projected area";
		constexpr size_t crownBinBytes = size_t( 2 ) * CrownSide * CrownSide * CrownSide * sizeof( int32_t );
		crownBins = [gpu newBufferWithLength:crownBinBytes options:MTLResourceStorageModePrivate];
		need( crownBins, "Crown optical density accumulation" );
		crownBins.label = @"Crown and lengths optical bins";
		crownField.prepare( g.knots, g.temples, g.crownDensity(), g.links, g.crownDensity( true ) );
		auto gpuSamples = crownField.exportGpuSamples();
		crownSampleCount = uint32_t( gpuSamples.size() );
		crownRequiredFrames = crownField.requiredFrameCount();
		crownHasLengths = !crownField.baseLengths().empty();
		crownSamplesBuf = upload( gpuSamples, @"Crown mobile optical samples" );
		{
			const auto bc = crownField.baseCrown();
			crownBaseBuf = [gpu newBufferWithBytes:bc.data()
											length:bc.size_bytes()
										   options:MTLResourceStorageModeShared];
			need( crownBaseBuf, "Crown base grid upload failed" );
			crownBaseBuf.label = @"Crown static optical density";
			const auto bl = crownField.baseLengths();
			if ( !bl.empty() ) {
				lengthsBaseBuf = [gpu newBufferWithBytes:bl.data()
												  length:bl.size_bytes()
												 options:MTLResourceStorageModeShared];
				need( lengthsBaseBuf, "Lengths base grid upload failed" );
				lengthsBaseBuf.label = @"Lengths static optical density";
			} else {
				lengthsBaseBuf = crownBaseBuf;
			}
		}
		fprintf( stderr, "Temple %zu paths, %u mobile optical samples (GPU compute)\n", g.temples.size(),
				 crownSampleCount );
		auto desc = [MTLTextureDescriptor new];
		desc.textureType = MTLTextureType3D;
		desc.pixelFormat = MTLPixelFormatR16Float;
		desc.width = desc.height = desc.depth = CrownSide;
		desc.storageMode = MTLStorageModePrivate;
		desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		for ( unsigned i = 0; i < 3; ++i ) {
            desc.depth = CrownSide;
            lengths[i] = [gpu newTextureWithDescriptor:desc];
            desc.depth = 4 * CrownSide;
            crowns[i] = [gpu newTextureWithDescriptor:desc];
			need( crowns[i] && lengths[i], "Fibre volume allocation failed" );
			lengths[i].label = @"Moving lengths, projected area per cubic centimetre";
			crowns[i].label = @"Crown and live temple fibre area per cubic centimetre";
		}
	}
	struct FibreFields {
		Tex upper, outer;
	};

    void depositShortHair( Command cmd, Tex crown, uint64_t passTicket = 0u ) {
        MTLComputePassDescriptor* areaDesc =
            ( passTicket && passClock )
                ? passClock->compute( passTicket, ::game::orra::runtime::StageShortHairAreaCompute )
                : nil;
        auto scatter = areaDesc ? [cmd computeCommandEncoderWithDescriptor:areaDesc] : [cmd computeCommandEncoder];
        scatter.label = @"Project short hair from solved sites";
        [scatter setComputePipelineState:shortArea];
        [scatter setBuffer:browRows offset:0 atIndex:0];
        [scatter setBytes:&view length:sizeof view atIndex:1];
        [scatter setBuffer:surface.solved offset:0 atIndex:2];
        [scatter setBuffer:lashRows offset:0 atIndex:3];
        [scatter setBuffer:lashSeeds offset:0 atIndex:4];
        [scatter setBuffer:downRows offset:0 atIndex:5];
        const uint32_t counts[] = { browCount, lashCount };
        [scatter setBytes:counts length:sizeof counts atIndex:6];
        [scatter setBuffer:shortBins offset:0 atIndex:7];
        [scatter dispatchThreads:MTLSizeMake( browCount + lashCount + downCount, 1, 1 )
            threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
        [scatter endEncoding];
        MTLComputePassDescriptor* resolveDesc =
            ( passTicket && passClock )
                ? passClock->compute( passTicket, ::game::orra::runtime::StageShortHairResolveCompute )
                : nil;
        auto seal = resolveDesc ? [cmd computeCommandEncoderWithDescriptor:resolveDesc] : [cmd computeCommandEncoder];
        seal.label = @"Freeze short-hair optical density";
        [seal setComputePipelineState:resolveShortArea];
        [seal setBuffer:shortBins offset:0 atIndex:0];
        [seal setTexture:crown atIndex:0];
        [seal dispatchThreads:MTLSizeMake( CrownSide, CrownSide, 3 * CrownSide )
            threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
        [seal endEncoding];
    }
	FibreFields sampleCrown( Command cmd, uint64_t passTicket = 0u ) {
		need( strandHistory.current().size() >= crownRequiredFrames, "Missing optical strand pose" );
		const unsigned slot = nextCrown++ % 3u;
		const auto crown = crowns[slot];
		const auto outer = lengths[slot];
		MTLBlitPassDescriptor* clearDesc =
			( passTicket && passClock )
				? passClock->blit( passTicket, ::game::orra::runtime::StageShortHairClearBlit )
				: nil;
		auto erase = clearDesc ? [cmd blitCommandEncoderWithDescriptor:clearDesc] : [cmd blitCommandEncoder];
		erase.label = @"Clear crown and short-hair optical bins";
		[erase fillBuffer:crownBins range:NSMakeRange( 0, crownBins.length ) value:0];
		[erase fillBuffer:shortBins range:NSMakeRange( 0, shortBins.length ) value:0];
		[erase endEncoding];

		const CrownDispatchParams params{ crownSampleCount, crownHasLengths ? 1u : 0u, 0u, 0u,
										  CrownField::contactShape() };
		auto comp = [cmd computeCommandEncoder];
		comp.label = @"Scatter and resolve crown optical density";
		[comp setComputePipelineState:scatterCrown];
		[comp setBuffer:crownSamplesBuf offset:0 atIndex:0];
		[comp setBuffer:activeGuideBuffer offset:0 atIndex:1];
		[comp setBytes:static_cast<const TemplePose*>( &temples.now ) length:sizeof( TemplePose ) atIndex:2];
		[comp setBytes:&temples.now.support length:sizeof( CrownPair ) atIndex:3];
		[comp setBytes:&params length:sizeof( CrownDispatchParams ) atIndex:4];
		[comp setBuffer:crownBins offset:0 atIndex:5];
		[comp dispatchThreads:MTLSizeMake( crownSampleCount, 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[comp setComputePipelineState:resolveCrown];
		[comp setBuffer:crownBins offset:0 atIndex:0];
		[comp setBuffer:crownBaseBuf offset:0 atIndex:1];
		[comp setBuffer:lengthsBaseBuf offset:0 atIndex:2];
		[comp setBytes:&params length:sizeof( CrownDispatchParams ) atIndex:3];
		[comp setTexture:crown atIndex:0];
		[comp setTexture:outer atIndex:1];
		[comp dispatchThreads:MTLSizeMake( CrownSide, CrownSide, CrownSide )
		threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];
		[comp endEncoding];
		return { crown, outer };
	}
	Batch uploadMesh( Mesh& a, NSString* name ) {
		uint32_t count = uint32_t( a.indices.size() );
		return { upload( a.vertices, name ), upload( a.indices, name ), count };
	}
	Tex canopyVisibility() {
		const auto pixels = shelter::build( city, origin );
		auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Float
																	   width:shelter::Side
																	  height:shelter::Side
																   mipmapped:NO];
		desc.storageMode = MTLStorageModeShared;
		desc.usage = MTLTextureUsageShaderRead;
		Tex field = [gpu newTextureWithDescriptor:desc];
		need( field && pixels.size() == desc.width * desc.height, "Invalid district shelter field" );
		field.label = @"Upper precipitation intercept, district cm";
		[field replaceRegion:MTLRegionMake2D( 0, 0, desc.width, desc.height )
				 mipmapLevel:0
				   withBytes:pixels.data()
				 bytesPerRow:desc.width * sizeof( shelter::Texel )];
		lightBytes += pixels.size() * sizeof( shelter::Texel );
		return field;
	}
	Tex gasVisibility() {
		GasAtlas visibility;
		// Gas shadows use actual optical triangles for non-box surfaces.
		// The submitted mesh order is identical to the City span order.
		visibility.build( city, [&]( const City::Parcel& p ) {
			const Batch& b = streets.at( p.slot );
			return GasAtlas::Geometry{
				{ static_cast<const Vertex*>( b.vertices.contents ), b.vertices.length / sizeof( Vertex ) },
				{ static_cast<const uint32_t*>( b.indices.contents ), b.count } };
		} );
		auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Uint
																	   width:GasAtlas::width
																	  height:visibility.height()
																   mipmapped:NO];
		desc.storageMode = MTLStorageModeShared;
		desc.usage = MTLTextureUsageShaderRead;
		Tex field = [gpu newTextureWithDescriptor:desc];
		need( field && visibility.depth.size() == desc.width * desc.height,
			  "Invalid omnidirectional gas visibility" );
		field.label = @"District gas first-hit planes";
		[field replaceRegion:MTLRegionMake2D( 0, 0, desc.width, desc.height )
				 mipmapLevel:0
				   withBytes:visibility.depth.data()
				 bytesPerRow:desc.width * sizeof( uint16_t )];
		lightBytes += visibility.depth.size() * sizeof( uint16_t );
		return field;
	}
	struct Indirect {
		Tex field;
		Buf transfer;
		Tex heavens;
	};
	Indirect staticLight() {
		namespace sk = orra::daylight;
		sk::Volume outdoors;
		bake::Prepared plan;
		if ( baked ) {
			if ( atlas && atlas->contains( origin ) )
				fprintf( stderr, "Baked district %.0f %.0f from %u paths/fixture\n", origin.x, origin.y,
						 bake::Atlas::samples );
			plan = lightCache.prepareLight(
				city, origin, atlas.get(), [&]( const auto& geometry ) { outdoors = sk::solve( geometry ); },
				bake::transfer::Coverage::All );
		} else {
			plan = bake::Prepared::dynamicOnly();
			lightCache.withGeometry( city, origin, [&]( const auto& geometry ) {
				auto next = sk::prepare( geometry );
				outdoors = std::move( next.field );
				plan.visibility = std::move( next.visibility );
			} );
		}
		const auto& samples = plan.field;
		need( !plan.visibility.empty(), "Missing static transfer descriptors" );
		Buf visibility = upload( plan.visibility, @"Sparse wall-aware light interpolation" );
		auto desc = [MTLTextureDescriptor new];
		desc.textureType = MTLTextureType3D;
		desc.usage = MTLTextureUsageShaderRead;
		desc.storageMode = MTLStorageModeShared;
		desc.pixelFormat = MTLPixelFormatRGBA8Unorm;
		desc.width = desc.height = bake::Width;
		desc.depth = bake::Height;
		Tex heavens = [gpu newTextureWithDescriptor:desc];
		need( heavens && outdoors.size() == desc.width * desc.height * desc.depth,
			  "Invalid visible sky field" );
		heavens.label = @"Structural sky visibility and projected moments";
		const NSUInteger stride = desc.width * sizeof( sk::Texel );
		[heavens replaceRegion:MTLRegionMake3D( 0, 0, 0, desc.width, desc.height, desc.depth )
				   mipmapLevel:0
						 slice:0
					 withBytes:outdoors.data()
				   bytesPerRow:stride
				 bytesPerImage:stride * desc.height];
		lightBytes += outdoors.size() * sizeof( sk::Texel ) + visibility.length;
		// The zero emission field stays shared. Structural visibility is
		// district-specific even in a dynamic-only lighting session.
		if ( !baked && district.bounce )
			return { district.bounce, visibility, heavens };
		desc.pixelFormat = rgba;
		desc.width = desc.height = baked ? bake::Width : 1;
		desc.depth = baked ? bake::Height : 1;
		Tex field = [gpu newTextureWithDescriptor:desc];
		need( field && samples.size() == desc.width * desc.height * desc.depth, "Invalid static light field" );
		field.label = @"Indirect gas and emissive panes with vertical moment";
		const NSUInteger pitch = desc.width * sizeof( bake::Texel );
		[field replaceRegion:MTLRegionMake3D( 0, 0, 0, desc.width, desc.height, desc.depth )
				 mipmapLevel:0
					   slice:0
				   withBytes:samples.data()
				 bytesPerRow:pitch
			   bytesPerImage:pitch * desc.height];
		lightBytes += samples.size() * sizeof( bake::Texel );
		return { field, visibility, heavens };
	}
	V3 renderOrigin() const {
		const float snap = runtimeConfig.renderOriginSnapCm;
		return V3{ roundf( rig.position.x / snap ), roundf( rig.position.y / snap ), 0 } * snap;
	}
	void stream() {
		if ( planningAudio ) {
			if ( city.stream( rig.position ) || !simd_equal( origin, renderOrigin() ) ) {
				const V3 nextOrigin = renderOrigin();
				if ( !simd_equal( nextOrigin, origin ) )
					cameraRig.shiftOrigin( nextOrigin - origin );
				origin = nextOrigin;
				gasService.stream( entities, city );
				yews.stream( entities, city, []( const yew::Tree& ) { return Batch{}; } );
			}
			return;
		}

		const auto begin = Clock::now();
		const auto priorBytes = uploadBytes;
		// All times are CPU wall intervals on the publishing thread.
		// Reused districts emit no row. Count callbacks only on misses.
		Clock::duration captureTime{}, bindTime{}, solveTime{};
		const auto previousPages = newParcels;
		const auto build = [&]( const City::Parcel& p, const Mesh& parcel ) {
			const auto entered = Clock::now();
			++newParcels;
			if ( baked )
				lightCache.capture( p, parcel );
			else
				lightCache.captureGeometry( p, parcel );
			const auto tagged = Clock::now();
			captureTime += tagged - entered;
			streets.bind( p, parcel, [&]( const Mesh& mesh ) {
				Batch b{ makeBuffer( mesh.vertices, @"Masonry" ), makeBuffer( mesh.indices, @"Street indices" ),
						 uint32_t( mesh.indices.size() ) };
				uploadBytes += b.vertices.length + b.indices.length;
				return Masonry{ b, lighting::RayPrograms::compile( mesh, p.low, p.high ) };
			} );
			bindTime += Clock::now() - tagged;
		};
		const bool moved = city.stream( rig.position, build );
		if ( moved || !simd_equal( origin, renderOrigin() ) ) {
			const auto geometry = Clock::now();
			gasService.stream( entities, city );
			yews.stream( entities, city, [&]( const yew::Tree& tree ) {
				auto mesh = tree.sprays();
				Batch batch = uploadMesh( mesh, @"Yew sprays" );
				uploadBytes += batch.vertices.length + batch.indices.length;
				return batch;
			} );
			const V3 nextOrigin = renderOrigin();
			if ( !simd_equal( nextOrigin, origin ) )
				cameraRig.shiftOrigin( nextOrigin - origin );
			origin = nextOrigin;
			for ( size_t i = 0; i < streets.size(); ++i )
				if ( !city.resident( i ) ) {
					streets.release( i );
					lightCache.release( i );
				}
			const auto sources = Clock::now();
			liquidRoutes.stream( city, origin, opticalPublisher, opticalMedium );
			sluices.stream(
				city, [&]( const auto& page ) { return liquidRoutes.start( page ); },
				[&]( const Mesh& mesh ) {
					Batch batch{ makeBuffer( mesh.vertices, @"Storm relief" ),
								 makeBuffer( mesh.indices, @"Moving fitting indices" ),
								 uint32_t( mesh.indices.size() ) };
					uploadBytes += batch.vertices.length + batch.indices.length;
					return batch;
				} );
			submissions.stream( rays.stream( queue, city.parcels(), origin, streets, &city ) );
			const auto trace = Clock::now();
			skyline.stream( origin, city.parcels(), [&]( const Mesh& page ) {
				Batch b{ makeBuffer( page.vertices, @"Skyline" ),
						 makeBuffer( page.indices, @"Skyline indices" ), uint32_t( page.indices.size() ) };
				uploadBytes += b.vertices.length + b.indices.length;
				return Masonry{ b, lighting::RayPrograms::compile( page ) };
			} );
			const auto horizon = Clock::now();
			streetIndices = skyline.indexCount();
			for ( const auto& p : city.parcels() )
				streetIndices += streets.at( p.slot ).count;
			// Each cell has a deterministic, static gaslight list. Retain the
			// previous immutable grid so backing across a boundary costs no upload.
			if ( lastDistrict.offsets && city.streamCell() == lastDistrict.cell &&
				 simd_equal( origin, lastDistrict.origin ) ) {
				std::swap( district, lastDistrict );
			} else {
				FineLights lighting;
				lighting.build( city.lights, origin, sharedConfig );
				if ( !streamChanges )
					fprintf( stderr, "Street light grid %d side budget, %d cm pitch, %.8g per cm, %zu words\n",
							 sharedConfig.lightGridSide, sharedConfig.lightPitchCm,
							 std::bit_cast<float>( lighting.offsets[3] ), lighting.offsets.size() );
				fixture::Palette palette( city.lights, city.fixtures );
				auto emitters = fixture::encode( palette, lighting.lamps, city.placement );
				lastDistrict = district;
				const auto solve = Clock::now();
				auto indirect = staticLight();
				solveTime = Clock::now() - solve;
				district = { city.streamCell(),
							 origin,
							 upload( lighting.offsets, @"Street light grid" ),
							 upload( emitters, @"Local gaslight" ),
							 upload( lighting.ids, @"Gaslight occlusion ordinals" ),
							 indirect.transfer,
							 indirect.field,
							 gasVisibility(),
							 canopyVisibility(),
							 indirect.heavens,
							 palette };
				lightBytes += district.lamps.length + district.offsets.length + district.ids.length;
			}
			const auto finished = Clock::now();
			const auto wall = []( Clock::duration interval ) {
				return std::chrono::duration<double, std::milli>( interval ).count();
			};
			const double ms = wall( finished - begin );
			if ( streamChanges )
				worstStreamMs = std::max( worstStreamMs, ms );
			++streamChanges;
			fprintf( stderr, "District %llu at %.0f %.0f: %zu active, %.2f MiB mesh upload, %.2f ms host\n",
					 streamChanges, origin.x, origin.y, city.parcels().size(),
					 ( uploadBytes - priorBytes ) / 1048576., ms );
			fprintf( stderr,
					 "Stream CPU ms district %llu tick %llu misses %zu terrain %.4f capture %.4f bind %.4f "
					 "service %.4f rays %.4f skyline %.4f solve %.4f atlas %.4f total %.4f\n",
					 streamChanges, (unsigned long long)ticks, size_t( newParcels - previousPages ),
					 wall( geometry - begin - captureTime - bindTime ), wall( captureTime ), wall( bindTime ),
					 wall( sources - geometry ), wall( trace - sources ), wall( horizon - trace ),
					 wall( solveTime ), wall( finished - horizon - solveTime ), ms );
		}
	}
	// Keep the shadow mesh, material order, authored splits, and all site
	// indices unchanged. Only pure face triangles use the dedicated branch.
	void classifySurfaces( const Mesh& mesh ) {
		characterSpans.clear();
		need( mesh.indices.size() % 3 == 0 && mesh.indices.size() <= UINT32_MAX, "Invalid surface list" );
		auto skin = [&]( uint32_t corner ) {
			const float code = mesh.vertices.at( mesh.indices[corner] ).p.w;
			return code == 11.f || code == 13.f;
		};
		uint32_t coverage = 0;
		for ( uint32_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const bool head = skin( i ) && skin( i + 1 ) && skin( i + 2 );
			const auto span = head ? ComplexionDomain : CharacterDomain;
			if ( characterSpans.empty() || characterSpans.back().domain != span )
				characterSpans.push_back( { span, i, 0 } );
			characterSpans.back().count += 3;
			coverage += 3 * unsigned( head );
		}
		need( coverage && coverage < mesh.indices.size(), "Missing complexion or costume" );
		fprintf( stderr, "Nell %zu material spans, %u complexion triangles\n", characterSpans.size(),
				 coverage / 3 );
	}
	void load( int site, float routeX, Shot& inputs ) {
		auto start = Clock::now();
		gpu = MTLCreateSystemDefaultDevice();
		need( gpu, "No Metal device available" );
		{
			const auto caps = ::engine::core::platform::probeLivePlatformCapabilities( gpu, platformConfig );
			const auto platReport =
				::engine::core::platform::verifyStartupPlatformCapabilities( caps, platformConfig );
			fprintf( stderr, "PlatformContract: %s\n", platReport.formatSummary().c_str() );
			if ( platformConfig.failOnMissingPlatformFeature ) {
				need( platReport.passed, "PlatformContract failed: " + platReport.formatSummary() );
			}
		}
		{
			passClock = std::make_shared<::engine::telemetry::frontier::ExtendedLivePassClock<
				::game::orra::runtime::SaintOrraGpuStageCount>>();
			const bool clockReady = passClock->setup(
				gpu, ::game::orra::runtime::makeSaintOrraGpuStageCatalog(), telemetryConfig, profiler );
			cpuScopeClock = std::make_shared<::engine::telemetry::frontier::CanonicalCpuSubScopeClock>();
			(void)cpuScopeClock->setup( ::engine::telemetry::frontier::makeCanonicalCpuSubScopes(),
										telemetryConfig.cpuSubscopeHistory );
			fprintf( stderr, "ExtendedLivePassClock: %s (%u GPU stages, blit_timing=%d)\n",
					 clockReady ? "ACTIVE" : "UNAVAILABLE", ::game::orra::runtime::SaintOrraGpuStageCount,
					 int( telemetryConfig.enableBlitPassTiming ) );
		}
		ORRA_MARK_MODULE_RAN( "Core/Config" );
		ORRA_MARK_MODULE_RAN( "Core/Entity" );
		ORRA_MARK_MODULE_RAN( "Core/SimulationTime" );
		ORRA_MARK_MODULE_RAN( "Core/Diagnostics/ModuleAdoptionAndPlatform" );
		ORRA_MARK_MODULE_RAN( "Telemetry/Profiler" );
		ORRA_MARK_MODULE_RAN( "Telemetry/Frontier/FramePassTelemetryAndSceneHost" );
		ORRA_MARK_MODULE_RAN( "Physics/Collision/QBVH4" );
		ORRA_MARK_MODULE_RAN( "Streaming/ShaderStreamer" );
		ORRA_MARK_MODULE_RAN( "Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas" );
		ORRA_MARK_MODULE_RAN( "Camera/CameraOptics" );
		ORRA_MARK_MODULE_RAN( "Camera/CinemaFrontier/MultiElementLensOptics" );
		ORRA_MARK_MODULE_RAN( "Camera/CinemaFrontier/CinemaSensorAndPrint" );
		ORRA_MARK_MODULE_RAN( "Diagnostics/BenchmarkBaselineStore" );
		queue = [gpu newCommandQueue];
		need( queue, "No Metal command queue" );
		// Both implementations trace the same immutable triangles. The measured
		// M5 Max fragment path is faster with the compact threaded BVH.
		rays.configure( gpu, rayPreference.value_or( runtimeConfig.rayBackend ) );
		fprintf( stderr, "Reflection and transmission backend %s\n", rayBackend() );
		NSError* err = nil;
		library = [gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"] error:&err];
		need( library, "Metal library", err );
		pipelines = std::make_shared<Pipelines>( gpu, library, shaderConfig );
		glassArchive.emplace( gpu, inputs.glassDigest(), samples,
																unsigned( rays.mode() ), inspectMaterials );
		const auto openStart = Clock::now();
		openedArchive = glassArchive->open( pipelines->stream );
		openArchiveMs = seconds( openStart ) * 1000.;
		need( [gpu supportsTextureSampleCount:samples], "Requested MSAA sample count unavailable" );
		fprintf( stderr, "%ux MSAA, 8-phase temporal sampling, dynamic direct light%s\n", samples,
				 baked ? " and static diffuse bounce" : "" );
		auto constants = []( int action ) { return Constants{ Constant::makeInt( 2, action ) }; };
		auto depthProgram = [&]( int action ) {
			return make( @"shadeDepth", nil, {}, true, FibrePass::None, 1, constants( action ) );
		};
		auto surfaceProgram = [&]( unsigned domain, int action, bool directOnly = false, bool pulse = false ) {
			auto values = constants( action );
			values.push_back( Constant::makeUInt( 1, domain ) );
			values.push_back( Constant::makeBool( 3, inspectMaterials ) );
			values.push_back( Constant::makeBool( 10, domain != StreetDomain || pulse ) );
			if ( domain == StreetDomain && !directOnly )
				rays.constants( values );
			else
				StreetRays{}.constants( values );
			return make( @"chartedGeometry", @"material", { rgba, MTLPixelFormatRG16Float, rgba }, true,
						 FibrePass::None, samples, values, values );
		};
		auto prepassProgram = [&]( unsigned domain, int action ) {
			auto values = constants( action );
			values.push_back( Constant::makeUInt( 1, domain ) );
			return make( @"chartedGeometry", nil, { rgba, MTLPixelFormatRG16Float, rgba }, true, FibrePass::None,
						 samples, values );
		};
		shadow = depthProgram( -1 );
		streetDepth = make( @"staticDepth", nil, {}, true );
		makePhysics();
		skyPass = make( @"fullscreen", @"nightSky", { rgba, MTLPixelFormatRG16Float, rgba }, true,
						FibrePass::None, samples );
		for ( unsigned domain = 0; domain < SurfaceDomains; ++domain ) {
			opaque[domain] = surfaceProgram( domain, -1 );
			prepass[domain] = prepassProgram( domain, -1 );
		}
		untraced =
			rays.mode() == RayMode::Off ? opaque[StreetDomain] : surfaceProgram( StreetDomain, -1, true );
		charged = surfaceProgram( StreetDomain, -1, false, true );
		chargedPlain = rays.mode() == RayMode::Off ? charged : surfaceProgram( StreetDomain, -1, true, true );
		for ( unsigned slot = 0; slot < std::size( articulated ); ++slot ) {
			const auto action = articulatedRigs[slot].action;
			articulated[slot] = { depthProgram( action ), surfaceProgram( CastDomain, action ),
								  prepassProgram( CastDomain, action ) };
		}
		for ( unsigned mode = 0; mode < RibbonModes; ++mode ) {
			Constants values{ Constant::makeUInt( 0, mode ) };
			filaments[mode] = make( @"strandPacked", @"silk", { rgba, rgba, rgba, rgba, rgba, rgba }, true,
									FibrePass::Accumulate, 1, values );
			cullHairPipes[mode] = pipelines->compute( @"cullHairRibbonsKernel", values );
		}
		hizL1Pipe = pipelines->compute( @"hizMinDepthL1" );
		hizL2Pipe = pipelines->compute( @"hizMinDepthL2" );
		brows=make(@"browFibre", @"silk", {rgba,rgba,rgba,rgba,rgba,rgba},true,FibrePass::Accumulate);
        down=make(@"downFibre", @"silk", {rgba,rgba,rgba,rgba,rgba,rgba},true,FibrePass::Accumulate);
        lashes =
            make( @"lashFibre", @"silk", { rgba, rgba, rgba, rgba, rgba, rgba }, true, FibrePass::Accumulate );
		fibreLight = make( @"fullscreen", @"illuminate", { rgba, rgba, rgba, rgba, rgba, rgba }, true,
						   FibrePass::Shade );
		orderVolumes = make( @"fullscreen", @"orderVolumes", { rgba, rgba, rgba, rgba, rgba, rgba }, true,
							 FibrePass::Order );
		dermalReturn = make( @"fullscreen", @"dermalReturn", { rgba }, false );
		temporal = make( @"fullscreen", @"temporal", { rgba }, false );
		display = make( @"fullscreen", @"present", { finalFormat }, false );
		wetDisplay = make( @"fullscreen", @"rainLens", { rgba }, false );
		coverPass = make( @"fullscreen", @"coverRadiance", { rgba }, false );
		collectPass = make( @"fullscreen", @"collectCover", { rgba }, false );
		{
			Constants values{ Constant::makeBool( 10, true ) };
			rays.constants( values );
			incidentPass =
				make( @"fullscreen", @"coverDome", { rgba }, false, FibrePass::None, 1, {}, values );
		}
		MTLDepthStencilDescriptor* d = [MTLDepthStencilDescriptor new];
		d.depthCompareFunction = MTLCompareFunctionAlways;
		d.depthWriteEnabled = NO;
		noDepth = [gpu newDepthStencilStateWithDescriptor:d];
		d.depthCompareFunction = MTLCompareFunctionEqual;
		d.depthWriteEnabled = NO;
		equalDepth = [gpu newDepthStencilStateWithDescriptor:d];
		d.depthCompareFunction = MTLCompareFunctionGreaterEqual;
		readDepth = [gpu newDepthStencilStateWithDescriptor:d];
		d.depthWriteEnabled = YES;
		writeDepth = [gpu newDepthStencilStateWithDescriptor:d];
		need( readDepth && equalDepth && writeDepth && noDepth, "depth states" );
		submissions.report( "Startup", FrameStats::Commands::Upload, architecture.load( gpu, queue ) );
		const auto& textures = Shot::textures;
		const auto textureStart = Clock::now();
		size_t encodedBytes = 0, largestTexture = 0, textureReads = 0;
		double readSeconds = 0;
		{
			std::array<Shot::StagedTexture, Shot::textures.size()> staged{};
			std::array<double, Shot::textures.size()> slotReadSeconds{};
			std::array<std::string, Shot::textures.size()> slotErrors{};
			std::atomic<size_t> nextTex{ 0u };
			const size_t hwThreads = std::max<size_t>( 1u, std::thread::hardware_concurrency() );
			const size_t workerCount = std::min<size_t>( textures.size(), hwThreads );
			std::vector<std::thread> workers;
			workers.reserve( workerCount );
			for ( size_t w = 0u; w < workerCount; ++w ) {
				workers.emplace_back( [&]() {
					@autoreleasepool {
						MTKTextureLoader* localLoader = [[MTKTextureLoader alloc] initWithDevice:gpu];
						for ( ;; ) {
							const size_t i = nextTex.fetch_add( 1u, std::memory_order_relaxed );
							if ( i >= textures.size() )
								break;
							@autoreleasepool {
								try {
									const auto readStart = Clock::now();
									staged[i] = inputs.stageTexture( i, storageConfig );
									slotReadSeconds[i] = seconds( readStart );
									const bool srgb = i == 0 || i == 8 || i == 9 || ( i >= 10 && i <= 18 && i % 2 == 0 );
									NSDictionary* config = textureOptions( srgb );
									NSError* localErr = nil;
									Tex loadedTex = [localLoader newTextureWithData:staged[i].data
																			options:config
																			  error:&localErr];
									if ( !loadedTex ) {
										slotErrors[i] = std::string( textures[i] ) + ": " +
														( localErr ? localErr.localizedDescription.UTF8String
																   : "texture decode failed" );
										continue;
									}
									loadedTex.label = staged[i].name;
									maps[i] = loadedTex;
								} catch ( const std::exception& ex ) {
									slotErrors[i] = ex.what();
								}
							}
						}
					}
				} );
			}
			for ( auto& th : workers )
				th.join();
			for ( size_t i = 0; i < textures.size(); ++i ) {
				if ( !slotErrors[i].empty() )
					throw std::runtime_error( slotErrors[i] );
				inputs.commitStagedTexture( staged[i] );
				readSeconds += slotReadSeconds[i];
				++textureReads;
				encodedBytes += staged[i].data.length;
				largestTexture = std::max( largestTexture, size_t( staged[i].data.length ) );
				need( maps[i], textures[i] );
				for ( const auto& field : surfaceMaps )
					if ( std::string_view( textures[i] ) == field.name )
						field.requireLayout( maps[i] );
				if ( i >= 21 && i <= 24 )
					need( maps[i].width == 4096 && maps[i].height == 4096 && maps[i].mipmapLevelCount == 13,
						  "Incorrect actor material dimensions or mip chain" );
				if ( i == 25 || i == 26 )
					need( maps[i].width == 1024 && maps[i].height == 512 && maps[i].mipmapLevelCount == 11,
						  "Incorrect oral material dimensions or mip chain" );
			}
		}
		if ( profile ) {
			const bool hardware = storageConfig.enableHardwareSha256 &&
								  ::engine::persistence::frontier::Sha256::hardwareAvailable();
			fprintf( stderr,
					 "Surface textures %zu reads, %zu encoded bytes, largest %zu bytes, read and hash %.3f ms "
					 "(Frontier SHA-256 %s), total through Metal load %.3f ms\n",
					 textureReads, encodedBytes, largestTexture, readSeconds * 1000., hardware ? "ARM" : "portable",
					 seconds( textureStart ) * 1000. );
		}
		residency.initialize( entities, playerEntity, cameraEntity );
		Nell hero;
		hero.load( entities, playerEntity );
		stride = hero.stride;
		auto margins = std::make_shared<EyeStudy>();
		margins->baseline = hero.prepareEyes( margins.get() );
		browRows=makeBuffer(grooming::eyebrows(hero.mesh),@"Fitted eyebrow shafts");
        browRings=makeBuffer(grooming::browRings(),@"Closed eyebrow sections");
        downRows=makeBuffer(grooming::CheekDown::sample(hero.mesh),@"Vellus roots on cheek and jaw");
        browCount=unsigned(browRows.length/sizeof(BrowThread));
        browIndices=unsigned(browRings.length/sizeof(uint16_t));
        downCount=unsigned(downRows.length/sizeof(DownThread));
        need(browCount==570 && browIndices==576 && downCount>0,"Missing short facial hair");
        fprintf(stderr,"Facial strands %u brow shafts of %u triangles, %u cheek and jaw roots\n",browCount,browIndices/3,downCount);
        lashSeeds = makeBuffer( dressLashes( hero ), @"Stable eyelash follicles" );
		lashRows = upload( hero.lashes, @"Nell individual lash cross-sections" );
		lashCount = unsigned( lashSeeds.length / sizeof( LashSeed ) );
		need( lashRows.length == 162 * sizeof( Lash ) && lashCount == 404 &&
				  lashSeeds.length == lashCount * sizeof( LashSeed ),
			  "Incomplete lash upload" );
		eyeStudy = std::move( margins );
		dressStudy = hero.dress;
		settingStudy = hero.settings;
		// The two immutable, shared-storage buffers outlive the upload
		// mesh. Reuse their CPU addresses in the receiving geometry.
		faceFields = makeBuffer( hero.fields, @"Nell NTF5 controls and normal responses" );
		performance = makeBuffer( hero.samples, @"Listening 97–288" );
		contactSkin = bindReceivingSkin( hero, performance, faceFields );
		physics::attachTreads( entities, playerEntity, hero.mesh );
		std::vector<Delta>().swap( hero.samples );
		std::vector<FaceDelta>().swap( hero.fields );
		lighting::attachLight( entities, cameraEntity, playerEntity );
		wet_lens::attach( entities, cameraEntity, { City::source.data.seed, 0, 0x46524f4e54454cULL } );
		combat::attachImpactListener( entities, cameraEntity );
		const auto optics = lighting::opticalTable();
		opticalMaterials = [gpu newBufferWithBytes:optics.data()
											length:sizeof( optics )
										   options:MTLResourceStorageModeShared];
		need( opticalMaterials, "Particle material table" );
		opticalMaterials.label = @"Compiled particle optics";
		rig.attachEyes( eyeStudy );
		rig.attachDress( dressStudy );
		rig.attachSettings( settingStudy );
		rig.attachSurfaces( contactSkin );
		Groom g;
		g.load( hero.mesh );
		{
			tailoring::Ornament refinement( hero.mesh );
			surface.setup( gpu, *pipelines, hero, false, refinement.mounts );
			refinement.install( hero.mesh );
			need( surface.vertices + surface.ornamentCount == hero.mesh.vertices.size(),
				  "Unbound fitted details" );
			for ( const auto& s : refinement.tally )
				std::fprintf( stderr,
							  "Trim %zu→%zu faces, %zu plies, %zu displacement samples, min area ratio %.4f peak %.3f mm\n",
							  s.original, s.refined, s.loops, s.relief, s.minimumAreaRatio, 10 * s.peakCm );
		}
		faceLinks = upload( hero.faceMap, @"Nell sparse face links" );
		neck = upload( hero.neck, @"Cervical weights" );
		classifySurfaces( hero.mesh );
		nell = uploadMesh( hero.mesh, @"Nell" );
		strandStudy = g.study;
		ribbons = g.layout;
		hair.count = uint32_t( g.indices.size() );
		const size_t bytes = g.knots.size() * sizeof( FibreKnot );
		need( bytes && bytes <= gpu.maxBufferLength, "Invalid groom allocation" );
		hair.vertices = [gpu newBufferWithLength:bytes options:MTLResourceStorageModeShared];
		need( hair.vertices && hair.vertices.contents, "GPU groom allocation failed" );
		hair.vertices.label = @"NG03 + NL01 knots";
		auto dyes = g.pack( { static_cast<FibreKnot*>( hair.vertices.contents ), g.knots.size() } );
		fprintf( stderr, "Groom %zu knots, %zu dye runs, %zu bytes with pigments\n", g.knots.size(),
				 dyes.size(), bytes + sizeof( V4 ) * dyes.size() );
		uploadCrown( g );
		uploadStrands( g );
		std::vector<Knot>().swap( g.knots );
		strandDyes = upload( dyes, @"NG03 + NL01 linear pigment and density" );
		hair.indices = upload( g.indices, @"Ribbon connectivity" );
		farHair.count = uint32_t( g.distant.size() );
		farHair.indices = upload( g.distant, @"Subpixel ribbon connectivity" );
		{
			const size_t maxIdx = std::max<size_t>( hair.count, farHair.count );
			culledHairIndices = [gpu newBufferWithLength:maxIdx * sizeof( uint32_t )
												 options:MTLResourceStorageModePrivate];
			need( culledHairIndices != nil, "GPU culled hair index buffer allocation failed" );
			culledHairIndices.label = @"Hi-Z culled hair ribbon indices";

			std::array<MTLDrawIndexedPrimitivesIndirectArguments, kMaxHairSpans> tmpl{};
			for ( auto& a : tmpl ) {
				a.indexCount = 0u;
				a.instanceCount = 1u;
				a.indexStart = 0u;
				a.baseVertex = 0;
				a.baseInstance = 0u;
			}
			hairIndirectTemplate = [gpu newBufferWithBytes:tmpl.data()
													length:sizeof( tmpl )
												   options:MTLResourceStorageModeShared];
			hairIndirectArgs = [gpu newBufferWithLength:sizeof( tmpl )
												options:MTLResourceStorageModePrivate];
			need( hairIndirectTemplate != nil && hairIndirectArgs != nil,
				  "GPU hair indirect draw buffer allocation failed" );
			hairIndirectArgs.label = @"Hi-Z culled hair indirect args";
		}
		cast.load();
		casterBounds.build( cast.mesh );
		actors = uploadMesh( cast.mesh, @"Witnesses" );
		cast.setReview( review );
		procession.load();
		procession.prepareContact( *contactSkin );

		ghosts = uploadMesh( procession.mesh, @"Procession" );
		Mesh doves;
		plumage.build( doves );
		doveMesh = uploadMesh( doves, @"Rock doves" );
		Mesh rodent;
		ratModel.build( rodent );
		ratMesh = uploadMesh( rodent, @"Brown rat" );
		mark( site, routeX );
		if ( site == 0 )
			pitch = runtimeConfig.initialPitchRad;
		fprintf( stderr,
				 "%s | startup %.2fs | hair %u triangles (wide %u) | cast %u | city %u | %.1f MiB Metal\n",
				 gpu.name.UTF8String, seconds( start ), hair.count / 3, farHair.count / 3, actors.count / 3,
				 streetIndices / 3, gpu.currentAllocatedSize / 1048576. );
	}
	Tex texture( MTLPixelFormat format, NSString* label, int size = 0, bool read = false,
				 bool transient = false, unsigned sampleCount = 1, int reduction = 1, bool write = false ) {
		auto desc = [MTLTextureDescriptor
			texture2DDescriptorWithPixelFormat:format
										 width:size ?: ( width + reduction - 1 ) / reduction
										height:size ?: ( height + reduction - 1 ) / reduction
									 mipmapped:NO];
		desc.storageMode = read ? MTLStorageModeShared : MTLStorageModePrivate;
		desc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        if ( write ) desc.usage |= MTLTextureUsageShaderWrite;
		if ( sampleCount > 1 ) {
			desc.textureType = MTLTextureType2DMultisample;
			desc.sampleCount = sampleCount;
		}
		if ( transient ) {
			desc.storageMode = MTLStorageModeMemoryless;
			desc.usage = MTLTextureUsageRenderTarget;
		}
		Tex t = [gpu newTextureWithDescriptor:desc];
		need( t, "frame targets" );
		t.label = label;
		return t;
	}
	void resize( int w, int h, bool offscreen ) {
		if ( width == w && height == h && depth ) {
			if ( offscreen && !result )
				result = texture( finalFormat, @"Native output", 0, true );
			return;
		}
		result = nil;
		lensScene = nil;
		lensFlux = nil;
		lensDome = nil;
		need( w > 0 && h > 0 && w <= 8192 && h <= 8192, "unsupported render size" );
		std::string reason;
		if ( cameraRig.frontierMode() ) {
			if ( !objective.initialize( *pipelines, w, h, cameraRig.objective().profile().maxGhostPairs, &reason ) ||
				 !emulsion.initialize( *pipelines, w, h, &reason ) ||
				 !emulsion.prepareComposite( *pipelines, cameraRig.objective().program( cameraRig.depthUnitCm() ),
											 cameraRig.objective().rollingReadout(), &reason ) )
				throw std::runtime_error( "CinemaFrontier: " + reason );
			uploadedLens = 0;
		} else if ( !cinema.initialize( *pipelines, w, h, &reason, cameraRig.filters().glarePyramidDivisor ) )
			throw std::runtime_error( "Camera optics: " + reason );
		width = w;
		height = h;
		cut = true;
		depth = texture( z32, @"Camera depth" );
		{
			const NSUInteger l1W = ( NSUInteger( w ) + 3u ) / 4u;
			const NSUInteger l1H = ( NSUInteger( h ) + 3u ) / 4u;
			const NSUInteger l2W = ( l1W + 3u ) / 4u;
			const NSUInteger l2H = ( l1H + 3u ) / 4u;
			MTLTextureDescriptor* hd1 = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																						   width:l1W
																						  height:l1H
																					   mipmapped:NO];
			hd1.storageMode = MTLStorageModePrivate;
			hd1.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			hizL1 = [gpu newTextureWithDescriptor:hd1];
			MTLTextureDescriptor* hd2 = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																						   width:l2W
																						  height:l2H
																					   mipmapped:NO];
			hd2.storageMode = MTLStorageModePrivate;
			hd2.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			hizL2 = [gpu newTextureWithDescriptor:hd2];
			need( hizL1 != nil && hizL2 != nil, "Hi-Z min-depth pyramid allocation failed" );
			hizL1.label = @"Reverse-Z Hi-Z L1 (4x4 min)";
			hizL2.label = @"Reverse-Z Hi-Z L2 (16x16 min)";
		}
		if ( samples > 1 ) {
			sampleDepth = texture( z32, @"Sample depth", 0, false, true, samples );
			sampleColor = texture( rgba, @"Sample radiance", 0, false, true, samples );
			sampleFlow = texture( MTLPixelFormatRG16Float, @"Sample flow", 0, false, true, samples );
			sampleSkin = texture( rgba, @"Sample skin diffuse", 0, false, true, samples );
		}
		skinLight = texture( rgba, @"Skin diffuse times local scatter", 0, false, false, 1, 1, true );
		// Resize creates the resident lens programs before the first archive publication.
		if ( glassArchive ) {
			const auto saveStart = Clock::now();
			const bool saved = shaderConfig.autoPopulateArchive && glassArchive->publish( pipelines->stream );
			fprintf( stderr, "Glass archive opened %d in %.3f ms, saved %d in %.3f ms\n", int( openedArchive ), openArchiveMs,
					 int( saved ), seconds( saveStart ) * 1000. );
			glassArchive.reset();
		}
		pipelines->report();
		if ( !depthLight ) {
			depthLight = texture( z32, @"Fanlight shadow", runtimeConfig.shadowGasSize );
			shadowCachePrimary.depth = texture( z32, @"Fanlight static shadow cache", runtimeConfig.shadowGasSize );
			shadowCachePrimary.valid = false;
		}
		if ( !otherLight ) {
			otherLight = texture( z32, @"Opposing gas shadow", runtimeConfig.shadowGasSize );
			shadowCacheOpposed.depth = texture( z32, @"Opposing gas static shadow cache", runtimeConfig.shadowGasSize );
			shadowCacheOpposed.valid = false;
		}
		if ( !nearMoon )
			nearMoon = texture( z32, @"Near moon shadow", runtimeConfig.shadowNearSize );
		if ( !nearWindow )
			nearWindow = texture( z32, @"Near clerestory shadow", runtimeConfig.shadowNearSize );
		if ( !moonDepth ) {
			moonDepth = texture( z32, @"Arcade moon shadow", runtimeConfig.shadowMoonSize );
			shadowCacheMoon.depth = texture( z32, @"Arcade moon static shadow cache", runtimeConfig.shadowMoonSize );
			shadowCacheMoon.valid = false;
		}
		if ( !windowDepth ) {
			windowDepth = texture( z32, @"Bell clerestory shadow", runtimeConfig.shadowWindowSize );
			shadowCacheWindow.depth = texture( z32, @"Bell clerestory static shadow cache", runtimeConfig.shadowWindowSize );
			shadowCacheWindow.valid = false;
		}
		fprintf( stderr, "Shadow maps gas %lu/%lu moon %lu window %lu near %lu/%lu, storm on demand %u px\n",
				 (unsigned long)depthLight.width, (unsigned long)otherLight.width,
				 (unsigned long)moonDepth.width, (unsigned long)windowDepth.width,
				 (unsigned long)nearMoon.width, (unsigned long)nearWindow.width,
				 runtimeConfig.shadowStormSize );
		color = texture( rgba, @"Scene radiance" );
		flow = texture( MTLPixelFormatRG16Float, @"Velocity" );
		pigment = texture( rgba, @"Fibre radiance" );
		coverage = texture( rgba, @"Fibre motion and optical depth" );
		fibreDirection = texture( rgba, @"Fibre axis then near radiance", 0, false, true );
		nearPath = texture( rgba, @"Optical path ahead of fibres", 0, false, true );
		farLight = texture( rgba, @"Radiance behind fibres", 0, false, true );
		farPath = texture( rgba, @"Optical path behind fibres", 0, false, true );
		for ( auto& t : history )
			t = texture( rgba, @"Reprojected radiance", 0, false, false, 1, 1, true );
		if ( offscreen )
			result = texture( finalFormat, @"Native output", 0, true );
	}
	void setPortrait( bool close ) {
		portrait = close;
		zoom = close ? 0.f : 1.f;
		logCut = true;
		filterCut = true;
		yaw = rig.yaw + ( close ? runtimeConfig.initialYawRad : 0.f );
		pitch = close ? runtimeConfig.portraitPitchRad : runtimeConfig.travelPitchRad;
		cut = true;
	}
	// A numbered place: what it is called and where it puts the player, in world centimetres. The encounter
	// sites follow from 10. A number that no place has gives nothing.
	struct Station {
		V3 cm;
		string name;
	};
	static constexpr int lastStation = 100;
	static std::optional<Station> station( int i ) {
		switch ( i ) {
			case 0:
				return Station{ V3{}, "Bell Street" };
			case 1:
				return Station{ V3{ 420, 720, 0 }, "Lantern Steps" };
			case 2:
				return Station{ V3{ 1680, 720, -512 }, "Blind Cistern" };
			case 3:
				return Station{ V3{ 2300, 2500, -1024 }, "Deep Sewer" };
			case 4:
				return Station{ V3{ 800, 2500, 0 }, "Chapel" };
			case 5:
				return Station{ V3{ 1450, 3370, 0 }, "Choir stair" };
			case 6:
				return Station{ V3{ 2690, 3370, 384 }, "Choir gallery" };
			case 7:
				return Station{ Cast::sight( Cast::bellWidow ) - V3{ 1580, 0, 384 }, "Widow stair" };
			case 8:
				return Station{ V3{ 1060, 7620, 0 }, "Winter Gardens mews" };
			case 9:
				return Station{ PlayerStart::station( StartMark::Quay ).cm,
								PlayerStart::station( StartMark::Quay ).name };
			case lastStation:
				return Station{ V3{ -199 * City::block + 790, 3 * City::block + 2570, 0 }, "West churchyard" };
			default:
				if ( i >= 10 && i < 10 + Cast::encounters )
					return Station{ Cast::sight( i - 10 ), Cast::title( i - 10 ) };
				return std::nullopt;
		}
	}
	void mark( int i, float routeX = 0, int apparition = -1 ) {
		exposedFlights.clear();
		V3 pos{};
		if ( i == -1 ) {
			need( review && !checkpoint.enabled() && !ticks, "Traversal starts only in an isolated take" );
			pos = PlayerStart::station( startMark ).cm;
			place = PlayerStart::station( startMark ).name;
		} else {
			const auto site = station( i );
			need( site.has_value(), "unknown mark" );
			pos = site->cm;
			place = site->name;
			if ( i == 0 )
				pos.x = routeX;
		}
		if ( apparition >= 0 ) {
			need( review && !checkpoint.enabled() && i == 0, "Apparition requires an isolated review" );
			pos = Procession::reviewStart( apparition );
			place = City::district( pos );
		}
		rig.yaw = apparition >= 0 ? Procession::reviewYaw( apparition )
				  : i == -1		  ? PlayerStart::station( startMark ).yaw
								  : 0.f;
		if ( checkpoint.enabled() ) {
			need( i == 0 && !ticks, "Cannot relocate a live campaign" );
			std::optional<Recovery> effort;
			if ( auto saved = cast.restore( progress, &procession, &effort ) ) {
				if ( effort )
					rig = Rig( *effort );
				pos = saved->positionCm;
				rig.yaw = saved->yawRadians;
				place = City::district( pos );
			}
		}
		residency.initialize( entities, playerEntity, cameraEntity );
		rig.attachEyes( eyeStudy );
		rig.attachDress( dressStudy );
		rig.attachSettings( settingStudy );
		rig.attachSurfaces( contactSkin );
		rig.position = pos;
		rig.attachStrands( strandStudy );
		cameraLevelCm = pos.z;
		stream();
		flock.locate( entities, city, pos );
		runway.locate( entities, city, pos );
		// Only the streamed architecture can distinguish an open floor
		// from a point inside a pillar. Never write back a rejected start.
		if ( i == -1 )
			need( city.canStand( pos ), "Obstructed traversal approach" );
		if ( checkpoint.enabled() ) {
			need( city.canStand( pos ), "Campaign start obstructed by architecture. Save left untouched." );
			checkpoint.step( rig, cast, procession );
		}
		setPortrait( i == 0 && apparition < 0 );
		if ( apparition >= 0 ) {
			yaw += apparition == 21 ? -.214f : .37f;
			pitch = apparition == 21 ? -.131f : -.032f;
		}
		procession.review( apparition );
		procession.step( 0, pos, {}, nullptr, nullptr, nullptr, &entities );
		if ( i >= 10 && i < 10 + Cast::encounters ) {
			yaw = .17f;
			pitch = ( i == 26 || i == 28 ) ? -.115f : i == 27 ? -.07f : .075f;
		}
		cast.step( 0, rig.position, city );
		residency.publish( entities, cast, procession );
		procession.RegisterContact( cast );
		dynamics.reset( city, rig.position, cast, entities );
		chime.Step( rig.position, yaw, cast, procession );
		const auto head = eyeFrame();
		player::Viewfinder::reset( entities, cameraEntity );
		wet_lens::clear( entities, cameraEntity );
		filterCut = true;
		playerWork.reset( entities, playerEntity, cameraEntity, rig.changes(), cameraLevelCm, head,
						  incident( head ), pupil );
	}
	int encounter = -1;
	void reviewMark( uint16_t code ) {
		if ( !review || log )
			return;
		if ( code >= '1' && code <= '7' ) {
			mark( code - '1' );
			return;
		}
		if ( code == '[' || code == ']' ) {
			if ( encounter < 0 )
				encounter = code == ']' ? 0 : Cast::encounters - 1;
			else
				encounter = ( encounter + ( code == ']' ? 1 : Cast::encounters - 1 ) ) % Cast::encounters;
		} else if ( code == '8' || code == '9' || code == '0' || code == '-' ) {
			encounter = code == '8' ? 16 : code == '9' ? 17 : code == '0' ? 18 : 19;
		} else
			return;
		mark( 10 + encounter );
	}
	void creature( int i ) { mark( 0, 0, i ); }
	player::Schedule::Head eyeFrame() const {
		const auto& skull = rig.bones[2];
		const auto bind = resources::Follow::Dancer.data.eyeOffsetCm;
		const auto point = simd_mul( skull, simd_make_float4( bind, 1.f ) ).xyz;
		return { rig.position + applause::local( point, -rig.yaw ),
				 simd_normalize( applause::local( skull.columns[0].xyz, -rig.yaw ) ) };
	}
	player::Incident incident( player::Schedule::Head head ) const {
		const auto [point, axis] = head;
		const lighting::Daylight sky( city.climate( point, false ) );
		const float local = city.windowAtEye( point, axis ) + city.gasAtEye( point, axis, gasService.view() );
		return player::eyeField( sky, point, axis, local, city.climate( point ).sheltered );
	}
	V4 RootSample() const { return vec( rig.position, rig.yaw ); }
	V4 GaitSample() const { return { rig.phase, rig.speed, rig.breath, pupil }; }
	// Resolve the control axes once. Record the world-space command so
	// an observation camera never steers the character during replay.
	void advanceCommand( const Controls::Command& command, float heading ) {
		applyCommand( { worldWish( heading, command.forward, command.side ), command.sprint, command.jump,
						command.dash, command.parry, command.focus, command.intent } );
	}
	void steer( const player::Command& input ) {
		if ( !input.focus )
			focusId = 0;
		auto sight = perceive( rig, city, cast, procession, focusId );
		if ( input.focus && !focusId && sight.visualTarget() ) {
			focusId = sight.visualTarget();
			sight = perceive( rig, city, cast, procession, focusId );
		}
		// Reuse the actual visible point selected by perception. A rear
		// impact cannot acquire a new camera target.
		const bool attending =
			sight.visualTarget() && ( sight.fixed || sight.challenger || sight.warning > 0 || sight.loom > 0 );
		if ( attending ) {
			const player::ObservePair pair{ sight.markCm - rig.position,
											{ cosf( rig.yaw ), sinf( rig.yaw ) },
											sight.interest,
											sight.breadth,
											sight.warning,
											sight.overhead,
											sight.loom,
											sight.fixed };
			player::Viewfinder::observe( entities, cameraEntity, &pair );
		} else {
			player::Viewfinder::observe( entities, cameraEntity, nullptr );
		}
		rig.stepTick( input.wish, input.sprint, city, cast, input.jump, input.dash, sight, input.parry,
					  input.intent, &entities );
		if ( profile )
			combat::reportImpact( ticks, rig );
	}
	void resolveContacts( double quantum, bool relocate ) {
		const auto recipient = receiver( rig, rig.parryTarget() );
		// Borrow the current simulation origin and solids before physics
		// advances the same interval. Empty scenes do no cover queries.
		const auto cover = procession.inFlight() ? combat::Cover{ dynamics.originCm(), dynamics.surfaces(),
																  dynamics.fixtures(), dynamics.bodies() }
												 : combat::Cover{};
		procession.step( quantum, rig.position, recipient, &residents, &city, &cover, &entities );
		// Read the addressed placement before a departing receiver is evicted.
		const auto listenerSite = recipient.gloves.body.start[applause::Receipt::Head];
		impacts.observe( entities, cameraEntity, rig.injuryEvents(), procession.enemyEvents(),
						 rig.position + recipient.centre( listenerSite ), yaw, quantum,
						 procession.intercept().deflection );
		if ( relocate )
			stream();
		cast.step( quantum, rig.position, city );
		residents.sample( city, cast, procession, quantum );
		flock.observeTicks( entities, city, rig.position, rig.speed, 1 );
		runway.observeTicks( entities, city, rig.position, rig.speed, 1 );
		residency.publish( entities, cast, procession );
		procession.RegisterContact( cast );
		stepPhysics( recipient );
		chime.Step( rig.position, yaw, cast, procession );
	}
	void recordInput( const player::Command& raw ) {
		const auto& [wish, sprint, jumpPulse, dashPulse, parryPulse, focus, actions] = raw;
		if ( log && log->size() < maxTicks ) {
			log->inputs.push_back(
				{ wish,
				  yaw,
				  pitch,
				  zoom,
				  cameraLevelCm,
				  sprint,
				  jumpPulse,
				  dashPulse,
				  logCut,
				  rig.dashing(),
				  rig.longJump(),
				  answers,
				  RootSample(),
				  GaitSample(),
				  rig.digest(),
				  witnessStamp(),
				  commandStamp( ticks, wish, sprint, jumpPulse, dashPulse, answers, yaw, pitch, zoom, logCut,
								parryPulse, focus, actions ),
				  poseStamp( rig.bones, rig.muscles, rig.skirt, rig.hair, rig.face, rig.neckline, rig.hands,
							 rig.settings, clothStamp( rig.clothField() ), rig.temple,
							 strandStamp( rig.strandFrames() ), rig.carried ),
				  procession.Snapshot(),
				  parryPulse,
				  focus,
				  actions } );
			if ( log->size() % recording::ticksPerFrame == 0 )
				log->hear( *this );
			logCut = false;
			answers = 0;
		}
	}
	// Input and contact integration share one command interval. Other owners
	// receive elapsed time or change notifications. Neither presentation nor
	// the tape sequence drives an entity-wide update.
	void applyCommand( const player::Command& raw ) {
		ORRA_PROFILE_SCOPE( planningAudio ? "Audio plan tick" : "SaintOrra.Tick" );
		constexpr double interval = 1. / SimulationHz;
		const auto input = playerWork.accept( entities, playerEntity, raw );
		const bool changed = city.weatherFor( interval, entities, gasService );
		{
			ORRA_PROFILE_SCOPE( planningAudio ? "Audio plan steering" : "Steering and rig" );
			steer( input );
		}
		const auto head = eyeFrame();
		const auto work = playerWork.publish(
			rig.changes(), { rig.position.z, rig.supportZ(), rig.bodyLevelCm(), rig.airborne() }, head, changed,
			city.sky.cell.flash > 0.f );
		const auto firstSample = impacts.opening().sample;
		{
			ORRA_PROFILE_SCOPE( planningAudio ? "Audio plan contacts" : "Contacts and world" );
			resolveContacts( interval, work.relocate );
		}
		playerWork.service(
			entities, playerEntity, cameraEntity, head, [this]( auto sample ) { return incident( sample ); },
			cameraLevelCm, pupil );
		exposeFilter( float( interval ), firstSample );
		if ( log )
			recordInput( raw );
		++ticks;
		if ( checkpoint.enabled() && ( work.checkpoint || cast.dirty() || checkpoint.needsService() ) )
			checkpoint.stepAsync( rig, cast, procession );
	}

	// One physical camera solution for the receiver and the renderer.
	// A command sees its completed interval before its replay stamp is made.
	::game::orra::lighting::ShotMark optics( uint64_t commandIndex, bool cut ) {
		V3 eyeArea = simd_mul( simd_mul( translate( rig.position - origin, rig.yaw ), rig.bones[2] ),
							   V4{ 6.16f, 0, 154.92f, 1 } )
						 .xyz;
		float span = std::clamp( zoom, 0.f, 1.f );
		const V3 travel = cameraRig.travelAnchor( rig.position, cameraLevelCm, commandIndex, 1. / SimulationHz, cut );
		V3 target = eyeArea * ( 1.f - span ) + ( travel - origin ) * span;
		const auto& marks = cameraRig.marks();
		target.z += marks.eyeOffsetCm * ( 1.f - span );
		float lens = zoom < 0 ? marks.portraitMm - marks.closeSlope * zoom
							  : marks.portraitMm + ( marks.travelMm - marks.portraitMm ) * span;
		float dist = zoom < 0 ? marks.portraitBoom + marks.closeBoomSlope * zoom
							  : marks.portraitBoom + ( marks.travelBoom - marks.portraitBoom ) * zoom;
		const auto composition = player::Viewfinder::read( entities, cameraEntity )
									 .compose( yaw, pitch, lens, dist, study ? 0.f : span );
		const auto [viewYaw, tilt, mm, boom, pan] = composition;
		dist = boom;
		lens = mm;
		const V3 reference = target;
		target += pan;
		const V3 forward = { cosf( tilt ) * cosf( viewYaw ), cosf( tilt ) * sinf( viewYaw ), -sinf( tilt ) };
		V3 eye = target - forward * dist;
		auto& travelHead = cameraRig.boom();
		bool atRequest = false;
		if ( span > .15f && !study && studySite < 0 ) {
			const V3 pivot = target + origin, request = eye + origin;
			const V3 placed = travelHead.place( city, pivot, request, commandIndex, 1.f / SimulationHz, cut );
			// City reconstructs the open endpoint along its ray. Preserve
			// the physical mark when it did not change the requested view.
			atRequest = simd_equal( placed, pivot + ( request - pivot ) );
			if ( !atRequest )
				eye = placed - origin;
		} else {
			travelHead.release();
		}
		if ( studySite >= 0 ) {
			const auto shot = cast.framing( studySite );
			const V3 size = shot.sizeCm;
			const float progress =
				float( commandIndex - siteTick ) / ( 2.f * ( Cast::reviewFrames( studySite ) - 1 ) );
			const float angle = .31f + .18f * cosf( kPi * progress );
			const float field = std::max( size.z, ( size.y + .45f * size.x ) * float( height ) / width );
			target = shot.centreCm - origin;
			lens = 35.f;
			dist = 1.19f * field * lens * float( width ) / ( 36.f * height ) + .36f * size.x;
			const auto offset = simd_normalize( V3{ -cosf( angle ), -sinf( angle ), .071f } ) * dist;
			eye = city.camera( target + origin, target + offset + origin ) - origin;
			if ( simd_length( eye - target ) < .57f * field )
				throw std::runtime_error( "Study camera obstructed at " + string( Cast::title( studySite ) ) );
		} else if ( study ) {
			// A fixed reference height prevents lens pumping on a moving crown.
			// No actors or lamps move for this camera.
			const bool isolated = procession.Snapshot().isolated >= 0;
			V3 base;
			float cm;
			if ( isolated ) {
				need( procession.visible.size() == 1, "Missing isolated study subject" );
				const auto& subject = procession.visible.front();
				cm = procession.heightCm( subject.action );
				base = subject.pos;
			} else {
				const auto& list = cast.visible;
				auto at = Cast::sight( Cast::bellWidow ).xy + V2{ 520, 0 };
				auto subject = std::find_if( list.begin(), list.end(), [&]( const Actor& a ) {
					return a.bellCue && simd_distance( a.pos.xy, at ) < 1.f;
				} );
				need( subject != list.end(), "Missing gallery study subject" );
				base = subject->pos;
				cm = 226.f;
			}
			const float angle = float( commandIndex ) * ( kPi / 480.f );
			const float near = .5f - .5f * cosf( angle );
			const int subjectId = procession.Snapshot().isolated;
			const bool court = subjectId == 19;
			const float turn = court ? -.12f + .12f * near : .33f - .43f * near;
			const float atHeight = !isolated		 ? .752f
								   : court			 ? .58f
								   : subjectId == 10 ? .437f
								   : subjectId == 20 ? .51f
													 : .61f;
			const float tight = !isolated		  ? .337f
								: court			  ? .423f
								: subjectId == 10 ? .845f
								: subjectId == 20 ? .615f
												  : .73f;
			target = base - origin + V3{ 0, 0, cm * ( .5f + ( atHeight - .5f ) * near ) };
			lens = 62.f;
			dist = cm * ( 1.19f + ( tight - 1.19f ) * near ) * lens * float( width ) / ( 36.f * height );
			if ( subjectId == 21 ) {
				// Sight both ends of the flight lane. The orbit stays outside
				// the palm silhouette even at full extension over the player.
				target = base - origin + V3{ -282, 0, 141 };
				lens = 44.f;
				dist = 1210.f;
			}
			if ( ( subjectId == 22 || subjectId == 23 || subjectId == 30 ) && !detail ) {
				// A full stroke should hold its planted support and upper contour in
				// the picture together, regardless of the size of the eye or crown.
				target = base - origin + V3{ 0, 0, cm * .489f };
				lens = 51.f;
				dist = cm * ( 1.345f - .051f * near ) * lens * float( width ) / ( 36.f * height );
			}
			float arc = subjectId == 21 ? -1.10f + .14f * near : turn;
			if ( !detail && subjectId == 22 ) {
				arc = -.84f - .32f * near;
				lens = 41.f;
				dist = 1306.f;
				target = base - origin + V3{ -269.f, 0, 206.f };
			}
			if ( !detail && subjectId == 23 ) {
				arc = -.91f - .22f * near;
				lens = 40.f;
				dist = 1290.f;
				target = base - origin + V3{ -255.f, 0, 134.f };
			}
			if ( detail ) {
				// Focus on an upper feature from inside the approach lane.
				// The same mesh, shadow maps, projections and time are in use.
				const float h = subjectId == 21 ? 203.f : subjectId == 23 ? 197.f : cm * .681f;
				target = base - origin + V3{ 0, 0, h };
				lens = subjectId == 21 ? 54.f : 52.f;
				arc = -.042f + .326f * sinf( .00887f * commandIndex );
				if ( subjectId == 21 ) {
					const float t = float( commandIndex );
					const auto& actor = procession.visible.front();
					const auto pose = actorLinks( 21, actor.phase, actor.aim );
					const V3 pupil = simd_mul( pose[2], V4{ -18, 0, 201, 1 } ).xyz;
					target = base - origin + simd_act( simd_quaternion( actor.yaw, V3{ 0, 0, 1 } ), pupil );
					arc = .016f - 1.13f * applause::pulse( t, 24.f, 83.f, 119.f, 178.f ) +
						  1.27f * applause::pulse( t, 189.f, 239.f, 270.f, 338.f ) +
						  3.14f * applause::pulse( t, 345.f, 472.f, 501.f, 651.f );
				}
				dist = subjectId == 21 ? 319.f : std::min( 556.f, cm * 2.47f );
				if ( subjectId == 22 ) {
					const auto& actor = procession.visible.front();
					const auto pose = courtJoints( actor.load, actor.phase );
					const V3 cheek = moveLink( V3{ 16, 0, 382 }, pose.link[5], false );
					target = base - origin + V3{ -cheek.x, -cheek.y, cheek.z + 14.f };
					const float fold = court::arrest( actor.phase );
					arc = .185f + .77f * near + .205f * fold;
					dist = 342.f + 98.f * fold;
					lens = 57.f;
				}
				if ( subjectId == 23 ) {
					const auto& actor = procession.visible.front();
					auto palette = galleryJoints( actor.load, actor.phase );
					const V3 local = moveLink( V3{ 24, 0, 483 }, palette.link[6], false );
					target = base - origin + simd_act( simd_quaternion( actor.yaw, V3{ 0, 0, 1 } ), local );
					arc = .765f - .505f * near;
					dist = 490.f;
					target.z += 45.f;
				}
			}
			if ( subjectId == 4 ) {
				if ( detail ) {
					const auto& subject = procession.visible.front();
					V3 bead = ashFocus( subject.load, subject.phase );
					target = base - origin + V3{ -bead.x, -bead.y, bead.z };
					arc = .31f - .67f * near;
					dist = 174.f;
					lens = 67.f;
				} else {
					target = base - origin + V3{ -237, 0, 141 };
					arc = -.641f - .192f * near;
					dist = 1260.f;
					lens = 41.f;
				}
			}
			if ( subjectId == 3 ) {
				const auto& actor = procession.visible.front();
				if ( detail ) {
					const auto pose = vow::joints( actor.load, actor.phase );
					const auto helm = vow::site( pose, vow::Helm, V3{ 18, 0, 15 } );
					target = base - origin + vow::turn( helm - V3{ 0, 0, 26 } );
					arc = -.24f + .43f * near;
					dist = 428.f;
					lens = 49.f;
				} else {
					target = base - origin + vow::turn( V3{ 202.f, -25.f, 214.f } );
					arc = -.23f - .44f * near;
					dist = 1250.f;
					lens = 41.f;
				}
			}
			if ( subjectId == 2 ) {
				const auto& actor = procession.visible.front();
				const auto body = pillar::carriage( actor.phase, actor.load );
				if ( detail ) {
					const auto helm = pillar::head( body, actor.load, actor.phase ).at;
					auto local = pillar::between( body.breast, helm, .72f );
					target = base - origin + V3{ -local.x, -local.y, local.z };
					arc = .31f - .86f * near;
					dist = 351.f;
					lens = 49.f;
				} else {
					target = base - origin + V3{ -body.hip.x - 39.f, -5.f, 164.f };
					arc = .37f + .39f * near;
					dist = 961.f;
					lens = 41.f;
				}
			}
			if ( subjectId == 30 ) {
				// Observe from the south end of the same bridge. Hold a
				// broad enough view for the pole, breaking crest and lip.
				const auto& actor = procession.visible.front();
				const auto pose = ferryJoints( actor.load, actor.phase );
				const auto face = quay::world( moveLink( V3{ 21, 0, 279 }, pose.link[5], false ) );
				target = base - origin + ( detail ? face - V3{ 0, 0, 49 } : V3{ -264, 0, 112 } );
				arc = detail ? -.19f - .36f * near : 1.42f - .19f * near;
				lens = detail ? 52.f : 36.f;
				dist = detail ? 398.f : 1075.f;
			}
			if ( subjectId == 12 ) {
				const auto& actor = procession.visible.front();
				const auto pose = kiln::joints( actor.load, actor.phase );
				const auto trunk = ( kiln::site( pose, 1 ) + kiln::site( pose, 2 ) ) * .5f;
				const auto jaw = kiln::site( pose, 4, V3{ 16, 0, 3 } );
				const float t = kiln::seconds( actor.phase );
				const float jump = kiln::envelope( t, 1.234f, 1.693f, 2.278f, 2.866f );
				const auto focus =
					detail ? jaw + .17f * jump * ( trunk - jaw ) + kiln::Z * ( 7.f - 6.f * jump )
						   : V3{ .72f * trunk.x + 76.f, .72f * trunk.y, 76.f + .32f * ( trunk.z - 80.f ) };
				target = actor.pos - origin + simd_act( simd_quaternion( actor.yaw, V3{ 0, 0, 1 } ), focus );
				arc = detail ? -.421f - .533f * near : -.632f - .468f * near;
				lens = detail ? 49.f : 40.f;
				dist = detail ? 221.f + 41.f * jump : 600.f;
			}
			if ( subjectId == 31 ) {
				const auto& actor = procession.visible.front();
				const auto pose = rook::joints( actor.load, actor.phase );
				const float t = actor.phase > 1.f ? actor.phase - 1.f : actor.phase;
				const float flight = rook::pulse( t, .145f, .318f, .896f, .995f );
				const auto trunk = rook::site( pose, 0, V3{} );
				const auto bill = rook::site( pose, 2, V3{ 22, 0, -3 } );
				const auto focus = detail ? rook::blend( bill, trunk, .44f * flight )
										  : rook::blend( V3{ 0, 0, 137 }, trunk, flight );
				target = actor.pos - origin + simd_act( simd_quaternion( actor.yaw, V3{ 0, 0, 1 } ), focus );
				arc = detail ? .34f + .349f * near : .44f + .515f * near;
				lens = detail ? 46.f : 40.f;
				dist = detail ? 239.f + 294.f * flight : 724.f + 284.f * flight;
			}
			V3 offset =
				simd_normalize( V3{ -cosf( arc ), -sinf( arc ),
									subjectId == 21
										? ( detail ? -.083f +
														 1.24f * applause::pulse( float( commandIndex ), 29.f,
																				  99.f, 128.f, 216.f ) +
														 .87f * applause::pulse( float( commandIndex ), 234.f,
																				 369.f, 486.f, 612.f )
												   : .16f )
										: .045f } ) *
				dist;
			if ( subjectId == 30 )
				offset = simd_normalize( V3{ -cosf( arc ), -sinf( arc ), detail ? .083f : .48f } ) * dist;
			if ( wristView ) {
				const auto& actor = procession.visible.front();
				int n = wristView - 1;
				const auto link = actorLinks( 21, actor.phase, actor.aim )[n];
				auto site = [&]( V3 p ) {
					return actor.pos - origin +
						   simd_act( simd_quaternion( actor.yaw, V3{ 0, 0, 1 } ),
									 simd_mul( link, vec( applause::placed( n, p ), 1.f ) ).xyz );
				};
				target = site( V3{ 4, 59, 22 } );
				V3 normal = simd_normalize( site( V3{ 4, 59, 0 } ) - target );
				V3 dorsal = simd_normalize( site( V3{ -16, 59, 22 } ) - target );
				V3 side = simd_normalize( site( V3{ 4, 79, 22 } ) - target );
				const float palmTurn = applause::pulse( float( commandIndex ), 26, 88, 180, 261 );
				target += palmTurn * ( site( V3{ -9, 59, 49 } ) - target );
				lens = 62.f + 10.f * palmTurn;
				dist = 276.f;
				offset =
					simd_normalize( normal * ( 1.f - .90f * palmTurn ) + dorsal * ( .43f + .68f * palmTurn ) +
									side * ( .11f + .29f * sinf( .031f * commandIndex ) ) ) *
					dist;
				if ( palmView ) {
					// Head-on first, followed by a light-raking three-quarter.
					// Follow the same frame that carries the game hand.
					target = site( V3{ 19, 58, 80 } );
					lens = 47.f;
					dist = 432.f;
					offset = simd_normalize( -dorsal + side * ( .26f * sinf( .024f * commandIndex ) - .093f ) +
											 normal * .17f ) *
							 dist;
				}
				if ( nailView ) {
					// Inspect the distal margin on a closing hand. Use the
					// same terminal transform as the draw and solver.
					const int finger = n ? 2 : 0;
					const auto& ray = applause::hand[n][finger];
					const auto digits = applause::articulate( actor.aim );
					auto terminal = [&]( V3 point ) {
						V3 q = moveDigit( applause::placed( n, point ), digits, 5 * n + finger, 3.f, false );
						return actor.pos - origin +
							   simd_act( simd_quaternion( actor.yaw, V3{ 0, 0, 1 } ),
										 simd_mul( link, vec( q, 1.f ) ).xyz );
					};
					const V3 base = ray.d + .39f * ( ray.c - ray.d ) - V3{ 5, 0, 0 };
					target = terminal( base );
					const V3 nail = simd_normalize( terminal( base - V3{ 5, 0, 0 } ) - target );
					const V3 right = simd_normalize( terminal( base + V3{ 0, 5, 0 } ) - target );
					lens = 141.f;
					dist = 295.f;
					offset = simd_normalize( nail + .42f * sinf( .027f * commandIndex + .74f ) * right ) * dist;
				}
				// Maintain the boom length as the posed wrist tips downward.
				const float low = 14.f - target.z - origin.z;
				const float z = std::clamp( offset.z, std::max( -.92f * dist, low ), .92f * dist );
				if ( simd_length( offset.xy ) < .01f )
					offset.xy = V2{ -1, 0 };
				offset.xy = simd_normalize( offset.xy ) * sqrtf( dist * dist - z * z );
				offset.z = z;
			}
			eye = city.camera( target + origin, target + offset + origin ) - origin;
			need( simd_length( eye - target ) > cm * .6f, "Study camera obstructed" );
		}
		const float focus = atRequest ? dist : simd_length( eye - target );
		// If masonry shortens the travel boom, keep space for the
		// boots without pulling the eye through the wall.
		const float wide = 1.f - lightFalloff( ( span - .8f ) * 5.f );
		lens *= 1.f - wide * std::clamp( 1.f - focus / dist, 0.f, .36f );

		return { eye, target, lens, span, focus, reference };
	}
	void exposeFilter( float interval, uint64_t firstSample ) {
		const auto& air = dynamics.atmosphere();
		const auto& filter = wet_lens::read( entities, cameraEntity );
		// Camera dynamics use the simulation clock even with a dry front element.
		std::optional<float> skyScale;
        if ( cameraRig.automatic() ) {
            // Immutable simulation-time observation. The draw still publishes
            // the meter state at the ordinary rendering barrier.
            auto body=rig.position;
            body.z=rig.bodyLevelCm();
            const auto sample = lighting::survey(cameraEntity, playerEntity, {compensation}, {body})
                .run({entities, lighting::Conditions{city.climate(rig.position,false),origin}});
            need(bool(sample),"No calibrated sky meter reading for the active camera");
            skyScale=sample.value().sensor.light.exposure;
        }
        const auto& lens = cameraRig.locate( optics( ticks + 1, filterCut ), ticks + 1, interval, filterCut, skyScale );
		if ( wet_lens::active( filter, air ) ) {
			const auto mount = wet_lens::mount( lens.positionCm + origin, lens.forward(), filter.dimensions() );
			wet_lens::expose( entities, cameraEntity, air, dynamics.gravity(), mount, interval, filterCut,
							  // World owns both exposure above the supply column and the
							  // upwind segment. A vertical-only veto would hide driven rain.
							  mount.centreCm.z < City::shelterFloorCm,
							  [this]( V3 a, V3 b ) { return dynamics.rainBlocked( a, b ); } );
			// Read only the successful publication, even if a bead was
			// already merged or departed before the end of this tick.
			const auto& accepted = wet_lens::read( entities, cameraEntity );
			filterTrack.commit( accepted.film().contacts, accepted.dimensions().outerMm, wet_lens::density,
								firstSample, impacts.opening().sample );
		}
		filterCut = false;
	}
	// Snapshot the main thread only between phases. Wall times are inclusive,
	// so child scopes must never be added to their parents or to GPU totals.
	void reportHost( const char* phase, uint64_t begin = 0, uint64_t previous = 0 ) const {
		const auto written = profiler->totalCpuSamplesRecorded() - previous;
		const auto scopes = profiler->computeScopeStats( begin );
		uint64_t measured = 0;
		for ( const auto& scope : scopes ) {
			measured += scope.callCount;
			fprintf( stderr, "%s host %.*s n=%llu inclusive ms sum %.3f p50 %.3f p95 %.3f max %.3f\n",
					 phase, int( scope.name.size() ), scope.name.data(), (unsigned long long)scope.callCount,
					 scope.totalNs / 1.e6, scope.p50Ns / 1.e6, scope.p95Ns / 1.e6, scope.maxNs / 1.e6 );
		}
		fprintf( stderr, "%s host samples retained %llu of %llu\n", phase, (unsigned long long)measured,
				 (unsigned long long)written );
	}
	void reportLens() const {
		fprintf( stderr, "Camera samples %llu interpolated, %llu constrained, %llu endpoints, "
						 "Frontier fit generation %llu\n",
				 (unsigned long long)cameraSamples.blended, (unsigned long long)cameraSamples.constrained,
				 (unsigned long long)cameraSamples.endpoints, (unsigned long long)uploadedLens );
		const auto& drops = wet_lens::read( entities, cameraEntity ).film().sum;
		fprintf( stderr, "Camera cover diverted %llu of %llu approaching drops\n",
				 (unsigned long long)drops.sheltered, (unsigned long long)( drops.sheltered + drops.impacts ) );
		fprintf( stderr, "Camera glass taps %llu, arrival capacity loss %llu\n",
				 (unsigned long long)filterTrack.opening(), (unsigned long long)filterTrack.losses() );
		const auto& f = wet_lens::read( entities, cameraEntity ).film();
		const auto& s = f.sum;
		fprintf( stderr,
				 "Camera cover %llu impacts, %llu merges, %llu exits, %llu overflow, %u retained. Water mm3 in "
				 "%.5f held %.5f evaporated %.5f out %.5f. %u wet pictures peak %u caps, stamp %016llx\n",
				 s.impacts, s.merges, s.departures, s.overflows, f.count, s.caughtMm3, f.storedMm3(), s.dryMm3,
				 s.lostMm3, wetPictures, maxVisible, wet_lens::stamp( f ) );
	}
	void update( float phase = 1.f, float frameSeconds = 0.f, bool seek = false ) {
		const auto take = rig.listeningSample();
		const float age = float( take ) / ::engine::core::SimulationHz;
		rig.pose( age );
		auto& pose = view.now;
		view.prev = pose;
		pose.model = translate( rig.position - origin, rig.yaw );
		std::copy_n( rig.bones, 18, pose.bones );
		std::copy_n( rig.muscles, 28, pose.muscle );
		pose.frame = { listeningKey( take ), float( stride ), rig.breath, rig.flush };
		lidHistory.previous = lidHistory.now;
		lidHistory.now = lidSupport( rig.eyes );
		if ( cut )
			lidHistory.previous = lidHistory.now;
		temples.prev = cut ? rig.temple : temples.now;
		temples.now = rig.temple;
		cervical.prev = cervical.now;
		cervical.now = Nell::Cervical( pose.frame.x, rig.yokeWeight );
		pose.stress = rig.face.stress;
		cervical.now.face = rig.face;
		cervical.now.collar = rig.neckline;
		cervical.now.carried = rig.carried;
		handHistory.previous = cut ? rig.hands : handHistory.now;
		handHistory.now = rig.hands;
		settingHistory.update( rig.settings, cut );
		clothFrames.update( rig.clothField(), cut );
		strandHistory.update( rig.strandFrames(), cut );
		const float bodyLevel = rig.bodyLevelCm();
		std::copy_n( rig.transport, 4, cervical.now.transport );
		std::copy_n( rig.skirt, 48, cervical.now.skirt );
		if ( cut )
			cervical.prev = cervical.now;
		V3 body = rig.position;
		body.z = bodyLevel;
		const auto sampled =
			lighting::resolveLight( entities, cameraEntity, playerEntity, { compensation }, { body },
									{ city.climate( rig.position, false ), origin } );
		if ( !sampled ) {
			if ( const auto* failure = std::get_if<Delivery>( &sampled.error() ) )
				throw std::runtime_error( *failure == Delivery::Stale ? "Stale lighting entity"
																	  : "Missing lighting component" );
			throw std::runtime_error(
				"Invalid light input " +
				std::to_string( unsigned( std::get<lighting::LightError>( sampled.error() ) ) ) );
		}
		// A resize or the first picture of a copied take discards display
		// history. Keep the physical mount already solved for this command.
		cameraRig.locate( optics( ticks, filterCut ), ticks, 1.f / SimulationHz, filterCut,
						  sampled.value().sensor.light.exposure );
		if ( cut || phase >= 1.f ) {
			phase = 1.f;
			++cameraSamples.endpoints;
		} else if ( !cameraRig.clearAt( city, origin, phase ) ) {
			phase = 1.f;
			++cameraSamples.constrained;
		} else {
			++cameraSamples.blended;
		}
		cameraRig.setPresentationAlpha( phase, frameSeconds, cut || seek );
		// Preserve the projection order. MetalFX describes the point sampled
		// in the pixel, opposite to the displacement of the projected image.
		const auto halton = temporalProfile.jitterPxForFrame( frame );
		const V2 sampleOffset = temporalProfile.enabled ? V2{ -halton.x, halton.y } : V2{};
		const V2 j = ::engine::render::frontier::frontier_math::jitterPxToNdc( sampleOffset, width, height );
		const auto shot = cameraRig.expose( width, height, j );
		const auto eye = shot.eyeCm;
		const auto focus = shot.focusCm;
		pose.clip = shot.clip;
		// Every phase is strictly within a half pixel. Project the unjittered
		// view through a one-pixel guard on every edge for visibility only.
		// Held views retain the same static draw list across all phases.
		staticClip = shot.stable;
		for ( auto& c : staticClip.columns )
			c.xy *= V2{ width / ( width + 2.f ), height / ( height + 2.f ) };
		pose.eyes = vec( eye, shot.focalPx );
		const auto& sensor = sampled.value().sensor;
		const V3 receiver = sampled.value().receiver.localCm;
		const auto before = district.receiver.changes;
		auto& supply = district.supply;
		if ( supply.synchronize( gasService.view(), city.lights, origin, district.palette, city.placement,
								 [&]( const std::vector<uint8_t>& values ) {
									 district.altered =
										 values.empty() ? nil
														: makeBuffer( values, @"Service adjusted gaslight" );
									 lightBytes += values.size();
								 } ) )
			district.receiver.invalidate();
		localShadows.serviceOffset = supply.gainOffset();
		const auto& lamps =
			district.receiver.bind( supply.incident( city.lights ), origin, receiver, city.placement );
		receiverChanges += district.receiver.changes - before;
		std::copy( lamps.lights.begin(), lamps.lights.end(), view.light );
		localShadows.weights = V4{ lamps.weight.x, lamps.weight.y, 0, 0 };
		localShadows.hair = lamps.hair;
		std::copy( lamps.ids.begin(), lamps.ids.end(), localShadows.lampIDs );
		fixture::select( localShadows, district.palette, city.placement );
		localShadows.kiln = procession.exhaust( origin, eye );
		auto projector = [&]( int i ) {
			if ( !lamps.weight[i] )
				return matrix_identity_float4x4;
			const V3 lamp = view.light[i].xyz;
			return lightProjection( lamp, receiver, .96f, 1.f, 52.f, 2800.f );
		};
		view.sun = projector( 0 );
		localShadows.other = projector( 1 );
		const auto& sky = sensor.light;
		view.moonDirection = sky.source;
		view.climate = sky.climate;
		view.direct = sky.direct;
		localShadows.weather = sky.weather;
		// Only the liquid component is split into clear resolved particles and
		// smooth extinction. Ice and fog keep their own phase coefficients.
		view.rainSigma =
			physics::field::smoothRain( dynamics.atmosphere() ) + .0066f * ( sky.weather.z + sky.weather.w );
		auto& strike = localShadows.strike;
		view.bolt = channel.project( strike, sky.discharge, origin, receiver, weather::Sky::cloudBaseCm );
		if ( view.bolt.w > 0.f ) {
			if ( !stormDepth ) {
				stormDepth = texture( z32, @"Storm shadow", runtimeConfig.shadowStormSize );
				fprintf( stderr, "Storm shadow allocated %lu px\n", (unsigned long)stormDepth.width );
			}
			strike.projection = moonCamera( receiver, view.bolt.xyz, float( stormDepth.width ) );
			// Pixel box variance in angular units. Used by visible and reflected sky.
			strike.footprint = { .288675135f / pose.eyes.w, 0, 0, 0 };
			lighting::channel::integrate( strike, receiver, view.rainSigma, view.climate.y );
		}
		view.moon = moonCamera( receiver, view.moonDirection.xyz, float( moonDepth.width ) );

		// Tie the shadow frustum to the emitting bay. It stays in world
		// space through camera cuts and follows the streamed parcel lifetime.
		const auto& window = city.window();
		const V3 source = window.source() - origin;
		// Allow the normal bias and the reconstructed ribbon centre. The
		// shader never samples outside the source's south half-space.
		constexpr float reach = WindowReachCm + 2.f;
		const bool present =
			city.hasWindow() &&
			( fullDistrict ||
			  Visibility( staticClip ).intersects( source - reach, source + V3{ reach, 2, reach } ) );
		view.windowSource = vec( source, present ? window.strength : 0.f );
		view.windowTint = vec( window.tint, window.radius );
		view.windowShadow =
			lightProjection( source, window.aim() - origin, window.scale, 1.f, window.nearPlane, WindowFarCm, {} );

		// The 56 m moon frustum spans several centimetres per texel.
		// Reproject the very same casters at finer pitch near Nell.
		// Both local maps have a fixed footprint independent of the lens.
		constexpr float nearSpan = 144.f;
		localShadows.moon = moonCamera( receiver, view.moonDirection.xyz, float( nearMoon.width ), nearSpan );
		localShadows.weights.z = 1.f;
		const float reachToHead = simd_distance( source, receiver );
		localShadows.weights.w = present && source.y > receiver.y && reachToHead > window.nearPlane
									 ? lightFalloff( ( reachToHead - WindowReachCm ) / nearSpan )
									 : 0.f;
		if ( localShadows.weights.w > 0.f )
			localShadows.window =
				lightProjection( source, receiver, 2.f * reachToHead / nearSpan, 1.f, window.nearPlane, WindowFarCm );
		const float aperture = .05f * pose.eyes.w * shot.entrancePupilMm;
		view.viewport = { float( width ), float( height ), cut ? 0.f : .81f, aperture };
		float ratio = std::clamp( ( pose.eyes.w / focus - Groom::widePixelsPerCm ) / 10.f, 0.f, 1.f );
		const float density = 1.f - ratio * ratio * ( 3.f - 2.f * ratio );
		view.originDelta = simd_make_float4( cut ? V3{} : origin - renderedOrigin, 0.f );
		FibreDensity sampling( density );
		hairStage = sampling.stage;
		std::copy_n( cut ? sampling.width : view.radius, 8, view.priorRadius );
		std::copy_n( sampling.width, 8, view.radius );
		renderedOrigin = origin;
		// A cut copies the current projection to both poses, including its subpixel phase.
		const V2 jitterDelta = cut ? V2{} : ( sampleOffsetPx - sampleOffset ) / V2{ float( width ), float( height ) };
		sampleOffsetPx = sampleOffset;
		view.strandLod = { density, float( diagnostic ), jitterDelta.x, jitterDelta.y };
		view.focus = { focus, pupil, sensor.gain * cameraRig.skyCompensation( sky.exposure ),
					   std::abs( sky.discharge.level - submittedPulse ) };
		if ( cut )
			view.prev = pose;
	}
	static void target( MTLRenderPassDescriptor* pass, int n, Tex tex, MTLClearColor bg = { 0, 0, 0, 0 } ) {
		auto a = pass.colorAttachments[n];
		a.texture = tex;
		a.loadAction = MTLLoadActionClear;
		a.storeAction = MTLStoreActionStore;
		a.clearColor = bg;
	}
	Encoder encoder( Command cmd, MTLRenderPassDescriptor* pass, Pipeline p, NSString* name ) {
		Encoder e = [cmd renderCommandEncoderWithDescriptor:pass];
		if ( !e )
			throw std::runtime_error( std::string( "Metal refused to encode " ) + name.UTF8String );
		e.label = name;
		[e setRenderPipelineState:p];
		[e setVertexBytes:&view length:sizeof view atIndex:1];
		if ( p != shadow )
			[e setFragmentBytes:&view length:sizeof view atIndex:1];
		return e;
	}
	enum class MeshFilter { All, StaticOnly, DynamicOnly };
	void meshes( Encoder e, M4 projection, unsigned passIndex, lighting::LightView id,
				 MeshFilter filter = MeshFilter::All, bool depthPrepass = false ) {
		const bool shadeColour = ( passIndex == 2 && !depthPrepass );
		[e setVertexBuffer:surface.solved offset:0 atIndex:3];
		[e setVertexBuffer:surface.handPaint offset:0 atIndex:11];
		static constexpr FingerHistory inactive{};
		[e setVertexBytes:&inactive length:sizeof inactive atIndex:6];
		static constexpr GalleryHistory none{};
		[e setVertexBytes:&none length:sizeof none atIndex:9];
		static constexpr SurfaceMarks clean{};
		bool marked = false;
		if ( shadeColour )
			[e setFragmentBytes:&clean length:sizeof clean atIndex:6];
		Visibility volume( projection );
		auto draw = [&]( const Batch& batch, M4 model, float kind, float glow, uint32_t start, uint32_t count,
						 const Actor* actor = nullptr, float elapsed = 0, unsigned liquidBase = 0 ) {
			Object o{
				model, model, { kind, glow, 0, actor ? float( actor->bellCue ) : float( liquidBase ) }, {} };
			if ( shadeColour ) {
				if ( kind == 1.f ) {
					o.exposure = rig.surface().film();
					o.absorbed = rig.clothWater();
				} else if ( actor ) {
					const auto& coating = residents.surface( actor->instance );
					o.exposure = coating.film();
					o.absorbed = V4{} + coating.water;
				}
			}
			if ( actor ) {
				float prior = actor->phase, priorAge = elapsed;
				auto oldAim = actor->aim;
				auto oldLoad = actor->load;
				const bool hands = actor->action == 21;
				if ( shadeColour ) {
					auto previous = actorHistory.record(
						actor->instance, start, count, model, actor->phase, elapsed,
						hands && ( actor->phase > 0 || elapsed > 0 ) ? &actor->aim : nullptr, actor->load );
					o.prior = previous.model;
					o.state.z = float( previous.valid );
					prior = previous.phase;
					priorAge = previous.departure;
					oldAim = previous.aim;
					oldLoad = previous.load;
				}
				if ( &batch == &actors &&
					 !casterBounds.keep( *actor, elapsed, model, projection, batch.count, fullDistrict ) )
					return;
				if ( actor->action >= 0 ) {
					bindActor( o.joints, *actor, elapsed, shadeColour, prior, priorAge, oldAim, oldLoad );
					if ( auto data = bindFingers( *actor, oldAim, o.joints, prior, shadeColour ) ) {
						auto& fingers = *data;
						[e setVertexBytes:&fingers length:sizeof fingers atIndex:6];
						if ( actor->action == 23 ) {
							const auto locks =
								drifts.bind( procession, *actor, fingers, shadeColour, o.state.z > 0.f );
							[e setVertexBytes:&locks length:sizeof locks atIndex:9];
						}
					}
				}
			}
			if ( shadeColour && kind != 0 ) {
				const auto& injuries = kind == 1.f ? rig.injuries() : procession.injuries( actor->instance );
				if ( injuries.active() ) {
					const auto marks = impact::bindMarks( injuries );
					[e setFragmentBytes:&marks length:sizeof marks atIndex:6];
					marked = true;
				} else if ( marked ) {
					[e setFragmentBytes:&clean length:sizeof clean atIndex:6];
					marked = false;
				}
			}
			[e setVertexBytes:&o length:sizeof o atIndex:2];
			[e setVertexBuffer:batch.vertices offset:0 atIndex:0];
			[e drawIndexedPrimitives:MTLPrimitiveTypeTriangle
						  indexCount:count
						   indexType:MTLIndexTypeUInt32
						 indexBuffer:batch.indices
				   indexBufferOffset:start * 4];
		};

		if ( filter != MeshFilter::DynamicOnly ) {
			if ( depthPrepass )
				[e setRenderPipelineState:prepass[StreetDomain]];
			else if ( passIndex != 2 )
				[e setRenderPipelineState:streetDepth];
			const auto moisture =
				lighting::RayPrograms::deposit( view.climate, shadeColour && dynamics.hasPavingFilm() );
			bool tracing = true;
			auto masonry = [&]( const Masonry& batch, V3 delta, uint32_t start, uint32_t count,
								const City::Parcel* parcel = nullptr ) {
				const M4 model = translate( delta, 0 );
				if ( !depthPrepass )
					submittedTriangles[passIndex] += count / 3;
				if ( !shadeColour ) {
					draw( batch, model, 0, 0, start, count );
					return;
				}
				auto material = [&]( uint32_t first, uint32_t length, bool query ) {
					if ( tracing != query ) {
						[e setRenderPipelineState:streetSurface( query )];
						tracing = query;
					}
					++materialBatches;
					( query ? queryIndices : plainIndices ) += length;
					// UV.w is local to the immutable parcel, not the moving district.
					draw( batch, model, 0, parcel ? float( city.lightBegin( *parcel ) ) : 0.f, first, length,
						  nullptr, 0.f, parcel ? liquidRoutes.start( *parcel ) : 0u );
				};
				if ( rays.mode() == RayMode::Off || fullDistrict )
					material( start, count, rays.mode() != RayMode::Off );
				else
					batch.programs.visit( view.now.eyes.xyz - delta, moisture, start, count, material,
										  drawnWaterBound() );
			};
			visiblePages.submit( id, streamChanges, city.parcels(), origin, streets, skyline, masonry );
		}
		if ( filter == MeshFilter::StaticOnly )
			return;
		if ( sluices.count() ) {
			if ( depthPrepass )
				[e setRenderPipelineState:prepass[StreetDomain]];
			else if ( shadeColour )
				[e setRenderPipelineState:streetSurface( rays.mode() != RayMode::Off )];
			else
				[e setRenderPipelineState:shadow];
			sluices.submit( volume, fullDistrict, passIndex == 2,
							[&]( uint32_t, const Object& object, const Batch& batch ) {
								[e setVertexBytes:&object length:sizeof object atIndex:2];
								[e setVertexBuffer:batch.vertices offset:0 atIndex:0];
								[e drawIndexedPrimitives:MTLPrimitiveTypeTriangle
											  indexCount:batch.count
											   indexType:MTLIndexTypeUInt32
											 indexBuffer:batch.indices
									   indexBufferOffset:0];
							} );
		}
		if ( passIndex != 2 )
			[e setRenderPipelineState:shadow];
		if ( depthPrepass ) {
			for ( const auto& span : characterSpans ) {
				[e setRenderPipelineState:prepass[span.domain]];
				draw( nell, view.now.model, 1, 0, span.first, span.count );
			}
			[e setRenderPipelineState:prepass[CastDomain]];
		} else if ( shadeColour ) {
			for ( const auto& span : characterSpans ) {
				[e setRenderPipelineState:opaque[span.domain]];
				draw( nell, view.now.model, 1, 0, span.first, span.count );
			}
			[e setRenderPipelineState:opaque[CastDomain]];
		} else {
			draw( nell, view.now.model, 1, 0, 0, nell.count );
		}
		// Both generic pipelines are still bound here. Keep this draw
		// outside the injury, actor-history and encounter lists.
		if ( marked )
			[e setFragmentBytes:&clean length:sizeof clean atIndex:6];
		marked = false;
		doveHistory.submit( volume, fullDistrict, passIndex == 2, plumage.wingStart, doveMesh.count,
							[&]( const Object& object, uint32_t first, uint32_t count ) {
								[e setVertexBytes:&object length:sizeof object atIndex:2];
								[e setVertexBuffer:doveMesh.vertices offset:0 atIndex:0];
								[e drawIndexedPrimitives:MTLPrimitiveTypeTriangle
											  indexCount:count
											   indexType:MTLIndexTypeUInt32
											 indexBuffer:doveMesh.indices
									   indexBufferOffset:first * 4];
							} );
		ratHistory.submit( volume, fullDistrict, passIndex == 2, ratModel,
						   [&]( const Object& object, uint32_t first, uint32_t count ) {
							   [e setVertexBytes:&object length:sizeof object atIndex:2];
							   [e setVertexBuffer:ratMesh.vertices offset:0 atIndex:0];
							   [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle
											 indexCount:count
											  indexType:MTLIndexTypeUInt32
											indexBuffer:ratMesh.indices
									  indexBufferOffset:first * 4];
						   } );
		yews.submit( volume, fullDistrict, passIndex == 2, [&]( const Object& object, const Batch& batch ) {
			[e setVertexBytes:&object length:sizeof object atIndex:2];
			[e setVertexBuffer:batch.vertices offset:0 atIndex:0];
			[e drawIndexedPrimitives:MTLPrimitiveTypeTriangle
						  indexCount:batch.count
						   indexType:MTLIndexTypeUInt32
						 indexBuffer:batch.indices
				   indexBufferOffset:0];
		} );
		int active = -1;
		auto figure = [&]( Batch& batch, const Actor& a, float elapsed = 0.f ) {
			const M4 model = translate( a.pos - origin, a.yaw );
			const int slot = rigProgram( a.action );
			if ( slot != active ) {
				Pipeline program = depthPrepass
									   ? ( slot < 0 ? prepass[CastDomain] : articulated[slot].prepass )
									   : ( shadeColour
											   ? ( slot < 0 ? opaque[CastDomain] : articulated[slot].colour )
											   : ( slot < 0 ? shadow : articulated[slot].depth ) );
				[e setRenderPipelineState:program];
				active = slot;
			}
			draw( batch, model, 2, a.glow, a.start, a.count, &a, elapsed );
		};
		for ( const auto& a : cast.visible )
			figure( actors, a );
		if ( const auto* echo = cast.afterimage() )
			figure( actors, echo->actor, echo->elapsed );
		for ( const auto& a : procession.visible )
			figure( ghosts, a );
		if ( const auto* echo = procession.afterimage() )
			figure( ghosts, echo->actor, echo->elapsed );
		drawSolids( e, shadeColour, depthPrepass );
	}
	Command render( Tex output, id<CAMetalDrawable> drawable = nil, float phase = 1.f,
					float frameSeconds = 0.f ) {
		ORRA_PROFILE_SCOPE( "SaintOrra.Render" );
		if ( cpuScopeClock && cpuScopeClock->initialized() ) {
			cpuScopeClock->beginFrame( frame );
		}
		{
			::engine::telemetry::frontier::CanonicalScopedCpuSubTimer simTimer(
				cpuScopeClock.get(), ::engine::telemetry::frontier::CpuSubScopeKind::Simulation );
			update( phase, frameSeconds, drawable != nil && !( frameSeconds > 0.f ) );
		}
		lighting::Projections requests{};
		using lighting::LightView;
		requests[unsigned( LightView::Primary )] = { view.sun, localShadows.weights.x > 0.f };
		requests[unsigned( LightView::Opposed )] = { localShadows.other, localShadows.weights.y > 0.f };
		requests[unsigned( LightView::Sky )] = { view.moon, true };
		requests[unsigned( LightView::NearSky )] = { localShadows.moon, true };
		requests[unsigned( LightView::Window )] = { view.windowShadow, view.windowSource.w > 0.f };
		requests[unsigned( LightView::NearWindow )] = { localShadows.window, view.windowSource.w > 0.f &&
																				 localShadows.weights.w > 0.f };
		requests[unsigned( LightView::Storm )] = { localShadows.strike.projection, view.bolt.w > 0.f };
		requests[unsigned( LightView::Camera )] = { staticClip, true, view.now.eyes.xyz,
													V2{ float( width ), float( height ) }, 2.f };
		{
			::engine::telemetry::frontier::CanonicalScopedCpuSubTimer visTimer(
				cpuScopeClock.get(), ::engine::telemetry::frontier::CpuSubScopeKind::VisibilityCull );
			preparePhysics();
			requests[unsigned( LightView::Camera )].waterCm = drawnWaterBound();
			need( visiblePages.prepare( requests, streamChanges, fullDistrict, city.parcels(), origin, streets,
										streets.tiles(), skyline ),
				  "Cancelled visibility publication" );
			doveHistory.prepare( entities, flock, origin, cut );
			ratHistory.prepare( entities, runway, origin, cut );
			yews.prepare( entities, city, origin, cut );
			sluices.prepare( [&]( uint32_t portId ) { return dynamics.stormGate( portId ); }, origin, cut );
			if ( rays.mode() != RayMode::Off ) {
				std::array<rays::Rigid, rays::maxParcels> parts;
				size_t active = 0;
				sluices.trace( [&]( uint32_t id, M4 model, const Batch& part ) {
					parts.at( active++ ) = { id, { part.vertices, part.indices, part.count }, model };
				} );
				rays.pose( { parts.data(), active } );
			}
		}
		const uint64_t encodeStartTicks = ::engine::telemetry::frontier::readContinuousTimeTicks();
		const uint64_t passTicket =
			( !profile && passClock && passClock->available() ) ? passClock->begin() : 0u;
		Command cmd = [queue commandBuffer];
		cmd.label = @"Saint Orra";
		surface.encode(
			cmd, view, cervical, lidHistory, nell.vertices, performance, neck, faceLinks, faceFields,
			settingHistory, handHistory, clothFrames,
			passTicket ? passClock->compute( passTicket, ::game::orra::runtime::StageSurfacePoseCompute ) : nil );
		// Diagnostic only. Split submissions add scheduling overhead,
		// so do not interpret their durations as ordinary frame times.
		auto split = [&]( unsigned index, Command buffer ) {
			if ( !profile )
				return buffer;
			stages[index] = buffer;
			[buffer commit];
			[buffer waitUntilCompleted];
			return [queue commandBuffer];
		};
		auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.depthAttachment.texture = depthLight;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth = 0;
		pass.depthAttachment.storeAction = MTLStoreActionStore;
		Encoder e;
		auto depthPass = [&]( LightView id, Tex map, M4 projection, NSString* name, unsigned slot, float bias,
							  float slope, float limit, unsigned clockStage,
							  StaticShadowCache* cache = nullptr ) {
			View light = view;
			light.sun = projection;
			if ( cache && cache->depth ) {
				const bool match = cache->valid && cache->streamChanges == streamChanges &&
								   cache->fullDistrict == fullDistrict && simd_equal( cache->origin, origin ) &&
								   std::memcmp( &cache->projection, &projection, sizeof( M4 ) ) == 0;
				if ( !match ) {
					MTLRenderPassDescriptor* staticPass = [MTLRenderPassDescriptor renderPassDescriptor];
					staticPass.depthAttachment.texture = cache->depth;
					staticPass.depthAttachment.loadAction = MTLLoadActionClear;
					staticPass.depthAttachment.clearDepth = 0;
					staticPass.depthAttachment.storeAction = MTLStoreActionStore;
					e = encoder( cmd, staticPass, streetDepth, name );
					[e setVertexBytes:&light length:sizeof light atIndex:1];
					[e setDepthStencilState:writeDepth];
					[e setDepthBias:bias slopeScale:slope clamp:limit];
					meshes( e, projection, slot, id, MeshFilter::StaticOnly, false );
					[e endEncoding];
					cache->projection = projection;
					cache->origin = origin;
					cache->streamChanges = streamChanges;
					cache->fullDistrict = fullDistrict;
					cache->valid = true;
				}
				MTLBlitPassDescriptor* copyDesc =
					passTicket ? passClock->blit( passTicket, ::game::orra::runtime::StageShadowCacheCopyBlit )
							   : nil;
				auto blit = copyDesc ? [cmd blitCommandEncoderWithDescriptor:copyDesc] : [cmd blitCommandEncoder];
				blit.label = @"Copy cached static shadow depth";
				[blit copyFromTexture:cache->depth
						  sourceSlice:0
						  sourceLevel:0
						 sourceOrigin:MTLOriginMake( 0, 0, 0 )
						   sourceSize:MTLSizeMake( map.width, map.height, 1 )
							toTexture:map
					 destinationSlice:0
					 destinationLevel:0
					destinationOrigin:MTLOriginMake( 0, 0, 0 )];
				[blit endEncoding];
				MTLRenderPassDescriptor* dynPass = [MTLRenderPassDescriptor renderPassDescriptor];
				dynPass.depthAttachment.texture = map;
				dynPass.depthAttachment.loadAction = MTLLoadActionLoad;
				dynPass.depthAttachment.storeAction = MTLStoreActionStore;
				if ( passTicket )
					passClock->render( passTicket, clockStage, dynPass );
				e = encoder( cmd, dynPass, shadow, name );
				[e setVertexBytes:&light length:sizeof light atIndex:1];
				[e setDepthStencilState:writeDepth];
				[e setDepthBias:bias slopeScale:slope clamp:limit];
				meshes( e, projection, slot, id, MeshFilter::DynamicOnly, false );
				[e endEncoding];
				return;
			}
			MTLRenderPassDescriptor* shadowPass = [MTLRenderPassDescriptor renderPassDescriptor];
			shadowPass.depthAttachment.texture = map;
			shadowPass.depthAttachment.loadAction = MTLLoadActionClear;
			shadowPass.depthAttachment.clearDepth = 0;
			shadowPass.depthAttachment.storeAction = MTLStoreActionStore;
			if ( passTicket )
				passClock->render( passTicket, clockStage, shadowPass );
			e = encoder( cmd, shadowPass, shadow, name );
			[e setVertexBytes:&light length:sizeof light atIndex:1];
			[e setDepthStencilState:writeDepth];
			[e setDepthBias:bias slopeScale:slope clamp:limit];
			meshes( e, projection, slot, id, MeshFilter::All, false );
			[e endEncoding];
		};
		if ( localShadows.weights.x > 0.f )
			depthPass( LightView::Primary, depthLight, view.sun, @"Shadow", 0, -.000015f, -1.2f, -.001f,
					   ::game::orra::runtime::StageShadowPrimaryV, &shadowCachePrimary );
		if ( localShadows.weights.y > 0.f )
			depthPass( LightView::Opposed, otherLight, localShadows.other, @"Opposing gas shadow", 0, -.000015f,
					   -1.2f, -.001f, ::game::orra::runtime::StageShadowOpposedV, &shadowCacheOpposed );
		cmd = split( 0, cmd );
		depthPass( LightView::Sky, moonDepth, view.moon, @"Moon shadow", 1, -.000045f, -1.25f, -.0009f,
				   ::game::orra::runtime::StageShadowMoonV, &shadowCacheMoon );
		depthPass( LightView::NearSky, nearMoon, localShadows.moon, @"Near moon", 1, -.000003f, -1.2f,
				   -.00008f, ::game::orra::runtime::StageShadowNearMoonV );
		if ( view.bolt.w > 0.f )
			depthPass( LightView::Storm, stormDepth, localShadows.strike.projection, @"Discharge", 1, -.000045f,
					   -1.25f, -.0009f, ::game::orra::runtime::StageShadowStormV );
		cmd = split( 1, cmd );
		if ( view.windowSource.w > 0 ) {
			// The wide receiver corrects depth separately at each texel.
			depthPass( LightView::Window, windowDepth, view.windowShadow, @"Bell clerestory", 3, 0, 0, 0,
					   ::game::orra::runtime::StageShadowWindowV, &shadowCacheWindow );
			if ( localShadows.weights.w > 0.f )
				depthPass( LightView::NearWindow, nearWindow, localShadows.window, @"Near clerestory", 3, 0,
						   -1.2f, -.0002f, ::game::orra::runtime::StageShadowNearWindowV );
			cmd = split( 2, cmd );
		} else if ( profile )
			stages[2] = nil;
		pass = [MTLRenderPassDescriptor renderPassDescriptor];
		// A one-sample pipeline writes persistent textures directly. The
		// reversed-Z resolve for multiple samples keeps the nearest surface.
		const bool multisample = samples > 1;
		pass.depthAttachment.texture = multisample ? sampleDepth : depth;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth = 0;
		pass.depthAttachment.storeAction = MTLStoreActionStore;
		target( pass, 0, multisample ? sampleColor : color, { .051, .083, .121, 0 } );
		target( pass, 1, multisample ? sampleFlow : flow );
		target( pass, 2, multisample ? sampleSkin : skinLight );
		if ( multisample ) {
			pass.depthAttachment.storeAction = MTLStoreActionMultisampleResolve;
			pass.depthAttachment.resolveTexture = depth;
			pass.depthAttachment.depthResolveFilter = MTLMultisampleDepthResolveFilterMax;
			pass.colorAttachments[0].resolveTexture = color;
			pass.colorAttachments[1].resolveTexture = flow;
			pass.colorAttachments[2].resolveTexture = skinLight;
			for ( int i = 0; i < 3; ++i )
				pass.colorAttachments[i].storeAction = MTLStoreActionMultisampleResolve;
		}
		if ( passTicket )
			passClock->render( passTicket, ::game::orra::runtime::StageStreetOpaqueV, pass );
		prepareGuideFrames();
		const auto fields = sampleCrown( cmd, passTicket );
        depositShortHair( cmd, fields.upper, passTicket );
		e = encoder( cmd, pass, prepass[StreetDomain], @"Street and performance" );
		[e setFragmentBytes:&view length:sizeof view atIndex:1];
		[e setDepthStencilState:writeDepth];
		[e setFragmentTexture:depthLight atIndex:0];
		[e setFragmentTexture:moonDepth atIndex:29];
		[e setFragmentTexture:fields.upper atIndex:30];
		[e setFragmentTexture:windowDepth atIndex:31];
		[e setFragmentTexture:otherLight atIndex:32];
		[e setFragmentTexture:nearMoon atIndex:33];
		[e setFragmentTexture:nearWindow atIndex:34];
		[e setFragmentTexture:district.bounce atIndex:35];
		[e setFragmentBuffer:district.transfer offset:0 atIndex:14];
		[e setFragmentTexture:district.heavens atIndex:42];
		[e setFragmentTexture:district.gas atIndex:36];
		architecture.bindTown( e );
		[e setFragmentTexture:district.cover atIndex:39];
		[e setFragmentTexture:dischargeMap() atIndex:40];
		[e setFragmentBuffer:physicsPages[physicsSlot].media offset:0 atIndex:10];
		rays.bind( e );
		[e setFragmentBuffer:district.ids offset:0 atIndex:8];
		[e setFragmentBytes:&localShadows length:sizeof localShadows atIndex:5];
		[e setFragmentBuffer:district.offsets offset:0 atIndex:2];
		[e setFragmentBuffer:district.emitters() offset:0 atIndex:3];
		[e setFragmentBytes:&rig.eyes length:sizeof rig.eyes atIndex:4];
		FilmTracks tracks;
		rig.surfaceTracks( tracks );
		filmHistory.pair( tracks, cut );
		[e setFragmentBytes:&tracks length:sizeof tracks atIndex:17];
		[e setFragmentBuffer:physicsPages[physicsSlot].water offset:0 atIndex:7];
		[e setVertexBuffer:physicsPages[physicsSlot].water offset:0 atIndex:12];
		[e setVertexBuffer:physicsPages[physicsSlot].priorWater offset:0 atIndex:13];
		[e setVertexBuffer:physicsPages[physicsSlot].bench offset:0 atIndex:15];
		[e setVertexBuffer:physicsPages[physicsSlot].priorBench offset:0 atIndex:16];
		[e setFragmentBuffer:physicsPages[physicsSlot].bench offset:0 atIndex:21];
		[e setFragmentBuffer:physicsPages[physicsSlot].priorBench offset:0 atIndex:22];
		[e setFragmentBuffer:physicsPages[physicsSlot].layers offset:0 atIndex:9];
		[e setFragmentBuffer:physicsPages[physicsSlot].film offset:0 atIndex:16];
		// 1–28, 37–38 and 47 are the three material ranges. Keep all
		// lighting, district and stock bindings independent.
		static_assert( Shot::textures.size() == 31 );
		for ( size_t i = 0; i < maps.size(); i++ ) {
			const size_t slot = i < 28 ? i + 1 : ( i < 30 ? 37 + i - 28 : 47 );
			[e setFragmentTexture:maps[i] atIndex:slot];
		}
		actorHistory.begin( cut );
		drifts.next = {};
		M4 inverse = simd_inverse( view.now.clip );
		// Inline Z-only depth pre-pass on memoryless sampleDepth eliminates all
		// occluded fragment invocations in material without extra DRAM traffic.
		meshes( e, view.now.clip, 2, LightView::Camera, MeshFilter::All, /*depthPrepass=*/true );
		[e setDepthStencilState:equalDepth];
		[e setRenderPipelineState:streetSurface( true )];
		meshes( e, view.now.clip, 2, LightView::Camera, MeshFilter::All, /*depthPrepass=*/false );
		[e setRenderPipelineState:skyPass];
		[e setFragmentBytes:&localShadows length:sizeof localShadows atIndex:5];
		[e setDepthStencilState:readDepth];
		[e setFragmentBytes:&inverse length:sizeof inverse atIndex:2];
		[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		[e setDepthStencilState:writeDepth];
		[e endEncoding];
		cmd = split( 3, cmd );
		const Batch& strands = hairStage == RibbonLayout::wideStage ? farHair : hair;
		// Include the last contact on the previous pose for motion vectors.
		const bool loaded = crownActive( temples.now.support ) || crownActive( temples.prev.support );
		const M4 headNowM = simd_mul( view.now.model, view.now.bones[2] );
		const V3 headCenter = headNowM.columns[3].xyz;
		const Visibility camVol( view.now.clip );
		const bool headVisible = camVol.intersects( headCenter - V3{ 115.f, 115.f, 115.f },
													headCenter + V3{ 115.f, 115.f, 115.f } );
		const bool faceVisible = headVisible && camVol.intersects( headCenter - V3{ 28.f, 28.f, 28.f },
																   headCenter + V3{ 28.f, 28.f, 28.f } );

		struct HairSpanRec {
			RibbonMotion mode;
			uint32_t first;
			uint32_t count;
		};
		std::array<HairSpanRec, kMaxHairSpans> activeSpans{};
		uint32_t activeSpanCount = 0u;
		if ( headVisible ) {
			ribbons.visit( hairStage, loaded, [&]( RibbonMotion mode, uint32_t first, uint32_t count ) {
				need( activeSpanCount < kMaxHairSpans && ( count % 6u ) == 0u, "Invalid hair ribbon span" );
				activeSpans[activeSpanCount++] = { mode, first, count };
			} );
			// Build conservative Reverse-Z Hi-Z min-depth pyramid and GPU-cull off-frustum
			// and skull/opaque-occluded hair ribbon quads into per-span indirect draw args.
			{
				auto resetBlit = [cmd blitCommandEncoder];
				resetBlit.label = @"Reset hair indirect draw args";
				[resetBlit copyFromBuffer:hairIndirectTemplate
							 sourceOffset:0
								 toBuffer:hairIndirectArgs
						destinationOffset:0
									 size:hairIndirectTemplate.length];
				[resetBlit endEncoding];

				auto cullEnc = [cmd computeCommandEncoder];
				cullEnc.label = @"Hi-Z pyramid & GPU hair ribbon culling";
				[cullEnc setComputePipelineState:hizL1Pipe];
				[cullEnc setTexture:depth atIndex:0];
				[cullEnc setTexture:hizL1 atIndex:1];
				[cullEnc dispatchThreads:MTLSizeMake( hizL1.width, hizL1.height, 1 )
				   threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

				[cullEnc setComputePipelineState:hizL2Pipe];
				[cullEnc setTexture:hizL1 atIndex:0];
				[cullEnc setTexture:hizL2 atIndex:1];
				[cullEnc dispatchThreads:MTLSizeMake( hizL2.width, hizL2.height, 1 )
				   threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];

				struct HairCullParamsHost {
					uint32_t firstIndex;
					uint32_t quadCount;
					uint32_t spanSlot;
					uint32_t pad0;
					M4 headNow;
				};
				static_assert( sizeof( HairCullParamsHost ) == 80u );

				[cullEnc setBuffer:hair.vertices offset:0 atIndex:0];
				[cullEnc setBytes:&view length:sizeof view atIndex:1];
				[cullEnc setBuffer:strandDyes offset:0 atIndex:2];
				[cullEnc setBytes:static_cast<const TemplePose*>( &temples.now )
						   length:sizeof( TemplePose )
						  atIndex:3];
				[cullEnc setBuffer:strandLinks offset:0 atIndex:4];
				[cullEnc setBytes:&temples.now.support length:sizeof( CrownPair ) atIndex:6];
				[cullEnc setBuffer:activeGuideBuffer offset:0 atIndex:8];
				[cullEnc setBuffer:strands.indices offset:0 atIndex:9];
				[cullEnc setBuffer:culledHairIndices offset:0 atIndex:10];
				[cullEnc setBuffer:hairIndirectArgs offset:0 atIndex:11];
				[cullEnc setTexture:hizL1 atIndex:0];
				[cullEnc setTexture:hizL2 atIndex:1];

				for ( uint32_t s = 0u; s < activeSpanCount; ++s ) {
					const auto& sp = activeSpans[s];
					const uint32_t quads = sp.count / 6u;
					if ( quads == 0u )
						continue;
					const HairCullParamsHost cp{ sp.first, quads, s, 0u, headNowM };
					[cullEnc setComputePipelineState:cullHairPipes[sp.mode]];
					[cullEnc setBytes:&cp length:sizeof cp atIndex:12];
					[cullEnc dispatchThreads:MTLSizeMake( quads, 1, 1 )
					   threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				}
				[cullEnc endEncoding];
			}
		}

		pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.depthAttachment.texture = depth;
		pass.depthAttachment.loadAction = MTLLoadActionLoad;
		pass.depthAttachment.storeAction = MTLStoreActionStore;
		target( pass, 0, pigment );
		target( pass, 1, coverage );
		target( pass, 2, fibreDirection );
		target( pass, 3, nearPath );
		target( pass, 4, farLight );
		target( pass, 5, farPath );
		for ( unsigned i = 2; i != 6; ++i )
			pass.colorAttachments[i].storeAction = MTLStoreActionDontCare;
		if ( passTicket )
			passClock->render( passTicket, ::game::orra::runtime::StageFibreIntegrationV, pass );
		e = encoder( cmd, pass, filaments[RibbonRear], @"Fibre integration" );
		[e setDepthStencilState:readDepth];
		if ( headVisible ) {
			[e setVertexBuffer:hair.vertices offset:0 atIndex:0];
			[e setVertexBuffer:strandDyes offset:0 atIndex:2];
			[e setVertexBytes:static_cast<const TemplePose*>( &temples.now )
					   length:sizeof( TemplePose )
					  atIndex:3];
			[e setVertexBytes:static_cast<const TemplePose*>( &temples.prev )
					   length:sizeof( TemplePose )
					  atIndex:5];
			[e setVertexBytes:&temples.now.support length:sizeof( CrownPair ) atIndex:6];
			[e setVertexBytes:&temples.prev.support length:sizeof( CrownPair ) atIndex:7];
			bindStrands( cmd, e );
			[e setFragmentTexture:depthLight atIndex:0];
			[e setFragmentTexture:windowDepth atIndex:1];
			[e setFragmentTexture:moonDepth atIndex:2];
			[e setFragmentTexture:otherLight atIndex:3];
			[e setFragmentTexture:nearMoon atIndex:4];
			[e setFragmentTexture:nearWindow atIndex:5];
			[e setFragmentTexture:district.bounce atIndex:6];
			[e setFragmentBuffer:district.transfer offset:0 atIndex:14];
			[e setFragmentTexture:district.heavens atIndex:42];
			[e setFragmentTexture:district.gas atIndex:9];
			[e setFragmentTexture:dischargeMap() atIndex:10];
			[e setFragmentTexture:district.cover atIndex:11];
			[e setFragmentBytes:&localShadows length:sizeof localShadows atIndex:3];
			for ( uint32_t s = 0u; s < activeSpanCount; ++s ) {
				const auto& sp = activeSpans[s];
				[e setRenderPipelineState:filaments[sp.mode]];
				[e drawIndexedPrimitives:MTLPrimitiveTypeTriangle
							   indexType:MTLIndexTypeUInt32
							 indexBuffer:culledHairIndices
					   indexBufferOffset:sizeof( uint32_t ) * sp.first
						  indirectBuffer:hairIndirectArgs
					indirectBufferOffset:sizeof( MTLDrawIndexedPrimitivesIndirectArguments ) * s];
			}
			if ( faceVisible ) {
				[e setVertexBuffer:surface.solved offset:0 atIndex:2];
				[e setRenderPipelineState:brows];
				[e setVertexBuffer:browRows offset:0 atIndex:0];
				[e setFrontFacingWinding:MTLWindingCounterClockwise];
				[e setCullMode:MTLCullModeBack];
				[e drawIndexedPrimitives:MTLPrimitiveTypeTriangle
							  indexCount:browIndices
							   indexType:MTLIndexTypeUInt16
							 indexBuffer:browRings
					   indexBufferOffset:0
						   instanceCount:browCount];
				[e setCullMode:MTLCullModeNone];
				[e setFrontFacingWinding:MTLWindingClockwise];
				[e setRenderPipelineState:down];
				[e setVertexBuffer:downRows offset:0 atIndex:0];
				[e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:6 instanceCount:downCount];
				[e setRenderPipelineState:lashes];
				[e setVertexBuffer:lashRows offset:0 atIndex:0];
				[e setVertexBuffer:lashSeeds offset:0 atIndex:3];
				[e setVertexBuffer:surface.solved offset:0 atIndex:2];
				[e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:26 instanceCount:lashCount];
			}
			[e setRenderPipelineState:fibreLight];
			const V4 fibreFilm = rig.surface().film();
			[e setFragmentBytes:&fibreFilm length:sizeof fibreFilm atIndex:13];
			[e setFragmentTexture:fields.upper atIndex:43];
			[e setFragmentTexture:fields.outer atIndex:44];
			// Fibre light is fullscreen. Transparent chords clip against scene Z
			// explicitly and may straddle the opaque plane.
			[e setDepthStencilState:noDepth];

			[e setFragmentBytes:&inverse length:sizeof inverse atIndex:2];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		} else {
			[e setDepthStencilState:noDepth];
		}
		drawVolumes( cmd, e );
		if ( particleCounts.transparent || physicsPages[physicsSlot].fieldCount ) {
			[e setRenderPipelineState:orderVolumes];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		}
		[e endEncoding];
		cmd = split( 4, cmd );
		const int dst = frame & 1;
		// Only the last frame is live here. Reuse the older allocation for
		// the optical input, then retire the consumed diffuse plane to hold
		// the new temporal result. Explicit cuts clear only the prior slot.
		const V4 planes = cameraRig.planes();
		const TemporalGate gate{ planes, { sampleOffsetPx.x, sampleOffsetPx.y, 0, 0 },
								 runtimeConfig.contactRadius, runtimeConfig.contactResponse, runtimeConfig.contactFade };
		const bool transport = ::game::orra::lighting::DisplaySignal::isPicture( diagnostic );
		if ( transport ) {
			need( skinLight != history[dst] && skinLight != history[1 - dst] && history[0] != history[1],
				  "Aliased tissue and temporal targets" );
			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			target( pass, 0, history[dst] );
			if ( passTicket )
				passClock->render( passTicket, ::game::orra::runtime::StageDermalReturnV, pass );
			e = encoder( cmd, pass, dermalReturn, @"Transport diffuse light before the aperture" );
			[e setFragmentTexture:color atIndex:0];
			[e setFragmentTexture:depth atIndex:1];
			[e setFragmentTexture:skinLight atIndex:2];
			[e setFragmentBytes:&gate length:sizeof gate atIndex:18];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];
			const auto consumed = skinLight;
			skinLight = history[dst];
			history[dst] = consumed;
		}
		if ( cut ) {
			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			target( pass, 0, history[1 - dst] );
			[[cmd renderCommandEncoderWithDescriptor:pass] endEncoding];
		}
		pass = [MTLRenderPassDescriptor renderPassDescriptor];
		target( pass, 0, history[dst] );
		if ( passTicket )
			passClock->render( passTicket, ::game::orra::runtime::StageTemporalReprojV, pass );
		e = encoder( cmd, pass, temporal, @"Reprojection" );
		[e setFragmentBytes:&gate length:sizeof gate atIndex:18];
		Tex sources[] = { color, pigment, coverage, flow, depth, history[1 - dst], skinLight };
		for ( size_t i = 0; i < std::size( sources ); i++ )
			[e setFragmentTexture:sources[i] atIndex:i];
		[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		[e endEncoding];
		cmd = split( 5, cmd );
		const auto& filter = wet_lens::read( entities, cameraEntity );
		wet_lens::Packet* front = nullptr;
		Buf coverUpload = nil;
		if ( !diagnostic && ( filter.film().count || filter.film().trail.used ) ) {
			const unsigned slot = coverSlot++ % 3u;
			if ( !coverFrames[slot] ) {
				coverFrames[slot] = [gpu newBufferWithLength:sizeof( wet_lens::Packet )
													 options:MTLResourceStorageModeShared];
				need( coverFrames[slot] != nil, "Camera droplet upload failed" );
				coverFrames[slot].label = @"Camera droplet index and cap geometry";
				coverReady[slot] = dispatch_semaphore_create( 1 );
			}
			auto open = coverReady[slot];
			if ( dispatch_semaphore_wait( open, dispatch_time( DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC ) ) )
				throw std::runtime_error( "Timed out awaiting camera upload" );
			[cmd addCompletedHandler:^( id<MTLCommandBuffer> ) {
			  dispatch_semaphore_signal( open );
			}];
			coverUpload = coverFrames[slot];
			front = ::new ( coverUpload.contents ) wet_lens::Packet;
			front->project( filter, view.viewport.xy, view.now.eyes.w, view.viewport.w, view.focus.x,
							opticalMedium.scatterIor.w );
			if ( !front->samples )
				front = nullptr;
		}
		if ( front ) {
			++wetPictures;
			maxVisible = std::max( maxVisible, front->visible );
			if ( !lensScene ) {
				const int w = 384, h = std::max( 1, ( w * height + width / 2 ) / width );
				auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:rgba
																			   width:w
																			  height:h
																		   mipmapped:YES];
				desc.storageMode = MTLStorageModePrivate;
				desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
				lensScene = [gpu newTextureWithDescriptor:desc];
				need( lensScene != nil, "Cannot allocate incident radiance for camera rain" );
				lensScene.label = @"Camera incident radiance";
				auto hemisphere = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:rgba
																					 width:96
																					height:96
																				 mipmapped:YES];
				hemisphere.storageMode = MTLStorageModePrivate;
				hemisphere.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
				lensDome = [gpu newTextureWithDescriptor:hemisphere];
				need( lensDome != nil, "Camera incident hemisphere allocation" );
				lensDome.label = @"Camera directions beyond the image";
				// Only the smoothly varying aperture integral uses this
				// grid. The residual image stays at the drawable size.
				const unsigned span = std::min<unsigned>( width, 1280u );
				const unsigned rows = std::max( 1u, ( span * height + width / 2 ) / width );
				auto flux = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:rgba
																			   width:span
																			  height:rows
																		   mipmapped:NO];
				flux.storageMode = MTLStorageModePrivate;
				flux.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
				lensFlux = [gpu newTextureWithDescriptor:flux];
				need( lensFlux != nil, "Camera pupil integral" );
				lensFlux.label = @"Water transmission and displaced pupil area";
			}
			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			target( pass, 0, lensScene );
			if ( passTicket )
				passClock->render( passTicket, ::game::orra::runtime::StageWetLensCoverV, pass );
			e = encoder( cmd, pass, coverPass, @"Incident directions through the entrance pupil" );
			const V2 inverseSize{ 1.f / lensScene.width, 1.f / lensScene.height };
			[e setFragmentBytes:&inverseSize length:sizeof inverseSize atIndex:2];
			[e setFragmentTexture:history[dst] atIndex:0];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];
			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			target( pass, 0, lensDome );
			if ( passTicket )
				passClock->render( passTicket, ::game::orra::runtime::StageWetLensIncidentV, pass );
			e = encoder( cmd, pass, incidentPass, @"Trace incident hemisphere through the wet filter" );
			const float invSide = 1.f / float( lensDome.width );
			[e setFragmentBytes:&invSide length:sizeof invSide atIndex:6];
			[e setFragmentTexture:history[dst] atIndex:0];
			[e setFragmentTexture:moonDepth atIndex:29];
			[e setFragmentTexture:windowDepth atIndex:31];
			[e setFragmentTexture:nearMoon atIndex:33];
			[e setFragmentTexture:nearWindow atIndex:34];
			[e setFragmentTexture:district.bounce atIndex:35];
			[e setFragmentBuffer:district.transfer offset:0 atIndex:14];
			[e setFragmentTexture:district.heavens atIndex:42];
			[e setFragmentTexture:district.gas atIndex:36];
			[e setFragmentTexture:district.cover atIndex:39];
			[e setFragmentTexture:dischargeMap() atIndex:40];
			[e setFragmentBytes:&opticalMedium length:sizeof opticalMedium atIndex:10];
			rays.bind( e );
			[e setFragmentBuffer:district.ids offset:0 atIndex:8];
			[e setFragmentBytes:&localShadows length:sizeof localShadows atIndex:5];
			[e setFragmentBuffer:district.offsets offset:0 atIndex:2];
			[e setFragmentBuffer:district.emitters() offset:0 atIndex:3];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];
			MTLBlitPassDescriptor* mipBlitDesc =
				passTicket ? passClock->blit( passTicket, ::game::orra::runtime::StageWetLensMipBlit ) : nil;
			auto reduce = mipBlitDesc ? [cmd blitCommandEncoderWithDescriptor:mipBlitDesc] : [cmd blitCommandEncoder];
			[reduce generateMipmapsForTexture:lensScene];
			[reduce generateMipmapsForTexture:lensDome];
			[reduce endEncoding];
			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			target( pass, 0, lensFlux );
			if ( passTicket )
				passClock->render( passTicket, ::game::orra::runtime::StageWetLensFluxV, pass );
			e = encoder( cmd, pass, collectPass, @"Integrate refracted pupil directions" );
			[e setFragmentBuffer:coverUpload offset:0 atIndex:2];
			[e setFragmentBuffer:coverUpload offset:sizeof( wet_lens::Index ) atIndex:3];
			[e setFragmentBytes:&front->scale length:sizeof front->scale atIndex:4];
			const V2 spacing{ 1.f / lensFlux.width, 1.f / lensFlux.height };
			[e setFragmentBytes:&spacing length:sizeof spacing atIndex:5];
			[e setFragmentTexture:lensScene atIndex:1];
			[e setFragmentTexture:lensDome atIndex:2];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];
		}
		// Retire the diffuse scratch after temporal resolve. The live history
		// remains scene-linear, with no film response or rain baked into it.
		Tex incident = history[dst];
		if ( front ) {
			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			target( pass, 0, skinLight );
			if ( passTicket )
				passClock->render( passTicket, ::game::orra::runtime::StageWetLensDisplayV, pass );
			e = encoder( cmd, pass, wetDisplay, @"Wet cover transmission" );
			[e setFragmentTexture:incident atIndex:0];
			[e setFragmentTexture:lensFlux atIndex:1];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];
			incident = skinLight;
		}
		Tex image = incident;
        bool sceneReferred = false;
        if ( transport ) {
            // Previous history was consumed. It becomes the film plane until the next frame.
			image = history[1 - dst];
			const auto packet = cameraRig.packet( width, height, view.moonDirection.xyz, frame, view.focus.z );
			if ( cameraRig.frontierMode() ) {
				const auto current = cameraRig.frontierFrame( width, height, frame, packet.composite.exposureAndSplit0.x );
				sceneReferred = current.sceneReferred();
				auto& optical = cameraRig.objective();
				if ( optical.generation() != uploadedLens ) {
					need( objective.uploadGhostPairs( optical.pairs() ), "Failed to upload current lens coating pairs" );
					if ( !uploadedLens ) {
						const auto& glass = optical.prescription();
						fprintf( stderr, "CinemaFrontier %s %.4fmm f/%.3f surfaces %zu pairs %zu rings %u clip %.5f %.5f cm flags %u/%u gain %.7g pipeline %u scene %u prepared %u\n",
								 glass.name.c_str(), glass.targetFocalLengthMm, glass.currentApertureFStop,
								 glass.surfaces.size(), optical.pairs().size(), optical.transfer().fieldRings, planes.x, planes.y,
								 current.lens.uniforms.activeFlags, current.print.uniforms.activeFlags,
								 current.print.uniforms.sensorNoise1.z, current.print.uniforms.colorPipelineMode, unsigned( sceneReferred ),
								 unsigned( emulsion.usesPreparedComposite( current.lens, current.print ) ) );
					}
					uploadedLens = optical.generation();
				}
				emulsion.encodeCombinedWithLens(
					cmd, objective, current.lens, current.print, incident, incident, image,
					passTicket ? passClock->compute( passTicket, ::game::orra::runtime::StageOpticsFrontierCompute )
							   : nil );
			} else {
				const auto& film = packet.composite;
                sceneReferred = !( film.activeFlags & ::engine::camera::kOpticsFlagFilmStock ) ||
                           static_cast<uint32_t>( film.filmMatRow0.w ) == ::engine::camera::kFilmTransferLinear;
                cinema.encode( cmd, packet, incident, incident, image );
			}
		}
		pass = [MTLRenderPassDescriptor renderPassDescriptor];
		target( pass, 0, output );
		if ( passTicket )
			passClock->render( passTicket, ::game::orra::runtime::StageDisplayPresentV, pass );
		e = encoder( cmd, pass, display, @"Encode display" );
		const auto signal = ::game::orra::lighting::DisplaySignal::resolve( diagnostic, view.focus.z, sceneReferred );
        [e setFragmentBytes:&signal length:sizeof signal atIndex:2];
		[e setFragmentTexture:image atIndex:0];
		[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		[e endEncoding];
		if ( drawable ) {
			if ( output != drawable.texture ) {
				MTLBlitPassDescriptor* copyBlitDesc =
					passTicket ? passClock->blit( passTicket, ::game::orra::runtime::StageDisplayCopyBlit ) : nil;
				auto copy =
					copyBlitDesc ? [cmd blitCommandEncoderWithDescriptor:copyBlitDesc] : [cmd blitCommandEncoder];
				[copy copyFromTexture:output toTexture:drawable.texture];
				[copy endEncoding];
			}
			auto timing = stats;
			const auto receipt = timing->submit( ticks, mem(), gpu.currentAllocatedSize );
			const auto batch = submissions.take();
			[cmd addCompletedHandler:^( id<MTLCommandBuffer> b ) {
			  auto work = batch.streams();
			  batch.measure( work, FrameStats::Commands::Render, b );
			  timing->complete( receipt, work );
			  if ( b.status == MTLCommandBufferStatusError ) {
				  fprintf( stderr, "Metal error %s\n", b.error.localizedDescription.UTF8String );
			  }
			}];
			[drawable addPresentedHandler:^( id<MTLDrawable> d ) {
			  timing->present( receipt, d.presentedTime );
			}];
			[cmd presentDrawable:drawable];
		}
		if ( passTicket ) {
			passClock->commit( passTicket, cmd );
		}
		if ( cpuScopeClock && cpuScopeClock->initialized() ) {
			const uint64_t encodeEndTicks = ::engine::telemetry::frontier::readContinuousTimeTicks();
			cpuScopeClock->recordDurationMs(
				::engine::telemetry::frontier::CpuSubScopeKind::CommandEncode,
				::engine::telemetry::frontier::continuousTicksToMs( encodeEndTicks - encodeStartTicks ) );
			cpuScopeClock->endFrameAudit( false );
		}
		[cmd commit];
		actorHistory.commit();
		filmHistory.commit( tracks );
		submittedPulse = localShadows.strike.incident.w;
		drifts.commit();
		cut = false;
		frame++;
		return cmd;
	}
	NSData* save( const string& name ) {
		std::vector<uint8_t> data( width * height * 4 );
		[result getBytes:data.data()
			 bytesPerRow:width * 4
			  fromRegion:MTLRegionMake2D( 0, 0, width, height )
			 mipmapLevel:0];
		CGColorSpaceRef space = CGColorSpaceCreateWithName( kCGColorSpaceSRGB );
		auto context = CGBitmapContextCreate( data.data(), width, height, 8, width * 4, space,
											  uint32_t( kCGBitmapByteOrder32Little ) |
												  uint32_t( kCGImageAlphaPremultipliedFirst ) );
		CGImageRef img = context ? CGBitmapContextCreateImage( context ) : nullptr;
		auto png = [NSMutableData data];
		auto dest =
			CGImageDestinationCreateWithData( (__bridge CFMutableDataRef)png, CFSTR( "public.png" ), 1, nil );
		bool ok = false;
		if ( dest && img ) {
			CGImageDestinationAddImage( dest, img, nil );
			ok = CGImageDestinationFinalize( dest );
		}
		if ( dest )
			CFRelease( dest );
		if ( img )
			CGImageRelease( img );
		if ( context )
			CGContextRelease( context );
		CGColorSpaceRelease( space );
		NSString* path = [NSString stringWithUTF8String:name.c_str()];
		need( ok && [png writeToFile:path options:NSDataWritingAtomic error:nil], "failed to save " + name );
		return png;
	}
};

static void validate( Command c ) {
	[c waitUntilCompleted];
	need( c.status == MTLCommandBufferStatusCompleted, "Metal command failed", c.error );
}
static void diagnosticRender( Engine& game ) {
	auto cmd = game.render( game.result );
	validate( cmd );
	auto work = game.submissions.take().streams();
	game.submissions.measure( work, FrameStats::Commands::Render, cmd );
	work.report( "Diagnostic" );
	need( work.validFrame(), "Invalid diagnostic GPU timestamps" );
}
#include "Game/Physics/ContactReadback.inl"
// Two 1080p readbacks. A static section of street, or one isolated
// apparition. Only the latter reads the resolved actor coverage mask.
static float verifyMotion( const Engine& game, const Actor* oldActor = nullptr, bool invalid = false ) {
	const bool moving = oldActor != nullptr;
	const size_t x0 = 192, y0 = moving ? 192 : 770, w = moving ? 1536 : 256, h = moving ? 704 : 128,
				 plane = w * h * 4;
	Buf data = [game.gpu newBufferWithLength:( moving ? 4 : 2 ) * plane options:MTLResourceStorageModeShared];
	need( data, "street velocity readback allocation" );
	Command cmd = [game.queue commandBuffer];
	auto blit = [cmd blitCommandEncoder];
	auto copy = [&]( Tex source, size_t offset, size_t bytes = 4 ) {
		[blit copyFromTexture:source
						 sourceSlice:0
						 sourceLevel:0
						sourceOrigin:MTLOriginMake( x0, y0, 0 )
						  sourceSize:MTLSizeMake( w, h, 1 )
							toBuffer:data
				   destinationOffset:offset
			  destinationBytesPerRow:bytes * w
			destinationBytesPerImage:bytes * w * h];
	};
	copy( game.depth, 0 );
	copy( game.flow, plane );
	if ( moving )
		copy( game.color, 2 * plane, 8 );
	[blit endEncoding];
	[cmd commit];
	validate( cmd );
	game.submissions.report( "Diagnostic", FrameStats::Commands::Readback, cmd );
	const auto* z = static_cast<const float*>( data.contents );
	const auto* velocities = reinterpret_cast<const _Float16*>( z + w * h );
	const auto& view = game.view;
	const M4 inverse = simd_inverse( view.now.clip );
	const auto* mask = velocities + 2 * w * h;
	V3 pivot{};
	float turn = 0;
	if ( moving ) {
		need( game.procession.visible.size() == 1 && game.cast.visible.empty(), "Isolate one actor" );
		const auto& current = game.procession.visible.front();
		pivot = current.pos - game.origin;
		turn = oldActor->yaw - current.yaw;
	}
	size_t nonzero = 0;
	std::vector<float> errors, nearest;
	errors.reserve( w * h );
	for ( size_t i = 0; i < w * h; ++i ) {
		if ( z[i] <= 0 || ( moving && mask[4 * i + int( invalid )] < .999f ) )
			continue;
		const V2 uv = V2{ float( x0 + i % w ) + .5f, float( y0 + i / w ) + .5f } / view.viewport.xy;
		V4 local = simd_mul( inverse, V4{ 2.f * uv.x - 1.f, 1.f - 2.f * uv.y, z[i], 1 } );
		local /= local.w;
		auto motion = [&]( V4 point ) {
			if ( moving ) {
				const auto offset = point.xyz - pivot;
				const float c = cosf( turn ), s = sinf( turn );
				point.xyz = oldActor->pos - game.origin +
							V3{ c * offset.x - s * offset.y, s * offset.x + c * offset.y, offset.z };
			}
			const V4 old = simd_mul( view.prev.clip, point + view.originDelta );
			// The full-coverage reset mask carries the opaque MSAA marker.
			return invalid ? layer_history::unpairedSurface()
						   : V2{ .5f, .5f } + V2{ .5f, -.5f } * old.xy / old.w - uv + view.strandLod.zw;
		};
		const V2 actual = { float( velocities[2 * i] ), float( velocities[2 * i + 1] ) };
		if ( moving ) {
			nearest.push_back( simd_length( ( actual - motion( local ) ) * view.viewport.xy ) );
			// The nearest covered depth and the average fragment motion
			// can refer to different points even on one sloping triangle.
			float centre = simd_mul( view.now.clip, vec( pivot, 1 ) ).w;
			float cameraZ = centre + float( mask[4 * i + 3] );
			float scale = cameraZ / simd_mul( view.now.clip, local ).w;
			local.xyz = view.now.eyes.xyz + scale * ( local.xyz - view.now.eyes.xyz );
		}
		const V2 expected = motion( local );
		if ( simd_length( expected * view.viewport.xy ) > 2.f )
			nonzero++;
		float error = simd_length( ( actual - expected ) * view.viewport.xy );
		if ( !std::isfinite( error ) )
			throw std::runtime_error( "Invalid street velocity" );
		errors.push_back( error );
	}
	if ( moving ) {
		fprintf( stderr, "Actor turn %.4f rad, %zu solid pixels, %zu move >2px, reset %d\n", turn,
				 errors.size(), invalid ? 0 : nonzero, int( invalid ) );
		need( errors.size() >= 1024 && ( invalid || std::abs( turn ) < .01f || nonzero >= 500 ),
			  "Insufficient actor coverage or rotation" );
	} else
		need( errors.size() >= w * h / 2, "Insufficient street samples" );
	std::sort( errors.begin(), errors.end() );
	auto index = FrameStats::percentileIndex( errors.size(), 95 );
	if ( moving ) {
		std::sort( nearest.begin(), nearest.end() );
		fprintf( stderr, "Motion p95 at nearest depth %.5f px, at shaded depth %.5f px (p99 %.5f)\n",
				 nearest[index], errors[index], errors[FrameStats::percentileIndex( errors.size(), 99 )] );
	}
	return errors[index];
}
static void verifyActors( Engine& game ) {
	// Hold the camera and vary the relative target to exercise actual
	// Procession yaw in isolation. Never feed this diagnostic to a save.
	game.creature( 24 );
	game.diagnostic = 23;
	game.cast.visible.clear();
	need( game.procession.visible.size() == 1, "Missing isolated actor" );
	auto previous = game.procession.visible.front();
	float worst = 0;
	for ( int i = 0; i < 5; ++i )
		@autoreleasepool {
			game.procession.step( 0, V3{ 0, i < 2 ? 0.f : 154.f, 0 } );
			if ( i == 4 )
				game.cut = true;
			diagnosticRender( game );
			worst = std::max( worst, verifyMotion( game, &previous, i == 0 || i == 4 ) );
			previous = game.procession.visible.front();
		}
	fprintf( stderr, "Worst actor reprojection p95 %.5f px over five draws\n", worst );
	need( worst < .15f, "Incorrect actor motion" );
}
// Keep the pose, exposure and subpixel jitter fixed. Both Bell Street lamps
// should trade places without a visible lighting cut on either cheek. A lens
// move must not reassign a shadow caster while the receiver is stationary.
static void verifyLamps( Engine& game ) {
	game.mark( 0 );
	game.diagnostic = 0;
	const auto cheek = [&]( int x ) {
		constexpr int side = 36;
		std::array<uint8_t, side * side * 4> rgb;
		[game.result getBytes:rgb.data()
				  bytesPerRow:side * 4
				   fromRegion:MTLRegionMake2D( x, 492, side, side )
				  mipmapLevel:0];
		V3 sum{};
		for ( size_t i = 0; i < rgb.size(); i += 4 )
			sum += V3{ float( rgb[i + 2] ), float( rgb[i + 1] ), float( rgb[i] ) };
		return sum / ( side * side );
	};
	float worst = 0;
	std::array<V2, 21> samples;
	int changes = 0, lensChanges = 0;
	for ( int direction : { 1, -1 } ) {
		V2 last{};
		float previous = 0;
		for ( int step = 0; step <= 20; ++step )
			@autoreleasepool {
				const int index = direction == 1 ? step : 20 - step;
				game.rig.position.x = float( index - 30 );
				game.frame = 0;
				game.cut = true;
				diagnosticRender( game );
				const float key = game.view.light[0].x;
				const V3 luma{ .2126f, .7152f, .0722f };
				const V2 now{ simd_dot( luma, cheek( 837 ) ), simd_dot( luma, cheek( 1035 ) ) };
				if ( direction == 1 ) {
					game.diagnostic = 25;
					game.frame = 0;
					game.cut = true;
					diagnosticRender( game );
					const V3 left = cheek( 837 ), right = cheek( 1035 );
					fprintf( stderr, "Visibility RGB lamp/moon/pane %.1f %.1f %.1f and %.1f %.1f %.1f\n",
							 left.x, left.y, left.z, right.x, right.y, right.z );
					game.diagnostic = 0;
				}
				if ( direction == 1 )
					samples[index] = now;
				else
					need( simd_reduce_max( simd_abs( now - samples[index] ) ) < .1f,
						  "Lamp sweep changed with direction" );
				if ( step ) {
					if ( previous != key )
						++changes;
					worst = std::max( worst, simd_reduce_max( simd_abs( now - last ) ) );
				}
				if ( direction == 1 )
					fprintf( stderr, "Bell %.0f cm keys %.1f %.1f, cheeks %.3f %.3f\n", game.rig.position.x,
							 key, game.view.light[1].x, now.x, now.y );
				previous = key;
				last = now;
			}
	}
	for ( int cm = -30; cm <= -10; cm++ ) {
		game.rig.position.x = float( cm );
		game.zoom = 0.f;
		game.update();
		const V4 first = game.view.light[0];
		game.zoom = 1.f;
		game.update();
		if ( simd_any( first != game.view.light[0] ) )
			++lensChanges;
	}
	fprintf( stderr,
			 "Bell handoff across 20 cm both ways, %d lamp exchanges, %d changes at fixed position with zoom. "
			 "Worst one cm step %.3f luma codes\n",
			 changes, lensChanges, worst );
	need( changes == 2 && !lensChanges && worst < 2.f, "Discontinuous lamp transition" );
}
// AVFoundation interleaves two independently back-pressured tracks.
// Plan audio without issuing draws. Retain one bounded mix per video frame,
// verify every mix against the visual run, and never touch live saves.
template <class Advance> static std::vector<SoundMix> planAudio( Engine probe, size_t count, Advance advance ) {
	probe.checkpoint = {};
	probe.planningAudio = true;
	probe.log = nullptr;
	SoundListener listener( probe.chime, probe.impacts, probe.filterTrack, probe.soundConfig );
	std::vector<SoundMix> tape;
	tape.reserve( count );
	for ( size_t i = 0; i < count; ++i )
		@autoreleasepool {
			if ( advance( probe, i ) )
				tape.push_back( listener.Scene( probe.city, probe.rig.position, probe.yaw, probe.chime,
												probe.impacts, probe.filterTrack ) );
		}
	return tape;
}
// Scripted shots and recordings share one render, measurement and
// publication path. Verify each completed image before writing either format.
static void renderSequence( Engine& game, int count, int w, int h, const string& folder, const string& movie,
							bool sparse, auto advance, auto verify, const std::vector<InputFrame>& inputs = {},
							std::vector<SoundMix>* observed = nullptr ) {
	need( count > 0 && count <= recording::maxFrames, "frame count out of range" );
	if ( !folder.empty() ) {
		need( !fs::is_symlink( ( fs::path( folder ) / "frames.json" ).parent_path() ),
			  "Redirected capture directory" );
		fs::create_directories( folder );
	}
	auto start = Clock::now();
	const auto firstEvent = ::engine::telemetry::readHardwareCounter();
	const auto beforeEvents = game.profiler->totalCpuSamplesRecorded();
	Movie writer;
	SoundListener listener( game.chime, game.impacts, game.filterTrack, game.soundConfig );
	const int pastLast = game.pastLastStill ? game.pastLastStill : count;
	NSMutableArray* stills =
		folder.empty() ? nil : [NSMutableArray arrayWithCapacity:pastLast - game.firstStill];
	NSString* receipt = nil;
	if ( stills || !movie.empty() ) {
		const Rig& rig = game.rig;
		const char* viewName = ::game::orra::runtime::display::viewNames.at( game.diagnostic );
		receipt = Shot::take(
			game.receipt, w, h, count, game.ticks, rig.digest(),
			poseStamp( rig.bones, rig.muscles, rig.skirt, rig.hair, rig.face, rig.neckline, rig.hands,
					   rig.settings, clothStamp( rig.clothField() ), rig.temple,
					   strandStamp( rig.strandFrames() ), rig.carried ),
			game.witnessStamp(), game.procession.Snapshot(), inputs, game.storageConfig, @{
				@"view" : [NSString stringWithUTF8String:viewName],
				@"unculled" : @( game.fullDistrict ),
				@"compensation" : @( game.compensation ),
				@"samples" : @( game.samples )
			} );
	}
	game.resize( w, h, true );
	if ( !movie.empty() ) {
		if ( observed )
			need( observed->size() == size_t( count ), "Incomplete command sound record" );
		writer.open( movie, w, h, observed ? std::move( *observed ) : planAudio( game, count, advance ),
					 receipt, game.soundConfig );
	}
	ExportStats cost( count, game.frameConfig );
	size_t peak = mem();
	std::array<std::vector<double>, 7> timings;
	if ( game.profile )
		for ( auto& row : timings )
			row.reserve( count );
	for ( int i = 0; i < count; i++ )
		@autoreleasepool {
			advance( game, i );
			auto cmd = game.render( game.result );
			{
				ORRA_PROFILE_SCOPE( "Wait for offline render" );
				validate( cmd );
			}
			verify( i );
			auto work = game.submissions.take().streams();
			if ( game.profile ) {
				for ( size_t p = 0; p < game.stages.size(); ++p ) {
					auto part = game.stages[p];
					if ( p == 2 && !part )
						continue;
					validate( part );
					timings[p].push_back(
						game.submissions.measure( work, FrameStats::Commands::Render, part ) );
				}
			}
			const double lastMs = game.submissions.measure( work, FrameStats::Commands::Render, cmd );
			if ( game.profile )
				timings.back().push_back( lastMs );
			if ( game.contactTrace )
				observeContacts( game, i, work );
			cost.add( i, game.ticks, game.hairStage, work );
			peak = std::max( peak, mem() );
			if ( !movie.empty() )
				writer.append( game.result, listener.Scene( game.city, game.rig.position, game.yaw, game.chime,
															game.impacts, game.filterTrack ) );
			if ( stills && i >= game.firstStill && i < pastLast &&
				 ( !sparse || i % 6 == 5 || i + 1 == count ) ) {
				NSString* name = [NSString stringWithFormat:@"%04d.png", i];
				NSData* png = game.save( folder + "/" + name.UTF8String );
				Shot::appendStill( stills, i, name, png );
			}
		}
	if ( !movie.empty() ) {
		need( writer.written() == count, "Unexpected movie length" );
		writer.finish( receipt, game.storageConfig );
	}
	if ( stills )
		Shot::finishStills( receipt, folder, sparse, stills, pastLast - game.firstStill, game.storageConfig );
	if ( game.lightSurvey )
		lighting::Survey::capture( game, receipt, count - 1, folder );
	game.reportPhysics();
	game.reportLens();
	const auto summary = cost.report( game.profile );
	game.reportHost( "Export", firstEvent, beforeEvents );
	if ( game.profile ) {
		static const char* names[] = { "Key", "Moon", "Clerestory", "Opaque", "Hair", "Resolve", "Grade" };
		fprintf( stderr,
				 "Isolated command buffers including scheduling costs. Median and p95 ms, tail and total\n" );
		for ( size_t p = 0; p < timings.size(); ++p ) {
			auto& v = timings[p];
			std::sort( v.begin(), v.end() );
			if ( v.empty() ) {
				fprintf( stderr, "%s skipped all %d frames\n", names[p], count );
				continue;
			}
			double total = 0;
			for ( double ms : v )
				total += ms;
			fprintf( stderr, "%s %.3f %.3f (%zu of %d frames) p99 %.3f p99.9 %.3f total %.3f ms\n", names[p],
					 v[FrameStats::percentileIndex( v.size(), 50 )],
					 v[FrameStats::percentileIndex( v.size(), 95 )], v.size(), count,
					 v[FrameStats::percentileIndex( v.size(), 99 )], v[v.size() - 1 - v.size() / 1000], total );
		}
	}
	fprintf( stderr,
			 "Mean street triangles key %llu, moon %llu, camera %llu, clerestory %llu. %llu meshed, slowest "
			 "restream %.2f ms\n",
			 game.submittedTriangles[0] / count, game.submittedTriangles[1] / count,
			 game.submittedTriangles[2] / count, game.submittedTriangles[3] / count, game.newParcels,
			 game.worstStreamMs );
	uint64_t rebuilds = 0, uses = 0;
	fprintf( stderr,
			 "Reflection and transmission backend %s, %u triangles, %zu resident acceleration bytes, %llu "
			 "uploads in bytes, %llu parcel builds\n",
			 game.rayBackend(), game.rays.triangles(), game.rays.bytes(), game.rays.uploadBytes(),
			 game.rays.builds() );
	const auto& plans = game.visiblePages;
	using lighting::LightView;
	for ( unsigned i = 0; i < unsigned( LightView::Camera ); ++i ) {
		rebuilds += plans.builds( LightView( i ) );
		uses += plans.uses( LightView( i ) );
	}
	const size_t nearBytes = game.streets.tileBytes();
	fprintf( stderr, "Current static occlusion cones in %llu of %llu rebuilt camera plans\n",
			 game.visiblePages.maskedViews, game.visiblePages.testedViews );
	fprintf( stderr, "Street camera material calls %llu, plain triangles %llu, query triangles %llu\n",
			 game.materialBatches, game.plainIndices / 3, game.queryIndices / 3 );
	fprintf( stderr,
			 "Immutable 1 m tile bytes %zu near, %zu far, %zu plan bytes. Camera %llu builds / %llu uses. %llu "
			 "visibility jobs in %llu batches\n",
			 nearBytes, game.skyline.tileBytes(), sizeof( plans ), plans.builds( LightView::Camera ),
			 plans.uses( LightView::Camera ), plans.chunks, plans.batches );
	fprintf( stderr, "Receiver selections %llu, shadow draw-list changes %llu of %llu uses\n",
			 game.receiverChanges, rebuilds, uses );
	fprintf( stderr,
			 "Rendered %d at %dx%d in %.3fs incl. export, %s median %.3f ms p95 %.3f ms; Metal %.1f MiB "
			 "process peak sample %.1f MiB; position %.1f %.1f %.1f\n",
			 count, w, h, seconds( start ), game.profile ? "sum of isolated GPU passes" : "GPU",
			 summary.all.medianMs, summary.all.p95Ms, game.gpu.currentAllocatedSize / 1048576., peak / 1048576.,
			 game.rig.position.x, game.rig.position.y, game.rig.position.z );
}
static void runBenchmarkRoute( Engine& game, int framesPerScene, int w, int h, const string& outJsonPath,
							   bool singleSiteOnly, int fixedSite, const string& quietLeaseId ) {
	using namespace ::engine::diagnostics::benchmarks;
	const auto* storeCfg = &game.baselineStoreConfig;
	const int warmupFrames = 12;
	need( framesPerScene >= int( storeCfg->minRawSamples ),
		  "benchmark-frames must be >= min_raw_samples (" + std::to_string( storeCfg->minRawSamples ) + ")" );

	game.resize( w, h, true );
	struct BenchScene {
		const char* id;
		int site;
		bool portrait;
		bool walking;
	};
	std::vector<BenchScene> scenes;
	if ( singleSiteOnly ) {
		scenes.push_back( { "SingleSite", fixedSite, fixedSite == 0, false } );
	} else {
		scenes = {
			{ "Site0_BellStreetPortrait", 0, true, false },
			{ "Site1_StreetTravel", 1, false, true },
			{ "Site3_NaveClerestory", 3, false, false },
			{ "Site5_DistrictWater", 5, false, true },
		};
	}

	BenchmarkBaselineFile baseline{};
	baseline.baselineSchemaVersion = storeCfg->baselineSchemaVersion;
	baseline.baselineId = "saint_orra_" + std::to_string( w ) + "x" + std::to_string( h );
	{
		const auto now = std::chrono::system_clock::now();
		const std::time_t tt = std::chrono::system_clock::to_time_t( now );
		std::tm utc{};
		gmtime_r( &tt, &utc );
		char buf[32]{};
		std::strftime( buf, sizeof( buf ), "%Y-%m-%dT%H:%M:%SZ", &utc );
		baseline.createdUtcIso8601 = buf;
	}
	baseline.gitCommitOrContentDigest = game.assetDigest.empty() ? "live-tree" : game.assetDigest;
	baseline.quietLeaseVerified = !quietLeaseId.empty();
	baseline.quietLeaseReceiptId = quietLeaseId;
	baseline.hardware = captureCurrentHardwareFingerprint( game.gpu );

	std::vector<double> allGpuMs;
	std::vector<double> allCpuMs;
	allGpuMs.reserve( scenes.size() * size_t( framesPerScene ) );
	allCpuMs.reserve( scenes.size() * size_t( framesPerScene ) );

	fprintf( stderr, "=== SaintOrra Native Benchmark: %dx%d %ux MSAA, %zu scene(s), %d warmup + %d measured ===\n",
			 w, h, game.samples, scenes.size(), warmupFrames, framesPerScene );

	for ( const auto& sc : scenes ) {
		game.mark( sc.site );
		game.setPortrait( sc.portrait );
		if ( sc.site == 0 ) {
			game.pitch = game.runtimeConfig.initialPitchRad;
		}
		game.cut = true;

		std::vector<double> sceneGpuMs;
		std::vector<double> sceneCpuMs;
		sceneGpuMs.reserve( size_t( framesPerScene ) );
		sceneCpuMs.reserve( size_t( framesPerScene ) );

		const int total = warmupFrames + framesPerScene;
		for ( int i = 0; i < total; ++i )
			@autoreleasepool {
				if ( i > 0 ) {
					const V2 wish = sc.walking ? recording::walkWish( i, total, game.yaw ) : V2{};
					for ( unsigned s = 0; s < recording::ticksPerFrame; ++s )
						game.applyCommand( { wish } );
					if ( sc.walking )
						game.yaw += recording::walkYawStep;
				}
				const uint64_t cpuStart = ::engine::telemetry::frontier::readContinuousTimeTicks();
				auto cmd = game.render( game.result );
				const uint64_t cpuEnd = ::engine::telemetry::frontier::readContinuousTimeTicks();
				validate( cmd );
				const double gpuMs = ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
				const double cpuMs = ::engine::telemetry::frontier::continuousTicksToMs( cpuEnd - cpuStart );
				(void)game.submissions.take();
				if ( i >= warmupFrames && std::isfinite( gpuMs ) && gpuMs >= 0.0 ) {
					sceneGpuMs.push_back( gpuMs );
					sceneCpuMs.push_back( std::max( 0.0, cpuMs ) );
					allGpuMs.push_back( gpuMs );
					allCpuMs.push_back( std::max( 0.0, cpuMs ) );
				}
			}

		BenchmarkSeries gpuSeries{};
		gpuSeries.benchmarkId = "frame_gpu_ms";
		gpuSeries.sceneFixtureId = sc.id;
		gpuSeries.subjectName = "SaintOrra_4K";
		gpuSeries.unit = "ms";
		gpuSeries.warmupSamplesDiscarded = uint32_t( warmupFrames );
		gpuSeries.lowerIsBetter = true;
		gpuSeries.rawSamplesMs = sceneGpuMs;
		const auto stGpu = gpuSeries.computeStats();
		BenchmarkSeries cpuSeries = gpuSeries;
		cpuSeries.benchmarkId = "frame_cpu_ms";
		cpuSeries.rawSamplesMs = sceneCpuMs;
		const auto stCpu = cpuSeries.computeStats();
		if ( stGpu && stCpu ) {
			fprintf( stderr, "  [%s] GPU p50=%.3f ms p95=%.3f ms max=%.3f ms | CPU p50=%.3f ms p95=%.3f ms\n",
					 sc.id, stGpu.value().p50Ms, stGpu.value().p95Ms, stGpu.value().maxMs, stCpu.value().p50Ms,
					 stCpu.value().p95Ms );
		}
		baseline.series.push_back( std::move( gpuSeries ) );
		baseline.series.push_back( std::move( cpuSeries ) );
	}

	if ( scenes.size() > 1u ) {
		BenchmarkSeries aggGpu{};
		aggGpu.benchmarkId = "frame_gpu_ms";
		aggGpu.sceneFixtureId = "FourSceneAggregate";
		aggGpu.subjectName = "SaintOrra_4K";
		aggGpu.unit = "ms";
		aggGpu.warmupSamplesDiscarded = uint32_t( warmupFrames * int( scenes.size() ) );
		aggGpu.lowerIsBetter = true;
		aggGpu.rawSamplesMs = allGpuMs;
		const auto stAggGpu = aggGpu.computeStats();
		BenchmarkSeries aggCpu = aggGpu;
		aggCpu.benchmarkId = "frame_cpu_ms";
		aggCpu.rawSamplesMs = allCpuMs;
		const auto stAggCpu = aggCpu.computeStats();
		if ( stAggGpu && stAggCpu ) {
			fprintf( stderr,
					 "  [FourSceneAggregate] GPU p50=%.3f ms p95=%.3f ms p99=%.3f ms | CPU p50=%.3f ms p95=%.3f ms\n",
					 stAggGpu.value().p50Ms, stAggGpu.value().p95Ms, stAggGpu.value().p99Ms,
					 stAggCpu.value().p50Ms, stAggCpu.value().p95Ms );
		}
		baseline.series.push_back( std::move( aggGpu ) );
		baseline.series.push_back( std::move( aggCpu ) );
	}

	if ( game.passClock && game.passClock->available() ) {
		const auto rep = game.passClock->report();
		fprintf( stderr,
				 "=== ExtendedLivePassClock (%u timed stages, %u blit stages, submission p50=%.3f ms p95=%.3f ms, stage sum=%.3f ms) ===\n",
				 rep.timedStageCount, rep.blitStageCount, rep.submissionMedianMs, rep.submissionP95Ms,
				 rep.totalStageMedianSumMs );
		std::vector<::engine::telemetry::frontier::ExtendedPassStageTime> ranked;
		for ( const auto& st : rep.stages ) {
			if ( st.frames > 0u ) {
				ranked.push_back( st );
			}
		}
		std::sort( ranked.begin(), ranked.end(),
				   []( const auto& a, const auto& b ) { return a.medianMs > b.medianMs; } );
		for ( const auto& st : ranked ) {
			fprintf( stderr, "  %-32s [%-8s] p50=%7.3f ms  p95=%7.3f ms  max=%7.3f ms  (%u frames)\n",
					 st.name, ::engine::telemetry::frontier::extendedPassStageKindName( st.kind ), st.medianMs,
					 st.p95Ms, st.maxMs, st.frames );
		}
	}
	if ( game.cpuScopeClock && game.cpuScopeClock->initialized() ) {
		const auto cpuRep = game.cpuScopeClock->report();
		fprintf( stderr, "=== CpuSubScopeClock (totalCpuUploads=%.2f MiB, perFrameUploads=%.2f KiB) ===\n",
				 double( cpuRep.totalCpuUploadsBytes ) / 1048576.0,
				 double( cpuRep.perFrameCpuUploadsBytes ) / 1024.0 );
		for ( const auto& sc : cpuRep.scopes ) {
			if ( sc.samples > 0u ) {
				fprintf( stderr, "  %-24s p50=%7.3f ms  p95=%7.3f ms  max=%7.3f ms  (%u samples)\n",
						 sc.name, sc.p50Ms, sc.p95Ms, sc.maxMs, sc.samples );
			}
		}
	}
	const auto useSnap = ::engine::core::platform::ModuleUseRegistry::instance().stats();
	fprintf( stderr, "=== Live ModuleUseRegistry: %u active ran Engine modules ===\n",
			 useSnap.activeSlots );
	{
		std::error_code ec;
		const std::filesystem::path receiptDir = "Saved/OrraMetal/AdoptionReceipts";
		std::filesystem::create_directories( receiptDir, ec );
		if ( !ec ) {
			std::ofstream rf( receiptDir / "saint_orra_live.json", std::ios::binary | std::ios::trunc );
			if ( rf ) {
				std::string cfgArray = "[";
				if ( game.configRegistry ) {
					const auto srcs = game.configRegistry->sourceSnapshot();
					std::vector<std::string> cfgPaths;
					cfgPaths.reserve( srcs.size() );
					for ( const auto& src : srcs ) {
						if ( !src.module.empty() ) {
							cfgPaths.push_back( src.module.generic_string() );
						}
						for ( const auto& inp : src.inputs ) {
							if ( !inp.file.empty() ) {
								cfgPaths.push_back( inp.file.generic_string() );
							}
						}
					}
					std::sort( cfgPaths.begin(), cfgPaths.end() );
					cfgPaths.erase( std::unique( cfgPaths.begin(), cfgPaths.end() ), cfgPaths.end() );
					for ( size_t i = 0u; i < cfgPaths.size(); ++i ) {
						if ( i > 0u ) {
							cfgArray.append( ", " );
						}
						::engine::core::platform::detail::use_registry::appendEscapedJsonString(
							cfgArray, cfgPaths[i] );
					}
				}
				cfgArray.push_back( ']' );
				rf << "{\n  \"schema_version\": 1,\n  \"subject\": \"SaintOrra\",\n  \"configs\": "
				   << cfgArray << ",\n  \"modules\": "
				   << ::engine::core::platform::ModuleUseRegistry::instance().exportModulesJsonArray()
				   << "\n}\n";
			}
		}
	}

	if ( !outJsonPath.empty() ) {
		BenchmarkBaselineStoreConfig saveCfg = *storeCfg;
		if ( !baseline.quietLeaseVerified ) {
			saveCfg.requireQuietLeaseReceipt = false;
		}
		auto saved = saveBaselineFile( outJsonPath, baseline, saveCfg );
		need( bool( saved ), "Failed to save benchmark baseline: " + ( saved ? "" : saved.error().format() ) );
		fprintf( stderr, "Saved raw-sample benchmark baseline: %s (%zu series)\n", outJsonPath.c_str(),
				 baseline.series.size() );
	}
}

enum class LensMove { Fixed, Orbit, PortraitArc };
static void record( Engine& game, int count, int w, int h, const string& folder, const string& movie,
					bool moving, bool batch, bool catalogue, bool hold, LensMove lens ) {
	const float startAngle = game.yaw;
	// Audio planning copies this callback before the image pass. Each pass
	// must start its own tour at frame zero, including on a partial export.
	auto advance = [&, nextEntry = 0, entry = 0]( Engine& scene, int i ) mutable {
		if ( lens == LensMove::PortraitArc ) {
			// Keep lens, eye height and exposure fixed through a single
			// listening phrase. The endpoints coincide with the static
			// side tests. Both halves use the same unmodified rig.
			const float phase = float( i ) / float( count - 1 );
			scene.yaw = startAngle - .75f * cosf( kPi * phase );
		} else if ( lens == LensMove::Orbit ) {
			// The normal camera, collision and groom. Sweep the same focus
			// distances in both directions and close the orbit continuously.
			const float phase = float( i ) / float( count );
			float blend = .5f - .5f * cosf( 2.f * kPi * phase );
			scene.zoom = 1.2f * blend - .2f;
			scene.yaw = startAngle + 2.f * kPi * phase;
			scene.pitch = .035f + .12f * blend;
		}
		const bool witnesses = batch && scene.study;
		const bool opening = ( catalogue || witnesses ) && i == nextEntry;
		if ( opening ) {
			const int frames = witnesses ? Cast::reviewFrames( entry ) : Procession::reviewFrames( entry );
			if ( witnesses ) {
				scene.studySite = entry;
				scene.siteTick = scene.ticks;
				scene.mark( 10 + entry );
				scene.cast.framing( entry );
			} else
				scene.creature( entry );
			if ( !scene.planningAudio )
				fprintf( stderr, "ENTRY %d %d %d %s\n", entry, i, frames,
						 witnesses ? Cast::title( entry ) : Procession::name( entry ) );
			nextEntry += frames;
			entry = ( entry + 1 ) % ( witnesses ? Cast::encounters : Procession::types );
		}
		if ( batch && !witnesses ) {
			static const int stops[] = { 0, 1, 2, 3, 4, 5, 6, 10, 26, 27, 28, 29 };
			if ( i % 6 == 0 )
				scene.mark( stops[( i / 6 ) % std::size( stops )] );
		}
		if ( i && !hold && !opening ) {
			const auto wish = moving ? recording::walkWish( i, count, scene.yaw ) : V2{};
			for ( unsigned sample = 0; sample < recording::ticksPerFrame; ++sample )
				scene.applyCommand( { wish } );
		}
		if ( catalogue ) {
			const int expected = ( entry + Procession::types - 1 ) % Procession::types;
			if ( scene.procession.Snapshot().isolated != expected || scene.procession.visible.size() != 1 ||
				 scene.procession.visible.front().action != expected )
				throw std::runtime_error( "Lost " + string( Procession::name( expected ) ) +
										  " at bestiary frame " + std::to_string( i ) );
		}
		if ( moving )
			scene.yaw += recording::walkYawStep;
		return true;
	};
	renderSequence( game, count, w, h, folder, movie, batch || catalogue, advance, []( int ) {} );
}
// Replay is isolated from campaign progress and the player's live rig.
struct Take : ::game::orra::runtime::CommandCapture {
	Engine replay;
	string name;
	Take( Engine& game, string path ) : replay( game ), name( std::move( path ) ) {
		replay.checkpoint = {};
		(void)replay.submissions.take(); // Pre-take commands belong to the original session.
		std::fill_n( replay.submittedTriangles, std::size( replay.submittedTriangles ), 0 );
		replay.newParcels = 0;
		replay.materialBatches = replay.plainIndices = replay.queryIndices = 0;
		replay.worstStreamMs = 0;
		replay.cameraSamples = {};
		replay.cut = true;
		replay.result = nil;
		replay.frame = 0; // sampling sequence starts at the first picture of the take
		replay.width = 0; // allocate separate history even at the live resolution
		inputs.reserve( maxTicks );
		game.answers = 0;
		if ( !name.empty() ) {
			listener.emplace( game.chime, game.impacts, game.filterTrack, game.soundConfig );
			sound.reserve( recording::maxFrames );
		}
		game.log = this;
	}
	TapeStart opening() const {
		const auto& r = replay.rig;
		const bool stationary = PlayerStart::fixed( replay.startMark ) &&
								simd_all( r.position == PlayerStart::station( replay.startMark ).cm );
		need( replay.review && !replay.ticks && ( stationary || r.position.x == 0.f || r.position.x == -765.f ),
			  "Unsupported tape opening" );
		return { replay.ticks,
				 r.digest(),
				 poseStamp( r.bones, r.muscles, r.skirt, r.hair, r.face, r.neckline, r.hands, r.settings,
							clothStamp( r.clothField() ), r.temple, strandStamp( r.strandFrames() ),
							r.carried ),
				 replay.witnessStamp(),
				 replay.procession.Snapshot(),
				 replay.procession.Snapshot().isolated == 21 ? StartMark::Applause
				 : r.position.x < 0							 ? StartMark::ClearLane
															 : replay.startMark };
	}
	void restore( const string& path, const string& expected ) {
		auto tape =
			Tape::load( path, replay.receipt.UTF8String, replay.assetDigest, opening(), replay.inputConfig );
		need( tape.sha256 == expected, "Input tape changed during load" );
		fprintf( stderr, "Playback %s, claimed source %s\n", expected.c_str(), tape.launch.c_str() );
		listener.reset(); // Playback has a command tape, with no captured sound.
		inputs = std::move( tape.frames );
	}
	void exportMovie( int width, int height, const string& folder = {} ) {
		need( !inputs.empty(), "Recording ended before one simulation tick" );
		if ( !replay.saveTape.empty() ) {
			auto id = Tape::save( replay.saveTape, replay.receipt.UTF8String, replay.assetDigest, opening(),
								  inputs, replay.inputConfig, replay.storageConfig );
			fprintf( stderr, "Recorded %zu ticks, tape SHA-256 %s\n", inputs.size(), id.c_str() );
		}
		PictureHistory history;
		auto advance = [&]( Engine& scene, int picture ) {
			const size_t first = size_t( picture ) * recording::ticksPerFrame;
			for ( size_t i = first; i < std::min( first + recording::ticksPerFrame, inputs.size() ); ++i ) {
				const auto& in = inputs[i];
				scene.yaw = in.yaw;
				scene.pitch = in.pitch;
				scene.zoom = in.zoom;
				const bool reset = in.cut;
				scene.cut |= reset;
				scene.filterCut |= reset;
				if ( in.stamp != commandStamp( scene.ticks, in.wish, in.sprint, in.jump, in.dash, in.answers,
											   scene.yaw, scene.pitch, scene.zoom, reset, in.parry, in.focus,
											   in.intent ) )
					throw std::runtime_error( "Replay diverged at tick " + std::to_string( scene.ticks ) +
											  " (take " + std::to_string( i ) + ") in commands or camera" );
				for ( int j = 0; j < in.answers; ++j )
					scene.answer();
				scene.applyCommand( { in.wish, in.sprint, in.jump, in.dash, in.parry, in.focus, in.intent } );
				if ( scene.planningAudio )
					continue;
				history.command( in.cut );
				const char* fault = nullptr;
				if ( !sameTakeBits( scene.RootSample(), in.root ) )
					fault = "position";
				else if ( !sameTakeBits( scene.cameraLevelCm, in.cameraLevelCm ) )
					fault = "camera height";
				else if ( !sameTakeBits( scene.GaitSample(), in.gait ) )
					fault = "gait or pupil";
				else if ( scene.rig.dashing() != in.dashing || scene.rig.longJump() != in.longJump )
					fault = "dash or long jump";
				else if ( scene.rig.digest() != in.motor )
					fault = "muscles or contacts";
				else if ( poseStamp( scene.rig.bones, scene.rig.muscles, scene.rig.skirt, scene.rig.hair,
									 scene.rig.face, scene.rig.neckline, scene.rig.hands, scene.rig.settings,
									 clothStamp( scene.rig.clothField() ), scene.rig.temple,
									 strandStamp( scene.rig.strandFrames() ), scene.rig.carried ) != in.pose )
					fault = "projected pose";
				else if ( scene.witnessStamp() != in.witness )
					fault = "witness progress";
				else if ( !sameTakeBits( scene.procession.Snapshot(), in.encounter ) )
					fault = "apparition";
				if ( fault )
					throw std::runtime_error( "Replay diverged at tick " + std::to_string( scene.ticks - 1 ) +
											  " (take " + std::to_string( i ) + ") in " + fault );
			}
			return true;
		};
		auto verify = [&]( int picture ) {
			const auto& pose = replay.view.now;
			const auto& neck = replay.cervical.now;
			const auto last = std::min( size_t( picture + 1 ) * recording::ticksPerFrame, inputs.size() ) - 1;
			if ( poseStamp( pose.bones, pose.muscle, neck.skirt, replay.rig.hair, neck.face, neck.collar,
							replay.handHistory.now, replay.settingHistory.now, clothStamp( replay.clothFrames ),
							replay.temples.now, strandStamp( replay.strandHistory.current() ),
							neck.carried ) != inputs[last].pose )
				throw std::runtime_error( "Replay pose diverged at tick " + std::to_string( replay.ticks - 1 ) +
										  " (picture " + std::to_string( picture ) + ")" );
			if ( !history.accepts( replay.view.viewport.z ) )
				throw std::runtime_error( "Replay history diverged at tick " +
										  std::to_string( replay.ticks - 1 ) + " (picture " +
										  std::to_string( picture ) + ")" );
			history.emitted();
		};
		renderSequence( replay, int( recording::pictures( inputs.size() ) ), width, height, folder, name, false,
						advance, verify, inputs, listener ? &sound : nullptr );
	}
};
// Produce the tape before rendering. All cases use the same input
// consumer, world contacts, effort and replay checks as a keyboard take.
static void jumpTest( Engine& game, const JumpRoute& route, int count, int w, int h, const string& folder,
					  const string& movie ) {
	Controls controls( game.inputConfig );
	controls.start( 0, 0 );
	route.queue( controls );
	Take take( game, movie );
	const float heading = game.rig.yaw;
	uint64_t departure = 0, landing = 0, apex = 0;
	bool dashed = false, longJump = false;
	float rise = 0;
	controls.recordFrames( count, [&]( uint64_t due ) {
		for ( auto tick = game.ticks; tick < due; ++tick ) {
			const auto command = controls.consume( tick, game );
			need( command.jump == ( tick == route.jumpTick() ), "Missing or repeated jump input" );
			need( command.dash == ( route.isDash() && tick == JumpRoute::dashTick ),
				  "Missing or repeated dash input" );
			game.advanceCommand( command, heading );
			if ( tick >= JumpRoute::dashTick && tick < route.jumpTick() )
				dashed |= game.rig.dashing();
			if ( game.rig.airborne() ) {
				longJump |= game.rig.longJump();
				need( !landing, "Unexpected second jump" );
				if ( !departure )
					departure = tick;
				const float height = game.rig.position.z - game.rig.supportZ();
				if ( height > rise ) {
					rise = height;
					apex = tick;
				}
			} else if ( departure && !landing )
				landing = tick;
		}
	} );
	take.finish( game );
	need( take.inputs.size() == size_t( count ) * recording::ticksPerFrame, "Incomplete jump recording" );
	if ( route.isDash() ) {
		need( dashed, "Dash did not engage before the jump" );
		need( longJump, "Dash did not produce a long jump" );
		fprintf( stderr, "Dash command %llu, long jump confirmed in flight\n", JumpRoute::dashTick );
	}
	need( departure && rise > 0 && landing > apex, "Jump did not depart and land" );
	fprintf( stderr,
			 "Jump command %llu, first air %llu, peak clearance %.2f cm at %llu, landed %llu, "
			 "%llu ticks, yaw %.4f rad. Scripted input, no display timing\n",
			 route.jumpTick(), departure, rise, apex, landing, game.ticks, game.yaw );
	take.exportMovie( w, h, folder );
}
// The ordinary diagonal controls plus a 45 degree viewing angle traverse
// the centre line. A standing pause and a reversal exercise two different
// transfers. Do not relocate, drive the capsule or rewrite poses mid-take.
static void returnTest( Engine& game, int count, int w, int h, const string& folder, const string& movie ) {
	const V3 start = game.rig.position;
	need( game.review && !game.checkpoint.enabled() && !game.ticks && start.z == 0 &&
			  game.city.canStand( start ),
		  "Invalid return start" );
	constexpr uint64_t release = 948, resume = release + 240, reverse = resume + 240;
	Controls controls( game.inputConfig );
	controls.start( 0, 0 );
	const auto at = []( uint64_t t ) { return ( double( t ) + .5 ) / ::engine::core::SimulationHz; };
	controls.drag( at( 0 ), ( .25f * kPi ) / controls.profile.dragYawScale, 3 );
	Take take( game, movie );
	bool done = false;
	int up = 0, down = 0, held = 0;
	V3 rest{};
	controls.recordFrames( count, [&]( uint64_t due ) {
		while ( game.ticks < due ) {
			const auto t = game.ticks;
			const auto prior = game.rig.position;
			const auto pair = [&]( int a, int b, bool press ) {
				controls.key( at( t ), a, press );
				controls.key( at( t ), b, press );
			};
			if ( t == 0 || t == resume )
				pair( 13, 0, true );
			if ( t == release || t == reverse )
				pair( 13, 0, false );
			if ( t == reverse )
				pair( 1, 2, true );
			if ( !done && t > reverse && prior.x < start.x + 10.f ) {
				pair( 1, 2, false );
				done = true;
				fprintf( stderr, "Return release tick %llu\n", t );
			}
			auto command = controls.consume( t, game );
			game.advanceCommand( command, game.yaw );
			const auto p = game.rig.position;
			need( !game.rig.airborne() && std::abs( p.y - start.y ) < .5f && p.z == game.city.floor( p ),
				  "Lost return route" );
			if ( p.z != prior.z ) {
				need( std::abs( p.z - prior.z ) == 16.f, "Skipped return tread" );
				if ( p.z > prior.z )
					++up;
				else
					++down;
			}
			if ( t == resume - 120 )
				rest = p;
			if ( t >= resume - 120 && t < resume ) {
				need( p.z > 0 && p.z < 384 && simd_distance( rest, p ) < .1f && game.rig.speed < .1f,
					  "Unstable mid-stair pause" );
				++held;
			}
		}
	} );
	take.finish( game );
	fprintf( stderr, "Return %d up %d down, held %d ticks at %.1f cm, travel %.2f cm, %.3f cm/s, %llu ticks\n",
			 up, down, held, rest.z, game.rig.position.x - start.x, game.rig.speed, game.ticks );
	need( done && up >= 12 && down == up && held == 120 && simd_distance( start, game.rig.position ) < 30.f &&
			  game.rig.speed < .1f && !game.cast.dirty() &&
			  take.inputs.size() == size_t( count ) * recording::ticksPerFrame,
		  "Incomplete stair return" );
	take.exportMovie( w, h, folder );
}

// Start on the nave floor. A review may choose a starting mark but
// crossing treads and answering both calls must use normal input.
// Answer through the normal fixed-tick controls. Check the side indicated
// by the two transformed hooks at the very first eligible simulation tick.
static void parryTest( Engine& game, int count, int w, int h, const string& folder, const string& movie ) {
	need( game.review && !game.checkpoint.enabled() && !game.ticks && game.procession.current() == 21,
		  "Parry route requires isolated Bell Street" );
	Controls controls( game.inputConfig );
	ParryRoute::enqueue( controls );
	Take take( game, movie );
	uint8_t prior = 0;
	int answered = 0, impact = 0;
	uint64_t lastReturn = 0;
	for ( int i = 0; i < recording::ticksPerFrame * count; ++i ) {
		auto cmd = ParryRoute::next( controls, game.ticks, game );
		game.advanceCommand( cmd, game.yaw );
		uint8_t event = game.procession.handSound();
		const auto& receipt = game.procession.intercept();
		if ( i < 648 ) {
			const auto owner = game.rig.parryTarget();
			const bool returned = receipt.confirmed( owner );
			need( returned == ( event != prior && ( event & 0xf0 ) == 64 ),
				  "Parry receipt and sound disagree" );
			impact += int( game.procession.incoming().count );
			if ( returned ) {
				need( receipt.reply.serial() > lastReturn && receipt.channel >= 1 && receipt.channel <= 2 &&
						  anatomy::carried( receipt.site ) && game.procession.incoming().count == 0,
					  "Repeated or unopposed parry receipt" );
				++answered;
				lastReturn = receipt.reply.serial();
				if ( game.profile )
					fprintf(
						stderr,
						"Parry receipt %llu caller %u channel %u station %u site %u probe %u at %d + %.6f\n",
						static_cast<unsigned long long>( lastReturn ), owner, unsigned( receipt.channel ),
						receipt.station, unsigned( receipt.site ), receipt.probe, i, receipt.fraction );
			}
		}
		if ( i < 648 && event != prior && event ) {
			fprintf( stderr, "F result at tick %d, event %u, dread %.3f, burst %.3f\n", i, unsigned( event ),
					 game.procession.dread(), game.rig.burstReserve() );
		}
		prior = event;
	}
	take.finish( game );
	need( answered == 4 && impact == 0 && !game.procession.victories() && !game.cast.dirty() &&
			  game.procession.CampaignVictories().none() &&
			  take.inputs.size() == size_t( count ) * recording::ticksPerFrame,
		  "Incomplete parry receipt or progression changed" );
	take.exportMovie( w, h, folder );
}

static void answerTest( Engine& game, int count, int w, int h, const string& folder, const string& movie,
						bool applause ) {
	const int type = applause ? 21 : 19;
	float startX = 0;
	need( game.review && !game.checkpoint.enabled() && !game.ticks, "Invalid reply test start" );
	game.creature( type );
	startX = game.rig.position.x;
	game.yaw = applause ? -.38f : .44f;
	game.pitch = -.045f;
	game.zoom = 1.02f;
	Controls controls( game.inputConfig );
	controls.start( 0, 0 );
	const auto at = []( uint64_t tick ) { return ( double( tick ) + .5 ) / ::engine::core::SimulationHz; };
	Take take( game, movie );
	int replies = 0, held = 0;
	bool moving = false, placed = false;
	while ( game.ticks < uint64_t( count ) * recording::ticksPerFrame ) {
		const auto tick = game.ticks;
		need( controls.due( double( tick + 1 ) / ::engine::core::SimulationHz, tick ) == tick + 1,
			  "Reply input boundary" );
		const auto state = game.procession.Snapshot();
		if ( replies < 2 ) {
			need( state.type == type && state.beat == replies &&
					  ( applause ? state.pressure < .95f : state.pressure == 0 ),
				  "Lost or missed a call" );
			const int key = applause ? 1 : replies == 0 ? 2 : 0;
			const float side = replies == 0 ? 1.f : -1.f;
			if ( !moving && !placed && state.beatSeconds > ( replies == 0 ? .1f : .065f ) ) {
				controls.key( at( tick ), key, true );
				moving = true;
			}
			if ( moving &&
				 ( applause ? startX - game.rig.position.x >= 68.f : game.rig.position.y * side >= 45 ) ) {
				controls.key( at( tick ), key, false );
				moving = false;
				placed = true;
			}
			if ( state.eligible ) {
				const auto cue = game.procession.replyCue();
				need( cue.eligible && ( applause || cue.sourceCm.y == side * 102 ), "Wrong sound source" );
				const auto& actor = game.procession.visible.at( 0 );
				const auto pose = Procession::pose( actor.action, actor.phase );
				if ( !applause ) {
					auto south = simd_mul( pose[1], V4{ 0, -102, 208, 1 } );
					auto north = simd_mul( pose[2], V4{ 0, 102, 236, 1 } );
					need( placed && cosf( actor.yaw ) * south.y > 0 && ( north.z - south.z ) * side > 40,
						  "Assize hook or player on wrong side" );
					if ( held == 26 )
						fprintf( stderr, "Assize reply %d tick %llu Y %.2f south/north hooks %.2f/%.2f cm\n",
								 replies + 1, tick, game.rig.position.y, south.z, north.z );
				} else {
					need( placed && actor.phase >= float( replies ) + .65f &&
							  actor.phase < float( replies ) + 1.f,
						  "Wrong Applause call" );
					if ( held == 26 )
						fprintf( stderr, "Last Applause reply %d tick %llu X %.2f phase %.5f\n", replies + 1,
								 tick, game.rig.position.x, actor.phase );
				}
				if ( ++held == 27 ) {
					controls.key( at( tick ), 14, true );
					controls.key( at( tick + 3 ), 14, false );
					++replies;
					startX = game.rig.position.x;
					held = 0;
					placed = false;
				}
			}
		}
		game.advanceCommand( controls.consume( tick, game ), game.yaw );
		need( !game.rig.airborne() && game.rig.position.z == 0, "Reply test lost street contact" );
	}
	take.finish( game );
	need( replies == 2 && game.procession.victories() == 1 && !game.cast.dirty() &&
			  game.procession.Snapshot().reviewedMask == ( 1ull << type ) &&
			  take.inputs.size() == size_t( count ) * recording::ticksPerFrame,
		  "Incomplete reply take" );
	take.exportMovie( w, h, folder );
}
static void choirTest( Engine& game, int count, int w, int h, const string& folder, const string& movie ) {
	constexpr int witness = Cast::bellWidow;
	const V3 mark = Cast::sight( witness );
	const V3 start = game.rig.position;
	need( game.review && !game.checkpoint.enabled() && !game.ticks && !game.cast.cleared( witness ) &&
			  start.z == 0 && game.city.canStand( start ),
		  "Invalid choir start" );
	Controls controls( game.inputConfig );
	controls.start( 0, 0 );
	const auto at = []( uint64_t tick ) { return ( double( tick ) + .5 ) / ::engine::core::SimulationHz; };
	controls.key( at( 0 ), 13, true );
	Take take( game, movie );
	int steps = 0, replies = 0, wait = 0;
	bool released = false;
	V3 stopped{};
	controls.recordFrames( count, [&]( uint64_t due ) {
		while ( game.ticks < due ) {
			const auto t = game.ticks;
			const auto prior = game.rig.position;
			if ( !released && prior.x >= mark.x - 9.f ) {
				controls.key( at( t ), 13, false );
				released = true;
				fprintf( stderr, "Choir W released at tick %llu\n", t );
			}
			const bool ready = released && game.rig.speed < .1f && game.cast.awaitingReply( witness );
			wait = ready ? wait + 1 : 0;
			if ( wait == 28 ) {
				need( prior.z == mark.z && replies < 2, "Reply outside gallery" );
				if ( !replies )
					stopped = prior;
				controls.key( at( t ), 14, true );
				controls.key( at( t + 3 ), 14, false );
				fprintf( stderr, "Choir E reply %d at tick %llu\n", ++replies, t );
			}
			const auto command = controls.consume( t, game );
			game.advanceCommand( command, game.yaw );
			const auto p = game.rig.position;
			need( !game.rig.airborne() && p.y == start.y && p.x >= prior.x - .05f &&
					  p.z == game.city.floor( p ),
				  "Lost stair contact" );
			if ( p.z != prior.z ) {
				need( p.z == prior.z + 16.f, "Skipped choir tread" );
				fprintf( stderr, "Choir riser %d tick %llu height %.1f x %.2f cm from start\n", ++steps, t, p.z,
						 p.x - start.x );
			}
			if ( replies )
				need( simd_length( p - stopped ) < .5f, "Unplanted during a reply" );
		}
	} );
	take.finish( game );
	fprintf( stderr,
			 "Choir %d steps, %d replies, %.2f cm from start, %.2f cm above nave, %.3f cm/s, %llu ticks\n",
			 steps, replies, game.rig.position.x - start.x, game.rig.position.z, game.rig.speed, game.ticks );
	need( steps == 24 && replies == 2 && game.cast.cleared( witness ) && !game.cast.dirty() &&
			  game.rig.position.z == mark.z && game.rig.speed < .1f &&
			  simd_length( game.rig.position - mark ) < 50.f &&
			  take.inputs.size() == size_t( count ) * recording::ticksPerFrame,
		  "Incomplete gallery input take" );
	take.exportMovie( w, h, folder );
}
// Run the same input interval as the flat-floor stride sweep in PlantTest.
static void strideTest( Engine& game, int release, int count, int w, int h, const string& folder,
						const string& movie ) {
	Controls controls( game.inputConfig );
	controls.start( 0, 0 );
	const auto at = []( int tick ) { return ( double( tick ) + .5 ) / ::engine::core::SimulationHz; };
	const int stop = release + 300;
	controls.key( at( 0 ), 13, true );
	controls.shift( at( 0 ), true );
	controls.shift( at( release ), false );
	controls.key( at( stop ), 13, false );
	Take take( game, movie );
	const float heading = game.rig.yaw;
	float fastest = 0, lowest = 1000, walking = 0;
	controls.recordFrames( count, [&]( uint64_t due ) {
		while ( game.ticks < due ) {
			const int tick = int( game.ticks );
			const auto command = controls.consume( game.ticks, game );
			need( command.sprint == ( tick < release ) && command.forward == float( tick < stop ),
				  "Lost stride input edge" );
			game.advanceCommand( command, heading );
			const auto& rig = game.rig;
			fastest = std::max( fastest, rig.speed );
			if ( tick == stop - 1 )
				walking = rig.speed;
			if ( tick >= release && tick < stop ) {
				const float hip = simd_mul( rig.bones[0], V4{ 0, 0, 86, 1 } ).z;
				need( std::isfinite( hip ) && hip > 65, "Invalid hip height in stride exit" );
				lowest = std::min( lowest, hip );
			}
		}
	} );
	take.finish( game );
	need( fastest > 500 && fabsf( walking - 118.f ) < 2 && game.rig.speed == 0 &&
			  take.inputs.size() == size_t( count ) * recording::ticksPerFrame,
		  "Incomplete stride exit" );
	fprintf( stderr,
			 "Sprint to walk at tick %d, release W at %d. Peak %.2f, walk %.2f cm/s, low hip %.2f cm. Scripted "
			 "input, no display timing\n",
			 release, stop, fastest, walking, lowest );
	take.exportMovie( w, h, folder );
}

static void driveTestBatch( Engine& game, Controls& controls, const TestRoute& route, uint64_t due ) {
	for ( uint64_t tick = game.ticks; tick < due; ++tick ) {
		const auto command = route.consume( controls, tick, game );
		if ( route.action == TestRoute::Action::Player ) {
			const auto mark = game.startMark;
			// Like the existing jump routes, an observation orbit does not steer.
			const float heading = mark == StartMark::Applause  ? Procession::reviewYaw( 21 )
								  : PlayerStart::fixed( mark ) ? PlayerStart::station( mark ).yaw
															   : 0.f;
			game.advanceCommand( command, heading );
			game.report.observe( game.rig, command, tick );
			if ( game.profile && game.exercise &&
				 ( game.exercise->plan.test == PlayerRoute::Move::LowPace ||
				   game.exercise->plan.test == PlayerRoute::Move::OpenPace ) )
				game.report.posture( game.rig, command, tick );
			if ( tick + 1 == route.durationTicks )
				game.report.finish( game.rig );
		} else
			game.advanceCommand( command, game.yaw );
	}
	need( game.ticks == due, "incorrect simulation tick count" );
}
static void driveTest( Engine& game, Controls& controls, const TestRoute& route, double elapsed ) {
	const double duration = double( route.durationTicks ) / ::engine::core::SimulationHz;
	driveTestBatch( game, controls, route, controls.due( std::min( elapsed, duration ), game.ticks ) );
}
static void playerTest( Engine& game, int w, int h, const string& folder, const string& movie ) {
	const auto& plan = *game.exercise;
	Controls controls( game.inputConfig );
	plan.enqueue( controls );
	Take take( game, movie );
	TestRoute route( plan.plan.seconds, TestRoute::Action::Player );
	controls.recordFrames( plan.frames(),
						   [&]( uint64_t due ) { driveTestBatch( game, controls, route, due ); } );
	take.finish( game );
	need( take.inputs.size() == route.durationTicks, "Incomplete player route" );
	take.exportMovie( w, h, folder );
}
// Exercise the same command tape and exporter without claiming a display
// measurement. Deliberately group inputs unevenly across host updates.
static void replayTest( Engine& game, unsigned duration, const string& movie, int w, int h ) {
	TestRoute route( duration );
	Controls controls( game.inputConfig );
	controls.start( 0, game.ticks );
	Take take( game, movie );
	route.replay( controls, [&]( uint64_t due ) { driveTestBatch( game, controls, route, due ); } );
	need( take.inputs.size() == route.durationTicks, "incomplete offscreen test" );
	take.finish( game );
	fprintf( stderr, "Offscreen route, %llu ticks, no display timing\n", game.ticks );
	take.exportMovie( w, h );
}

@interface PlayView : MTKView <MTKViewDelegate, NSWindowDelegate> {
@public
	Engine* game;
	std::optional<Controls> controls;
	std::unique_ptr<::engine::input::PlatformInputHub> inputHub;
	std::unique_ptr<::engine::input::PlatformInputHost> inputHost;
	double lastInputSampleSec;
	uint64_t lastHapticGuardSerial;
	Clock::time_point report;
	unsigned submitted, displayed;
	int testSeconds;
	TestRoute::Action routeAction;
	Clock::time_point begun;
	string testMovie;
	Command prior;
	std::unique_ptr<Take> recording;
	bool snapshot, finished;
	std::optional<GuidanceKey> lastGuidance;
	double displayRate;
	Sound sound;
	std::unique_ptr<::game::orra::runtime::Remote> remote;
}
@end
@implementation PlayView
// Presentation receipts belong to Metal. Record the window and screen
// only on the UI thread at changes and at both ends of a timed trial.
// Window state is context, never evidence that a frame reached the screen.
- (void)reportExposure:(NSNotification*)notice {
	if ( !testSeconds || finished )
		return;
	auto win = self.window;
	NSNumber* display = win.screen.deviceDescription[@"NSScreenNumber"];
	const auto key = CGDirectDisplayID( [display unsignedIntValue] );
	const char* source = notice ? notice.name.UTF8String : submitted ? "end" : "begin";
	fprintf( stderr,
			 "Display state %s after %u submitted, app active %d window visible %d exposed %d "
			 "miniaturized %d screen attached %d active %d asleep %d\n",
			 source, submitted, int( NSApp.active ), int( win.visible ),
			 int( bool( win.occlusionState & NSWindowOcclusionStateVisible ) ), int( win.miniaturized ),
			 int( display != nil ), display ? int( CGDisplayIsActive( key ) ) : -1,
			 display ? int( CGDisplayIsAsleep( key ) ) : -1 );
}
// Native macOS multi-device input is owned by Engine's PlatformInputHost +
// PlatformInputHub (Mouse+KB, Apple Trackpad+KB, Steam Controller/Deck, Xbox
// One/Series/Elite, PlayStation DualSense/Edge/DS4, Nintendo Switch Pro, MFi).
- (void)pumpPlatformInputAt:(double)sampleTime {
	if ( testSeconds || finished || !inputHost || !inputHub || !self.window.isKeyWindow )
		return;
	const float dtSec =
		lastInputSampleSec > 0. ? float( std::clamp( sampleTime - lastInputSampleSec, 0.0, 0.1 ) )
								: float( ::engine::core::SimulationTick );
	lastInputSampleSec = sampleTime;
	inputHost->poll( sampleTime );
	const auto handAvail =
		game->rig.gearStowed() ? ::engine::character::HandAvailability::BothFree
							   : ::engine::character::HandAvailability::RightOccupied;
	const auto engineIntent =
		inputHub->update( sampleTime, dtSec, game->yaw, handAvail, game->rig.parrying() );
	::engine::core::V2 localStick{};
	const auto* activePad = inputHub->activeGamepad();
	if ( activePad != nullptr ) {
		localStick =
			::engine::input::processStick2D( activePad->leftStickRaw, inputHub->config().defaultMoveStick );
		if ( simd_length_squared( localStick ) > 1.f )
			localStick = simd_normalize( localStick );
	}
	controls->applyPlatformFrame( engineIntent, inputHub->extendedControlSignals(), inputHub->activeFamily(),
								  localStick, activePad != nullptr );
	if ( activePad != nullptr ) {
		const auto gi = game->rig.guardImpact();
		if ( gi.serial != 0 && gi.serial != lastHapticGuardSerial ) {
			lastHapticGuardSerial = gi.serial;
			::engine::input::ControllerHapticOutput h{};
			h.targetDeviceId = activePad->deviceId;
			h.lowFreqMotor01 = gi.broken ? 0.92f : 0.48f;
			h.highFreqMotor01 = gi.broken ? 0.85f : 0.72f;
			h.leftTriggerMotor01 = 0.55f;
			h.rightTriggerMotor01 = 0.55f;
			h.durationSec = gi.broken ? 0.22f : 0.09f;
			h.leftTriggerResistance01 = std::clamp( game->rig.breath * 0.65f, 0.f, 0.85f );
			h.rightTriggerResistance01 = std::clamp( game->rig.breath * 0.65f, 0.f, 0.85f );
			h.leftTriggerStartPos01 = 0.25f;
			h.rightTriggerStartPos01 = 0.25f;
			inputHub->submitHaptics( h );
		}
	}
}
- (void)finishCapture {
	if ( recording ) {
		recording->finish( *game );
		game->cut = true;
		auto take = std::move( recording );
		lastGuidance.reset();
		// R is sampled after its tick. A start immediately followed by
		// quit (or two edges on one tick) can leave no frames to export.
		if ( !testSeconds && take->inputs.empty() ) {
			fprintf( stderr, "Recording cancelled before the first tick. No movie written.\n" );
			return;
		}
		self.window.title = @"Saint Orra    /    Exporting the recording at 60 fps…";
		if ( testSeconds )
			need( take->inputs.size() == size_t( testSeconds ) * ::engine::core::SimulationHz,
				  "incomplete live test recording" );
		take->exportMovie( int( self.drawableSize.width ), int( self.drawableSize.height ) );
		report = Clock::now();
	}
}
// R edges belong to the command tape's simulation clock. Never rebase
// to the latest drawable after serving a start or stop within a backlog.
- (void)toggleCapture {
	const double begin = NSProcessInfo.processInfo.systemUptime;
	const bool stopping = bool( recording );
	try {
		if ( stopping ) {
			[self finishCapture];
		} else {
			string name = "Previews/Metal-" + std::to_string( time( nullptr ) ) + "-" +
						  std::to_string( game->ticks ) + ".mp4";
			recording = std::make_unique<Take>( *game, name );
		}
	} catch ( const std::exception& err ) {
		fprintf( stderr, "Recording error %s\n", err.what() );
		if ( finished )
			game->failed = true;
		recording.reset();
		game->log = nullptr;
		report = Clock::now();
	}
	// Capturing a copy of the simulation can block the main thread just as
	// exporting it can. Keep pre-existing input debt across either boundary.
	controls->excludeExport( begin, NSProcessInfo.processInfo.systemUptime );
	if ( stopping ) {
		displayed = game->stats->presented();
		game->stats->markResume();
		report = Clock::now();
	}
}
- (void)advanceControlsToTick:(uint64_t)due {
	for ( auto tick = game->ticks; tick < due; ++tick ) {
		const auto command = controls->consume( tick, *game );
		game->advanceCommand( command, game->yaw );
		for ( unsigned i = 0; i < command.recordingEdges; ++i )
			[self toggleCapture];
		if ( recording && recording->inputs.size() >= maxTicks )
			[self toggleCapture];
	}
	need( game->ticks == due, "live input clock diverged" );
}
- (void)stopPlay {
	if ( finished )
		return;
	[self willExit:nil];
	[NSApp terminate:nil];
}
- (void)willExit:(NSNotification*)note {
	if ( finished )
		return;
	if ( testSeconds ) {
		[self reportExposure:nil];
		[NSWorkspace.sharedWorkspace.notificationCenter removeObserver:self];
	}
	finished = true;
	self.paused = YES;
	const double through = NSProcessInfo.processInfo.systemUptime;
	if ( !sound.Stop( testSeconds != 0 ) )
		game->failed = true;
	try {
		if ( remote )
			remote->finish( through );
		remote.reset();
		if ( submitted && !testSeconds && !game->failed ) {
			// A queued release or recording edge may follow a long stretch
			// without a drawable. Each take still stops at its own tick limit.
			controls->drainFinal( through, game->ticks, [&]( uint64_t due ) {
				@autoreleasepool {
					[self advanceControlsToTick:due];
				}
			} );
		}
		game->checkpoint.finish( game->rig, game->cast, game->procession );
		if ( !testSeconds )
			controls->report();
		if ( prior )
			validate( prior );
		game->submissions.flush( "After final drawable" );
		if ( testSeconds && game->ticks != uint64_t( testSeconds ) * ::engine::core::SimulationHz )
			game->failed = true;
		fprintf( stderr, "Live time %.3fs, memory %.1f MiB process, %.1f MiB Metal\n",
				 submitted ? seconds( begun ) : 0., mem() / 1048576.,
				 game->gpu.currentAllocatedSize / 1048576. );
		game->reportPhysics();
		game->reportLens();
		game->reportHost( "Window" );
		const auto observation = game->stats->report();
		::game::orra::runtime::recordFrameStatsToProfiler( observation, *game->profiler );
		if ( observation.submitted && observation.dropped == observation.submitted )
			fprintf( stderr,
					 "No confirmed presentation. All %llu drawable callbacks supplied zero "
					 "presentedTime. GPU completion does not establish display.\n",
					 observation.dropped );
		need( observation.submitted == submitted, "Window and renderer submission counts disagree" );
		if ( testSeconds ) {
			const auto last = uint64_t( testSeconds ) * ::engine::core::SimulationHz;
			fprintf( stderr, "Window evidence %s, continuous %g Hz floor %s, continuous %g Hz budget %s\n",
					 observation.observed( last ) ? "complete" : "incomplete", game->frameConfig.floorFps,
					 observation.metFloor( last ) ? "met" : "unproven or missed", game->frameConfig.targetFps,
					 observation.metBudget( last ) ? "met" : "unproven or missed" );
		}
		if ( testSeconds && !observation.observed( uint64_t( testSeconds ) * ::engine::core::SimulationHz ) ) {
			fprintf( stderr, "Incomplete timed test, last presented frame %llu tick %llu\n",
					 observation.lastPresented.frame, observation.lastPresented.tick );
			game->failed = true;
		}
		if ( !game->failed && !game->stats->failed.load() )
			[self finishCapture];
	} catch ( const std::exception& err ) {
		game->failed = true;
		fprintf( stderr, "Exit error %s\n", err.what() );
	}
	// AppKit may exit directly for Command-Q without returning to main.
	if ( game->failed || game->stats->failed.load() )
		std::exit( EXIT_FAILURE );
}
- (BOOL)acceptsFirstResponder {
	return YES;
}
- (BOOL)windowShouldClose:(NSWindow*)sender {
	[self stopPlay];
	return YES;
}
- (void)windowDidResignKey:(NSNotification*)n {
	(void)n;
	if ( !testSeconds ) {
		const double nowSec = NSProcessInfo.processInfo.systemUptime;
		controls->blur( nowSec );
		if ( inputHost )
			inputHost->handleFocusLost( nowSec );
	}
}
- (void)windowDidBecomeKey:(NSNotification*)n {
	(void)n;
	if ( !testSeconds )
		controls->shift( NSProcessInfo.processInfo.systemUptime,
						 ( [NSEvent modifierFlags] & NSEventModifierFlagShift ) != 0 );
}
- (void)flagsChanged:(NSEvent*)e {
	if ( !testSeconds ) {
		if ( inputHost )
			inputHost->handleNSEvent( e );
		controls->shift( e.timestamp, ( e.modifierFlags & NSEventModifierFlagShift ) != 0 );
	}
}
- (void)keyDown:(NSEvent*)e {
	if ( e.isARepeat )
		return;
	unsigned short k = e.keyCode;
	if ( testSeconds ) {
		if ( k == Controls::Profile::escape ) {
			game->failed = true;
			[self stopPlay];
		}
		return;
	}
	if ( k == Controls::Profile::escape ) {
		[self stopPlay];
		return;
	}
	if ( inputHost )
		inputHost->handleNSEvent( e );
	controls->key( e.timestamp, k, true );
	if ( k == Controls::Profile::capture )
		snapshot = true; // C
	if ( !game->review )
		return;
	unichar code =
		e.charactersIgnoringModifiers.length ? [e.charactersIgnoringModifiers characterAtIndex:0] : 0;
	if ( k == 33 || k == 30 )
		code = k == 33 ? '[' : ']';
	if ( ( code >= '0' && code <= '9' ) || code == '-' || code == '[' || code == ']' )
		controls->review( e.timestamp, code );
}
- (void)keyUp:(NSEvent*)e {
	if ( !testSeconds ) {
		if ( inputHost )
			inputHost->handleNSEvent( e );
		controls->key( e.timestamp, e.keyCode, false );
	}
}
- (void)mouseMoved:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)mouseDown:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)mouseUp:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)rightMouseDown:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)rightMouseUp:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)otherMouseDown:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)otherMouseUp:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)mouseDragged:(NSEvent*)e {
	if ( testSeconds )
		return;
	if ( inputHost )
		inputHost->handleNSEvent( e );
	controls->drag( e.timestamp, e.deltaX, e.deltaY );
}
- (void)rightMouseDragged:(NSEvent*)e {
	if ( testSeconds )
		return;
	if ( inputHost )
		inputHost->handleNSEvent( e );
	controls->drag( e.timestamp, e.deltaX, e.deltaY );
}
- (void)scrollWheel:(NSEvent*)e {
	if ( testSeconds )
		return;
	if ( inputHost )
		inputHost->handleNSEvent( e );
	if ( !e.hasPreciseScrollingDeltas )
		controls->scroll( e.timestamp, e.scrollingDeltaY );
}
- (void)magnifyWithEvent:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)rotateWithEvent:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)pressureChangeWithEvent:(NSEvent*)e {
	if ( !testSeconds && inputHost )
		inputHost->handleNSEvent( e );
}
- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size {
}
- (void)drawInMTKView:(MTKView*)view {
	@autoreleasepool {
		try {
			ORRA_PROFILE_SCOPE( "SaintOrra.DrawFrame" );
			if ( finished )
				return;
			need( !game->stats->failed.load(), "Metal submission failed" );
			auto drawable = [&] {
				ORRA_PROFILE_SCOPE( "Acquire drawable" );
				return view.currentDrawable;
			}();
			if ( !drawable ) {
				game->stats->missDrawable();
				return;
			}
			const bool readback = snapshot || ( remote && remote->wantsFrame() );
			game->resize( (int)drawable.texture.width, (int)drawable.texture.height, readback );
			if ( !submitted ) {
				if ( testSeconds )
					[self reportExposure:nil];
				fprintf( stderr, "Live drawable %d x %d, native rendering, target %g Hz, floor %g Hz\n",
						 game->width, game->height, game->frameConfig.targetFps, game->frameConfig.floorFps );
				if ( game->exercise )
					game->exercise->enqueue( *controls );
				else if ( routeAction == TestRoute::Action::Returns )
					ParryRoute::enqueue( *controls );
				else
					controls->start( testSeconds ? 0. : NSProcessInfo.processInfo.systemUptime, game->ticks );
				if ( !testMovie.empty() )
					recording = std::make_unique<Take>( *game, testMovie );
				// Capture preparation is outside the timed session.
				report = begun = Clock::now();
			}
			const auto now = submitted ? Clock::now() : begun;
			bool terminal = false;
			if ( testSeconds ) {
				auto elapsed = std::chrono::duration<double>( now - begun ).count();
				TestRoute route( testSeconds, routeAction );
				driveTest( *game, *controls, route, elapsed );
				if ( !submitted )
					fprintf( stderr, "Window opening sample tick %llu\n", (unsigned long long)game->ticks );
				terminal = game->ticks == route.durationTicks;
			} else {
				const double sampleTime = NSProcessInfo.processInfo.systemUptime;
				[self pumpPlatformInputAt:sampleTime];
				const bool liveClockStepped = !remote || remote->admit( *game, *controls, sampleTime );
				if ( liveClockStepped )
					[self advanceControlsToTick:controls->due( sampleTime, game->ticks )];
			}
			// Review, live recording and timed routes use the same display phase.
			// Commands and offline replay remain on exact simulation endpoints.
			const bool exact = terminal || ( remote && remote->paused() );
			const float phase = exact ? 1.f : controls->presentationFraction();
			const float drawSeconds = exact ? 0.f : controls->presentationSeconds();
			sound.SetVocalExertion( std::clamp( game->rig.breath, 0.f, 1.f ),
									std::clamp( 1.f - game->rig.burstReserve(), 0.f, 1.f ),
									std::fmod( std::max( 0.f, game->rig.phase ) * ( 1.f / ( 2.f * float( M_PI ) ) ),
											   1.f ) );
			sound.Update( game->city, game->rig.position, game->yaw, game->chime, game->impacts,
						  game->filterTrack );
			prior = game->render( readback ? game->result : drawable.texture, drawable, phase, drawSeconds );
			if ( readback ) {
				validate( prior );
				try {
					if ( snapshot )
						game->save( "Previews/Metal-" + std::to_string( time( nullptr ) ) + "-" +
									std::to_string( game->frame ) + ".png" );
					snapshot = false;
				} catch ( const std::exception& err ) {
					fprintf( stderr, "%s\n", err.what() );
					snapshot = false;
				}
			}
			++submitted;
			if ( remote )
				remote->frame( *game, readback, displayRate );
			if ( terminal ) {
				self.paused = YES;
				dispatch_async( dispatch_get_main_queue(), ^{
				  [self stopPlay];
				} );
				return;
			}
			// Response windows may be shorter than the performance report.
			// Update their prompts at the very first visible opportunity.
			const double interval = seconds( report );
			const bool refresh = interval > .65;
			if ( refresh ) {
				auto seen = game->stats->presented();
				displayRate = ( seen - displayed ) / interval;
				displayed = seen;
				report = Clock::now();
			}
			V3 feet = game->rig.position;
			feet.z = game->rig.supportZ();
			const auto key = guidanceKey( game->cast, game->procession, feet, game->review, bool( recording ) );
			if ( refresh || !lastGuidance || *lastGuidance != key ) {
				lastGuidance = key;
				const auto status = guidanceText( key );
				self.window.title =
					[NSString stringWithFormat:@"Saint Orra    /    %@    ·    %@    /    %.1f fps",
											   @( City::district( feet ) ), @( status.c_str() ), displayRate];
			}
		} catch ( const std::exception& e ) {
			game->failed = true;
			fprintf( stderr, "%s\n", e.what() );
			[self stopPlay];
		}
	}
}
@end
static void play( Engine& game, int w, int h, int testSeconds, TestRoute::Action action,
				  const string& testMovie ) {
	game.stats = std::make_shared<FrameStats>( game.frameConfig );
	[NSApplication sharedApplication];
	[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
	auto menu = [NSMenu new];
	auto entry = [NSMenuItem new];
	[menu addItem:entry];
	auto sub = [NSMenu new];
	[sub addItemWithTitle:@"Quit Saint Orra" action:@selector( terminate: ) keyEquivalent:@"q"];
	entry.submenu = sub;
	[NSApp setMainMenu:menu];
	NSRect r = NSMakeRect( 0, 0, game.runtimeConfig.windowWidth, game.runtimeConfig.windowHeight );
	auto win =
		[[NSWindow alloc] initWithContentRect:r
									styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
											  NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable
									  backing:NSBackingStoreBuffered
										defer:NO];
	auto view = [[PlayView alloc] initWithFrame:r device:game.gpu];
	view->testSeconds = testSeconds;
	view->routeAction = action;
	view->testMovie = testMovie;
	view->game = &game;
	view->controls.emplace( game.inputConfig );
	view->report = Clock::now();
	[[NSNotificationCenter defaultCenter] addObserver:view
											 selector:@selector( willExit: )
												 name:NSApplicationWillTerminateNotification
											   object:nil];
	view.framebufferOnly = NO;
	view.preferredFramesPerSecond = game.runtimeConfig.preferredFps;
	view.colorPixelFormat = Engine::finalFormat;
	view.autoResizeDrawable = NO;
	// The window has a logical point size. Both the drawable and a
	// recording from it use the requested physical pixel dimensions.
	view.drawableSize = CGSizeMake( w, h );
	// A compositor fade can consume the first drawables before the
	// player sees the window. Keep frame zero on the same path as play.
	win.animationBehavior = NSWindowAnimationBehaviorNone;
	win.contentAspectRatio = NSMakeSize( w, h );
	win.releasedWhenClosed = NO;
	win.title = @"Saint Orra    /    Bell Street";
	win.contentView = view;
	win.delegate = view;
	if ( !testSeconds ) {
		view->inputHub = std::make_unique<::engine::input::PlatformInputHub>( game.inputConfig.platformHub );
		view->inputHost = std::make_unique<::engine::input::PlatformInputHost>();
		view->inputHost->attach( *view->inputHub );
		view->lastInputSampleSec = 0.;
		view->lastHapticGuardSerial = 0;
	}
	view.delegate = view;
	if ( testSeconds ) {
		auto center = NSNotificationCenter.defaultCenter;
		for ( NSString* key in
			  @[ NSWindowDidChangeOcclusionStateNotification, NSWindowDidChangeScreenNotification ] )
			[center addObserver:view selector:@selector( reportExposure: ) name:key object:win];
		for ( NSString* key in
			  @[ NSApplicationDidBecomeActiveNotification, NSApplicationDidResignActiveNotification ] )
			[center addObserver:view selector:@selector( reportExposure: ) name:key object:NSApp];
		auto workspace = NSWorkspace.sharedWorkspace.notificationCenter;
		for ( NSString* key in
			  @[ NSWorkspaceScreensDidSleepNotification, NSWorkspaceScreensDidWakeNotification ] )
			[workspace addObserver:view selector:@selector( reportExposure: ) name:key object:nil];
	}
	[win center];
	[win makeFirstResponder:view];
	[win makeKeyAndOrderFront:nil];
	[NSApp activateIgnoringOtherApps:YES];
	if ( testSeconds ) {
		dispatch_after( dispatch_time( DISPATCH_TIME_NOW, ( testSeconds + 5 ) * NSEC_PER_SEC ),
						dispatch_get_main_queue(), ^{
						  if ( !view->finished ) {
							  fprintf( stderr,
									   "Timed test did not finish receiving drawables. Active %d, visible %d, "
									   "exposed %d, paused %d, display %d, completed frame %u\n",
									   int( NSApp.active ), int( win.visible ),
									   int( bool( win.occlusionState & NSWindowOcclusionStateVisible ) ),
									   int( view.paused ), int( win.screen != nil ), view->game->frame );
							  view->game->failed = true;
							  [view stopPlay];
						  }
						} );
	}
	if ( testSeconds || !game.review )
		need( view->sound.Start( game.soundConfig ), "Cannot start live sound" );
	if ( !testSeconds )
		view->remote = ::game::orra::runtime::Remote::open( view );
	[NSApp run];
	[view willExit:nil];
	[[NSNotificationCenter defaultCenter] removeObserver:view];
	if ( view->inputHost )
		view->inputHost->detach();
	view->inputHost.reset();
	view->inputHub.reset();
	view.delegate = nil;
	need( !game.failed && !game.stats->failed.load(), "Windowed test failed" );
}
int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			const auto sessionStart = Clock::now();
			Engine game;
			const auto& runtimeConfig = game.runtimeConfig;
			need( game.frameConfig.simulationHz == ::engine::core::SimulationHz,
				  "FrameStats simulation_hz must match the simulation clock" );
			int w = runtimeConfig.defaultWidth, h = runtimeConfig.defaultHeight, n = 0, site = 0;
			auto action = TestRoute::Action::Walk;
			string path, movie, playTape, writeTape, benchmarkPath, quietLeaseId;
			int benchmarkFrames = 30;
			if ( const char* envLease = std::getenv( "ORRA_QUIET_LEASE_ID" ); envLease && *envLease )
				quietLeaseId = envLease;
			std::optional<JumpRoute> jump;
			std::optional<PlayerRoute> exercise;
			int creature = -1, testSeconds = 0, strideRelease = 0;
			int wrist = 0;
			bool palm = false, nails = false;
			bool yawGiven = false, study = false, detail = false, rainTest = false;
			std::optional<float> boom;
			bool travel = false, walk = false, batch = false, catalogue = false, review = false;
			float angle = 0, ev = 0;
			int diagnostic = 0;
			bool raysGiven = false;
			std::optional<RayMode> wantedRays;
			std::optional<int> firstStill, lastStill, climateSeconds;
			bool traceContacts = false, lightSurvey = false;
			bool fullDistrict = false, profile = false, seamTest = false, choir = false, retrace = false,
				 answerRoute = false, applause = false, parryRoute = false;
			LensMove lens = LensMove::Fixed;
			unsigned msaa = runtimeConfig.defaultMsaaSamples;
			string atlasPath;
			std::optional<bool> bakeOn;
			bool msaaGiven = false;
			bool hold = false, sizeGiven = false, siteGiven = false, inspectGiven = false,
				 replayTestGiven = false;
			for ( int i = 1; i < argc; i++ ) {
				string flag = argv[i];
				auto arg = [&]() {
					need( i + 1 < argc && *argv[i + 1] && strncmp( argv[i + 1], "--", 2 ) != 0,
						  "missing value for " + flag );
					return string( argv[++i] );
				};
				auto integer = [&]() {
					auto token = arg();
					size_t consumed = 0;
					int result = std::stoi( token, &consumed );
					need( consumed == token.size(), "invalid integer for " + flag );
					return result;
				};
				auto real = [&]() {
					auto token = arg();
					size_t consumed = 0;
					float result = std::stof( token, &consumed );
					need( consumed == token.size(), "invalid number for " + flag );
					return result;
				};
				if ( flag == "--write-tape" || flag == "--play-tape" ) {
					need( playTape.empty() && writeTape.empty(), "Choose one tape input or output" );
					auto& tape = flag == "--write-tape" ? writeTape : playTape;
					tape = arg();
					need( fs::path( tape ).extension() == ".ortp", "Specify an .ortp tape" );
				} else if ( flag == "--capture" )
					path = arg();
				else if ( flag == "--movie" )
					movie = arg();
				else if ( flag == "--review" )
					review = true;
				else if ( flag == "--live-test" || flag == "--replay-test" || flag == "--live-rest" ||
						  flag == "--live-returns" ) {
					need( !testSeconds && !exercise, "choose one route test" );
					replayTestGiven = flag == "--replay-test";
					testSeconds = integer();
					need( testSeconds >= 3 && testSeconds <= recording::maxSeconds,
						  "live test length must be 3–120 s" );
					if ( flag == "--live-rest" )
						action = TestRoute::Action::Rest;
					if ( flag == "--live-returns" ) {
						need( testSeconds * recording::fps >= ParryRoute::minimumFrames,
							  "Live returns need at least six seconds" );
						action = TestRoute::Action::Returns;
					}
					review = true;
					travel = travel || action == TestRoute::Action::Walk;
				} else if ( flag == "--wrist" || flag == "--palm" || flag == "--nails" ) {
					palm = flag == "--palm";
					nails = flag == "--nails";
					need( !wrist, "duplicate wrist camera" );
					wrist = integer();
					need( wrist == 1 || wrist == 2, "wrist index must be 1 or 2" );
				} else if ( flag == "--detail" ) {
					need( !detail, "duplicate detail camera" );
					detail = true;
				} else if ( flag == "--study" ) {
					need( !study, "duplicate study camera" );
					study = true;
				} else if ( flag == "--creature" ) {
					creature = integer();
					need( creature >= 0 && creature < Procession::types, "unknown apparition" );
				} else if ( flag == "--bestiary" )
					catalogue = true;
				else if ( flag == "--capture-from" ) {
					need( !firstStill, "Repeated first picture" );
					firstStill = integer();
				} else if ( flag == "--capture-through" ) {
					need( !lastStill, "Repeated last picture" );
					lastStill = integer();
				} else if ( flag == "--frames" ) {
					n = integer();
					need( n > 0 && n <= recording::maxFrames, "invalid frame count" );
				} else if ( flag == "--rays" ) {
					need( !raysGiven, "Repeated ray backend" );
					raysGiven = true;
					wantedRays = ::game::orra::runtime::raySelection( arg() );
					need( wantedRays.has_value(), "Choose auto, off, software or hardware rays" );
				} else if ( flag == "--samples" ) {
					need( !msaaGiven, "Repeated sample count" );
					msaaGiven = true;
					int count = integer();
					need( count == 1 || count == 2 || count == 4 || count == 8, "Choose 1, 2, 4 or 8 samples" );
					msaa = unsigned( count );
				} else if ( flag == "--bake" ) {
					need( atlasPath.empty(), "Repeated bake path" );
					atlasPath = arg();
				} else if ( flag == "--lighting" ) {
					need( !bakeOn.has_value(), "Repeated lighting mode" );
					auto value = arg();
					need( value == "hybrid" || value == "dynamic", "Choose hybrid or dynamic lighting" );
					bakeOn = value == "hybrid";
				} else if ( flag == "--width" ) {
					need( !sizeGiven, "Repeated render width" );
					sizeGiven = true;
					w = integer();
					need( w >= 320 && w <= 8192, "width out of range" );
					h = w * 9 / 16;
				} else if ( flag == "--site" ) {
					siteGiven = true;
					site = integer();
				} else if ( flag == "--traverse" )
					travel = true;
				else if ( flag == "--climate" ) {
					need( !climateSeconds, "Repeated climate phase" );
					climateSeconds = integer();
					need( *climateSeconds >= 0 && *climateSeconds < weather::Sky::daySeconds,
						  "Climate offset must be 0 to 4319 seconds" );
				} else if ( flag == "--rain-test" )
					rainTest = true;
				else if ( flag == "--player-route" || flag == "--live-player" ) {
					need( !exercise && !testSeconds, "Choose one player test" );
					exercise.emplace( arg() );
					if ( flag == "--live-player" ) {
						testSeconds = exercise->plan.seconds;
						action = TestRoute::Action::Player;
						review = true;
					}
				} else if ( flag == "--parry-route" ) {
					need( !parryRoute, "Duplicate parry route" );
					parryRoute = true;
				} else if ( flag == "--assize-test" || flag == "--applause-test" ) {
					need( !answerRoute, "Duplicate reply route" );
					answerRoute = true;
					applause = flag == "--applause-test";
				} else if ( flag == "--choir-test" || flag == "--stair-return" ) {
					need( !choir, "Choose one choir route" );
					choir = true;
					retrace = flag == "--stair-return";
				} else if ( flag == "--stride-test" ) {
					need( !strideRelease, "Choose one stride release tick" );
					strideRelease = integer();
					need( strideRelease >= 120 && strideRelease <= 204,
						  "--stride-test takes release tick 120 through 204" );
				} else if ( flag == "--jump" ) {
					need( !jump, "Choose one jump route" );
					jump.emplace( arg() );
				} else if ( flag == "--walk" )
					walk = travel = true;
				else if ( flag == "--orbit" || flag == "--portrait-arc" ) {
					need( lens == LensMove::Fixed, "Choose one camera move" );
					lens = flag == "--orbit" ? LensMove::Orbit : LensMove::PortraitArc;
				} else if ( flag == "--light-survey" ) {
					need( !lightSurvey, "Repeated --light-survey" );
					lightSurvey = true;
				} else if ( flag == "--contact-trace" ) {
					need( !traceContacts, "Repeated --contact-trace" );
					traceContacts = true;
				} else if ( flag == "--profile" )
					profile = true;
				else if ( flag == "--seam-test" )
					seamTest = true;
				else if ( flag == "--unculled" )
					fullDistrict = true;
				else if ( flag == "--tour" )
					batch = true;
				else if ( flag == "--hold" )
					hold = true;
				else if ( flag == "--inspect" ) {
					inspectGiven = true;
					auto value = arg();
					const auto& modes = ::game::orra::runtime::display::viewNames;
					auto kind = std::find( std::begin( modes ), std::end( modes ), value );
					need( kind != std::end( modes ), "Unknown diagnostic" );
					diagnostic = int( kind - std::begin( modes ) );
				} else if ( flag == "--zoom" ) {
					need( !boom, "Repeated camera distance" );
					boom = real();
					need( *boom >= game.inputConfig.zoomMin && *boom <= game.inputConfig.zoomMax,
						  "Camera distance outside the scroll range" );
				} else if ( flag == "--yaw" ) {
					yawGiven = true;
					angle = real();
				} else if ( flag == "--ev" )
					ev = real();
				else if ( flag == "--benchmark" )
					benchmarkPath = arg();
				else if ( flag == "--benchmark-frames" ) {
					benchmarkFrames = integer();
					need( benchmarkFrames >= 15 && benchmarkFrames <= 600,
						  "--benchmark-frames must be between 15 and 600" );
				} else if ( flag == "--quiet-lease" )
					quietLeaseId = arg();
				else
					throw std::runtime_error( "unknown option " + flag );
			}
			game.samples = msaa;
			game.rayPreference = wantedRays;
			game.baked = bakeOn.value_or( runtimeConfig.bakedLighting );
			need( atlasPath.empty() || game.baked, "A named bake requires hybrid lighting" );
			if ( !atlasPath.empty() ) {
				game.atlas = std::make_shared<const bake::Atlas>( atlasPath );
				fprintf( stderr, "Light atlas %zu bytes, SHA-256 %s\n", game.atlas->bytes(),
						 game.atlas->digest().c_str() );
			}
			// Advance, shade, composite and verify every frame, including all
			// motion history. Only encode the requested range of native RGBs.
			need( !firstStill ||
					  ( !path.empty() && !catalogue && !batch && n && *firstStill >= 0 && *firstStill < n ),
				  "--capture-from needs a native capture, explicit length and in-range start" );
			game.firstStill = firstStill.value_or( 0 );
			need( !lastStill || ( !path.empty() && !catalogue && !batch && !lightSurvey && n &&
								  *lastStill >= game.firstStill && *lastStill < n ),
				  "--capture-through needs an ordered native PNG range inside an explicit take" );
			if ( lastStill )
				game.pastLastStill = *lastStill + 1;
			need( !lightSurvey || ( !path.empty() && !testSeconds && !catalogue && !batch && !profile &&
									movie.empty() && !fs::exists( path + ".survey" ) ),
				  "--light-survey requires a fresh unprofiled single-site PNG export" );
			game.lightSurvey = lightSurvey;
			need( movie.empty() || fs::path( movie ).extension() == ".mp4" ||
					  fs::path( movie ).extension() == ".mov",
				  "Specify .mp4 (H.264) or .mov (ProRes 422 HQ)" );
			need( movie.empty() || !fs::exists( movie ), "Movie destination already exists" );
			need( !testSeconds || path.empty(), "route tests only support movie output" );
			need( !replayTestGiven || !movie.empty(), "--replay-test requires --movie" );
			bool exporting = !testSeconds && ( !path.empty() || !movie.empty() || !benchmarkPath.empty() );
			if ( exercise ) {
				const bool live = action == TestRoute::Action::Player;
				need( ( live ? !n && writeTape.empty() : exporting && ( !n || n == exercise->frames() ) ) &&
						  !parryRoute && !answerRoute && !choir && !travel && !walk && !jump &&
						  !strideRelease && !siteGiven && creature < 0 && !batch && !catalogue && !hold &&
						  !study && !seamTest && playTape.empty() && lens == LensMove::Fixed &&
						  ( !boom || *boom >= .5f ),
					  "Player test owns the start, length and input" );
				if ( !live )
					n = exercise->frames();
				game.exercise = exercise;
			}
			need( writeTape.empty() ||
					  ( ( jump || strideRelease || ( testSeconds && action == TestRoute::Action::Walk ) || parryRoute || exercise ) &&
						!fs::exists( writeTape ) && path.empty() && !movie.empty() ),
				  "A new tape requires a motion or timed walk test and a movie" );
			need( playTape.empty() ||
					  ( exporting && !jump && !strideRelease && !n && !travel && !hold && !siteGiven &&
						creature < 0 && !yawGiven && !batch && !catalogue && !seamTest &&
						lens == LensMove::Fixed && fs::is_regular_file( playTape ) ),
				  "Playback owns the camera, start and frame count and needs an existing tape and offline "
				  "output" );
			need( exporting || !n, "--frames requires an offline output path" );
			need( !seamTest || !sizeGiven, "The pixel-calibrated seam test owns its resolution" );
			// A resting take can use the same travel framing as a stationary export.
			need( !travel || action == TestRoute::Action::Walk || action == TestRoute::Action::Rest,
				  "This route owns its travel and framing" );
			need( !inspectGiven || review || exporting, "--inspect requires --review or an export" );
			need( std::isfinite( angle ) && std::isfinite( ev ) && fabsf( ev ) <= 12.f,
				  "invalid angle or exposure" );
			need( int( batch ) + int( catalogue ) + int( walk ) <= 1, "Choose one scripted route" );
			need( !parryRoute ||
					  ( exporting && !walk && !jump && !strideRelease && !travel && !hold && !batch &&
						!catalogue && !siteGiven && creature < 0 && lens == LensMove::Fixed &&
						playTape.empty() && !seamTest && !choir && !study && !testSeconds && !answerRoute &&
						( !n || n >= ParryRoute::minimumFrames ) ),
				  "Parry route requires a dedicated offline shot of at least 346 frames" );
			if ( parryRoute && !n )
				n = 360;
			need( !answerRoute || ( exporting && !walk && !jump && !strideRelease && !yawGiven && !travel &&
									!hold && !batch && !catalogue && !siteGiven && creature < 0 &&
									lens == LensMove::Fixed && playTape.empty() && !seamTest && !choir &&
									!study && !testSeconds && writeTape.empty() && ( !n || n >= 340 ) ),
				  "Reply test needs a dedicated offline shot of at least 340 frames" );
			if ( answerRoute && !n )
				n = 376;
			const int choirFrames = retrace ? 1440 : 1620;
			need( !choir || ( exporting && !walk && !jump && !strideRelease && !yawGiven && !travel && !hold &&
							  !batch && !catalogue && !siteGiven && creature < 0 && lens == LensMove::Fixed &&
							  playTape.empty() && !seamTest && ( !n || n >= choirFrames ) ),
				  "A dedicated stair shot needs at least 1620 frames for the choir or 1440 for the return" );
			need( !strideRelease || ( !jump && ( !n || n >= 360 ) ),
				  "--stride-test requires a dedicated shot of at least 360 frames" );
			need( !( jump || strideRelease ) ||
					  ( exporting && !travel && lens == LensMove::Fixed && !batch && !catalogue && !siteGiven &&
						creature < 0 && !hold && !seamTest ),
				  "Motion tests require a dedicated offline Bell Street shot" );
			if ( jump )
				need( !n || n >= jump->minimumFrames(),
					  "--jump needs at least " + std::to_string( jump->minimumFrames() ) + " frames" );
			need( !yawGiven || !( batch || catalogue || seamTest ), "Route owns its camera angle" );
			need( !( siteGiven && creature >= 0 ), "Choose one location" );
			need( !( batch || catalogue || testSeconds ) || ( !siteGiven && creature < 0 ),
				  "Scripted route selects its own location" );
			need( !walk || !n || n >= 60, "--walk needs at least 60 frames" );
			need( !siteGiven || ( site >= 0 && ( site <= 6 || site == 8 || site == 9 || site == 100 ||
												 ( site >= 10 && site < 10 + Cast::encounters ) ) ),
				  "Unknown site" );
			need( exporting || ( !batch && !catalogue && !walk ), "Scripted tours need an export path" );
			need( exporting || review || ( !siteGiven && creature < 0 ),
				  "Site selection requires --review or an export" );
			need( path.empty() || !fs::exists( path ) || ( fs::is_directory( path ) && fs::is_empty( path ) ),
				  "Capture directory must be new or empty" );
			need( !fullDistrict || exporting, "--unculled requires an offline output" );
			game.fullDistrict = fullDistrict;
			need( !study || ( exporting &&
							  ( creature >= 0 || ( siteGiven && site == 10 + Cast::bellWidow ) || catalogue ||
								batch ) &&
							  !hold && !travel && !yawGiven && lens == LensMove::Fixed ),
				  "Study needs an apparition, Bell Widow, bestiary or cast tour export" );
			need( !wrist || ( study && creature == 21 && !detail ),
				  "wrist camera needs --creature 21 --study alone" );
			game.wristView = wrist;
			game.palmView = palm;
			game.nailView = nails;
			game.detail = detail;
			need( !game.detail || ( study && creature >= 0 ), "A detail camera needs --study and --creature" );
			game.study = study;
			need( !profile || exporting, "--profile requires an offline output" );
			need( !boom || ( exporting && !answerRoute && !choir && playTape.empty() && !batch && !catalogue &&
							 !study && lens != LensMove::Orbit && !retrace && !testSeconds ),
				  "This route owns its camera distance" );
			game.profile = profile;
			need( !traceContacts || ( exporting && !profile ),
				  "--contact-trace requires an unprofiled export" );
			if ( traceContacts )
				game.contactTrace.emplace();
			need( lens == LensMove::Fixed ||
					  ( exporting && !hold && !travel && !catalogue && !batch && !siteGiven && creature < 0 ),
				  "Camera moves require a dedicated offline shot" );
			need( lens != LensMove::PortraitArc || ( !yawGiven && ( n == 0 || n >= 120 ) ),
				  "--portrait-arc owns yaw and needs at least 120 frames" );
			need( !seamTest || ( !exporting && !testSeconds && !siteGiven && creature < 0 ),
				  "--seam-test is a standalone streaming check" );
			if ( seamTest )
				review = true;
			game.review = review || exporting;
			need( !rainTest || ( game.review && playTape.empty() && writeTape.empty() ),
				  "--rain-test needs a review or export without a command tape" );
			game.rainTest = rainTest;
			need( !climateSeconds || ( game.review && !rainTest && playTape.empty() && writeTape.empty() ),
				  "--climate needs review or export without --rain-test or a command tape" );
			game.city.startWeather( climateSeconds.value_or( 0 ), game.rainTest );
			if ( !game.review )
				game.checkpoint = Checkpoint( Engine::progress, game.storageConfig );
			game.diagnostic = diagnostic;
			game.inspectMaterials = seamTest || ::game::orra::runtime::display::needsInspection( diagnostic );
			need( !hold || ( exporting && !walk && !batch && !catalogue ),
				  "--hold requires a single static export site" );
			Tape::Source source{};
			if ( !playTape.empty() )
				source = Tape::inspect( playTape );
			::engine::telemetry::ScopedProfilerThread mainProfilerThread( *game.profiler, "SaintOrraMain" );
			{
				::engine::telemetry::ProfileScope startup( "Saint Orra scene setup" );
				if ( !exporting && !testSeconds && !seamTest )
					::game::orra::runtime::Remote::prepare( *game.configRegistry );
				Shot inputs(
					*game.configRegistry, @{
						@"width" : @( runtimeConfig.defaultWidth ),
						@"height" : @( runtimeConfig.defaultHeight ),
						@"samples" : @( runtimeConfig.defaultMsaaSamples ),
						@"exposure" : @( runtimeConfig.exposureCompensation ),
						@"preferred_fps" : @( runtimeConfig.preferredFps ),
						@"rays" : runtimeConfig.rayBackend == RayMode::Hardware ? @"hardware"
						: runtimeConfig.rayBackend == RayMode::Off				? @"off"
																				: @"software",
						@"lighting" : runtimeConfig.bakedLighting ? @"hybrid" : @"dynamic",
						@"zoom_min" : @( game.inputConfig.zoomMin ),
						@"zoom_max" : @( game.inputConfig.zoomMax )
					} );
				game.startMark = exercise ? exercise->plan.mark : source.mark;
				game.load( PlayerStart::fixed( game.startMark ) ? -1
						   : choir								? 7
																: site,
						   jump															 ? jump->startX()
						   : ( strideRelease || game.startMark == StartMark::ClearLane ) ? -765.f
																						 : 0.f,
						   inputs );
				game.receipt =
					inputs.record( game.storageConfig, argc, argv, game.gpu.name, exporting || testSeconds,
								   source.sha256, game.atlas ? game.atlas->digest() : "", game.rayBackend() );
				game.assetDigest = inputs.assetDigest();
				game.saveTape = writeTape;
			}
			game.submissions.flush( "Startup" );
			if ( game.profile )
				fprintf( stderr, "Session through startup submissions %.3f ms\n", seconds( sessionStart ) * 1000. );
			if ( seamTest ) {
				// Deliberate relocation, never a gameplay performance result.
				game.resize( 1920, 1080, true );
				game.setPortrait( false );
				uint64_t warmed = 0;
				float worstError = 0;
				for ( int i = 0; i < 21; ++i )
					@autoreleasepool {
						const V3 oldOrigin = game.origin;
						game.rig.position.x = i % 2 ? 1251.f : 1249.f;
						game.stream();
						if ( i == 1 )
							warmed = game.uploadBytes + game.lightBytes;
						if ( i > 1 )
							need( game.uploadBytes + game.lightBytes == warmed,
								  "repeat crossing reuploaded meshes or lamps" );
						diagnosticRender( game );
						if ( i == 0 ) {
							need( game.view.viewport.z == 0 && simd_length( game.view.strandLod.zw ) == 0,
								  "A camera cut introduced motion on a stationary street" );
						} else {
							need( game.view.viewport.z > 0 &&
									  game.view.originDelta.x == game.renderOrigin().x - oldOrigin.x,
								  "lost history or incorrect origin at a streaming boundary" );
							worstError = std::max( worstError, verifyMotion( game ) );
						}
					}
				fprintf( stderr, "Worst street reprojection p95 %.5f px over 20 crossings\n", worstError );
				need( worstError < .15f, "Incorrect street motion at a streaming boundary" );
				fprintf( stderr,
						 "10 round trips, %llu builds, %.3f MiB lighting uploads, worst host stream %.3f ms, "
						 "%.1f MiB Metal\n",
						 game.newParcels, game.lightBytes / 1048576., game.worstStreamMs,
						 game.gpu.currentAllocatedSize / 1048576. );
				verifyActors( game );
				verifyLamps( game );
				return 0;
			}
			if ( travel || jump || strideRelease || exercise || !playTape.empty() )
				game.setPortrait( false );
			if ( jump || strideRelease ) {
				// An ordinary wide orbit, keeping the ground in the shot.
				game.zoom = 1.13f;
				if ( !yawGiven )
					game.yaw = jump ? jump->defaultYaw() : -1.46f;
			}
			if ( parryRoute || game.startMark == StartMark::Applause || action == TestRoute::Action::Returns ) {
				game.creature( 21 );
				game.yaw = -.55f;
				game.pitch = -.082f;
				game.zoom = 1.03f;
			}
			if ( creature >= 0 )
				game.creature( creature );
			game.submissions.flush( "Initial placement" );
			if ( n == 0 ) {
				if ( choir )
					n = choirFrames;
				else if ( lens == LensMove::Orbit )
					n = 720;
				else if ( lens == LensMove::PortraitArc )
					n = 480;
				else if ( catalogue )
					for ( int i = 0; i < Procession::types; ++i )
						n += Procession::reviewFrames( i );
				else if ( batch && study )
					for ( int i = 0; i < Cast::encounters; ++i )
						n += Cast::reviewFrames( i );
				else if ( batch )
					n = 72;
				else if ( jump )
					n = jump->defaultFrames();
				else if ( strideRelease )
					n = 360;
				else
					n = movie.empty() && !walk ? 1 : 240;
			}
			game.yaw += angle;
			if ( boom ) {
				game.zoom = *boom;
				game.portrait = *boom < game.inputConfig.portraitZoomThreshold;
			}
			game.compensation = runtimeConfig.exposureCompensation * exp2f( ev );
			need( std::isfinite( game.compensation ) && game.compensation > 0.f, "Exposure is out of range" );
			fprintf( stderr,
					 "Session registry %zu modules, %zu presets, scene %d x %d, %u samples, exposure %.7g, "
					 "origin snap %.7g cm, simulation %d Hz, display %u Hz\n",
					 game.configRegistry->size(),
					 game.configRegistry->get<::game::orra::runtime::StudioProfiles>().presets.size(), w, h,
					 game.samples, game.compensation, runtimeConfig.renderOriginSnapCm,
					 ::engine::core::SimulationHz, runtimeConfig.preferredFps );
			if ( !benchmarkPath.empty() )
				runBenchmarkRoute( game, benchmarkFrames, w, h, benchmarkPath, siteGiven, site, quietLeaseId );
			else if ( !playTape.empty() ) {
				Take take( game, movie );
				take.finish( game );
				take.restore( playTape, source.sha256 );
				take.exportMovie( w, h, path );
			} else if ( exercise && exporting )
				playerTest( game, w, h, path, movie );
			else if ( jump )
				jumpTest( game, *jump, n, w, h, path, movie );
			else if ( strideRelease )
				strideTest( game, strideRelease, n, w, h, path, movie );
			else if ( parryRoute )
				parryTest( game, n, w, h, path, movie );
			else if ( answerRoute )
				answerTest( game, n, w, h, path, movie, applause );
			else if ( retrace )
				returnTest( game, n, w, h, path, movie );
			else if ( choir )
				choirTest( game, n, w, h, path, movie );
			else if ( replayTestGiven )
				replayTest( game, testSeconds, movie, w, h );
			else if ( !exporting )
				play( game, w, h, testSeconds, action, movie );
			else
				record( game, n, w, h, path, movie, walk, batch, catalogue, hold, lens );
			game.submissions.flush( "Input commissioning" );
		} catch ( const std::exception& e ) {
			fprintf( stderr, "Saint Orra: %s\n", e.what() );
			return 1;
		}
	}
	return 0;
}
