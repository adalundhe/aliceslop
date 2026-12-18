#pragma once
// Unified Trait-Composed Material System & Location-Aware Time-Evolving Synthesizer.
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI: identical struct layouts and
// deterministic procedural synthesis with zero physics/rendering divergence.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Resource.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#endif

namespace engine::materials {

#ifdef __METAL_VERSION__
using Vec2 = metal::float2;
using Vec3 = metal::float3;
using Vec4 = metal::float4;
#else
using Vec2 = simd_float2;
using Vec3 = simd_float3;
using Vec4 = simd_float4;
#endif

namespace detail {
inline float mAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}
inline float mMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}
inline float mMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}
inline float mClamp( float x, float lo, float hi ) {
	return mMin( hi, mMax( lo, x ) );
}
inline float mSaturate( float x ) {
	return mClamp( x, 0.f, 1.f );
}
inline float mFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}
inline float mSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( mMax( 0.f, x ) );
#else
	return std::sqrt( mMax( 0.f, x ) );
#endif
}
inline float mCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}
inline float mExp( float x ) {
#ifdef __METAL_VERSION__
	return metal::exp( x );
#else
	return std::exp( x );
#endif
}
inline float mMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}
inline Vec4 mMix4( Vec4 a, Vec4 b, float t ) {
	return Vec4{ mMix( a.x, b.x, t ), mMix( a.y, b.y, t ), mMix( a.z, b.z, t ), mMix( a.w, b.w, t ) };
}
inline float mSmoothstep( float lo, float hi, float x ) {
	const float denom = hi - lo;
	if ( mAbs( denom ) < 1.e-12f )
		return x >= hi ? 1.f : 0.f;
	const float t = mSaturate( ( x - lo ) / denom );
	return t * t * ( 3.f - 2.f * t );
}
// Exact unsigned Feistel/bit-mixing hash.
inline uint32_t mPermute( uint32_t x ) {
	x = ( x ^ ( x >> 16u ) ) * 0x7feb352du;
	x = ( x ^ ( x >> 15u ) ) * 0x846ca68bu;
	return x ^ ( x >> 16u );
}
inline float mGrain( uint32_t key, uint32_t field ) {
	return float( mPermute( key ^ ( field * 0x9e3779b9u ) ) >> 8u ) * ( 1.f / 16777216.f );
}
inline int32_t mCourseIndex( float p, float width ) {
	const int32_t trial = int32_t( p / width );
	const float first = float( trial ) * width;
	return trial - int32_t( p < first ) + int32_t( p >= first + width );
}
inline uint32_t mWard( int32_t x, int32_t y ) {
	return mPermute( 0x851bb833u ^ uint32_t( x ) * 0x5a43ae93u ^ uint32_t( y ) * 0x8209089bu );
}
} // namespace detail

using MaterialId = uint32_t;
using TraitMask = uint32_t;

#ifdef __METAL_VERSION__
constant MaterialId InvalidMaterialId = 0xFFFFFFFFu;
constant uint32_t InvalidTraitIndex = 0xFFFFFFFFu;
#else
inline constexpr MaterialId InvalidMaterialId = 0xFFFFFFFFu;
inline constexpr uint32_t InvalidTraitIndex = 0xFFFFFFFFu;
#endif

enum TraitBits : uint32_t {
	TraitNone = 0u,
	TraitBulk = 1u << 0u,
	TraitPorous = 1u << 1u,
	TraitMechanical = 1u << 2u,
	TraitThermal = 1u << 3u,
	TraitTextile = 1u << 4u,
	TraitOptical = 1u << 5u,
	TraitDeposit = 1u << 6u,
	TraitLiquid = 1u << 7u,
	TraitAnisotropic = 1u << 8u
};

enum StreetZone : uint32_t {
	ZoneCarriageway = 0u,
	ZoneChannel = 1u,
	ZoneKerb = 2u,
	ZoneFootway = 3u,
	ZoneWall = 4u,
	ZoneRoof = 5u,
	ZoneCanal = 6u
};

// Built architectural stock ordering (0..31).
enum StockKind : uint32_t {
	StockWhin = 0u,
	StockCornish = 1u,
	StockSett = 2u,
	StockPennant = 3u,
	StockYork = 4u,
	StockCleft = 5u,
	StockKiln = 6u,
	StockStockBrick = 7u,
	StockPine = 8u,
	StockOak = 9u,
	StockSlateRoof = 10u,
	StockRag = 11u,
	StockDust = 12u,
	StockLime = 13u,
	StockClay = 14u,
	StockWort = 15u,
	StockPointing = 16u,
	StockSand = 17u,
	StockGrit = 18u,
	StockSilt = 19u,
	StockAsphalt = 20u,
	StockWoodBlock = 21u,
	StockTarBlock = 22u,
	StockMacadam = 23u,
	StockIron = 24u,
	StockOxide = 25u,
	StockFlint = 26u,
	StockEngineering = 27u,
	StockBrickDust = 28u,
	StockAsh = 29u,
	StockGrease = 30u,
	StockStable = 31u,
	StockCount = 32u
};

// ---------------------------------------------------------------------------
// Composable Material Traits (all 16-byte aligned, identical CPU & Metal ABI).
// ---------------------------------------------------------------------------
struct BulkTrait {
	float densityKgM3;
	float bulkModulusPa;
	float acousticImpedanceRayl;
	float soundSpeedMps;
};
static_assert( sizeof( BulkTrait ) == 16, "BulkTrait ABI" );

struct PorousTrait {
	float connectedPorosity;
	float capillaryPorosity;
	float poreRadiusM;
	float sorptivityKgM2RootS;
	float hydraulicConductivityMps;
	float advancingContactDeg;
	float recedingContactDeg;
	float manningN;
	float moistureSwellingCoeff;
	float retainedDetentionMm;
	float drainSeconds;
	float fallingFraction;
};
static_assert( sizeof( PorousTrait ) == 48, "PorousTrait ABI" );

struct MechanicalTrait {
	float youngsModulusPa;
	float poissonRatio;
	float yieldStressPa;
	float fractureToughnessJm2;
	float dryFriction;
	float wetFriction;
	float wornFriction;
	float restitution;
	float wearDurabilityJm2;
	float compliancePerPa;
	float compressiveStrengthPa;
	float flexuralStrengthPa;
};
static_assert( sizeof( MechanicalTrait ) == 48, "MechanicalTrait ABI" );

struct ThermalTrait {
	float specificHeatJkgK;
	float thermalConductivityWmK;
	float emissivity;
	float latentHeatJkg;
	float meltPointK;
	float boilPointK;
	float ignitionPointK;
	float thermalExpansionPerK;
};
static_assert( sizeof( ThermalTrait ) == 32, "ThermalTrait ABI" );

struct TextileTrait {
	float arealMassKgM2;
	float warpStiffnessNm;
	float weftStiffnessNm;
	float biasStiffnessNm;
	float bendingRigidityNm;
	float wetMassUptakeRatio;
	float tearThresholdJm2;
	float relaxSeconds;
};
static_assert( sizeof( TextileTrait ) == 32, "TextileTrait ABI" );

struct OpticalTrait {
	Vec4 albedoRoughness; // xyz = linear base albedo, w = base microfacet roughness
	Vec4 coatingTintIor;  // xyz = coating/patina tint, w = dielectric IOR (0 for opaque non-dielectric)
	float microRoughnessM;
	float metallic;
	float subsurfaceRadiusM;
	float wetDarkenFactor;
};
static_assert( sizeof( OpticalTrait ) == 48, "OpticalTrait ABI" );

struct DepositTrait {
	float grainDensityKgM3;
	float grainDiameterM;
	float erosionShearThresholdPa;
	float depositShearThresholdPa;
	float erodibilityKgM2SPa;
	float wetBindingFactor;
	float captureMps;
	float launchMps;
};
static_assert( sizeof( DepositTrait ) == 32, "DepositTrait ABI" );

struct AnisotropyTrait {
	float tangentDirX;
	float tangentDirY;
	float opticalAnisotropy;
	float frictionAlongRatio;
	float frictionAcrossRatio;
	float sorptivityAnisoRatio;
	float grainPitchCm;
	float grooveDepthMm;
};
static_assert( sizeof( AnisotropyTrait ) == 32, "AnisotropyTrait ABI" );

struct AcousticFractureResponse {
	float impedanceRayl;
	float ringFrequencyHz;
	float dampingRatio;
	float brittleFractureEnergyJm2;
	float impactGain;
	float wetMuteFactor;
	float iceCrackThresholdPa;
	float scuffRoughnessScale;
};
static_assert( sizeof( AcousticFractureResponse ) == 32, "AcousticFractureResponse ABI" );

struct MaterialArchetype {
	MaterialId id;
	TraitMask traits;
	uint32_t legacyMatterSlot;
	uint32_t fabricStockId;
	uint32_t bulkIdx;
	uint32_t porousIdx;
	uint32_t mechanicalIdx;
	uint32_t thermalIdx;
	uint32_t textileIdx;
	uint32_t opticalIdx;
	uint32_t depositIdx;
	uint32_t groupId;
};
static_assert( sizeof( MaterialArchetype ) == 48, "MaterialArchetype ABI" );

// ---------------------------------------------------------------------------
// Coupled Time-Evolving Material Physics (shared CPU & Metal).
// ---------------------------------------------------------------------------
struct WashburnState {
	float penetrationDepthM;
	float absorbedKgM2;
	float poreSaturation01;
	float moistureSwellingStrain;
};
static_assert( sizeof( WashburnState ) == 16, "WashburnState ABI" );

struct MaterialSynthesisParams {
	float washburnSkinDepthM;
	float frostFreezeRampUpperK;
	float frostFreezeRampLowerK;
	float frostRimeFriction;
	float frostGlazeFriction;
	float frostStiffnessBoostScale;
	float acousticWetMuteScale;
	float zoneCoursePitchCm[7];
};

inline MaterialSynthesisParams defaultMaterialSynthesisParams() {
	MaterialSynthesisParams p{};
	p.washburnSkinDepthM = 0.012f;
	p.frostFreezeRampUpperK = 0.6f;
	p.frostFreezeRampLowerK = 1.8f;
	p.frostRimeFriction = 0.34f;
	p.frostGlazeFriction = 0.085f;
	p.frostStiffnessBoostScale = 4.5f;
	p.acousticWetMuteScale = 0.55f;
	p.zoneCoursePitchCm[0] = 25.f;
	p.zoneCoursePitchCm[1] = 25.f;
	p.zoneCoursePitchCm[2] = 100.f;
	p.zoneCoursePitchCm[3] = 55.f;
	p.zoneCoursePitchCm[4] = 22.f;
	p.zoneCoursePitchCm[5] = 32.f;
	p.zoneCoursePitchCm[6] = 25.f;
	return p;
}

// Capillary Washburn imbibition: h(t) = sqrt((gamma * r * cos(theta)) / (2 * mu) * t),
// harmonized with authored sorptivity S * sqrt(t) and bounded by pore storage & supply.
inline WashburnState washburnImbibition( PorousTrait p, float contactSeconds, float availableFilmMm,
										 float liquidDensityKgM3, float liquidViscosityPaS,
										 float liquidTensionNm, MaterialSynthesisParams synth ) {
	using namespace detail;
	if ( p.connectedPorosity <= 1.e-6f || contactSeconds <= 0.f || availableFilmMm <= 0.f )
		return { 0.f, 0.f, 0.f, 0.f };
	const float degToRad = 0.0174532925f;
	const float cosTheta = mMax( 0.f, mCos( p.advancingContactDeg * degToRad ) );
	const float rPore = mMax( 1.e-8f, p.poreRadiusM );
	const float mu = mMax( 1.e-5f, liquidViscosityPaS );
	const float washburnCoeff = ( liquidTensionNm * rPore * cosTheta ) / ( 2.f * mu );
	const float hWashburn = mSqrt( mMax( 0.f, washburnCoeff * contactSeconds ) );
	const float mSorptivity =
		p.sorptivityKgM2RootS > 0.f ? p.sorptivityKgM2RootS * mSqrt( contactSeconds ) : 0.f;
	const float capPorosity = mMax( 1.e-4f, p.capillaryPorosity );
	const float mWashburn = hWashburn * capPorosity * liquidDensityKgM3;
	// Blend Washburn capillary kinetics with measured sorptivity when both are positive.
	const float mDriven = ( mSorptivity > 0.f ) ? ( 0.5f * ( mSorptivity + mWashburn ) ) : mWashburn;
	const float availableKgM2 = availableFilmMm * 1.e-3f * liquidDensityKgM3;
	// Active capillary zone depth bounds maximum saturation.
	const float skinDepthM = mMax( 1.e-4f, synth.washburnSkinDepthM );
	const float maxStoreKgM2 = skinDepthM * p.connectedPorosity * liquidDensityKgM3;
	const float absorbed = mMin( mDriven, mMin( availableKgM2, maxStoreKgM2 ) );
	const float depthM = absorbed / mMax( 1.e-5f, capPorosity * liquidDensityKgM3 );
	const float sat01 = mSaturate( absorbed / mMax( 1.e-6f, maxStoreKgM2 ) );
	const float swell = p.moistureSwellingCoeff * sat01;
	return { depthM, absorbed, sat01, swell };
}

inline WashburnState washburnImbibition( PorousTrait p, float contactSeconds, float availableFilmMm,
										 float liquidDensityKgM3, float liquidViscosityPaS,
										 float liquidTensionNm ) {
	return washburnImbibition( p, contactSeconds, availableFilmMm, liquidDensityKgM3, liquidViscosityPaS,
							   liquidTensionNm, defaultMaterialSynthesisParams() );
}

struct FrostPhaseState {
	float freezingK;
	float iceFraction01;
	float glazeRatio01;
	float effectiveFriction;
	float iceCrustToughnessJm2;
	float opticalRoughnessTarget;
	float effectiveIor;
	float stiffnessBoost;
};
static_assert( sizeof( FrostPhaseState ) == 32, "FrostPhaseState ABI" );

// Continuous frost & black-ice phase transition from temperature, wetness & salinity.
inline FrostPhaseState evaluateFrostPhase( float surfaceTempK, float wetness01, float frostCover01,
										   float salinityGkg, float dryFriction, float wetFriction,
										   MaterialSynthesisParams synth ) {
	using namespace detail;
	const float s = mClamp( salinityGkg, 0.f, 42.f );
	// UNESCO-linearized brine freezing point depression.
	const float tFreeze = 273.1525f - 0.054f * s;
	const float freezeRamp = mSmoothstep( tFreeze + synth.frostFreezeRampUpperK,
										  tFreeze - synth.frostFreezeRampLowerK, surfaceTempK );
	const float waterAvail = mSaturate( wetness01 + frostCover01 );
	const float ice01 = freezeRamp * waterAvail;
	// Liquid film freezing produces smooth glaze/black ice; frost deposition produces crystalline rime.
	const float glaze =
		ice01 > 1.e-5f ? mSaturate( wetness01 / mMax( 1.e-4f, wetness01 + frostCover01 ) ) : 0.f;
	const float liquidFriction = mMix( dryFriction, wetFriction, mSaturate( wetness01 ) );
	const float frozenFriction = mMix( synth.frostRimeFriction, synth.frostGlazeFriction, glaze );
	const float effFriction = mMix( liquidFriction, frozenFriction, ice01 );
	const float roughTarget = mMix( 0.56f, 0.055f, glaze );
	const float effIor = mMix( 1.333f, 1.309f, ice01 );
	// Glaze ice crust fracture energy ~1.2-2.5 J/m^2; frozen pore water stiffens soft beds strongly.
	const float crustToughness = mMix( 0.8f, 2.4f, glaze ) * ice01;
	const float stiffBoost = 1.f + synth.frostStiffnessBoostScale * ice01 * mSaturate( wetness01 + 0.25f );
	return { tFreeze, ice01, glaze, effFriction, crustToughness, roughTarget, effIor, stiffBoost };
}

inline FrostPhaseState evaluateFrostPhase( float surfaceTempK, float wetness01, float frostCover01,
										   float salinityGkg, float dryFriction, float wetFriction ) {
	return evaluateFrostPhase( surfaceTempK, wetness01, frostCover01, salinityGkg, dryFriction, wetFriction,
							   defaultMaterialSynthesisParams() );
}

inline AcousticFractureResponse synthesizeAcousticFracture( BulkTrait bulk, MechanicalTrait mech,
															PorousTrait porous, float poreSaturation01,
															float iceFraction01,
															MaterialSynthesisParams synth ) {
	using namespace detail;
	const float rhoEff = bulk.densityKgM3 + porous.connectedPorosity * poreSaturation01 * 1000.f;
	// Pore ice (K_ice ~= 8.9 GPa) stiffens soft/porous beds toward ice stiffness without inflating intact rock/metal.
	const float kIceBulkPa = 8.9e9f;
	const float kBase = mMax( 1.e6f, bulk.bulkModulusPa );
	const float kEff = ( kBase < kIceBulkPa )
						   ? mMin( kIceBulkPa, kBase * ( 1.f + 1.8f * iceFraction01 ) )
						   : ( kBase + porous.connectedPorosity * poreSaturation01 * iceFraction01 * kIceBulkPa );
	const float cEff = mSqrt( kEff / mMax( 1.f, rhoEff ) );
	const float zRayl = rhoEff * cEff;
	// Characteristic impact ring pitch scales with wave speed and flexural modulus.
	const float ringHz = mClamp( 0.045f * cEff + 180.f * mSaturate( mech.restitution ), 65.f, 4800.f );
	// Open water-filled pores mute high-frequency ring via viscous Biot dissipation.
	const float wetMute =
		mSaturate( synth.acousticWetMuteScale * poreSaturation01 * ( 0.35f + porous.connectedPorosity ) );
	const float damping = mClamp(
		0.04f + 0.55f * ( 1.f - mech.restitution ) + 0.32f * wetMute - 0.14f * iceFraction01, 0.02f, 0.96f );
	const float brittleEnergy =
		mMax( 0.5f, mech.fractureToughnessJm2 * ( 1.f - 0.35f * iceFraction01 ) + 2.2f * iceFraction01 );
	const float impactGain = mSaturate( zRayl / 1.4e7f );
	const float iceCrackPa = iceFraction01 > 0.05f ? mMix( 6.e5f, 2.2e6f, iceFraction01 ) : 0.f;
	const float scuffScale = mClamp( 0.4f + 1.2f * mech.dryFriction - 0.35f * iceFraction01, 0.1f, 2.5f );
	return { zRayl, ringHz, damping, brittleEnergy, impactGain, wetMute, iceCrackPa, scuffScale };
}

inline AcousticFractureResponse synthesizeAcousticFracture( BulkTrait bulk, MechanicalTrait mech,
															PorousTrait porous, float poreSaturation01,
															float iceFraction01 ) {
	return synthesizeAcousticFracture( bulk, mech, porous, poreSaturation01, iceFraction01,
									   defaultMaterialSynthesisParams() );
}

// ---------------------------------------------------------------------------
// Location-Aware Programmatic Material Synthesizer (Identical on CPU & GPU!).
// ---------------------------------------------------------------------------
struct LocalMaterialQuery {
	Vec4 worldPosCmAndTide; // xyz = world position (cm), w = tide elevation (cm)
	uint32_t districtId;	// 0..5 district archetype index
	uint32_t zone;			// StreetZone enum
	float shelterExposure;	// 0 = fully sheltered, 1 = open sky
	float ageYears;			// < 0 to synthesize deterministically from district lot
	float wear01;			// 0..1 traffic/service wear override or floor
	float wetness01;		// 0..1 surface wetness
	float wetDurationS;		// seconds of liquid contact (Washburn h ~ sqrt(t))
	float surfaceTempK;		// local surface temperature K (frost/ice transition)
	float salinityGkg;		// dissolved salt g/kg (0 fresh, ~35 brackish/tidal canal)
	float frostCover01;		// 0..1 deposited frost / rime cover
	float mudSnowCover01;	// 0..1 loose mud/silt/snow overlay factor
	uint32_t variationSeed;
};
static_assert( sizeof( LocalMaterialQuery ) == 64, "LocalMaterialQuery ABI" );

struct LocalMaterialProfile {
	MaterialId primaryStockId;
	MaterialId depositStockId;
	TraitMask activeTraits;
	uint32_t variationHash;
	BulkTrait bulk;
	PorousTrait porous;
	MechanicalTrait mechanical;
	ThermalTrait thermal;
	OpticalTrait optical;
	DepositTrait deposit;
	AnisotropyTrait anisotropy;
	AcousticFractureResponse acoustic;
	Vec4 stateMetrics;	 // x=effWetness, y=effWear, z=polish01, w=jointFraction
	Vec4 phaseMetrics;	 // x=poreSaturation01, y=iceFraction01, z=patina01, w=biofilmTide01
	Vec4 depositMetrics; // x=dustDepthMm, y=washburnDepthMm, z=effFriction, w=swellingStrain
};
static_assert( sizeof( LocalMaterialProfile ) == 352, "LocalMaterialProfile ABI" );

namespace detail {
struct StockBaseline {
	uint32_t groupId;
	float densityKgM3;
	float youngsPa;
	float yieldPa;
	float fractureJm2;
	float dryFriction;
	float wetFriction;
	float restitution;
	float porosity;
	float capPorosity;
	float sorptivity;
	float conductivityMps;
	float manningN;
	float advDeg;
	float recDeg;
	float durabilityJm2;
	float compliancePerPa;
	float albedoR, albedoG, albedoB;
	float roughness;
	float microRoughM;
	float metallic;
	float thermalCp;
	float thermalK;
	float grainDiamM;
	float erosionPa;
	float erodibility;
};

// Shared deterministic physical/optical baseline.
// Direct O(1) indexed lookup table shared between C++20 (constexpr std::array) and Metal (constant array).
#ifdef __METAL_VERSION__
constant StockBaseline kStockBaselines[StockCount] =
#else
inline constexpr std::array<StockBaseline, StockCount> kStockBaselines = {
#endif
	{
		// 0: StockWhin
		{ 1u,	   2910.f,	 6.8e10f, 1.45e8f, 120.f, 0.72f,   0.56f,	 0.14f,	 0.005f, 0.0038f,
		  0.0007f, 2.e-12f,	 0.013f,  75.f,	   32.f,  1700.f,  1.3e-11f, 0.145f, 0.155f, 0.170f,
		  0.65f,   0.00026f, 0.f,	  820.f,   2.4f,  0.0004f, 0.f,		 0.f },
		// 1: StockCornish
		{ 1u,	   2640.f,	 5.6e10f, 1.85e8f, 110.f, 0.74f,   0.58f,	 0.15f,	 0.006f, 0.0052f,
		  0.0010f, 2.4e-12f, 0.014f,  71.f,	   28.f,  1500.f,  1.7e-11f, 0.245f, 0.240f, 0.232f,
		  0.60f,   0.00035f, 0.f,	  790.f,   2.9f,  0.0007f, 0.f,		 0.f },
		// 2: StockSett
		{ 1u,	   2620.f,	 5.2e10f, 1.55e8f, 95.f, 0.71f,	  0.54f,	0.14f,	0.017f, 0.011f,
		  0.0020f, 5.e-11f,	 0.013f,  62.f,	   26.f, 1350.f,  1.6e-11f, 0.185f, 0.185f, 0.182f,
		  0.63f,   0.00041f, 0.f,	  810.f,   2.5f, 0.0012f, 0.f,		0.f },
		// 3: StockPennant
		{ 1u,	  2416.f,	3.1e10f, 9.3e7f, 72.f, 0.76f,	 0.60f,	   0.12f,  0.079f, 0.060f,
		  0.015f, 7.e-10f,	0.015f,	 64.f,	 20.f, 880.f,	 3.4e-11f, 0.210f, 0.205f, 0.195f,
		  0.67f,  0.00027f, 0.f,	 840.f,	 2.1f, 0.00018f, 0.f,	   0.f },
		// 4: StockYork
		{ 1u,	  2390.f,	2.9e10f, 1.34e8f, 68.f, 0.78f,	  0.62f,	0.12f,	0.089f, 0.069f,
		  0.021f, 9.e-10f,	0.016f,	 61.f,	  17.f, 760.f,	  3.8e-11f, 0.285f, 0.265f, 0.220f,
		  0.68f,  0.00031f, 0.f,	 850.f,	  2.0f, 0.00024f, 0.f,		0.f },
		// 5: StockCleft
		{ 1u,	  2250.f,	2.4e10f, 7.2e7f, 58.f, 0.80f,	 0.64f,	   0.11f,  0.141f, 0.095f,
		  0.038f, 3.e-9f,	0.018f,	 67.f,	 24.f, 580.f,	 4.7e-11f, 0.230f, 0.220f, 0.200f,
		  0.64f,  0.00065f, 0.f,	 860.f,	 1.8f, 0.00041f, 0.f,	   0.f },
		// 6: StockKiln
		{ 2u,	 1780.f,   1.4e10f, 2.2e7f, 36.f,  0.77f,	 0.61f,	   0.11f,  0.26f,  0.18f,
		  0.12f, 2.5e-8f,  0.015f,	54.f,	15.f,  380.f,	 1.2e-10f, 0.310f, 0.155f, 0.110f,
		  0.74f, 0.00048f, 0.f,		840.f,	0.78f, 0.00035f, 0.f,	   0.f },
		// 7: StockStockBrick
		{ 2u,	 1780.f,   1.4e10f, 2.2e7f, 36.f,  0.77f,	 0.61f,	   0.11f,  0.26f,  0.18f,
		  0.12f, 2.5e-8f,  0.015f,	54.f,	15.f,  380.f,	 1.2e-10f, 0.310f, 0.155f, 0.110f,
		  0.74f, 0.00048f, 0.f,		840.f,	0.78f, 0.00035f, 0.f,	   0.f },
		// 8: StockPine
		{ 3u,	  640.f,	1.1e10f, 4.2e7f, 42.f,	0.66f,	  0.48f,	0.16f,	0.46f,	0.36f,
		  0.009f, 4.e-9f,	0.013f,	 86.f,	 44.f,	780.f,	  1.1e-10f, 0.195f, 0.140f, 0.095f,
		  0.56f,  0.00022f, 0.f,	 1600.f, 0.16f, 0.00015f, 0.f,		0.f },
		// 9: StockOak
		{ 3u,	  640.f,	1.1e10f, 4.2e7f, 42.f,	0.66f,	  0.48f,	0.16f,	0.46f,	0.36f,
		  0.009f, 4.e-9f,	0.013f,	 86.f,	 44.f,	780.f,	  1.1e-10f, 0.195f, 0.140f, 0.095f,
		  0.56f,  0.00022f, 0.f,	 1600.f, 0.16f, 0.00015f, 0.f,		0.f },
		// 10: StockSlateRoof
		{ 1u,	   2730.f,	 4.8e10f, 1.15e8f, 64.f, 0.58f,	   0.40f,	 0.16f,	 0.009f, 0.004f,
		  0.0006f, 3.e-12f,	 0.011f,  80.f,	   41.f, 380.f,	   2.0e-11f, 0.110f, 0.120f, 0.138f,
		  0.45f,   0.00012f, 0.f,	  760.f,   2.1f, 0.00007f, 0.f,		 0.f },
		// 11: StockRag
		{ 1u,	  2480.f,	4.4e10f, 1.30e8f, 82.f, 0.72f,	  0.55f,	0.15f,	0.045f, 0.025f,
		  0.014f, 1.2e-9f,	0.016f,	 66.f,	  25.f, 820.f,	  2.8e-11f, 0.250f, 0.242f, 0.215f,
		  0.62f,  0.00050f, 0.f,	 810.f,	  2.2f, 0.00040f, 0.f,		0.f },
		// 12: StockDust (default)
		{ 4u,	  1350.f,	3.5e7f, 6.5e4f, 4.0f,  0.68f,	 0.45f,	 0.05f,	 0.48f,	 0.28f,
		  0.045f, 4.e-6f,	0.022f, 78.f,	26.f,  6.0f,	 2.e-7f, 0.260f, 0.235f, 0.205f,
		  0.88f,  0.00018f, 0.f,	920.f,	0.55f, 0.00008f, 0.14f,	 0.0020f },
		// 13: StockLime
		{ 4u,	  1350.f,	3.5e7f, 6.5e4f, 4.0f,  0.68f,	 0.45f,	 0.05f,	 0.48f,	 0.28f,
		  0.045f, 4.e-6f,	0.022f, 78.f,	26.f,  6.0f,	 2.e-7f, 0.260f, 0.235f, 0.205f,
		  0.88f,  0.00018f, 0.f,	920.f,	0.55f, 0.00008f, 0.14f,	 0.0020f },
		// 14: StockClay
		{ 4u,	  1180.f,	1.8e7f, 4.2e4f, 2.5f,  0.62f,	 0.31f,	 0.03f,	 0.54f,	 0.40f,
		  0.068f, 6.e-7f,	0.028f, 72.f,	24.f,  3.5f,	 4.e-7f, 0.135f, 0.112f, 0.088f,
		  0.74f,  0.00032f, 0.f,	1350.f, 0.85f, 0.00004f, 0.22f,	 0.0012f },
		// 15: StockWort
		{ 4u,	  1180.f,	1.8e7f, 4.2e4f, 2.5f,  0.62f,	 0.31f,	 0.03f,	 0.54f,	 0.40f,
		  0.068f, 6.e-7f,	0.028f, 72.f,	24.f,  3.5f,	 4.e-7f, 0.135f, 0.112f, 0.088f,
		  0.74f,  0.00032f, 0.f,	1350.f, 0.85f, 0.00004f, 0.22f,	 0.0012f },
		// 16: StockPointing
		{ 7u,	 1620.f,   3.2e9f, 4.0e6f, 10.f,  0.78f,	0.62f,	0.08f,	0.36f,	0.22f,
		  0.11f, 1.5e-5f,  0.020f, 44.f,   12.f,  85.f,		4.e-9f, 0.335f, 0.315f, 0.270f,
		  0.83f, 0.00045f, 0.f,	   860.f,  0.95f, 0.00048f, 0.35f,	0.0008f },
		// 17: StockSand
		{ 7u,	 1620.f,   3.2e9f, 4.0e6f, 10.f,  0.78f,	0.62f,	0.08f,	0.36f,	0.22f,
		  0.11f, 1.5e-5f,  0.020f, 44.f,   12.f,  85.f,		4.e-9f, 0.335f, 0.315f, 0.270f,
		  0.83f, 0.00045f, 0.f,	   860.f,  0.95f, 0.00048f, 0.35f,	0.0008f },
		// 18: StockGrit
		{ 4u,	  1350.f,	3.5e7f, 6.5e4f, 4.0f,  0.68f,	 0.45f,	 0.05f,	 0.48f,	 0.28f,
		  0.045f, 4.e-6f,	0.022f, 78.f,	26.f,  6.0f,	 2.e-7f, 0.260f, 0.235f, 0.205f,
		  0.88f,  0.00018f, 0.f,	920.f,	0.55f, 0.00008f, 0.14f,	 0.0020f },
		// 19: StockSilt
		{ 4u,	  1180.f,	1.8e7f, 4.2e4f, 2.5f,  0.62f,	 0.31f,	 0.03f,	 0.54f,	 0.40f,
		  0.068f, 6.e-7f,	0.028f, 72.f,	24.f,  3.5f,	 4.e-7f, 0.135f, 0.112f, 0.088f,
		  0.74f,  0.00032f, 0.f,	1350.f, 0.85f, 0.00004f, 0.22f,	 0.0012f },
		// 20: StockAsphalt
		{ 8u,	   2250.f,	 3.5e9f, 7.0e6f, 28.f,	0.82f,	  0.63f,	0.08f,	0.018f, 0.006f,
		  0.0002f, 1.e-12f,	 0.012f, 99.f,	 53.f,	435.f,	  3.7e-10f, 0.072f, 0.074f, 0.078f,
		  0.53f,   0.00019f, 0.f,	 920.f,	 0.75f, 0.00065f, 0.f,		0.f },
		// 21: StockWoodBlock
		{ 3u,	  640.f,	1.1e10f, 4.2e7f, 42.f,	0.66f,	  0.48f,	0.16f,	0.46f,	0.36f,
		  0.009f, 4.e-9f,	0.013f,	 86.f,	 44.f,	780.f,	  1.1e-10f, 0.195f, 0.140f, 0.095f,
		  0.56f,  0.00022f, 0.f,	 1600.f, 0.16f, 0.00015f, 0.f,		0.f },
		// 22: StockTarBlock
		{ 3u,	  780.f,	1.1e10f, 4.2e7f, 42.f,	0.62f,	  0.44f,	0.16f,	0.27f,	0.12f,
		  0.002f, 1.e-10f,	0.013f,	 114.f,	 68.f,	780.f,	  1.1e-10f, 0.075f, 0.068f, 0.062f,
		  0.44f,  0.00022f, 0.f,	 1600.f, 0.16f, 0.00015f, 0.f,		0.f },
		// 23: StockMacadam
		{ 4u,	  2100.f,  4.2e8f, 3.5e5f, 12.f, 0.76f,	  0.57f,  0.07f,	0.19f,	0.09f,
		  0.028f, 8.e-6f,  0.023f, 68.f,   22.f, 178.f,	  8.e-9f, 0.195f,	0.188f, 0.175f,
		  0.69f,  0.0014f, 0.f,	   880.f,  1.2f, 0.0045f, 2.97f,  0.000013f },
		// 24: StockIron
		{ 9u,	 7130.f,   1.2e11f, 2.4e8f, 3200.f, 0.45f,	0.29f,	 0.28f,	 0.f,	 0.f,
		  0.f,	 0.f,	   0.012f,	85.f,	33.f,	6800.f, 8.e-12f, 0.220f, 0.212f, 0.205f,
		  0.42f, 0.00015f, 0.92f,	460.f,	52.f,	0.f,	0.f,	 0.f },
		// 25: StockOxide
		{ 4u,	  1350.f,	3.5e7f, 6.5e4f, 4.0f,  0.68f,	 0.45f,	 0.05f,	 0.48f,	 0.28f,
		  0.045f, 4.e-6f,	0.022f, 78.f,	26.f,  6.0f,	 2.e-7f, 0.260f, 0.235f, 0.205f,
		  0.88f,  0.00018f, 0.f,	920.f,	0.55f, 0.00008f, 0.14f,	 0.0020f },
		// 26: StockFlint
		{ 1u,	  2480.f,	4.4e10f, 1.30e8f, 82.f, 0.72f,	  0.55f,	0.15f,	0.045f, 0.025f,
		  0.014f, 1.2e-9f,	0.016f,	 66.f,	  25.f, 820.f,	  2.8e-11f, 0.250f, 0.242f, 0.215f,
		  0.62f,  0.00050f, 0.f,	 810.f,	  2.2f, 0.00040f, 0.f,		0.f },
		// 27: StockEngineering
		{ 2u,	 1780.f,   1.4e10f, 2.2e7f, 36.f,  0.77f,	 0.61f,	   0.11f,  0.26f,  0.18f,
		  0.12f, 2.5e-8f,  0.015f,	54.f,	15.f,  380.f,	 1.2e-10f, 0.310f, 0.155f, 0.110f,
		  0.74f, 0.00048f, 0.f,		840.f,	0.78f, 0.00035f, 0.f,	   0.f },
		// 28: StockBrickDust
		{ 4u,	  1350.f,	3.5e7f, 6.5e4f, 4.0f,  0.68f,	 0.45f,	 0.05f,	 0.48f,	 0.28f,
		  0.045f, 4.e-6f,	0.022f, 78.f,	26.f,  6.0f,	 2.e-7f, 0.260f, 0.235f, 0.205f,
		  0.88f,  0.00018f, 0.f,	920.f,	0.55f, 0.00008f, 0.14f,	 0.0020f },
		// 29: StockAsh
		{ 4u,	  1350.f,	3.5e7f, 6.5e4f, 4.0f,  0.68f,	 0.45f,	 0.05f,	 0.48f,	 0.28f,
		  0.045f, 4.e-6f,	0.022f, 78.f,	26.f,  6.0f,	 2.e-7f, 0.260f, 0.235f, 0.205f,
		  0.88f,  0.00018f, 0.f,	920.f,	0.55f, 0.00008f, 0.14f,	 0.0020f },
		// 30: StockGrease
		{ 4u,	  1350.f,	3.5e7f, 6.5e4f, 4.0f,  0.68f,	 0.45f,	 0.05f,	 0.48f,	 0.28f,
		  0.045f, 4.e-6f,	0.022f, 78.f,	26.f,  6.0f,	 2.e-7f, 0.260f, 0.235f, 0.205f,
		  0.88f,  0.00018f, 0.f,	920.f,	0.55f, 0.00008f, 0.14f,	 0.0020f },
		// 31: StockStable
		{ 4u,	  1180.f,	1.8e7f, 4.2e4f, 2.5f,  0.62f,	 0.31f,	 0.03f,	 0.54f,	 0.40f,
		  0.068f, 6.e-7f,	0.028f, 72.f,	24.f,  3.5f,	 4.e-7f, 0.135f, 0.112f, 0.088f,
		  0.74f,  0.00032f, 0.f,	1350.f, 0.85f, 0.00004f, 0.22f,	 0.0012f },
	}
#ifdef __METAL_VERSION__
;

inline StockBaseline stockBaseline( uint32_t stockId ) {
	return kStockBaselines[stockId < StockCount ? stockId : StockDust];
}
#else
};

inline constexpr StockBaseline stockBaseline( uint32_t stockId ) noexcept {
	return kStockBaselines[stockId < StockCount ? stockId : StockDust];
}

static_assert( kStockBaselines.size() == StockCount );
static_assert( stockBaseline( StockWhin ).densityKgM3 == 2910.f );
static_assert( stockBaseline( StockTarBlock ).densityKgM3 == 780.f );
static_assert( stockBaseline( StockWoodBlock ).densityKgM3 == 640.f );
static_assert( stockBaseline( StockIron ).metallic == 0.92f );
static_assert( stockBaseline( StockStable ).densityKgM3 == 1180.f );
static_assert( stockBaseline( 999u ).densityKgM3 == 1350.f );
#endif

inline uint32_t selectRoadStock( uint32_t trade, uint32_t bay, float cut, bool repair ) {
	if ( repair )
		return cut < .14f ? StockEngineering : cut < .61f ? StockSett : StockWhin;
	const float campaign = mGrain( bay, 53u );
	if ( trade == 1u )
		return cut < .68f ? StockWhin : cut < .92f ? StockPennant : StockSett;
	if ( trade == 2u && campaign < .64f )
		return StockMacadam;
	if ( trade == 3u )
		return cut < .32f ? StockFlint : cut < .91f ? StockSett : StockWhin;
	if ( trade == 4u && campaign < .52f )
		return cut < .84f ? StockWoodBlock : StockTarBlock;
	if ( trade == 5u && campaign < .32f )
		return StockAsphalt;
	if ( trade == 5u && campaign < .76f )
		return cut < .73f ? StockTarBlock : StockWoodBlock;
	return cut < .08f ? StockCornish : cut < .36f ? StockWhin : cut < .81f ? StockSett : StockPennant;
}
} // namespace detail

inline LocalMaterialProfile synthesizeLocalMaterial( LocalMaterialQuery q, MaterialSynthesisParams synth ) {
	using namespace detail;
	const float wx = q.worldPosCmAndTide.x;
	const float wy = q.worldPosCmAndTide.y;
	const float wz = q.worldPosCmAndTide.z;
	const float tideCm = q.worldPosCmAndTide.w;

	// Deterministic world-anchored lot & stone addressing.
	const int32_t blockX = mCourseIndex( wx + 2500.f, 5000.f );
	const int32_t blockY = mCourseIndex( wy + 2500.f, 5000.f );
	const uint32_t blockHash = mWard( blockX, blockY );
	const uint32_t lotHash = mWard( mCourseIndex( wx, 317.f ), mCourseIndex( wy, 403.f ) );
	const uint32_t patchHash = mWard( mCourseIndex( wx + 55.f, 195.f ), mCourseIndex( wy + 74.f, 181.f ) );
	const float coursePitch = ( q.zone < 7u ) ? mMax( 1.f, synth.zoneCoursePitchCm[q.zone] ) : 25.f;
	const int32_t stoneI = mCourseIndex( wx, coursePitch );
	const int32_t stoneJ = mCourseIndex( wy, coursePitch * 0.5f );
	const int32_t stoneK = mCourseIndex( wz, 16.f );
	const uint32_t stoneHash = mPermute( mWard( stoneI, stoneJ ) ^ ( uint32_t( stoneK ) * 0x57b5b559u ) ^
										 ( q.zone * 0x9e3779b9u ) ^ q.variationSeed );

	const float patchVal = mGrain( patchHash, 14u );
	const bool repaired = patchVal > 0.855f;
	const float cut = 0.81f * mGrain( stoneHash, 9u ) + 0.19f * mGrain( lotHash, 11u );
	const float ageRand = mSaturate( 0.47f * mGrain( lotHash, 22u ) + 0.38f * mGrain( blockHash, 8u ) +
									 0.15f * mGrain( stoneHash, 3u ) );
	const float years = q.ageYears >= 0.f
							? q.ageYears
							: ( repaired ? 0.25f + 4.f * mGrain( patchHash, 19u ) : 7.f + 63.f * ageRand );
	const float age01 = mSaturate( years / 70.f );

	// Joint proximity inside repeating course module.
	const float localU = wx - float( stoneI ) * coursePitch;
	const float localV = wy - float( stoneJ ) * ( coursePitch * 0.5f );
	const float distEdge =
		mMin( mMin( localU, coursePitch - localU ), mMin( localV, coursePitch * 0.5f - localV ) );
	const float groutHalfCm = 0.35f + 0.22f * mGrain( stoneHash, 8u );
	const float jointFrac = 1.f - mSmoothstep( groutHalfCm * 0.4f, groutHalfCm + 0.9f, distEdge );

	// Select primary architectural stock and loose deposit stock by district & zone.
	uint32_t primaryId = StockSett;
	if ( q.zone == ZoneFootway ) {
		primaryId = repaired ? StockRag
							 : ( q.districtId == 1u ? ( cut < 0.71f ? StockCleft : StockPennant )
													: ( cut < 0.74f ? StockYork : StockCleft ) );
	} else if ( q.zone == ZoneKerb ) {
		primaryId = cut < 0.25f ? StockCornish : StockSett;
	} else if ( q.zone == ZoneChannel ) {
		primaryId = cut < 0.72f ? StockWhin : StockSett;
	} else if ( q.zone == ZoneWall ) {
		primaryId = ( q.districtId == 1u || q.districtId == 0u )
						? ( cut < 0.45f ? StockRag : StockStockBrick )
						: ( cut < 0.30f ? StockKiln : StockStockBrick );
	} else if ( q.zone == ZoneRoof ) {
		primaryId = cut < 0.88f ? StockSlateRoof : StockIron;
	} else if ( q.zone == ZoneCanal ) {
		primaryId = cut < 0.58f ? StockRag : StockWhin;
	} else {
		primaryId = selectRoadStock( q.districtId, blockHash, cut, repaired );
	}
	const bool isBound = ( primaryId == StockAsphalt || primaryId == StockMacadam || primaryId == StockIron );
	if ( !isBound && jointFrac > 0.62f )
		primaryId = ( q.zone == ZoneChannel || q.zone == ZoneKerb || q.zone == ZoneWall || patchVal < 0.32f )
						? StockPointing
						: StockSand;

	const float depRand = mGrain( stoneHash, 31u );
	uint32_t depositId = StockDust;
	if ( q.zone == ZoneCanal )
		depositId = StockSilt;
	else if ( q.zone == ZoneChannel )
		depositId = depRand > 0.59f ? StockSilt : StockAsh;
	else if ( q.districtId == 1u )
		depositId = depRand < 0.48f ? StockDust : StockGrit;
	else if ( q.districtId == 2u )
		depositId = depRand < 0.61f ? StockClay : StockWort;
	else if ( q.districtId == 4u )
		depositId = depRand < 0.56f ? StockStable : StockBrickDust;
	else
		depositId = depRand < 0.55f ? StockClay : StockDust;

	const StockBaseline base = stockBaseline( primaryId );
	const StockBaseline dep = stockBaseline( depositId );

	// Exposure, tide capillary band, traffic polish, oxidation patina & distress.
	const float exposure = mSaturate( q.shelterExposure );
	const float aboveTideCm = wz - tideCm;
	const float submerged01 = 1.f - mSmoothstep( -2.f, 18.f, aboveTideCm );
	const float tideCapillary01 =
		( q.zone == ZoneCanal || aboveTideCm < 65.f ) ? ( 1.f - mSmoothstep( -5.f, 55.f, aboveTideCm ) ) : 0.f;
	const float biofilm01 = mSaturate( ( 1.f - mSmoothstep( -10.f, 42.f, aboveTideCm ) ) *
									   ( 0.45f + 0.55f * age01 ) * ( q.zone == ZoneCanal ? 1.f : 0.4f ) );

	const float effWet = mSaturate( mMax( q.wetness01, mMax( submerged01, 0.72f * tideCapillary01 ) ) );
	const float effWear =
		mSaturate( mMax( q.wear01, 0.12f + 0.48f * age01 + 0.18f * mGrain( stoneHash, 7u ) ) );
	const float polish01 = ( primaryId == StockPointing || primaryId == StockSand )
							   ? 0.f
							   : mSaturate( 0.52f * effWear + 0.25f * age01 - 0.22f * jointFrac );
	const float patina01 = mSaturate( age01 * ( 0.35f + 0.65f * exposure ) * ( 0.45f + 0.55f * effWet ) );

	const float shift = mGrain( stoneHash, 0x74a7u ) - 0.5f;
	const float distress = mSaturate( effWear * ( 0.4f + 0.6f * age01 ) + 0.25f * jointFrac );

	// Construct base PorousTrait modulated by wear/variation.
	PorousTrait porous{};
	porous.connectedPorosity = mClamp( base.porosity * ( 1.f + 0.12f * shift + 0.16f * distress ), 0.f, 0.95f );
	porous.capillaryPorosity =
		mMin( porous.connectedPorosity, base.capPorosity * ( 1.f + 0.12f * shift + 0.08f * distress ) );
	porous.poreRadiusM = ( base.groupId == 1u ) ? 2.5e-6f : ( base.groupId == 3u ) ? 1.2e-5f : 4.0e-5f;
	porous.sorptivityKgM2RootS = base.sorptivity * ( 1.f + 0.13f * shift + 0.19f * distress );
	porous.hydraulicConductivityMps = base.conductivityMps * ( 1.f + 0.25f * shift + 0.55f * distress );
	porous.advancingContactDeg = base.advDeg;
	porous.recedingContactDeg = base.recDeg;
	porous.manningN = base.manningN * ( 1.f + 0.10f * shift + 0.14f * distress );
	porous.moistureSwellingCoeff = ( base.groupId == 3u ) ? 0.045f : ( base.groupId == 4u ) ? 0.030f : 0.0004f;
	porous.retainedDetentionMm =
		mMax( 0.02f, base.microRoughM * 1400.f * ( 1.f + 0.22f * shift + 0.28f * distress ) );
	porous.drainSeconds = ( base.groupId == 3u ) ? 15.f : 32.f;
	porous.fallingFraction = 0.38f;

	// Time-evolving capillary Washburn imbibition.
	const float contactSec =
		q.wetDurationS > 0.f ? q.wetDurationS : ( effWet > 0.01f ? effWet * effWet * 900.f : 0.f );
	const WashburnState wb = washburnImbibition( porous, contactSec, effWet * 2.5f + submerged01 * 50.f, 998.2f,
												 0.001002f, 0.0728f, synth );
	const float poreSat = mMax( wb.poreSaturation01, submerged01 );

	// Frost & black-ice phase transition.
	const float tempK = q.surfaceTempK > 150.f ? q.surfaceTempK : 285.15f;
	const float salinity = q.zone == ZoneCanal ? mMax( q.salinityGkg, 28.f ) : q.salinityGkg;
	const FrostPhaseState frost = evaluateFrostPhase( tempK, effWet, q.frostCover01, salinity, base.dryFriction,
													  base.wetFriction, synth );

	// BulkTrait: water-filled pores raise effective bulk density; pore ice (Ih: E~=9 GPa, K~=8.9 GPa,
	// yield~=5 MPa) stiffens soft/porous beds up to ice stiffness and contributes only via pore volume
	// fraction on intact rock/metal so granite/iron never overshoot past steel.
	const float kIceYoungsPa = 9.0e9f;
	const float kIceBulkPa = 8.9e9f;
	const float kIceYieldPa = 5.0e6f;
	const float poreIceFrac = porous.connectedPorosity * poreSat * frost.iceFraction01;

	BulkTrait bulk{};
	bulk.densityKgM3 = base.densityKgM3 + porous.connectedPorosity * poreSat * 1000.f;
	const float kBase = mMax( 1.e7f, base.youngsPa / ( 3.f * ( 1.f - 2.f * 0.24f ) ) );
	bulk.bulkModulusPa = ( kBase < kIceBulkPa ) ? mMin( kIceBulkPa, kBase * frost.stiffnessBoost )
												: ( kBase + poreIceFrac * kIceBulkPa );
	bulk.soundSpeedMps = mSqrt( bulk.bulkModulusPa / mMax( 1.f, bulk.densityKgM3 ) );
	bulk.acousticImpedanceRayl = bulk.densityKgM3 * bulk.soundSpeedMps;

	// MechanicalTrait: moisture softening on clays/timber, bounded pore-ice stiffening, traffic polish friction.
	MechanicalTrait mech{};
	const float wetSoften = ( base.groupId == 4u || base.groupId == 3u ) ? ( 1.f - 0.45f * poreSat ) : 1.f;
	const float eBase = base.youngsPa * wetSoften;
	mech.youngsModulusPa = ( eBase < kIceYoungsPa ) ? mMin( kIceYoungsPa, eBase * frost.stiffnessBoost )
													: ( eBase + poreIceFrac * kIceYoungsPa );
	const float effStiffBoost = mech.youngsModulusPa / mMax( 1.f, eBase );
	mech.poissonRatio = ( base.groupId == 9u ) ? 0.29f : ( base.groupId == 3u ) ? 0.35f : 0.24f;
	const float yBase = base.yieldPa * wetSoften;
	mech.yieldStressPa = ( yBase < kIceYieldPa ) ? mMin( kIceYieldPa, yBase * frost.stiffnessBoost )
												 : ( yBase + poreIceFrac * kIceYieldPa );
	mech.fractureToughnessJm2 = base.fractureJm2 * ( 1.f - 0.25f * distress ) + frost.iceCrustToughnessJm2;
	mech.dryFriction = base.dryFriction * ( 1.f - 0.16f * polish01 );
	mech.wetFriction = base.wetFriction * ( 1.f - 0.18f * polish01 );
	mech.wornFriction = mMix( mech.dryFriction, mech.wetFriction, effWet ) * ( 1.f - 0.12f * effWear );
	mech.restitution = mClamp( base.restitution * ( 1.f - 0.25f * poreSat ), 0.01f, 0.95f );
	mech.wearDurabilityJm2 = mMax( 0.05f, base.durabilityJm2 * ( 1.f - 0.65f * distress ) );
	mech.compliancePerPa =
		base.compliancePerPa * ( 1.f + 0.52f * distress ) / ( wetSoften * effStiffBoost );
	mech.compressiveStrengthPa = base.yieldPa * 1.15f;
	mech.flexuralStrengthPa = base.yieldPa * 0.14f;

	// ThermalTrait: wet pores increase effective conductivity & heat capacity.
	ThermalTrait thermal{};
	const float waterFrac = porous.connectedPorosity * poreSat;
	thermal.specificHeatJkgK = base.thermalCp * ( 1.f - waterFrac ) + 4182.f * waterFrac;
	thermal.thermalConductivityWmK = base.thermalK + 0.60f * waterFrac + 1.6f * frost.iceFraction01 * waterFrac;
	thermal.emissivity = ( base.groupId == 9u ) ? mMix( 0.35f, 0.82f, patina01 ) : 0.92f;
	thermal.latentHeatJkg = 333500.f * frost.iceFraction01;
	thermal.meltPointK = ( base.groupId == 9u ) ? 1480.f : 1650.f;
	thermal.boilPointK = 3000.f;
	thermal.ignitionPointK = ( base.groupId == 3u ) ? 573.f : ( base.groupId == 8u ) ? 640.f : 0.f;
	thermal.thermalExpansionPerK = ( base.groupId == 9u ) ? 1.15e-5f : 8.5e-6f;

	// Loose deposit cover: sheltered corners accumulate dust; exposed channels trap silt; mud/snow overlays.
	const float dustMm = ( 0.08f + 0.65f * ( 1.f - exposure ) + 0.45f * jointFrac + 1.8f * q.mudSnowCover01 ) *
						 ( 1.f - 0.55f * polish01 );
	const float depositBlend = mSaturate( q.mudSnowCover01 * 0.85f + dustMm * 0.18f );

	DepositTrait deposit{};
	deposit.grainDensityKgM3 = dep.densityKgM3 * 1.15f;
	deposit.grainDiameterM = mMax( 1.e-6f, dep.grainDiamM );
	deposit.erosionShearThresholdPa = mMax( 0.05f, dep.erosionPa * ( 1.f - 0.35f * distress ) );
	deposit.depositShearThresholdPa = deposit.erosionShearThresholdPa * 0.45f;
	deposit.erodibilityKgM2SPa = dep.erodibility * ( 1.f + 0.55f * distress );
	deposit.wetBindingFactor = 1.f + 1.6f * effWet;
	deposit.captureMps = 0.42f;
	deposit.launchMps = 0.78f;

	// OpticalTrait: per-stone albedo variation, rust/lime patina, biofilm tide band,
	// Washburn wet darkening, specular film smoothing, and frost/glaze ice optics.
	float r = base.albedoR * ( 1.f + 0.14f * shift );
	float g = base.albedoG * ( 1.f + 0.12f * shift );
	float b = base.albedoB * ( 1.f + 0.10f * shift );
	float rough = mClamp( base.roughness - 0.17f * polish01 + 0.08f * distress, 0.08f, 0.99f );
	float metal = base.metallic;

	// Oxidation patina on metal (iron oxide rust) or lime/soot weathering on masonry.
	if ( base.groupId == 9u ) {
		r = mMix( r, 0.24f, patina01 * 0.75f );
		g = mMix( g, 0.095f, patina01 * 0.75f );
		b = mMix( b, 0.045f, patina01 * 0.75f );
		rough = mMix( rough, 0.82f, patina01 * 0.7f );
		metal = mMix( metal, 0.12f, patina01 * 0.8f );
	} else if ( base.groupId == 2u ) {
		// Subtle lime efflorescence on damp weathered brick.
		const float efflor = patina01 * 0.18f * ( 1.f - effWet );
		r = mMix( r, 0.58f, efflor );
		g = mMix( g, 0.55f, efflor );
		b = mMix( b, 0.49f, efflor );
	}
	// Tidal biofilm algae darkening near canal waterline.
	if ( biofilm01 > 0.01f ) {
		r = mMix( r, 0.038f, biofilm01 * 0.72f );
		g = mMix( g, 0.068f, biofilm01 * 0.72f );
		b = mMix( b, 0.034f, biofilm01 * 0.72f );
		rough = mMix( rough, 0.28f, biofilm01 * 0.5f );
	}
	// Blend loose deposit tint.
	r = mMix( r, dep.albedoR, depositBlend * 0.65f );
	g = mMix( g, dep.albedoG, depositBlend * 0.65f );
	b = mMix( b, dep.albedoB, depositBlend * 0.65f );
	rough = mMix( rough, dep.roughness, depositBlend * 0.5f );

	// Capillary Washburn & surface film wet darkening (stronger in porous stone/brick).
	const float wetDarken =
		mClamp( 0.42f + 0.44f * ( 1.f - mSaturate( porous.connectedPorosity * 3.f ) ), 0.38f, 0.88f );
	const float opticalWet = mSaturate( mMax( effWet, 0.85f * poreSat ) );
	const float darkenScale = mMix( 1.f, wetDarken, opticalWet );
	r *= darkenScale;
	g *= darkenScale;
	b *= darkenScale;
	rough = mMix( rough, 0.075f, effWet * effWet * 0.82f );

	// Frost / glaze ice optical transition.
	if ( frost.iceFraction01 > 0.005f ) {
		const float rimeAlb = mMix( 0.68f, 0.22f, frost.glazeRatio01 );
		r = mMix( r, rimeAlb, frost.iceFraction01 * ( 1.f - 0.65f * frost.glazeRatio01 ) );
		g = mMix( g, rimeAlb * 1.03f, frost.iceFraction01 * ( 1.f - 0.65f * frost.glazeRatio01 ) );
		b = mMix( b, rimeAlb * 1.08f, frost.iceFraction01 * ( 1.f - 0.65f * frost.glazeRatio01 ) );
		rough = mMix( rough, frost.opticalRoughnessTarget, frost.iceFraction01 );
	}

	OpticalTrait optical{};
	optical.albedoRoughness =
		Vec4{ mSaturate( r ), mSaturate( g ), mSaturate( b ), mClamp( rough, 0.04f, 0.99f ) };
	optical.coatingTintIor = Vec4{ mMix( 1.f, 0.88f, biofilm01 ), mMix( 1.f, 0.94f, biofilm01 ), 1.f,
								   effWet > 0.05f || frost.iceFraction01 > 0.05f ? frost.effectiveIor : 1.52f };
	optical.microRoughnessM = base.microRoughM * ( 1.f - 0.51f * polish01 ) * ( 1.f + 0.28f * distress );
	optical.metallic = metal;
	optical.subsurfaceRadiusM = frost.iceFraction01 > 0.1f ? 0.008f * frost.iceFraction01 : 0.f;
	optical.wetDarkenFactor = wetDarken;

	// Directional anisotropy (sett courses, wood grain, iron brush marks).
	const bool swapAxis = ( ( q.zone == ZoneChannel || q.zone == ZoneKerb ) && ( blockX & 1 ) != 0 );
	AnisotropyTrait aniso{};
	aniso.tangentDirX = swapAxis ? 0.f : 1.f;
	aniso.tangentDirY = swapAxis ? 1.f : 0.f;
	aniso.opticalAnisotropy = ( base.groupId == 3u ) ? 0.45f : ( base.groupId == 9u ) ? 0.35f : 0.12f;
	aniso.frictionAlongRatio = ( base.groupId == 3u ) ? 0.88f : 0.95f;
	aniso.frictionAcrossRatio = ( base.groupId == 3u ) ? 1.14f : 1.06f;
	aniso.sorptivityAnisoRatio = ( base.groupId == 3u ) ? 2.4f : 1.0f;
	aniso.grainPitchCm = coursePitch;
	aniso.grooveDepthMm = jointFrac * 4.5f + base.microRoughM * 1000.f;

	const AcousticFractureResponse acoustic =
		synthesizeAcousticFracture( bulk, mech, porous, poreSat, frost.iceFraction01, synth );

	const TraitMask activeTraits = TraitBulk | TraitMechanical | TraitThermal | TraitOptical |
								   TraitAnisotropic |
								   ( porous.connectedPorosity > 0.f ? TraitPorous : TraitNone ) |
								   ( dustMm > 0.01f ? TraitDeposit : TraitNone );

	return {
		primaryId,
		depositId,
		activeTraits,
		stoneHash,
		bulk,
		porous,
		mech,
		thermal,
		optical,
		deposit,
		aniso,
		acoustic,
		Vec4{ effWet, effWear, polish01, jointFrac },
		Vec4{ poreSat, frost.iceFraction01, patina01, biofilm01 },
		Vec4{ dustMm, wb.penetrationDepthM * 1000.f, frost.effectiveFriction, wb.moistureSwellingStrain } };
}

inline LocalMaterialProfile synthesizeLocalMaterial( LocalMaterialQuery q ) {
	return synthesizeLocalMaterial( q, defaultMaterialSynthesisParams() );
}

#ifndef __METAL_VERSION__
// ---------------------------------------------------------------------------
// CPU Material Catalog Records, Strict JSON Schema & Unified MaterialLibrary
//
// Self-contained engine defaults: physically calibrated baseline catalog matches
// Engine/Config/Materials/material_traits_config.json 1-to-1 and can be
// loaded/reloaded at startup or runtime via ConfigRegistry.
// ---------------------------------------------------------------------------
struct MaterialSynthesisConfig {
	float washburnSkinDepthM = 0.012f;
	float frostFreezeRampUpperK = 0.6f;
	float frostFreezeRampLowerK = 1.8f;
	float frostRimeFriction = 0.34f;
	float frostGlazeFriction = 0.085f;
	float frostStiffnessBoostScale = 4.5f;
	float acousticWetMuteScale = 0.55f;
	std::array<float, 7> zoneCoursePitchCm{ 25.f, 25.f, 100.f, 55.f, 22.f, 32.f, 25.f };

	[[nodiscard]] MaterialSynthesisParams toParams() const noexcept {
		MaterialSynthesisParams p{};
		p.washburnSkinDepthM = washburnSkinDepthM;
		p.frostFreezeRampUpperK = frostFreezeRampUpperK;
		p.frostFreezeRampLowerK = frostFreezeRampLowerK;
		p.frostRimeFriction = frostRimeFriction;
		p.frostGlazeFriction = frostGlazeFriction;
		p.frostStiffnessBoostScale = frostStiffnessBoostScale;
		p.acousticWetMuteScale = acousticWetMuteScale;
		for ( size_t i = 0u; i < 7u; ++i ) {
			p.zoneCoursePitchCm[i] = zoneCoursePitchCm[i];
		}
		return p;
	}
};

[[nodiscard]] inline WashburnState washburnImbibition( PorousTrait p, float contactSeconds,
													   float availableFilmMm, float liquidDensityKgM3,
													   float liquidViscosityPaS, float liquidTensionNm,
													   const MaterialSynthesisConfig& cfg ) noexcept {
	return washburnImbibition( p, contactSeconds, availableFilmMm, liquidDensityKgM3, liquidViscosityPaS,
							   liquidTensionNm, cfg.toParams() );
}

[[nodiscard]] inline FrostPhaseState evaluateFrostPhase( float surfaceTempK, float wetness01,
														 float frostCover01, float salinityGkg,
														 float dryFriction, float wetFriction,
														 const MaterialSynthesisConfig& cfg ) noexcept {
	return evaluateFrostPhase( surfaceTempK, wetness01, frostCover01, salinityGkg, dryFriction, wetFriction,
							   cfg.toParams() );
}

[[nodiscard]] inline AcousticFractureResponse
synthesizeAcousticFracture( BulkTrait bulk, MechanicalTrait mech, PorousTrait porous, float poreSaturation01,
							float iceFraction01, const MaterialSynthesisConfig& cfg ) noexcept {
	return synthesizeAcousticFracture( bulk, mech, porous, poreSaturation01, iceFraction01, cfg.toParams() );
}

[[nodiscard]] inline LocalMaterialProfile
synthesizeLocalMaterial( LocalMaterialQuery q, const MaterialSynthesisConfig& cfg ) noexcept {
	return synthesizeLocalMaterial( q, cfg.toParams() );
}

struct MatterRecord {
	engine::core::Uuid uuid{};
	uint32_t legacyMatterSlot = 0u;
	float densityKgM3 = 1000.f;
	float friction = 0.5f;
	float restitution = 0.1f;
	float shearKPa = 0.f;
	float separationJm2 = 0.f;
	float wetGripRatio = 0.78f;
	float wornGripRatio = 0.92f;
	float crushPa = 1.e5f;
	float scourJm2 = 250.f;
	bool hasPorosity = false;
	float connectedPorosity = 0.f;
	float capillaryPorosity = 0.f;
	float sorptivityKgM2RootS = 0.f;
	float drainSeconds = 0.f;
	float fallingFraction = 0.f;
	float albedoR = 0.35f;
	float albedoG = 0.33f;
	float albedoB = 0.31f;
	float roughness = 0.65f;
	float metallic = 0.f;
	float ior = 1.5f;
};

struct FabricStockRecord {
	engine::core::Uuid uuid{};
	uint32_t groupId = 1u;
	uint32_t stockId = 0u;
	uint32_t legacyMatterSlot = 0u;
	float connectedPorosity = 0.f;
	float capillaryPorosity = 0.f;
	float sorptivityKgM2RootS = 0.f;
	float conductivityMps = 0.f;
	float manningN = 0.013f;
	float retainedMm = 0.02f;
	float advancingDeg = 70.f;
	float recedingDeg = 30.f;
	float compliancePerPa = 1.e-11f;
	float durabilityJm2 = 500.f;
	float dryDensityKgM3 = 2000.f;
	float grainDensityKgM3 = 2500.f;
	float grainDiameterM = 0.f;
	float erosionThresholdPa = 0.f;
	float erodibilityKgM2SPa = 0.f;
	float depositThresholdPa = 0.f;
	float roughness = 0.65f;
	float roughnessM = 0.0002f;
	float compressivePa = 0.f;
	float flexuralPa = 0.f;
	float dryFriction = -1.f;
	float restitution = -1.f;
};

struct TextileRecord {
	engine::core::Uuid uuid{};
	float warpJcm2 = 0.2f;
	float fillJcm2 = 0.2f;
	float sewnJcm2 = 0.1f;
	float wearAt = 0.5f;
	float relaxSeconds = 0.5f;
};

struct DepositRecord {
	engine::core::Uuid uuid{};
	float captureMps = 0.35f;
	float wetBinding = 2.0f;
	float scourRatio = 0.8f;
	float launchMps = 0.7f;
	float wetBrightness = 0.65f;
	float tintR = 0.5f;
	float tintG = 0.45f;
	float tintB = 0.4f;
	float roughness = 0.9f;
};

struct LiquidRecord {
	engine::core::Uuid uuid{};
	float densityKgM3 = 998.21f;
	float bulkPa = 2.18e9f;
	float cpJkgK = 4184.f;
	float conductivityWmK = 0.598f;
	float latentJkg = 2256400.f;
	float freezingK = 273.1525f;
	float boilReferenceK = 373.1243f;
	float expansionPerK = 0.000207f;
	float refractiveIndex = 1.333f;
};

namespace detail {

[[nodiscard]] inline bool parseHexByte( char hi, char lo, uint8_t& out ) noexcept {
	auto nibble = []( char c, uint8_t& dst ) noexcept -> bool {
		if ( c >= '0' && c <= '9' ) {
			dst = static_cast<uint8_t>( c - '0' );
			return true;
		}
		if ( c >= 'a' && c <= 'f' ) {
			dst = static_cast<uint8_t>( 10 + ( c - 'a' ) );
			return true;
		}
		if ( c >= 'A' && c <= 'F' ) {
			dst = static_cast<uint8_t>( 10 + ( c - 'A' ) );
			return true;
		}
		return false;
	};
	uint8_t a = 0, b = 0;
	if ( !nibble( hi, a ) || !nibble( lo, b ) )
		return false;
	out = static_cast<uint8_t>( ( a << 4u ) | b );
	return true;
}

[[nodiscard]] inline bool parseUuidString( std::string_view text, engine::core::Uuid& out ) noexcept {
	if ( text.size() != 36u )
		return false;
	if ( text[8] != '-' || text[13] != '-' || text[18] != '-' || text[23] != '-' )
		return false;
	static constexpr std::array<size_t, 16> kOffsets{ 0,  2,  4,  6,  9,  11, 14, 16,
													  19, 21, 24, 26, 28, 30, 32, 34 };
	engine::core::Uuid parsed{};
	for ( size_t i = 0; i < 16u; ++i ) {
		if ( !parseHexByte( text[kOffsets[i]], text[kOffsets[i] + 1u], parsed.bytes[i] ) )
			return false;
	}
	out = parsed;
	return true;
}

inline constexpr std::array<MatterRecord, 18> kDefaultMatterRecords{ {
	{ engine::core::Uuid{
		  { 0x75, 0x4f, 0x2f, 0x23, 0x5d, 0x66, 0x49, 0x51, 0x93, 0x61, 0x29, 0xef, 0xf9, 0x53, 0xba, 0xa6 } },
	  1u,
	  1060.0f,
	  0.86f,
	  0.01f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.087f,
	  0.004f,
	  0.002f,
	  0.21f,
	  0.0f,
	  1.36f },
	{ engine::core::Uuid{
		  { 0xa9, 0xf3, 0x1c, 0x32, 0xef, 0x9f, 0x41, 0xd0, 0xa2, 0x9e, 0x89, 0x3e, 0x40, 0x41, 0x61, 0xd8 } },
	  2u,
	  1280.0f,
	  0.81f,
	  0.09f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.15f,
	  0.035f,
	  0.024f,
	  0.77f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0x42, 0xf0, 0x62, 0x9c, 0x70, 0x06, 0x4c, 0xd6, 0xa9, 0x60, 0x96, 0x09, 0x84, 0xce, 0xda, 0xd8 } },
	  3u,
	  8100.0f,
	  0.43f,
	  0.27f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.37f,
	  0.22f,
	  0.084f,
	  0.33f,
	  1.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0xc2, 0x54, 0x21, 0x5d, 0x2e, 0x27, 0x40, 0x54, 0xae, 0x6c, 0x9d, 0xd8, 0x69, 0x53, 0x84, 0x23 } },
	  4u,
	  670.0f,
	  0.59f,
	  0.22f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  true,
	  0.49f,
	  0.38f,
	  0.013f,
	  15.0f,
	  0.35f,
	  0.23f,
	  0.104f,
	  0.048f,
	  0.72f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0x37, 0x04, 0x19, 0x64, 0x66, 0x26, 0x49, 0xe9, 0xb5, 0xd8, 0xcd, 0xdd, 0xfe, 0x60, 0xcc, 0xbc } },
	  5u,
	  2410.0f,
	  0.7f,
	  0.14f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.71f,
	  0.62f,
	  0.53f,
	  1.0f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0x28, 0xb7, 0x70, 0xb4, 0xd2, 0x42, 0x4e, 0xc3, 0xa9, 0x7b, 0xb7, 0x42, 0x2d, 0x55, 0x29, 0x27 } },
	  6u,
	  2240.0f,
	  0.53f,
	  0.24f,
	  98.0f,
	  215.0f,
	  0.72f,
	  1.07f,
	  115000000.0f,
	  410.0f,
	  true,
	  0.07f,
	  0.043f,
	  0.012f,
	  35.0f,
	  0.35f,
	  0.64f,
	  0.61f,
	  0.53f,
	  0.33f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0xae, 0x01, 0x2b, 0x85, 0xb5, 0x80, 0x4b, 0x03, 0xb1, 0x88, 0x51, 0x10, 0x4c, 0x9a, 0xd8, 0x25 } },
	  7u,
	  7860.0f,
	  0.45f,
	  0.29f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.25f,
	  0.086f,
	  0.011f,
	  0.35f,
	  0.7f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0xd5, 0xb0, 0x40, 0x97, 0x76, 0xc1, 0x43, 0xa0, 0xb5, 0x7f, 0x4f, 0x71, 0xdb, 0xd3, 0xf9, 0x65 } },
	  8u,
	  875.0f,
	  0.23f,
	  0.015f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.038f,
	  0.017f,
	  0.004f,
	  0.12f,
	  0.0f,
	  1.47f },
	{ engine::core::Uuid{
		  { 0x85, 0xaf, 0x3e, 0x18, 0x32, 0x44, 0x41, 0x23, 0xaa, 0x0f, 0xd4, 0x82, 0x3f, 0xf0, 0x4d, 0x73 } },
	  9u,
	  0.91f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.36f,
	  0.32f,
	  0.3f,
	  1.0f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0xfe, 0x6f, 0x02, 0xa7, 0x54, 0xa6, 0x43, 0x6e, 0xbd, 0x1e, 0x56, 0xe9, 0x96, 0x48, 0x22, 0x14 } },
	  10u,
	  1000.0f,
	  0.16f,
	  0.06f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.024f,
	  0.062f,
	  0.072f,
	  0.1f,
	  0.0f,
	  1.333f },
	{ engine::core::Uuid{
		  { 0x42, 0x08, 0xd7, 0xc5, 0x68, 0x17, 0x4c, 0x22, 0x83, 0xb2, 0xeb, 0xc6, 0x48, 0x34, 0x1a, 0xaa } },
	  11u,
	  2410.0f,
	  0.7f,
	  0.14f,
	  680.0f,
	  1160.0f,
	  0.79f,
	  0.88f,
	  75000000.0f,
	  840.0f,
	  true,
	  0.107f,
	  0.086f,
	  0.018074f,
	  30.0f,
	  0.4f,
	  0.33f,
	  0.29f,
	  0.245f,
	  0.82f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0xef, 0xb1, 0xf5, 0xc8, 0xe6, 0xe0, 0x45, 0x0a, 0x9c, 0x52, 0x89, 0x27, 0x4e, 0xc2, 0xa0, 0x5a } },
	  12u,
	  2510.0f,
	  0.46f,
	  0.27f,
	  184.0f,
	  225.0f,
	  0.61f,
	  1.16f,
	  220000000.0f,
	  210.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.068f,
	  0.103f,
	  0.094f,
	  0.17f,
	  0.0f,
	  1.51f },
	{ engine::core::Uuid{
		  { 0x0b, 0xff, 0xb2, 0x29, 0x84, 0xaf, 0x47, 0x4b, 0xb9, 0x19, 0xbf, 0xed, 0xec, 0x1b, 0x55, 0x87 } },
	  13u,
	  7860.0f,
	  0.45f,
	  0.29f,
	  1600.0f,
	  3100.0f,
	  0.67f,
	  1.08f,
	  156000000.0f,
	  340.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.42f,
	  0.398f,
	  0.38f,
	  0.43f,
	  1.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0x3a, 0x8f, 0x9e, 0x84, 0x04, 0xd6, 0x41, 0x83, 0x9c, 0x50, 0xce, 0x3c, 0x36, 0x75, 0xb9, 0x5a } },
	  14u,
	  670.0f,
	  0.59f,
	  0.22f,
	  1030.0f,
	  1840.0f,
	  0.83f,
	  1.14f,
	  34000000.0f,
	  670.0f,
	  true,
	  0.49f,
	  0.38f,
	  0.013f,
	  15.0f,
	  0.35f,
	  0.145f,
	  0.062f,
	  0.027f,
	  0.68f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0x9d, 0x43, 0x5e, 0x4b, 0x83, 0x60, 0x4b, 0xb9, 0x8c, 0x8a, 0x86, 0x92, 0x4b, 0xce, 0xa3, 0xd5 } },
	  15u,
	  1000.0f,
	  0.16f,
	  0.06f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.024f,
	  0.062f,
	  0.072f,
	  0.1f,
	  0.0f,
	  1.333f },
	{ engine::core::Uuid{
		  { 0x6d, 0x81, 0xed, 0x89, 0xf9, 0x37, 0x42, 0xa1, 0x94, 0xdd, 0x48, 0x1b, 0x36, 0xb0, 0x38, 0x4b } },
	  16u,
	  1150.0f,
	  0.84f,
	  0.02f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.064f,
	  0.014f,
	  0.007f,
	  0.82f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0x35, 0xf0, 0xa8, 0x83, 0x82, 0x54, 0x49, 0x45, 0xbb, 0x1c, 0x52, 0xe2, 0x7c, 0x38, 0xd0, 0xb4 } },
	  17u,
	  76.0f,
	  0.78f,
	  0.04f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.91f,
	  0.944f,
	  0.969f,
	  0.81f,
	  0.0f,
	  0.0f },
	{ engine::core::Uuid{
		  { 0xc5, 0x8a, 0x90, 0x9f, 0x2f, 0x45, 0x4e, 0x7e, 0x8c, 0x5a, 0x7f, 0x59, 0xc4, 0xa4, 0xc3, 0xb6 } },
	  18u,
	  846.0f,
	  0.21f,
	  0.26f,
	  0.0f,
	  0.0f,
	  0.78f,
	  0.92f,
	  100000.0f,
	  250.0f,
	  false,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.71f,
	  0.798f,
	  0.86f,
	  0.41f,
	  0.0f,
	  1.31f },
} };

inline constexpr std::array<FabricStockRecord, 32> kDefaultFabricStockRecords{ {
	{ engine::core::Uuid{
		  { 0xa5, 0xf9, 0x7b, 0xe1, 0x38, 0xf4, 0x54, 0x43, 0x8c, 0xe2, 0x27, 0x47, 0x66, 0xcb, 0x2d, 0x3f } },
	  1u,
	  0u,
	  11u,
	  0.005f,
	  0.0038f,
	  0.0007f,
	  2e-12f,
	  0.013f,
	  0.028f,
	  75.0f,
	  32.0f,
	  1.31578947e-11f,
	  1700.0f,
	  2910.0f,
	  2925.0f,
	  0.0004f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.65f,
	  0.00026f,
	  145000000.0f,
	  26500000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0xc3, 0xc3, 0xf8, 0x10, 0xb4, 0x3f, 0x5b, 0xcb, 0xb5, 0x68, 0xf0, 0x10, 0xd7, 0xde, 0x92, 0x25 } },
	  1u,
	  1u,
	  11u,
	  0.006f,
	  0.0052f,
	  0.001f,
	  2.4e-12f,
	  0.014f,
	  0.042f,
	  71.0f,
	  28.0f,
	  1.72413793e-11f,
	  1500.0f,
	  2644.0f,
	  2660.0f,
	  0.0007f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.6f,
	  0.00035f,
	  219000000.0f,
	  24100000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0xa8, 0x46, 0x99, 0x29, 0xa4, 0xfd, 0x5c, 0x0e, 0x90, 0x01, 0x2a, 0x5f, 0x16, 0x4a, 0x3a, 0x16 } },
	  1u,
	  2u,
	  11u,
	  0.017f,
	  0.011f,
	  0.002f,
	  5e-11f,
	  0.013f,
	  0.048f,
	  62.0f,
	  26.0f,
	  1.63934426e-11f,
	  1350.0f,
	  2620.0f,
	  2670.0f,
	  0.0012f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.63f,
	  0.00041f,
	  156000000.0f,
	  16000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x21, 0x47, 0x32, 0x34, 0xc8, 0xd4, 0x5d, 0x53, 0x88, 0x0c, 0xf1, 0x7a, 0x7b, 0x0b, 0xe6, 0xeb } },
	  1u,
	  3u,
	  11u,
	  0.079f,
	  0.0604f,
	  0.015f,
	  7e-10f,
	  0.015f,
	  0.075f,
	  64.0f,
	  20.0f,
	  3.44827586e-11f,
	  880.0f,
	  2416.0f,
	  2640.0f,
	  0.00018f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.67f,
	  0.00027f,
	  93000000.0f,
	  15000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x40, 0x33, 0x3a, 0xe9, 0x91, 0xfc, 0x50, 0x72, 0xae, 0x73, 0xbc, 0x77, 0x04, 0xf4, 0x5e, 0x0f } },
	  1u,
	  4u,
	  11u,
	  0.089f,
	  0.0693f,
	  0.021f,
	  9e-10f,
	  0.016f,
	  0.091f,
	  61.0f,
	  17.0f,
	  3.84615385e-11f,
	  760.0f,
	  2390.0f,
	  2625.0f,
	  0.00024f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.68f,
	  0.00031f,
	  134500000.0f,
	  15500000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0xb0, 0x35, 0xae, 0x98, 0x35, 0x1f, 0x58, 0x97, 0xb3, 0xf0, 0x96, 0x82, 0x44, 0xdd, 0x2c, 0xe1 } },
	  1u,
	  5u,
	  11u,
	  0.141f,
	  0.095f,
	  0.038f,
	  3e-09f,
	  0.018f,
	  0.13f,
	  67.0f,
	  24.0f,
	  4.76190476e-11f,
	  580.0f,
	  2250.0f,
	  2640.0f,
	  0.00041f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.64f,
	  0.00065f,
	  72000000.0f,
	  9000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x70, 0xb4, 0xcd, 0x81, 0xe2, 0x56, 0x55, 0xff, 0x9d, 0xc5, 0x71, 0xc1, 0xa6, 0xfe, 0x8e, 0x61 } },
	  2u,
	  6u,
	  11u,
	  0.26f,
	  0.18f,
	  0.124f,
	  2e-08f,
	  0.014f,
	  0.093f,
	  60.0f,
	  19.0f,
	  8.33333333e-11f,
	  400.0f,
	  1820.0f,
	  2520.0f,
	  0.00033f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.71f,
	  0.00045f,
	  21000000.0f,
	  3000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0xcd, 0x1b, 0x95, 0xdf, 0x11, 0x86, 0x54, 0x71, 0xaf, 0x0b, 0xae, 0x97, 0xe8, 0x0d, 0xfa, 0xe4 } },
	  2u,
	  7u,
	  11u,
	  0.32f,
	  0.22f,
	  0.19f,
	  5e-08f,
	  0.016f,
	  0.124f,
	  48.0f,
	  11.0f,
	  1.25e-10f,
	  350.0f,
	  1620.0f,
	  2480.0f,
	  0.00052f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.76f,
	  0.00068f,
	  14000000.0f,
	  2000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0xc0, 0xd7, 0xdb, 0x0b, 0x02, 0x97, 0x5e, 0x41, 0x9e, 0x67, 0xca, 0x16, 0x88, 0x1a, 0xf9, 0xf0 } },
	  3u,
	  8u,
	  14u,
	  0.45f,
	  0.31f,
	  0.0031f,
	  9.5e-11f,
	  0.012f,
	  0.057f,
	  96.0f,
	  46.0f,
	  9.09090909e-11f,
	  570.0f,
	  591.0f,
	  1500.0f,
	  0.00015f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.55f,
	  0.00017f,
	  42000000.0f,
	  73000000.0f,
	  0.59f,
	  0.22f },
	{ engine::core::Uuid{
		  { 0x0d, 0x09, 0xf1, 0x21, 0x0e, 0xe2, 0x5a, 0xca, 0xae, 0x5f, 0x6c, 0x73, 0x4f, 0x87, 0x87, 0xea } },
	  3u,
	  9u,
	  14u,
	  0.47f,
	  0.37f,
	  0.004f,
	  3.4e-10f,
	  0.013f,
	  0.064f,
	  85.0f,
	  44.0f,
	  9.43396226e-11f,
	  930.0f,
	  685.0f,
	  1500.0f,
	  0.00022f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.52f,
	  0.00024f,
	  46000000.0f,
	  85000000.0f,
	  0.59f,
	  0.22f },
	{ engine::core::Uuid{
		  { 0x6c, 0xbc, 0xb1, 0xef, 0x12, 0x99, 0x56, 0x0d, 0xb4, 0x03, 0x09, 0xcf, 0x58, 0x21, 0xc5, 0x85 } },
	  1u,
	  10u,
	  11u,
	  0.009f,
	  0.004f,
	  0.0006f,
	  3e-12f,
	  0.011f,
	  0.022f,
	  80.0f,
	  41.0f,
	  1.92307692e-11f,
	  380.0f,
	  2730.0f,
	  2760.0f,
	  7e-05f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.45f,
	  0.00012f,
	  117000000.0f,
	  28000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x52, 0x02, 0xb2, 0x2a, 0x71, 0xa2, 0x56, 0xa3, 0x9e, 0x72, 0x38, 0xff, 0x15, 0x1e, 0xcd, 0xfa } },
	  1u,
	  11u,
	  11u,
	  0.148f,
	  0.094f,
	  0.044f,
	  4e-09f,
	  0.019f,
	  0.165f,
	  54.0f,
	  16.0f,
	  4.16666667e-11f,
	  775.0f,
	  2270.0f,
	  2700.0f,
	  0.00047f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.71f,
	  0.00073f,
	  65000000.0f,
	  6000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x9b, 0x65, 0xcb, 0xc3, 0x03, 0x7c, 0x56, 0x7e, 0x94, 0x70, 0x76, 0xaa, 0xbd, 0x1b, 0xce, 0xec } },
	  4u,
	  12u,
	  5u,
	  0.56f,
	  0.11f,
	  0.0061f,
	  8.3e-06f,
	  0.021f,
	  0.029f,
	  91.0f,
	  32.0f,
	  3.33333333e-07f,
	  0.11f,
	  495.0f,
	  1390.0f,
	  5.3e-05f,
	  0.067f,
	  0.0025f,
	  0.035f,
	  0.82f,
	  3.9e-05f,
	  0.0f,
	  0.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x5e, 0x1e, 0xab, 0x22, 0xac, 0xfa, 0x53, 0xf0, 0x88, 0xff, 0x41, 0x33, 0x55, 0x60, 0xb7, 0xc1 } },
	  5u,
	  13u,
	  5u,
	  0.39f,
	  0.195f,
	  0.071f,
	  8.1e-09f,
	  0.016f,
	  0.023f,
	  50.0f,
	  21.0f,
	  1.92307692e-09f,
	  47.0f,
	  1490.0f,
	  2590.0f,
	  1.9e-05f,
	  0.8f,
	  2.5e-05f,
	  0.044f,
	  0.86f,
	  3.6e-05f,
	  0.0f,
	  0.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x96, 0x8d, 0x1a, 0x89, 0xce, 0x6c, 0x59, 0x71, 0xa8, 0x9c, 0x77, 0xf6, 0x0e, 0x85, 0xfe, 0x16 } },
	  4u,
	  14u,
	  5u,
	  0.45f,
	  0.32f,
	  0.038f,
	  2.7e-08f,
	  0.023f,
	  0.096f,
	  63.0f,
	  17.0f,
	  1.25e-07f,
	  7.0f,
	  1390.0f,
	  2700.0f,
	  2.5e-05f,
	  0.42f,
	  0.00043f,
	  0.083f,
	  0.76f,
	  0.00017f,
	  0.0f,
	  0.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0xf3, 0xde, 0xc4, 0x3e, 0xab, 0x18, 0x54, 0x7a, 0xa5, 0x1d, 0x5a, 0xaa, 0xe9, 0x15, 0x9a, 0x1a } },
	  6u,
	  15u,
	  16u,
	  0.64f,
	  0.55f,
	  0.092f,
	  8e-06f,
	  0.042f,
	  0.37f,
	  75.0f,
	  23.0f,
	  1.72413793e-06f,
	  0.33f,
	  256.0f,
	  1100.0f,
	  0.00051f,
	  0.85f,
	  0.00082f,
	  0.134f,
	  0.63f,
	  0.00067f,
	  0.0f,
	  0.0f,
	  0.84f,
	  0.02f },
	{ engine::core::Uuid{
		  { 0x0c, 0xc5, 0x06, 0x66, 0x4a, 0xfe, 0x5c, 0x0c, 0xbf, 0x9a, 0x1c, 0xb3, 0x40, 0x1a, 0xec, 0x9b } },
	  7u,
	  16u,
	  11u,
	  0.35f,
	  0.24f,
	  0.135f,
	  8.2e-08f,
	  0.019f,
	  0.117f,
	  44.0f,
	  12.0f,
	  3.84615385e-10f,
	  124.0f,
	  1610.0f,
	  2580.0f,
	  0.00029f,
	  4.4f,
	  2.1e-05f,
	  0.083f,
	  0.84f,
	  0.00048f,
	  4000000.0f,
	  1200000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x0c, 0x90, 0xe1, 0xb9, 0x7c, 0x42, 0x5f, 0x1d, 0xa2, 0x8c, 0xec, 0x22, 0x09, 0x54, 0x3f, 0x8c } },
	  4u,
	  17u,
	  5u,
	  0.39f,
	  0.21f,
	  0.082f,
	  1.7e-05f,
	  0.021f,
	  0.125f,
	  44.0f,
	  14.0f,
	  4.16666667e-08f,
	  15.0f,
	  1590.0f,
	  2660.0f,
	  0.00049f,
	  0.31f,
	  0.0012f,
	  0.14f,
	  0.81f,
	  0.00042f,
	  0.0f,
	  0.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x7e, 0xa0, 0x24, 0xaa, 0x91, 0xcd, 0x5b, 0x81, 0xa4, 0xbd, 0xd5, 0x56, 0x99, 0xd9, 0xcf, 0x8e } },
	  4u,
	  18u,
	  5u,
	  0.35f,
	  0.11f,
	  0.038f,
	  0.00016f,
	  0.025f,
	  0.148f,
	  60.0f,
	  21.0f,
	  2.43902439e-08f,
	  18.0f,
	  1760.0f,
	  2780.0f,
	  0.00167f,
	  1.07f,
	  0.0011f,
	  0.65f,
	  0.76f,
	  0.00081f,
	  0.0f,
	  0.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x51, 0x93, 0x17, 0xdd, 0x34, 0xaa, 0x5d, 0x42, 0x8b, 0xfe, 0x2c, 0xe9, 0x59, 0xba, 0x22, 0xca } },
	  4u,
	  19u,
	  16u,
	  0.54f,
	  0.37f,
	  0.069f,
	  7.3e-07f,
	  0.028f,
	  0.152f,
	  72.0f,
	  27.0f,
	  4.76190476e-07f,
	  0.21f,
	  925.0f,
	  2470.0f,
	  3.4e-05f,
	  0.142f,
	  0.004f,
	  0.049f,
	  0.72f,
	  0.00014f,
	  0.0f,
	  0.0f,
	  0.84f,
	  0.02f },
	{ engine::core::Uuid{
		  { 0x12, 0x83, 0x79, 0xb0, 0x4b, 0x95, 0x55, 0x10, 0x8d, 0x0f, 0x04, 0x8d, 0x10, 0x18, 0xe0, 0x42 } },
	  8u,
	  20u,
	  8u,
	  0.018f,
	  0.006f,
	  0.0002f,
	  1.2e-12f,
	  0.012f,
	  0.026f,
	  99.0f,
	  53.0f,
	  3.7037037e-10f,
	  435.0f,
	  2250.0f,
	  2420.0f,
	  0.00067f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.53f,
	  0.00019f,
	  7000000.0f,
	  2000000.0f,
	  0.23f,
	  0.015f },
	{ engine::core::Uuid{
		  { 0xc4, 0x89, 0x83, 0x95, 0xe2, 0x0f, 0x5e, 0xc5, 0xae, 0xcd, 0xb1, 0xa6, 0xcd, 0x99, 0x60, 0x48 } },
	  3u,
	  21u,
	  14u,
	  0.54f,
	  0.41f,
	  0.013f,
	  1.8e-08f,
	  0.015f,
	  0.091f,
	  88.0f,
	  40.0f,
	  1.11111111e-10f,
	  484.0f,
	  558.0f,
	  1500.0f,
	  0.00014f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.62f,
	  0.00057f,
	  38000000.0f,
	  64000000.0f,
	  0.59f,
	  0.22f },
	{ engine::core::Uuid{
		  { 0x12, 0x46, 0x45, 0x75, 0x7d, 0x80, 0x5b, 0xd5, 0xa6, 0xed, 0xf3, 0x1b, 0xf7, 0x53, 0xa8, 0xed } },
	  3u,
	  22u,
	  14u,
	  0.27f,
	  0.12f,
	  0.002f,
	  1.7e-10f,
	  0.013f,
	  0.051f,
	  114.0f,
	  68.0f,
	  1.14942529e-10f,
	  519.0f,
	  629.0f,
	  1500.0f,
	  0.00013f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.44f,
	  0.00032f,
	  41000000.0f,
	  63000000.0f,
	  0.59f,
	  0.22f },
	{ engine::core::Uuid{
		  { 0x32, 0x35, 0xe8, 0x60, 0x40, 0x31, 0x53, 0xf8, 0x93, 0x05, 0x48, 0xa3, 0xc1, 0xc7, 0x51, 0x78 } },
	  4u,
	  23u,
	  6u,
	  0.19f,
	  0.09f,
	  0.028f,
	  8.4e-06f,
	  0.023f,
	  0.194f,
	  68.0f,
	  22.0f,
	  8.06451613e-09f,
	  178.0f,
	  2100.0f,
	  2690.0f,
	  0.0045f,
	  2.97f,
	  1.3e-05f,
	  1.13f,
	  0.69f,
	  0.00143f,
	  0.0f,
	  0.0f,
	  0.53f,
	  0.24f },
	{ engine::core::Uuid{
		  { 0xe0, 0x98, 0x14, 0x74, 0x4b, 0x2b, 0x5a, 0xfa, 0xaf, 0x5a, 0xea, 0xf0, 0xc3, 0xc6, 0x29, 0x34 } },
	  9u,
	  24u,
	  13u,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.012f,
	  0.039f,
	  85.0f,
	  33.0f,
	  8.19672131e-12f,
	  6800.0f,
	  7130.0f,
	  7280.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.44f,
	  0.000156f,
	  610000000.0f,
	  320000000.0f,
	  0.45f,
	  0.29f },
	{ engine::core::Uuid{
		  { 0x56, 0x91, 0x70, 0xd9, 0x16, 0x9d, 0x5d, 0x26, 0x8a, 0x8e, 0x90, 0x97, 0xee, 0xde, 0xf6, 0x90 } },
	  5u,
	  25u,
	  13u,
	  0.27f,
	  0.09f,
	  0.0084f,
	  8.8e-10f,
	  0.018f,
	  0.092f,
	  51.0f,
	  12.0f,
	  8.1300813e-10f,
	  61.0f,
	  3650.0f,
	  5180.0f,
	  0.00036f,
	  2.9f,
	  7.9e-05f,
	  0.32f,
	  0.81f,
	  0.00027f,
	  0.0f,
	  0.0f,
	  0.45f,
	  0.29f },
	{ engine::core::Uuid{
		  { 0x44, 0x5c, 0x26, 0x43, 0x47, 0x9f, 0x55, 0x05, 0xbf, 0x2f, 0x88, 0xfe, 0x42, 0x68, 0xd7, 0xbc } },
	  1u,
	  26u,
	  11u,
	  0.008f,
	  0.003f,
	  0.00045f,
	  1.1e-12f,
	  0.011f,
	  0.019f,
	  82.0f,
	  38.0f,
	  1.36986301e-11f,
	  875.0f,
	  2640.0f,
	  2670.0f,
	  0.00031f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.41f,
	  8.5e-05f,
	  172000000.0f,
	  14000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x4a, 0x2c, 0xae, 0x89, 0xa7, 0x16, 0x52, 0x19, 0x84, 0xc7, 0x9e, 0xec, 0x54, 0x33, 0xad, 0xa8 } },
	  2u,
	  27u,
	  11u,
	  0.102f,
	  0.064f,
	  0.0183f,
	  1.7e-09f,
	  0.013f,
	  0.052f,
	  71.0f,
	  27.0f,
	  5.26315789e-11f,
	  710.0f,
	  2160.0f,
	  2490.0f,
	  0.00016f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.57f,
	  0.00021f,
	  66000000.0f,
	  8000000.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0xf8, 0x91, 0xcb, 0x3e, 0xcd, 0x36, 0x54, 0x37, 0x95, 0xf7, 0xaa, 0xbd, 0xaa, 0x6c, 0x13, 0x24 } },
	  4u,
	  28u,
	  5u,
	  0.52f,
	  0.39f,
	  0.091f,
	  2.7e-06f,
	  0.021f,
	  0.074f,
	  52.0f,
	  16.0f,
	  2.38095238e-07f,
	  0.31f,
	  1080.0f,
	  2450.0f,
	  0.00019f,
	  0.125f,
	  0.0017f,
	  0.073f,
	  0.83f,
	  0.00012f,
	  0.0f,
	  0.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x80, 0xd5, 0xe1, 0x93, 0x24, 0x80, 0x51, 0x92, 0xaf, 0xf8, 0x52, 0x1e, 0xde, 0xa3, 0x94, 0x3f } },
	  4u,
	  29u,
	  5u,
	  0.67f,
	  0.43f,
	  0.046f,
	  1.8e-06f,
	  0.019f,
	  0.042f,
	  63.0f,
	  19.0f,
	  5.88235294e-07f,
	  0.12f,
	  620.0f,
	  2240.0f,
	  8.4e-05f,
	  0.049f,
	  0.0037f,
	  0.022f,
	  0.87f,
	  9.7e-05f,
	  0.0f,
	  0.0f,
	  0.7f,
	  0.14f },
	{ engine::core::Uuid{
		  { 0x4a, 0xd3, 0xf9, 0xd3, 0xde, 0xaa, 0x50, 0x13, 0xad, 0x0f, 0xf5, 0x86, 0x83, 0xad, 0x6e, 0x72 } },
	  8u,
	  30u,
	  8u,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.011f,
	  0.019f,
	  112.0f,
	  66.0f,
	  5e-06f,
	  1.12f,
	  916.0f,
	  916.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.0f,
	  0.25f,
	  3.8e-05f,
	  0.0f,
	  0.0f,
	  0.23f,
	  0.015f },
	{ engine::core::Uuid{
		  { 0xdf, 0x48, 0xe2, 0x4e, 0x44, 0xee, 0x5d, 0xb5, 0xa7, 0x49, 0x8f, 0xc1, 0x43, 0xd1, 0x3e, 0x85 } },
	  6u,
	  31u,
	  16u,
	  0.68f,
	  0.48f,
	  0.099f,
	  1.6e-05f,
	  0.033f,
	  0.29f,
	  81.0f,
	  24.0f,
	  4.16666667e-06f,
	  0.78f,
	  326.0f,
	  1310.0f,
	  0.0011f,
	  0.22f,
	  0.0029f,
	  0.13f,
	  0.79f,
	  0.00048f,
	  0.0f,
	  0.0f,
	  0.84f,
	  0.02f },
} };

inline constexpr std::array<TextileRecord, 12> kDefaultTextileRecords{ {
	{ engine::core::Uuid{
		  { 0xa9, 0x6d, 0xb5, 0x41, 0x6a, 0xbe, 0x4e, 0x51, 0xad, 0x36, 0xb5, 0x27, 0xe7, 0x15, 0x3e, 0xbb } },
	  0.15f, 0.15f, 0.105f, 0.54f, 0.52f },
	{ engine::core::Uuid{
		  { 0x20, 0x19, 0x68, 0xaa, 0xfe, 0x93, 0x47, 0x8d, 0x98, 0x09, 0xa1, 0x81, 0xbf, 0x2a, 0x35, 0x31 } },
	  0.3f, 0.24f, 0.16f, 0.56f, 0.68f },
	{ engine::core::Uuid{
		  { 0x22, 0x55, 0xe4, 0x18, 0xcd, 0x8f, 0x4c, 0x8b, 0x93, 0xef, 0xc8, 0x33, 0x4e, 0xdd, 0x67, 0x6a } },
	  0.18f, 0.14f, 0.12f, 0.62f, 0.37f },
	{ engine::core::Uuid{
		  { 0xd3, 0x31, 0x14, 0x66, 0x1a, 0xd0, 0x46, 0xf6, 0xbf, 0x12, 0xf9, 0xbe, 0xfe, 0xbe, 0x68, 0x6e } },
	  0.125f, 0.11f, 0.08f, 0.53f, 0.26f },
	{ engine::core::Uuid{
		  { 0x26, 0x43, 0xae, 0x6f, 0x86, 0x79, 0x48, 0xba, 0x89, 0xfe, 0x42, 0x8e, 0x41, 0x02, 0x7c, 0xea } },
	  0.095f, 0.054f, 0.048f, 0.49f, 0.28f },
	{ engine::core::Uuid{
		  { 0x9e, 0x55, 0x0b, 0x42, 0xf8, 0x2b, 0x40, 0xc3, 0xa9, 0x7c, 0x7b, 0x68, 0x8e, 0xf2, 0xda, 0x13 } },
	  0.23f, 0.18f, 0.134f, 0.61f, 0.52f },
	{ engine::core::Uuid{
		  { 0x1d, 0x17, 0x1a, 0x4e, 0xa3, 0xa5, 0x4d, 0xbc, 0x87, 0x69, 0xf3, 0x75, 0xba, 0x0b, 0xd5, 0xcc } },
	  0.32f, 0.25f, 0.175f, 0.57f, 0.54f },
	{ engine::core::Uuid{
		  { 0xb8, 0x35, 0x47, 0x2c, 0xd5, 0xd1, 0x42, 0x97, 0xac, 0xd9, 0x93, 0xf4, 0xfe, 0x2d, 0xa1, 0x95 } },
	  0.26f, 0.058f, 0.078f, 0.65f, 0.29f },
	{ engine::core::Uuid{
		  { 0xae, 0x5b, 0xbc, 0x05, 0x7a, 0x34, 0x4e, 0x32, 0xae, 0x5e, 0xaa, 0x1d, 0xd4, 0x22, 0xf2, 0xd1 } },
	  0.14f, 0.09f, 0.1f, 0.37f, 0.8f },
	{ engine::core::Uuid{
		  { 0xcf, 0x1a, 0x08, 0x4a, 0x9c, 0xf8, 0x49, 0x66, 0xa4, 0x8d, 0xd4, 0x5f, 0xed, 0x16, 0x89, 0x71 } },
	  0.41f, 0.36f, 0.28f, 0.68f, 0.55f },
	{ engine::core::Uuid{
		  { 0xe7, 0xf6, 0x72, 0x69, 0xeb, 0x55, 0x46, 0x56, 0x86, 0xa4, 0x20, 0x6d, 0x1d, 0x44, 0xdb, 0x3b } },
	  0.062f, 0.038f, 0.033f, 0.46f, 0.21f },
	{ engine::core::Uuid{
		  { 0x0a, 0xe4, 0x3a, 0xe9, 0x78, 0x7a, 0x48, 0xf3, 0x8f, 0x6e, 0x72, 0x2e, 0x0a, 0x7f, 0x76, 0x10 } },
	  0.62f, 0.57f, 0.3f, 0.71f, 0.41f },
} };

inline constexpr std::array<DepositRecord, 5> kDefaultDepositRecords{ {
	{ engine::core::Uuid{
		  { 0x48, 0x57, 0x70, 0x9a, 0x2c, 0xa3, 0x45, 0x32, 0xbe, 0x7d, 0x26, 0x63, 0x39, 0xe6, 0xf9, 0xfe } },
	  0.38f, 2.7f, 0.92f, 0.84f, 0.68f, 0.71f, 0.62f, 0.53f, 1.0f },
	{ engine::core::Uuid{
		  { 0xfb, 0x69, 0x08, 0x73, 0xf1, 0x55, 0x44, 0x64, 0x97, 0x5f, 0xdb, 0x08, 0xd3, 0xf8, 0x31, 0x3f } },
	  0.95f, 3.5f, 0.29f, 0.56f, 0.78f, 0.021f, 0.019f, 0.017f, 0.91f },
	{ engine::core::Uuid{
		  { 0x84, 0xe0, 0xa1, 0x5e, 0x50, 0xa6, 0x4a, 0x9f, 0xb8, 0x5c, 0x4c, 0x38, 0x99, 0xa0, 0x0b, 0xfa } },
	  0.35f, 1.8f, 1.2f, 0.7f, 0.52f, 0.5f, 0.465f, 0.408f, 0.92f },
	{ engine::core::Uuid{
		  { 0xd5, 0x28, 0xef, 0x00, 0xd8, 0x4a, 0x41, 0xfc, 0xa9, 0x06, 0x97, 0x8a, 0x0e, 0x6c, 0xc8, 0xe4 } },
	  0.19f, 2.1f, 0.54f, 0.37f, 0.65f, 0.046f, 0.035f, 0.027f, 0.83f },
	{ engine::core::Uuid{
		  { 0x54, 0xf6, 0x87, 0x70, 0x83, 0x0e, 0x4a, 0xc1, 0x9c, 0x57, 0x7d, 0x98, 0x8b, 0x9c, 0xf9, 0xe3 } },
	  0.22f, 1.65f, 0.61f, 0.48f, 0.69f, 0.115f, 0.084f, 0.056f, 0.76f },
} };

inline constexpr std::array<LiquidRecord, 6> kDefaultLiquidRecords{ {
	{ engine::core::Uuid{
		  { 0x39, 0xc6, 0x2f, 0x93, 0x26, 0xbd, 0x4b, 0xa6, 0xb1, 0x49, 0xd8, 0x3f, 0x76, 0x12, 0xa5, 0x37 } },
	  998.21f, 2180000000.0f, 4184.0f, 0.598f, 2256400.0f, 273.1525f, 373.1243f, 0.000207f, 1.333f },
	{ engine::core::Uuid{
		  { 0xae, 0x28, 0x0e, 0x2d, 0x78, 0xef, 0x41, 0x8b, 0x83, 0xc4, 0x37, 0x8f, 0x88, 0xf9, 0x78, 0xd0 } },
	  1024.8f, 2300000000.0f, 3994.0f, 0.59f, 2256400.0f, 271.24f, 373.64f, 0.000257f, 1.339f },
	{ engine::core::Uuid{
		  { 0x86, 0xbd, 0xad, 0x40, 0xf8, 0x90, 0x4d, 0xef, 0x92, 0x65, 0xab, 0x58, 0xf7, 0x26, 0xde, 0xcb } },
	  790.37f, 870000000.0f, 2400.0f, 0.171f, 853000.0f, 159.0f, 351.5f, 0.00118f, 1.361f },
	{ engine::core::Uuid{
		  { 0xfc, 0xcd, 0x98, 0xd5, 0xb5, 0x03, 0x4e, 0xe4, 0xa8, 0x4c, 0xf6, 0x04, 0x25, 0xe8, 0x6b, 0xbb } },
	  1261.3f, 4540000000.0f, 2401.7f, 0.285f, 852000.0f, 291.8f, 563.0f, 0.000503f, 1.473f },
	{ engine::core::Uuid{
		  { 0x63, 0xa6, 0xc5, 0xb9, 0x2e, 0x33, 0x42, 0xd2, 0xb5, 0xf2, 0x30, 0x2f, 0xfd, 0x1a, 0x76, 0x54 } },
	  950.0f, 1000000000.0f, 1600.0f, 0.142256f, 0.0f, 0.0f, 0.0f, 0.00107f, 1.4009f },
	{ engine::core::Uuid{
		  { 0x6d, 0xf3, 0xf1, 0x89, 0xaf, 0x48, 0x46, 0x8c, 0xbe, 0xa1, 0x22, 0xc7, 0x3b, 0xc8, 0x74, 0x70 } },
	  966.0f, 1000000000.0f, 1500.0f, 0.154808f, 0.0f, 0.0f, 0.0f, 0.00096f, 1.4025f },
} };

} // namespace detail

namespace detail {
struct MaterialUuidHash {
	size_t operator()( const engine::core::Uuid& u ) const noexcept {
		uint64_t a = 0, b = 0;
		for ( size_t i = 0; i < 8; ++i ) {
			a = ( a << 8u ) | u.bytes[i];
			b = ( b << 8u ) | u.bytes[i + 8];
		}
		uint64_t h = a ^ ( b * 0x9e3779b97f4a7c15ull );
		h = ( h ^ ( h >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
		h = ( h ^ ( h >> 27u ) ) * 0x94d049bb133111ebull;
		return h ^ ( h >> 31u );
	}
};
} // namespace detail

struct MaterialRegistryConfig {
	uint32_t initialMaterialCapacity = 256u; // Lean default power-of-two seed; auto-grows seamlessly!
	uint32_t maxMaterials = 0u;				 // 0 = unbounded!
	float maxLoadFactor = 0.65f;			 // Triggers 2x power-of-two rehash before collisions rise
	uint32_t initialMatterSlotCapacity = 32u;
	uint32_t initialFabricStockCapacity = 64u;
};

struct MaterialTraitsConfig {
	MaterialRegistryConfig registry{};
	MaterialSynthesisConfig synthesis{};
	std::vector<MatterRecord> matter{};
	std::vector<FabricStockRecord> fabricStocks{};
	std::vector<TextileRecord> textiles{};
	std::vector<DepositRecord> deposits{};
	std::vector<LiquidRecord> liquids{};

	[[nodiscard]] static MaterialTraitsConfig defaults() {
		MaterialTraitsConfig cfg{};
		cfg.matter.assign( detail::kDefaultMatterRecords.begin(), detail::kDefaultMatterRecords.end() );
		cfg.fabricStocks.assign( detail::kDefaultFabricStockRecords.begin(),
								 detail::kDefaultFabricStockRecords.end() );
		cfg.textiles.assign( detail::kDefaultTextileRecords.begin(), detail::kDefaultTextileRecords.end() );
		cfg.deposits.assign( detail::kDefaultDepositRecords.begin(), detail::kDefaultDepositRecords.end() );
		cfg.liquids.assign( detail::kDefaultLiquidRecords.begin(), detail::kDefaultLiquidRecords.end() );
		return cfg;
	}

	[[nodiscard]] static engine::core::ConfigResult<MaterialTraitsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		MaterialTraitsConfig out{};
		r.requireObject( "registry", [&]( engine::core::ConfigReader& reg ) {
			out.registry.initialMaterialCapacity =
				reg.requireUint( "initial_material_capacity", 16u, 16777216u );
			out.registry.maxMaterials = reg.requireUint( "max_materials", 0u, 16777216u );
			out.registry.maxLoadFactor = reg.requireFloat( "max_load_factor", 0.25f, 0.90f );
			out.registry.initialMatterSlotCapacity =
				reg.requireUint( "initial_matter_slot_capacity", 1u, 65536u );
			out.registry.initialFabricStockCapacity =
				reg.requireUint( "initial_fabric_stock_capacity", 1u, 65536u );
		} );

		r.requireObject( "synthesis", [&]( engine::core::ConfigReader& s ) {
			out.synthesis.washburnSkinDepthM = s.requireFloat( "washburn_skin_depth_m", 1.e-4f, 1.f );
			out.synthesis.frostFreezeRampUpperK = s.requireFloat( "frost_freeze_ramp_upper_k", 0.f, 10.f );
			out.synthesis.frostFreezeRampLowerK = s.requireFloat( "frost_freeze_ramp_lower_k", 0.f, 20.f );
			out.synthesis.frostRimeFriction = s.requireFloat( "frost_rime_friction", 0.01f, 2.f );
			out.synthesis.frostGlazeFriction = s.requireFloat( "frost_glaze_friction", 0.005f, 1.f );
			out.synthesis.frostStiffnessBoostScale =
				s.requireFloat( "frost_stiffness_boost_scale", 0.f, 100.f );
			out.synthesis.acousticWetMuteScale = s.requireFloat( "acoustic_wet_mute_scale", 0.f, 2.f );
			s.requireFloatArray( "zone_course_pitch_cm", out.synthesis.zoneCoursePitchCm, 1.f, 1000.f );
		} );

		engine::core::FlatHashMap<engine::core::Uuid, bool, detail::MaterialUuidHash> identities;
		engine::core::FlatHashMap<uint32_t, bool> parents, stocks;
		auto parseUuidField = [&]( engine::core::ConfigReader& item,
								   std::string_view key ) -> engine::core::Uuid {
			const std::string raw = item.requireString( key );
			engine::core::Uuid u{};
			if ( item.ok() && !detail::parseUuidString( raw, u ) )
				item.fail( engine::core::ConfigErrorCode::RangeViolation, key,
						   "invalid canonical UUID string" );
			if ( item.ok() && !u )
				item.fail( engine::core::ConfigErrorCode::RangeViolation, key, "nil material UUID" );
			if ( item.ok() && !identities.emplace( u, true ).second )
				item.fail( engine::core::ConfigErrorCode::RangeViolation, key, "duplicate material UUID" );
			return u;
		};

		const size_t maxCatalogEntries = out.registry.maxMaterials > 0u ? size_t( out.registry.maxMaterials )
																		: std::numeric_limits<size_t>::max();

		r.requireObjectArray( "matter", 1u, maxCatalogEntries, [&]( size_t, engine::core::ConfigReader& m ) {
			(void)m.requireString( "name" );
			MatterRecord rec{};
			rec.uuid = parseUuidField( m, "uuid" );
			rec.legacyMatterSlot = m.requireUint( "legacy_matter_slot", 0u, 65535u );
			if ( m.ok() && !parents.emplace( rec.legacyMatterSlot, true ).second )
				m.fail( engine::core::ConfigErrorCode::RangeViolation, "legacy_matter_slot",
						"duplicate matter slot" );
			rec.densityKgM3 = m.requireFloat( "density_kg_m3", 0.01f, 30000.f );
			rec.friction = m.requireFloat( "friction", 0.f, 4.f );
			rec.restitution = m.requireFloat( "restitution", 0.f, 1.f );
			rec.shearKPa = m.requireFloat( "shear_kpa", 0.f, 1.e7f );
			rec.separationJm2 = m.requireFloat( "separation_j_m2", 0.f, 1.e7f );
			rec.wetGripRatio = m.requireFloat( "wet_grip_ratio", 0.f, 4.f );
			rec.wornGripRatio = m.requireFloat( "worn_grip_ratio", 0.f, 4.f );
			rec.crushPa = m.requireFloat( "crush_pa", 0.f, 1.e12f );
			rec.scourJm2 = m.requireFloat( "scour_j_m2", 0.f, 1.e7f );
			rec.hasPorosity = m.requireBool( "has_porosity" );
			rec.connectedPorosity = m.requireFloat( "connected_porosity", 0.f, 1.f );
			rec.capillaryPorosity = m.requireFloat( "capillary_porosity", 0.f, 1.f );
			rec.sorptivityKgM2RootS = m.requireFloat( "sorptivity_kg_m2_root_s", 0.f, 100.f );
			rec.drainSeconds = m.requireFloat( "drain_seconds", 0.f, 1.e5f );
			rec.fallingFraction = m.requireFloat( "falling_fraction", 0.f, 1.f );
			const auto alb = m.requireVec3( "albedo", 0.f, 1.f );
			rec.albedoR = alb.x;
			rec.albedoG = alb.y;
			rec.albedoB = alb.z;
			rec.roughness = m.requireFloat( "roughness", 0.f, 1.f );
			rec.metallic = m.requireFloat( "metallic", 0.f, 1.f );
			rec.ior = m.requireFloat( "ior", 0.f, 10.f );
			out.matter.push_back( rec );
		} );

		r.requireObjectArray(
			"fabric_stocks", 1u, maxCatalogEntries, [&]( size_t, engine::core::ConfigReader& f ) {
				(void)f.requireString( "name" );
				FabricStockRecord rec{};
				rec.uuid = parseUuidField( f, "uuid" );
				rec.groupId = f.requireUint( "group_id", 0u, 65535u );
				rec.stockId = f.requireUint( "stock_id", 0u, 65535u );
				if ( f.ok() && !stocks.emplace( rec.stockId, true ).second )
					f.fail( engine::core::ConfigErrorCode::RangeViolation, "stock_id",
							"duplicate fabric stock slot" );
				rec.legacyMatterSlot = f.requireUint( "legacy_matter_slot", 0u, 65535u );
				if ( f.ok() && !parents.contains( rec.legacyMatterSlot ) )
					f.fail( engine::core::ConfigErrorCode::RangeViolation, "legacy_matter_slot",
							"missing matter parent" );
				rec.connectedPorosity = f.requireFloat( "connected_porosity", 0.f, 1.f );
				rec.capillaryPorosity = f.requireFloat( "capillary_porosity", 0.f, 1.f );
				rec.sorptivityKgM2RootS = f.requireFloat( "sorptivity_kg_m2_root_s", 0.f, 100.f );
				rec.conductivityMps = f.requireFloat( "conductivity_m_s", 0.f, 10.f );
				rec.manningN = f.requireFloat( "manning_n", 0.f, 1.f );
				rec.retainedMm = f.requireFloat( "retained_mm", 0.f, 100.f );
				rec.advancingDeg = f.requireFloat( "advancing_deg", 0.f, 180.f );
				rec.recedingDeg = f.requireFloat( "receding_deg", 0.f, 180.f );
				rec.compliancePerPa = f.requireFloat( "compliance_per_pa", 0.f, 1.f );
				rec.durabilityJm2 = f.requireFloat( "durability_j_m2", 0.f, 1.e7f );
				rec.dryDensityKgM3 = f.requireFloat( "dry_density_kg_m3", 1.f, 30000.f );
				rec.grainDensityKgM3 = f.requireFloat( "grain_density_kg_m3", 1.f, 30000.f );
				rec.grainDiameterM = f.requireFloat( "grain_diameter_m", 0.f, 1.f );
				rec.erosionThresholdPa = f.requireFloat( "erosion_threshold_pa", 0.f, 1.e6f );
				rec.erodibilityKgM2SPa = f.requireFloat( "erodibility_kg_m2_s_pa", 0.f, 100.f );
				rec.depositThresholdPa = f.requireFloat( "deposit_threshold_pa", 0.f, 1.e6f );
				rec.roughness = f.requireFloat( "roughness", 0.f, 1.f );
				rec.roughnessM = f.requireFloat( "roughness_m", 0.f, 1.f );
				rec.compressivePa = f.requireFloat( "compressive_pa", 0.f, 1.e12f );
				rec.flexuralPa = f.requireFloat( "flexural_pa", 0.f, 1.e12f );
				rec.dryFriction = f.requireFloat( "dry_friction", -1.f, 4.f );
				rec.restitution = f.requireFloat( "restitution", -1.f, 1.f );
				out.fabricStocks.push_back( rec );
			} );

		r.requireObjectArray( "textiles", 0u, maxCatalogEntries, [&]( size_t, engine::core::ConfigReader& t ) {
			(void)t.requireString( "name" );
			TextileRecord rec{};
			rec.uuid = parseUuidField( t, "uuid" );
			rec.warpJcm2 = t.requireFloat( "warp_j_cm2", 0.f, 100.f );
			rec.fillJcm2 = t.requireFloat( "fill_j_cm2", 0.f, 100.f );
			rec.sewnJcm2 = t.requireFloat( "sewn_j_cm2", 0.f, 100.f );
			rec.wearAt = t.requireFloat( "wear_at", 0.f, 10.f );
			rec.relaxSeconds = t.requireFloat( "relax_seconds", 0.f, 1000.f );
			out.textiles.push_back( rec );
		} );

		r.requireObjectArray( "deposits", 0u, maxCatalogEntries, [&]( size_t, engine::core::ConfigReader& d ) {
			(void)d.requireString( "name" );
			DepositRecord rec{};
			rec.uuid = parseUuidField( d, "uuid" );
			rec.captureMps = d.requireFloat( "capture_m_s", 0.f, 100.f );
			rec.wetBinding = d.requireFloat( "wet_binding", 0.f, 100.f );
			rec.scourRatio = d.requireFloat( "scour_ratio", 0.f, 100.f );
			rec.launchMps = d.requireFloat( "launch_m_s", 0.f, 100.f );
			rec.wetBrightness = d.requireFloat( "wet_brightness", 0.f, 2.f );
			const auto tint = d.requireVec3( "tint", 0.f, 1.f );
			rec.tintR = tint.x;
			rec.tintG = tint.y;
			rec.tintB = tint.z;
			rec.roughness = d.requireFloat( "roughness", 0.f, 1.f );
			out.deposits.push_back( rec );
		} );

		r.requireObjectArray( "liquids", 0u, maxCatalogEntries, [&]( size_t, engine::core::ConfigReader& l ) {
			(void)l.requireString( "name" );
			LiquidRecord rec{};
			rec.uuid = parseUuidField( l, "uuid" );
			rec.densityKgM3 = l.requireFloat( "density_kg_m3", 1.f, 30000.f );
			rec.bulkPa = l.requireFloat( "bulk_pa", 1.e5f, 1.e12f );
			rec.cpJkgK = l.requireFloat( "cp_j_kg_k", 10.f, 50000.f );
			rec.conductivityWmK = l.requireFloat( "conductivity_w_m_k", 1.e-4f, 1000.f );
			rec.latentJkg = l.requireFloat( "latent_j_kg", 0.f, 1.e8f );
			rec.freezingK = l.requireFloat( "freezing_k", 0.f, 2000.f );
			rec.boilReferenceK = l.requireFloat( "boil_reference_k", 0.f, 3000.f );
			rec.expansionPerK = l.requireFloat( "expansion_per_k", -0.1f, 0.1f );
			rec.refractiveIndex = l.requireFloat( "refractive_index", 1.f, 10.f );
			out.liquids.push_back( rec );
		} );

		if ( r.ok() && out.registry.maxMaterials > 0u ) {
			const size_t total = out.matter.size() + out.fabricStocks.size() + out.textiles.size() +
								 out.deposits.size() + out.liquids.size();
			if ( total > size_t( out.registry.maxMaterials ) ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "registry.max_materials",
						"catalog material count exceeds configured registry.max_materials ceiling" );
			}
		}

		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<MaterialTraitsConfig>( std::move( status ).error() );
		return engine::core::configOk<MaterialTraitsConfig>( std::move( out ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MaterialTraitsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MaterialTraitsConfig>( "Materials/MaterialTraits" );
	}
};

class MaterialLibrary {
	struct HashSlot {
		engine::core::Uuid uuid{};
		MaterialId id{ InvalidMaterialId };
	};

	MaterialRegistryConfig registryCfg_{};
	MaterialSynthesisConfig synthesisCfg_{};
	std::vector<MaterialArchetype> archetypes_;
	std::vector<engine::core::Uuid> uuids_;
	std::vector<BulkTrait> bulk_;
	std::vector<PorousTrait> porous_;
	std::vector<MechanicalTrait> mechanical_;
	std::vector<ThermalTrait> thermal_;
	std::vector<TextileTrait> textile_;
	std::vector<OpticalTrait> optical_;
	std::vector<DepositTrait> deposit_;
	std::vector<HashSlot> uuidIndex_{};
	size_t tableMask_ = 0u;
	std::vector<MaterialId> matterSlotIndex_{};
	std::vector<MaterialId> fabricStockIndex_{};

	static size_t nextPowerOfTwo( size_t n ) noexcept {
		size_t cap = 16u;
		while ( cap < n && cap <= ( std::numeric_limits<size_t>::max() >> 1u ) )
			cap <<= 1u;
		return cap;
	}

	static float sanitizeMaxLoadFactor( float lf ) noexcept {
		if ( !std::isfinite( lf ) )
			return 0.65f;
		return std::clamp( lf, 0.25f, 0.90f );
	}

	size_t requiredTableCapacityFor( size_t materialCount ) const noexcept {
		return capacityFor( registryCfg_, materialCount );
	}
	static size_t capacityFor( const MaterialRegistryConfig& config, size_t materialCount ) noexcept {
		const float maxLf = sanitizeMaxLoadFactor( config.maxLoadFactor );
		const size_t byLoad = static_cast<size_t>(
			std::ceil( static_cast<double>( materialCount ) / static_cast<double>( maxLf ) ) );
		const size_t minSlots = std::max<size_t>( materialCount + 1u, byLoad );
		const size_t seed = std::max<size_t>( 16u, config.initialMaterialCapacity );
		return nextPowerOfTwo( std::max( seed, minSlots ) );
	}

	static void insertIntoTable( std::vector<HashSlot>& table, size_t mask, const engine::core::Uuid& u,
								 MaterialId id ) noexcept {
		size_t slot = detail::MaterialUuidHash{}(u)&mask;
		const size_t cap = table.size();
		for ( size_t probes = 0u; probes < cap; ++probes ) {
			if ( table[slot].id == InvalidMaterialId ) {
				table[slot] = { u, id };
				return;
			}
			slot = ( slot + 1u ) & mask;
		}
	}

	void rehashUuidIndex( size_t requestedCapacity ) {
		const size_t cap = nextPowerOfTwo( std::max( requestedCapacity, archetypes_.size() + 1u ) );
		std::vector<HashSlot> next( cap );
		const size_t mask = cap - 1u;
		for ( MaterialId id = 0u; id < MaterialId( uuids_.size() ); ++id ) {
			insertIntoTable( next, mask, uuids_[id], id );
		}
		uuidIndex_ = std::move( next );
		tableMask_ = mask;
	}

	void ensureUuidCapacityFor( size_t targetCount ) {
		const float maxLf = sanitizeMaxLoadFactor( registryCfg_.maxLoadFactor );
		const size_t cap = uuidIndex_.size();
		const size_t maxAllowed =
			cap > 0u ? std::min<size_t>( cap - 1u, static_cast<size_t>( std::floor( double( cap ) * maxLf ) ) )
					 : 0u;
		if ( cap == 0u || targetCount > maxAllowed ) {
			const size_t targetCap =
				std::max<size_t>( requiredTableCapacityFor( targetCount ), cap > 0u ? ( cap << 1u ) : 16u );
			rehashUuidIndex( targetCap );
		}
	}

	void setMatterSlot( uint32_t slot, MaterialId id ) {
		if ( slot == InvalidTraitIndex )
			return;
		if ( slot >= matterSlotIndex_.size() )
			matterSlotIndex_.resize( size_t( slot ) + 1u, InvalidMaterialId );
		matterSlotIndex_[slot] = id;
	}

	void setFabricStockSlot( uint32_t stockId, MaterialId id ) {
		if ( stockId == InvalidTraitIndex )
			return;
		if ( stockId >= fabricStockIndex_.size() )
			fabricStockIndex_.resize( size_t( stockId ) + 1u, InvalidMaterialId );
		fabricStockIndex_[stockId] = id;
	}

	void preflight( const engine::core::Uuid& uuid, uint32_t matter = InvalidTraitIndex,
					uint32_t stock = InvalidTraitIndex ) {
		if ( registryCfg_.maxMaterials > 0u && archetypes_.size() >= size_t( registryCfg_.maxMaterials ) ) {
			throw std::overflow_error( "MaterialLibrary exceeded configured registry.max_materials ceiling (" +
									   std::to_string( registryCfg_.maxMaterials ) +
									   "; set max_materials=0 for unbounded growth)" );
		}
		if ( archetypes_.size() >= InvalidMaterialId )
			throw std::overflow_error( "MaterialId space exhausted" );
		if ( !uuid || findByUuid( uuid ) != InvalidMaterialId )
			throw std::invalid_argument( "Empty or duplicate material UUID" );
		if ( matter != InvalidTraitIndex && findByLegacyMatterSlot( matter ) != InvalidMaterialId )
			throw std::invalid_argument( "Duplicate matter slot" );
		if ( stock != InvalidTraitIndex && findByFabricStockId( stock ) != InvalidMaterialId )
			throw std::invalid_argument( "Duplicate fabric stock slot" );
		ensureUuidCapacityFor( archetypes_.size() + 1u );
	}

	MaterialId appendArchetype( const engine::core::Uuid& uuid, MaterialArchetype arch ) {
		const MaterialId id = MaterialId( archetypes_.size() );
		arch.id = id;
		archetypes_.push_back( arch );
		uuids_.push_back( uuid );
		insertIntoTable( uuidIndex_, tableMask_, uuid, id );
		return id;
	}

	uint32_t addBulk( const BulkTrait& t ) {
		const uint32_t idx = uint32_t( bulk_.size() );
		bulk_.push_back( t );
		return idx;
	}
	uint32_t addPorous( const PorousTrait& t ) {
		const uint32_t idx = uint32_t( porous_.size() );
		porous_.push_back( t );
		return idx;
	}
	uint32_t addMechanical( const MechanicalTrait& t ) {
		const uint32_t idx = uint32_t( mechanical_.size() );
		mechanical_.push_back( t );
		return idx;
	}
	uint32_t addThermal( const ThermalTrait& t ) {
		const uint32_t idx = uint32_t( thermal_.size() );
		thermal_.push_back( t );
		return idx;
	}
	uint32_t addTextile( const TextileTrait& t ) {
		const uint32_t idx = uint32_t( textile_.size() );
		textile_.push_back( t );
		return idx;
	}
	uint32_t addOptical( const OpticalTrait& t ) {
		const uint32_t idx = uint32_t( optical_.size() );
		optical_.push_back( t );
		return idx;
	}
	uint32_t addDeposit( const DepositTrait& t ) {
		const uint32_t idx = uint32_t( deposit_.size() );
		deposit_.push_back( t );
		return idx;
	}

	static BulkTrait makeBulk( float rho, float bulkPa ) {
		const float c = std::sqrt( std::max( 1.f, bulkPa ) / std::max( 0.1f, rho ) );
		return { rho, bulkPa, rho * c, c };
	}

	void resetStorage( const MaterialRegistryConfig& regCfg, size_t expectedCount ) {
		registryCfg_ = regCfg;
		registryCfg_.maxLoadFactor = sanitizeMaxLoadFactor( regCfg.maxLoadFactor );
		archetypes_.clear();
		uuids_.clear();
		bulk_.clear();
		porous_.clear();
		mechanical_.clear();
		thermal_.clear();
		textile_.clear();
		optical_.clear();
		deposit_.clear();
		const size_t initCap = requiredTableCapacityFor( expectedCount );
		uuidIndex_.assign( initCap, HashSlot{} );
		tableMask_ = initCap - 1u;
		matterSlotIndex_.assign( std::max<uint32_t>( 1u, registryCfg_.initialMatterSlotCapacity ),
								 InvalidMaterialId );
		fabricStockIndex_.assign( std::max<uint32_t>( 1u, registryCfg_.initialFabricStockCapacity ),
								  InvalidMaterialId );
		const size_t reserveTarget = std::max<size_t>( expectedCount, registryCfg_.initialMaterialCapacity );
		archetypes_.reserve( reserveTarget );
		uuids_.reserve( reserveTarget );
		bulk_.reserve( reserveTarget );
		optical_.reserve( reserveTarget );
	}

	void populateFromConfig( const MaterialTraitsConfig& cfg ) {
		synthesisCfg_ = cfg.synthesis;
		const size_t total = cfg.matter.size() + cfg.fabricStocks.size() + cfg.textiles.size() +
							 cfg.deposits.size() + cfg.liquids.size();
		resetStorage( cfg.registry, total );

		// 1. Register Matter records.
		for ( const auto& d : cfg.matter )
			(void)registerMatter( d );

		// 2. Register built Fabric stock & loose deposit records.
		for ( const auto& d : cfg.fabricStocks )
			(void)registerFabricStock( d );

		// 3. Register woven Textile records.
		for ( const auto& d : cfg.textiles )
			(void)registerTextile( d );

		// 4. Register atmospheric Deposit records.
		for ( const auto& d : cfg.deposits )
			(void)registerDeposit( d );

		// 5. Register Liquid records.
		for ( const auto& d : cfg.liquids )
			(void)registerLiquid( d );
	}

	explicit MaterialLibrary( const MaterialRegistryConfig& regCfg, bool /*emptyTag*/ ) {
		resetStorage( regCfg, 0u );
	}

public:
	MaterialLibrary() { populateFromConfig( MaterialTraitsConfig::defaults() ); }
	explicit MaterialLibrary( const MaterialTraitsConfig& cfg ) { populateFromConfig( cfg ); }

	[[nodiscard]] static MaterialLibrary createEmpty( const MaterialRegistryConfig& regCfg = {} ) {
		return MaterialLibrary( regCfg, true );
	}

	[[nodiscard]] static MaterialLibrary buildFromConfig( const MaterialTraitsConfig& cfg ) {
		return MaterialLibrary( cfg );
	}

	[[nodiscard]] static MaterialLibrary buildDefaultTable() { return MaterialLibrary(); }

	[[nodiscard]] static const MaterialLibrary& defaultTable() {
		static const MaterialLibrary lib = buildDefaultTable();
		return lib;
	}

	[[nodiscard]] static const MaterialLibrary& standard() { return defaultTable(); }

	void configure( const MaterialTraitsConfig& cfg ) { *this = MaterialLibrary( cfg ); }

	void setRegistryConfig( const MaterialRegistryConfig& requested ) {
		auto next = requested;
		next.maxLoadFactor = sanitizeMaxLoadFactor( requested.maxLoadFactor );
		if ( next.maxMaterials > 0u && archetypes_.size() > size_t( next.maxMaterials ) )
			throw std::overflow_error(
				"MaterialLibrary current material count exceeds new registry.max_materials ceiling" );
		const size_t targetCap = capacityFor( next, archetypes_.size() );
		if ( targetCap > uuidIndex_.size() )
			rehashUuidIndex( targetCap );
		registryCfg_ = next;
	}

	void reserveMaterials( size_t expectedTotalMaterials ) {
		if ( registryCfg_.maxMaterials > 0u && expectedTotalMaterials > size_t( registryCfg_.maxMaterials ) ) {
			throw std::overflow_error(
				"MaterialLibrary::reserveMaterials exceeds configured registry.max_materials ceiling" );
		}
		archetypes_.reserve( expectedTotalMaterials );
		uuids_.reserve( expectedTotalMaterials );
		bulk_.reserve( expectedTotalMaterials );
		mechanical_.reserve( expectedTotalMaterials );
		thermal_.reserve( expectedTotalMaterials );
		optical_.reserve( expectedTotalMaterials );
		const size_t targetCap = requiredTableCapacityFor( expectedTotalMaterials );
		if ( targetCap > uuidIndex_.size() )
			rehashUuidIndex( targetCap );
	}

	MaterialId registerMatter( const MatterRecord& d ) {
		preflight( d.uuid, d.legacyMatterSlot );
		MaterialArchetype arch{ 0u,
								TraitBulk | TraitMechanical | TraitThermal | TraitOptical,
								d.legacyMatterSlot,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								0u };
		const float estBulk = ( d.densityKgM3 > 5000.f )   ? 1.4e11f
							  : ( d.densityKgM3 > 1800.f ) ? 3.5e10f
							  : ( d.densityKgM3 > 500.f )  ? 2.2e9f
														   : 1.4e5f;
		arch.bulkIdx = addBulk( makeBulk( d.densityKgM3, estBulk ) );

		const float crushPa = d.crushPa > 0.f ? d.crushPa : std::max( 1.e5f, d.shearKPa * 3000.f );
		arch.mechanicalIdx =
			addMechanical( { estBulk * 1.4f, 0.26f, crushPa, std::max( 1.f, d.separationJm2 ), d.friction,
							 d.friction * d.wetGripRatio, d.friction * d.wornGripRatio, d.restitution,
							 d.scourJm2, 1.f / std::max( 1.e6f, estBulk ), crushPa, crushPa * 0.15f } );

		arch.thermalIdx =
			addThermal( { d.densityKgM3 > 5000.f ? 460.f : 900.f, d.densityKgM3 > 5000.f ? 52.f : 1.4f, 0.90f,
						  0.f, 1500.f, 2800.f, 0.f, 1.e-5f } );

		if ( d.hasPorosity ) {
			arch.traits |= TraitPorous;
			arch.porousIdx =
				addPorous( { d.connectedPorosity, d.capillaryPorosity, 8.e-6f, d.sorptivityKgM2RootS, 1.e-8f,
							 68.f, 24.f, 0.016f, 0.005f, 0.25f, d.drainSeconds, d.fallingFraction } );
		}

		arch.opticalIdx = addOptical( { Vec4{ d.albedoR, d.albedoG, d.albedoB, d.roughness },
										Vec4{ 1.f, 1.f, 1.f, d.ior }, 0.0002f, d.metallic, 0.f, 0.55f } );

		const MaterialId id = appendArchetype( d.uuid, arch );
		setMatterSlot( d.legacyMatterSlot, id );
		return id;
	}

	MaterialId registerFabricStock( const FabricStockRecord& d ) {
		preflight( d.uuid, InvalidTraitIndex, d.stockId );
		const auto base = detail::stockBaseline( d.stockId );
		MaterialArchetype arch{ 0u,
								TraitBulk | TraitMechanical | TraitThermal | TraitOptical | TraitAnisotropic,
								d.legacyMatterSlot,
								d.stockId,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								d.groupId };
		const float youngs =
			d.compliancePerPa > 0.f ? std::min( 2.e11f, 1.f / d.compliancePerPa ) : base.youngsPa;
		arch.bulkIdx = addBulk( makeBulk( std::max( 10.f, d.dryDensityKgM3 ), youngs * 0.65f ) );
		if ( d.connectedPorosity > 0.f ) {
			arch.traits |= TraitPorous;
			arch.porousIdx =
				addPorous( { d.connectedPorosity, d.capillaryPorosity,
							 d.grainDiameterM > 0.f ? 0.15f * d.grainDiameterM : 5.e-6f, d.sorptivityKgM2RootS,
							 d.conductivityMps, d.advancingDeg, d.recedingDeg, d.manningN,
							 d.groupId == 3u ? 0.045f : 0.002f, d.retainedMm, 24.f, 0.38f } );
		}
		const float dryFric = d.dryFriction >= 0.f ? d.dryFriction : base.dryFriction;
		const float restit = d.restitution >= 0.f ? d.restitution : base.restitution;
		arch.mechanicalIdx = addMechanical(
			{ youngs, d.groupId == 9u ? 0.29f : 0.24f, d.compressivePa > 0.f ? d.compressivePa : base.yieldPa,
			  base.fractureJm2, dryFric, base.wetFriction, base.dryFriction * 0.88f, restit, d.durabilityJm2,
			  d.compliancePerPa, d.compressivePa, d.flexuralPa } );
		arch.thermalIdx = addThermal( { base.thermalCp, base.thermalK, d.groupId == 9u ? 0.35f : 0.92f, 0.f,
										1500.f, 2900.f, 0.f, 9.e-6f } );
		arch.opticalIdx =
			addOptical( { Vec4{ base.albedoR, base.albedoG, base.albedoB, d.roughness },
						  Vec4{ 1.f, 1.f, 1.f, 1.52f }, d.roughnessM, base.metallic, 0.f, 0.52f } );
		if ( d.erodibilityKgM2SPa > 0.f || d.grainDiameterM > 0.f ) {
			arch.traits |= TraitDeposit;
			arch.depositIdx = addDeposit( { d.grainDensityKgM3, d.grainDiameterM, d.erosionThresholdPa,
											d.depositThresholdPa, d.erodibilityKgM2SPa, 1.8f, 0.4f, 0.75f } );
		}
		const MaterialId id = appendArchetype( d.uuid, arch );
		setFabricStockSlot( d.stockId, id );
		return id;
	}

	MaterialId registerTextile( const TextileRecord& d ) {
		preflight( d.uuid );
		MaterialArchetype arch{ 0u,
								TraitBulk | TraitPorous | TraitMechanical | TraitThermal | TraitTextile |
									TraitOptical | TraitAnisotropic,
								0u,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								10u };
		const float warpNm = d.warpJcm2 * 1.e4f;
		const float weftNm = d.fillJcm2 * 1.e4f;
		const float biasNm = 0.35f * ( warpNm + weftNm );
		const float arealMass = std::clamp( 0.08f + 0.45f * d.warpJcm2, 0.06f, 0.85f );
		arch.bulkIdx = addBulk( makeBulk( 1320.f, 2.5e9f ) );
		arch.porousIdx = addPorous(
			{ 0.62f, 0.48f, 2.5e-5f, 0.085f, 4.e-5f, 52.f, 18.f, 0.025f, 0.02f, 0.45f, 8.f, 0.42f } );
		arch.mechanicalIdx = addMechanical( { 1.5e8f, 0.34f, 1.2e7f, warpNm, 0.58f, 0.72f, 0.50f, 0.05f,
											  d.wearAt * 1000.f, 6.e-9f, 1.2e7f, 2.e6f } );
		arch.thermalIdx = addThermal( { 1340.f, 0.055f, 0.94f, 0.f, 0.f, 0.f, 535.f, 5.e-5f } );
		arch.textileIdx =
			addTextile( { arealMass, warpNm, weftNm, biasNm, 0.002f * std::sqrt( warpNm * weftNm ), 1.65f,
						  d.sewnJcm2 * 1.e4f, d.relaxSeconds } );
		arch.opticalIdx = addOptical( { Vec4{ 0.14f, 0.13f, 0.15f, 0.86f }, Vec4{ 0.92f, 0.92f, 0.96f, 1.54f },
										0.00018f, 0.f, 0.0015f, 0.48f } );
		return appendArchetype( d.uuid, arch );
	}

	MaterialId registerDeposit( const DepositRecord& d ) {
		preflight( d.uuid );
		MaterialArchetype arch{ 0u,
								TraitBulk | TraitOptical | TraitDeposit,
								0u,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								11u };
		arch.bulkIdx = addBulk( makeBulk( 1450.f, 8.e7f ) );
		arch.opticalIdx = addOptical( { Vec4{ d.tintR, d.tintG, d.tintB, d.roughness },
										Vec4{ 1.f, 1.f, 1.f, 1.50f }, 0.00004f, 0.f, 0.f, d.wetBrightness } );
		arch.depositIdx = addDeposit( { 1850.f, 0.000035f, 0.12f * d.scourRatio, 0.04f, 0.0015f, d.wetBinding,
										d.captureMps, d.launchMps } );
		return appendArchetype( d.uuid, arch );
	}

	MaterialId registerLiquid( const LiquidRecord& d ) {
		preflight( d.uuid );
		MaterialArchetype arch{ 0u,
								TraitBulk | TraitThermal | TraitOptical | TraitLiquid,
								0u,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								12u };
		arch.bulkIdx = addBulk( makeBulk( d.densityKgM3, d.bulkPa ) );
		arch.thermalIdx = addThermal( { d.cpJkgK, d.conductivityWmK, 0.96f, d.latentJkg, d.freezingK,
										d.boilReferenceK, 0.f, d.expansionPerK } );
		arch.opticalIdx = addOptical( { Vec4{ 0.015f, 0.032f, 0.042f, 0.03f },
										Vec4{ 1.f, 1.f, 1.f, d.refractiveIndex }, 1.e-6f, 0.f, 0.02f, 1.f } );
		return appendArchetype( d.uuid, arch );
	}

	MaterialId registerCustomMaterial(
		const engine::core::Uuid& uuid, const BulkTrait* bulkTrait, const MechanicalTrait* mechTrait,
		const ThermalTrait* thermalTrait, const OpticalTrait* opticalTrait,
		const PorousTrait* porousTrait = nullptr, const TextileTrait* textileTrait = nullptr,
		const DepositTrait* depositTrait = nullptr, TraitMask extraFlags = TraitNone, uint32_t groupId = 0u,
		uint32_t legacyMatterSlot = InvalidTraitIndex, uint32_t fabricStockId = InvalidTraitIndex ) {
		preflight( uuid, legacyMatterSlot, fabricStockId );
		MaterialArchetype arch{ 0u,
								extraFlags,
								legacyMatterSlot == InvalidTraitIndex ? 0u : legacyMatterSlot,
								fabricStockId,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								InvalidTraitIndex,
								groupId };
		if ( bulkTrait != nullptr ) {
			arch.traits |= TraitBulk;
			arch.bulkIdx = addBulk( *bulkTrait );
		}
		if ( porousTrait != nullptr ) {
			arch.traits |= TraitPorous;
			arch.porousIdx = addPorous( *porousTrait );
		}
		if ( mechTrait != nullptr ) {
			arch.traits |= TraitMechanical;
			arch.mechanicalIdx = addMechanical( *mechTrait );
		}
		if ( thermalTrait != nullptr ) {
			arch.traits |= TraitThermal;
			arch.thermalIdx = addThermal( *thermalTrait );
		}
		if ( textileTrait != nullptr ) {
			arch.traits |= TraitTextile;
			arch.textileIdx = addTextile( *textileTrait );
		}
		if ( opticalTrait != nullptr ) {
			arch.traits |= TraitOptical;
			arch.opticalIdx = addOptical( *opticalTrait );
		}
		if ( depositTrait != nullptr ) {
			arch.traits |= TraitDeposit;
			arch.depositIdx = addDeposit( *depositTrait );
		}
		const MaterialId id = appendArchetype( uuid, arch );
		if ( legacyMatterSlot != InvalidTraitIndex )
			setMatterSlot( legacyMatterSlot, id );
		if ( fabricStockId != InvalidTraitIndex )
			setFabricStockSlot( fabricStockId, id );
		return id;
	}

	[[nodiscard]] const MaterialRegistryConfig& registryConfig() const noexcept { return registryCfg_; }
	[[nodiscard]] const MaterialSynthesisConfig& synthesisConfig() const noexcept { return synthesisCfg_; }

	[[nodiscard]] WashburnState washburnImbibition( PorousTrait p, float contactSeconds, float availableFilmMm,
													float liquidDensityKgM3, float liquidViscosityPaS,
													float liquidTensionNm ) const noexcept {
		return engine::materials::washburnImbibition( p, contactSeconds, availableFilmMm, liquidDensityKgM3,
													  liquidViscosityPaS, liquidTensionNm, synthesisCfg_ );
	}

	[[nodiscard]] FrostPhaseState evaluateFrostPhase( float surfaceTempK, float wetness01, float frostCover01,
													  float salinityGkg, float dryFriction,
													  float wetFriction ) const noexcept {
		return engine::materials::evaluateFrostPhase( surfaceTempK, wetness01, frostCover01, salinityGkg,
													  dryFriction, wetFriction, synthesisCfg_ );
	}

	[[nodiscard]] AcousticFractureResponse synthesizeAcousticFracture( BulkTrait bulk, MechanicalTrait mech,
																	   PorousTrait porous,
																	   float poreSaturation01,
																	   float iceFraction01 ) const noexcept {
		return engine::materials::synthesizeAcousticFracture( bulk, mech, porous, poreSaturation01,
															  iceFraction01, synthesisCfg_ );
	}

	[[nodiscard]] LocalMaterialProfile synthesizeLocalMaterial( LocalMaterialQuery q ) const noexcept {
		return engine::materials::synthesizeLocalMaterial( q, synthesisCfg_ );
	}
	[[nodiscard]] size_t tableCapacity() const noexcept { return uuidIndex_.size(); }
	[[nodiscard]] uint32_t maxMaterials() const noexcept { return registryCfg_.maxMaterials; }
	[[nodiscard]] float maxLoadFactor() const noexcept { return registryCfg_.maxLoadFactor; }
	[[nodiscard]] float loadFactor() const noexcept {
		return uuidIndex_.empty()
				   ? 0.f
				   : static_cast<float>( archetypes_.size() ) / static_cast<float>( uuidIndex_.size() );
	}

	MaterialId findByUuid( const engine::core::Uuid& u ) const noexcept {
		if ( uuidIndex_.empty() )
			return InvalidMaterialId;
		const size_t cap = uuidIndex_.size();
		size_t slot = detail::MaterialUuidHash{}(u)&tableMask_;
		for ( size_t probes = 0u; probes < cap; ++probes ) {
			const auto& entry = uuidIndex_[slot];
			if ( entry.id == InvalidMaterialId )
				return InvalidMaterialId;
			if ( entry.uuid == u )
				return entry.id;
			slot = ( slot + 1u ) & tableMask_;
		}
		return InvalidMaterialId;
	}

	MaterialId findByLegacyMatterSlot( uint32_t slot ) const noexcept {
		return slot < matterSlotIndex_.size() ? matterSlotIndex_[slot] : InvalidMaterialId;
	}

	MaterialId findByFabricStockId( uint32_t stockId ) const noexcept {
		return stockId < fabricStockIndex_.size() ? fabricStockIndex_[stockId] : InvalidMaterialId;
	}

	const engine::core::Uuid& uuidOf( MaterialId id ) const {
		if ( id >= uuids_.size() )
			throw std::out_of_range( "Invalid MaterialId" );
		return uuids_[id];
	}

	const MaterialArchetype& archetype( MaterialId id ) const {
		if ( id >= archetypes_.size() )
			throw std::out_of_range( "Invalid MaterialId" );
		return archetypes_[id];
	}
	const BulkTrait* bulk( MaterialId id ) const noexcept {
		if ( id >= archetypes_.size() || archetypes_[id].bulkIdx == InvalidTraitIndex )
			return nullptr;
		return &bulk_[archetypes_[id].bulkIdx];
	}
	const PorousTrait* porous( MaterialId id ) const noexcept {
		if ( id >= archetypes_.size() || archetypes_[id].porousIdx == InvalidTraitIndex )
			return nullptr;
		return &porous_[archetypes_[id].porousIdx];
	}
	const MechanicalTrait* mechanical( MaterialId id ) const noexcept {
		if ( id >= archetypes_.size() || archetypes_[id].mechanicalIdx == InvalidTraitIndex )
			return nullptr;
		return &mechanical_[archetypes_[id].mechanicalIdx];
	}
	const ThermalTrait* thermal( MaterialId id ) const noexcept {
		if ( id >= archetypes_.size() || archetypes_[id].thermalIdx == InvalidTraitIndex )
			return nullptr;
		return &thermal_[archetypes_[id].thermalIdx];
	}
	const TextileTrait* textile( MaterialId id ) const noexcept {
		if ( id >= archetypes_.size() || archetypes_[id].textileIdx == InvalidTraitIndex )
			return nullptr;
		return &textile_[archetypes_[id].textileIdx];
	}
	const OpticalTrait* optical( MaterialId id ) const noexcept {
		if ( id >= archetypes_.size() || archetypes_[id].opticalIdx == InvalidTraitIndex )
			return nullptr;
		return &optical_[archetypes_[id].opticalIdx];
	}
	const DepositTrait* deposit( MaterialId id ) const noexcept {
		if ( id >= archetypes_.size() || archetypes_[id].depositIdx == InvalidTraitIndex )
			return nullptr;
		return &deposit_[archetypes_[id].depositIdx];
	}

	size_t count() const noexcept { return archetypes_.size(); }
	std::span<const MaterialArchetype> archetypes() const noexcept { return archetypes_; }
	std::span<const BulkTrait> bulkTable() const noexcept { return bulk_; }
	std::span<const PorousTrait> porousTable() const noexcept { return porous_; }
	std::span<const MechanicalTrait> mechanicalTable() const noexcept { return mechanical_; }
	std::span<const ThermalTrait> thermalTable() const noexcept { return thermal_; }
	std::span<const TextileTrait> textileTable() const noexcept { return textile_; }
	std::span<const OpticalTrait> opticalTable() const noexcept { return optical_; }
	std::span<const DepositTrait> depositTable() const noexcept { return deposit_; }
};

[[nodiscard]] inline MaterialLibrary buildDefaultTable() {
	return MaterialLibrary::buildDefaultTable();
}

[[nodiscard]] inline const MaterialLibrary& defaultTable() {
	return MaterialLibrary::defaultTable();
}

[[nodiscard]] inline engine::core::ConfigResult<MaterialLibrary>
loadMaterialCatalogFromConfig( const engine::core::ConfigObject& obj, std::string_view filePath = "<memory>" ) {
	auto cfg = MaterialTraitsConfig::fromConfig( obj, filePath );
	if ( !cfg )
		return engine::core::configErr<MaterialLibrary>( std::move( cfg ).error() );
	return engine::core::configOk<MaterialLibrary>( MaterialLibrary::buildFromConfig( cfg.value() ) );
}

[[nodiscard]] inline engine::core::ConfigResult<MaterialLibrary>
loadMaterialCatalogFromConfig( const engine::core::ConfigRegistry& registry,
							   std::string_view key = "Engine/Materials/MaterialTraits" ) {
	const auto* cfg = registry.tryGet<MaterialTraitsConfig>( key );
	if ( !cfg ) {
		return engine::core::configErr<MaterialLibrary>( engine::core::ConfigError{
			engine::core::ConfigErrorCode::FileNotFound,
			{},
			std::string( key ),
			0u,
			0u,
			"MaterialTraitsConfig is not loaded in ConfigRegistry",
		} );
	}
	return engine::core::configOk<MaterialLibrary>( MaterialLibrary::buildFromConfig( *cfg ) );
}
#endif // !__METAL_VERSION__

} // namespace engine::materials
