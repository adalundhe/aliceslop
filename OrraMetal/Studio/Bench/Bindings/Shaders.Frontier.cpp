// Shaders: cloth, glints, clumped air and relief, and light with its polarisation, by the engine's CPU twins of its kernels.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.hpp"
#include "Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.hpp"

#include <cmath>
#include <memory>
#include <numbers>

using namespace engine::shaders::frontier;
using orra::bench::Picture;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;

// A direction in the plane of the normal, which is at 0, turned about it by the azimuth.
[[nodiscard]] simd_float4 direction( float angleDeg, float azimuthDeg, float w ) {
	const float sine = std::sin( angleDeg * radians );
	return { sine * std::cos( azimuthDeg * radians ), sine * std::sin( azimuthDeg * radians ), std::cos( angleDeg * radians ), w };
}

[[nodiscard]] Picture square( uint32_t side ) {
	Picture out;
	out.width = out.height = side;
	out.pixels.reserve( size_t( side ) * side );
	return out;
}

using Micro = MicroFiberGlintsVolumetricsAndShellReliefConfig;

// --- Cloth -------------------------------------------------------------------------------------------

// A YarnPlyClothEvalInput, by what its parts are: the cloth of the engine's own test.
struct Cloth {
	float viewAngleDeg = 60.f, lightAngleDeg = -35.f, azimuthDeg = 20.f;
	float wetFilmMm = 0.f;
	simd_float3 diffuseAlbedo{ .55f, .42f, .30f }, sheenColor{ .90f, .86f, .80f }, specularTint{ .95f, .95f, .95f };
	float warpWeftBlend01 = .5f, flyawayDensity01 = .85f;
	float twistAngleDeg = 20.f, plyCount = 3.f, yarnPacking01 = .88f, plyGrooveDepth01 = .55f;
	float longitudinalRoughness = .22f, azimuthalRoughness = .52f, flyawayRoughness = .40f, capillaryClumpScaleMm = .15f;
};
struct ClothSeen {
	simd_float3 totalBrdfCos{}, diffuse{}, specular{}, flyawaySheen{};
	float wetDarkeningRatio = 0.f, plyShadowMask01 = 0.f, flyawayWeight01 = 0.f;
	simd_float3 directionalAlbedo{};
};

// --- Glints ------------------------------------------------------------------------------------------

struct Glint {
	float footprintUv = .004f, baseRoughness = .25f, microRoughness = .025f, metallic01 = .8f, anisotropy = 0.f;
	float slopeVariance = 5.e-4f;
	float viewAngleDeg = 15.f, lightAngleDeg = -13.f;
	simd_float2 uv{ .37f, .61f };
};
struct GlintSeen {
	float glintNdf = 0.f, smoothNdf = 0.f, glintSpecular = 0.f, smoothSpecular = 0.f;
	float vmfKappa = 0.f, effectiveAlphaX = 0.f, lodLevel = 0.f;
	float glintMultiplier = 0.f, microFacetCount = 0.f, hitProbability01 = 0.f, fresnel = 0.f;
	// The glinting specular over a patch, at one footprint a pixel.
	Picture patch;
};

// --- Clumped air and what lies under a surface --------------------------------------------------------

struct Air {
	float segmentLengthM = 5.f, sigmaTPerM = .4f, clumpinessAlpha = .5f, singleScatterAlbedo01 = .85f;
	float phaseAngleDeg = 18.f, phaseG = .7f;
};
struct AirSeen {
	float opticalDepth = 0.f, correlatedTransmittance01 = 0.f, beerLambertTransmittance01 = 0.f, inScatterRadiance = 0.f;
};

struct Under {
	SpectralSssPresetKind material = kSssPresetBeeswax;
	float radiusMm = 1.5f, slabThicknessMm = 5.f, backlit01 = 0.f, surfaceIor = 1.4f;
};
// The four bands are 650, 550, 490 and 450 nm.
struct UnderSeen {
	simd_float4 reflectanceByBand{}, backlitTransmittanceByBand{}, meanFreePathMm{};
	simd_float3 linearRgb{};
	float redToBlueMfpRatio = 0.f;
};

// --- Relief ------------------------------------------------------------------------------------------

struct Relief {
	PrismaticShellHeightProfile profile = kShellHeightGaussianBump;
	simd_float2 uv{ .65f, .5f };
	float shellHeightUv = .25f, baseHeight01 = .1f, bumpAmplitude01 = .8f, bumpScale = .12f;
	float viewAngleDeg = 35.f, lightAngleDeg = -67.f, curvature = 0.f, shadowSoftness = .08f;
};
struct ReliefSeen {
	bool hitValid = false, discarded = false;
	float hitHeight01 = 0.f, selfShadowVisibility01 = 0.f, rayDepthBelowCap01 = 0.f, rayExitT = 0.f;
	uint32_t stepsTaken = 0;
	simd_float2 hitUv{};
	simd_float3 normal{};
	// The whole surface from that angle: its normals, and how much of the light reaches it. Clipped is black.
	Picture normals, lit;
};

// --- Polarised light ---------------------------------------------------------------------------------

enum class Mirror { Water, Glass, Diamond, Gold, Silver, Copper };
enum class Incident { Unpolarized, Linear45, RightCircular };

struct Reflection {
	Mirror surface = Mirror::Glass;
	Incident light = Incident::Unpolarized;
	float incidenceDeg = 45.f;
	bool polarizer = false;
	float polarizerAxisDeg = 0.f;
};
// The four bands are 400, 500, 600 and 700 nm.
struct Reflected {
	simd_float4 reflectanceS{}, reflectanceP{}, phaseRetardanceRad{};
	simd_float4 stokes400nm{};
	simd_float3 linearRgb{};
	float degreeOfPolarization01 = 0.f, minCloudeEigenvalue = 0.f, maxMuellerGain = 0.f;
};

// --- Slabs -------------------------------------------------------------------------------------------

enum class Stack { Gold, WhiteFurnaceConductor, SixSlabs };
struct Slabs {
	Stack stack = Stack::Gold;
	float baseRoughness = .9f, cosTheta = .55f;
	bool multiBounce = true;
};
struct Layered {
	simd_float4 reflectance{}, transmittance{}, whiteFurnaceAlbedo{}, singleScatterAlbedo{};
	simd_float3 brdfRgb{};
	float effectiveAlpha = 0.f, maxEnergySum = 0.f;
	bool energyConserving = false;
};

// --- Afterglow ---------------------------------------------------------------------------------------

struct Pigment {
	float excitation = 1.f;
	simd_float4 lifetimeSec{ 1.f, 2.f, 4.f, 2.5f }, storageEfficiency{ 0.f, .25f, .5f, .4f };
};
struct Glow {
	simd_float4 storedByBand{}, emissionByBand{};
	simd_float3 linearRgb{};
};
struct Charged {
	SpmtDonaldsonQuery query{};
	SpmtDonaldsonResult told{};
};

struct Hot {
	float temperatureK = 2856.f, emissivity01 = 1.f;
};
struct Radiated {
	float peakWavelengthNm = 0.f;
	simd_float4 radianceByBand{};
	simd_float3 linearRgb{};
};

const simd_float4 bands{ 400.f, 500.f, 600.f, 700.f };

const orra::bench::Bound frontier{ []( orra::bench::Bindings& bind ) {
	const char* micro = "OrraMetal/Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.hpp";
	bind.at( micro, "Yarn and ply cloth lobes, flyaway rim and wetting" )
		.config<Micro>( "Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief" )
		.input<Cloth>()
		.limit( "viewAngleDeg", -89., 89. )
		.limit( "lightAngleDeg", -89., 89. )
		.limit( "azimuthDeg", 0., 180. )
		.limit( "wetFilmMm", 0., 5. )
		.limit( "twistAngleDeg", -89., 89. )
		.limit( "plyCount", 1., 12. )
		.answer( []( const Cloth& in, const Micro& config ) {
			YarnPlyClothEvalInput asked{};
			asked.viewTangent = direction( in.viewAngleDeg, in.azimuthDeg, in.wetFilmMm );
			asked.lightTangent = direction( in.lightAngleDeg, in.azimuthDeg, config.defaultFiberIor );
			asked.diffuseAlbedoWarpFrac = simd_make_float4( in.diffuseAlbedo, in.warpWeftBlend01 );
			asked.sheenColorFlyaway = simd_make_float4( in.sheenColor, in.flyawayDensity01 );
			asked.yarnGeomParams = { in.twistAngleDeg * radians, in.plyCount, in.yarnPacking01, in.plyGrooveDepth01 };
			asked.roughnessAndWater = { in.longitudinalRoughness, in.azimuthalRoughness, in.flyawayRoughness, config.defaultWaterIor };
			asked.specularTintCapillary = simd_make_float4( in.specularTint, in.capillaryClumpScaleMm );
			const YarnPlyMicroClothEvaluator cloth( config );
			const YarnPlyClothEvalOutput told = cloth.evaluate( asked );
			return ClothSeen{ told.totalBrdfCos.xyz,	  told.diffuseComponent.xyz,  told.specularComponent.xyz,
							  told.flyawaySheenComponent.xyz, told.diffuseComponent.w, told.specularComponent.w,
							  told.flyawaySheenComponent.w, cloth.integrateDirectionalHemisphericalAlbedo( asked, 16u, 24u ) };
		} )
		.sweep( "viewAngleDeg", -88., 88. );

	bind.at( micro, "Micro-glint NDF against footprint, to smooth GGX", "Glints" )
		.config<Micro>( "Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief" )
		.input<Glint>()
		.limit( "footprintUv", 1.e-4, 4. )
		.limit( "baseRoughness", .02, 1. )
		.limit( "microRoughness", .002, 1. )
		.limit( "anisotropy", -.95, .95 )
		.limit( "slopeVariance", 0., 1. )
		.limit( "viewAngleDeg", -89., 89. )
		.limit( "lightAngleDeg", -89., 89. )
		.answer( []( const Glint& in, const Micro& config ) {
			const MicroGlintVmfEvaluator glints( config );
			const auto at = [&]( float u, float v ) {
				MicroGlintVmfEvalInput asked{};
				asked.uvAndFootprint = { u, v, in.footprintUv, in.baseRoughness };
				asked.viewTangent = direction( in.viewAngleDeg, 20.f, in.microRoughness );
				asked.lightTangent = direction( in.lightAngleDeg, 20.f, in.metallic01 );
				asked.vmfLeanCurvature = { in.slopeVariance, in.slopeVariance, 0.f, in.anisotropy };
				return glints.evaluate( asked );
			};
			const MicroGlintVmfEvalOutput told = at( in.uv.x, in.uv.y );
			GlintSeen out{ told.ndfAndBrdf.x,	   told.ndfAndBrdf.y,	   told.ndfAndBrdf.z,	   told.ndfAndBrdf.w,
						   told.vmfDiagnostics.x,  told.vmfDiagnostics.y,  told.vmfDiagnostics.w,  told.statDiagnostics.x,
						   told.statDiagnostics.y, told.statDiagnostics.z, told.statDiagnostics.w, square( 64 ) };
			for ( uint32_t y = 0; y < 64; ++y )
				for ( uint32_t x = 0; x < 64; ++x ) {
					const float light = at( in.uv.x + float( x ) * in.footprintUv, in.uv.y + float( y ) * in.footprintUv ).ndfAndBrdf.z;
					out.patch.pixels.push_back( simd_float4{ light, light, light, 1.f } );
				}
			return out;
		} )
		.sweep( "footprintUv", .0005, 1. );

	bind.at( micro, "Correlated transmittance of clumped media against Beer-Lambert", "Clumped volume" )
		.config<Micro>( "Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief" )
		.input<Air>()
		.limit( "segmentLengthM", 0., 1000. )
		.limit( "sigmaTPerM", 0., 100. )
		.limit( "clumpinessAlpha", 0., 4. )
		.limit( "phaseAngleDeg", 0., 180. )
		.limit( "phaseG", -.95, .95 )
		.answer( []( const Air& in, const Micro& config ) {
			CorrelatedVolSssEvalInput asked{};
			asked.volumeParams = { in.sigmaTPerM, in.segmentLengthM, in.clumpinessAlpha, in.singleScatterAlbedo01 };
			asked.phaseAndSssGeom = { std::cos( in.phaseAngleDeg * radians ), in.phaseG, 1.f, 2.f };
			asked.sssIorAndPreset = { 1.4f, .8f, 0.f, 1.f };
			asked.flags = kVolSssFlagEnableVolume;
			asked.incidentSpectralFlux = { 1.f, 1.f, 1.f, 1.f };
			const simd_float4 told = CorrelatedVolumeAndSpectralSssEvaluator( config ).evaluate( asked ).volTransmittance;
			return AirSeen{ told.w, told.x, told.y, told.z };
		} )
		.sweep( "segmentLengthM", 0., 25. );

	bind.at( micro, "Four-band subsurface reflectance by distance from the light", "Subsurface" )
		.config<Micro>( "Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief" )
		.input<Under>()
		.limit( "radiusMm", 0., 50. )
		.limit( "slabThicknessMm", .01, 100. )
		.limit( "surfaceIor", 1., 2.5 )
		.answer( []( const Under& in, const Micro& config ) {
			CorrelatedVolSssEvalInput asked{};
			asked.volumeParams = { .1f, 1.f, 0.f, .5f };
			asked.phaseAndSssGeom = { 0.f, 0.f, in.radiusMm, in.slabThicknessMm };
			asked.sssIorAndPreset = { in.surfaceIor, .8f, in.backlit01, 1.f };
			asked.presetId = in.material;
			asked.incidentSpectralFlux = { 1.f, 1.f, 1.f, 1.f };
			const CorrelatedVolSssEvalOutput told = CorrelatedVolumeAndSpectralSssEvaluator( config ).evaluate( asked );
			return UnderSeen{ told.sssReflectance4Band, told.sssBacklitTrans4Band, told.sssMfp4BandMm,
							  told.sssLinearRgbAndEnergy.xyz, told.sssLinearRgbAndEnergy.w };
		} )
		.sweep( "radiusMm", .1, 6. );

	bind.at( micro, "Shell-space relief march, self-shadowing and silhouette clipping", "Shell relief" )
		.config<Micro>( "Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief" )
		.input<Relief>()
		.limit( "uv", 0., 1. )
		.limit( "shellHeightUv", .001, 1. )
		.limit( "bumpScale", .01, 4. )
		.limit( "viewAngleDeg", -89., 89. )
		.limit( "lightAngleDeg", -89., 89. )
		.limit( "curvature", 0., 10. )
		.limit( "shadowSoftness", 0., 1. )
		.answer( []( const Relief& in, const Micro& config ) {
			const PrismaticShellReliefEvaluator relief( config );
			const auto at = [&]( float u, float v ) {
				PrismaticShellReliefInput asked{};
				asked.uvAndShellHeight = { u, v, in.shellHeightUv, in.baseHeight01 };
				asked.viewTangent = direction( in.viewAngleDeg, 0.f, in.bumpAmplitude01 );
				asked.lightTangent = direction( in.lightAngleDeg, 0.f, in.bumpScale );
				asked.curvatureAndCenter = { in.curvature, in.curvature, .5f, .5f };
				asked.uvBounds = { 0.f, 0.f, 1.f, 1.f };
				asked.heightProfileId = in.profile;
				asked.flags = kShellFlagAll;
				asked.shadowSoftness = in.shadowSoftness;
				asked.rayBias = .002f;
				return relief.evaluate( asked );
			};
			const PrismaticShellReliefOutput told = at( in.uv.x, in.uv.y );
			ReliefSeen out{ told.hitValid != 0, told.discarded != 0, told.hitUvDepthShadow.z, told.hitUvDepthShadow.w,
							told.perturbedNormalAndDepth.w, told.rayExitParamT, told.stepsTaken,
							told.hitUvDepthShadow.xy, told.perturbedNormalAndDepth.xyz, square( 64 ), square( 64 ) };
			out.normals.ready = true;
			for ( uint32_t y = 0; y < 64; ++y )
				for ( uint32_t x = 0; x < 64; ++x ) {
					const PrismaticShellReliefOutput each = at( ( float( x ) + .5f ) / 64.f, ( float( y ) + .5f ) / 64.f );
					const float seen = each.discarded ? 0.f : 1.f, light = seen * each.hitUvDepthShadow.w;
					out.normals.pixels.push_back( simd_make_float4( seen * ( each.perturbedNormalAndDepth.xyz * .5f + .5f ), 1.f ) );
					out.lit.pixels.push_back( simd_float4{ light, light, light, 1.f } );
				}
			return out;
		} )
		.sweep( "uv.x", 0., 1. );

	using Spectral = SpectralPolarizedMultiBounceTransportConfig;
	const char* spectral = "OrraMetal/Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.hpp";
	bind.at( spectral, "Polarised Fresnel reflection, Brewster angle and camera polariser" )
		.config<Spectral>( "Shaders/Frontier/SpectralPolarizedMultiBounceTransport" )
		.input<Reflection>()
		.limit( "incidenceDeg", 0., 89.9 )
		.limit( "polarizerAxisDeg", -180., 180. )
		.answer( []( const Reflection& in, const Spectral& config ) {
			const float cosine = std::cos( in.incidenceDeg * radians ), sine = std::sin( in.incidenceDeg * radians );
			const simd_float3 propagation{ sine, 0.f, -cosine }, reference{ cosine, 0.f, sine };
			const simd_float4 one{ 1.f, 1.f, 1.f, 1.f };
			SpmtPolarizedQuery asked{};
			asked.incidentPacket = in.light == Incident::Linear45
									   ? makeLinearlyPolarizedPacket( bands, one, 45.f * radians, propagation, reference, config.defaultAmbientIor )
								   : in.light == Incident::RightCircular
									   ? makeCircularlyPolarizedPacket( bands, one, 1.f, propagation, reference, config.defaultAmbientIor )
									   : makeUnpolarizedSpectralPacket( bands, one, propagation, reference, config.defaultAmbientIor );
			const AddingDoublingSlab metal = in.surface == Mirror::Silver	? makeSilverSpectralSlab( .1f )
											 : in.surface == Mirror::Copper ? makeCopperSpectralSlab( .1f )
																			: makeGoldSpectralSlab( .1f );
			const bool conductor = in.surface >= Mirror::Gold;
			asked.iorSpectral = conductor						 ? metal.iorSpectral
								: in.surface == Mirror::Water	 ? simd_float4{ 1.343f, 1.336f, 1.333f, 1.330f }
								: in.surface == Mirror::Diamond ? simd_float4{ 2.463f, 2.432f, 2.415f, 2.406f }
																 : simd_float4{ 1.531f, 1.522f, 1.516f, 1.513f };
			asked.kappaSpectral = conductor ? metal.kappaSpectral : simd_float4{};
			asked.surfaceNormalCos = { 0.f, 0.f, 1.f, cosine };
			asked.cameraRefAxisMeta = simd_make_float4( reference, config.rayleighDepolarizationFactor );
			asked.transportMode = kSpmtModeFresnelReflection;
			asked.ambientIor = config.defaultAmbientIor;
			asked.polarizer = makeLinearPolarizer( in.polarizerAxisDeg * radians );
			asked.applyPolarizer = in.polarizer ? 1u : 0u;
			SpmtPolarizedResult told{};
			evaluatePolarizedBatchCpu( std::span( &asked, 1 ), std::span( &told, 1 ), config.cloudeEigenTolerance );
			return Reflected{ told.reflectanceS, told.reflectanceP, told.phaseRetardanceRad, told.outPacket.stokes[0],
							  told.linearRgbAndDoP.xyz, told.linearRgbAndDoP.w, told.minCloudeEigenvalue, told.maxMuellerGain };
		} )
		.sweep( "incidenceDeg", 0., 89. );

	bind.at( spectral, "Adding-doubling slab stacks with multi-bounce energy closure", "Slab stack" )
		.config<Spectral>( "Shaders/Frontier/SpectralPolarizedMultiBounceTransport" )
		.input<Slabs>()
		.limit( "baseRoughness", .02, 1. )
		.limit( "cosTheta", .05, 1. )
		.make( []( const Spectral& config ) {
			auto table = std::make_unique<MicrofacetAlbedoLut>();
			generateMicrofacetAlbedoLutCpu( *table, config.lutVndfSamplesPerDim );
			return table;
		} )
		.answer( []( const MicrofacetAlbedoLut& table, const Slabs& in, const Spectral& config ) {
			SpmtAddingDoublingQuery asked{};
			if ( in.stack == Stack::SixSlabs ) {
				asked.stack = makeSixSlabPhysicalStack( in.baseRoughness, in.multiBounce );
			} else {
				asked.stack.slabCount = 1;
				asked.stack.enableMultiBounce = in.multiBounce ? 1u : 0u;
				asked.stack.slabs[0] =
					in.stack == Stack::Gold ? makeGoldSpectralSlab( in.baseRoughness ) : makeWhiteFurnaceConductorSlab( in.baseRoughness );
			}
			asked.stack.ambientIor = config.defaultAmbientIor;
			asked.wavelengthsNm = bands;
			asked.cosThetaV = asked.cosThetaL = in.cosTheta;
			asked.integrateWhiteFurnace = 1;
			asked.whiteFurnaceSamplesPerDim = config.whiteFurnaceSamplesPerDim;
			SpmtAddingDoublingResult told{};
			evaluateAddingDoublingBatchCpu( std::span( &asked, 1 ), table, std::span( &told, 1 ), config.whiteFurnaceCeiling );
			return Layered{ told.reflectanceSpectral, told.transmittanceSpectral, told.whiteFurnaceAlbedo, told.singleScatterAlbedo,
							told.brdfRgbAndRoughness.xyz, told.brdfRgbAndRoughness.w, told.maxEnergySum, told.energyConserving != 0 };
		} )
		.sweep( "baseRoughness", .02, 1. );

	bind.at( spectral, "Phosphorescent charge and afterglow by band", "Afterglow" )
		.input<Pigment>()
		.limit( "excitation", 0., 10. )
		.limit( "lifetimeSec", .01, 1000. )
		.limit( "storageEfficiency", 0., 1. )
		.make( []( const Pigment& ) {
			Charged made;
			made.query.wavelengthsNm = { 400.f, 480.f, 550.f, 650.f };
			made.query.block.flags = kDonaldsonFlagPhosphorescence;
			return made;
		} )
		.step( []( Charged& pigment, const Pigment& in, float dt ) {
			pigment.query.block.phosphorescenceTauSec = in.lifetimeSec;
			pigment.query.block.phosphorescenceEta = in.storageEfficiency;
			pigment.query.block.deltaTimeSec = dt;
			pigment.query.incidentIrradiance = { in.excitation, in.excitation, in.excitation, in.excitation };
			evaluateDonaldsonBatchCpu( std::span( &pigment.query, 1 ), std::span( &pigment.told, 1 ) );
			pigment.query.block.phosphorescenceState = pigment.told.phosphorescenceNextState;
		} )
		.answer( []( const Charged& pigment ) {
			return Glow{ pigment.told.phosphorescenceNextState, pigment.told.totalEmission, pigment.told.linearRgbAndPeak.xyz };
		} )
		.over( "excitation", { { 0., 1. }, { 2., 1. }, { 2., 0. } } )
		.during( 12., 30. );

	bind.at( spectral, "Planck radiance, colour and Wien peak by temperature", "Blackbody" )
		.input<Hot>()
		.limit( "temperatureK", 100., 30000. )
		.answer( []( const Hot& in ) {
			SpmtDonaldsonQuery asked{};
			asked.block.emissivitySpectral = { in.emissivity01, in.emissivity01, in.emissivity01, in.emissivity01 };
			asked.block.temperatureK = in.temperatureK;
			asked.block.flags = kDonaldsonFlagBlackbody;
			asked.wavelengthsNm = bands;
			SpmtDonaldsonResult told{};
			evaluateDonaldsonBatchCpu( std::span( &asked, 1 ), std::span( &told, 1 ) );
			return Radiated{ findPlanckPeakWavelengthNmCpu( in.temperatureK ), told.blackbodyEmission, told.linearRgbAndPeak.xyz };
		} )
		.sweep( "temperatureK", 1000., 10000. );
} };

} // namespace
