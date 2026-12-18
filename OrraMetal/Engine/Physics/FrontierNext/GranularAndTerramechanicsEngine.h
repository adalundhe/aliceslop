#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_GRANULAR_AND_TERRAMECHANICS_ENGINE_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_GRANULAR_AND_TERRAMECHANICS_ENGINE_H_INCLUDED

// ============================================================================
// OrraMetal Frontier Physics — Granular Continuum & Terramechanics Engine
// Shared C++20 / Metal 3.1 POD ABI & Single-Source-of-Truth Analytical Kernels
//
// Physics Foundations:
//   1. Exact 8-Neighbor Conservative Mohr-Coulomb / Drucker-Prager Granular
//      Avalanche Solver enforcing material-specific angle of repose
//      (dry sand 34 deg, wet sand 45 deg, gravel 38 deg, powdery snow 32 deg,
//      coins/rubble 30 deg), cohesive overhang, compaction hardening & jamming.
//   2. Bekker-Wong Terramechanics Model:
//        - Pressure-sinkage: z = (p / (k_c / b + k_phi))^(1 / n)
//        - Slip-sinkage:     z_tot = z * (1 + k_s * |i|)
//        - Compaction rolling resistance: R_c = b * k_eq * z_tot^(n+1) / (n+1)
//        - Passive Rankine bulldozing resistance: R_b
//        - Janosi-Hanamoto shear stress: tau(j) = (c + sigma * tan(phi)) * (1 - exp(-j / K))
//        - Exact closed-form contact-patch traction integration for both
//          vehicle tires and bipedal boots.
//   3. Volume-Conserving Persistent Rut Carving, Lateral Berm Uplift,
//      Bulldozer Pile-Up, Excavation & 3D Ballistic Ejecta Particles.
//
// Coordinate frame (right-handed Z-up SI: meters, kg, s, N, Pa, rad):
//   World: +Z up, gravity = (0, 0, -g).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_GRN_CONST static constant constexpr
#define ORRA_GRN_INIT( ... )
#define ORRA_GRN_INLINE inline
#define ORRA_GRN_THREAD thread
#define ORRA_GRN_DEV_PTR const device
#define ORRA_GRN_MUT_DEV_PTR device
#define ORRA_GRN_NOEXCEPT
#define ORRA_GRN_NODISCARD
#define ORRA_GRN_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_GRN_CONST inline constexpr
#define ORRA_GRN_INIT( ... ) = __VA_ARGS__
#define ORRA_GRN_INLINE inline
#define ORRA_GRN_THREAD
#define ORRA_GRN_DEV_PTR const
#define ORRA_GRN_MUT_DEV_PTR
#define ORRA_GRN_NOEXCEPT noexcept
#define ORRA_GRN_NODISCARD [[nodiscard]]
#ifdef __clang__
#define ORRA_GRN_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_GRN_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

// ============================================================================
// Immutable Mathematical & SI Constants (CODATA / Wong Terramechanics)
// ============================================================================
ORRA_GRN_CONST float kGranularPi = 3.14159265358979323846f;
ORRA_GRN_CONST float kGranularDegToRad = 0.01745329251994329577f;
ORRA_GRN_CONST float kGranularRadToDeg = 57.2957795130823208768f;
ORRA_GRN_CONST float kGranularSqrt2 = 1.41421356237309504880f;
ORRA_GRN_CONST float kGranularInvSqrt2 = 0.70710678118654752440f;
ORRA_GRN_CONST float kGranularStdGravityMps2 = 9.80665f;

// Granular & soil material presets.
enum GranularMaterialKind : uint32_t {
	kGranularDrySand = 0u,       // 34 deg repose, loose cohesionless sand
	kGranularWetSand = 1u,       // 45 deg repose, capillary cohesion
	kGranularGravel = 2u,        // 38 deg repose, angular crushed stone
	kGranularPowderySnow = 3u,   // 32 deg repose, compressible powder
	kGranularCoinsRubble = 4u,   // 30 deg repose, rigid granular debris/coins
	kGranularSoftMud = 5u,       // 14 deg repose, very soft cohesive mud
	kGranularFirmClay = 6u,      // 28 deg repose, stiff cohesive clay hardpan
	kGranularMaterialCount = 7u,
};

enum GranularCellFlags : uint32_t {
	kGranularCellFlagNone = 0u,
	kGranularCellFlagAvalanching = 1u << 0u,
	kGranularCellFlagJammed = 1u << 1u,
	kGranularCellFlagRutted = 1u << 2u,
	kGranularCellFlagBulldozed = 1u << 3u,
	kGranularCellFlagExcavated = 1u << 4u,
};

enum GranularStampKind : uint32_t {
	kGranularStampWheelRut = 0u,
	kGranularStampBootFootprint = 1u,
	kGranularStampBulldozerBlade = 2u,
	kGranularStampExcavate = 3u,
	kGranularStampDeposit = 4u,
};

enum GranularUniformFlags : uint32_t {
	kGranularFlagNone = 0u,
	kGranularFlagEnabled = 1u << 0u,
	kGranularFlagEnableJamming = 1u << 1u,
	kGranularFlagEnableCohesion = 1u << 2u,
	kGranularFlagEnableCompactionHardening = 1u << 3u,
};

// ============================================================================
// Portable Packed Vector Primitives (Zero Hidden Padding in C++20 & Metal 3.1)
// ============================================================================
struct GranularVec2 {
	float x ORRA_GRN_INIT( 0.0f );
	float y ORRA_GRN_INIT( 0.0f );
};
static_assert( sizeof( GranularVec2 ) == 8u, "GranularVec2 ABI must be 8 bytes" );

struct GranularVec3 {
	float x ORRA_GRN_INIT( 0.0f );
	float y ORRA_GRN_INIT( 0.0f );
	float z ORRA_GRN_INIT( 0.0f );
};
static_assert( sizeof( GranularVec3 ) == 12u, "GranularVec3 ABI must be 12 bytes" );

// ============================================================================
// Exact Shared C++20 / Metal 3.1 GPU POD Structs
// ============================================================================

// Material constitutive properties for Mohr-Coulomb, Drucker-Prager & Bekker-Wong (48 B exact).
struct alignas( 16 ) GranularMaterialProps {
	float reposeAngleRad ORRA_GRN_INIT( 34.0f * kGranularDegToRad ); // [ 0.. 3] friction / repose angle phi (rad)
	float cohesionPa ORRA_GRN_INIT( 0.0f );                          // [ 4.. 7] base cohesion c (Pa)
	float bulkDensityKgM3 ORRA_GRN_INIT( 1600.0f );                  // [ 8..11] bulk granular density rho (kg/m^3)
	float bekkerKc ORRA_GRN_INIT( 990.0f );                          // [12..15] Bekker cohesive sinkage modulus
	float bekkerKphi ORRA_GRN_INIT( 1528000.0f );                    // [16..19] Bekker frictional sinkage modulus
	float bekkerExponentN ORRA_GRN_INIT( 1.10f );                    // [20..23] Bekker sinkage exponent n
	float shearDeformationKm ORRA_GRN_INIT( 0.025f );                // [24..27] Janosi-Hanamoto shear modulus K (m)
	float slipSinkageCoeff ORRA_GRN_INIT( 0.35f );                   // [28..31] slip-sinkage multiplier k_s
	float jammingThreshold01 ORRA_GRN_INIT( 0.88f );                 // [32..35] compaction jamming threshold [0..1]
	float moistureCohesionGainPa ORRA_GRN_INIT( 1400.0f );           // [36..39] extra capillary cohesion at moisture=1
	float moistureReposeGainRad ORRA_GRN_INIT( 11.0f * kGranularDegToRad ); // [40..43] extra repose angle at moisture=1
	float maxSinkageM ORRA_GRN_INIT( 0.65f );                        // [44..47] physical sinkage bound (m)
};
static_assert( sizeof( GranularMaterialProps ) == 48u, "GranularMaterialProps ABI must be 48 bytes" );
static_assert( alignof( GranularMaterialProps ) == 16u, "GranularMaterialProps must be 16-byte aligned" );

// 2.5D Granular heightfield & terramechanics cell (32 B exact).
struct alignas( 16 ) GranularCellGpu {
	float bedrockHeightM ORRA_GRN_INIT( 0.0f );           // [ 0.. 3] rigid substrate elevation z_b (m)
	float granularDepthM ORRA_GRN_INIT( 0.0f );           // [ 4.. 7] loose granular column thickness h_g (m)
	float compaction01 ORRA_GRN_INIT( 0.0f );             // [ 8..11] normalized compaction density [0..1]
	float moisture01 ORRA_GRN_INIT( 0.0f );               // [12..15] moisture content [0..1]
	float rutDepthM ORRA_GRN_INIT( 0.0f );                // [16..19] cumulative carved rut depth (m)
	float flowSpeedMps ORRA_GRN_INIT( 0.0f );             // [20..23] instantaneous avalanche speed proxy (m/s)
	uint32_t materialKind ORRA_GRN_INIT( kGranularDrySand ); // [24..27] GranularMaterialKind
	uint32_t flags ORRA_GRN_INIT( kGranularCellFlagNone );   // [28..31] GranularCellFlags
};
static_assert( sizeof( GranularCellGpu ) == 32u, "GranularCellGpu ABI must be 32 bytes" );
static_assert( alignof( GranularCellGpu ) == 16u, "GranularCellGpu must be 16-byte aligned" );

// Conservative 8-neighbor outflow flux record (32 B exact).
// Direction table: 0:(+1,0), 1:(-1,0), 2:(0,+1), 3:(0,-1), 4:(+1,+1), 5:(-1,-1), 6:(+1,-1), 7:(-1,+1).
// Opposite direction of k is always (k ^ 1u).
struct alignas( 16 ) GranularFlux8Gpu {
	float outFlux[8];
};
static_assert( sizeof( GranularFlux8Gpu ) == 32u, "GranularFlux8Gpu ABI must be 32 bytes" );
static_assert( alignof( GranularFlux8Gpu ) == 16u, "GranularFlux8Gpu must be 16-byte aligned" );

// Interactive wheel rut, boot print, bulldozer blade, excavation or deposit stamp (64 B exact).
struct alignas( 16 ) GranularToolStampGpu {
	GranularVec2 centerXY ORRA_GRN_INIT( { 0.0f, 0.0f } ); // [ 0.. 7] world XY center (m)
	GranularVec2 dirXY ORRA_GRN_INIT( { 1.0f, 0.0f } );    // [ 8..15] unit forward direction XY
	float halfWidthM ORRA_GRN_INIT( 0.15f );               // [16..19] lateral half-width b/2 (m)
	float halfLengthM ORRA_GRN_INIT( 0.18f );              // [20..23] longitudinal half-length L/2 (m)
	float sinkageOrDepthM ORRA_GRN_INIT( 0.05f );          // [24..27] Bekker sinkage z or carve/deposit depth (m)
	float bermSpreadScale ORRA_GRN_INIT( 1.9f );           // [28..31] outer berm radius multiplier (> 1.0)
	float compactionAdd01 ORRA_GRN_INIT( 0.25f );          // [32..35] rut floor compaction increment [0..1]
	float bulldozeThrowM ORRA_GRN_INIT( 0.35f );           // [36..39] forward berm offset for bulldozer (m)
	float bermVolumeScale ORRA_GRN_INIT( 1.0f );           // [40..43] exact carved-to-berm volume balance scale
	float slipRatio ORRA_GRN_INIT( 0.0f );                 // [44..47] longitudinal slip ratio [-1..1]
	uint32_t stampKind ORRA_GRN_INIT( kGranularStampWheelRut ); // [48..51] GranularStampKind
	uint32_t materialKind ORRA_GRN_INIT( kGranularDrySand );    // [52..55] materialKind for deposits
	uint32_t active ORRA_GRN_INIT( 1u );                        // [56..59] 1 = active, 0 = skipped
	uint32_t pad0 ORRA_GRN_INIT( 0u );                          // [60..63] explicit 16-byte padding
};
static_assert( sizeof( GranularToolStampGpu ) == 64u, "GranularToolStampGpu ABI must be 64 bytes" );
static_assert( alignof( GranularToolStampGpu ) == 16u, "GranularToolStampGpu must be 16-byte aligned" );

// Simulation compute uniforms shared across CPU & Metal 3.1 kernels (80 B exact).
struct alignas( 16 ) GranularSimUniforms {
	GranularVec2 originXY ORRA_GRN_INIT( { 0.0f, 0.0f } ); // [ 0.. 7] grid world origin XY (m)
	float cellSizeM ORRA_GRN_INIT( 0.25f );                // [ 8..11] cell spacing dx = dy (m)
	float dtSec ORRA_GRN_INIT( 1.0f / 60.0f );             // [12..15] substep duration (s)
	uint32_t dimX ORRA_GRN_INIT( 64u );                    // [16..19] grid width X
	uint32_t dimY ORRA_GRN_INIT( 64u );                    // [20..23] grid height Y
	uint32_t stampCount ORRA_GRN_INIT( 0u );               // [24..27] active tool stamp count
	uint32_t flags ORRA_GRN_INIT( kGranularFlagEnabled | kGranularFlagEnableJamming |
								  kGranularFlagEnableCohesion | kGranularFlagEnableCompactionHardening );
	float gravityMps2 ORRA_GRN_INIT( kGranularStdGravityMps2 ); // [32..35] gravity g (m/s^2)
	float avalancheRelaxation ORRA_GRN_INIT( 0.50f );           // [36..39] monotonic stability factor <= 0.55
	float compactionHardeningGain ORRA_GRN_INIT( 0.28f );       // [40..43] extra friction tangent at compaction=1
	float jammingMarginRad ORRA_GRN_INIT( 0.035f );             // [44..47] static-vs-dynamic jamming hysteresis (rad)
	float minFlowDepthM ORRA_GRN_INIT( 1.0e-5f );               // [48..51] minimum active depth threshold (m)
	float bermConservationGain ORRA_GRN_INIT( 1.0f );           // [52..55] fraction of carved volume displaced to berm
	float moistureSofteningMax ORRA_GRN_INIT( 0.65f );          // [56..59] max Bekker softening for wet soils
	float maxAvalancheSpeedMps ORRA_GRN_INIT( 12.0f );          // [60..63] diagnostic avalanche velocity cap (m/s)
	uint32_t stepIndex ORRA_GRN_INIT( 0u );                     // [64..67] monotonic step index
	float simTimeSec ORRA_GRN_INIT( 0.0f );                     // [68..71] elapsed simulation time (s)
	float pad0 ORRA_GRN_INIT( 0.0f );                           // [72..75] explicit padding
	float pad1 ORRA_GRN_INIT( 0.0f );                           // [76..79] explicit padding
};
static_assert( sizeof( GranularSimUniforms ) == 80u, "GranularSimUniforms ABI must be 80 bytes" );
static_assert( alignof( GranularSimUniforms ) == 16u, "GranularSimUniforms must be 16-byte aligned" );

// 3D Ballistic granular ejecta particle (48 B exact).
struct alignas( 16 ) GranularParticleGpu {
	GranularVec3 posM ORRA_GRN_INIT( { 0.0f, 0.0f, 0.0f } ); // [ 0..11] world position (m)
	float volumeM3 ORRA_GRN_INIT( 0.0f );                    // [12..15] granular bulk volume (m^3)
	GranularVec3 velMps ORRA_GRN_INIT( { 0.0f, 0.0f, 0.0f } ); // [16..27] velocity (m/s)
	float ageSec ORRA_GRN_INIT( 0.0f );                        // [28..31] age (s)
	float maxLifetimeSec ORRA_GRN_INIT( 0.0f );                // [32..35] lifetime (<= 0 inactive)
	uint32_t materialKind ORRA_GRN_INIT( kGranularDrySand );   // [36..39] GranularMaterialKind
	uint32_t active ORRA_GRN_INIT( 0u );                       // [40..43] 1 = airborne, 0 = inactive
	uint32_t pad0 ORRA_GRN_INIT( 0u );                         // [44..47] padding
};
static_assert( sizeof( GranularParticleGpu ) == 48u, "GranularParticleGpu ABI must be 48 bytes" );
static_assert( alignof( GranularParticleGpu ) == 16u, "GranularParticleGpu must be 16-byte aligned" );

// Bekker-Wong + Janosi-Hanamoto terramechanics evaluation result (48 B exact).
struct alignas( 16 ) TerramechanicsContactResult {
	float staticSinkageM ORRA_GRN_INIT( 0.0f );           // [ 0.. 3] static Bekker sinkage z (m)
	float totalSinkageM ORRA_GRN_INIT( 0.0f );            // [ 4.. 7] slip-augmented sinkage z_tot (m)
	float contactPressurePa ORRA_GRN_INIT( 0.0f );        // [ 8..11] mean normal pressure p (Pa)
	float effectiveStiffnessKeq ORRA_GRN_INIT( 0.0f );    // [12..15] effective k_c/b + k_phi
	float compactionResistanceN ORRA_GRN_INIT( 0.0f );    // [16..19] Bekker compaction resistance R_c (N)
	float bulldozingResistanceN ORRA_GRN_INIT( 0.0f );    // [20..23] Rankine passive bulldozing resistance R_b (N)
	float totalRollingResistanceN ORRA_GRN_INIT( 0.0f );  // [24..27] R_c + R_b (N)
	float peakShearStressPa ORRA_GRN_INIT( 0.0f );        // [28..31] Janosi-Hanamoto shear stress at trailing edge (Pa)
	float tractiveForceN ORRA_GRN_INIT( 0.0f );           // [32..35] integrated longitudinal traction force H (N)
	float netDrawbarPullN ORRA_GRN_INIT( 0.0f );          // [36..39] H - (R_c + R_b) (N)
	float rutCarveDepthM ORRA_GRN_INIT( 0.0f );           // [40..43] plastic permanent rut depth (m)
	float compactionDelta01 ORRA_GRN_INIT( 0.0f );        // [44..47] induced soil compaction delta [0..1]
};
static_assert( sizeof( TerramechanicsContactResult ) == 48u, "TerramechanicsContactResult ABI must be 48 bytes" );
static_assert( alignof( TerramechanicsContactResult ) == 16u, "TerramechanicsContactResult must be 16-byte aligned" );

// Drucker-Prager 3D yield criterion result (16 B exact).
struct alignas( 16 ) DruckerPragerYieldResult {
	float yieldFunctionFPa ORRA_GRN_INIT( 0.0f ); // sqrt(J2) + alpha * I1 - k (> 0 => plastic yield)
	float alphaCoeff ORRA_GRN_INIT( 0.0f );       // Drucker-Prager pressure sensitivity alpha
	float kCohesionPa ORRA_GRN_INIT( 0.0f );      // Drucker-Prager cohesion intercept k (Pa)
	uint32_t yielded ORRA_GRN_INIT( 0u );         // 1 = yielded, 0 = elastic/jammed
};
static_assert( sizeof( DruckerPragerYieldResult ) == 16u, "DruckerPragerYieldResult ABI must be 16 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<GranularVec2> && std::is_standard_layout_v<GranularVec2> );
static_assert( std::is_trivially_copyable_v<GranularVec3> && std::is_standard_layout_v<GranularVec3> );
static_assert( std::is_trivially_copyable_v<GranularMaterialProps> &&
			   std::is_standard_layout_v<GranularMaterialProps> );
static_assert( std::is_trivially_copyable_v<GranularCellGpu> && std::is_standard_layout_v<GranularCellGpu> );
static_assert( std::is_trivially_copyable_v<GranularFlux8Gpu> && std::is_standard_layout_v<GranularFlux8Gpu> );
static_assert( std::is_trivially_copyable_v<GranularToolStampGpu> &&
			   std::is_standard_layout_v<GranularToolStampGpu> );
static_assert( std::is_trivially_copyable_v<GranularSimUniforms> &&
			   std::is_standard_layout_v<GranularSimUniforms> );
static_assert( std::is_trivially_copyable_v<GranularParticleGpu> &&
			   std::is_standard_layout_v<GranularParticleGpu> );
static_assert( std::is_trivially_copyable_v<TerramechanicsContactResult> &&
			   std::is_standard_layout_v<TerramechanicsContactResult> );
static_assert( std::is_trivially_copyable_v<DruckerPragerYieldResult> &&
			   std::is_standard_layout_v<DruckerPragerYieldResult> );
#endif

// ============================================================================
// Portable Deterministic Math Helpers (Exact CPU <-> Metal 3.1 Parity)
// ============================================================================
namespace granular_detail {

ORRA_GRN_NODISCARD ORRA_GRN_INLINE bool grnIsFinite( float x ) ORRA_GRN_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnFiniteOr( float x, float fallback ) ORRA_GRN_NOEXCEPT {
	return grnIsFinite( x ) ? x : fallback;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnMin( float a, float b ) ORRA_GRN_NOEXCEPT {
	return ( a < b ) ? a : b;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnMax( float a, float b ) ORRA_GRN_NOEXCEPT {
	return ( a > b ) ? a : b;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnClamp( float x, float lo, float hi ) ORRA_GRN_NOEXCEPT {
	return grnMin( grnMax( x, lo ), hi );
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnAbs( float x ) ORRA_GRN_NOEXCEPT {
	return ( x < 0.0f ) ? -x : x;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnDiv( float a, float b ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnSqrt( float x ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	const float c = grnMax( 0.0f, x );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( c );
#else
	return std::sqrt( c );
#endif
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnSin( float x ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnCos( float x ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnTan( float x ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	const float c = grnCos( x );
	const float safeC = ( grnAbs( c ) < 1.0e-6f ) ? ( ( c < 0.0f ) ? -1.0e-6f : 1.0e-6f ) : c;
	return grnDiv( grnSin( x ), safeC );
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnExp( float x ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	const float c = grnClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( c );
#else
	return std::exp( c );
#endif
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnPow( float base, float exponent ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	if ( base <= 0.0f ) {
		return ( exponent == 0.0f ) ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( base, exponent );
#else
	return std::pow( base, exponent );
#endif
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE uint32_t grnCellIndex( uint32_t x, uint32_t y,
														  uint32_t dimX ) ORRA_GRN_NOEXCEPT {
	return y * dimX + x;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE GranularVec2 grnCellCenterXY( uint32_t x, uint32_t y,
																 GranularSimUniforms u ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	GranularVec2 p;
	p.x = u.originXY.x + ( static_cast<float>( x ) + 0.5f ) * u.cellSizeM;
	p.y = u.originXY.y + ( static_cast<float>( y ) + 0.5f ) * u.cellSizeM;
	return p;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE int32_t grnDirDx( uint32_t k ) ORRA_GRN_NOEXCEPT {
	if ( k == 0u || k == 4u || k == 6u ) {
		return 1;
	}
	if ( k == 1u || k == 5u || k == 7u ) {
		return -1;
	}
	return 0;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE int32_t grnDirDy( uint32_t k ) ORRA_GRN_NOEXCEPT {
	if ( k == 2u || k == 4u || k == 7u ) {
		return 1;
	}
	if ( k == 3u || k == 5u || k == 6u ) {
		return -1;
	}
	return 0;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnDirDistScale( uint32_t k ) ORRA_GRN_NOEXCEPT {
	return ( k < 4u ) ? 1.0f : kGranularSqrt2;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float grnDirWeight( uint32_t k ) ORRA_GRN_NOEXCEPT {
	return ( k < 4u ) ? 1.0f : kGranularInvSqrt2;
}

} // namespace granular_detail

// ============================================================================
// Canonical Material Presets (Dry Sand 34°, Wet Sand 45°, Gravel 38°,
// Powdery Snow 32°, Coins/Rubble 30°, Soft Mud, Firm Clay)
// ============================================================================
ORRA_GRN_NODISCARD ORRA_GRN_INLINE GranularMaterialProps
makeGranularMaterialPreset( uint32_t kind ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	GranularMaterialProps p;
	if ( kind == kGranularWetSand ) {
		p.reposeAngleRad = 45.0f * kGranularDegToRad;
		p.cohesionPa = 1600.0f;
		p.bulkDensityKgM3 = 1920.0f;
		p.bekkerKc = 2600.0f;
		p.bekkerKphi = 1120000.0f;
		p.bekkerExponentN = 0.95f;
		p.shearDeformationKm = 0.022f;
		p.slipSinkageCoeff = 0.30f;
		p.jammingThreshold01 = 0.85f;
		p.moistureCohesionGainPa = 1200.0f;
		p.moistureReposeGainRad = 4.0f * kGranularDegToRad;
		p.maxSinkageM = 0.65f;
	} else if ( kind == kGranularGravel ) {
		p.reposeAngleRad = 38.0f * kGranularDegToRad;
		p.cohesionPa = 0.0f;
		p.bulkDensityKgM3 = 1750.0f;
		p.bekkerKc = 3500.0f;
		p.bekkerKphi = 2450000.0f;
		p.bekkerExponentN = 1.05f;
		p.shearDeformationKm = 0.020f;
		p.slipSinkageCoeff = 0.22f;
		p.jammingThreshold01 = 0.82f;
		p.moistureCohesionGainPa = 300.0f;
		p.moistureReposeGainRad = 2.0f * kGranularDegToRad;
		p.maxSinkageM = 0.45f;
	} else if ( kind == kGranularPowderySnow ) {
		p.reposeAngleRad = 32.0f * kGranularDegToRad;
		p.cohesionPa = 250.0f;
		p.bulkDensityKgM3 = 280.0f;
		p.bekkerKc = 4370.0f;
		p.bekkerKphi = 196700.0f;
		p.bekkerExponentN = 1.60f;
		p.shearDeformationKm = 0.045f;
		p.slipSinkageCoeff = 0.48f;
		p.jammingThreshold01 = 0.78f;
		p.moistureCohesionGainPa = 900.0f;
		p.moistureReposeGainRad = 8.0f * kGranularDegToRad;
		p.maxSinkageM = 0.90f;
	} else if ( kind == kGranularCoinsRubble ) {
		p.reposeAngleRad = 30.0f * kGranularDegToRad;
		p.cohesionPa = 0.0f;
		p.bulkDensityKgM3 = 2600.0f;
		p.bekkerKc = 2200.0f;
		p.bekkerKphi = 3100000.0f;
		p.bekkerExponentN = 1.00f;
		p.shearDeformationKm = 0.018f;
		p.slipSinkageCoeff = 0.20f;
		p.jammingThreshold01 = 0.90f;
		p.moistureCohesionGainPa = 0.0f;
		p.moistureReposeGainRad = 0.0f;
		p.maxSinkageM = 0.40f;
	} else if ( kind == kGranularSoftMud ) {
		p.reposeAngleRad = 14.0f * kGranularDegToRad;
		p.cohesionPa = 3800.0f;
		p.bulkDensityKgM3 = 1800.0f;
		p.bekkerKc = 15000.0f;
		p.bekkerKphi = 120000.0f;
		p.bekkerExponentN = 0.70f;
		p.shearDeformationKm = 0.038f;
		p.slipSinkageCoeff = 0.55f;
		p.jammingThreshold01 = 0.95f;
		p.moistureCohesionGainPa = -1200.0f;
		p.moistureReposeGainRad = -4.0f * kGranularDegToRad;
		p.maxSinkageM = 0.85f;
	} else if ( kind == kGranularFirmClay ) {
		p.reposeAngleRad = 28.0f * kGranularDegToRad;
		p.cohesionPa = 41400.0f;
		p.bulkDensityKgM3 = 2050.0f;
		p.bekkerKc = 12700.0f;
		p.bekkerKphi = 1555950.0f;
		p.bekkerExponentN = 0.50f;
		p.shearDeformationKm = 0.012f;
		p.slipSinkageCoeff = 0.05f;
		p.jammingThreshold01 = 0.75f;
		p.moistureCohesionGainPa = -18000.0f;
		p.moistureReposeGainRad = -6.0f * kGranularDegToRad;
		p.maxSinkageM = 0.35f;
	} else {
		// Default: kGranularDrySand (exact 34 deg Mohr-Coulomb angle of repose).
		p.reposeAngleRad = 34.0f * kGranularDegToRad;
		p.cohesionPa = 0.0f;
		p.bulkDensityKgM3 = 1600.0f;
		p.bekkerKc = 990.0f;
		p.bekkerKphi = 1528000.0f;
		p.bekkerExponentN = 1.10f;
		p.shearDeformationKm = 0.025f;
		p.slipSinkageCoeff = 0.35f;
		p.jammingThreshold01 = 0.88f;
		p.moistureCohesionGainPa = 1600.0f;
		p.moistureReposeGainRad = 11.0f * kGranularDegToRad;
		p.maxSinkageM = 0.65f;
	}
	return p;
}

// ============================================================================
// Analytical Drucker-Prager 3D Yield Evaluator (Inscribed Mohr-Coulomb Cone)
//   f(I1, J2) = sqrt(J2) + alpha * I1 - k <= 0  (compression negative I1)
//   alpha = 2 * sin(phi) / (sqrt(3) * (3 - sin(phi)))
//   k     = 6 * c * cos(phi) / (sqrt(3) * (3 - sin(phi)))
// ============================================================================
ORRA_GRN_NODISCARD ORRA_GRN_INLINE DruckerPragerYieldResult
evaluateDruckerPragerYield( float stressI1Pa, float stressJ2Pa2, float frictionAngleRad,
							float cohesionPa ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	const float phi = grnClamp( grnFiniteOr( frictionAngleRad, 0.59f ), 0.0f, 1.35f );
	const float c = grnMax( 0.0f, grnFiniteOr( cohesionPa, 0.0f ) );
	const float sinPhi = grnSin( phi );
	const float cosPhi = grnCos( phi );
	const float denom = 1.7320508075688772935f * ( 3.0f - sinPhi );
	const float alpha = grnDiv( 2.0f * sinPhi, denom );
	const float k = grnDiv( 6.0f * c * cosPhi, denom );
	const float q = grnSqrt( grnMax( 0.0f, grnFiniteOr( stressJ2Pa2, 0.0f ) ) );
	const float i1 = grnFiniteOr( stressI1Pa, 0.0f );
	const float fVal = q + alpha * i1 - k;

	DruckerPragerYieldResult out;
	out.yieldFunctionFPa = fVal;
	out.alphaCoeff = alpha;
	out.kCohesionPa = k;
	out.yielded = ( fVal > 0.0f ) ? 1u : 0u;
	return out;
}

// ============================================================================
// Analytical Bekker-Wong Terramechanics + Janosi-Hanamoto Shear Traction Kernel
// Applies identically to vehicle tires and bipedal boots.
// ============================================================================
ORRA_GRN_NODISCARD ORRA_GRN_INLINE TerramechanicsContactResult
evaluateBekkerWongContact( float normalLoadN, float contactWidthM, float contactLengthM, float slipRatio,
						   float moisture01, float compaction01, GranularMaterialProps mat,
						   float gravityMps2 ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	TerramechanicsContactResult out;
	out.staticSinkageM = 0.0f;
	out.totalSinkageM = 0.0f;
	out.contactPressurePa = 0.0f;
	out.effectiveStiffnessKeq = 0.0f;
	out.compactionResistanceN = 0.0f;
	out.bulldozingResistanceN = 0.0f;
	out.totalRollingResistanceN = 0.0f;
	out.peakShearStressPa = 0.0f;
	out.tractiveForceN = 0.0f;
	out.netDrawbarPullN = 0.0f;
	out.rutCarveDepthM = 0.0f;
	out.compactionDelta01 = 0.0f;

	const float fn = grnMax( 0.0f, grnFiniteOr( normalLoadN, 0.0f ) );
	const float b = grnMax( 0.02f, grnFiniteOr( contactWidthM, 0.12f ) );
	const float l = grnMax( 0.04f, grnFiniteOr( contactLengthM, 0.25f ) );
	if ( fn <= 1.0e-4f ) {
		return out;
	}

	const float moist = grnClamp( grnFiniteOr( moisture01, 0.0f ), 0.0f, 1.0f );
	const float comp = grnClamp( grnFiniteOr( compaction01, 0.0f ), 0.0f, 1.0f );
	const float slip = grnClamp( grnFiniteOr( slipRatio, 0.0f ), -1.0f, 1.0f );
	const float absSlip = grnAbs( slip );
	const float g = grnMax( 0.1f, grnFiniteOr( gravityMps2, kGranularStdGravityMps2 ) );

	// Moisture softens clayey/muddy moduli while compaction hardens loose grains.
	const float moistureScale = grnClamp( 1.0f - 0.35f * moist, 0.35f, 1.15f );
	const float compactionScale = 1.0f + 0.65f * comp;
	const float kEqBase = grnDiv( mat.bekkerKc, b ) + mat.bekkerKphi;
	const float kEq = grnMax( 500.0f, kEqBase * moistureScale * compactionScale );
	const float n = grnClamp( grnFiniteOr( mat.bekkerExponentN, 1.0f ), 0.25f, 2.2f );

	const float areaM2 = b * l;
	const float pressurePa = grnDiv( fn, areaM2 );

	// Bekker-Wong pressure-sinkage: z = (p / (k_c / b + k_phi))^(1 / n).
	const float zStaticRaw = grnPow( grnDiv( pressurePa, kEq ), grnDiv( 1.0f, n ) );
	const float maxZ = grnMax( 0.05f, grnFiniteOr( mat.maxSinkageM, 0.65f ) );
	const float zStatic = grnClamp( zStaticRaw, 0.0f, maxZ );

	// Lyasko / Wong slip-sinkage: z_tot = z_static * (1 + k_s * |i|).
	const float slipSinkCoeff = grnMax( 0.0f, grnFiniteOr( mat.slipSinkageCoeff, 0.25f ) );
	const float zTotal = grnClamp( zStatic * ( 1.0f + slipSinkCoeff * absSlip ), 0.0f, maxZ );

	// Bekker compaction rolling resistance: R_c = b * k_eq * z^(n + 1) / (n + 1).
	const float rc = grnDiv( b * kEq * grnPow( zTotal, n + 1.0f ), n + 1.0f );

	// Effective Mohr-Coulomb cohesion & friction angle for bulldozing and shear traction.
	const float phiEff =
		grnClamp( mat.reposeAngleRad + moist * mat.moistureReposeGainRad, 0.05f, 1.25f );
	const float cEff = grnMax( 0.0f, mat.cohesionPa + moist * mat.moistureCohesionGainPa );
	const float tanPhi = grnTan( phiEff );

	// Rankine passive earth pressure bulldozing resistance R_b.
	const float tanHalf = grnTan( 0.25f * kGranularPi + 0.5f * phiEff );
	const float kp = tanHalf * tanHalf;
	const float kpc = 2.0f * grnSqrt( kp );
	const float rho = grnMax( 100.0f, grnFiniteOr( mat.bulkDensityKgM3, 1600.0f ) );
	const float rb = b * ( cEff * zTotal * kpc + 0.5f * rho * g * zTotal * zTotal * kp );

	// Janosi-Hanamoto shear stress: tau(j) = (c + sigma * tan(phi)) * (1 - exp(-j / K)).
	const float kShear = grnMax( 1.0e-4f, grnFiniteOr( mat.shearDeformationKm, 0.025f ) );
	const float tauMax = cEff + pressurePa * tanPhi;
	const float jMax = absSlip * l;
	const float ratio = grnDiv( jMax, kShear );
	const float peakTau = tauMax * ( 1.0f - grnExp( -ratio ) );

	// Exact closed-form integral of (1 - exp(-|i|*x / K)) dx over x in [0, L]:
	//   I / L = 1 - (1 - exp(-ratio)) / ratio   (with exact Taylor series near ratio = 0).
	float avgShearFrac = 0.0f;
	if ( ratio < 1.0e-3f ) {
		avgShearFrac = ratio * ( 0.5f - ratio * ( 1.0f / 6.0f ) );
	} else {
		avgShearFrac = 1.0f - grnDiv( 1.0f - grnExp( -ratio ), ratio );
	}
	const float tractiveMag = tauMax * areaM2 * grnClamp( avgShearFrac, 0.0f, 1.0f );
	const float tractiveSigned = ( slip < 0.0f ) ? -tractiveMag : tractiveMag;

	out.staticSinkageM = zStatic;
	out.totalSinkageM = zTotal;
	out.contactPressurePa = pressurePa;
	out.effectiveStiffnessKeq = kEq;
	out.compactionResistanceN = rc;
	out.bulldozingResistanceN = rb;
	out.totalRollingResistanceN = rc + rb;
	out.peakShearStressPa = peakTau;
	out.tractiveForceN = tractiveSigned;
	out.netDrawbarPullN = tractiveMag - ( rc + rb );
	out.rutCarveDepthM = zTotal * ( 0.85f - 0.35f * comp );
	out.compactionDelta01 = grnClamp( grnDiv( zTotal, grnMax( 0.05f, maxZ * 0.5f ) ) * 0.45f, 0.0f, 0.5f );
	return out;
}

// ============================================================================
// Single-Source-of-Truth Pass 1: 8-Neighbor Mohr-Coulomb Avalanche Outflow Flux
// Strictly monotonic, non-overshooting, and volume-conserving!
// ============================================================================
ORRA_GRN_NODISCARD ORRA_GRN_INLINE GranularFlux8Gpu
evalGranularAvalancheFluxCell( uint32_t x, uint32_t y, ORRA_GRN_DEV_PTR GranularCellGpu* cells,
							   GranularSimUniforms u ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	GranularFlux8Gpu flux;
	for ( uint32_t k = 0u; k < 8u; ++k ) {
		flux.outFlux[k] = 0.0f;
	}
	if ( ( u.flags & kGranularFlagEnabled ) == 0u || x >= u.dimX || y >= u.dimY ) {
		return flux;
	}

	const uint32_t idx = grnCellIndex( x, y, u.dimX );
	const GranularCellGpu self = cells[idx];
	const float hSelf = grnMax( 0.0f, grnFiniteOr( self.granularDepthM, 0.0f ) );
	if ( hSelf <= u.minFlowDepthM ) {
		return flux;
	}

	const GranularMaterialProps mat = makeGranularMaterialPreset( self.materialKind );
	const float comp = grnClamp( grnFiniteOr( self.compaction01, 0.0f ), 0.0f, 1.0f );
	const float moist = grnClamp( grnFiniteOr( self.moisture01, 0.0f ), 0.0f, 1.0f );

	// Effective angle of repose including moisture capillary bridges & compaction hardening.
	float phiEff = mat.reposeAngleRad;
	if ( ( u.flags & kGranularFlagEnableCohesion ) != 0u ) {
		phiEff += moist * mat.moistureReposeGainRad;
	}
	phiEff = grnClamp( phiEff, 0.05f, 1.38f );

	// Static jamming hysteresis: resting/jammed compacted columns require slightly higher slope to break loose.
	const bool wasFlowing = ( ( self.flags & kGranularCellFlagAvalanching ) != 0u );
	if ( ( u.flags & kGranularFlagEnableJamming ) != 0u && !wasFlowing && comp > 0.0f ) {
		phiEff = grnClamp( phiEff + comp * u.jammingMarginRad, 0.05f, 1.40f );
	}

	float tanPhiEff = grnTan( phiEff );
	if ( ( u.flags & kGranularFlagEnableCompactionHardening ) != 0u ) {
		tanPhiEff += comp * u.compactionHardeningGain;
	}

	// Cohesive overhang margin: dH_coh = c / (rho * g) when cohesion is enabled.
	float dHCoh = 0.0f;
	if ( ( u.flags & kGranularFlagEnableCohesion ) != 0u ) {
		const float cEff = grnMax( 0.0f, mat.cohesionPa + moist * mat.moistureCohesionGainPa );
		const float rhoG = grnMax( 100.0f, mat.bulkDensityKgM3 * grnMax( 0.1f, u.gravityMps2 ) );
		dHCoh = grnDiv( cEff, rhoG );
	}

	// Granular jamming mobility suppression near jamming compaction density.
	float mobility = 1.0f;
	if ( ( u.flags & kGranularFlagEnableJamming ) != 0u && comp > 0.0f ) {
		const float jamStart = grnClamp( mat.jammingThreshold01 * 0.85f, 0.1f, 0.98f );
		if ( comp >= mat.jammingThreshold01 ) {
			mobility = 0.0f;
		} else if ( comp > jamStart ) {
			const float t = grnDiv( comp - jamStart, grnMax( 1.0e-4f, mat.jammingThreshold01 - jamStart ) );
			mobility = 1.0f - t;
		}
	}
	if ( mobility <= 1.0e-5f ) {
		return flux;
	}

	const float totalHSelf = self.bedrockHeightM + hSelf;
	const float dx = grnMax( 1.0e-3f, u.cellSizeM );

	float excess[8];
	uint32_t downCount = 0u;
	float weightedExcessSum = 0.0f;
	float maxExcess = 0.0f;

	for ( uint32_t k = 0u; k < 8u; ++k ) {
		excess[k] = 0.0f;
		const int32_t nx = static_cast<int32_t>( x ) + grnDirDx( k );
		const int32_t ny = static_cast<int32_t>( y ) + grnDirDy( k );
		if ( nx < 0 || ny < 0 || nx >= static_cast<int32_t>( u.dimX ) ||
			 ny >= static_cast<int32_t>( u.dimY ) ) {
			continue;
		}
		const GranularCellGpu nbr =
			cells[grnCellIndex( static_cast<uint32_t>( nx ), static_cast<uint32_t>( ny ), u.dimX )];
		const float totalHNbr = nbr.bedrockHeightM + grnMax( 0.0f, grnFiniteOr( nbr.granularDepthM, 0.0f ) );
		const float dCrit = dx * grnDirDistScale( k ) * tanPhiEff + dHCoh;
		const float diff = totalHSelf - totalHNbr;
		if ( diff > dCrit ) {
			const float ex = diff - dCrit;
			excess[k] = ex;
			weightedExcessSum += grnDirWeight( k ) * ex;
			maxExcess = grnMax( maxExcess, ex );
			++downCount;
		}
	}

	if ( downCount == 0u || weightedExcessSum <= 1.0e-7f ) {
		return flux;
	}

	// Strictly monotonic relaxation cap (<= 0.55 prevents 1D cliff & peak oscillation).
	const float alpha = grnClamp( u.avalancheRelaxation, 0.01f, 0.55f ) * mobility;
	const float targetTotalOut = grnMin( hSelf, alpha * grnDiv( maxExcess * static_cast<float>( downCount ),
																static_cast<float>( downCount + 1u ) ) );
	const float normScale = grnDiv( targetTotalOut, weightedExcessSum );

	for ( uint32_t k = 0u; k < 8u; ++k ) {
		if ( excess[k] > 0.0f ) {
			flux.outFlux[k] = excess[k] * grnDirWeight( k ) * normScale;
		}
	}
	return flux;
}

// ============================================================================
// Single-Source-of-Truth Pass 2: Conservative Flux Divergence Update
// Exact mass conservation: every outgoing flux q[k] is received as nbr.outFlux[k^1].
// ============================================================================
ORRA_GRN_NODISCARD ORRA_GRN_INLINE GranularCellGpu
evalGranularApplyFluxCell( uint32_t x, uint32_t y, ORRA_GRN_DEV_PTR GranularCellGpu* inCells,
						   ORRA_GRN_DEV_PTR GranularFlux8Gpu* fluxes,
						   GranularSimUniforms u ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	const uint32_t idx = grnCellIndex( x, y, u.dimX );
	GranularCellGpu cell = inCells[idx];
	if ( ( u.flags & kGranularFlagEnabled ) == 0u || x >= u.dimX || y >= u.dimY ) {
		return cell;
	}

	const GranularFlux8Gpu myFlux = fluxes[idx];
	float sumOut = 0.0f;
	float sumIn = 0.0f;
	for ( uint32_t k = 0u; k < 8u; ++k ) {
		sumOut += myFlux.outFlux[k];
		const int32_t nx = static_cast<int32_t>( x ) + grnDirDx( k );
		const int32_t ny = static_cast<int32_t>( y ) + grnDirDy( k );
		if ( nx < 0 || ny < 0 || nx >= static_cast<int32_t>( u.dimX ) ||
			 ny >= static_cast<int32_t>( u.dimY ) ) {
			continue;
		}
		const uint32_t nIdx = grnCellIndex( static_cast<uint32_t>( nx ), static_cast<uint32_t>( ny ), u.dimX );
		sumIn += fluxes[nIdx].outFlux[k ^ 1u];
	}

	const float oldDepth = grnMax( 0.0f, grnFiniteOr( cell.granularDepthM, 0.0f ) );
	const float newDepth = grnMax( 0.0f, oldDepth - sumOut + sumIn );
	const float fluxMag = sumOut + sumIn;
	const float dtSafe = grnMax( 1.0e-4f, grnFiniteOr( u.dtSec, 1.0f / 60.0f ) );
	const float flowSpeed = grnMin( u.maxAvalancheSpeedMps, grnDiv( fluxMag * u.cellSizeM, dtSafe ) );

	// Flowing grains dilate (Reynolds dilatancy), lowering compaction slightly.
	float comp = grnClamp( grnFiniteOr( cell.compaction01, 0.0f ), 0.0f, 1.0f );
	if ( fluxMag > 1.0e-5f ) {
		comp = grnMax( 0.0f, comp - grnMin( 0.15f, fluxMag * 0.5f ) );
	}

	uint32_t nextFlags = cell.flags & ~( kGranularCellFlagAvalanching | kGranularCellFlagJammed );
	if ( fluxMag > 1.0e-5f ) {
		nextFlags |= kGranularCellFlagAvalanching;
	} else {
		const GranularMaterialProps mat = makeGranularMaterialPreset( cell.materialKind );
		if ( comp >= mat.jammingThreshold01 ) {
			nextFlags |= kGranularCellFlagJammed;
		}
	}

	cell.granularDepthM = newDepth;
	cell.compaction01 = comp;
	cell.flowSpeedMps = flowSpeed;
	cell.flags = nextFlags;
	return cell;
}

// ============================================================================
// Stamp Carve & Berm Weight Helpers (Shared Exact CPU <-> GPU Rut/Bulldoze Math)
// ============================================================================
ORRA_GRN_NODISCARD ORRA_GRN_INLINE float
evalGranularStampCarveWeight( GranularVec2 cellXY, GranularToolStampGpu st ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	const float dx = cellXY.x - st.centerXY.x;
	const float dy = cellXY.y - st.centerXY.y;
	const float dirLen = grnSqrt( st.dirXY.x * st.dirXY.x + st.dirXY.y * st.dirXY.y );
	const float fx = ( dirLen > 1.0e-5f ) ? grnDiv( st.dirXY.x, dirLen ) : 1.0f;
	const float fy = ( dirLen > 1.0e-5f ) ? grnDiv( st.dirXY.y, dirLen ) : 0.0f;
	// Local coordinates: u along heading, v lateral (+left).
	const float uLoc = dx * fx + dy * fy;
	const float vLoc = -dx * fy + dy * fx;
	const float halfL = grnMax( 1.0e-3f, st.halfLengthM );
	const float halfW = grnMax( 1.0e-3f, st.halfWidthM );
	const float nu = grnDiv( uLoc, halfL );
	const float nv = grnDiv( vLoc, halfW );
	const float nu2 = nu * nu;
	const float nv2 = nv * nv;
	const float r4 = nu2 * nu2 + nv2 * nv2;
	if ( r4 >= 1.0f ) {
		return 0.0f;
	}
	// Smooth flat-bottomed superellipse profile (uniform tread contact center, crisp tire/boot rim).
	return 1.0f - r4;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float
evalGranularStampBermWeightWithCellSize( GranularVec2 cellXY, float cellSizeM,
										 GranularToolStampGpu st ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	const float dx = cellXY.x - st.centerXY.x;
	const float dy = cellXY.y - st.centerXY.y;
	const float dirLen = grnSqrt( st.dirXY.x * st.dirXY.x + st.dirXY.y * st.dirXY.y );
	const float fx = ( dirLen > 1.0e-5f ) ? grnDiv( st.dirXY.x, dirLen ) : 1.0f;
	const float fy = ( dirLen > 1.0e-5f ) ? grnDiv( st.dirXY.y, dirLen ) : 0.0f;
	const float uLoc = dx * fx + dy * fy;
	const float vLoc = -dx * fy + dy * fx;
	const float halfL = grnMax( 1.0e-3f, st.halfLengthM );
	const float halfW = grnMax( 1.0e-3f, st.halfWidthM );
	const float spread = grnMax( 1.15f, st.bermSpreadScale );

	if ( st.stampKind == kGranularStampBulldozerBlade ) {
		// Bulldozer pushes excavated spoil forward into a crescent pile ahead of the blade.
		const float uAhead = uLoc - ( halfL + st.bulldozeThrowM );
		const float bu = grnDiv( uAhead, halfL * 1.15f );
		const float bv = grnDiv( vLoc, halfW * 1.25f );
		const float br2 = bu * bu + bv * bv;
		if ( br2 >= 1.0f ) {
			return 0.0f;
		}
		const float t = 1.0f - br2;
		return t * t;
	}

	// Wheel rut / boot print: annular lateral & bow-wave berm outside superellipse footprint,
	// with grid-resolved minimum outer margin so displaced grains always land on adjacent cells.
	const float safeCell = grnMax( 0.0f, cellSizeM );
	const float outerHalfL = grnMax( halfL * spread, halfL + 1.05f * safeCell );
	const float outerHalfW = grnMax( halfW * spread, halfW + 1.05f * safeCell );
	const float nu = grnDiv( uLoc, halfL );
	const float nv = grnDiv( vLoc, halfW );
	const float nu2 = nu * nu;
	const float nv2 = nv * nv;
	const float rIn = grnSqrt( grnSqrt( nu2 * nu2 + nv2 * nv2 ) );
	const float ou = grnDiv( uLoc, outerHalfL );
	const float ov = grnDiv( vLoc, outerHalfW );
	const float ou2 = ou * ou;
	const float ov2 = ov * ov;
	const float rOut = grnSqrt( grnSqrt( ou2 * ou2 + ov2 * ov2 ) );
	if ( rIn < 1.0f || rOut >= 1.0f ) {
		return 0.0f;
	}
	const float phase = grnClamp( grnDiv( ( rIn - 1.0f ) * rOut, grnMax( 1.0e-5f, rIn - rOut ) ), 0.0f, 1.0f );
	const float ring = grnSin( kGranularPi * phase );
	// Bias wheel ruts slightly toward lateral berms (|nv| larger).
	const float latBias = ( st.stampKind == kGranularStampWheelRut ) ? ( 0.45f + 0.55f * grnMin( 1.0f, grnAbs( nv ) ) ) : 1.0f;
	return ring * ring * latBias;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float
evalGranularStampBermWeight( GranularVec2 cellXY, GranularToolStampGpu st ) ORRA_GRN_NOEXCEPT {
	return evalGranularStampBermWeightWithCellSize( cellXY, 0.0f, st );
}

// 4x4 cell-area midpoint quadrature eliminating sub-cell aliasing for narrow boots & grid-corner tires.
ORRA_GRN_NODISCARD ORRA_GRN_INLINE float
evalGranularStampCarveWeightCell( GranularVec2 cellXY, float cellSizeM, GranularToolStampGpu st ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	const float halfL = grnMax( 1.0e-3f, st.halfLengthM );
	const float halfW = grnMax( 1.0e-3f, st.halfWidthM );
	const float safeCell = grnMax( 0.0f, cellSizeM );
	const float maxExt = grnMax( halfL, halfW ) * 1.42f + 0.75f * safeCell;
	if ( grnAbs( cellXY.x - st.centerXY.x ) > maxExt || grnAbs( cellXY.y - st.centerXY.y ) > maxExt ) {
		return 0.0f;
	}
	if ( safeCell <= 1.0e-5f ) {
		return evalGranularStampCarveWeight( cellXY, st );
	}
	float sum = 0.0f;
	for ( uint32_t sy = 0u; sy < 4u; ++sy ) {
		const float oy = ( ( static_cast<float>( sy ) + 0.5f ) * 0.25f - 0.5f ) * safeCell;
		for ( uint32_t sx = 0u; sx < 4u; ++sx ) {
			const float ox = ( ( static_cast<float>( sx ) + 0.5f ) * 0.25f - 0.5f ) * safeCell;
			GranularVec2 pt;
			pt.x = cellXY.x + ox;
			pt.y = cellXY.y + oy;
			sum += evalGranularStampCarveWeight( pt, st );
		}
	}
	return sum * 0.0625f;
}

ORRA_GRN_NODISCARD ORRA_GRN_INLINE float
evalGranularStampBermWeightCell( GranularVec2 cellXY, float cellSizeM, GranularToolStampGpu st ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	const float halfL = grnMax( 1.0e-3f, st.halfLengthM );
	const float halfW = grnMax( 1.0e-3f, st.halfWidthM );
	const float spread = grnMax( 1.15f, st.bermSpreadScale );
	const float safeCell = grnMax( 0.0f, cellSizeM );
	const float outerHalfL = grnMax( halfL * spread, halfL + 1.05f * safeCell );
	const float outerHalfW = grnMax( halfW * spread, halfW + 1.05f * safeCell );
	const float maxExt =
		( st.stampKind == kGranularStampBulldozerBlade )
			? ( halfL * 2.2f + grnAbs( st.bulldozeThrowM ) + halfW * 1.3f + 0.75f * safeCell )
			: ( grnMax( outerHalfL, outerHalfW ) * 1.42f + 0.75f * safeCell );
	if ( grnAbs( cellXY.x - st.centerXY.x ) > maxExt || grnAbs( cellXY.y - st.centerXY.y ) > maxExt ) {
		return 0.0f;
	}
	if ( safeCell <= 1.0e-5f ) {
		return evalGranularStampBermWeightWithCellSize( cellXY, safeCell, st );
	}
	float sum = 0.0f;
	for ( uint32_t sy = 0u; sy < 4u; ++sy ) {
		const float oy = ( ( static_cast<float>( sy ) + 0.5f ) * 0.25f - 0.5f ) * safeCell;
		for ( uint32_t sx = 0u; sx < 4u; ++sx ) {
			const float ox = ( ( static_cast<float>( sx ) + 0.5f ) * 0.25f - 0.5f ) * safeCell;
			GranularVec2 pt;
			pt.x = cellXY.x + ox;
			pt.y = cellXY.y + oy;
			sum += evalGranularStampBermWeightWithCellSize( pt, safeCell, st );
		}
	}
	return sum * 0.0625f;
}

// Exact single-stamp granular depth delta (shared between sequential multi-stamp calibration and GPU apply).
ORRA_GRN_NODISCARD ORRA_GRN_INLINE float
evalGranularStampDepthAfter( GranularVec2 posXY, float depth, GranularToolStampGpu st,
							 GranularSimUniforms u ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	if ( st.active == 0u ) {
		return depth;
	}
	const float targetD = grnMax( 0.0f, grnFiniteOr( st.sinkageOrDepthM, 0.0f ) );
	if ( targetD <= 1.0e-6f ) {
		return depth;
	}
	const float wCarve = evalGranularStampCarveWeightCell( posXY, u.cellSizeM, st );
	if ( st.stampKind == kGranularStampDeposit ) {
		return ( wCarve > 0.0f ) ? ( depth + targetD * wCarve ) : depth;
	}
	if ( st.stampKind == kGranularStampExcavate ) {
		return ( wCarve > 0.0f ) ? ( depth - grnMin( depth, targetD * wCarve ) ) : depth;
	}
	if ( wCarve > 0.0f ) {
		return depth - grnMin( depth, targetD * wCarve );
	}
	const float wBerm = evalGranularStampBermWeightCell( posXY, u.cellSizeM, st );
	if ( wBerm > 0.0f ) {
		return depth + targetD * wBerm * grnMax( 0.0f, st.bermVolumeScale ) * u.bermConservationGain;
	}
	return depth;
}

// ============================================================================
// Single-Source-of-Truth Pass 3: Interactive Rut Carving, Bulldozing & Deposit
// ============================================================================
ORRA_GRN_NODISCARD ORRA_GRN_INLINE GranularCellGpu
evalGranularApplyStampsCell( uint32_t x, uint32_t y, ORRA_GRN_DEV_PTR GranularCellGpu* inCells,
							 ORRA_GRN_DEV_PTR GranularToolStampGpu* stamps,
							 GranularSimUniforms u ) ORRA_GRN_NOEXCEPT {
	ORRA_GRN_NO_FP_CONTRACT
	using namespace granular_detail;
	const uint32_t idx = grnCellIndex( x, y, u.dimX );
	GranularCellGpu cell = inCells[idx];
	if ( ( u.flags & kGranularFlagEnabled ) == 0u || x >= u.dimX || y >= u.dimY || u.stampCount == 0u ) {
		return cell;
	}

	const GranularVec2 posXY = grnCellCenterXY( x, y, u );
	float depth = grnMax( 0.0f, grnFiniteOr( cell.granularDepthM, 0.0f ) );
	float comp = grnClamp( grnFiniteOr( cell.compaction01, 0.0f ), 0.0f, 1.0f );
	float rut = grnMax( 0.0f, grnFiniteOr( cell.rutDepthM, 0.0f ) );
	uint32_t flags = cell.flags;
	uint32_t matKind = cell.materialKind;

	for ( uint32_t s = 0u; s < u.stampCount; ++s ) {
		const GranularToolStampGpu st = stamps[s];
		if ( st.active == 0u ) {
			continue;
		}
		const float targetD = grnMax( 0.0f, grnFiniteOr( st.sinkageOrDepthM, 0.0f ) );
		if ( targetD <= 1.0e-6f ) {
			continue;
		}

		const float wCarve = evalGranularStampCarveWeightCell( posXY, u.cellSizeM, st );
		if ( st.stampKind == kGranularStampDeposit ) {
			if ( wCarve > 0.0f ) {
				depth += targetD * wCarve;
				matKind = st.materialKind;
				comp = grnMax( 0.0f, comp - 0.1f * wCarve );
			}
			continue;
		}

		if ( st.stampKind == kGranularStampExcavate ) {
			if ( wCarve > 0.0f ) {
				const float removed = grnMin( depth, targetD * wCarve );
				depth -= removed;
				rut += removed;
				flags |= kGranularCellFlagExcavated;
			}
			continue;
		}

		// Wheel rut, boot footprint, or bulldozer blade: carve interior & raise outer berm conservatively.
		if ( wCarve > 0.0f ) {
			const float carved = grnMin( depth, targetD * wCarve );
			depth -= carved;
			rut += carved;
			comp = grnClamp( comp + st.compactionAdd01 * wCarve, 0.0f, 1.0f );
			flags |= ( st.stampKind == kGranularStampBulldozerBlade ) ? kGranularCellFlagBulldozed
																	  : kGranularCellFlagRutted;
		} else {
			const float wBerm = evalGranularStampBermWeightCell( posXY, u.cellSizeM, st );
			if ( wBerm > 0.0f ) {
				const float added = targetD * wBerm * grnMax( 0.0f, st.bermVolumeScale ) * u.bermConservationGain;
				depth += added;
				// Loosely piled berm material is dilated (uncompacted).
				comp = grnMax( 0.0f, comp - 0.15f * wBerm );
				flags |= ( st.stampKind == kGranularStampBulldozerBlade ) ? kGranularCellFlagBulldozed
																		  : kGranularCellFlagRutted;
			}
		}
	}

	cell.granularDepthM = grnMax( 0.0f, depth );
	cell.compaction01 = comp;
	cell.rutDepthM = rut;
	cell.materialKind = matKind;
	cell.flags = flags;
	return cell;
}

} // namespace frontier
} // namespace physics
} // namespace engine

#undef ORRA_GRN_CONST
#undef ORRA_GRN_INIT
#undef ORRA_GRN_INLINE
#undef ORRA_GRN_THREAD
#undef ORRA_GRN_DEV_PTR
#undef ORRA_GRN_MUT_DEV_PTR
#undef ORRA_GRN_NOEXCEPT
#undef ORRA_GRN_NODISCARD
#undef ORRA_GRN_NO_FP_CONTRACT

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_GRANULAR_AND_TERRAMECHANICS_ENGINE_H_INCLUDED
