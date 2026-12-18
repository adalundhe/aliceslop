#pragma once
// Rolling 512x512 (10 cm pitch = 51.2 m x 51.2 m) toroidal Poroelastic,
// Plastic Indentation, Mass-Conserving Rim Heave, Mud Suction & Snow Sintering Field.
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine::physics::deformation {

#ifdef __METAL_VERSION__
using Vec2 = metal::float2;
using Vec4 = metal::float4;
constant uint32_t GridSize = 512u;
constant uint32_t GridMask = 511u;
constant uint32_t TileSize = 16u;
constant uint32_t TilesPerAxis = 32u;
constant uint32_t TotalTiles = 1024u;
constant uint32_t ActiveMaskWords = 32u;
constant uint32_t MaxRelaxSubsteps = 4u;
constant float PitchCm = 10.f;
constant float PitchM = 0.1f;
constant uint32_t MaxStampsPerDispatch = 64u;
#else
using Vec2 = simd_float2;
using Vec4 = simd_float4;
inline constexpr uint32_t GridSize = 512u;
inline constexpr uint32_t GridMask = 511u;
inline constexpr uint32_t TileSize = 16u;
inline constexpr uint32_t TilesPerAxis = 32u;
inline constexpr uint32_t TotalTiles = 1024u;
inline constexpr uint32_t ActiveMaskWords = 32u;
inline constexpr uint32_t MaxRelaxSubsteps = 4u;
inline constexpr float PitchCm = 10.f;
inline constexpr float PitchM = 0.1f;
inline constexpr uint32_t MaxStampsPerDispatch = 64u;
#endif

enum SubstrateKind : uint32_t {
	SubstrateSoilMud = 0u,
	SubstrateSnow = 1u,
	SubstrateTurf = 2u,
	SubstrateSandGravel = 3u,
	SubstratePaving = 4u
};

enum StampShape : uint32_t { ShapeEllipse = 0u, ShapeCapsule = 1u };

// Primary state texture RGBA16Float:
//   x = plasticDepthMm      (>= 0, irreversible downward indentation in mm)
//   y = elasticDeflectionMm (>= 0, Kelvin-Voigt viscoelastic deflection, rebounds over time)
//   z = compaction01        (0..1, pore-space compaction & snow sintering densification)
//   w = porePressureKPa     (signed: >0 Biot compression squeezing water out, <0 mud suction)
//
// Auxiliary displacement & fluid-coupling texture RGBA16Float:
//   x = rimHeightMm         (>= 0, mass-conserving displaced perimeter rim height in mm)
//   y = squeezedWaterMm     (>= 0, pore water expelled onto the surface film via Darcy flow)
//   z = shearSlipXMm        (tangential smear X in mm)
//   w = shearSlipYMm        (tangential smear Y in mm)

struct FootstepContactEvent {
	Vec4 worldPosAndDuration; // xy = world cm, z = world z cm, w = contact duration s
	Vec4 dirAndFootDims;	  // xy = unit boot forward dir, z = halfLengthCm, w = halfWidthCm
	Vec4 forcesAndLift;		  // x = normalForceN, y = shearX_N, z = shearY_N, w = liftVelMps (mud suction)
	uint32_t substrateKind;
	uint32_t materialId;
	float saturation01;
	float layerThicknessMm;
	float youngsModulusPa;
	float yieldStressPa;
	float porosity;
	float hydraulicConductivityMps;
};
static_assert( sizeof( FootstepContactEvent ) == 80, "FootstepContactEvent ABI" );

struct RigidContactEvent {
	Vec4 worldPosAndDuration; // xyz = world cm, w = contact duration s
	Vec4 axisAndHalfExtents;  // xy = unit principal axis, z = halfLengthCm, w = halfWidthCm
	Vec4 impulseAndSpin;	  // x = normalImpulseNs, y = tangentialXNs, z = tangentialYNs, w = angularSpinRadS
	uint32_t substrateKind;
	uint32_t materialId;
	float saturation01;
	float layerThicknessMm;
	float youngsModulusPa;
	float yieldStressPa;
	float porosity;
	float hydraulicConductivityMps;
};
static_assert( sizeof( RigidContactEvent ) == 80, "RigidContactEvent ABI" );

struct DeformationStamp {
	Vec4 centerAndRadius; // xy = world cm, z = halfLengthCm, w = halfWidthCm
	Vec4 dirAndShear;	  // xy = unit forward dir, zw = shear traction force XY (N)
	Vec4 loadAndSuction;  // x = normalForceN, y = durationS, z = liftVelMps, w = rimWidthCm
	Vec4 mechanical;	  // x = youngsModulusPa, y = yieldStressPa, z = compliancePerPa, w = layerThicknessMm
	Vec4 poroelastic;	  // x = porosity, y = hydraulicConductivityMps, z = saturation01, w = cohesionPa
	uint32_t substrateKind;
	uint32_t shapeKind;
	float rimAreaScale; // Exact analytical I_in / I_rim ratio for volume-conserving rim heave
	float pad0;
};
static_assert( sizeof( DeformationStamp ) == 96, "DeformationStamp ABI" );

struct DeformationParams {
	int32_t originCellX;
	int32_t originCellY;
	int32_t oldOriginCellX;
	int32_t oldOriginCellY;
	uint32_t stampCount;
	uint32_t gridSize;
	float pitchCm;
	float dt;
	float elasticRelaxTauS;		 // Kelvin-Voigt elastic recovery timescale (e.g. 0.35 s)
	float poreDiffusivityM2S;	 // Biot-Darcy hydraulic diffusivity D_p (m^2/s)
	float verticalDrainRatePerS; // Vertical surface drainage rate (1/s)
	float storageMmPerKPa;		 // Expelled surface water film per kPa*s drained
	float snowSinterRatePerS;	 // Ice-grain sintering hardening rate when T < 273.15 K
	float rainWashRatePerS;		 // Optional rain slumping erosion rate (0 in dry)
	float snowFillMmPerS;		 // Optional active snowfall/drift track infill rate
	float ambientTempK;			 // Ambient temperature K (controls snow sintering)
	uint32_t substeps;			 // Fused temporal-blocked substeps per dispatch (1..MaxRelaxSubsteps)
	uint32_t useActiveTiles;	 // 0 = dense 32x32 grid, 1 = sparse indirect active tiles
	float elasticDecay;			 // Precomputed exp(-dt / max(0.02, elasticRelaxTauS))
	float drainDecay;			 // Precomputed exp(-dt * max(0, verticalDrainRatePerS))
	float sinterGain;			 // Precomputed T < 273.15 && rate > 0 ? 1 - exp(-dt * snowSinterRatePerS) : 0
	float washDecay;			 // Precomputed rainWashRatePerS > 0 ? exp(-dt * rainWashRatePerS) : 1
	float poreAlpha;			 // Precomputed min(0.22, dt * poreDiffusivityM2S / pitchM^2)
	float snowFillStep;			 // Precomputed dt * max(0, snowFillMmPerS)
};
static_assert( sizeof( DeformationParams ) == 96, "DeformationParams ABI" );

// First 12 bytes match MTLDispatchThreadgroupsIndirectArguments exactly.
struct DeformationIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t activeTileCount;
};
static_assert( sizeof( DeformationIndirectArgs ) == 16, "DeformationIndirectArgs ABI" );

#ifndef __METAL_VERSION__
inline void prepareDeformationParams( DeformationParams& p, uint32_t substeps = 3u,
									  bool useActiveTiles = true ) {
	const float dt = std::max( 0.f, p.dt );
	const float pitchM = std::max( 0.01f, p.pitchCm * 0.01f );
	p.substeps = std::clamp( substeps, 1u, MaxRelaxSubsteps );
	p.useActiveTiles = useActiveTiles ? 1u : 0u;
	p.elasticDecay = ( dt > 0.f ) ? std::exp( -dt / std::max( 0.02f, p.elasticRelaxTauS ) ) : 1.f;
	p.drainDecay = ( dt > 0.f ) ? std::exp( -dt * std::max( 0.f, p.verticalDrainRatePerS ) ) : 1.f;
	p.sinterGain = ( dt > 0.f && p.ambientTempK < 273.15f && p.snowSinterRatePerS > 0.f )
					   ? ( 1.f - std::exp( -dt * p.snowSinterRatePerS ) )
					   : 0.f;
	p.washDecay = ( dt > 0.f && p.rainWashRatePerS > 0.f ) ? std::exp( -dt * p.rainWashRatePerS ) : 1.f;
	p.poreAlpha = std::min( 0.22f, dt * std::max( 0.f, p.poreDiffusivityM2S ) / ( pitchM * pitchM ) );
	p.snowFillStep = dt * std::max( 0.f, p.snowFillMmPerS );
}
#endif

// Shared toroidal coordinate helpers (exact across positive & negative world coordinates).
inline int32_t worldCmToCell( float worldCoordCm, float pitchCm ) {
#ifdef __METAL_VERSION__
	return int32_t( metal::floor( worldCoordCm / pitchCm ) );
#else
	return int32_t( std::floor( worldCoordCm / pitchCm ) );
#endif
}

inline uint32_t cellToTexel( int32_t cell ) {
	return uint32_t( cell ) & GridMask;
}

inline int32_t texelToCell( uint32_t texel, int32_t originCell ) {
	const uint32_t offset = ( texel - uint32_t( originCell ) ) & GridMask;
	return originCell + int32_t( offset );
}

inline Vec2 texelToWorldCm( uint32_t tx, uint32_t ty, int32_t originCellX, int32_t originCellY,
							float pitchCm ) {
	const int32_t cx = texelToCell( tx, originCellX );
	const int32_t cy = texelToCell( ty, originCellY );
	return Vec2{ ( float( cx ) + 0.5f ) * pitchCm, ( float( cy ) + 0.5f ) * pitchCm };
}

inline float netDisplacementMm( Vec4 state, Vec4 aux ) {
	return aux.x - state.x - state.y;
}

// Analytical mass-conserving ratio I_in / I_rim for depression profile (1 - r^2)
// and perimeter rim profile 16 * s^2 * (1 - s)^2 over r in (1, 1 + dr].
inline float computeRimAreaScale( float halfLengthCm, float halfWidthCm, float rimWidthCm ) {
#ifdef __METAL_VERSION__
	const float minR = metal::max( 4.f, metal::min( halfLengthCm, halfWidthCm ) );
	const float dr = metal::max( 0.25f, rimWidthCm / minR );
#else
	const float minR = std::max( 4.f, std::min( halfLengthCm, halfWidthCm ) );
	const float dr = std::max( 0.25f, rimWidthCm / minR );
#endif
	return 15.f / ( 32.f * dr * ( 1.f + 0.5f * dr ) );
}

inline DeformationStamp stampFromFootstep( FootstepContactEvent e ) {
#ifdef __METAL_VERSION__
	const float dLen = metal::max( 1.e-6f, metal::sqrt( e.dirAndFootDims.x * e.dirAndFootDims.x +
														e.dirAndFootDims.y * e.dirAndFootDims.y ) );
	const float halfL = metal::max( 8.f, e.dirAndFootDims.z );
	const float halfW = metal::max( 6.f, e.dirAndFootDims.w );
	const float youngs = metal::max( 1.e4f, e.youngsModulusPa );
	const float yieldPa = metal::max( 1.e3f, e.yieldStressPa );
#else
	const float dLen = std::max( 1.e-6f, std::sqrt( e.dirAndFootDims.x * e.dirAndFootDims.x +
													e.dirAndFootDims.y * e.dirAndFootDims.y ) );
	const float halfL = std::max( 8.f, e.dirAndFootDims.z );
	const float halfW = std::max( 6.f, e.dirAndFootDims.w );
	const float youngs = std::max( 1.e4f, e.youngsModulusPa );
	const float yieldPa = std::max( 1.e3f, e.yieldStressPa );
#endif
	const float rimW = halfW * 1.15f;
	const float cohesion = ( e.substrateKind == SubstrateSoilMud ) ? ( 4500.f * e.saturation01 )
						   : ( e.substrateKind == SubstrateSnow )  ? 1800.f
																   : 600.f;
	return { Vec4{ e.worldPosAndDuration.x, e.worldPosAndDuration.y, halfL, halfW },
			 Vec4{ e.dirAndFootDims.x / dLen, e.dirAndFootDims.y / dLen, e.forcesAndLift.y, e.forcesAndLift.z },
			 Vec4{ e.forcesAndLift.x, e.worldPosAndDuration.w, e.forcesAndLift.w, rimW },
			 Vec4{ youngs, yieldPa, 1.f / youngs, e.layerThicknessMm },
			 Vec4{ e.porosity, e.hydraulicConductivityMps, e.saturation01, cohesion },
			 e.substrateKind,
			 ShapeCapsule,
			 computeRimAreaScale( halfL, halfW, rimW ),
			 0.f };
}

inline DeformationStamp stampFromRigid( RigidContactEvent e ) {
#ifdef __METAL_VERSION__
	const float dLen = metal::max( 1.e-6f, metal::sqrt( e.axisAndHalfExtents.x * e.axisAndHalfExtents.x +
														e.axisAndHalfExtents.y * e.axisAndHalfExtents.y ) );
	const float dt = metal::max( 1.e-4f, e.worldPosAndDuration.w );
	const float halfL = metal::max( 8.f, e.axisAndHalfExtents.z );
	const float halfW = metal::max( 8.f, e.axisAndHalfExtents.w );
	const float youngs = metal::max( 1.e4f, e.youngsModulusPa );
	const float yieldPa = metal::max( 1.e3f, e.yieldStressPa );
#else
	const float dLen = std::max( 1.e-6f, std::sqrt( e.axisAndHalfExtents.x * e.axisAndHalfExtents.x +
													e.axisAndHalfExtents.y * e.axisAndHalfExtents.y ) );
	const float dt = std::max( 1.e-4f, e.worldPosAndDuration.w );
	const float halfL = std::max( 8.f, e.axisAndHalfExtents.z );
	const float halfW = std::max( 8.f, e.axisAndHalfExtents.w );
	const float youngs = std::max( 1.e4f, e.youngsModulusPa );
	const float yieldPa = std::max( 1.e3f, e.yieldStressPa );
#endif
	const float rimW = 0.5f * ( halfL + halfW );
	const float cohesion = ( e.substrateKind == SubstrateSoilMud ) ? ( 4500.f * e.saturation01 ) : 1200.f;
	return { Vec4{ e.worldPosAndDuration.x, e.worldPosAndDuration.y, halfL, halfW },
			 Vec4{ e.axisAndHalfExtents.x / dLen, e.axisAndHalfExtents.y / dLen, e.impulseAndSpin.y / dt,
				   e.impulseAndSpin.z / dt },
			 Vec4{ e.impulseAndSpin.x / dt, dt, 0.f, rimW },
			 Vec4{ youngs, yieldPa, 1.f / youngs, e.layerThicknessMm },
			 Vec4{ e.porosity, e.hydraulicConductivityMps, e.saturation01, cohesion },
			 e.substrateKind,
			 ShapeEllipse,
			 computeRimAreaScale( halfL, halfW, rimW ),
			 0.f };
}

#ifndef __METAL_VERSION__
struct DeformationFieldConfig {
	float pitchCm = PitchCm;
	float dtS = 1.f / 30.f;
	float elasticRelaxTauS = 0.25f;
	float poreDiffusivityM2S = 0.04f;
	float verticalDrainRatePerS = 1.8f;
	float storageMmPerKPa = 0.045f;
	float snowSinterRatePerS = 0.45f;
	float rainWashRatePerS = 0.f;
	float snowFillMmPerS = 0.f;
	float ambientTempK = 285.15f;
	uint32_t relaxSubsteps = 3u;
	bool useActiveTiles = true;

	[[nodiscard]] static engine::core::ConfigResult<DeformationFieldConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DeformationFieldConfig out{};
		out.pitchCm = r.requireFloat( "pitch_cm", 1.f, 200.f );
		out.dtS = r.requireFloat( "dt_s", 1.e-4f, 0.5f );
		out.elasticRelaxTauS = r.requireFloat( "elastic_relax_tau_s", 0.02f, 30.f );
		out.poreDiffusivityM2S = r.requireFloat( "pore_diffusivity_m2_s", 0.f, 10.f );
		out.verticalDrainRatePerS = r.requireFloat( "vertical_drain_rate_per_s", 0.f, 100.f );
		out.storageMmPerKPa = r.requireFloat( "storage_mm_per_kpa", 0.f, 10.f );
		out.snowSinterRatePerS = r.requireFloat( "snow_sinter_rate_per_s", 0.f, 50.f );
		out.rainWashRatePerS = r.requireFloat( "rain_wash_rate_per_s", 0.f, 50.f );
		out.snowFillMmPerS = r.requireFloat( "snow_fill_mm_per_s", 0.f, 50.f );
		out.ambientTempK = r.requireFloat( "ambient_temp_k", 150.f, 400.f );
		out.relaxSubsteps = r.requireUint( "relax_substeps", 1u, MaxRelaxSubsteps );
		out.useActiveTiles = r.requireBool( "use_active_tiles" );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<DeformationFieldConfig>( std::move( status ).error() );
		return engine::core::configOk<DeformationFieldConfig>( out );
	}

	void applyToParams( DeformationParams& p ) const noexcept {
		p.gridSize = GridSize;
		p.pitchCm = pitchCm;
		p.dt = dtS;
		p.elasticRelaxTauS = elasticRelaxTauS;
		p.poreDiffusivityM2S = poreDiffusivityM2S;
		p.verticalDrainRatePerS = verticalDrainRatePerS;
		p.storageMmPerKPa = storageMmPerKPa;
		p.snowSinterRatePerS = snowSinterRatePerS;
		p.rainWashRatePerS = rainWashRatePerS;
		p.snowFillMmPerS = snowFillMmPerS;
		p.ambientTempK = ambientTempK;
		prepareDeformationParams( p, relaxSubsteps, useActiveTiles );
	}
};

inline FootstepContactEvent
makeFootstepFromMaterial( Vec2 worldCm, float worldZCm, Vec2 forwardDir, float halfLengthCm, float halfWidthCm,
						  float normalForceN, Vec2 shearForceN, float liftVelMps, float durationS,
						  SubstrateKind substrate, float saturation01, float layerThicknessMm,
						  const engine::materials::MechanicalTrait& mech,
						  const engine::materials::PorousTrait& porous,
						  engine::materials::MaterialId matId = engine::materials::InvalidMaterialId ) {
	return { Vec4{ worldCm.x, worldCm.y, worldZCm, durationS },
			 Vec4{ forwardDir.x, forwardDir.y, halfLengthCm, halfWidthCm },
			 Vec4{ normalForceN, shearForceN.x, shearForceN.y, liftVelMps },
			 uint32_t( substrate ),
			 matId,
			 saturation01,
			 layerThicknessMm,
			 mech.youngsModulusPa,
			 mech.yieldStressPa,
			 porous.connectedPorosity,
			 porous.hydraulicConductivityMps };
}
#endif

} // namespace engine::physics::deformation
