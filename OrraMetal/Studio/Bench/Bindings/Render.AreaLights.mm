// Render: the light of one fixture, from its lamp to the floor under it.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Lighting/AreaIesGoboLights.hpp"
#include "Engine/Render/Lighting/LightStudio.hpp"

#include <cstdio>

using namespace engine::render::lighting;
namespace fx = engine::fx;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

enum class Shape { Rect, Disk, Tube, Spot };
enum class Gobo { None, VenetianBlinds, StainedGlassRose, FoliageCanopy, LeadedMullions };

// A softbox hung over a floor with its barn doors half closed, as in the engine's own test.
struct Fixture {
	Shape shape = Shape::Rect;
	Gobo gobo = Gobo::None;
	float hangHeightCm = 140.f, tiltDeg = 0.f;
	float widthCm = 80.f, depthCm = 80.f, radiusCm = 40.f;
	float lampNits = 100.f, kelvin = 3200.f;
	// A spot has no face of its own, so its brightness is its intensity along the axis.
	float spotCandela = 100.f;
	float barnDoorRad = .55f;
	float innerConeDeg = 20.f, outerConeDeg = 42.f;
};

struct Floor {
	float spanCm = 500.f, roughness = .5f, albedo01 = .8f;
	float exposure = .1f;
};

struct Footprint {
	// Under the middle of the fixture: what the floor sends straight up, and the share of its sky the lamp fills.
	simd_float3 diffuseRgb{}, specularRgb{};
	float diffuseFormFactor = 0.f;
	uint64_t vramBytes = 0, ltcLutBytes = 0;
	// The floor from above.
	Picture floor;
};

struct Wave {
	FlickerWaveform waveform = kFlickerCandleDraft;
	float timeSec = 0.f, seed = .17f;
};

struct Blackbody {
	float kelvin = 3200.f, tintDuv = 0.f;
};
struct Tinted {
	simd_float3 linearRgb{};
	// On the Planckian locus, before the tint.
	simd_float2 planckianXy{};
};

// The candela of a theatre spot at seven angles off its axis, written as the LM-63 file a maker would publish.
struct Distribution {
	float thetaDeg = 20.f;
	float candela0 = 1000.f, candela15 = 850.f, candela30 = 500.f, candela45 = 200.f;
	float candela60 = 60.f, candela75 = 15.f, candela90 = 0.f;
	float candelaMultiplier = 1.25f, ballastFactor = .96f;
};
struct Photometry {
	float candela = 0.f, peakCandela = 0.f, integratedLumens = 0.f;
	std::vector<float> candelaByAngle;
};

const orra::bench::Bound areaLights{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/Render/Lighting/AreaIesGoboLights.hpp";

	bind.at( header, "LTC area light footprint with barn doors and gobos" )
		.also( "OrraMetal/Engine/Render/Lighting/LightStudio.hpp" )
		.config<AreaIesGoboLightsConfig>()
		.input<Fixture>()
		.input<Floor>()
		.limit( "hangHeightCm", 20., 600. )
		.limit( "tiltDeg", -80., 80. )
		.limit( "widthCm", 1., 400. )
		.limit( "depthCm", 1., 400. )
		.limit( "radiusCm", .25, 200. )
		.limit( "barnDoorRad", 0., 1.5 )
		.limit( "lampNits", 0., 100000. )
		.limit( "spotCandela", 0., 100000. )
		.limit( "kelvin", 1800., 15000. )
		.limit( "innerConeDeg", .5, 89. )
		.limit( "outerConeDeg", 1., 89.5 )
		.limit( "spanCm", 50., 2000. )
		.limit( "roughness", .04, 1. )
		.limit( "exposure", 0., 1. )
		.make( []( Gpu& gpu, const AreaIesGoboLightsConfig& config ) {
			AreaIesGoboLightsEngine made;
			std::string problem;
			if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Lighting/AreaIesGoboLights.metal" ),
								   config, &problem ) )
				throw std::runtime_error( problem );
			for ( uint32_t pattern = 0; pattern < 4; ++pattern )
				if ( !made.uploadGoboRgba8( pattern + 1, buildProceduralGoboRgba8( ProceduralGoboPattern( pattern ), config.goboTexDim ) ) )
					throw std::runtime_error( "There is no room for the gobos: raise max_gobo_masks" );
			return made;
		} )
		.answer( []( Gpu& gpu, AreaIesGoboLightsEngine engine, const Fixture& in, const Floor& floor ) {
			LightStudio studio;
			const float tilt = in.tiltDeg * float( M_PI ) / 180.f;
			const simd_float3 at{ 0.f, 0.f, in.hangHeightCm }, down{ std::sin( tilt ), 0.f, -std::cos( tilt ) };
			const auto finish = [&]( LightBuilder light ) {
				light.direction( down ).kelvin( in.kelvin );
				if ( in.shape != Shape::Spot )
					light.nits( in.lampNits );
				if ( in.barnDoorRad > 0.f )
					light.barnDoors( in.barnDoorRad, in.barnDoorRad, in.barnDoorRad, in.barnDoorRad );
				if ( in.gobo != Gobo::None )
					light.gobo( uint16_t( in.gobo ) );
				(void)light.commit();
			};
			switch ( in.shape ) {
				case Shape::Rect:
					finish( studio.addRectLight( "Softbox" ).at( at ).size( in.widthCm, in.depthCm ) );
					break;
				case Shape::Disk:
					finish( studio.addDiskLight( "Disk" ).at( at ).radius( in.radiusCm ) );
					break;
				case Shape::Tube:
					finish( studio.addTubeLight( "Tube" )
								.segment( { -.5f * in.widthCm, 0.f, in.hangHeightCm }, { .5f * in.widthCm, 0.f, in.hangHeightCm } )
								.radius( in.radiusCm ) );
					break;
				case Shape::Spot:
					finish( studio.addSpotLight( "Spot" ).at( at ).cone( in.innerConeDeg, in.outerConeDeg ).candela( in.spotCandela ) );
					break;
			}
			std::vector<AreaLightGpu> lights;
			std::vector<simd_float4> polygons;
			studio.exportToAreaLights( lights, polygons );
			engine.uploadLights( lights, polygons );

			static constexpr uint32_t side = 96;
			std::vector<AreaSurfaceQuery> queries( side * side + 1 );
			for ( uint32_t i = 0; i < queries.size(); ++i ) {
				const bool middle = i == side * side;
				const float x = middle ? 0.f : ( ( float( i % side ) + .5f ) / float( side ) - .5f ) * floor.spanCm;
				const float y = middle ? 0.f : ( .5f - ( float( i / side ) + .5f ) / float( side ) ) * floor.spanCm;
				queries[i].posRough = simd_make_float4( x, y, 0.f, floor.roughness );
				queries[i].normalMetal = simd_make_float4( 0.f, 0.f, 1.f, 0.f );
				queries[i].viewDirF0 = simd_make_float4( 0.f, 0.f, 1.f, .04f );
				queries[i].albedoAmbient = simd_make_float4( floor.albedo01, floor.albedo01, floor.albedo01, 0.f );
				queries[i].channelMaskFlags = simd_make_uint4( ~0u, ~0u, 0u, 0u );
			}
			uint32_t count = 0;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { count = engine.encodeEvaluateBatch( commands, queries ); } );
			const std::span<const AreaShadeResult> results = engine.shadeResults( count );
			Footprint out;
			out.floor.width = out.floor.height = side;
			for ( uint32_t i = 0; i < side * side; ++i )
				out.floor.pixels.push_back( simd_make_float4( results[i].totalRgb.xyz * floor.exposure, 1.f ) );
			out.diffuseRgb = results[side * side].diffuseRgb.xyz;
			out.specularRgb = results[side * side].specularRgb.xyz;
			out.diffuseFormFactor = results[side * side].diffuseRgb.w;
			out.vramBytes = engine.vramBytes();
			out.ltcLutBytes = engine.ltcLutBytes();
			return out;
		} )
		.sweep( "hangHeightCm", 40., 500. );

	bind.at( header, "Flicker of candle, gas mantle, ballast and arc", "Flicker" )
		.input<Wave>()
		.limit( "seed", 0., 10. )
		.answer( "intensityScale", []( const Wave& in ) { return areaEvalFlickerWaveform( in.waveform, in.timeSec, in.seed ); } )
		.sweep( "timeSec", 0., 4. );

	bind.at( header, "Blackbody colour with green-magenta tint", "Kelvin" )
		.input<Blackbody>()
		.limit( "kelvin", 1667., 25000. )
		.limit( "tintDuv", -.05, .05 )
		.answer( []( const Blackbody& in ) {
			return Tinted{ areaKelvinDuvToLinearRgb( in.kelvin, in.tintDuv ), areaPlanckianXy( in.kelvin ) };
		} )
		.sweep( "kelvin", 1800., 15000. );

	bind.at( header, "IES LM-63 candela distribution and flux", "IES" )
		.input<Distribution>()
		.limit( "thetaDeg", 0., 180. )
		.limit( "candelaMultiplier", 0., 10. )
		.limit( "ballastFactor", 0., 2. )
		.answer( []( const Distribution& in ) {
			char text[512];
			std::snprintf( text, sizeof( text ),
						   "IESNA:LM-63-2002\n[TEST] SPOT\nTILT=NONE\n1 12000 %g 7 1 1 2 0.25 0.25 0.10\n%g 1.0 150.0\n"
						   "0 15 30 45 60 75 90\n0\n%g %g %g %g %g %g %g\n",
						   in.candelaMultiplier, in.ballastFactor, in.candela0, in.candela15, in.candela30, in.candela45,
						   in.candela60, in.candela75, in.candela90 );
			using Answer = fx::Result<Photometry, IesParseError>;
			const auto parsed = parseIesLm63( text );
			if ( !parsed )
				return Answer::failure( parsed.error() );
			const IesProfile& profile = parsed.value();
			Photometry out{ profile.sampleCandela( in.thetaDeg, 0.f ), profile.peakCandela, profile.integratedLumens, {} };
			for ( uint32_t degrees = 0; degrees <= 90; ++degrees )
				out.candelaByAngle.push_back( profile.sampleCandela( float( degrees ), 0.f ) );
			return Answer::success( std::move( out ) );
		} )
		.line( "candelaByAngle", "thetaDeg", 0., 90. )
		.sweep( "thetaDeg", 0., 90. );
} };

} // namespace
