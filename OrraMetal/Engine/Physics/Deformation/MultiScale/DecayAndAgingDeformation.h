#pragma once
#ifndef ORRA_PHYSICS_DEFORMATION_DECAY_AND_AGING_H
#define ORRA_PHYSICS_DEFORMATION_DECAY_AND_AGING_H

// 48-Mechanism Physical Decay & Aging Deformation System
// Shared C++20 <-> Metal 3.1 POD ABI, Avrami-Arrhenius kinetics, and analytical
// 10-profile micro-geometry/material/lighting evaluator (zero texture dependency).

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_DECAY_CONST static constant constexpr
#define ORRA_DECAY_INIT( x )
#define ORRA_DECAY_DEV const device
#define ORRA_DECAY_MUT_DEV device
#define ORRA_DECAY_THREAD thread
#define ORRA_DECAY_NODISCARD
#define ORRA_DECAY_NOEXCEPT
#else
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_DECAY_CONST inline constexpr
#define ORRA_DECAY_INIT( x ) = x
#define ORRA_DECAY_DEV const
#define ORRA_DECAY_MUT_DEV
#define ORRA_DECAY_THREAD
#define ORRA_DECAY_NODISCARD [[nodiscard]]
#define ORRA_DECAY_NOEXCEPT noexcept
#endif

namespace engine {
namespace physics {
namespace deformation {
namespace multiscale {

#ifdef __METAL_VERSION__
using DecayF2 = metal::float2;
using DecayF3 = metal::float3;
using DecayF4 = metal::float4;
#else
using DecayF2 = simd_float2;
using DecayF3 = simd_float3;
using DecayF4 = simd_float4;
#endif

ORRA_DECAY_CONST uint32_t kDecayBuiltInMechanismCount = 48u;
ORRA_DECAY_CONST uint32_t kDecayFamilyCount = 8u;
ORRA_DECAY_CONST uint32_t kDecayGeometryProfileCount = 10u;
ORRA_DECAY_CONST uint32_t kDecayCatalystCount = 8u;
ORRA_DECAY_CONST uint32_t kDecayNoMechanismId = 0xFFFFu;
ORRA_DECAY_CONST float kDecayPi = 3.14159265358979323846f;
ORRA_DECAY_CONST float kDecayTwoPi = 6.28318530717958647692f;
ORRA_DECAY_CONST float kDecaySecondsPerDay = 86400.0f;
ORRA_DECAY_CONST float kDecayCatalystWeightMax = 4.0f;
ORRA_DECAY_CONST float kDecayTempPackMinC = -50.0f;
ORRA_DECAY_CONST float kDecayTempPackSpanC = 650.0f; // [-50 C .. +600 C]
ORRA_DECAY_CONST float kDecayFreezeCyclePackMax = 100.0f;
ORRA_DECAY_CONST float kDecayPorosityDeltaMin = -0.50f;
ORRA_DECAY_CONST float kDecayPorosityDeltaSpan = 1.15f; // [-0.50 .. +0.65]
ORRA_DECAY_CONST float kDecayGlintBoostMax = 2.0f;

enum DecayFamilyKind : uint8_t {
	DecayFamilyMetallicCorrosion = 0u,
	DecayFamilyStoneMasonry = 1u,
	DecayFamilyWoodTimber = 2u,
	DecayFamilyCoatingsPlaster = 3u,
	DecayFamilyTextilesLeather = 4u,
	DecayFamilySoilMudGround = 5u,
	DecayFamilyBiologicalOrganic = 6u,
	DecayFamilyGlassCeramicStructural = 7u,
};

enum DecayGeometryProfile : uint8_t {
	DecayProfileSpallCrater = 0u,
	DecayProfileFlakeLiftCurl = 1u,
	DecayProfilePolygonalCrack = 2u,
	DecayProfileGrainFissure = 3u,
	DecayProfileBlisterDome = 4u,
	DecayProfilePitCavity = 5u,
	DecayProfileErosionChannel = 6u,
	DecayProfileMacroWarpSag = 7u,
	DecayProfileVelvetPlaque = 8u,
	DecayProfilePerforationWeb = 9u,
};

// 48 scientifically grounded built-in decay mechanisms (8 families x 6).
// Custom mechanisms register at IDs >= kDecayBuiltInMechanismCount (48, 49, ...).
enum DecayMechanismKind : uint8_t {
	// Family 0 — Metallic Corrosion (0..5)
	IronRedRustFlaking = 0u,
	BlackMagnetiteScale = 1u,
	CopperVerdigrisPatina = 2u,
	BronzeTarnishCuprite = 3u,
	SilverSulfideTarnish = 4u,
	GalvanicPittingCorrosion = 5u,

	// Family 1 — Stone & Masonry (6..11)
	FreezeThawSpalling = 6u,
	SaltSubflorescenceCrumble = 7u,
	AcidRainKarstDissolution = 8u,
	AlveolarHoneycombTafoni = 9u,
	MortarJointErosion = 10u,
	ThermalExfoliationBlister = 11u,

	// Family 2 — Wood & Timber (12..17)
	BrownCubicalRot = 12u,
	WhiteFibrousRot = 13u,
	SunCheckSplitting = 14u,
	HygricCuppingAndWarping = 15u,
	AlligatorCharThermalDecay = 16u,
	InsectBorerTunneling = 17u,

	// Family 3 — Coatings & Plaster (18..23)
	PaintAlligatoringCraquelure = 18u,
	PeelingDelaminationCurl = 19u,
	OsmoticBlistering = 20u,
	LimePlasterSpallAndLathExpose = 21u,
	ChalkingUvBinderBreakdown = 22u,
	VarnishYellowingAndMicroCheck = 23u,

	// Family 4 — Textiles & Leather (24..29)
	FabricFrayingAndThreadPull = 24u,
	MothEatenPerforation = 25u,
	WetMildewFoxing = 26u,
	LeatherDryRotCracking = 27u,
	AcidBleachAndSunFade = 28u,
	SaltSweatStiffeningRim = 29u,

	// Family 5 — Soil, Mud & Ground (30..35)
	DesiccationMudCracking = 30u,
	RillAndGullyWaterErosion = 31u,
	WindAeolianAbrasion = 32u,
	FrostHeaveBuckling = 33u,
	PermafrostThawSubsidence = 34u,
	AshAndSiltCrustSintering = 35u,

	// Family 6 — Biological & Organic (36..41)
	MossVelvetColonization = 36u,
	CrustoseLichenPatchwork = 37u,
	AlgaeSlipperyBiofilm = 38u,
	BlackMoldSporeBloom = 39u,
	SaprophyticFungalDecay = 40u,
	BioluminescentMycelialDecay = 41u,

	// Family 7 — Glass, Ceramic & Structural (42..47)
	GlassIridescentDevitrification = 42u,
	GlassStressCrazingAndSpall = 43u,
	CeramicGlazeCrackleStaining = 44u,
	ConcreteCarbonationRebarSpall = 45u,
	CyclicCreepSagAndBuckle = 46u,
	ElectricalArcAndAcidVitrification = 47u,
};

enum DecayEmissiveMode : uint8_t {
	DecayEmissiveNone = 0u,
	DecayEmissiveThermalEmber = 1u,
	DecayEmissiveMoistureBiolum = 2u,
	DecayEmissiveConstant = 3u,
};

enum DecayFeatureFlags : uint8_t {
	DecayFeatureNone = 0u,
	DecayFeatureBlisterPop = 1u << 0u,
	DecayFeatureBacklitCurl = 1u << 1u,
	DecayFeaturePerforation = 1u << 2u,
	DecayFeatureGlintCrystals = 1u << 3u,
	DecayFeatureRequiresWetFreeze = 1u << 4u,
	DecayFeatureBiologicalSuppress = 1u << 5u,
	DecayFeatureMycelialVeins = 1u << 6u,
};

enum DecayStampFlags : uint8_t {
	DecayStampFlagNone = 0u,
	DecayStampFlagNucleatedFromDent = 1u << 0u,
	DecayStampFlagDynamicCatalyst = 1u << 1u,
	DecayStampFlagActiveEmissive = 1u << 2u,
	DecayStampFlagFrozenAge = 1u << 3u,
};

enum DecayEvalFeatureBits : uint32_t {
	DecayEvalFlagNone = 0u,
	DecayEvalFlagEnableEmissive = 1u << 0u,
	DecayEvalFlagEnablePerforation = 1u << 1u,
	DecayEvalFlagEnableBiofilmFriction = 1u << 2u,
	DecayEvalFlagDefaultAll =
		DecayEvalFlagEnableEmissive | DecayEvalFlagEnablePerforation | DecayEvalFlagEnableBiofilmFriction,
};

// Exact 128-byte (1 Apple Silicon cache line) physical mechanism descriptor.
// 48 built-ins = 6,144 B (6 KiB) total GPU LUT; custom mechanisms append seamlessly.
struct DecayMechanismDescGpu {
	// Block 0 (0..15): Identity & Avrami kinetics
	uint32_t mechanismId ORRA_DECAY_INIT( 0u );
	uint32_t familyProfileFlags ORRA_DECAY_INIT( 0u ); // [0..7]=family, [8..15]=profile, [16..23]=emissiveMode,
													   // [24..31]=featureFlags
	float baseRatePerDay ORRA_DECAY_INIT( 0.05f );
	float avramiExponent ORRA_DECAY_INIT( 1.2f );

	// Block 1 (16..31): Environmental catalyst weights & spatial/thermal scale
	uint32_t catalystWeights03Q6 ORRA_DECAY_INIT( 0u ); // [0]=wet, [1]=salt, [2]=acid, [3]=thermal in [0..4]
	uint32_t
		catalystWeights47Q6 ORRA_DECAY_INIT( 0u ); // [0]=freezeThaw, [1]=uv, [2]=bioShade, [3]=coatingBreach
	float activationTempC ORRA_DECAY_INIT( 20.0f );
	float featureSpatialFreq ORRA_DECAY_INIT( 20.0f ); // cycles per meter

	// Block 2 (32..47): Signed displacement, crack/curl & stratigraphy (mm)
	float signedDispMinMm ORRA_DECAY_INIT( 0.0f );
	float signedDispMaxMm ORRA_DECAY_INIT( 0.0f );
	float crackOrCurlDepthMm ORRA_DECAY_INIT( 0.0f );
	float exposedStratumDepthMm ORRA_DECAY_INIT( 0.0f );

	// Block 3 (48..63): Structural fracture Kt, AO, friction & liquid exudate
	float fractureKtGain ORRA_DECAY_INIT( 0.0f );
	float cavityAoStrength ORRA_DECAY_INIT( 0.0f );
	float frictionMultiplier ORRA_DECAY_INIT( 1.0f );
	float liquidExudateRate ORRA_DECAY_INIT( 0.0f );

	// Block 4 (64..79): Albedo Kubelka-Munk tint & coverage
	float albedoTintR ORRA_DECAY_INIT( 0.5f );
	float albedoTintG ORRA_DECAY_INIT( 0.5f );
	float albedoTintB ORRA_DECAY_INIT( 0.5f );
	float albedoBlendMax ORRA_DECAY_INIT( 0.5f );

	// Block 5 (80..95): Micro-BRDF physical deltas
	float roughnessDelta ORRA_DECAY_INIT( 0.0f );
	float metallicDelta ORRA_DECAY_INIT( 0.0f );
	float porosityDelta ORRA_DECAY_INIT( 0.0f );
	float anisotropyDelta ORRA_DECAY_INIT( 0.0f );

	// Block 6 (96..111): Thin-film Airy interference, sheen, clearcoat, perforation, glint
	float thinFilmMinNm ORRA_DECAY_INIT( 0.0f );
	float thinFilmMaxNm ORRA_DECAY_INIT( 0.0f );
	float thinFilmIor ORRA_DECAY_INIT( 1.5f );
	uint32_t sheenClearcoatPerfGlintPacked ORRA_DECAY_INIT( 0u );

	// Block 7 (112..127): Linear HDR emissive radiance & subsurface scatter tint
	float emissiveR ORRA_DECAY_INIT( 0.0f );
	float emissiveG ORRA_DECAY_INIT( 0.0f );
	float emissiveB ORRA_DECAY_INIT( 0.0f );
	uint32_t subsurfaceTintRgbAndStrength ORRA_DECAY_INIT( 0u );
};
static_assert( sizeof( DecayMechanismDescGpu ) == 128, "DecayMechanismDescGpu MUST be exactly 128 bytes" );

// Exact 48-byte spatial decay zone stamp (zero wasted padding, CPU<->GPU identical).
struct SurfaceDecayStampGpu {
	float posX ORRA_DECAY_INIT( 0.0f );
	float posY ORRA_DECAY_INIT( 0.0f );
	float posZ ORRA_DECAY_INIT( 0.0f );
	float radiusM ORRA_DECAY_INIT( 0.25f );

	uint32_t octNormalTangent ORRA_DECAY_INIT( 0u ); // [0..11]=octX, [12..23]=octY, [24..31]=tangentAngle
	uint32_t
		mechanismAndFlags ORRA_DECAY_INIT( 0u ); // [0..15]=mechanismId, [16..23]=familyId, [24..31]=stampFlags
	float ageSec ORRA_DECAY_INIT( 0.0f );
	float intensity01 ORRA_DECAY_INIT( 1.0f );

	uint32_t catalystPacked ORRA_DECAY_INIT( 0u ); // 4xUNORM8: wetness, salinity, acidity, thermalNorm
	uint32_t envPacked ORRA_DECAY_INIT( 0u );	   // 4xUNORM8: freezeThawNorm, uv, bioShade, coatingBreach
	uint32_t seedAndAspect ORRA_DECAY_INIT( 0x01000000u ); // [0..15]=seed16, [16..31]=anisotropyAspect Q8.8
	float stageProgress01 ORRA_DECAY_INIT( 0.0f );		   // Cached irreversible Avrami progress [0..1]
};
static_assert( sizeof( SurfaceDecayStampGpu ) == 48, "SurfaceDecayStampGpu MUST be exactly 48 bytes" );

// Exact 32-byte live environmental catalyst block populated from fluid/dent/thermo buses.
struct DecayEnvironmentCatalyst {
	float wetness01 ORRA_DECAY_INIT( 0.0f );
	float salinity01 ORRA_DECAY_INIT( 0.0f );
	float acidity01 ORRA_DECAY_INIT( 0.0f );
	float temperatureC ORRA_DECAY_INIT( 20.0f );
	float freezeThawCycles ORRA_DECAY_INIT( 0.0f );
	float uvExposure01 ORRA_DECAY_INIT( 0.0f );
	float shadeMoisture01 ORRA_DECAY_INIT( 0.0f );
	float coatingBreach01 ORRA_DECAY_INIT( 0.0f );
};
static_assert( sizeof( DecayEnvironmentCatalyst ) == 32, "DecayEnvironmentCatalyst MUST be exactly 32 bytes" );

// Exact 96-byte fused vertex/texel evaluation output across geometry, shader BRDF, and physics.
struct DecayDeformationEval {
	// Geometry & structural fracture coupling (32 B)
	float displacementMm ORRA_DECAY_INIT( 0.0f );
	float perturbedNormalX ORRA_DECAY_INIT( 0.0f );
	float perturbedNormalY ORRA_DECAY_INIT( 0.0f );
	float perturbedNormalZ ORRA_DECAY_INIT( 1.0f );
	float crackDepthMm ORRA_DECAY_INIT( 0.0f );
	float curlLiftMm ORRA_DECAY_INIT( 0.0f );
	float exposedStratumDepthMm ORRA_DECAY_INIT( 0.0f );
	float structuralKtMultiplier ORRA_DECAY_INIT( 1.0f );

	// Optical BRDF & thin-film interference (32 B)
	float albedoTintR ORRA_DECAY_INIT( 1.0f );
	float albedoTintG ORRA_DECAY_INIT( 1.0f );
	float albedoTintB ORRA_DECAY_INIT( 1.0f );
	float albedoBlend01 ORRA_DECAY_INIT( 0.0f );
	float roughnessDelta ORRA_DECAY_INIT( 0.0f );
	float metallicDelta ORRA_DECAY_INIT( 0.0f );
	float thinFilmNm ORRA_DECAY_INIT( 0.0f );
	float thinFilmIor ORRA_DECAY_INIT( 1.5f );

	// Lighting, emissive GI radiance, physics coupling & packed secondary BRDF (32 B)
	float emissiveR ORRA_DECAY_INIT( 0.0f );
	float emissiveG ORRA_DECAY_INIT( 0.0f );
	float emissiveB ORRA_DECAY_INIT( 0.0f );
	float frictionMultiplier ORRA_DECAY_INIT( 1.0f );
	float liquidExudateRate ORRA_DECAY_INIT( 0.0f );
	uint32_t
		microBrdfPacked ORRA_DECAY_INIT( 0u ); // [0]=porosityDelta, [1]=anisoDelta, [2]=sheen, [3]=clearcoat
	uint32_t subsurfacePerfPacked ORRA_DECAY_INIT( 0u ); // [0..2]=sssTintRGB, [3]=perforationCutout01
	uint32_t aoGlintDominantPacked ORRA_DECAY_INIT(
		0xFFFF00FFu ); // [0]=cavityAoFactor, [1]=specularGlintBoost, [2..3]=dominantMechanismId
};
static_assert( sizeof( DecayDeformationEval ) == 96, "DecayDeformationEval MUST be exactly 96 bytes" );

// Exact 32-byte 3D vertex/surface query input.
struct DecayQueryInput {
	float posX ORRA_DECAY_INIT( 0.0f );
	float posY ORRA_DECAY_INIT( 0.0f );
	float posZ ORRA_DECAY_INIT( 0.0f );
	float baseStratumDepthMm ORRA_DECAY_INIT( 0.0f );
	float normalX ORRA_DECAY_INIT( 0.0f );
	float normalY ORRA_DECAY_INIT( 0.0f );
	float normalZ ORRA_DECAY_INIT( 1.0f );
	float spatialScale ORRA_DECAY_INIT( 1.0f );
};
static_assert( sizeof( DecayQueryInput ) == 32, "DecayQueryInput MUST be exactly 32 bytes" );

// Exact 32-byte uniform block for batch vertex/point evaluation.
struct DecayEvalParams {
	uint32_t sampleCount ORRA_DECAY_INIT( 0u );
	uint32_t stampCount ORRA_DECAY_INIT( 0u );
	uint32_t mechanismCount ORRA_DECAY_INIT( kDecayBuiltInMechanismCount );
	uint32_t featureFlags ORRA_DECAY_INIT( DecayEvalFlagDefaultAll );
	float maxDisplacementMm ORRA_DECAY_INIT( 64.0f );
	float maxStructuralKtCap ORRA_DECAY_INIT( 16.0f );
	float liveThermalNorm01 ORRA_DECAY_INIT( -1.0f ); // < 0 uses per-stamp thermal catalyst
	float liveMoisture01 ORRA_DECAY_INIT( -1.0f );	  // < 0 uses per-stamp moisture catalyst
};
static_assert( sizeof( DecayEvalParams ) == 32, "DecayEvalParams MUST be exactly 32 bytes" );

// Exact 48-byte uniform block for GPU/CPU age progression dispatch.
struct DecayAdvanceParams {
	uint32_t stampCount ORRA_DECAY_INIT( 0u );
	uint32_t mechanismCount ORRA_DECAY_INIT( kDecayBuiltInMechanismCount );
	float dtSec ORRA_DECAY_INIT( 0.0f );
	float timeAccelerationScale ORRA_DECAY_INIT( 1.0f );
	DecayEnvironmentCatalyst env;
};
static_assert( sizeof( DecayAdvanceParams ) == 48, "DecayAdvanceParams MUST be exactly 48 bytes" );

// Exact 80-byte uniform block for baking 3 compact RGBA16F surface decay atlas textures.
struct DecayAtlasBakeParams {
	uint32_t width ORRA_DECAY_INIT( 256u );
	uint32_t height ORRA_DECAY_INIT( 256u );
	uint32_t stampCount ORRA_DECAY_INIT( 0u );
	uint32_t mechanismCount ORRA_DECAY_INIT( kDecayBuiltInMechanismCount );
	float originX ORRA_DECAY_INIT( 0.0f );
	float originY ORRA_DECAY_INIT( 0.0f );
	float originZ ORRA_DECAY_INIT( 0.0f );
	float baseStratumDepthMm ORRA_DECAY_INIT( 0.0f );
	float axisUX ORRA_DECAY_INIT( 1.0f );
	float axisUY ORRA_DECAY_INIT( 0.0f );
	float axisUZ ORRA_DECAY_INIT( 0.0f );
	float spanUM ORRA_DECAY_INIT( 1.0f );
	float axisVX ORRA_DECAY_INIT( 0.0f );
	float axisVY ORRA_DECAY_INIT( 1.0f );
	float axisVZ ORRA_DECAY_INIT( 0.0f );
	float spanVM ORRA_DECAY_INIT( 1.0f );
	float maxDisplacementMm ORRA_DECAY_INIT( 64.0f );
	float maxStructuralKtCap ORRA_DECAY_INIT( 16.0f );
	uint32_t featureFlags ORRA_DECAY_INIT( DecayEvalFlagDefaultAll );
	float liveMoistureOrNeg ORRA_DECAY_INIT( -1.0f );
};
static_assert( sizeof( DecayAtlasBakeParams ) == 80, "DecayAtlasBakeParams MUST be exactly 80 bytes" );

namespace decay_detail {

inline float dAbs( float x ) ORRA_DECAY_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::abs( x );
#else
	return std::abs( x );
#endif
}

inline float dMin( float a, float b ) ORRA_DECAY_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float dMax( float a, float b ) ORRA_DECAY_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float dDiv( float a, float b ) ORRA_DECAY_NOEXCEPT {
#if defined( __METAL_VERSION__ ) && defined( __HAVE_DIVIDE__ )
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

// Explicit IEEE-754 single-rounded FMA so ARM64 Clang (-ffp-contract=on) and
// Metal (-fmetal-math-mode=safe / -ffp-contract=off) round identically.
inline float dFma( float a, float b, float c ) ORRA_DECAY_NOEXCEPT {
#if defined( __METAL_VERSION__ ) && defined( __HAVE_FMA__ )
	return metal::precise::fma( a, b, c );
#elif defined( __METAL_VERSION__ )
	return metal::fma( a, b, c );
#else
	return std::fma( a, b, c );
#endif
}

inline float dClamp( float x, float lo, float hi ) ORRA_DECAY_NOEXCEPT {
	return dMin( hi, dMax( lo, x ) );
}

inline float dSaturate( float x ) ORRA_DECAY_NOEXCEPT {
	return dClamp( x, 0.0f, 1.0f );
}

inline float dSqrt( float x ) ORRA_DECAY_NOEXCEPT {
	const float v = dMax( 0.0f, x );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( v );
#else
	return std::sqrt( v );
#endif
}

inline float dFloor( float x ) ORRA_DECAY_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::floor( x );
#else
	return std::floor( x );
#endif
}

inline float dRound( float x ) ORRA_DECAY_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::rint( x );
#else
	return std::nearbyint( x );
#endif
}

inline uint32_t dFloatToBits( float x ) ORRA_DECAY_NOEXCEPT {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( x );
#else
	return std::bit_cast<uint32_t>( x );
#endif
}

inline float dBitsToFloat( uint32_t u ) ORRA_DECAY_NOEXCEPT {
#ifdef __METAL_VERSION__
	return as_type<float>( u );
#else
	return std::bit_cast<float>( u );
#endif
}

// Pure IEEE-754 Cody-Waite + minimax FMA transcendentals: <1-2 ULP accurate and
// 0-ULP bit-identical between ARM64 C++20 and Apple Silicon Metal 3.1.
inline void dSinCosPoly( float x, ORRA_DECAY_THREAD float& outS,
						 ORRA_DECAY_THREAD float& outC ) ORRA_DECAY_NOEXCEPT {
	const float kf = dFloor( dFma( x, 0.6366197723675814f, 0.5f ) );
	const uint32_t q = static_cast<uint32_t>( static_cast<int32_t>( kf ) ) & 3u;
	const float r = dFma( -kf, 7.549789948768648e-8f, dFma( -kf, 1.5707962512969970703125f, x ) );
	const float r2 = r * r;
	float sp = dFma( r2, 2.755731922398589e-6f, -1.984126984126984e-4f );
	sp = dFma( r2, sp, 8.333333333333333e-3f );
	sp = dFma( r2, sp, -1.6666666666666666e-1f );
	const float s = dFma( r * r2, sp, r );

	float cp = dFma( r2, 2.480158730158730e-5f, -1.388888888888889e-3f );
	cp = dFma( r2, cp, 4.1666666666666664e-2f );
	cp = dFma( r2, cp, -0.5f );
	const float c = dFma( r2, cp, 1.0f );

	if ( q == 0u ) {
		outS = s;
		outC = c;
	} else if ( q == 1u ) {
		outS = c;
		outC = -s;
	} else if ( q == 2u ) {
		outS = -s;
		outC = -c;
	} else {
		outS = -c;
		outC = s;
	}
}

inline float dSin( float x ) ORRA_DECAY_NOEXCEPT {
	float s = 0.0f;
	float c = 0.0f;
	dSinCosPoly( x, s, c );
	return s;
}

inline float dCos( float x ) ORRA_DECAY_NOEXCEPT {
	float s = 0.0f;
	float c = 0.0f;
	dSinCosPoly( x, s, c );
	return c;
}

inline float dExp2( float x ) ORRA_DECAY_NOEXCEPT {
	const float c = dClamp( x, -120.0f, 120.0f );
	const float kf = dFloor( c + 0.5f );
	const int32_t k = static_cast<int32_t>( kf );
	const float r = ( c - kf ) * 0.6931471805599453f;
	float p = dFma( r, 1.388888888888889e-3f, 8.333333333333333e-3f );
	p = dFma( r, p, 4.1666666666666664e-2f );
	p = dFma( r, p, 1.6666666666666666e-1f );
	p = dFma( r, p, 0.5f );
	p = dFma( r, p, 1.0f );
	p = dFma( r, p, 1.0f );
	const float scale = dBitsToFloat( static_cast<uint32_t>( k + 127 ) << 23u );
	return p * scale;
}

inline float dExp( float x ) ORRA_DECAY_NOEXCEPT {
	const float c = dClamp( x, -60.0f, 40.0f );
	const float kf = dFloor( dFma( c, 1.4426950408889634f, 0.5f ) );
	const int32_t k = static_cast<int32_t>( kf );
	const float r = dFma( -kf, 1.428606765330187e-6f, dFma( -kf, 0.693145751953125f, c ) );
	float p = dFma( r, 1.388888888888889e-3f, 8.333333333333333e-3f );
	p = dFma( r, p, 4.1666666666666664e-2f );
	p = dFma( r, p, 1.6666666666666666e-1f );
	p = dFma( r, p, 0.5f );
	p = dFma( r, p, 1.0f );
	p = dFma( r, p, 1.0f );
	const float scale = dBitsToFloat( static_cast<uint32_t>( k + 127 ) << 23u );
	return p * scale;
}

inline float dLog2Pos( float x ) ORRA_DECAY_NOEXCEPT {
	const float v = dMax( 1e-12f, x );
	const uint32_t u = dFloatToBits( v );
	int32_t e = static_cast<int32_t>( ( u >> 23u ) & 0xFFu ) - 127;
	float m = dBitsToFloat( ( u & 0x007FFFFFu ) | 0x3F800000u );
	if ( m > 1.4142135623730951f ) {
		m *= 0.5f;
		e += 1;
	}
	const float t = dDiv( m - 1.0f, m + 1.0f );
	const float t2 = t * t;
	float p = dFma( t2, 1.0f / 9.0f, 1.0f / 7.0f );
	p = dFma( t2, p, 1.0f / 5.0f );
	p = dFma( t2, p, 1.0f / 3.0f );
	p = dFma( t2, p, 1.0f );
	const float lnM = ( 2.0f * t ) * p;
	return dFma( lnM, 1.4426950408889634f, static_cast<float>( e ) );
}

inline float dLogPos( float x ) ORRA_DECAY_NOEXCEPT {
	return dLog2Pos( x ) * 0.6931471805599453f;
}

inline float dPowPos( float x, float y ) ORRA_DECAY_NOEXCEPT {
	if ( x <= 1e-12f ) {
		return 0.0f;
	}
	return dExp2( y * dLog2Pos( x ) );
}

inline float dSmoothstep( float e0, float e1, float x ) ORRA_DECAY_NOEXCEPT {
	const float diff = e1 - e0;
	if ( dAbs( diff ) < 1e-6f ) {
		return ( x >= e1 ) ? 1.0f : 0.0f;
	}
	const float t = dSaturate( dDiv( x - e0, diff ) );
	return t * t * dFma( -2.0f, t, 3.0f );
}

inline float dLerp( float a, float b, float t ) ORRA_DECAY_NOEXCEPT {
	return dFma( b - a, t, a );
}

inline float dDot3( DecayF3 a, DecayF3 b ) ORRA_DECAY_NOEXCEPT {
	return dFma( a.z, b.z, dFma( a.y, b.y, a.x * b.x ) );
}

inline DecayF3 dCross3( DecayF3 a, DecayF3 b ) ORRA_DECAY_NOEXCEPT {
	return DecayF3{ dFma( a.y, b.z, -( a.z * b.y ) ), dFma( a.z, b.x, -( a.x * b.z ) ),
					dFma( a.x, b.y, -( a.y * b.x ) ) };
}

inline DecayF3 dNormalize3( DecayF3 v ) ORRA_DECAY_NOEXCEPT {
	const float len = dSqrt( dDot3( v, v ) );
	if ( len > 1e-7f ) {
		const float inv = dDiv( 1.0f, len );
		return DecayF3{ v.x * inv, v.y * inv, v.z * inv };
	}
	return DecayF3{ 0.0f, 0.0f, 1.0f };
}

inline uint32_t packUnorm8( float x ) ORRA_DECAY_NOEXCEPT {
	return uint32_t( dClamp( dRound( dSaturate( x ) * 255.0f ), 0.0f, 255.0f ) );
}

inline float unpackUnorm8( uint32_t word, uint32_t byteIdx ) ORRA_DECAY_NOEXCEPT {
	return float( ( word >> ( byteIdx * 8u ) ) & 0xFFu ) * ( 1.0f / 255.0f );
}

inline uint32_t packRange8( float x, float lo, float span ) ORRA_DECAY_NOEXCEPT {
	return packUnorm8( dDiv( x - lo, dMax( 1e-6f, span ) ) );
}

inline float unpackRange8( uint32_t word, uint32_t byteIdx, float lo, float span ) ORRA_DECAY_NOEXCEPT {
	return dFma( unpackUnorm8( word, byteIdx ), span, lo );
}

inline uint32_t pack4Bytes( uint32_t b0, uint32_t b1, uint32_t b2, uint32_t b3 ) ORRA_DECAY_NOEXCEPT {
	return ( b0 & 0xFFu ) | ( ( b1 & 0xFFu ) << 8u ) | ( ( b2 & 0xFFu ) << 16u ) | ( ( b3 & 0xFFu ) << 24u );
}

// Pure integer PCG-style hash — bit-exact between ARM64 CPU and Apple Silicon GPU.
inline uint32_t hashU32( uint32_t x ) ORRA_DECAY_NOEXCEPT {
	x ^= x >> 16u;
	x *= 0x7feb352du;
	x ^= x >> 15u;
	x *= 0x846ca68bu;
	x ^= x >> 16u;
	return x;
}

inline float hash2ToFloat01( int32_t ix, int32_t iy, uint32_t seed ) ORRA_DECAY_NOEXCEPT {
	const uint32_t h =
		hashU32( ( static_cast<uint32_t>( ix ) * 0x9e3779b1u ) ^ ( static_cast<uint32_t>( iy ) * 0x85ebca77u ) ^
				 ( seed * 0xc2b2ae3du + 0x27d4eb2fu ) );
	return float( h & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

inline DecayF2 hash2ToVec2( int32_t ix, int32_t iy, uint32_t seed ) ORRA_DECAY_NOEXCEPT {
	const uint32_t h0 = hashU32( ( static_cast<uint32_t>( ix ) * 0x9e3779b1u ) ^
								 ( static_cast<uint32_t>( iy ) * 0x85ebca77u ) ^ seed );
	const uint32_t h1 = hashU32( h0 ^ 0x165667b1u );
	return DecayF2{ float( h0 & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f ),
					float( h1 & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f ) };
}

inline float valueNoise2D( float x, float y, uint32_t seed ) ORRA_DECAY_NOEXCEPT {
	const float fx = dFloor( x );
	const float fy = dFloor( y );
	const int32_t ix = static_cast<int32_t>( fx );
	const int32_t iy = static_cast<int32_t>( fy );
	const float tx = x - fx;
	const float ty = y - fy;
	const float ux = tx * tx * dFma( -2.0f, tx, 3.0f );
	const float uy = ty * ty * dFma( -2.0f, ty, 3.0f );

	const float v00 = hash2ToFloat01( ix, iy, seed );
	const float v10 = hash2ToFloat01( ix + 1, iy, seed );
	const float v01 = hash2ToFloat01( ix, iy + 1, seed );
	const float v11 = hash2ToFloat01( ix + 1, iy + 1, seed );
	return dLerp( dLerp( v00, v10, ux ), dLerp( v01, v11, ux ), uy );
}

inline float fbm2D( float x, float y, uint32_t seed ) ORRA_DECAY_NOEXCEPT {
	const float n0 = valueNoise2D( x, y, seed );
	const float n1 = valueNoise2D( dFma( x, 2.03f, 11.7f ), dFma( y, 2.03f, -5.3f ), seed + 17u );
	const float n2 = valueNoise2D( dFma( x, 4.11f, -3.1f ), dFma( y, 4.11f, 9.2f ), seed + 53u );
	return dFma( n2, 0.14f, dFma( n1, 0.29f, n0 * 0.57f ) );
}

struct VoronoiSample {
	float f1;		// Nearest feature center distance
	float f2;		// Second-nearest feature center distance
	float edgeDist; // f2 - f1 (0 right on polygonal boundary)
	float cellId;	// Deterministic per-cell [0..1)
};

inline VoronoiSample voronoi2D( float x, float y, uint32_t seed ) ORRA_DECAY_NOEXCEPT {
	const float fx = dFloor( x );
	const float fy = dFloor( y );
	const int32_t baseX = static_cast<int32_t>( fx );
	const int32_t baseY = static_cast<int32_t>( fy );
	const float localX = x - fx;
	const float localY = y - fy;

	float d1 = 1e9f;
	float d2 = 1e9f;
	float bestId = 0.0f;

	for ( int32_t dy = -1; dy <= 1; ++dy ) {
		for ( int32_t dx = -1; dx <= 1; ++dx ) {
			const DecayF2 j = hash2ToVec2( baseX + dx, baseY + dy, seed );
			const float px = dFma( 0.72f, j.x, float( dx ) + 0.14f ) - localX;
			const float py = dFma( 0.72f, j.y, float( dy ) + 0.14f ) - localY;
			const float distSq = dFma( py, py, px * px );
			if ( distSq < d1 ) {
				d2 = d1;
				d1 = distSq;
				bestId = j.x;
			} else if ( distSq < d2 ) {
				d2 = distSq;
			}
		}
	}

	VoronoiSample out{};
	out.f1 = dSqrt( d1 );
	out.f2 = dSqrt( d2 );
	out.edgeDist = dMax( 0.0f, out.f2 - out.f1 );
	out.cellId = bestId;
	return out;
}

inline DecayF3 buildRefTangent( DecayF3 n ) ORRA_DECAY_NOEXCEPT {
	const DecayF3 ref = ( dAbs( n.z ) < 0.9f ) ? DecayF3{ 0.0f, 0.0f, 1.0f } : DecayF3{ 1.0f, 0.0f, 0.0f };
	return dNormalize3( dCross3( ref, n ) );
}

inline uint32_t encodeOctNormalTangent( DecayF3 normal, float tangentAngleRad ) ORRA_DECAY_NOEXCEPT {
	const DecayF3 n = dNormalize3( normal );
	const float invL1 = dDiv( 1.0f, dMax( 1e-7f, dAbs( n.x ) + dAbs( n.y ) + dAbs( n.z ) ) );
	float ox = n.x * invL1;
	float oy = n.y * invL1;
	if ( n.z < 0.0f ) {
		const float sx = ( ox >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( oy >= 0.0f ) ? 1.0f : -1.0f;
		const float tx = ( 1.0f - dAbs( oy ) ) * sx;
		const float ty = ( 1.0f - dAbs( ox ) ) * sy;
		ox = tx;
		oy = ty;
	}
	const int32_t qx = static_cast<int32_t>( dClamp( dRound( ox * 2047.0f ), -2047.0f, 2047.0f ) );
	const int32_t qy = static_cast<int32_t>( dClamp( dRound( oy * 2047.0f ), -2047.0f, 2047.0f ) );
	const uint32_t ux = static_cast<uint32_t>( qx + 2048 ) & 0xFFFu;
	const uint32_t uy = static_cast<uint32_t>( qy + 2048 ) & 0xFFFu;
	float wrapped = dFma( -dFloor( dDiv( tangentAngleRad, kDecayTwoPi ) ), kDecayTwoPi, tangentAngleRad );
	const uint32_t ua = packUnorm8( dDiv( wrapped, kDecayTwoPi ) );
	return ux | ( uy << 12u ) | ( ua << 24u );
}

inline void decodeOctNormalTangent( uint32_t packed, ORRA_DECAY_THREAD DecayF3& outN,
									ORRA_DECAY_THREAD DecayF3& outT,
									ORRA_DECAY_THREAD DecayF3& outB ) ORRA_DECAY_NOEXCEPT {
	const int32_t qx = static_cast<int32_t>( packed & 0xFFFu ) - 2048;
	const int32_t qy = static_cast<int32_t>( ( packed >> 12u ) & 0xFFFu ) - 2048;
	const float ox = dClamp( float( qx ) * ( 1.0f / 2047.0f ), -1.0f, 1.0f );
	const float oy = dClamp( float( qy ) * ( 1.0f / 2047.0f ), -1.0f, 1.0f );
	const float nz = 1.0f - dAbs( ox ) - dAbs( oy );
	float nx = ox;
	float ny = oy;
	if ( nz < 0.0f ) {
		const float sx = ( ox >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( oy >= 0.0f ) ? 1.0f : -1.0f;
		nx = ( 1.0f - dAbs( oy ) ) * sx;
		ny = ( 1.0f - dAbs( ox ) ) * sy;
	}
	outN = dNormalize3( DecayF3{ nx, ny, nz } );
	const DecayF3 t0 = buildRefTangent( outN );
	const DecayF3 b0 = dNormalize3( dCross3( outN, t0 ) );
	const float ang = float( ( packed >> 24u ) & 0xFFu ) * ( kDecayTwoPi / 255.0f );
	const float c = dCos( ang );
	const float s = dSin( ang );
	outT = dNormalize3(
		DecayF3{ dFma( b0.x, s, t0.x * c ), dFma( b0.y, s, t0.y * c ), dFma( b0.z, s, t0.z * c ) } );
	outB = dNormalize3( dCross3( outN, outT ) );
}

} // namespace decay_detail

// ============================================================================
// Descriptor & Stamp Packing / Unpacking Helpers
// ============================================================================

ORRA_DECAY_NODISCARD inline uint32_t packDecayFamilyProfileFlags( DecayFamilyKind family,
																  DecayGeometryProfile profile,
																  DecayEmissiveMode emissiveMode,
																  uint8_t featureFlags ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::pack4Bytes( uint32_t( family ), uint32_t( profile ), uint32_t( emissiveMode ),
									 uint32_t( featureFlags ) );
}

ORRA_DECAY_NODISCARD inline uint8_t decayDescFamily( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return uint8_t( m.familyProfileFlags & 0xFFu );
}

ORRA_DECAY_NODISCARD inline DecayGeometryProfile
decayDescProfile( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return DecayGeometryProfile( ( m.familyProfileFlags >> 8u ) & 0xFFu );
}

ORRA_DECAY_NODISCARD inline DecayEmissiveMode
decayDescEmissiveMode( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return DecayEmissiveMode( ( m.familyProfileFlags >> 16u ) & 0xFFu );
}

ORRA_DECAY_NODISCARD inline uint8_t decayDescFeatureFlags( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return uint8_t( ( m.familyProfileFlags >> 24u ) & 0xFFu );
}

ORRA_DECAY_NODISCARD inline uint32_t packDecayCatalystWeights4( float w0, float w1, float w2,
																float w3 ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::pack4Bytes( decay_detail::packRange8( w0, 0.0f, kDecayCatalystWeightMax ),
									 decay_detail::packRange8( w1, 0.0f, kDecayCatalystWeightMax ),
									 decay_detail::packRange8( w2, 0.0f, kDecayCatalystWeightMax ),
									 decay_detail::packRange8( w3, 0.0f, kDecayCatalystWeightMax ) );
}

ORRA_DECAY_NODISCARD inline float unpackDecayCatalystWeight( uint32_t packed,
															 uint32_t idx ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackRange8( packed, idx, 0.0f, kDecayCatalystWeightMax );
}

ORRA_DECAY_NODISCARD inline uint32_t packDecaySheenCoatPerfGlint( float sheen01, float clearcoatDelta,
																  float perforationMax01,
																  float glintBoost ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::pack4Bytes( decay_detail::packUnorm8( sheen01 ),
									 decay_detail::packRange8( clearcoatDelta, -1.0f, 2.0f ),
									 decay_detail::packUnorm8( perforationMax01 ),
									 decay_detail::packRange8( glintBoost, 0.0f, kDecayGlintBoostMax ) );
}

ORRA_DECAY_NODISCARD inline uint32_t packDecaySubsurfaceTint( float r, float g, float b,
															  float strength01 ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::pack4Bytes( decay_detail::packUnorm8( r ), decay_detail::packUnorm8( g ),
									 decay_detail::packUnorm8( b ), decay_detail::packUnorm8( strength01 ) );
}

ORRA_DECAY_NODISCARD inline float decayDescSheen( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackUnorm8( m.sheenClearcoatPerfGlintPacked, 0u );
}

ORRA_DECAY_NODISCARD inline float decayDescClearcoatDelta( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackRange8( m.sheenClearcoatPerfGlintPacked, 1u, -1.0f, 2.0f );
}

ORRA_DECAY_NODISCARD inline float decayDescPerforationMax( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackUnorm8( m.sheenClearcoatPerfGlintPacked, 2u );
}

ORRA_DECAY_NODISCARD inline float decayDescGlintBoost( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackRange8( m.sheenClearcoatPerfGlintPacked, 3u, 0.0f, kDecayGlintBoostMax );
}

ORRA_DECAY_NODISCARD inline DecayF4 decayDescSubsurfaceTint( DecayMechanismDescGpu m ) ORRA_DECAY_NOEXCEPT {
	return DecayF4{ decay_detail::unpackUnorm8( m.subsurfaceTintRgbAndStrength, 0u ),
					decay_detail::unpackUnorm8( m.subsurfaceTintRgbAndStrength, 1u ),
					decay_detail::unpackUnorm8( m.subsurfaceTintRgbAndStrength, 2u ),
					decay_detail::unpackUnorm8( m.subsurfaceTintRgbAndStrength, 3u ) };
}

ORRA_DECAY_NODISCARD inline uint32_t packStampCatalyst03( DecayEnvironmentCatalyst env ) ORRA_DECAY_NOEXCEPT {
	const float thermalNorm = decay_detail::dDiv( env.temperatureC - kDecayTempPackMinC, kDecayTempPackSpanC );
	return decay_detail::pack4Bytes(
		decay_detail::packUnorm8( env.wetness01 ), decay_detail::packUnorm8( env.salinity01 ),
		decay_detail::packUnorm8( env.acidity01 ), decay_detail::packUnorm8( thermalNorm ) );
}

ORRA_DECAY_NODISCARD inline uint32_t packStampEnv47( DecayEnvironmentCatalyst env ) ORRA_DECAY_NOEXCEPT {
	const float freezeNorm = decay_detail::dDiv( env.freezeThawCycles, kDecayFreezeCyclePackMax );
	return decay_detail::pack4Bytes(
		decay_detail::packUnorm8( freezeNorm ), decay_detail::packUnorm8( env.uvExposure01 ),
		decay_detail::packUnorm8( env.shadeMoisture01 ), decay_detail::packUnorm8( env.coatingBreach01 ) );
}

ORRA_DECAY_NODISCARD inline DecayEnvironmentCatalyst
unpackStampCatalyst( SurfaceDecayStampGpu st ) ORRA_DECAY_NOEXCEPT {
	DecayEnvironmentCatalyst env{};
	env.wetness01 = decay_detail::unpackUnorm8( st.catalystPacked, 0u );
	env.salinity01 = decay_detail::unpackUnorm8( st.catalystPacked, 1u );
	env.acidity01 = decay_detail::unpackUnorm8( st.catalystPacked, 2u );
	env.temperatureC = decay_detail::dFma( decay_detail::unpackUnorm8( st.catalystPacked, 3u ),
										   kDecayTempPackSpanC, kDecayTempPackMinC );
	env.freezeThawCycles = decay_detail::unpackUnorm8( st.envPacked, 0u ) * kDecayFreezeCyclePackMax;
	env.uvExposure01 = decay_detail::unpackUnorm8( st.envPacked, 1u );
	env.shadeMoisture01 = decay_detail::unpackUnorm8( st.envPacked, 2u );
	env.coatingBreach01 = decay_detail::unpackUnorm8( st.envPacked, 3u );
	return env;
}

ORRA_DECAY_NODISCARD inline uint32_t decayStampMechanismId( SurfaceDecayStampGpu st ) ORRA_DECAY_NOEXCEPT {
	return st.mechanismAndFlags & 0xFFFFu;
}

ORRA_DECAY_NODISCARD inline uint8_t decayStampFamilyId( SurfaceDecayStampGpu st ) ORRA_DECAY_NOEXCEPT {
	return uint8_t( ( st.mechanismAndFlags >> 16u ) & 0xFFu );
}

ORRA_DECAY_NODISCARD inline uint8_t decayStampFlags( SurfaceDecayStampGpu st ) ORRA_DECAY_NOEXCEPT {
	return uint8_t( ( st.mechanismAndFlags >> 24u ) & 0xFFu );
}

ORRA_DECAY_NODISCARD inline uint32_t decayStampSeed( SurfaceDecayStampGpu st ) ORRA_DECAY_NOEXCEPT {
	return st.seedAndAspect & 0xFFFFu;
}

ORRA_DECAY_NODISCARD inline float decayStampAspect( SurfaceDecayStampGpu st ) ORRA_DECAY_NOEXCEPT {
	const uint32_t q88 = ( st.seedAndAspect >> 16u ) & 0xFFFFu;
	return decay_detail::dMax( 0.0625f, float( q88 ) * ( 1.0f / 256.0f ) );
}

// ============================================================================
// DecayDeformationEval Unpacking Accessors (Identical C++20 & Metal 3.1)
// ============================================================================

ORRA_DECAY_NODISCARD inline DecayF3 decayEvalNormal( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return DecayF3{ e.perturbedNormalX, e.perturbedNormalY, e.perturbedNormalZ };
}

ORRA_DECAY_NODISCARD inline DecayF3 decayEvalAlbedoTint( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return DecayF3{ e.albedoTintR, e.albedoTintG, e.albedoTintB };
}

ORRA_DECAY_NODISCARD inline DecayF3 decayEvalEmissive( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return DecayF3{ e.emissiveR, e.emissiveG, e.emissiveB };
}

ORRA_DECAY_NODISCARD inline float decayEvalPorosityDelta( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackRange8( e.microBrdfPacked, 0u, kDecayPorosityDeltaMin, kDecayPorosityDeltaSpan );
}

ORRA_DECAY_NODISCARD inline float decayEvalAnisotropyDelta( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackRange8( e.microBrdfPacked, 1u, -1.0f, 2.0f );
}

ORRA_DECAY_NODISCARD inline float decayEvalSheenWeight( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackUnorm8( e.microBrdfPacked, 2u );
}

ORRA_DECAY_NODISCARD inline float decayEvalClearcoatDelta( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackRange8( e.microBrdfPacked, 3u, -1.0f, 2.0f );
}

ORRA_DECAY_NODISCARD inline DecayF3 decayEvalSubsurfaceTint( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return DecayF3{ decay_detail::unpackUnorm8( e.subsurfacePerfPacked, 0u ),
					decay_detail::unpackUnorm8( e.subsurfacePerfPacked, 1u ),
					decay_detail::unpackUnorm8( e.subsurfacePerfPacked, 2u ) };
}

ORRA_DECAY_NODISCARD inline float decayEvalPerforationCutout( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackUnorm8( e.subsurfacePerfPacked, 3u );
}

ORRA_DECAY_NODISCARD inline float decayEvalCavityAo( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackUnorm8( e.aoGlintDominantPacked, 0u );
}

ORRA_DECAY_NODISCARD inline float decayEvalSpecularGlint( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return decay_detail::unpackRange8( e.aoGlintDominantPacked, 1u, 0.0f, kDecayGlintBoostMax );
}

ORRA_DECAY_NODISCARD inline uint32_t decayEvalDominantMechanism( DecayDeformationEval e ) ORRA_DECAY_NOEXCEPT {
	return ( e.aoGlintDominantPacked >> 16u ) & 0xFFFFu;
}

// ============================================================================
// Avrami-Arrhenius Progression Kinetics (Seconds -> Centuries, Irreversible)
// ============================================================================

ORRA_DECAY_NODISCARD inline float
computeDecayCatalystDrive( DecayMechanismDescGpu m, DecayEnvironmentCatalyst env ) ORRA_DECAY_NOEXCEPT {
	const float wWet = unpackDecayCatalystWeight( m.catalystWeights03Q6, 0u );
	const float wSalt = unpackDecayCatalystWeight( m.catalystWeights03Q6, 1u );
	const float wAcid = unpackDecayCatalystWeight( m.catalystWeights03Q6, 2u );
	const float wHeat = unpackDecayCatalystWeight( m.catalystWeights03Q6, 3u );
	const float wFreeze = unpackDecayCatalystWeight( m.catalystWeights47Q6, 0u );
	const float wUv = unpackDecayCatalystWeight( m.catalystWeights47Q6, 1u );
	const float wShade = unpackDecayCatalystWeight( m.catalystWeights47Q6, 2u );
	const float wBreach = unpackDecayCatalystWeight( m.catalystWeights47Q6, 3u );

	const float cWet = decay_detail::dSaturate( env.wetness01 );
	const float cSalt = decay_detail::dSaturate( env.salinity01 );
	const float cAcid = decay_detail::dSaturate( env.acidity01 );
	const float cFreeze = decay_detail::dClamp( env.freezeThawCycles * ( 1.0f / 20.0f ), 0.0f, 4.0f );
	const float cUv = decay_detail::dSaturate( env.uvExposure01 );
	const float cShade = decay_detail::dSaturate( env.shadeMoisture01 );
	const float cBreach = decay_detail::dSaturate( env.coatingBreach01 );

	float cHeat = 0.0f;
	if ( m.activationTempC > 40.0f ) {
		const float denom = decay_detail::dMax( 30.0f, m.activationTempC - 30.0f );
		cHeat = decay_detail::dClamp( decay_detail::dDiv( env.temperatureC - 30.0f, denom ), 0.0f, 2.5f );
	} else if ( m.activationTempC <= 0.0f ) {
		cHeat = decay_detail::dClamp( decay_detail::dDiv( 0.0f - env.temperatureC, 20.0f ), 0.0f, 1.8f );
	} else {
		cHeat = decay_detail::dClamp( decay_detail::dDiv( env.temperatureC + 5.0f, 55.0f ), 0.0f, 1.6f );
	}

	float freezeTerm = wFreeze * cFreeze;
	const uint8_t feats = decayDescFeatureFlags( m );
	if ( ( feats & DecayFeatureRequiresWetFreeze ) != 0u ) {
		// Pore-ice expansion requires BOTH pore water and cyclic sub-zero excursions.
		const float coldOrCycles =
			decay_detail::dClamp( decay_detail::dFma( env.freezeThawCycles, 0.12f, cHeat ), 0.0f, 2.5f );
		const float wetGate = decay_detail::dFma( 0.97f, cWet, 0.03f );
		const float coldGate = decay_detail::dFma( 0.97f, decay_detail::dSaturate( coldOrCycles ), 0.03f );
		const float coupled = decay_detail::dFma( wHeat, cHeat, decay_detail::dFma( wWet, cWet, freezeTerm ) ) *
							  wetGate * coldGate;
		const float baseFloor = 0.015f;
		const float breachMult = decay_detail::dFma( wBreach, cBreach, 1.0f );
		return decay_detail::dFma( wAcid * cAcid, 0.25f,
								   decay_detail::dFma( wSalt * cSalt, wetGate, baseFloor + coupled ) ) *
			   breachMult;
	}

	float weighted = decay_detail::dFma(
		wShade, cShade,
		decay_detail::dFma(
			wUv, cUv,
			decay_detail::dFma(
				wHeat, cHeat,
				decay_detail::dFma(
					wAcid, cAcid,
					decay_detail::dFma( wSalt, cSalt, decay_detail::dFma( wWet, cWet, freezeTerm ) ) ) ) ) );

	if ( ( feats & DecayFeatureBiologicalSuppress ) != 0u ) {
		// Living colonies stall under extreme heat/freezing or intense drying UV unless moist.
		const float tempGate = decay_detail::dSmoothstep( -5.0f, 4.0f, env.temperatureC ) *
							   ( 1.0f - decay_detail::dSmoothstep( 44.0f, 65.0f, env.temperatureC ) );
		const float moistGate = decay_detail::dFma( 0.96f, decay_detail::dMax( cWet, cShade ), 0.04f );
		const float uvDamp =
			decay_detail::dFma( -0.55f * cUv, 1.0f - decay_detail::dSaturate( wUv * 0.5f ), 1.0f );
		weighted *= tempGate * moistGate * uvDamp;
	}

	const float baseFloor = ( m.activationTempC > 120.0f ) ? 0.004f : 0.035f;
	const float breachMult = decay_detail::dFma( wBreach, cBreach, 1.0f );
	return ( baseFloor + weighted ) * breachMult;
}

ORRA_DECAY_NODISCARD inline float computeDecayProgress01( DecayMechanismDescGpu m, float ageSec,
														  DecayEnvironmentCatalyst env ) ORRA_DECAY_NOEXCEPT {
	const float clampedAge = decay_detail::dMax( 0.0f, ageSec );
	if ( clampedAge <= 0.0f || m.baseRatePerDay <= 0.0f ) {
		return 0.0f;
	}
	const float drive = computeDecayCatalystDrive( m, env );
	const float ageDays = clampedAge * ( 1.0f / kDecaySecondsPerDay );
	const float tau = decay_detail::dClamp( m.baseRatePerDay * drive * ageDays, 0.0f, 40.0f );
	const float n = decay_detail::dClamp( m.avramiExponent, 0.4f, 3.0f );
	const float exponent = -decay_detail::dPowPos( tau, n );
	return decay_detail::dSaturate( 1.0f - decay_detail::dExp( exponent ) );
}

// Irreversible analytical Avrami step integrator: consistent across real-time dt and multi-century jumps.
inline void advanceDecayStampInPlace( ORRA_DECAY_THREAD SurfaceDecayStampGpu& stamp, DecayMechanismDescGpu m,
									  float dtSec, float timeAccelScale,
									  DecayEnvironmentCatalyst liveEnv ) ORRA_DECAY_NOEXCEPT {
	const uint8_t flags = decayStampFlags( stamp );
	if ( ( flags & DecayStampFlagFrozenAge ) != 0u || dtSec <= 0.0f || timeAccelScale <= 0.0f ) {
		return;
	}
	const float effDtSec = dtSec * timeAccelScale;
	stamp.ageSec += effDtSec;

	DecayEnvironmentCatalyst activeEnv = unpackStampCatalyst( stamp );
	if ( ( flags & DecayStampFlagDynamicCatalyst ) != 0u ) {
		// Merge live environment while preserving any permanent mechanical coating breach.
		const float preservedBreach = decay_detail::dMax( activeEnv.coatingBreach01, liveEnv.coatingBreach01 );
		activeEnv = liveEnv;
		activeEnv.coatingBreach01 = preservedBreach;
		stamp.catalystPacked = packStampCatalyst03( activeEnv );
		stamp.envPacked = packStampEnv47( activeEnv );
	}

	const float n = decay_detail::dClamp( m.avramiExponent, 0.4f, 3.0f );
	const float p0 = decay_detail::dClamp( stamp.stageProgress01, 0.0f, 0.999999f );
	float tau0 = 0.0f;
	if ( p0 > 1e-7f ) {
		const float negLog = -decay_detail::dLogPos( 1.0f - p0 );
		tau0 = decay_detail::dPowPos( negLog, decay_detail::dDiv( 1.0f, n ) );
	}
	const float drive = computeDecayCatalystDrive( m, activeEnv );
	const float dTau = m.baseRatePerDay * drive * ( effDtSec * ( 1.0f / kDecaySecondsPerDay ) );
	const float tau1 = decay_detail::dClamp( tau0 + dTau, 0.0f, 40.0f );
	const float p1 = decay_detail::dSaturate( 1.0f - decay_detail::dExp( -decay_detail::dPowPos( tau1, n ) ) );
	stamp.stageProgress01 = decay_detail::dMax( stamp.stageProgress01, p1 );
}

ORRA_DECAY_NODISCARD inline SurfaceDecayStampGpu
packSurfaceDecayStamp( DecayF3 posM, DecayF3 normal, float tangentAngleRad, float radiusM,
					   DecayMechanismDescGpu mechanism, float ageSec, float intensity01, float anisotropyAspect,
					   DecayEnvironmentCatalyst env, uint16_t seed, uint8_t stampFlags ) ORRA_DECAY_NOEXCEPT {
	SurfaceDecayStampGpu st{};
	st.posX = posM.x;
	st.posY = posM.y;
	st.posZ = posM.z;
	st.radiusM = decay_detail::dMax( 0.002f, radiusM );
	st.octNormalTangent = decay_detail::encodeOctNormalTangent( normal, tangentAngleRad );
	st.mechanismAndFlags = ( mechanism.mechanismId & 0xFFFFu ) |
						   ( uint32_t( decayDescFamily( mechanism ) ) << 16u ) |
						   ( uint32_t( stampFlags ) << 24u );
	st.ageSec = decay_detail::dMax( 0.0f, ageSec );
	st.intensity01 = decay_detail::dClamp( intensity01, 0.0f, 2.0f );
	st.catalystPacked = packStampCatalyst03( env );
	st.envPacked = packStampEnv47( env );
	const uint32_t aspectQ88 = uint32_t( decay_detail::dClamp(
		decay_detail::dRound( decay_detail::dMax( 0.0625f, anisotropyAspect ) * 256.0f ), 16.0f, 65535.0f ) );
	st.seedAndAspect = uint32_t( seed ) | ( aspectQ88 << 16u );
	st.stageProgress01 = computeDecayProgress01( mechanism, st.ageSec, env );
	return st;
}

// ============================================================================
// 10-Profile Analytical Procedural Micro-Geometry Evaluator
// ============================================================================

struct DecayProfileSample {
	float posLift01;
	float negRecess01;
	float crackMask01;
	float curlMask01;
	float stratumMask01;
	float coverage01;
	float perfMask01;
	float glintMask01;
};

ORRA_DECAY_NODISCARD inline DecayProfileSample
evaluateDecayProfileSample( DecayGeometryProfile profile, float uM, float vM, float radiusM, float aspect,
							float freqPerM, float progress01, uint32_t seed,
							uint8_t featureFlags ) ORRA_DECAY_NOEXCEPT {
	DecayProfileSample s{};
	const float invR = decay_detail::dDiv( 1.0f, decay_detail::dMax( 0.002f, radiusM ) );
	const float uNorm = decay_detail::dDiv( uM * invR, decay_detail::dMax( 0.2f, aspect ) );
	const float vNorm = vM * invR;
	const float radial = decay_detail::dSqrt( decay_detail::dFma( vNorm, vNorm, uNorm * uNorm ) );
	if ( radial >= 1.0f || progress01 <= 1e-5f ) {
		return s;
	}

	const float radialMask = decay_detail::dSmoothstep( 1.0f, 0.68f, radial );
	const float sx = decay_detail::dDiv( uM * freqPerM, decay_detail::dMax( 0.25f, aspect ) );
	const float sy = vM * freqPerM;

	switch ( profile ) {
		case DecayProfileSpallCrater: {
			// Concoidal terraced step-down crater with optional raised perimeter rim.
			const float edgeJitter =
				( decay_detail::fbm2D( sx * 0.65f, sy * 0.65f, seed + 3u ) - 0.5f ) * 0.28f;
			const float effR = radial + edgeJitter;
			const float outerStep = decay_detail::dSmoothstep( 0.86f, 0.56f, effR );
			const float innerCore = decay_detail::dSmoothstep( 0.56f, 0.22f, effR );
			const float rimBand = decay_detail::dSmoothstep( 0.58f, 0.78f, effR ) *
								  decay_detail::dSmoothstep( 1.02f, 0.82f, effR );
			const float microFracture = decay_detail::fbm2D( sx * 1.9f, sy * 1.9f, seed + 19u );
			const float depth =
				decay_detail::dSaturate( decay_detail::dFma( innerCore, 0.52f, outerStep * 0.48f ) *
										 decay_detail::dFma( 0.35f, microFracture, 0.78f ) );
			s.negRecess01 = depth * progress01;
			s.posLift01 = rimBand * decay_detail::dFma( 0.35f, microFracture, 0.65f ) * progress01;
			s.crackMask01 = decay_detail::dSaturate(
								decay_detail::dFma( innerCore, 0.45f, ( outerStep - innerCore ) * 1.4f ) ) *
							progress01;
			s.curlMask01 = rimBand * 0.35f * progress01;
			s.stratumMask01 =
				decay_detail::dSaturate( decay_detail::dFma( innerCore, 0.65f, outerStep * 0.55f ) ) *
				progress01;
			s.coverage01 = decay_detail::dSaturate( decay_detail::dMax( outerStep, rimBand ) ) * progress01;
			s.glintMask01 = rimBand * microFracture * progress01;
			break;
		}
		case DecayProfileFlakeLiftCurl: {
			// Delaminating Voronoi platelets curling outward along cell edges.
			const decay_detail::VoronoiSample v = decay_detail::voronoi2D( sx, sy, seed + 7u );
			const float crackW = decay_detail::dFma( 0.14f, progress01, 0.06f );
			const float fissure = 1.0f - decay_detail::dSmoothstep( 0.0f, crackW, v.edgeDist );
			const float curlZone = decay_detail::dSmoothstep( crackW * 0.5f, crackW * 1.5f, v.edgeDist ) *
								   ( 1.0f - decay_detail::dSmoothstep( crackW * 1.5f, 0.48f, v.edgeDist ) );
			const float cellLift = decay_detail::dFma( 0.55f, v.cellId, 0.45f );
			s.posLift01 = decay_detail::dSaturate( decay_detail::dFma( 0.72f, curlZone, 0.28f ) * cellLift ) *
						  radialMask * progress01;
			s.negRecess01 = fissure * 0.85f * radialMask * progress01;
			s.crackMask01 = fissure * radialMask * progress01;
			s.curlMask01 = decay_detail::dSaturate( curlZone * cellLift * 1.35f ) * radialMask * progress01;
			s.stratumMask01 =
				decay_detail::dSaturate( decay_detail::dFma( curlZone, 0.45f, fissure * 0.90f ) ) * radialMask *
				progress01;
			s.coverage01 = radialMask * decay_detail::dFma( 0.35f, cellLift, 0.65f ) * progress01;
			s.glintMask01 = curlZone * 0.45f * radialMask * progress01;
			break;
		}
		case DecayProfilePolygonalCrack: {
			// Polygonal V-trench drying/char/glaze cracks with curled concave tile rims.
			const decay_detail::VoronoiSample v = decay_detail::voronoi2D( sx, sy, seed + 13u );
			const float crackW = decay_detail::dFma( 0.18f, progress01, 0.05f );
			const float trench = 1.0f - decay_detail::dSmoothstep( 0.0f, crackW, v.edgeDist );
			const float tileCurl = decay_detail::dSmoothstep( crackW * 0.7f, crackW * 1.8f, v.edgeDist ) *
								   ( 1.0f - decay_detail::dSmoothstep( crackW * 1.8f, 0.52f, v.edgeDist ) );
			const float centerDish = decay_detail::dSmoothstep( 0.45f, 0.0f, v.f1 ) * 0.22f;
			s.negRecess01 = decay_detail::dSaturate( trench + centerDish ) * radialMask * progress01;
			s.posLift01 = tileCurl * decay_detail::dFma( 0.40f, v.cellId, 0.60f ) * radialMask * progress01;
			s.crackMask01 = trench * radialMask * progress01;
			s.curlMask01 = tileCurl * radialMask * progress01;
			s.stratumMask01 = decay_detail::dSaturate( decay_detail::dFma( trench, 1.15f, centerDish ) ) *
							  radialMask * progress01;
			s.coverage01 = radialMask * decay_detail::dFma( 0.42f, trench, 0.58f ) * progress01;
			s.glintMask01 =
				( ( ( featureFlags & DecayFeatureGlintCrystals ) != 0u )
					  ? decay_detail::dSaturate( decay_detail::dFma( tileCurl, 0.6f, trench * 0.9f ) )
					  : tileCurl * 0.25f ) *
				radialMask * progress01;
			break;
		}
		case DecayProfileGrainFissure: {
			// Anisotropic grain-aligned wedge checks, fibers, and pulled threads.
			const float warp =
				( decay_detail::valueNoise2D( sx * 0.35f, sy * 0.35f, seed + 23u ) - 0.5f ) * 1.4f;
			const float gx = sx * 0.22f;
			const float gy = decay_detail::dFma( sy, 1.85f, warp );
			const float ridge = decay_detail::dAbs( decay_detail::dSin( gy * kDecayPi ) );
			const float modNoise = decay_detail::fbm2D( gx, gy * 0.35f, seed + 29u );
			const float fissure = ( 1.0f - decay_detail::dSmoothstep(
											   0.0f, decay_detail::dFma( 0.22f, progress01, 0.24f ), ridge ) ) *
								  decay_detail::dSmoothstep( 0.22f, 0.72f, modNoise );
			const float fiberRidge = decay_detail::dSmoothstep( 0.55f, 0.98f, ridge ) * modNoise;
			s.negRecess01 = fissure * radialMask * progress01;
			s.posLift01 = fiberRidge * radialMask * progress01;
			s.crackMask01 = fissure * radialMask * progress01;
			s.curlMask01 = fiberRidge * 0.70f * radialMask * progress01;
			s.stratumMask01 = decay_detail::dSaturate( fissure * 1.1f ) * radialMask * progress01;
			s.coverage01 = radialMask *
						   decay_detail::dFma( 0.50f, decay_detail::dMax( fissure, fiberRidge ), 0.50f ) *
						   progress01;
			s.glintMask01 = fiberRidge * 0.25f * radialMask * progress01;
			break;
		}
		case DecayProfileBlisterDome: {
			// Convex vapor/scale domes that pop into craters above progress 0.65 when BlisterPop is set.
			const decay_detail::VoronoiSample v = decay_detail::voronoi2D( sx, sy, seed + 31u );
			const float domeR = 0.44f;
			const float rn = decay_detail::dSaturate( decay_detail::dDiv( v.f1, domeR ) );
			const float oneMinusRn2 = decay_detail::dFma( -rn, rn, 1.0f );
			const float dome = oneMinusRn2 * oneMinusRn2;
			const bool canPop = ( ( featureFlags & DecayFeatureBlisterPop ) != 0u );
			const float popFactor =
				canPop ? decay_detail::dSmoothstep( 0.62f, 0.86f,
													decay_detail::dFma( 0.12f, v.cellId, progress01 ) )
					   : 0.0f;
			const float burstCrater = decay_detail::dSmoothstep( 0.68f, 0.20f, rn ) * popFactor;
			const float burstRim = decay_detail::dSmoothstep( 0.45f, 0.72f, rn ) *
								   decay_detail::dSmoothstep( 1.0f, 0.74f, rn ) * popFactor;
			s.posLift01 =
				decay_detail::dSaturate( decay_detail::dFma( burstRim, 0.85f, dome * ( 1.0f - popFactor ) ) ) *
				radialMask * progress01;
			s.negRecess01 = burstCrater * radialMask * progress01;
			s.crackMask01 = burstRim * radialMask * progress01;
			s.curlMask01 = burstRim * 0.90f * radialMask * progress01;
			s.stratumMask01 = burstCrater * radialMask * progress01;
			s.coverage01 = decay_detail::dSaturate( dome + burstRim + 0.25f ) * radialMask * progress01;
			s.glintMask01 = dome * 0.20f * radialMask * progress01;
			break;
		}
		case DecayProfilePitCavity: {
			// Deep steep-walled electrochemical pits, alveolar tafoni, or borer pinholes.
			const decay_detail::VoronoiSample v = decay_detail::voronoi2D( sx, sy, seed + 37u );
			const float pitRadius =
				decay_detail::dFma( 0.24f, progress01, 0.24f ) * decay_detail::dFma( 0.55f, v.cellId, 0.65f );
			const float pit = 1.0f - decay_detail::dSmoothstep( pitRadius * 0.35f, pitRadius, v.f1 );
			const float lip =
				decay_detail::dSmoothstep( pitRadius * 0.75f, pitRadius * 1.15f, v.f1 ) *
				( 1.0f - decay_detail::dSmoothstep( pitRadius * 1.15f, pitRadius * 1.55f, v.f1 ) );
			s.negRecess01 = pit * radialMask * progress01;
			s.posLift01 = lip * 0.55f * radialMask * progress01;
			s.crackMask01 = pit * 0.85f * radialMask * progress01;
			s.curlMask01 = lip * 0.25f * radialMask * progress01;
			s.stratumMask01 = pit * radialMask * progress01;
			s.coverage01 =
				radialMask * decay_detail::dFma( 0.55f, decay_detail::dMax( pit, lip ), 0.45f ) * progress01;
			s.glintMask01 = lip * 0.25f * radialMask * progress01;
			break;
		}
		case DecayProfileErosionChannel: {
			// Meandering downslope flutes, karst dissolution channels, mortar joints, salt crumble.
			const float meander = ( decay_detail::fbm2D( sx * 0.45f, sy * 0.45f, seed + 41u ) - 0.5f ) * 1.8f;
			const float wave =
				decay_detail::dFma( 0.5f, decay_detail::dSin( ( sy + meander ) * kDecayPi ), 0.5f );
			const float channel = decay_detail::dPowPos( 1.0f - wave, 1.45f );
			const float grit = decay_detail::fbm2D( sx * 2.4f, sy * 2.4f, seed + 43u );
			const float crystalPeak = decay_detail::dSmoothstep( 0.62f, 0.94f, grit );
			s.negRecess01 = decay_detail::dSaturate( channel * decay_detail::dFma( 0.32f, grit, 0.68f ) ) *
							radialMask * progress01;
			s.posLift01 = crystalPeak * decay_detail::dFma( -channel, 0.5f, 1.0f ) * radialMask * progress01;
			s.crackMask01 = decay_detail::dSmoothstep( 0.55f, 0.95f, channel ) * radialMask * progress01;
			s.curlMask01 = 0.0f;
			s.stratumMask01 = channel * radialMask * progress01;
			s.coverage01 = radialMask *
						   decay_detail::dFma( 0.45f, decay_detail::dMax( channel, grit ), 0.55f ) * progress01;
			s.glintMask01 = ( ( ( featureFlags & DecayFeatureGlintCrystals ) != 0u )
								  ? decay_detail::dSaturate( decay_detail::dFma( 0.65f, crystalPeak, 0.35f ) )
								  : crystalPeak * 0.25f ) *
							radialMask * progress01;
			break;
		}
		case DecayProfileMacroWarpSag: {
			// Smooth low-frequency board cupping, frost heave buckle, permafrost slump, or creep sag.
			const float cupAxis = decay_detail::dCos( decay_detail::dClamp( uNorm, -1.0f, 1.0f ) * kDecayPi );
			const float crossFade = decay_detail::dSmoothstep( 1.0f, 0.15f, decay_detail::dAbs( vNorm ) );
			const float centerSag = decay_detail::dSaturate( cupAxis ) * crossFade;
			const float edgeCurl = decay_detail::dSmoothstep( 0.28f, 0.68f, decay_detail::dAbs( uNorm ) ) *
								   decay_detail::dSmoothstep( 1.0f, 0.78f, radial ) * crossFade;
			const float tensionMicro = decay_detail::dSmoothstep(
				0.55f, 0.90f, decay_detail::fbm2D( sx * 3.0f, sy * 3.0f, seed + 47u ) );
			s.posLift01 = decay_detail::dSaturate( edgeCurl ) * progress01;
			s.negRecess01 = decay_detail::dSaturate( centerSag ) * radialMask * progress01;
			s.crackMask01 = tensionMicro * decay_detail::dMax( centerSag, edgeCurl ) * radialMask * progress01;
			s.curlMask01 = edgeCurl * 0.65f * progress01;
			s.stratumMask01 = tensionMicro * centerSag * 0.65f * radialMask * progress01;
			s.coverage01 = decay_detail::dMax( radialMask * 0.65f, edgeCurl ) * progress01;
			s.glintMask01 = 0.0f;
			break;
		}
		case DecayProfileVelvetPlaque: {
			// Organic lobate colonies (moss, lichen, biofilm, mold, fungal decay, mycelial veins, chalk).
			const float fbm = decay_detail::fbm2D( sx * 0.85f, sy * 0.85f, seed + 59u );
			const float lobeDist = decay_detail::dFma( fbm - 0.5f, 0.35f, radial );
			const float plaque = decay_detail::dSmoothstep( 0.95f, 0.58f, lobeDist );
			const float tuft = decay_detail::fbm2D( sx * 2.6f, sy * 2.6f, seed + 61u );
			float relief = plaque * decay_detail::dFma( 0.55f, tuft, 0.45f );
			if ( ( featureFlags & DecayFeatureMycelialVeins ) != 0u ) {
				const decay_detail::VoronoiSample v =
					decay_detail::voronoi2D( sx * 1.15f, sy * 1.15f, seed + 67u );
				const float vein = 1.0f - decay_detail::dSmoothstep( 0.0f, 0.16f, v.edgeDist );
				relief = plaque * decay_detail::dFma( 0.70f, vein, 0.30f );
			}
			const float slump = decay_detail::dSmoothstep( 0.58f, 0.15f, fbm ) * plaque;
			s.posLift01 = relief * progress01;
			s.negRecess01 = slump * 0.70f * progress01;
			s.crackMask01 = slump * 0.30f * progress01;
			s.curlMask01 = plaque * decay_detail::dSmoothstep( 0.60f, 0.90f, lobeDist ) * 0.40f * progress01;
			s.stratumMask01 = slump * 0.50f * progress01;
			s.coverage01 = plaque * decay_detail::dFma( 0.35f, tuft, 0.65f ) * progress01;
			s.glintMask01 = ( ( ( featureFlags & DecayFeatureGlintCrystals ) != 0u ) ? tuft : tuft * 0.15f ) *
							plaque * progress01;
			break;
		}
		case DecayProfilePerforationWeb: {
			// Irregular moth-eaten / corroded cutout perforations with frayed edges.
			const float fbm = decay_detail::fbm2D( sx * 0.95f, sy * 0.95f, seed + 71u );
			const decay_detail::VoronoiSample v = decay_detail::voronoi2D( sx * 1.2f, sy * 1.2f, seed + 73u );
			const float holeField = decay_detail::dFma( 0.45f, fbm, 0.55f * ( 1.0f - v.f1 ) );
			const float holeThresh = decay_detail::dFma( -0.50f, progress01, 0.82f );
			const float hole =
				decay_detail::dSmoothstep( holeThresh - 0.06f, holeThresh + 0.10f, holeField ) * radialMask;
			const float frayRim =
				decay_detail::dSmoothstep( holeThresh - 0.18f, holeThresh - 0.02f, holeField ) *
				( 1.0f - hole ) * radialMask;
			s.perfMask01 = hole;
			s.negRecess01 = decay_detail::dSaturate( decay_detail::dFma( frayRim, 0.35f, hole ) ) * progress01;
			s.posLift01 = frayRim * 0.85f * progress01;
			s.crackMask01 = frayRim * 0.60f * progress01;
			s.curlMask01 = frayRim * 0.90f * progress01;
			s.stratumMask01 = hole * progress01;
			s.coverage01 =
				decay_detail::dSaturate( decay_detail::dFma( radialMask, 0.35f, hole + frayRim ) ) * progress01;
			s.glintMask01 = 0.0f;
			break;
		}
	}
	return s;
}

ORRA_DECAY_NODISCARD inline float computeSignedDisplacementMm( DecayMechanismDescGpu m,
															   DecayProfileSample prof ) ORRA_DECAY_NOEXCEPT {
	if ( m.signedDispMinMm >= 0.0f && m.signedDispMaxMm >= 0.0f ) {
		return decay_detail::dFma( m.signedDispMaxMm - m.signedDispMinMm, prof.posLift01, m.signedDispMinMm ) *
			   prof.coverage01;
	}
	if ( m.signedDispMinMm <= 0.0f && m.signedDispMaxMm <= 0.0f ) {
		return decay_detail::dFma( m.signedDispMinMm - m.signedDispMaxMm, prof.negRecess01,
								   m.signedDispMaxMm ) *
			   prof.coverage01;
	}
	return decay_detail::dFma( m.signedDispMinMm, prof.negRecess01, m.signedDispMaxMm * prof.posLift01 );
}

// ============================================================================
// Complete Fused 3D Point / Vertex Decay Evaluator (Identical CPU & Metal GPU)
// ============================================================================

ORRA_DECAY_NODISCARD inline DecayDeformationEval
evaluateDecayPoint( DecayQueryInput query, ORRA_DECAY_DEV SurfaceDecayStampGpu* stamps,
					ORRA_DECAY_DEV DecayMechanismDescGpu* mechanisms,
					DecayEvalParams params ) ORRA_DECAY_NOEXCEPT {
	const DecayF3 pos{ query.posX, query.posY, query.posZ };
	const DecayF3 baseN = decay_detail::dNormalize3( DecayF3{ query.normalX, query.normalY, query.normalZ } );
	const float spatialScale = ( query.spatialScale > 1e-4f ) ? query.spatialScale : 1.0f;

	const bool allowEmissive = ( ( params.featureFlags & DecayEvalFlagEnableEmissive ) != 0u );
	const bool allowPerforation = ( ( params.featureFlags & DecayEvalFlagEnablePerforation ) != 0u );
	const bool allowBiofilmFriction = ( ( params.featureFlags & DecayEvalFlagEnableBiofilmFriction ) != 0u );

	float totalDispMm = 0.0f;
	float maxCrackMm = 0.0f;
	float maxCurlMm = 0.0f;
	float maxStratumMm = decay_detail::dMax( 0.0f, query.baseStratumDepthMm );
	float accumKtExcess = 0.0f;
	DecayF3 gradSum{ 0.0f, 0.0f, 0.0f };

	float weightSum = 0.0f;
	float maxBlend = 0.0f;
	DecayF3 albedoAcc{ 0.0f, 0.0f, 0.0f };
	float roughDeltaAcc = 0.0f;
	float metalDeltaAcc = 0.0f;
	float porosDeltaAcc = 0.0f;
	float anisoDeltaAcc = 0.0f;
	float sheenAcc = 0.0f;
	float coatDeltaAcc = 0.0f;
	DecayF3 sssAcc{ 0.0f, 0.0f, 0.0f };
	float sssWeightSum = 0.0f;

	float thinFilmWeightSum = 0.0f;
	float thinFilmNmAcc = 0.0f;
	float thinFilmIorAcc = 0.0f;

	float maxPerf = 0.0f;
	float aoProduct = 1.0f;
	DecayF3 emissiveAcc{ 0.0f, 0.0f, 0.0f };
	float glintAcc = 0.0f;
	float frictionBlendAcc = 0.0f;
	float minSlipFriction = 1.0f;
	float exudateAcc = 0.0f;

	float bestWeight = 0.0f;
	uint32_t dominantId = kDecayNoMechanismId;

	for ( uint32_t i = 0u; i < params.stampCount; ++i ) {
		const SurfaceDecayStampGpu st = stamps[i];
		const uint32_t mechId = decayStampMechanismId( st );
		if ( mechId >= params.mechanismCount ) {
			continue;
		}
		const float progress = decay_detail::dSaturate( st.stageProgress01 );
		if ( progress <= 1e-5f || st.intensity01 <= 1e-5f || st.radiusM <= 1e-4f ) {
			continue;
		}

		const float aspect = decayStampAspect( st );
		const float maxReach = st.radiusM * decay_detail::dMax( 1.0f, aspect );
		const DecayF3 rel{ pos.x - st.posX, pos.y - st.posY, pos.z - st.posZ };
		if ( decay_detail::dAbs( rel.x ) > maxReach || decay_detail::dAbs( rel.y ) > maxReach ||
			 decay_detail::dAbs( rel.z ) > maxReach ) {
			continue;
		}

		DecayF3 stampN{};
		DecayF3 stampT{};
		DecayF3 stampB{};
		decay_detail::decodeOctNormalTangent( st.octNormalTangent, stampN, stampT, stampB );

		const float alignN = decay_detail::dDot3( baseN, stampN );
		if ( alignN <= 0.10f ) {
			continue;
		}
		const float normalOffsetM = decay_detail::dDot3( rel, stampN );
		if ( decay_detail::dAbs( normalOffsetM ) > maxReach ) {
			continue;
		}

		const float uM = decay_detail::dDot3( rel, stampT );
		const float vM = decay_detail::dDot3( rel, stampB );
		const DecayMechanismDescGpu m = mechanisms[mechId];
		const DecayGeometryProfile profile = decayDescProfile( m );
		const uint8_t feats = decayDescFeatureFlags( m );
		const uint32_t seed = decayStampSeed( st );
		const float freq = m.featureSpatialFreq * spatialScale;

		const DecayProfileSample prof =
			evaluateDecayProfileSample( profile, uM, vM, st.radiusM, aspect, freq, progress, seed, feats );
		const float hemiWeight = decay_detail::dSaturate( decay_detail::dDiv( alignN - 0.10f, 0.90f ) );
		const float normalProximity =
			decay_detail::dSmoothstep( maxReach, maxReach * 0.25f, decay_detail::dAbs( normalOffsetM ) );
		const float stampWeight = st.intensity01 * hemiWeight * normalProximity;
		const float covWeight = stampWeight * prof.coverage01;
		if ( covWeight <= 1e-5f && prof.perfMask01 <= 1e-5f ) {
			continue;
		}

		totalDispMm = decay_detail::dFma( computeSignedDisplacementMm( m, prof ), stampWeight, totalDispMm );

		// Central-difference analytical normal slope in tangent plane (identical CPU & GPU).
		const float epsM = decay_detail::dClamp( 0.004f * st.radiusM, 0.0005f, 0.005f );
		const DecayProfileSample pUx = evaluateDecayProfileSample( profile, uM + epsM, vM, st.radiusM, aspect,
																   freq, progress, seed, feats );
		const DecayProfileSample mUx = evaluateDecayProfileSample( profile, uM - epsM, vM, st.radiusM, aspect,
																   freq, progress, seed, feats );
		const DecayProfileSample pVy = evaluateDecayProfileSample( profile, uM, vM + epsM, st.radiusM, aspect,
																   freq, progress, seed, feats );
		const DecayProfileSample mVy = evaluateDecayProfileSample( profile, uM, vM - epsM, st.radiusM, aspect,
																   freq, progress, seed, feats );
		const float dhU_mm =
			( computeSignedDisplacementMm( m, pUx ) - computeSignedDisplacementMm( m, mUx ) ) * stampWeight;
		const float dhV_mm =
			( computeSignedDisplacementMm( m, pVy ) - computeSignedDisplacementMm( m, mVy ) ) * stampWeight;
		const float inv2EpsMm = decay_detail::dDiv( 1.0f, 2.0f * epsM * 1000.0f );
		const float gradU = dhU_mm * inv2EpsMm;
		const float gradV = dhV_mm * inv2EpsMm;
		gradSum.x += decay_detail::dFma( stampB.x, gradV, stampT.x * gradU );
		gradSum.y += decay_detail::dFma( stampB.y, gradV, stampT.y * gradU );
		gradSum.z += decay_detail::dFma( stampB.z, gradV, stampT.z * gradU );

		const float localCrackMm = m.crackOrCurlDepthMm * prof.crackMask01 * stampWeight;
		const float localCurlMm = m.crackOrCurlDepthMm * prof.curlMask01 * stampWeight;
		const float localStratumMm = m.exposedStratumDepthMm * prof.stratumMask01 * stampWeight;
		maxCrackMm = decay_detail::dMax( maxCrackMm, localCrackMm );
		maxCurlMm = decay_detail::dMax( maxCurlMm, localCurlMm );
		maxStratumMm = decay_detail::dMax( maxStratumMm, localStratumMm );

		const float ktShape = decay_detail::dMax(
			prof.crackMask01, decay_detail::dMax( prof.negRecess01, prof.coverage01 * 0.55f ) );
		accumKtExcess = decay_detail::dFma( m.fractureKtGain * ktShape, stampWeight, accumKtExcess );

		const float matW = covWeight;
		weightSum += matW;
		maxBlend = decay_detail::dMax( maxBlend, decay_detail::dSaturate( m.albedoBlendMax * covWeight ) );
		albedoAcc.x = decay_detail::dFma( m.albedoTintR, matW, albedoAcc.x );
		albedoAcc.y = decay_detail::dFma( m.albedoTintG, matW, albedoAcc.y );
		albedoAcc.z = decay_detail::dFma( m.albedoTintB, matW, albedoAcc.z );

		roughDeltaAcc = decay_detail::dFma( m.roughnessDelta, matW, roughDeltaAcc );
		metalDeltaAcc = decay_detail::dFma( m.metallicDelta, matW, metalDeltaAcc );
		porosDeltaAcc = decay_detail::dFma( m.porosityDelta, matW, porosDeltaAcc );
		anisoDeltaAcc = decay_detail::dFma( m.anisotropyDelta, matW, anisoDeltaAcc );
		sheenAcc = decay_detail::dFma( decayDescSheen( m ), matW, sheenAcc );
		coatDeltaAcc = decay_detail::dFma( decayDescClearcoatDelta( m ), matW, coatDeltaAcc );

		const DecayF4 sss = decayDescSubsurfaceTint( m );
		if ( sss.w > 1e-4f ) {
			const float curlBoost = ( ( feats & DecayFeatureBacklitCurl ) != 0u )
										? decay_detail::dFma( 0.55f, prof.curlMask01, 0.45f )
										: 1.0f;
			const float sw = matW * sss.w * curlBoost;
			sssAcc.x = decay_detail::dFma( sss.x, sw, sssAcc.x );
			sssAcc.y = decay_detail::dFma( sss.y, sw, sssAcc.y );
			sssAcc.z = decay_detail::dFma( sss.z, sw, sssAcc.z );
			sssWeightSum += sw;
		}

		if ( m.thinFilmMaxNm > 1.0f ) {
			const float filmNm =
				decay_detail::dLerp( m.thinFilmMinNm, m.thinFilmMaxNm,
									 decay_detail::dSaturate( decay_detail::dFma( 0.75f, progress, 0.25f ) ) );
			thinFilmNmAcc = decay_detail::dFma( filmNm, matW, thinFilmNmAcc );
			thinFilmIorAcc = decay_detail::dFma( m.thinFilmIor, matW, thinFilmIorAcc );
			thinFilmWeightSum += matW;
		}

		if ( allowPerforation && ( ( feats & DecayFeaturePerforation ) != 0u ) ) {
			const float perf = decayDescPerforationMax( m ) * prof.perfMask01 * stampWeight;
			maxPerf = decay_detail::dMax( maxPerf, decay_detail::dSaturate( perf ) );
		}

		const float aoMask = decay_detail::dMax(
			prof.crackMask01, decay_detail::dMax( prof.negRecess01 * 0.85f, prof.coverage01 * 0.45f ) );
		const float aoDrop = decay_detail::dSaturate( m.cavityAoStrength * aoMask * stampWeight );
		aoProduct *= ( 1.0f - aoDrop );

		if ( allowEmissive ) {
			const DecayEmissiveMode eMode = decayDescEmissiveMode( m );
			float eGain = 0.0f;
			if ( eMode == DecayEmissiveThermalEmber ) {
				const float stampThermal = decay_detail::unpackUnorm8( st.catalystPacked, 3u );
				const float thermal =
					( params.liveThermalNorm01 >= 0.0f ) ? params.liveThermalNorm01 : stampThermal;
				if ( thermal > 0.5f ) {
					const float hot = decay_detail::dSaturate( decay_detail::dDiv( thermal - 0.5f, 0.35f ) );
					const float emberLoc = decay_detail::dMax( prof.crackMask01, prof.negRecess01 * 0.75f );
					eGain = hot * decay_detail::dFma( 0.70f, emberLoc, 0.30f ) * stampWeight;
				}
			} else if ( eMode == DecayEmissiveMoistureBiolum ) {
				const float stampWet = decay_detail::unpackUnorm8( st.catalystPacked, 0u );
				const float stampShade = decay_detail::unpackUnorm8( st.envPacked, 2u );
				const float moist = ( params.liveMoisture01 >= 0.0f )
										? params.liveMoisture01
										: decay_detail::dMax( stampWet, stampShade );
				const float bioMod = decay_detail::dFma( 0.85f, decay_detail::dSaturate( moist ), 0.15f );
				eGain = bioMod * decay_detail::dMax( prof.posLift01, prof.coverage01 * 0.5f ) * stampWeight;
			} else if ( eMode == DecayEmissiveConstant ) {
				eGain = prof.coverage01 * stampWeight;
			}
			if ( eGain > 0.0f ) {
				emissiveAcc.x = decay_detail::dFma( m.emissiveR, eGain, emissiveAcc.x );
				emissiveAcc.y = decay_detail::dFma( m.emissiveG, eGain, emissiveAcc.y );
				emissiveAcc.z = decay_detail::dFma( m.emissiveB, eGain, emissiveAcc.z );
			}
		}

		glintAcc = decay_detail::dFma( decayDescGlintBoost( m ) *
										   decay_detail::dMax( prof.glintMask01, prof.coverage01 * 0.25f ),
									   stampWeight, glintAcc );

		if ( allowBiofilmFriction ) {
			frictionBlendAcc = decay_detail::dFma( m.frictionMultiplier, matW, frictionBlendAcc );
			if ( m.frictionMultiplier < 0.75f ) {
				const float slipTarget =
					decay_detail::dLerp( 1.0f, m.frictionMultiplier, decay_detail::dSaturate( covWeight ) );
				minSlipFriction = decay_detail::dMin( minSlipFriction, slipTarget );
			}
		}

		exudateAcc = decay_detail::dFma( m.liquidExudateRate, covWeight, exudateAcc );

		if ( covWeight > bestWeight ) {
			bestWeight = covWeight;
			dominantId = mechId;
		}
	}

	DecayDeformationEval out{};
	out.displacementMm =
		decay_detail::dClamp( totalDispMm, -params.maxDisplacementMm, params.maxDisplacementMm );
	const float gradDotN = decay_detail::dDot3( gradSum, baseN );
	const DecayF3 gradTan{ decay_detail::dFma( -baseN.x, gradDotN, gradSum.x ),
						   decay_detail::dFma( -baseN.y, gradDotN, gradSum.y ),
						   decay_detail::dFma( -baseN.z, gradDotN, gradSum.z ) };
	const DecayF3 perturbedN =
		decay_detail::dNormalize3( DecayF3{ baseN.x - gradTan.x, baseN.y - gradTan.y, baseN.z - gradTan.z } );
	out.perturbedNormalX = perturbedN.x;
	out.perturbedNormalY = perturbedN.y;
	out.perturbedNormalZ = perturbedN.z;
	out.crackDepthMm = decay_detail::dClamp( maxCrackMm, 0.0f, params.maxDisplacementMm );
	out.curlLiftMm = decay_detail::dClamp( maxCurlMm, 0.0f, params.maxDisplacementMm );
	out.exposedStratumDepthMm = maxStratumMm;
	out.structuralKtMultiplier = decay_detail::dClamp( 1.0f + accumKtExcess, 1.0f,
													   decay_detail::dMax( 1.0f, params.maxStructuralKtCap ) );

	if ( weightSum > 1e-5f ) {
		const float invW = decay_detail::dDiv( 1.0f, weightSum );
		const float blendFactor = decay_detail::dSaturate( weightSum );
		out.albedoTintR = albedoAcc.x * invW;
		out.albedoTintG = albedoAcc.y * invW;
		out.albedoTintB = albedoAcc.z * invW;
		out.albedoBlend01 = maxBlend;
		out.roughnessDelta = decay_detail::dClamp( roughDeltaAcc * invW * blendFactor, -1.0f, 1.0f );
		out.metallicDelta = decay_detail::dClamp( metalDeltaAcc * invW * blendFactor, -1.0f, 1.0f );

		const float porosDelta =
			decay_detail::dClamp( porosDeltaAcc * invW * blendFactor, kDecayPorosityDeltaMin,
								  kDecayPorosityDeltaMin + kDecayPorosityDeltaSpan );
		const float anisoDelta = decay_detail::dClamp( anisoDeltaAcc * invW * blendFactor, -1.0f, 1.0f );
		const float sheen = decay_detail::dSaturate( sheenAcc * invW * blendFactor );
		const float coatDelta = decay_detail::dClamp( coatDeltaAcc * invW * blendFactor, -1.0f, 1.0f );
		out.microBrdfPacked = decay_detail::pack4Bytes(
			decay_detail::packRange8( porosDelta, kDecayPorosityDeltaMin, kDecayPorosityDeltaSpan ),
			decay_detail::packRange8( anisoDelta, -1.0f, 2.0f ), decay_detail::packUnorm8( sheen ),
			decay_detail::packRange8( coatDelta, -1.0f, 2.0f ) );

		if ( allowBiofilmFriction ) {
			const float blendedFric = decay_detail::dLerp( 1.0f, frictionBlendAcc * invW, blendFactor );
			out.frictionMultiplier =
				decay_detail::dClamp( decay_detail::dMin( blendedFric, minSlipFriction ), 0.05f, 3.0f );
		} else {
			out.frictionMultiplier = 1.0f;
		}
	} else {
		out.albedoTintR = 1.0f;
		out.albedoTintG = 1.0f;
		out.albedoTintB = 1.0f;
		out.albedoBlend01 = 0.0f;
		out.roughnessDelta = 0.0f;
		out.metallicDelta = 0.0f;
		out.microBrdfPacked = decay_detail::pack4Bytes(
			decay_detail::packRange8( 0.0f, kDecayPorosityDeltaMin, kDecayPorosityDeltaSpan ),
			decay_detail::packRange8( 0.0f, -1.0f, 2.0f ), 0u, decay_detail::packRange8( 0.0f, -1.0f, 2.0f ) );
		out.frictionMultiplier = 1.0f;
	}

	if ( thinFilmWeightSum > 1e-5f ) {
		out.thinFilmNm = decay_detail::dDiv( thinFilmNmAcc, thinFilmWeightSum );
		out.thinFilmIor = decay_detail::dDiv( thinFilmIorAcc, thinFilmWeightSum );
	} else {
		out.thinFilmNm = 0.0f;
		out.thinFilmIor = 1.5f;
	}

	DecayF3 sssFinal{ 0.0f, 0.0f, 0.0f };
	if ( sssWeightSum > 1e-5f ) {
		const float sssScale = decay_detail::dDiv( decay_detail::dSaturate( sssWeightSum ), sssWeightSum );
		sssFinal.x = sssAcc.x * sssScale;
		sssFinal.y = sssAcc.y * sssScale;
		sssFinal.z = sssAcc.z * sssScale;
	}
	out.subsurfacePerfPacked = decay_detail::pack4Bytes(
		decay_detail::packUnorm8( sssFinal.x ), decay_detail::packUnorm8( sssFinal.y ),
		decay_detail::packUnorm8( sssFinal.z ), decay_detail::packUnorm8( maxPerf ) );

	out.emissiveR = emissiveAcc.x;
	out.emissiveG = emissiveAcc.y;
	out.emissiveB = emissiveAcc.z;
	out.liquidExudateRate = exudateAcc;

	const float aoFactor = decay_detail::dClamp( aoProduct, 0.05f, 1.0f );
	const float glintFinal = decay_detail::dClamp( glintAcc, 0.0f, kDecayGlintBoostMax );
	out.aoGlintDominantPacked = decay_detail::packUnorm8( aoFactor ) |
								( decay_detail::packRange8( glintFinal, 0.0f, kDecayGlintBoostMax ) << 8u ) |
								( ( dominantId & 0xFFFFu ) << 16u );
	return out;
}

// Decoded separated BRDF + cavity AO + perforation cutout sample (immune to sign-cancellation black halos).
struct DecayAtlasBrdfSample {
	float roughnessDelta;
	float metallicDelta;
	float thinFilmNm;
	float cavityAo;
	float perforationMask;
};

// Decode a single signed aoOrPerf texel into separated (cavityAo, perforationMask) BEFORE filtering.
inline void decayDecodeSignedAoOrPerf( float aoOrPerf, ORRA_DECAY_THREAD float& outAo,
									   ORRA_DECAY_THREAD float& outPerf ) ORRA_DECAY_NOEXCEPT {
	if ( aoOrPerf < 0.0f ) {
		outPerf = decay_detail::dClamp( -aoOrPerf, 0.0f, 1.0f );
		outAo = 1.0f;
	} else {
		outPerf = 0.0f;
		outAo = decay_detail::dClamp( aoOrPerf, 0.05f, 1.0f );
	}
}

// Bilinearly filter 4 already-fetched BRDF atlas corner taps [roughDelta, metalDelta, thinFilmNm, aoOrPerf]
// by decoding (cavityAo, perforationMask) separately at every corner BEFORE interpolation so intact +ao
// and perforated -perf NEVER cancel through 0 = pitch-black opaque!
inline DecayAtlasBrdfSample decayFilterBrdfAtlasCorners( DecayF4 c00, DecayF4 c10, DecayF4 c01, DecayF4 c11,
														 float tx, float ty ) ORRA_DECAY_NOEXCEPT {
	const float w00 = ( 1.0f - tx ) * ( 1.0f - ty );
	const float w10 = tx * ( 1.0f - ty );
	const float w01 = ( 1.0f - tx ) * ty;
	const float w11 = tx * ty;

	float ao00 = 1.0f, p00 = 0.0f;
	float ao10 = 1.0f, p10 = 0.0f;
	float ao01 = 1.0f, p01 = 0.0f;
	float ao11 = 1.0f, p11 = 0.0f;
	decayDecodeSignedAoOrPerf( c00.w, ao00, p00 );
	decayDecodeSignedAoOrPerf( c10.w, ao10, p10 );
	decayDecodeSignedAoOrPerf( c01.w, ao01, p01 );
	decayDecodeSignedAoOrPerf( c11.w, ao11, p11 );

	// Perforation interpolates smoothly across all 4 corners; cavity AO interpolates strictly over intact
	// (non-perforated) coverage so perforated holes never drag adjacent intact rim AO toward black.
	const float perf = decay_detail::dClamp( w00 * p00 + w10 * p10 + w01 * p01 + w11 * p11, 0.0f, 1.0f );
	const float i00 = w00 * ( 1.0f - p00 );
	const float i10 = w10 * ( 1.0f - p10 );
	const float i01 = w01 * ( 1.0f - p01 );
	const float i11 = w11 * ( 1.0f - p11 );
	const float iSum = i00 + i10 + i01 + i11;
	const float ao = ( iSum > 1.0e-5f )
						 ? decay_detail::dClamp( ( i00 * ao00 + i10 * ao10 + i01 * ao01 + i11 * ao11 ) / iSum,
												 0.05f, 1.0f )
						 : 1.0f;

	DecayAtlasBrdfSample out{};
	out.roughnessDelta = w00 * c00.x + w10 * c10.x + w01 * c01.x + w11 * c11.x;
	out.metallicDelta = w00 * c00.y + w10 * c10.y + w01 * c01.y + w11 * c11.y;
	out.thinFilmNm = decay_detail::dMax( 0.0f, w00 * c00.z + w10 * c10.z + w01 * c01.z + w11 * c11.z );
	out.cavityAo = ao;
	out.perforationMask = perf;
	return out;
}

#ifdef __METAL_VERSION__
// Metal 3.1 decode-before-filter bilinear sampler for 3-texture legacy brdfTex atlases (zero black halos).
inline DecayAtlasBrdfSample decaySampleBrdfAtlasBilinear( metal::texture2d<float, metal::access::read> brdfTex,
														  metal::float2 uv ) {
	const uint w = brdfTex.get_width();
	const uint h = brdfTex.get_height();
	if ( w == 0u || h == 0u ) {
		DecayAtlasBrdfSample empty{};
		empty.cavityAo = 1.0f;
		return empty;
	}
	const metal::float2 maxC = metal::float2( float( w - 1u ), float( h - 1u ) );
	const metal::float2 fc = metal::clamp( uv * metal::float2( float( w ), float( h ) ) - 0.5f,
										   metal::float2( 0.0f ), maxC );
	const metal::uint2 c0 = metal::uint2( metal::floor( fc ) );
	const metal::uint2 c1 = metal::min( c0 + 1u, metal::uint2( w - 1u, h - 1u ) );
	const metal::float2 f = fc - metal::float2( c0 );
	return decayFilterBrdfAtlasCorners( brdfTex.read( c0 ), brdfTex.read( metal::uint2( c1.x, c0.y ) ),
										brdfTex.read( metal::uint2( c0.x, c1.y ) ), brdfTex.read( c1 ), f.x,
										f.y );
}
#endif

#undef ORRA_DECAY_CONST
#undef ORRA_DECAY_INIT
#undef ORRA_DECAY_DEV
#undef ORRA_DECAY_MUT_DEV
#undef ORRA_DECAY_THREAD
#undef ORRA_DECAY_NODISCARD
#undef ORRA_DECAY_NOEXCEPT

} // namespace multiscale
} // namespace deformation
} // namespace physics
} // namespace engine

#endif // ORRA_PHYSICS_DEFORMATION_DECAY_AND_AGING_H
