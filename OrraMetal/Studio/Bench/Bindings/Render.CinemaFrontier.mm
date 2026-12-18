// Render: the tools of a film set. A fixture with what is clipped onto it, the haze it shines through, an eye
// under a key light, and a stage of LED walls.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/HeroLookDevOptics.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp"

using namespace engine::render::lighting::cinema_frontier;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

[[nodiscard]] float radians( float degrees ) { return degrees * float( M_PI ) / 180.f; }

// --- A shaped fixture ---------------------------------------------------------------------------------

struct Fixture {
	CinemaFixtureSpectrum spectrum = kFixtureSpectrumTungsten3200K;
	float peakCandela = 4000.f, emitterRadiusCm = 25.f;
	// The angles of the lens and the grid, and the cut of the scrim, are the config's.
	bool fresnelLens = true, eggCrateGrid = false;
	CinemaScrimMode scrim = kScrimHalfDouble;
	float scrimAxisDeg = 0.f;
	CinemaCookieMode cookie = kCookieBranchalorisCanopy;
	float cookieScale = 2.6f, cookieContrast = .92f, timeSec = 0.f;
};

// A wall the fixture is pointed at, and the place on it where the light is read, by its angle off the axis.
struct Wall {
	float distanceCm = 250.f, offAxisDeg = 0.f, azimuthDeg = 0.f;
	float exposure = .012f;
};

struct Beam {
	simd_float3 totalRgb{};
	// What the lens and the grid, the scrim and the cookie each let through there.
	float fresnelEggCrate = 0.f, scrimFactor = 0.f, cookieFactor = 0.f;
	Picture wall;
};

[[nodiscard]] ShapedCinemaFixture fixtureOf( const CinematicLightShapingConfig& config, const Fixture& in, simd_float3 at,
											 simd_float3 forward ) {
	ShapedCinemaFixture out = makeShapedCinemaFixture( at, forward, in.peakCandela, in.spectrum, 0.f, in.emitterRadiusCm,
													   ~uint64_t( 0 ), &config );
	if ( in.fresnelLens )
		fixtureAttachFresnelLens( out, config );
	if ( in.eggCrateGrid )
		fixtureAttachEggCrateGrid( out, config );
	if ( in.scrim != kScrimNone )
		fixtureAttachScrim( out, in.scrim, config, in.scrimAxisDeg );
	if ( in.cookie != kCookieNone )
		fixtureAttachBranchalorisCookie( out, in.cookie, in.cookieScale, 1.2f, in.cookieContrast );
	return out;
}

[[nodiscard]] CinematicLightShapingEngine shapingEngine( Gpu& gpu, const CinematicLightShapingConfig& config ) {
	CinematicLightShapingEngine made;
	std::string problem;
	if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.metal" ),
						   config, &problem ) )
		throw std::runtime_error( problem );
	return made;
}

// The fixture hung over a floor with mist on it, from the side, as in the engine's own test.
struct Haze {
	float lampHeightCm = 420.f, mistDensityPerM = .14f, mistFalloffCm = 95.f;
	float timeSec = .5f;
	bool singleScatterOnly = false;
	float exposure = .06f;
};

struct Shaft {
	// Along the ray through the middle of the picture.
	simd_float3 inScatterRgb{};
	float transmittance = 0.f, singleScatterLum = 0.f, multiScatterGainLum = 0.f, mistOpticalDepth = 0.f;
	Picture view;
};

struct Scatter {
	float scatterAngleDeg = 20.f;
};
struct Phase {
	// Of both lobes together, and of the one that throws light on, each per steradian.
	float dualLobe = 0.f, cornetteShanksForward = 0.f, henyeyGreensteinBack = 0.f;
};

// --- An eye -------------------------------------------------------------------------------------------

struct Key {
	float keyAngleDeg = 55.f, keyAzimuthDeg = 0.f, keyIntensity = 4.f;
	// A softbox seen only as its reflection in the cornea.
	float cardAngleDeg = 34.f, cardAzimuthDeg = 125.f, cardRadiance = 24.f;
	float pupilRadiusMm = 1.8f, ambientEnvFloor = .02f;
	bool flatLambertian = false;
};

// Where on the iris the light is read: across from the key when it is less than nothing.
struct Probe {
	float irisXMm = -3.6f, irisYMm = 0.f;
};

struct Eye {
	float causticConcentration = 0.f, irisLuminance = 0.f, limbalRing01 = 0.f;
	simd_float3 irisRgb{};
	uint64_t vramBytes = 0;
	Picture eye;
};

// --- A stage of LED walls ------------------------------------------------------------------------------

struct Stage {
	LedGafferCardType card = kLedCardHdrLightCard;
	float cardAzimuthDeg = 10.f, cardElevationDeg = 33.f;
	float cardHalfWidthDeg = 18.f, cardHalfHeightDeg = 14.f;
	float cardBrightness = 60.f, cardKelvin = 5600.f;
	float exposure = .25f;
};

// Somebody in the middle of the stage, who faces along x, and the camera that films them.
struct Performer {
	float facingDeg = 0.f, faceHeightCm = 150.f, roughness = .6f;
	float cameraFovDeg = 46.f;
};

struct Volume {
	simd_float3 faceDiffuseRgb{}, faceSpecularRgb{};
	// What the camera sees at the middle of the wall.
	float innerFrustum01 = 0.f, moireFactor = 0.f;
	uint64_t vramBytes = 0;
	// The walls unrolled, and the ceiling over them, and what the camera films of them.
	Picture dome, camera;
};

const orra::bench::Bound cinema{ []( orra::bench::Bindings& bind ) {
	const char* const shaping = "OrraMetal/Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp";

	bind.at( shaping, "Fixture beam through Fresnel, grid, scrim and cookie" )
		.config<CinematicLightShapingConfig>()
		.input<Fixture>()
		.input<Wall>()
		.limit( "peakCandela", 0., 100000. )
		.limit( "offAxisDeg", -80., 80. )
		.limit( "azimuthDeg", -180., 180. )
		.limit( "scrimAxisDeg", -180., 180. )
		.limit( "distanceCm", 50., 2000. )
		.limit( "cookieScale", .2, 10. )
		.limit( "cookieContrast", .05, .96 )
		.limit( "exposure", 0., 1. )
		.make( []( Gpu& gpu, const CinematicLightShapingConfig& config ) { return shapingEngine( gpu, config ); } )
		.answer( []( Gpu& gpu, CinematicLightShapingEngine engine, const CinematicLightShapingConfig& config, const Fixture& in,
					 const Wall& wall ) {
			const simd_float3 at{ 0.f, 0.f, 200.f };
			const ShapedCinemaFixture fixture = fixtureOf( config, in, at, simd_float3{ 1.f, 0.f, 0.f } );
			engine.uploadFixtures( std::span( &fixture, 1 ) );
			static constexpr uint32_t wide = 96, high = 72;
			std::vector<ShapedSurfaceQuery> queries( wide * high + 1 );
			for ( uint32_t i = 0; i < queries.size(); ++i ) {
				// The picture is as wide as it is far away and a half more.
				float across = 1.5f * wall.distanceCm * ( ( float( i % wide ) + .5f ) / float( wide ) - .5f );
				float up = 1.5f * wall.distanceCm * ( .5f - ( float( i / wide ) + .5f ) / float( high ) ) * float( high ) / float( wide );
				if ( i == wide * high ) {
					const float off = wall.distanceCm * std::tan( radians( wall.offAxisDeg ) );
					across = off * std::sin( radians( wall.azimuthDeg ) );
					up = off * std::cos( radians( wall.azimuthDeg ) );
				}
				ShapedSurfaceQuery& query = queries[i];
				query.posRough = simd_make_float4( at + simd_make_float3( wall.distanceCm, -across, up ), .55f );
				query.normalMetal = simd_make_float4( -1.f, 0.f, 0.f, 0.f );
				query.viewDirF0 = simd_make_float4( -1.f, 0.f, 0.f, .04f );
				query.albedoPad = simd_make_float4( .85f, .85f, .85f, 0.f );
				query.channelMaskFlags = simd_make_uint4( ~0u, ~0u, 0u, 0u );
			}
			VolumetricCinemaHazeState state = VolumetricCinemaHazeState::fromConfig( config );
			state.timeSec = in.timeSec;
			uint32_t count = 0;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { count = engine.encodeEvaluateSurfaceBatch( commands, state, queries ); } );
			const std::span<const ShapedSurfaceResult> results = engine.surfaceResults( count );
			const ShapedSurfaceResult& probe = results[wide * high];
			Beam out{ probe.totalRgb.xyz, probe.diffuseRgb.w, probe.specularRgb.w, probe.totalRgb.w, {} };
			out.wall.width = wide;
			out.wall.height = high;
			for ( uint32_t i = 0; i < wide * high; ++i )
				out.wall.pixels.push_back( simd_make_float4( results[i].totalRgb.xyz * wall.exposure, 1.f ) );
			return out;
		} )
		.sweep( "offAxisDeg", -40., 40. );

	bind.at( shaping, "Light shaft in Mie haze and ground mist", "Haze" )
		.config<CinematicLightShapingConfig>()
		.input<Haze>()
		.limit( "lampHeightCm", 100., 1000. )
		.limit( "mistDensityPerM", 0., 1. )
		.limit( "mistFalloffCm", 1., 500. )
		.limit( "exposure", 0., 10. )
		.limit( "config.base_haze_density_per_m", 0., .3 )
		.make( []( Gpu& gpu, const CinematicLightShapingConfig& config ) { return shapingEngine( gpu, config ); } )
		.answer( []( Gpu& gpu, CinematicLightShapingEngine engine, const CinematicLightShapingConfig& config, const Haze& in ) {
			ShapedCinemaFixture lamp = makeShapedCinemaFixture( simd_float3{ 600.f, 0.f, in.lampHeightCm }, simd_float3{ 0.f, 0.f, -1.f }, 8500.f,
																kFixtureSpectrumSodiumVapor2100K, 4500.f, 18.f, ~uint64_t( 0 ), &config );
			fixtureAttachFresnelLens( lamp, config );
			const GroundMistBank mist = makeGroundMistBank( simd_float3{ 600.f, 0.f, 0.f }, 900.f, 0.f, in.mistFalloffCm, in.mistDensityPerM );
			engine.uploadFixtures( std::span( &lamp, 1 ) );
			engine.uploadMistBanks( std::span( &mist, 1 ) );
			VolumetricCinemaHazeState state = VolumetricCinemaHazeState::fromConfig( config );
			state.timeSec = in.timeSec;
			// A camera at eye height that takes in the lamp and the floor under it.
			static constexpr uint32_t wide = 96, high = 64;
			const simd_float3 eye{ 0.f, 0.f, 210.f };
			std::vector<HazeRayQuery> rays( wide * high + 1 );
			for ( uint32_t i = 0; i < rays.size(); ++i ) {
				const bool middle = i == wide * high;
				const float across = middle ? 0.f : 1.05f * ( ( float( i % wide ) + .5f ) / float( wide ) - .5f );
				const float up = middle ? 0.f : 1.05f * ( .5f - ( float( i / wide ) + .5f ) / float( high ) ) * float( high ) / float( wide );
				const simd_float3 way = simd_normalize( simd_make_float3( 1.f, -across, up ) );
				// As far as the floor, or twelve metres.
				const float far = way.z < -.01f ? std::min( 1200.f, eye.z / -way.z ) : 1200.f;
				rays[i].rayOriginTMax = simd_make_float4( eye, far );
				rays[i].rayDirStepScale = simd_make_float4( way, 0.f );
				rays[i].flagsMask = simd_make_uint4( in.singleScatterOnly ? uint32_t( kHazeFlagSingleScatterOnly ) : 0u, ~0u, ~0u, 0u );
			}
			uint32_t count = 0;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { count = engine.encodeEvaluateHazeRays( commands, state, rays ); } );
			const std::span<const HazeRayResult> results = engine.hazeRayResults( count );
			const HazeRayResult& probe = results[wide * high];
			Shaft out{ probe.inScatterTrans.xyz, probe.inScatterTrans.w, probe.diagnostics.x, probe.diagnostics.y, probe.diagnostics.z, {} };
			out.view.width = wide;
			out.view.height = high;
			for ( uint32_t i = 0; i < wide * high; ++i )
				out.view.pixels.push_back( simd_make_float4( results[i].inScatterTrans.xyz * in.exposure, 1.f ) );
			return out;
		} )
		.sweep( "config.base_haze_density_per_m", 0., .2 );

	bind.at( shaping, "Dual-lobe Mie phase function by scattering angle", "Mie phase" )
		.config<CinematicLightShapingConfig>()
		.input<Scatter>()
		.limit( "scatterAngleDeg", 0., 180. )
		.answer( []( const Scatter& in, const CinematicLightShapingConfig& config ) {
			const float cosTheta = std::cos( radians( in.scatterAngleDeg ) );
			return Phase{ shapingDualLobeMiePhase( cosTheta, config.mieGForward, config.mieGBack, config.mieBackLobeWeight ),
						  shapingCornetteShanksPhase( cosTheta, config.mieGForward ), shapingHgPhase( cosTheta, config.mieGBack ) };
		} )
		.sweep( "scatterAngleDeg", 0., 180. );

	bind.at( "OrraMetal/Engine/Render/Lighting/CinemaFrontier/HeroLookDevOptics.hpp", "Corneal caustic on the iris and catchlights" )
		.config<HeroLookDevOpticsConfig>()
		.input<Key>()
		.input<Probe>()
		.limit( "keyAngleDeg", 0., 89. )
		.limit( "keyAzimuthDeg", -180., 180. )
		.limit( "cardAngleDeg", 0., 89. )
		.limit( "cardAzimuthDeg", -180., 180. )
		.limit( "pupilRadiusMm", .5, 4.5 )
		.limit( "irisXMm", -5.9, 5.9 )
		.limit( "irisYMm", -5.9, 5.9 )
		.make( []( Gpu& gpu, const HeroLookDevOpticsConfig& config ) {
			HeroLookDevOpticsEngine made;
			std::string problem;
			if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Lighting/CinemaFrontier/HeroLookDevOptics.metal" ),
								   config, &problem ) )
				throw std::runtime_error( problem );
			return made;
		} )
		.answer( []( Gpu& gpu, HeroLookDevOpticsEngine engine, const HeroLookDevOpticsConfig& config, const Key& in, const Probe& probe ) {
			const auto toward = []( float angleDeg, float azimuthDeg ) {
				const float out = std::sin( radians( angleDeg ) );
				return simd_make_float3( out * std::cos( radians( azimuthDeg ) ), out * std::sin( radians( azimuthDeg ) ),
										 std::cos( radians( angleDeg ) ) );
			};
			const std::array<EyeLightGpu, 2> lights{
				makeEyeKeyLight( toward( in.keyAngleDeg, in.keyAzimuthDeg ), simd_float3{ 1.f, .96f, .9f }, in.keyIntensity, false, 0.f ),
				makeEyeCatchlightCard( toward( in.cardAngleDeg, in.cardAzimuthDeg ), 14.f, 10.f, simd_float3{ 1.f, .98f, .94f }, in.cardRadiance ) };
			engine.uploadEyeLights( lights );
			static constexpr uint32_t side = 112;
			const uint32_t flags = in.flatLambertian ? kEyeQueryFlagFlatLambertian : kEyeQueryFlagNone;
			const simd_float3 outer{ .14f, .28f, .34f }, inner{ .36f, .3f, .16f }, ahead{ 0.f, 0.f, 1.f };
			std::vector<HeroEyeQuery> queries( side * side + 1 );
			const auto placeOf = [&]( uint32_t i ) {
				const float span = 2.f * .97f * config.eyeballRadiusMm;
				return simd_make_float2( ( ( float( i % side ) + .5f ) / float( side ) - .5f ) * span,
										 ( .5f - ( float( i / side ) + .5f ) / float( side ) ) * span );
			};
			for ( uint32_t i = 0; i < side * side; ++i ) {
				const simd_float2 at = placeOf( i );
				queries[i] = makeHeroEyeQuery( at.x, at.y, ahead, outer, inner, kEyeChannelAll, flags, in.pupilRadiusMm );
			}
			queries[side * side] = makeHeroEyeQuery( probe.irisXMm, probe.irisYMm, ahead, outer, inner, kEyeChannelAll,
													 flags | kEyeQueryFlagDirectIrisProbe, in.pupilRadiusMm );
			// Without the fibres, so that what is read is the light and not the pattern.
			queries[side * side].irisInnerRgb.w = 0.f;
			uint32_t count = 0;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { count = engine.encodeEvaluateEyeBatch( commands, queries, in.ambientEnvFloor ); } );
			const std::span<const HeroEyeResult> results = engine.eyeResults( count );
			const HeroEyeResult& read = results[side * side];
			Eye out{ read.irisCausticRgb.w, hloLuminance( read.irisCausticRgb.xyz ), read.scleraSssRgb.w, read.irisCausticRgb.xyz,
					 engine.vramBytes(), {} };
			out.eye.width = out.eye.height = side;
			for ( uint32_t i = 0; i < side * side; ++i ) {
				// Nothing is asked of the engine beyond the edge of the eyeball.
				const bool within = simd_length( placeOf( i ) ) < config.eyeballRadiusMm * .97f;
				out.eye.pixels.push_back( within ? simd_make_float4( results[i].totalRgb.xyz, 1.f ) : simd_make_float4( 0.f, 0.f, 0.f, 1.f ) );
			}
			return out;
		} )
		.sweep( "keyAngleDeg", 0., 80. );

	bind.at( "OrraMetal/Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp", "LED volume lighting with gaffer cards and moiré" )
		.config<StageCraftLedVolumeConfig>()
		.input<Stage>()
		.input<Performer>()
		.limit( "cardAzimuthDeg", -180., 180. )
		.limit( "cardElevationDeg", -20., 90. )
		.limit( "cardHalfWidthDeg", 1., 80. )
		.limit( "cardHalfHeightDeg", 1., 80. )
		.limit( "cardBrightness", 0., 1000. )
		.limit( "cardKelvin", 1800., 15000. )
		.limit( "facingDeg", -180., 180. )
		.limit( "faceHeightCm", 10., 500. )
		.limit( "cameraFovDeg", 10., 160. )
		.limit( "exposure", 0., 10. )
		.make( []( Gpu& gpu, const StageCraftLedVolumeConfig& config ) {
			StageCraftLedVolumeEngine made;
			std::string problem;
			if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.metal" ),
								   config, &problem ) )
				throw std::runtime_error( problem );
			return made;
		} )
		.answer( []( Gpu& gpu, StageCraftLedVolumeEngine engine, const StageCraftLedVolumeConfig& config, const Stage& in,
					 const Performer& performer ) {
			const float elevation = radians( in.cardElevationDeg ), azimuth = radians( in.cardAzimuthDeg );
			const simd_float3 toward{ std::cos( elevation ) * std::cos( azimuth ), std::cos( elevation ) * std::sin( azimuth ),
									  std::sin( elevation ) };
			const LedGafferCard card = [&] {
				switch ( in.card ) {
					case kLedCardDuvetyneBlackFlag:
						return makeDuvetyneBlackFlag( toward, in.cardHalfWidthDeg, in.cardHalfHeightDeg );
					case kLedCardUnbleachedMuslinBounce:
						return makeUnbleachedMuslinBounce( toward, in.cardHalfWidthDeg, in.cardHalfHeightDeg, in.cardBrightness, in.cardKelvin );
					case kLedCardSilkDiffusionScrim:
						return makeSilkDiffusionScrim( toward, in.cardHalfWidthDeg, in.cardHalfHeightDeg, kLedSilkFullGrid );
					default:
						return makeHdrLightCard( toward, in.cardHalfWidthDeg, in.cardHalfHeightDeg, in.cardBrightness, in.cardKelvin );
				}
			}();
			engine.uploadGafferCards( std::span( &card, 1 ) );
			StageCraftState state = StageCraftState::fromConfig( config );
			state.cameraHorizontalFovDeg = performer.cameraFovDeg;

			StageSurfaceQuery face{};
			const float facing = radians( performer.facingDeg );
			face.posRough = simd_make_float4( 0.f, 0.f, performer.faceHeightCm, performer.roughness );
			face.normalMetal = simd_make_float4( std::cos( facing ), std::sin( facing ), 0.f, 0.f );
			face.viewDirF0 = simd_make_float4( std::cos( facing ), std::sin( facing ), 0.f, .04f );
			face.albedoSampleSeed = simd_make_float4( .85f, .85f, .85f, .25f );
			face.channelMaskFlags = simd_make_uint4( ~0u, ~0u, kStageEvalNone, 0u );

			// Fewer rays than the config has room for: when the engine makes more room it lets go of the results of the
			// faces, which are in the same command buffer.
			static constexpr uint32_t wide = 80, high = 45;
			std::vector<StageCameraRayQuery> rays( wide * high + 1 );
			const float tanX = std::tan( radians( .5f * performer.cameraFovDeg ) );
			for ( uint32_t i = 0; i < rays.size(); ++i ) {
				const bool middle = i == wide * high;
				const float across = middle ? 0.f : 2.f * ( float( i % wide ) + .5f ) / float( wide ) - 1.f;
				const float up = middle ? 0.f : 1.f - 2.f * ( float( i / wide ) + .5f ) / float( high );
				// Half as wide again as the lens, so that the edge of its plate is in the picture.
				const simd_float3 way = simd_normalize( simd_make_float3( 1.f, -1.5f * across * tanX, 1.5f * up * tanX / state.cameraAspect ) );
				rays[i].rayOriginPxPitch = simd_make_float4( state.cameraPosCm, 2.f * 1.5f * tanX * 1000.f / float( wide ) );
				rays[i].rayDirFocal = simd_make_float4( way, 0.f );
				rays[i].flagsMeta = simd_make_uint4( 0u, 0u, 0u, 0u );
			}
			uint32_t faces = 0, seen = 0;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				faces = engine.encodeUpdateDomeAndEvaluateBatch( commands, state, std::span( &face, 1 ) );
				seen = engine.encodeEvaluateCameraRays( commands, state, rays );
			} );
			Volume out;
			out.vramBytes = engine.vramBytes();
			if ( const auto results = engine.shadeResults( faces ); !results.empty() ) {
				out.faceDiffuseRgb = results[0].diffuseRgb.xyz;
				out.faceSpecularRgb = results[0].specularRgb.xyz;
			}
			const std::span<const StageCameraRayResult> results = engine.cameraRayResults( seen );
			out.innerFrustum01 = results[wide * high].innerOuterDiag.x;
			out.moireFactor = results[wide * high].innerOuterDiag.y;
			out.camera.width = wide;
			out.camera.height = high;
			for ( uint32_t i = 0; i < wide * high; ++i )
				out.camera.pixels.push_back( simd_make_float4( results[i].visibleRgb.xyz * in.exposure, 1.f ) );
			out.dome = gpu.picture( engine.domeRadianceTexture(), in.exposure );
			return out;
		} )
		.sweep( "cardAzimuthDeg", -180., 180. );
} };

} // namespace
