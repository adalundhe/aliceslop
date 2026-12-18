// Render: pictures that are not meant to look like an eye's: drawn in ink, seen by a machine, or through a portal.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Modes/Stylized2DPortalXrSensor.hpp"

using namespace engine::render::modes;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

inline constexpr uint32_t wide = 160, high = 100;

// A warm body and a ball of polished steel on a floor, with a wall behind. Metres.
struct Hit {
	enum { Wall, Floor, Body, Steel } what = Wall;
	float distanceM = 0.f, through01 = 0.f;
	simd_float3 normal{}, way{};
};

[[nodiscard]] Hit look( uint32_t x, uint32_t y ) {
	static constexpr simd_float3 eye{ 0.f, 0.f, 1.6f };
	Hit out;
	out.way = simd_normalize( simd_make_float3( 1.1f * ( 2.f * ( float( x ) + .5f ) / float( wide ) - 1.f ), 1.f,
												.69f * ( 1.f - 2.f * ( float( y ) + .5f ) / float( high ) ) - .12f ) );
	out.distanceM = 14.f / out.way.y;
	out.normal = simd_make_float3( 0.f, -1.f, 0.f );
	if ( out.way.z < 0.f && -eye.z / out.way.z < out.distanceM ) {
		out.what = Hit::Floor;
		out.distanceM = -eye.z / out.way.z;
		out.normal = simd_make_float3( 0.f, 0.f, 1.f );
	}
	const auto ball = [&]( simd_float3 middle, float radius, decltype( out.what ) what ) {
		const simd_float3 from = eye - middle;
		const float b = simd_dot( from, out.way ), c = simd_dot( from, from ) - radius * radius, under = b * b - c;
		if ( under <= 0.f || -b - std::sqrt( under ) > out.distanceM )
			return;
		out.what = what;
		out.distanceM = -b - std::sqrt( under );
		out.through01 = std::sqrt( under ) / radius;
		out.normal = ( eye + out.way * out.distanceM - middle ) / radius;
	};
	ball( simd_float3{ -1.5f, 6.f, 1.3f }, 1.3f, Hit::Body );
	ball( simd_float3{ 1.9f, 7.5f, 1.2f }, 1.2f, Hit::Steel );
	return out;
}

// Where the body is in the picture, a little to the light's side of its middle.
inline constexpr uint32_t bodyAt = 46 * wide + 45;

[[nodiscard]] Stylized2DPortalXrSensorConfig sized( Stylized2DPortalXrSensorConfig config ) {
	config.renderWidth = wide;
	config.renderHeight = high;
	return config;
}

[[nodiscard]] Stylized2DPortalXrSensorGpuEngine engineOf( Gpu& gpu, const Stylized2DPortalXrSensorConfig& config, RenderModeBit mode ) {
	Stylized2DPortalXrSensorGpuEngine made;
	std::string problem;
	if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Modes/Stylized2DPortalXrSensor.metal" ), sized( config ), mode,
						   &problem ) )
		throw std::runtime_error( problem );
	return made;
}

[[nodiscard]] Picture pictureOf( const Stylized2DPortalXrSensorGpuEngine& engine, float exposure ) {
	Picture out;
	out.width = wide;
	out.height = high;
	for ( const simd_float4 pixel : engine.outputPixels() )
		out.pixels.push_back( simd_make_float4( pixel.xyz * exposure, 1.f ) );
	return out;
}

struct Sensor {
	SensorModeKind sensor = kSensorModeThermalLwir;
	ThermalPalette palette = kThermalPaletteIronbow;
	NvgPhosphorKind phosphor = kNvgPhosphorP43Green;
	float bodyTempK = 310.f, ambientTempK = 288.f, steelEmissivity = .25f;
	// How far the ping has gone, and where the laser points.
	float pingRadiusM = 5.f, sweepAzimuthDeg = -12.f;
	float starlight = .04f;
	uint32_t frameIndex = 0;
};

struct Imaged {
	// At the middle of the body: what the sensor measured, in the unit of its kind, and the colour it is shown in.
	float bodySignal = 0.f;
	simd_float3 bodyRgb{};
	uint64_t gpuAllocatedBytes = 0;
	Picture image;
};

enum class Style { CelInk, CrossHatch, Halftone, Kuwahara };

struct Drawing {
	Style style = Style::CelInk;
	NprOutlineOperator outline = kNprOutlineSobel;
	float lightAzimuthDeg = -50.f, lightElevationDeg = 40.f;
	bool rimLight = true;
};

struct Drawn {
	simd_float3 bodyRgb{};
	uint64_t gpuAllocatedBytes = 0;
	Picture drawing;
};

struct Eyes {
	// Straight ahead, or off to the right.
	float distanceM = 1.f, sidewaysM = 0.f;
};
struct Stereo {
	// Where each eye sees it, from -1 at the left edge to 1 at the right.
	simd_float3 leftNdc{}, rightNdc{};
};

struct Passage {
	simd_float3 walkerM{ .4f, -1.5f, 1.f };
	float headingDeg = 90.f;
	// The way out: where it stands and which way it faces.
	simd_float3 exitPortalM{ 6.f, 2.f, 1.f };
	float exitYawDeg = 0.f;
};
struct Arrived {
	simd_float3 exitPositionM{}, exitDirection{};
};

[[nodiscard]] simd_float3 level( float degrees ) {
	const float radians = degrees * float( M_PI ) / 180.f;
	return simd_make_float3( std::cos( radians ), std::sin( radians ), 0.f );
}

const orra::bench::Bound modes{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/Render/Modes/Stylized2DPortalXrSensor.hpp";

	bind.at( header, "Thermal, night-vision, sonar, lidar and X-ray imaging" )
		.config<Stylized2DPortalXrSensorConfig>()
		.input<Sensor>()
		.limit( "bodyTempK", 250., 1200. )
		.limit( "ambientTempK", 230., 330. )
		.limit( "steelEmissivity", 0., 1. )
		.limit( "pingRadiusM", 0., 30. )
		.limit( "sweepAzimuthDeg", -60., 60. )
		.limit( "starlight", 0., 10. )
		.make( []( Gpu& gpu, const Stylized2DPortalXrSensorConfig& config ) { return engineOf( gpu, config, kRenderModeMultiSensor ); } )
		.answer( []( Gpu& gpu, Stylized2DPortalXrSensorGpuEngine engine, const Stylized2DPortalXrSensorConfig& config, const Sensor& in ) {
			std::vector<SensorPixelInputGpu> pixels( wide * high );
			for ( uint32_t i = 0; i < pixels.size(); ++i ) {
				const Hit hit = look( i % wide, i / wide );
				SensorPixelInputGpu& pixel = pixels[i];
				const bool body = hit.what == Hit::Body, steel = hit.what == Hit::Steel;
				pixel.thermal.temperatureK = body ? in.bodyTempK : steel ? in.bodyTempK : in.ambientTempK;
				pixel.emissivity = body ? .98f : steel ? in.steelEmissivity : .93f;
				pixel.distanceM = hit.distanceM;
				pixel.normalDotView = std::abs( simd_dot( hit.normal, hit.way ) );
				pixel.visibleLum = in.starlight * ( steel ? 1.6f : body ? .7f : .4f ) * ( .2f + .8f * std::max( hit.normal.z, 0.f ) );
				pixel.surfaceReflectivity = steel ? .95f : body ? .4f : .6f;
				pixel.azimuthRad = std::atan2( hit.way.x, hit.way.y );
				pixel.elevationRad = std::asin( hit.way.z );
				// Flesh and steel of the engine's own test, ten and one centimetres through the middle.
				pixel.xrayMuCm2PerG = steel ? .6f : .2f;
				pixel.xrayDensityGPerCm3 = steel ? 7.8f : body ? 1.f : .0012f;
				pixel.xrayThicknessCm = steel ? hit.through01 : 10.f * ( body ? hit.through01 : 1.f );
			}
			engine.uploadSensorInputs( pixels );
			SensorModeParamsGpu params = makeDefaultSensorParams( sized( config ), in.sensor,
																  in.sensor == kSensorModeNvgGen3 ? uint32_t( in.phosphor ) : uint32_t( in.palette ),
																  in.frameIndex );
			params.thermalRange.z = in.ambientTempK;
			params.sonarParams.x = in.pingRadiusM;
			params.lidarParams.x = in.sweepAzimuthDeg * float( M_PI ) / 180.f;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { (void)engine.encodeMultiSensorPass( commands, params ); } );
			const simd_float4 read = engine.outputPixels()[bodyAt];
			return Imaged{ read.w, read.xyz, engine.gpuAllocatedBytes(), pictureOf( engine, 1.f ) };
		} )
		.sweep( "bodyTempK", 270., 345. );

	bind.at( header, "Cel, ink, hatching, halftone and Kuwahara shading", "Stylized" )
		.config<Stylized2DPortalXrSensorConfig>()
		.input<Drawing>()
		.limit( "lightAzimuthDeg", -180., 180. )
		.limit( "lightElevationDeg", -20., 90. )
		.make( []( Gpu& gpu, const Stylized2DPortalXrSensorConfig& config ) {
			Stylized2DPortalXrSensorGpuEngine made = engineOf( gpu, config, kRenderModeNpr );
			std::vector<NprScenePixelGpu> pixels( wide * high );
			for ( uint32_t i = 0; i < pixels.size(); ++i ) {
				const Hit hit = look( i % wide, i / wide );
				const simd_float3 albedo = hit.what == Hit::Body	? simd_make_float3( .85f, .35f, .25f )
										   : hit.what == Hit::Steel ? simd_make_float3( .35f, .5f, .8f )
										   : hit.what == Hit::Floor ? simd_make_float3( .55f, .5f, .42f )
																	: simd_make_float3( .7f, .72f, .68f );
				pixels[i].albedoAndHairMask = simd_make_float4( albedo, 0.f );
				pixels[i].normalAndDepth = simd_make_float4( hit.normal, hit.distanceM );
				pixels[i].tangentAndRough = simd_make_float4( 1.f, 0.f, 0.f, .4f );
				// Less than -1 has the engine work out how the light falls.
				pixels[i].viewDirAndNdotL = simd_make_float4( -hit.way, -2.f );
			}
			made.uploadNprInputs( pixels );
			return made;
		} )
		.answer( []( Gpu& gpu, const Stylized2DPortalXrSensorGpuEngine& engine, const Stylized2DPortalXrSensorConfig& config, const Drawing& in ) {
			uint32_t features = kNprFeatCelToon | kNprFeatInkOutline;
			if ( in.style == Style::CrossHatch )
				features = kNprFeatCrossHatch | kNprFeatInkOutline;
			else if ( in.style == Style::Halftone )
				features = kNprFeatHalftone | kNprFeatInkOutline;
			else if ( in.style == Style::Kuwahara )
				features = kNprFeatKuwahara;
			if ( in.rimLight )
				features |= kNprFeatRimLight;
			const float up = in.lightElevationDeg * float( M_PI ) / 180.f;
			const simd_float3 light = simd_make_float3( std::cos( up ) * level( in.lightAzimuthDeg - 90.f ).xy, std::sin( up ) );
			const NprParamsGpu params = makeDefaultNprParams( sized( config ), features, in.outline, light );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { (void)engine.encodeNprPass( commands, params ); } );
			return Drawn{ engine.outputPixels()[bodyAt].xyz, engine.gpuAllocatedBytes(), pictureOf( engine, 1.f ) };
		} )
		.sweep( "lightAzimuthDeg", -120., 120. );

	bind.at( header, "Stereo eye parallax against vergence distance", "XR eyes" )
		.config<Stylized2DPortalXrSensorConfig>()
		.input<Eyes>()
		.limit( "distanceM", .1, 100. )
		.limit( "sidewaysM", -5., 5. )
		.answer( []( const Eyes& in, const Stylized2DPortalXrSensorConfig& config ) {
			XrEyeViewGpu left{}, right{};
			const simd_float4 tangents{ -1.f, 1.f, -1.f, 1.f };
			const simd_float2 ahead{ .5f, .5f };
			buildStereoXrEyeViews( simd_float3{ 0.f, 0.f, 1.6f }, simd_float3{ 1.f, 0.f, 0.f }, simd_float3{ 0.f, 0.f, 1.f },
								   simd_float3{ 0.f, 1.f, 0.f }, config.xrDefaultIpdM, config.xrDefaultVergenceM, tangents, tangents, ahead, ahead,
								   config.renderWidth, config.renderHeight, config, left, right );
			const simd_float3 at{ in.sidewaysM, in.distanceM, 1.6f };
			return Stereo{ projectWorldPointToEyeNdc( left, at ), projectWorldPointToEyeNdc( right, at ) };
		} )
		.sweep( "distanceM", .4, 8. );

	bind.at( header, "Position and heading carried through a portal pair", "Portal" )
		.input<Passage>()
		.limit( "headingDeg", -180., 180. )
		.limit( "exitYawDeg", -180., 180. )
		.answer( []( const Passage& in ) {
			const simd_float3 up{ 0.f, 0.f, 1.f };
			PortalDescGpu entry = makePortalDescriptor( 1u, 2u, 1u, kPortalKindPair, simd_float3{ 0.f, 0.f, 1.f }, simd_float3{ 0.f, -1.f, 0.f }, up,
														.6f, 1.f );
			PortalDescGpu exit = makePortalDescriptor( 2u, 1u, 2u, kPortalKindPair, in.exitPortalM, level( in.exitYawDeg ), up, .6f, 1.f );
			linkPortalPair( entry, exit );
			const PortalRay ray = teleportRay( entry, { in.walkerM, level( in.headingDeg ) } );
			return Arrived{ ray.origin, ray.direction };
		} )
		.sweep( "exitYawDeg", -180., 180. );
} };

} // namespace
