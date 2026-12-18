// Render: light that has been somewhere before it arrives. Bounced off a wall, drawn out of thousands of lamps,
// and bent by glass, water and films thinner than a wave.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Lighting/RadianceCascades.hpp"
#include "Engine/Render/Lighting/RestirGi.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.hpp"

#include <random>

using namespace engine::render::lighting;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// --- Radiance cascades ---------------------------------------------------------------------------------

// A lamp behind half a wall, seen from above, as in the engine's own test of penumbrae.
struct Room {
	simd_float3 emitterCm{ 520.f, 260.f, 260.f };
	float emitterRadiusCm = 90.f;
	simd_float3 emitterRgb{ 24.f, 18.f, 9.f };
	// The wall stands across the way and ends at this y.
	float wallXCm = 200.f, wallEndYCm = 80.f;
	simd_float3 wallAlbedo{ .7f, .25f, .2f };
	float skyIntensity = 0.f;
	// Light bounces once more with each.
	uint32_t frames = 3;
};

struct Receiver {
	float receiverXCm = -200.f, receiverYCm = 0.f;
	// Which way its surface faces: towards the lamp, or up.
	bool facingUp = false;
	float roughness = .3f, exposure = .06f;
};

struct Solved {
	RadianceCascadesEngine engine;
	float probeZCm = 0.f;
};

struct Arriving {
	simd_float3 diffuseIrradianceRgb{}, glossyRadianceRgb{};
	float avgTransmittance = 0.f;
	// Where each cascade begins and ends.
	std::vector<float> cascadeEndCm;
	uint64_t vramBytes = 0;
	// Irradiance over the whole plane of the probes.
	Picture plane;
};

// --- ReSTIR ---------------------------------------------------------------------------------------------

struct Lamps {
	uint32_t lightCount = 600;
	float lampRadiusCm = 900.f, intensity = .35f, heightCm = 90.f;
	bool wall = true;
	uint32_t seed = 1;
};

struct Frames {
	// The reservoirs of one frame are handed on to the next.
	uint32_t frames = 4;
	float exposure = .06f;
};

struct Field {
	RestirGiEngine engine;
	simd_float3 exactRgb{};
	double totalSamplingPower = 0.;
};

struct Resampled {
	// At one place on the floor: what the reservoirs say, and the sum over every lamp.
	simd_float3 estimateRgb{}, exactRgb{};
	double totalSamplingPower = 0.;
	uint32_t occluderBvhNodes = 0;
	uint64_t vramBytes = 0;
	Picture floor;
};

inline constexpr uint32_t floorWide = 96, floorHigh = 96;
inline constexpr simd_float3 filmedFrom{ 0.f, -400.f, 320.f };

[[nodiscard]] RestirSurface floorAt( float xCm, float yCm ) {
	const simd_float3 at{ xCm, yCm, 0.f };
	return makeRestirSurface( at, simd_float3{ 0.f, 0.f, 1.f }, simd_float3{ .78f, .74f, .7f }, .55f, 0.f, simd_length( filmedFrom - at ) );
}

// Lamps whose brightness falls off down the list.
struct Powers {
	uint32_t lampCount = 12;
	float falloff = 1.f;
};
struct Entry {
	float samplingPower = 0.f, prob = 0.f;
	uint32_t alias = 0;
};
struct Table {
	double totalPower = 0.;
	std::vector<Entry> entries;
};

// --- Caustics and thin films ------------------------------------------------------------------------------

enum class Surface { Lens, Waves };

struct Pool {
	Surface surface = Surface::Lens;
	// One that holds is the config's own.
	OpticalMediumId medium = kOpticalMediumFlintGlass;
	float lensRadiusCm = 140.f, lensCurvatureInvCm = .012f;
	float waveHeightCm = 2.5f, waveLengthCm = 60.f;
	float lightAngleDeg = 0.f, incidentIrradiance = 1.f;
	float exposure = .25f;
};

struct Caustic {
	// At the middle of the receiver.
	simd_float3 centreRgb{};
	float centreLuminance = 0.f;
	uint64_t vramBytes = 0;
	Picture receiver;
};

enum class Film { OilOnWetPavement, Soap, BeetleChitin, WetSilk, TemperedSteel };

struct Coat {
	Film film = Film::OilOnWetPavement;
	float thicknessNm = 400.f, viewAngleDeg = 0.f;
};

struct Interference {
	simd_float3 reflectanceRgb{}, fourierRgb{};
	std::vector<float> reflectance01;
};

struct Wavelength {
	OpticalMediumId medium = kOpticalMediumFlintGlass;
	float wavelengthNm = 550.f, incidenceDeg = 0.f;
};
struct Refraction {
	float refractiveIndex = 0.f, fresnelReflectance01 = 0.f;
};

[[nodiscard]] ThinFilmPreset presetOf( Film film, float thicknessNm ) {
	switch ( film ) {
		case Film::Soap:
			return makeSoapFilmPreset( thicknessNm );
		case Film::BeetleChitin:
			return makeBeetleChitinPreset( thicknessNm );
		case Film::WetSilk:
			return makeWetSilkBrocadePreset( thicknessNm );
		case Film::TemperedSteel:
			return makeHeatTemperedSteelPreset( thicknessNm );
		default:
			return makeOilOnWetPavementPreset( thicknessNm );
	}
}

const orra::bench::Bound globalLight{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/Lighting/RadianceCascades.hpp", "Radiance cascade irradiance and penumbra past a wall" )
		.config<RadianceCascadesConfig>()
		.input<Room>()
		.input<Receiver>()
		.limit( "emitterRadiusCm", 1., 400. )
		.limit( "wallXCm", -1500., 1500. )
		.limit( "wallEndYCm", -1500., 1500. )
		.limit( "wallAlbedo", 0., 1. )
		.limit( "skyIntensity", 0., 10. )
		.limit( "frames", 1, 8 )
		.limit( "receiverXCm", -1500., 1500. )
		.limit( "receiverYCm", -1500., 1500. )
		.limit( "roughness", 0., 1. )
		.limit( "exposure", 0., 10. )
		.make( []( Gpu& gpu, const RadianceCascadesConfig& config, const Room& in ) {
			Solved made;
			std::string problem;
			if ( !made.engine.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Lighting/RadianceCascades.metal" ), config,
										  16384u, &problem ) )
				throw std::runtime_error( problem );
			made.probeZCm = config.worldOriginCm.z + .5f * config.worldSpanCm.z;
			const std::array<RcPrimitive, 2> scene{
				makeRcEmissiveSphere( in.emitterCm, in.emitterRadiusCm, in.emitterRgb ),
				makeRcBoxOccluder( simd_float3{ in.wallXCm, in.wallEndYCm - 800.f, made.probeZCm }, simd_float3{ 8.f, 800.f, 260.f }, in.wallAlbedo ) };
			made.engine.uploadPrimitives( scene );
			const simd_float3 zenith{ .4f, .65f, 1.f }, horizon{ .8f, .85f, .9f };
			for ( uint32_t frame = 0; frame < in.frames; ++frame )
				gpu.run( [&]( id<MTLCommandBuffer> commands ) {
					made.engine.encodeUpdate( commands, zenith, horizon, in.skyIntensity, config.enableBilinearFix, config.enableMultiBounce );
				} );
			return made;
		} )
		.answer( []( Gpu& gpu, Solved solved, const RadianceCascadesConfig& config, const Room& room, const Receiver& in ) {
			static constexpr uint32_t side = 96;
			std::vector<RcQuery> queries( side * side + 1 );
			const auto ask = [&]( float x, float y ) {
				const simd_float3 at{ x, y, solved.probeZCm };
				const simd_float3 toward = simd_make_float3( room.emitterCm.x - x, room.emitterCm.y - y, 0.f );
				const float far = simd_length( toward );
				const simd_float3 normal = in.facingUp || far < 1.f ? simd_make_float3( 0.f, 0.f, 1.f ) : toward / far;
				RcQuery query{};
				query.worldPosRough = simd_make_float4( at, in.roughness );
				query.normalPad = simd_make_float4( normal, 0.f );
				query.viewDirPad = simd_make_float4( normal, 0.f );
				return query;
			};
			for ( uint32_t i = 0; i < side * side; ++i )
				queries[i] = ask( config.worldOriginCm.x + config.worldSpanCm.x * ( float( i % side ) + .5f ) / float( side ),
								  config.worldOriginCm.y + config.worldSpanCm.y * ( 1.f - ( float( i / side ) + .5f ) / float( side ) ) );
			queries[side * side] = ask( in.receiverXCm, in.receiverYCm );
			uint32_t count = 0;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { count = solved.engine.encodeQueries( commands, queries ); } );
			const std::span<const RcQueryResult> results = solved.engine.queryResults( count );
			Arriving out{ results[side * side].diffuseIrradiance.xyz, results[side * side].glossyRadiance.xyz,
						  results[side * side].diffuseIrradiance.w, {}, solved.engine.vramBytes(), {} };
			for ( uint32_t cascade = 0; cascade < config.numCascades; ++cascade )
				out.cascadeEndCm.push_back( rcCascadeEndCm( cascade, config.cascade0RangeCm ) );
			out.plane.width = out.plane.height = side;
			for ( uint32_t i = 0; i < side * side; ++i )
				out.plane.pixels.push_back( simd_make_float4( results[i].diffuseIrradiance.xyz * in.exposure, 1.f ) );
			return out;
		} )
		.sweep( "receiverYCm", -900., 900. );

	bind.at( "OrraMetal/Engine/Render/Lighting/RestirGi.hpp", "ReSTIR direct light against the exact sum" )
		.config<RestirGiConfig>()
		.input<Lamps>()
		.input<Frames>()
		.limit( "lightCount", 1, 20000 )
		.limit( "lampRadiusCm", 10., 5000. )
		.limit( "intensity", 0., 100. )
		.limit( "heightCm", 5., 1000. )
		.limit( "frames", 1, 32 )
		.limit( "exposure", 0., 100. )
		.make( []( Gpu& gpu, const RestirGiConfig& config, const Lamps& in ) {
			// A small picture of its own, with everything else as the config has it.
			RestirGiConfig small = config;
			small.bufferWidth = floorWide;
			small.bufferHeight = floorHigh;
			Field made;
			std::string problem;
			if ( !made.engine.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Lighting/RestirGi.metal" ), small, &problem ) )
				throw std::runtime_error( problem );
			std::mt19937 random( in.seed );
			std::uniform_real_distribution<float> share( 0.f, 1.f );
			std::vector<RestirLight> lights;
			for ( uint32_t i = 0; i < in.lightCount; ++i ) {
				const float x = 120.f + 380.f * share( random ), y = 400.f * ( share( random ) - .5f ), z = in.heightCm * ( .6f + .8f * share( random ) );
				const float warm = share( random );
				lights.push_back( makeRestirPointLight( simd_float3{ x, y, z }, in.lampRadiusCm, simd_float3{ 1.f, .55f + .4f * warm, .25f + .7f * warm },
														in.intensity ) );
			}
			std::vector<RestirOccluder> walls;
			if ( in.wall )
				walls.push_back( makeRestirBoxOccluder( simd_float3{ 40.f, -120.f, 60.f }, simd_float3{ 8.f, 180.f, 60.f } ) );
			made.engine.uploadLights( lights, config.useAliasTable );
			made.engine.uploadOccluders( walls );
			std::vector<RestirSurface> surfaces;
			for ( uint32_t i = 0; i < floorWide * floorHigh; ++i )
				surfaces.push_back( floorAt( 5.f * ( float( i % floorWide ) - .5f * float( floorWide ) + .5f ),
											 5.f * ( .5f * float( floorHigh ) - float( i / floorWide ) - .5f ) ) );
			made.engine.uploadSurfaces( surfaces );
			made.exactRgb = evaluateExactGroundTruthDirect( surfaces[( floorHigh / 2 ) * floorWide + 3 * floorWide / 4], filmedFrom, lights, walls );
			std::vector<RestirAliasEntry> table;
			std::vector<uint32_t> little, large;
			std::vector<double> scaled;
			made.totalSamplingPower = buildRestirAliasTable( lights, table, little, large, scaled );
			return made;
		} )
		.answer( []( Gpu& gpu, Field field, const Frames& in ) {
			field.engine.resetHistory();
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				for ( uint32_t frame = 0; frame < in.frames; ++frame )
					field.engine.encodeFrame( commands, filmedFrom, 0x51A7F00Du + frame * 7919u );
			} );
			Resampled out{ {}, field.exactRgb, field.totalSamplingPower, field.engine.occluderBvhNodeCount(), field.engine.vramBytes(),
						   gpu.picture( field.engine.outputHdrTexture() ) };
			out.estimateRgb = out.floor.pixels[( floorHigh / 2 ) * floorWide + 3 * floorWide / 4].xyz;
			for ( simd_float4& pixel : out.floor.pixels )
				pixel = simd_make_float4( pixel.xyz * in.exposure, 1.f );
			return out;
		} )
		.sweep( "frames", 1, 32 );

	bind.at( "OrraMetal/Engine/Render/Lighting/RestirGi.hpp", "Vose alias table for light importance sampling", "Alias table" )
		.input<Powers>()
		.limit( "lampCount", 1, 400 )
		.limit( "falloff", 0., 4. )
		.answer( []( const Powers& in ) {
			std::vector<RestirLight> lights;
			for ( uint32_t i = 0; i < in.lampCount; ++i )
				lights.push_back( makeRestirPointLight( simd_float3{ 0.f, 0.f, 0.f }, 100.f, simd_float3{ 1.f, 1.f, 1.f },
														100.f / std::pow( float( i + 1 ), in.falloff ) ) );
			std::vector<RestirAliasEntry> table;
			std::vector<uint32_t> little, large;
			std::vector<double> scaled;
			Table out;
			out.totalPower = buildRestirAliasTable( lights, table, little, large, scaled );
			for ( uint32_t i = 0; i < in.lampCount; ++i )
				out.entries.push_back( { lights[i].samplingPower, table[i].prob, table[i].alias } );
			return out;
		} )
		.sweep( "falloff", 0., 3. );

	const char* const caustics = "OrraMetal/Engine/Render/Lighting/SpectralCaustics.hpp";

	bind.at( caustics, "Dispersive caustic under a lens or waves" )
		.config<SpectralCausticsConfig>()
		.input<Pool>()
		.limit( "lensRadiusCm", 5., 400. )
		.limit( "lensCurvatureInvCm", 0., .05 )
		.limit( "waveHeightCm", 0., 30. )
		.limit( "waveLengthCm", 5., 400. )
		.limit( "lightAngleDeg", -60., 60. )
		.limit( "incidentIrradiance", 0., 100. )
		.limit( "exposure", 0., 10. )
		.make( []( Gpu& gpu, const SpectralCausticsConfig& config, const Pool& in ) {
			// No more texels than a picture here has, since one that leaves some out shows patterns of its own making.
			SpectralCausticsConfig small = config;
			small.receiverWidth = std::min( config.receiverWidth, orra::bench::largestPicture );
			small.receiverHeight = std::min( config.receiverHeight, orra::bench::largestPicture );
			SpectralCausticsEngine made;
			std::string problem;
			if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Lighting/SpectralCaustics.metal" ), small, 64u, &problem ) )
				throw std::runtime_error( problem );
			made.setMedium( in.medium );
			const uint32_t side = config.heightfieldDim;
			std::vector<float> heights( size_t( side ) * side );
			for ( size_t i = 0; i < heights.size(); ++i ) {
				// Two swells that cross, in centimetres.
				const float x = config.surfaceSpanCm * float( i % side ) / float( side ), y = config.surfaceSpanCm * float( i / side ) / float( side );
				const float turn = 2.f * float( M_PI ) / in.waveLengthCm;
				heights[i] = .5f * in.waveHeightCm * ( std::sin( turn * ( x + .35f * y ) ) + std::sin( turn * ( .6f * y - .5f * x ) + 1.f ) );
			}
			made.uploadHeightfield( heights );
			return made;
		} )
		.answer( []( Gpu& gpu, SpectralCausticsEngine engine, const Pool& in ) {
			const float angle = in.lightAngleDeg * float( M_PI ) / 180.f;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				engine.encodeCaustics( commands, simd_float3{ std::sin( angle ), 0.f, -std::cos( angle ) }, in.incidentIrradiance,
									   in.surface == Surface::Lens, in.lensRadiusCm, in.lensCurvatureInvCm );
			} );
			Caustic out;
			out.receiver = gpu.picture( engine.causticHdrTexture(), in.exposure );
			const Picture raw = gpu.picture( engine.causticHdrTexture() );
			const simd_float4 centre = raw.pixels[size_t( raw.height / 2 ) * raw.width + raw.width / 2];
			out.centreRgb = centre.xyz;
			out.centreLuminance = centre.w;
			for ( simd_float4& pixel : out.receiver.pixels )
				pixel.w = 1.f;
			out.vramBytes = engine.vramBytes();
			return out;
		} )
		.sweep( "lensCurvatureInvCm", 0., .04 );

	bind.at( caustics, "Airy thin-film colour by thickness and angle", "Thin film" )
		.also( "OrraMetal/Engine/Color/SpectralOptics.h" )
		.input<Coat>()
		.limit( "thicknessNm", 0., 3000. )
		.limit( "viewAngleDeg", 0., 89. )
		.answer( []( const Coat& in ) {
			const ThinFilmPreset film = presetOf( in.film, in.thicknessNm );
			const float cosTheta = std::cos( in.viewAngleDeg * float( M_PI ) / 180.f );
			Interference out{ specThinFilmExactSpectralRgb( cosTheta, film.defaultThicknessNm, film.n1Ambient, film.n2Film, film.n3Base,
															film.k3Base, kSpectralColorSpaceLinearSrgb ),
							  specThinFilmBelcourFourierRgb( cosTheta, film.defaultThicknessNm, film.n1Ambient, film.n2Film, film.n3Base,
															 film.k3Base, kSpectralColorSpaceLinearSrgb ),
							  {} };
			for ( uint32_t i = 0; i < 81; ++i )
				out.reflectance01.push_back( specThinFilmAirySpectral( 380.f + 5.f * float( i ), cosTheta, film.defaultThicknessNm, film.n1Ambient,
																	   film.n2Film, film.n3Base, film.k3Base ) );
			return out;
		} )
		.line( "reflectance01", "wavelengthNm", 380., 780. )
		.sweep( "thicknessNm", 0., 1200. );

	bind.at( caustics, "Sellmeier dispersion and Fresnel reflectance", "Dispersion" )
		.input<Wavelength>()
		.limit( "wavelengthNm", 300., 1200. )
		.limit( "incidenceDeg", 0., 89.9 )
		.answer( []( const Wavelength& in ) {
			const float index = specRefractiveIndex( in.wavelengthNm, in.medium );
			return Refraction{ index, specDielectricFresnel( std::cos( in.incidenceDeg * float( M_PI ) / 180.f ), 1.f, index ) };
		} )
		.sweep( "wavelengthNm", 380., 780. );
} };

} // namespace
