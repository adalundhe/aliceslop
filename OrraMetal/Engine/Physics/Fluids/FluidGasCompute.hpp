#pragma once
// Unified GPU Metal Compute Multiphase Fluid, 3D Eulerian Navier-Stokes Air/Gas,
// Lagrangian Particles (130,560+ SoA) & Graph-Colored XPBD Cloth/Hair Engine.
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include "Engine/Core/Config.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine::physics::fluids {

#ifdef __METAL_VERSION__
using Vec2 = metal::float2;
using Vec3 = metal::float3;
using Vec4 = metal::float4;
constant uint32_t SweTileSize = 8u;
constant uint32_t AirGridX = 64u;
constant uint32_t AirGridY = 64u;
constant uint32_t AirGridZ = 16u;
constant uint32_t MaxParticles = 131072u;
constant uint32_t MaxSpatialReaches = 32u;
#else
using Vec2 = simd_float2;
using Vec3 = simd_float3;
using Vec4 = simd_float4;
inline constexpr uint32_t SweTileSize = 8u;
inline constexpr uint32_t AirGridX = 64u;
inline constexpr uint32_t AirGridY = 64u;
inline constexpr uint32_t AirGridZ = 16u;
inline constexpr uint32_t MaxParticles = 131072u;
inline constexpr uint32_t MaxSpatialReaches = 32u;
#endif

// ---------------------------------------------------------------------------
// A. Tiled SoA Shallow-Water + Pavement Film Solver & Spatial Reach Grid
// ---------------------------------------------------------------------------
// Both the staggered street solver and the collocated GPU solver use
// discharge per metre of edge (m²/s). The drag is isotropic. The normal
// component at a face may be scalar, but total uses the full velocity.
inline float filmCubeRoot( float h ) {
#ifdef __METAL_VERSION__
	return metal::pow( h, 1.f / 3.f );
#else
	return std::cbrt( h );
#endif
}
inline float filmSquareRoot( float a ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( a );
#else
	return std::sqrt( a );
#endif
}
template <class Q> inline Q sweResist( Q q, float total, float h, float gravityN2, float dt, float visc ) {
	if ( !( h > 0.f && total > 0.f ) )
		return Q( 0.f );
	const float h2 = h * h;
	const float viscous = h2 / ( h2 + 3.f * visc * dt );
	if ( gravityN2 <= 0.f )
		return q * viscous;
	if ( visc > 0.f ) {
		const float x = gravityN2 * ( total * viscous ) / ( 3.f * visc );
		if ( x * x * x <= h )
			return q * viscous;
	}
	const float h73 = h2 * filmCubeRoot( h );
	return 2.f * q / ( 1.f + filmSquareRoot( 1.f + 4.f * dt * gravityN2 * total / h73 ) );
}
// A cut porous face may have a different hydraulic depth (from the
// third section moment) and mean aperture. Here the two measured
// resistance terms are additive, including when the opening is narrow.
#ifndef __METAL_VERSION__
inline double filmSquareRoot( double x ) {
	return std::sqrt( x );
}
inline double filmCubeRoot( double x ) {
	return std::cbrt( x );
}
#endif
template <class T> inline T sectionResist( T q, T total, T areaM, T h, T gravityN2, T dt, T visc ) {
	if ( !( h > T( 0 ) && areaM > T( 0 ) ) )
		return T( 0 );
	const T linear = T( 1 ) + T( 3 ) * visc * dt / ( h * h );
	if ( !gravityN2 || !q )
		return q / linear;
	const T an = dt * gravityN2 / ( areaM * h * filmCubeRoot( h ) );
	return T( 2 ) * q / ( linear + filmSquareRoot( linear * linear + T( 4 ) * an * total ) );
}

struct SweParams {
	uint32_t width;
	uint32_t height;
	uint32_t tilesX;
	uint32_t tilesY;
	float dxM;
	float dtS;
	float gravityMps2; // Positive gravitational acceleration magnitude |g| (m/s^2, e.g. +9.80665)
	float rainRateMps;
	float windShearX;
	float windShearY;
	float viscosityM2S;
	float vorticityEps;
	float wakeDepthTolM;
	float wakeSpeedTolMps;
	float foamDecayPerS;
	float splashEmitThreshold;
	float originWorldCmX;
	float originWorldCmY;
	uint32_t useSparseIndirection;
	uint32_t maxSplashEvents;
};
static_assert( sizeof( SweParams ) == 80, "SweParams ABI" );

// First 12 bytes match MTLDispatchThreadgroupsIndirectArguments exactly.
struct SweActiveIndirect {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t activeTileCount;
};
static_assert( sizeof( SweActiveIndirect ) == 16, "SweActiveIndirect ABI" );

struct FoamSplashEvent {
	Vec4 posWorldCmAndRadius; // xyz = world cm, w = droplet radius cm
	Vec4 velMpsAndIntensity;  // xyz = launch velocity m/s, w = foam/aeration intensity
};
static_assert( sizeof( FoamSplashEvent ) == 32, "FoamSplashEvent ABI" );

// GPU-side spatial acceleration grid indexing active fluid reaches in O(1) per fragment.
struct FluidReachBounds {
	Vec4 minMaxXyCm;	   // x=minX, y=minY, z=maxX, w=maxY
	Vec4 surfaceZAndFlags; // x=minSurfaceZCm, y=maxSurfaceZCm, z=reachId, w=active (>0)
};
static_assert( sizeof( FluidReachBounds ) == 32, "FluidReachBounds ABI" );

struct FluidSpatialCell {
	uint32_t reachMask;	 // Bitmask of up to 32 overlapping fluid reaches in this cell
	uint16_t firstReach; // Lowest active reach index (0xFFFF if empty)
	uint16_t reachCount; // Number of overlapping reaches in this cell
	float minSurfaceZCm;
	float maxSurfaceZCm;
};
static_assert( sizeof( FluidSpatialCell ) == 16, "FluidSpatialCell ABI" );

struct FluidSpatialGridParams {
	float originXCm;
	float originYCm;
	float invCellSizeCm;
	float pad0;
	uint32_t gridW;
	uint32_t gridH;
	uint32_t reachCount;
	uint32_t pad1;
};
static_assert( sizeof( FluidSpatialGridParams ) == 32, "FluidSpatialGridParams ABI" );

inline FluidSpatialCell fluidSpatialLookup(
#ifdef __METAL_VERSION__
	const device FluidSpatialCell* cells,
#else
	const FluidSpatialCell* cells,
#endif
	FluidSpatialGridParams p, Vec2 worldCm ) {
	const float gx = ( worldCm.x - p.originXCm ) * p.invCellSizeCm;
	const float gy = ( worldCm.y - p.originYCm ) * p.invCellSizeCm;
	if ( !( gx >= 0.f && gy >= 0.f && gx < float( p.gridW ) && gy < float( p.gridH ) ) )
		return { 0u, 0xFFFFu, 0u, 0.f, 0.f };
	const uint32_t ix = uint32_t( gx );
	const uint32_t iy = uint32_t( gy );
	if ( ix >= p.gridW || iy >= p.gridH )
		return { 0u, 0xFFFFu, 0u, 0.f, 0.f };
	return cells[iy * p.gridW + ix];
}

// ---------------------------------------------------------------------------
// B. 3D Coarse Eulerian Navier-Stokes Air / Gas / Steam / Smoke Solver (64x64x16)
// ---------------------------------------------------------------------------
struct AirParams {
	uint32_t dimX;
	uint32_t dimY;
	uint32_t dimZ;
	uint32_t parity; // 0 = red SOR, 1 = black SOR, 2 = pure Jacobi
	float dxM;
	float dtS;
	float buoyancyBeta;
	float smokeWeight;
	float vorticityEps;
	float baroclinicScale;
	float sorOmega;
	float velocityDamping; // Continuous exponential decay rate (s^-1): exp(-dt * velocityDamping)
	float scalarDamping;   // Continuous exponential decay rate (s^-1): exp(-dt * scalarDamping)
	float ambientWindX;
	float ambientWindY;
	float ambientWindZ;
	float originWorldCmX;
	float originWorldCmY;
	float originWorldCmZ;
	uint32_t wakeBodyCount;
};
static_assert( sizeof( AirParams ) == 80, "AirParams ABI" );

struct AirSource {
	Vec4 posAndRadiusM;	  // xyz = grid-local meters, w = injection radius m
	Vec4 velAndTempK;	  // xyz = exhaust velocity m/s, w = temperature excess dT (K)
	Vec4 densityAndFlags; // x = vapor/smoke rate, y = soot rate, z = active (>0), w = pad
};
static_assert( sizeof( AirSource ) == 48, "AirSource ABI" );

struct WakeBody {
	Vec4 posAndRadiusM; // xyz = grid-local meters, w = collision/wake radius m
	Vec4 velAndDrag;	// xyz = body velocity m/s, w = coupling drag coefficient (0..1)
	Vec4 extentAndMass; // xyz = half extents m (0 for sphere), w = body mass kg
};
static_assert( sizeof( WakeBody ) == 48, "WakeBody ABI" );

struct WakeForceFeedback {
	int32_t forceMilliNX;
	int32_t forceMilliNY;
	int32_t forceMilliNZ;
	int32_t sampleCount;
};
static_assert( sizeof( WakeForceFeedback ) == 16, "WakeForceFeedback ABI" );

struct AirMgParams {
	uint32_t dimX;
	uint32_t dimY;
	uint32_t dimZ;
	uint32_t mode; // Restrict: 0=zero-p, 1=residual | ProlongSmooth: 0=zero, 1=prolong, 2=addProlong
	uint32_t sweeps;
	uint32_t coarseDimX;
	uint32_t coarseDimY;
	uint32_t coarseDimZ;
	float omega;
	float pad0;
	float pad1;
	float pad2;
};
static_assert( sizeof( AirMgParams ) == 48, "AirMgParams ABI" );

// ---------------------------------------------------------------------------
// C. GPU Compute Lagrangian Particles (130,560+ SoA) & Graph-Colored XPBD Cloth/Hair
// ---------------------------------------------------------------------------
struct ParticleParams {
	uint32_t count;
	uint32_t maxCount;
	float dtS;
	float gravityMps2; // Signed Z gravity acceleration (m/s^2, e.g. -9.80665 in Z-up)
	float dragCoeff;
	float restitution;
	float floorZCm;
	float airOriginXCm;
	float airOriginYCm;
	float airOriginZCm;
	float airInvExtentXYCm;
	float airInvExtentZCm;
	float sweOriginXCm;
	float sweOriginYCm;
	float sweInvExtentCm;
	uint32_t vertexCountPerParticle;
};
static_assert( sizeof( ParticleParams ) == 64, "ParticleParams ABI" );

// Matches MTLDrawPrimitivesIndirectArguments layout exactly.
struct DrawPrimitivesIndirectArgs {
	uint32_t vertexCount;
	uint32_t instanceCount;
	uint32_t vertexStart;
	uint32_t baseInstance;
};
static_assert( sizeof( DrawPrimitivesIndirectArgs ) == 16, "DrawPrimitivesIndirectArgs ABI" );

struct XpbdParams {
	uint32_t nodeCount;
	uint32_t batchOffset;
	uint32_t batchCount;
	uint32_t colliderCount;
	float dtS;
	float gravityMps2; // Signed Z gravity acceleration (m/s^2, e.g. -9.80665 in Z-up)
	float airDragCoeff;
	float damping;
	float floorZM;
	float airOriginXM;
	float airOriginYM;
	float airOriginZM;
	float airInvExtentXYM;
	float airInvExtentZM;
	float sweOriginXM;
	float sweOriginYM;
};
static_assert( sizeof( XpbdParams ) == 64, "XpbdParams ABI" );

struct XpbdConstraint {
	uint32_t i0;
	uint32_t i1;
	float restLengthM;
	float compliance; // alpha = 1 / stiffness (0 = infinitely stiff distance, >0 = compliant/bending)
};
static_assert( sizeof( XpbdConstraint ) == 16, "XpbdConstraint ABI" );

struct XpbdColliderSphere {
	Vec4 centerRadiusM; // xyz = center in meters, w = radius in meters
};
static_assert( sizeof( XpbdColliderSphere ) == 16, "XpbdColliderSphere ABI" );

struct XpbdGarmentParams {
	XpbdParams base;
	float sweInvExtentXYM;
	float invDt;
	float invDt2;
	uint32_t colorCount;
	uint32_t iterations;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
	uint32_t batchOffsets[8];
	uint32_t batchCounts[8];
};
static_assert( sizeof( XpbdGarmentParams ) == 160, "XpbdGarmentParams ABI" );

#ifndef __METAL_VERSION__
struct FluidGasComputeConfig {
	float sweDxM = 0.25f;
	float sweDtS = 1.f / 60.f;
	float sweViscosityM2S = 1.e-6f;
	float sweVorticityEps = 0.15f;
	float sweWakeDepthTolM = 0.0005f;
	float sweWakeSpeedTolMps = 0.01f;
	float sweFoamDecayPerS = 0.45f;
	float sweSplashEmitThreshold = 1.2f;
	float airDxM = 0.5f;
	float airDtS = 1.f / 30.f;
	float airBuoyancyBeta = 0.035f;
	float airSmokeWeight = 0.02f;
	float airVorticityEps = 0.25f;
	float airBaroclinicScale = 0.12f;
	float airSorOmega = 1.65f;
	float airVelocityDamping = 0.05f; // Continuous exponential decay rate (s^-1): exp(-dt * rate)
	float airScalarDamping = 0.03f;	  // Continuous exponential decay rate (s^-1): exp(-dt * rate)
	float particleDragCoeff = 0.45f;
	float particleRestitution = 0.25f;
	float xpbdAirDragCoeff = 0.35f;
	float xpbdDamping = 0.985f;

	[[nodiscard]] static engine::core::ConfigResult<FluidGasComputeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		FluidGasComputeConfig out{};
		out.sweDxM = r.requireFloat( "swe_dx_m", 0.01f, 50.f );
		out.sweDtS = r.requireFloat( "swe_dt_s", 1.e-4f, 0.25f );
		out.sweViscosityM2S = r.requireFloat( "swe_viscosity_m2_s", 0.f, 1.f );
		out.sweVorticityEps = r.requireFloat( "swe_vorticity_eps", 0.f, 10.f );
		out.sweWakeDepthTolM = r.requireFloat( "swe_wake_depth_tol_m", 0.f, 1.f );
		out.sweWakeSpeedTolMps = r.requireFloat( "swe_wake_speed_tol_mps", 0.f, 10.f );
		out.sweFoamDecayPerS = r.requireFloat( "swe_foam_decay_per_s", 0.f, 50.f );
		out.sweSplashEmitThreshold = r.requireFloat( "swe_splash_emit_threshold", 0.f, 100.f );
		out.airDxM = r.requireFloat( "air_dx_m", 0.02f, 50.f );
		out.airDtS = r.requireFloat( "air_dt_s", 1.e-4f, 0.25f );
		out.airBuoyancyBeta = r.requireFloat( "air_buoyancy_beta", 0.f, 10.f );
		out.airSmokeWeight = r.requireFloat( "air_smoke_weight", 0.f, 10.f );
		out.airVorticityEps = r.requireFloat( "air_vorticity_eps", 0.f, 10.f );
		out.airBaroclinicScale = r.requireFloat( "air_baroclinic_scale", 0.f, 10.f );
		out.airSorOmega = r.requireFloat( "air_sor_omega", 0.5f, 1.99f );
		out.airVelocityDamping = r.requireFloat( "air_velocity_damping", 0.f, 20.f );
		out.airScalarDamping = r.requireFloat( "air_scalar_damping", 0.f, 20.f );
		out.particleDragCoeff = r.requireFloat( "particle_drag_coeff", 0.f, 20.f );
		out.particleRestitution = r.requireFloat( "particle_restitution", 0.f, 1.f );
		out.xpbdAirDragCoeff = r.requireFloat( "xpbd_air_drag_coeff", 0.f, 20.f );
		out.xpbdDamping = r.requireFloat( "xpbd_damping", 0.f, 1.f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<FluidGasComputeConfig>( std::move( status ).error() );
		return engine::core::configOk<FluidGasComputeConfig>( out );
	}

	constexpr void applyTo( SweParams& out ) const noexcept {
		out.dxM = sweDxM;
		out.dtS = sweDtS;
		out.viscosityM2S = sweViscosityM2S;
		out.vorticityEps = sweVorticityEps;
		out.wakeDepthTolM = sweWakeDepthTolM;
		out.wakeSpeedTolMps = sweWakeSpeedTolMps;
		out.foamDecayPerS = sweFoamDecayPerS;
		out.splashEmitThreshold = sweSplashEmitThreshold;
	}

	[[nodiscard]] constexpr SweParams makeSweParams( uint32_t width, uint32_t height,
													 float gravityMps2 = 9.80665f ) const noexcept {
		SweParams p{};
		p.width = width;
		p.height = height;
		p.tilesX = ( width + SweTileSize - 1u ) / SweTileSize;
		p.tilesY = ( height + SweTileSize - 1u ) / SweTileSize;
		p.gravityMps2 = gravityMps2;
		applyTo( p );
		return p;
	}

	constexpr void applyTo( AirParams& out ) const noexcept {
		out.dxM = airDxM;
		out.dtS = airDtS;
		out.buoyancyBeta = airBuoyancyBeta;
		out.smokeWeight = airSmokeWeight;
		out.vorticityEps = airVorticityEps;
		out.baroclinicScale = airBaroclinicScale;
		out.sorOmega = airSorOmega;
		out.velocityDamping = airVelocityDamping;
		out.scalarDamping = airScalarDamping;
	}

	[[nodiscard]] constexpr AirParams makeAirParams( uint32_t dimX = AirGridX, uint32_t dimY = AirGridY,
													 uint32_t dimZ = AirGridZ ) const noexcept {
		AirParams p{};
		p.dimX = dimX;
		p.dimY = dimY;
		p.dimZ = dimZ;
		applyTo( p );
		return p;
	}

	constexpr void applyTo( ParticleParams& out ) const noexcept {
		out.dragCoeff = particleDragCoeff;
		out.restitution = particleRestitution;
	}

	[[nodiscard]] constexpr ParticleParams makeParticleParams( uint32_t count, uint32_t maxCount = MaxParticles,
															   float dtS = 1.f / 60.f,
															   float gravityMps2 = -9.80665f ) const noexcept {
		ParticleParams p{};
		p.count = count;
		p.maxCount = maxCount;
		p.dtS = dtS;
		p.gravityMps2 = gravityMps2;
		applyTo( p );
		return p;
	}

	constexpr void applyTo( XpbdParams& out ) const noexcept {
		out.airDragCoeff = xpbdAirDragCoeff;
		out.damping = xpbdDamping;
	}

	[[nodiscard]] constexpr XpbdParams makeXpbdParams( uint32_t nodeCount, float dtS = 1.f / 60.f,
													   float gravityMps2 = -9.80665f ) const noexcept {
		XpbdParams p{};
		p.nodeCount = nodeCount;
		p.dtS = dtS;
		p.gravityMps2 = gravityMps2;
		applyTo( p );
		return p;
	}
};
#endif

} // namespace engine::physics::fluids
