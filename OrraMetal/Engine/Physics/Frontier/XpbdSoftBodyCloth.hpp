#pragma once
// 18-Core Sub-Stepped XPBD Soft-Body, Anisotropic Textile, Cosserat Elastic Rod &
// Active Hill-Type Biomechanical Muscle-Tendon Solver (Apple M5 Max + ARM64 NEON).
//
// References:
//   - Macklin, Müller & Chentanez (MIG 2016), "XPBD: Position-Based Simulation of
//     Compliant Constrained Dynamics" (exact physical compliance alpha = 1 / (E * A))
//   - Macklin et al. (SIGGRAPH 2019), "Small Steps in Physics Simulation" (sub-stepping)
//   - Kugelstadt & Schömer (SCA 2016), "Position and Orientation Based Cosserat Rods"
//     (quaternion Darboux-vector stretch + shear + bend + torsional twist)
//   - Millard et al. (J. Biomech. Eng. 2013), Hill-type active muscle-tendon dynamics
//
// Memory & Parallelism Guarantees:
//   - Ultra-lean SoA footprint: 44 B/particle (< 48 B), 20-24 B/constraint
//   - Deterministic 18-core parallelism: multi-island AllCoreTeam::parallelForDeterministic()
//     (Path A) and graph-colored Gauss-Seidel via AllCoreTeam::runWithBarrier() (Path B)
//   - 100% bitwise 1T == 18T deterministic; 0 steady-state heap allocations in step()!

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Frontier/XpbdDistance.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::physics::frontier {

using XpbdVec3 = simd_float3;
using XpbdQuat = simd_float4; // (x, y, z, w)

struct XpbdSoftBodyClothConfig {
	uint32_t substepsPerFrame = 8u;
	uint32_t solverIterations = 1u;
	float gravityMps2 = -9.80665f;
	float globalDampingPerS = 0.35f;
	float angularDampingPerS = 0.65f;
	float floorZM = 0.f;
	float floorFriction = 0.55f;
	float wetDampingGain = 2.4f;
	float wetBendingSoftenGain = 0.45f;
	float defaultTearStrain = 0.35f;
	uint32_t maxParticles = 32768u;
	uint32_t maxStretchConstraints = 98304u;
	uint32_t maxBendConstraints = 49152u;
	uint32_t maxRodElements = 16384u;
	uint32_t maxHillMuscles = 1024u;
	float hillForceLengthWidth = 0.45f;
	float hillShorteningShape = 0.25f;
	float hillEccentricMaxScale = 1.4f;
	float hillEccentricShape = 0.15f;
	float hillPassiveExpShape = 4.f;
	float hillPassiveMaxStrain = 0.6f;
	float stylizeClothFlutterGain = 1.f;
	float stylizeMuscleBulgeGain = 1.f;

	[[nodiscard]] static engine::core::ConfigResult<XpbdSoftBodyClothConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		XpbdSoftBodyClothConfig c{};
		c.substepsPerFrame = r.requireUint( "substeps_per_frame", 1u, 64u );
		c.solverIterations = r.requireUint( "solver_iterations", 1u, 16u );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", -50.f, 50.f );
		c.globalDampingPerS = r.requireFloat( "global_damping_per_s", 0.f, 20.f );
		c.angularDampingPerS = r.requireFloat( "angular_damping_per_s", 0.f, 30.f );
		c.floorZM = r.requireFloat( "floor_z_m", -1000.f, 1000.f );
		c.floorFriction = r.requireFloat( "floor_friction", 0.f, 2.f );
		c.wetDampingGain = r.requireFloat( "wet_damping_gain", 0.f, 20.f );
		c.wetBendingSoftenGain = r.requireFloat( "wet_bending_soften_gain", 0.f, 5.f );
		c.defaultTearStrain = r.requireFloat( "default_tear_strain", 0.f, 10.f );
		c.maxParticles = r.requireUint( "max_particles", 16u, 524288u );
		c.maxStretchConstraints = r.requireUint( "max_stretch_constraints", 16u, 2097152u );
		c.maxBendConstraints = r.requireUint( "max_bend_constraints", 0u, 1048576u );
		c.maxRodElements = r.requireUint( "max_rod_elements", 0u, 262144u );
		c.maxHillMuscles = r.requireUint( "max_hill_muscles", 0u, 32768u );
		c.hillForceLengthWidth = r.requireFloat( "hill_force_length_width", 0.1f, 2.f );
		c.hillShorteningShape = r.requireFloat( "hill_shortening_shape", 0.05f, 2.f );
		c.hillEccentricMaxScale = r.requireFloat( "hill_eccentric_max_scale", 1.f, 2.5f );
		c.hillEccentricShape = r.requireFloat( "hill_eccentric_shape", 0.02f, 2.f );
		c.hillPassiveExpShape = r.requireFloat( "hill_passive_exp_shape", 0.5f, 12.f );
		c.hillPassiveMaxStrain = r.requireFloat( "hill_passive_max_strain", 0.1f, 2.f );
		c.stylizeClothFlutterGain = r.requireFloat( "stylize_cloth_flutter_gain", 0.f, 5.f );
		c.stylizeMuscleBulgeGain = r.requireFloat( "stylize_muscle_bulge_gain", 0.f, 5.f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<XpbdSoftBodyClothConfig>( std::move( st ).error() );
		return engine::core::configOk<XpbdSoftBodyClothConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const XpbdSoftBodyClothConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<XpbdSoftBodyClothConfig>( "Physics/Frontier/XpbdSoftBodyCloth" );
	}
};

enum class XpbdStretchDirection : uint8_t {
	Warp = 0u,
	Weft = 1u,
	Shear = 2u,
	Structural = 3u,
};

// 20-byte stretch / warp / weft / shear constraint (< 24 B!).
struct XpbdStretchConstraint {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	float restLengthM = 0.01f;
	float compliance = 0.f;		  // Exact physical compliance alpha = 1 / k = L0 / (E * A) [m/N]
	uint16_t tearStrainFp16 = 0u; // 0 = untearable; > 0 = max tensile strain (L - L0) / L0
	uint16_t flagsAndDir = 1u;	  // bit 0: active, bits 1..2: XpbdStretchDirection, bits 3..15: groupId
};
static_assert( sizeof( XpbdStretchConstraint ) == 20, "XpbdStretchConstraint <= 24 B" );

// 24-byte exact dihedral bending constraint (hinge edge i0-i1, tips i2 & i3).
struct XpbdBendConstraint {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	uint32_t i2 = 0u;
	uint32_t i3 = 0u;
	float compliance = 0.f;		// alpha = 1 / k_bend [rad^2 / (N*m)]
	int16_t restAngleSnorm = 0; // [-pi, +pi] encoded in [-32767, +32767]
	uint16_t flags = 1u;		// bit 0: active
};
static_assert( sizeof( XpbdBendConstraint ) == 24, "XpbdBendConstraint <= 24 B" );

// 24-byte Cosserat rod stretch + shear constraint (Kugelstadt & Schömer 2016).
struct XpbdRodStretchShear {
	uint32_t p0 = 0u;
	uint32_t p1 = 0u;
	uint32_t elemIdx = 0u;
	float restLengthM = 0.02f;
	float stretchCompliance = 0.f; // alpha_stretch = L0 / (E * A)
	float shearCompliance = 0.f;   // alpha_shear = L0 / (G * A)
};
static_assert( sizeof( XpbdRodStretchShear ) == 24, "XpbdRodStretchShear <= 24 B" );

// 24-byte Cosserat rod Darboux-vector bend + twist constraint (Kugelstadt & Schömer 2016).
struct XpbdRodBendTwist {
	uint32_t e0 = 0u;
	uint32_t e1 = 0u;
	float bendCompliance = 0.f;	 // alpha_bend = 1 / (E * I * L_bar)
	float twistCompliance = 0.f; // alpha_twist = 1 / (G * J * L_bar)
	uint16_t avgLengthFp16 = 0u;
	uint16_t restDarbouxXFp16 = 0u;
	uint16_t restDarbouxYFp16 = 0u;
	uint16_t restDarbouxZFp16 = 0u;
};
static_assert( sizeof( XpbdRodBendTwist ) == 24, "XpbdRodBendTwist <= 24 B" );

// Active Hill-type biomechanical muscle-tendon unit (48 B).
struct XpbdHillMuscle {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	uint32_t bellyParticle = 0xFFFFFFFFu; // Optional radial-bulging soft-tissue belly vertex
	uint32_t bellyAxisRef = 0xFFFFFFFFu;  // Optional bone/spine vertex for bulge outward vector
	float optimalLengthM = 0.25f;		  // L0: optimal sarcomere fiber length
	float tendonSlackM = 0.05f;			  // Lt: passive series tendon slack length
	float maxIsometricForceN = 450.f;	  // F_max (N)
	float maxShorteningVelMps = 2.5f;	  // v_max (~10 * L0 / s)
	float pennationCos = 1.f;			  // cos(phi_p)
	float passiveStiffnessScale = 1.f;	  // Passive elastic collagen/titin scaling
	float activation01 = 0.f;			  // Live neural drive a in [0, 1]
	float restBellyRadiusM = 0.04f;		  // Transverse radius at L = L0 for volume-preserving bulge
};
static_assert( sizeof( XpbdHillMuscle ) == 48, "XpbdHillMuscle ABI" );

struct XpbdColliderSphere {
	XpbdVec3 centerM{ 0.f, 0.f, 0.f };
	float radiusM = 0.1f;
	float friction = 0.4f;
};

enum class XpbdChamberMedium : uint8_t {
	PneumaticGas = 0u,
	HydraulicLiquid = 1u,
};

struct XpbdPressureChamberDesc {
	XpbdChamberMedium medium = XpbdChamberMedium::PneumaticGas;
	float ambientPressurePa = 101325.f;
	float initialPressurePa = 202650.f;
	float adiabaticGamma = 1.4f;
	float bulkModulusPa = 2.15e9f;
	float fluidDensityKgM3 = 1.225f;
	float wallThicknessM = 0.003f;
	float ruptureStressPa = 5.0e6f;
	float defaultOrificeAreaM2 = 2.5e-4f;
	float dischargeCoeffCd = 0.62f;
	float volumeCompliance = 0.f;
};

struct XpbdPressureChamberState {
	uint32_t triOffset = 0u;
	uint32_t triCount = 0u;
	uint32_t vertOffset = 0u;
	uint32_t vertCount = 0u;
	XpbdChamberMedium medium = XpbdChamberMedium::PneumaticGas;
	bool ruptured = false;
	uint32_t orificeTriLocal = 0u;
	float restVolumeM3 = 0.001f;
	float currentVolumeM3 = 0.001f;
	float ambientPressurePa = 101325.f;
	float restPressurePa = 202650.f;
	float currentPressurePa = 202650.f;
	float adiabaticGamma = 1.4f;
	float bulkModulusPa = 2.15e9f;
	float fluidDensityKgM3 = 1.225f;
	float remainingMassFrac01 = 1.f;
	float wallThicknessM = 0.003f;
	float wallStressPa = 0.f;
	float ruptureStressPa = 5.0e6f;
	float defaultOrificeAreaM2 = 2.5e-4f;
	float orificeAreaM2 = 0.f;
	float dischargeCoeffCd = 0.62f;
	float volumeCompliance = 0.f;
	XpbdVec3 lastJetOriginM{ 0.f, 0.f, 0.f };
	XpbdVec3 lastJetDirUnit{ 0.f, 0.f, 1.f };
	float lastJetExitSpeedMps = 0.f;
	float lastJetMassFlowKgS = 0.f;
	float lastJetThrustN = 0.f;
};

struct XpbdOrificeJetEvent {
	uint32_t chamberId = 0u;
	XpbdVec3 originM{ 0.f, 0.f, 0.f };
	XpbdVec3 jetDirUnit{ 0.f, 0.f, 1.f };
	float exitSpeedMps = 0.f;
	float massFlowKgS = 0.f;
	float thrustForceN = 0.f;
	float overpressurePa = 0.f;
	float fluidDensityKgM3 = 1.225f;
};

struct XpbdMemoryFootprint {
	size_t particleBytes = 0u;
	size_t stretchBytes = 0u;
	size_t bendBytes = 0u;
	size_t rodElementBytes = 0u;
	size_t rodConstraintBytes = 0u;
	size_t muscleBytes = 0u;
	size_t colorMetadataBytes = 0u;
	size_t totalBytes = 0u;
	float bytesPerParticle = 0.f;
	float bytesPerConstraint = 0.f;
};

namespace xpbd_detail {

inline uint16_t f32ToHalf( float x ) noexcept {
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = int32_t( ( bits >> 23u ) & 0xFFu ) - 127;
	const uint32_t mant = bits & 0x007FFFFFu;
	if ( exp == 128 )
		return uint16_t( sign | 0x7C00u | ( mant ? 0x0200u : 0u ) );
	if ( exp > 15 )
		return uint16_t( sign | 0x7BFFu );
	if ( exp < -25 )
		return uint16_t( sign );
	if ( exp < -14 ) {
		const uint32_t fullMant = 0x00800000u | mant;
		const uint32_t shift = uint32_t( -1 - exp );
		const uint32_t roundBias = ( ( 1u << ( shift - 1u ) ) - 1u ) + ( ( fullMant >> shift ) & 1u );
		return uint16_t( sign | ( ( fullMant + roundBias ) >> shift ) );
	}
	const uint32_t roundBias = 0x00000FFFu + ( ( mant >> 13u ) & 1u );
	const uint32_t rounded = ( uint32_t( exp + 15 ) << 10u ) + ( ( mant + roundBias ) >> 13u );
	if ( rounded >= 0x7C00u )
		return uint16_t( sign | 0x7BFFu );
	return uint16_t( sign | rounded );
}

inline float halfToF32( uint16_t h ) noexcept {
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant != 0u ) {
			const float v = std::ldexp( float( mant ), -24 );
			return sign ? -v : v;
		}
		bits = sign;
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}

inline XpbdQuat quatMul( XpbdQuat a, XpbdQuat b ) noexcept {
	// (x, y, z, w) Hamilton product
	return XpbdQuat{
		a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
		a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
		a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
	};
}

inline XpbdQuat quatConj( XpbdQuat q ) noexcept {
	return XpbdQuat{ -q.x, -q.y, -q.z, q.w };
}

inline XpbdQuat quatNormalize( XpbdQuat q ) noexcept {
	const float len2 = simd_dot( q, q );
	if ( len2 <= 1.e-20f )
		return XpbdQuat{ 0.f, 0.f, 0.f, 1.f };
	return q * ( 1.f / std::sqrt( len2 ) );
}

inline XpbdVec3 quatRotateZ( XpbdQuat q ) noexcept {
	// Material tangent director d3 = R(q) * e3 = (2(xz + wy), 2(yz - wx), 1 - 2(x^2 + y^2))
	return XpbdVec3{
		2.f * ( q.x * q.z + q.w * q.y ),
		2.f * ( q.y * q.z - q.w * q.x ),
		1.f - 2.f * ( q.x * q.x + q.y * q.y ),
	};
}

inline XpbdQuat quatFromDirZ( XpbdVec3 dir ) noexcept {
	const float len = simd_length( dir );
	if ( len <= 1.e-8f )
		return XpbdQuat{ 0.f, 0.f, 0.f, 1.f };
	const XpbdVec3 d = dir / len;
	const float c = d.z;
	if ( c > 0.99999f )
		return XpbdQuat{ 0.f, 0.f, 0.f, 1.f };
	if ( c < -0.99999f )
		return XpbdQuat{ 1.f, 0.f, 0.f, 0.f };
	const XpbdVec3 axis = simd_cross( XpbdVec3{ 0.f, 0.f, 1.f }, d );
	return quatNormalize( XpbdQuat{ axis.x, axis.y, axis.z, 1.f + c } );
}

inline float evalHillForceLength( float normLen, float width ) noexcept {
	const float d = ( normLen - 1.f ) / std::max( 0.05f, width );
	return std::exp( -( d * d ) );
}

inline float evalHillForceVelocity( float normVel, float kShort, float fEccMax, float kEcc ) noexcept {
	if ( normVel <= 0.f ) {
		// Concentric shortening (Hill hyperbola): hits 0 at normVel = -1, 1.0 at isometric normVel = 0.
		if ( normVel <= -1.f )
			return 0.f;
		const float denom = 1.f - normVel / std::max( 0.05f, kShort );
		return std::max( 0.f, ( 1.f + normVel ) / std::max( 1.e-4f, denom ) );
	}
	// Eccentric lengthening force enhancement asymptotically approaching fEccMax (~1.4x).
	const float r = normVel / std::max( 0.02f, kEcc );
	return ( 1.f + fEccMax * r ) / ( 1.f + r );
}

inline float evalHillPassiveElastic( float normLen, float kExp, float maxStrain, float scale ) noexcept {
	if ( normLen <= 1.f )
		return 0.f;
	const float s = std::min( normLen - 1.f, maxStrain * 2.5f );
	const float denom = std::max( 1.e-4f, std::exp( kExp * maxStrain ) - 1.f );
	return scale * ( std::exp( kExp * s ) - 1.f ) / denom;
}

} // namespace xpbd_detail

// Exact physical XPBD axial compliance alpha = L0 / (E * A) [m/N].
[[nodiscard]] inline float xpbdAxialCompliance( float youngsModulusPa, float crossSectionAreaM2,
												float restLengthM ) noexcept {
	const float denom = std::max( 1.e-12f, youngsModulusPa * crossSectionAreaM2 );
	return std::max( 0.f, restLengthM / denom );
}

// Compute exact Hill-type active + passive muscle tension (Newtons) for verification & live telemetry.
[[nodiscard]] inline float evaluateHillMuscleForceN( const XpbdHillMuscle& m, float currentLengthM,
													 float lengtheningVelMps,
													 const XpbdSoftBodyClothConfig& cfg ) noexcept {
	const float denomL = std::max( 1.e-4f, m.optimalLengthM * std::max( 0.2f, m.pennationCos ) );
	const float normLen = std::max( 0.1f, ( currentLengthM - m.tendonSlackM ) / denomL );
	const float normVel = lengtheningVelMps / std::max( 1.e-3f, m.maxShorteningVelMps );
	const float fL = xpbd_detail::evalHillForceLength( normLen, cfg.hillForceLengthWidth );
	const float fV = xpbd_detail::evalHillForceVelocity( normVel, cfg.hillShorteningShape,
														 cfg.hillEccentricMaxScale, cfg.hillEccentricShape );
	const float fPe = xpbd_detail::evalHillPassiveElastic( normLen, cfg.hillPassiveExpShape,
														   cfg.hillPassiveMaxStrain, m.passiveStiffnessScale );
	const float active = std::clamp( m.activation01, 0.f, 1.f ) * fL * fV;
	return m.maxIsometricForceN * ( active + fPe ) * std::max( 0.2f, m.pennationCos );
}

// ===========================================================================
// XpbdSoftBodyClothSolver — Unified 18-Core Sub-Stepped XPBD Solver
// ===========================================================================
class XpbdSoftBodyClothSolver {
public:
	static constexpr uint32_t kMaxColorWaves = 64u;

private:
	XpbdSoftBodyClothConfig cfg_{};

	// Ultra-lean SoA particle storage: 44 bytes/particle (< 48 B/particle!).
	std::vector<float> posX_{};
	std::vector<float> posY_{};
	std::vector<float> posZ_{};
	std::vector<float> prevX_{};
	std::vector<float> prevY_{};
	std::vector<float> prevZ_{};
	std::vector<float> velX_{};
	std::vector<float> velY_{};
	std::vector<float> velZ_{};
	std::vector<float> invMass_{};
	// Low 16 bits = wetness unorm16 (0..65535 -> 0..1), high 16 bits = dry invMass (FP16).
	std::vector<uint32_t> packedWetDry_{};

	// Cosserat rod orientation elements (SoA).
	std::vector<XpbdQuat> rodQuat_{};
	std::vector<XpbdQuat> rodPrevQuat_{};
	std::vector<XpbdVec3> rodAngVel_{};
	std::vector<float> rodInvInertia_{};

	// Constraints stored contiguously in graph-colored wave order!
	std::vector<XpbdStretchConstraint> stretch_{};
	std::vector<XpbdBendConstraint> bend_{};
	std::vector<XpbdRodStretchShear> rodSS_{};
	std::vector<XpbdRodBendTwist> rodBT_{};
	std::vector<XpbdHillMuscle> muscles_{};
	std::vector<uint32_t> muscleIdToSlot_{};
	std::vector<uint32_t> slotToMuscleId_{};

	// Optional Lagrange multiplier scratch (allocated ONLY if solverIterations > 1).
	std::vector<float> stretchLambda_{};
	std::vector<float> bendLambda_{};

	// Precomputed contiguous color wave slices (zero heap allocs during step!).
	struct ColorPartition {
		uint32_t numColors = 0u;
		std::vector<uint32_t> offsets{};
		std::vector<uint32_t> counts{};
	};
	ColorPartition stretchColors_{};
	ColorPartition bendColors_{};
	ColorPartition rodSSColors_{};
	ColorPartition rodBTColors_{};
	ColorPartition muscleColors_{};

	// Union-Find connected-component simulation islands for barrier-free 18-core L1/L2-local execution!
	struct SimIsland {
		uint32_t pOffset = 0u, pCount = 0u;
		uint32_t eOffset = 0u, eCount = 0u;
		uint32_t sOffset = 0u, sCount = 0u;
		uint32_t bOffset = 0u, bCount = 0u;
		uint32_t rsOffset = 0u, rsCount = 0u;
		uint32_t rbOffset = 0u, rbCount = 0u;
		uint32_t mOffset = 0u, mCount = 0u;
		uint32_t cOffset = 0u, cCount = 0u;
		uint32_t workScore = 0u;
	};
	std::vector<SimIsland> islands_{};
	std::vector<uint32_t> islandParticleIds_{};
	std::vector<uint32_t> islandElemIds_{};
	bool useMultiIslandPath_ = false;

	// Multi-chamber pneumatic / hydraulic pressure vessels & rupture Bernoulli orifice jets (0 B when unused!).
	std::vector<XpbdPressureChamberState> chambers_{};
	std::vector<std::array<uint32_t, 3>> chamberTris_{};
	std::vector<uint32_t> chamberUniqueVerts_{};
	std::vector<uint32_t> chamberIdToSlot_{};
	std::vector<uint32_t> slotToChamberId_{};
	std::vector<float> chamberGradX_{};
	std::vector<float> chamberGradY_{};
	std::vector<float> chamberGradZ_{};
	std::vector<XpbdOrificeJetEvent> orificeJets_{};

	// Pre-allocated collider list (no steady-state allocations).
	std::vector<XpbdColliderSphere> colliders_{};

	// Reusable per-step tear telemetry counter (atomic-free: written only inside disjoint waves or post-pass).
	uint32_t tornEdgeCount_ = 0u;
	float wetMassUptakeRatio_ = 1.65f;
	bool hasTearableStretch_ = false;
	bool topologyFinalized_ = false;

	// Greedy deterministic graph coloring producing contiguous wave slices with 0 shared vertices/elements!
	template <class ConstraintT, class GetNodesFn>
	static void colorAndReorder( std::vector<ConstraintT>& items, size_t maxNodeCount, ColorPartition& outPart,
								 GetNodesFn&& getNodes ) {
		outPart.numColors = 0u;
		outPart.offsets.clear();
		outPart.counts.clear();
		const size_t n = items.size();
		if ( n == 0u )
			return;

		// Fast-path word 0 covers colors 0..63 in O(1); overflow words allocated lazily only if degree >= 64.
		std::vector<uint64_t> nodeUsedMask( maxNodeCount, 0ull );
		std::vector<std::vector<uint64_t>> nodeExtraMasks{};
		std::vector<uint32_t> assignedColor( n, 0u );
		uint32_t maxColor = 0u;

		for ( size_t i = 0u; i < n; ++i ) {
			uint32_t nodes[4]{ 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu };
			const uint32_t k = getNodes( items[i], nodes );
			uint64_t forbidden = 0ull;
			for ( uint32_t j = 0u; j < k; ++j ) {
				if ( nodes[j] < maxNodeCount )
					forbidden |= nodeUsedMask[nodes[j]];
			}
			uint32_t color = 0u;
			const uint64_t avail = ~forbidden;
			if ( avail != 0ull ) {
				color = static_cast<uint32_t>( std::countr_zero( avail ) );
				const uint64_t bit = uint64_t( 1ull ) << color;
				for ( uint32_t j = 0u; j < k; ++j ) {
					if ( nodes[j] < maxNodeCount )
						nodeUsedMask[nodes[j]] |= bit;
				}
			} else {
				if ( nodeExtraMasks.empty() )
					nodeExtraMasks.resize( maxNodeCount );
				for ( uint32_t word = 1u;; ++word ) {
					const size_t exIdx = size_t( word - 1u );
					uint64_t exForbidden = 0ull;
					for ( uint32_t j = 0u; j < k; ++j ) {
						if ( nodes[j] < maxNodeCount && exIdx < nodeExtraMasks[nodes[j]].size() )
							exForbidden |= nodeExtraMasks[nodes[j]][exIdx];
					}
					const uint64_t exAvail = ~exForbidden;
					if ( exAvail != 0ull ) {
						const uint32_t bitIdx = static_cast<uint32_t>( std::countr_zero( exAvail ) );
						color = ( word << 6u ) + bitIdx;
						const uint64_t bit = uint64_t( 1ull ) << bitIdx;
						for ( uint32_t j = 0u; j < k; ++j ) {
							if ( nodes[j] < maxNodeCount ) {
								auto& extra = nodeExtraMasks[nodes[j]];
								if ( extra.size() <= exIdx )
									extra.resize( exIdx + 1u, 0ull );
								extra[exIdx] |= bit;
							}
						}
						break;
					}
				}
			}
			assignedColor[i] = color;
			if ( color > maxColor )
				maxColor = color;
		}

		outPart.numColors = maxColor + 1u;
		outPart.counts.assign( outPart.numColors, 0u );
		outPart.offsets.assign( outPart.numColors + 1u, 0u );
		for ( size_t i = 0u; i < n; ++i )
			++outPart.counts[assignedColor[i]];

		uint32_t acc = 0u;
		for ( uint32_t c = 0u; c < outPart.numColors; ++c ) {
			outPart.offsets[c] = acc;
			acc += outPart.counts[c];
		}
		outPart.offsets[outPart.numColors] = acc;

		std::vector<ConstraintT> reordered( n );
		std::vector<uint32_t> cursor( outPart.offsets.begin(), outPart.offsets.begin() + outPart.numColors );
		for ( size_t i = 0u; i < n; ++i )
			reordered[cursor[assignedColor[i]]++] = items[i];
		items.swap( reordered );
	}

	inline void solveStretchOne( uint32_t idx, float invH2, float* lambdaArr ) noexcept {
		XpbdStretchConstraint& c = stretch_[idx];
		if ( ( c.flagsAndDir & 1u ) == 0u )
			return;
		const uint32_t i0 = c.i0;
		const uint32_t i1 = c.i1;
		const float w0 = invMass_[i0];
		const float w1 = invMass_[i1];
		const float wSum = w0 + w1;
		if ( wSum <= 0.f )
			return;

		const float dx = posX_[i1] - posX_[i0];
		const float dy = posY_[i1] - posY_[i0];
		const float dz = posZ_[i1] - posZ_[i0];
		const float len2 = dx * dx + dy * dy + dz * dz;
		if ( len2 <= 1.e-16f )
			return;
		const float len = std::sqrt( len2 );

		const auto change =
			XpbdDistance::project( { dx, dy, dz }, len, c.restLengthM, w0, w1, c.compliance * invH2,
								   lambdaArr ? lambdaArr + idx : nullptr );
		if ( w0 > 0.f ) {
			posX_[i0] += change.first.x;
			posY_[i0] += change.first.y;
			posZ_[i0] += change.first.z;
		}
		if ( w1 > 0.f ) {
			posX_[i1] += change.second.x;
			posY_[i1] += change.second.y;
			posZ_[i1] += change.second.z;
		}
	}

	// Post-solve tear fracture check evaluated on true projected tensile strain (step-rate independent;
	// never driven by pre-solve dt^2 inertial overshoot).
	inline void evaluateStretchTearOne( uint32_t idx ) noexcept {
		XpbdStretchConstraint& c = stretch_[idx];
		if ( ( c.flagsAndDir & 1u ) == 0u || c.tearStrainFp16 == 0u )
			return;
		const uint32_t i0 = c.i0;
		const uint32_t i1 = c.i1;
		if ( invMass_[i0] + invMass_[i1] <= 0.f )
			return;
		const float dx = posX_[i1] - posX_[i0];
		const float dy = posY_[i1] - posY_[i0];
		const float dz = posZ_[i1] - posZ_[i0];
		const float len2 = dx * dx + dy * dy + dz * dz;
		if ( len2 <= 1.e-16f )
			return;
		const float len = std::sqrt( len2 );
		const float maxStrain = xpbd_detail::halfToF32( c.tearStrainFp16 );
		const float strain = ( len - c.restLengthM ) / std::max( 1.e-5f, c.restLengthM );
		if ( strain > maxStrain ) {
			c.flagsAndDir &= uint16_t( ~1u );
		}
	}

	inline void solveBendOne( uint32_t idx, float invH2, float* lambdaArr ) noexcept {
		const XpbdBendConstraint& c = bend_[idx];
		if ( ( c.flags & 1u ) == 0u )
			return;
		const uint32_t i0 = c.i0;
		const uint32_t i1 = c.i1;
		const uint32_t i2 = c.i2;
		const uint32_t i3 = c.i3;
		const float w0 = invMass_[i0];
		const float w1 = invMass_[i1];
		const float w2 = invMass_[i2];
		const float w3 = invMass_[i3];
		if ( w0 + w1 + w2 + w3 <= 0.f )
			return;

		const XpbdVec3 p0{ posX_[i0], posY_[i0], posZ_[i0] };
		const XpbdVec3 p1{ posX_[i1], posY_[i1], posZ_[i1] };
		const XpbdVec3 p2{ posX_[i2], posY_[i2], posZ_[i2] };
		const XpbdVec3 p3{ posX_[i3], posY_[i3], posZ_[i3] };

		const XpbdVec3 e = p1 - p0;
		const float eLen = simd_length( e );
		if ( eLen <= 1.e-6f )
			return;
		const XpbdVec3 eHat = e / eLen;

		const XpbdVec3 a1 = p2 - p0;
		const XpbdVec3 a2 = p3 - p0;
		const XpbdVec3 n1 = simd_cross( e, a1 );
		const XpbdVec3 n2 = simd_cross( a2, e );
		const float n1Len2 = simd_dot( n1, n1 );
		const float n2Len2 = simd_dot( n2, n2 );
		if ( n1Len2 <= 1.e-12f || n2Len2 <= 1.e-12f )
			return;

		const XpbdVec3 n1Hat = n1 / std::sqrt( n1Len2 );
		const XpbdVec3 n2Hat = n2 / std::sqrt( n2Len2 );

		const float cosTheta = std::clamp( simd_dot( n1Hat, n2Hat ), -1.f, 1.f );
		const float sinTheta = simd_dot( simd_cross( n2Hat, n1Hat ), eHat );
		const float theta = std::atan2( sinTheta, cosTheta );
		const float restTheta = float( c.restAngleSnorm ) * ( 3.14159265f / 32767.f );
		float C = theta - restTheta;
		if ( C > 3.14159265f )
			C -= 6.2831853f;
		if ( C < -3.14159265f )
			C += 6.2831853f;

		// Exact Bridson/Müller momentum- and angular-momentum-conserving dihedral gradients.
		const XpbdVec3 g2 = n1 * ( eLen / n1Len2 );
		const XpbdVec3 g3 = n2 * ( eLen / n2Len2 );
		const float b1 = simd_dot( a1, eHat ) / eLen;
		const float b2 = simd_dot( a2, eHat ) / eLen;
		const XpbdVec3 g1 = -( g2 * b1 + g3 * b2 );
		const XpbdVec3 g0 = -( g2 * ( 1.f - b1 ) + g3 * ( 1.f - b2 ) );

		// Wetness softens bending stiffness realistically.
		const float wet01 = 0.25f * ( wetnessAt( i0 ) + wetnessAt( i1 ) + wetnessAt( i2 ) + wetnessAt( i3 ) );
		const float effCompliance = c.compliance * ( 1.f + cfg_.wetBendingSoftenGain * wet01 );
		const float alphaTilde = effCompliance * invH2;

		const float denom = w0 * simd_dot( g0, g0 ) + w1 * simd_dot( g1, g1 ) + w2 * simd_dot( g2, g2 ) +
							w3 * simd_dot( g3, g3 ) + alphaTilde;
		if ( denom <= 1.e-12f )
			return;

		const float prevLam = lambdaArr ? lambdaArr[idx] : 0.f;
		const float dLambda = ( -C - alphaTilde * prevLam ) / denom;
		if ( lambdaArr )
			lambdaArr[idx] = prevLam + dLambda;

		if ( w0 > 0.f ) {
			const XpbdVec3 dp = g0 * ( w0 * dLambda );
			posX_[i0] += dp.x;
			posY_[i0] += dp.y;
			posZ_[i0] += dp.z;
		}
		if ( w1 > 0.f ) {
			const XpbdVec3 dp = g1 * ( w1 * dLambda );
			posX_[i1] += dp.x;
			posY_[i1] += dp.y;
			posZ_[i1] += dp.z;
		}
		if ( w2 > 0.f ) {
			const XpbdVec3 dp = g2 * ( w2 * dLambda );
			posX_[i2] += dp.x;
			posY_[i2] += dp.y;
			posZ_[i2] += dp.z;
		}
		if ( w3 > 0.f ) {
			const XpbdVec3 dp = g3 * ( w3 * dLambda );
			posX_[i3] += dp.x;
			posY_[i3] += dp.y;
			posZ_[i3] += dp.z;
		}
	}

	// Cosserat Stretch + Shear constraint (Kugelstadt & Schömer 2016, decomposed into axial & shear).
	inline void solveRodStretchShearOne( uint32_t idx, float invH2 ) noexcept {
		const XpbdRodStretchShear& c = rodSS_[idx];
		const float w0 = invMass_[c.p0];
		const float w1 = invMass_[c.p1];
		const float wq = rodInvInertia_[c.elemIdx];
		if ( w0 + w1 + wq <= 0.f )
			return;

		const float invL = 1.f / std::max( 1.e-5f, c.restLengthM );
		const XpbdVec3 p0{ posX_[c.p0], posY_[c.p0], posZ_[c.p0] };
		const XpbdVec3 p1{ posX_[c.p1], posY_[c.p1], posZ_[c.p1] };
		const XpbdQuat q = rodQuat_[c.elemIdx];
		const XpbdVec3 d3 = xpbd_detail::quatRotateZ( q );

		const XpbdVec3 C = ( p1 - p0 ) * invL - d3;
		const float wPos = ( w0 + w1 ) * ( invL * invL );

		// Decompose into axial stretch (parallel to d3) and transverse shear (perpendicular to d3).
		const float cPar = simd_dot( C, d3 );
		const XpbdVec3 cPerp = C - d3 * cPar;

		const float alphaStretch = c.stretchCompliance * invH2;
		const float alphaShear = c.shearCompliance * invH2;
		const float dLamPar = ( wPos + alphaStretch > 1.e-12f ) ? ( -cPar / ( wPos + alphaStretch ) ) : 0.f;
		const XpbdVec3 dLamPerp = ( wPos + wq + alphaShear > 1.e-12f ) ? ( -cPerp / ( wPos + wq + alphaShear ) )
																	   : XpbdVec3{ 0.f, 0.f, 0.f };
		const XpbdVec3 dLam = d3 * dLamPar + dLamPerp;

		if ( w0 > 0.f ) {
			const XpbdVec3 dp = dLam * ( -w0 * invL );
			posX_[c.p0] += dp.x;
			posY_[c.p0] += dp.y;
			posZ_[c.p0] += dp.z;
		}
		if ( w1 > 0.f ) {
			const XpbdVec3 dp = dLam * ( w1 * invL );
			posX_[c.p1] += dp.x;
			posY_[c.p1] += dp.y;
			posZ_[c.p1] += dp.z;
		}
		if ( wq > 0.f ) {
			// Exact infinitesimal world rotation dTheta = -wq * (d3 x dLamPerp).
			const XpbdVec3 dTheta = -simd_cross( d3, dLamPerp ) * wq;
			const XpbdQuat dq = xpbd_detail::quatMul( XpbdQuat{ dTheta.x, dTheta.y, dTheta.z, 0.f }, q ) * 0.5f;
			rodQuat_[c.elemIdx] = xpbd_detail::quatNormalize( q + dq );
		}
	}

	// Cosserat Darboux-Vector Bend + Twist constraint (Kugelstadt & Schömer 2016).
	inline void solveRodBendTwistOne( uint32_t idx, float invH2 ) noexcept {
		const XpbdRodBendTwist& c = rodBT_[idx];
		const float wq0 = rodInvInertia_[c.e0];
		const float wq1 = rodInvInertia_[c.e1];
		const float wqSum = wq0 + wq1;
		if ( wqSum <= 0.f )
			return;

		const float avgL = std::max( 1.e-4f, xpbd_detail::halfToF32( c.avgLengthFp16 ) );
		const float invL = 1.f / avgL;
		const XpbdQuat q0 = rodQuat_[c.e0];
		const XpbdQuat q1 = rodQuat_[c.e1];

		// Relative quaternion qRel = q0^* * q1 -> canonicalize hemisphere (qRel.w >= 0) so
		// Darboux vector Omega = (2 / avgL) * Im(qRel) always encodes shortest-arc bend & twist!
		XpbdQuat qRel = xpbd_detail::quatMul( xpbd_detail::quatConj( q0 ), q1 );
		if ( qRel.w < 0.f )
			qRel = -qRel;
		const XpbdVec3 omega0{ xpbd_detail::halfToF32( c.restDarbouxXFp16 ),
							   xpbd_detail::halfToF32( c.restDarbouxYFp16 ),
							   xpbd_detail::halfToF32( c.restDarbouxZFp16 ) };

		const XpbdVec3 omegaPos = XpbdVec3{ qRel.x, qRel.y, qRel.z } * ( 2.f * invL );
		const XpbdVec3 diffPos = omegaPos - omega0;
		const XpbdVec3 diffNeg = ( -omegaPos ) - omega0;
		XpbdVec3 C = diffPos;
		if ( simd_dot( diffNeg, diffNeg ) + 1.e-6f < simd_dot( diffPos, diffPos ) ) {
			C = diffNeg;
			qRel = -qRel;
		}

		// Axis-wise XPBD solve: components 0,1 = bend (EI), component 2 = torsional twist (GJ)!
		const float wDiag = wqSum * ( invL * invL );
		const float aBend = c.bendCompliance * invH2;
		const float aTwist = c.twistCompliance * invH2;

		const XpbdVec3 dLam{
			-C.x / std::max( 1.e-12f, wDiag + aBend ),
			-C.y / std::max( 1.e-12f, wDiag + aBend ),
			-C.z / std::max( 1.e-12f, wDiag + aTwist ),
		};
		const XpbdVec3 u = dLam * invL;

		if ( wq0 > 0.f ) {
			const XpbdQuat dq0 = xpbd_detail::quatMul( q0, XpbdQuat{ u.x, u.y, u.z, 0.f } ) * ( -0.5f * wq0 );
			rodQuat_[c.e0] = xpbd_detail::quatNormalize( q0 + dq0 );
		}
		if ( wq1 > 0.f ) {
			const XpbdQuat dq1 = xpbd_detail::quatMul( q1, XpbdQuat{ u.x, u.y, u.z, 0.f } ) * ( 0.5f * wq1 );
			rodQuat_[c.e1] = xpbd_detail::quatNormalize( q1 + dq1 );
		}
	}

	// Active Hill-Type Biomechanical Muscle-Tendon + Volume-Preserving Belly Bulge.
	inline void solveHillMuscleOne( uint32_t idx, float h ) noexcept {
		const XpbdHillMuscle& m = muscles_[idx];
		const float w0 = invMass_[m.i0];
		const float w1 = invMass_[m.i1];
		const float wSum = w0 + w1;
		if ( wSum <= 0.f )
			return;

		const XpbdVec3 p0{ posX_[m.i0], posY_[m.i0], posZ_[m.i0] };
		const XpbdVec3 p1{ posX_[m.i1], posY_[m.i1], posZ_[m.i1] };
		const XpbdVec3 d = p1 - p0;
		const float len = simd_length( d );
		if ( len <= 1.e-6f )
			return;
		const XpbdVec3 dir = d / len;

		// Instantaneous lengthening velocity along muscle axis.
		const XpbdVec3 v0{ velX_[m.i0], velY_[m.i0], velZ_[m.i0] };
		const XpbdVec3 v1{ velX_[m.i1], velY_[m.i1], velZ_[m.i1] };
		const float vLen = simd_dot( v1 - v0, dir );

		const float forceN = evaluateHillMuscleForceN( m, len, vLen, cfg_ );
		// Convert contractile tension force into position-level XPBD impulse dp = w * F * h^2,
		// clamped so contraction never overshoots minimum sarcomere shortening (0.45 * L0 + Lt).
		const float minLen = m.tendonSlackM + 0.45f * m.optimalLengthM;
		const float rawContract = forceN * ( h * h ) * wSum;
		const float maxContract = std::max( 0.f, len - minLen );
		const float dContract = std::min( rawContract, maxContract );
		const float scale = dContract / wSum;

		if ( w0 > 0.f ) {
			const XpbdVec3 dp = dir * ( w0 * scale );
			posX_[m.i0] += dp.x;
			posY_[m.i0] += dp.y;
			posZ_[m.i0] += dp.z;
		}
		if ( w1 > 0.f ) {
			const XpbdVec3 dp = dir * ( -w1 * scale );
			posX_[m.i1] += dp.x;
			posY_[m.i1] += dp.y;
			posZ_[m.i1] += dp.z;
		}

		// Volume-preserving radial soft-tissue bulge (A * L = const => r_target = r0 / sqrt(L / L0)).
		if ( m.bellyParticle < posX_.size() && m.bellyAxisRef < posX_.size() &&
			 invMass_[m.bellyParticle] > 0.f ) {
			const float normL =
				std::clamp( ( len - m.tendonSlackM ) / std::max( 1.e-4f, m.optimalLengthM ), 0.55f, 1.5f );
			const float targetR = m.restBellyRadiusM * ( 1.f + ( ( 1.f / std::sqrt( normL ) ) - 1.f ) *
																   cfg_.stylizeMuscleBulgeGain );
			const XpbdVec3 pb{ posX_[m.bellyParticle], posY_[m.bellyParticle], posZ_[m.bellyParticle] };
			const XpbdVec3 pa{ posX_[m.bellyAxisRef], posY_[m.bellyAxisRef], posZ_[m.bellyAxisRef] };
			const XpbdVec3 rad = pb - pa;
			const float rCur = simd_length( rad );
			if ( rCur > 1.e-5f ) {
				const XpbdVec3 rHat = rad / rCur;
				const float corr = ( targetR - rCur ) * 0.35f;
				posX_[m.bellyParticle] += rHat.x * corr;
				posY_[m.bellyParticle] += rHat.y * corr;
				posZ_[m.bellyParticle] += rHat.z * corr;
			}
		}
	}

	// Solve one independent pneumatic / hydraulic pressure chamber + wall-stress rupture & Bernoulli jet.
	// Deterministic, 0 heap allocations, touches only vertices in this chamber's unique vertex slice.
	inline void solvePressureChamberOne( uint32_t slot, float h, bool recordJetSlot ) noexcept {
		XpbdPressureChamberState& ch = chambers_[slot];
		if ( ch.triCount == 0u || ch.vertCount == 0u ) {
			return;
		}
		// Compute translation-invariant chamber centroid.
		double cx = 0.0, cy = 0.0, cz = 0.0;
		for ( uint32_t k = 0u; k < ch.vertCount; ++k ) {
			const uint32_t vi = chamberUniqueVerts_[ch.vertOffset + k];
			cx += double( posX_[vi] );
			cy += double( posY_[vi] );
			cz += double( posZ_[vi] );
			chamberGradX_[vi] = 0.f;
			chamberGradY_[vi] = 0.f;
			chamberGradZ_[vi] = 0.f;
		}
		const double invV = 1.0 / double( ch.vertCount );
		const float cxf = float( cx * invV );
		const float cyf = float( cy * invV );
		const float czf = float( cz * invV );

		// Accumulate enclosed signed volume V and exact vertex gradients dV/dp_i = (1/3) sum A_t.
		double vol6 = 0.0;
		float maxTriArea = 0.f;
		uint32_t maxTriLocal = 0u;
		for ( uint32_t t = 0u; t < ch.triCount; ++t ) {
			const auto& tri = chamberTris_[ch.triOffset + t];
			const uint32_t ia = tri[0];
			const uint32_t ib = tri[1];
			const uint32_t ic = tri[2];
			const XpbdVec3 a{ posX_[ia] - cxf, posY_[ia] - cyf, posZ_[ia] - czf };
			const XpbdVec3 b{ posX_[ib] - cxf, posY_[ib] - cyf, posZ_[ib] - czf };
			const XpbdVec3 c{ posX_[ic] - cxf, posY_[ic] - cyf, posZ_[ic] - czf };

			const XpbdVec3 bxc = simd_cross( b, c );
			vol6 += double( a.x ) * double( bxc.x ) + double( a.y ) * double( bxc.y ) +
					double( a.z ) * double( bxc.z );

			const XpbdVec3 areaVec = simd_cross( b - a, c - a ) * 0.5f;
			const float area = simd_length( areaVec );
			if ( area > maxTriArea ) {
				maxTriArea = area;
				maxTriLocal = t;
			}
			const XpbdVec3 g = areaVec * ( 1.f / 3.f );
			chamberGradX_[ia] += g.x;
			chamberGradY_[ia] += g.y;
			chamberGradZ_[ia] += g.z;
			chamberGradX_[ib] += g.x;
			chamberGradY_[ib] += g.y;
			chamberGradZ_[ib] += g.z;
			chamberGradX_[ic] += g.x;
			chamberGradY_[ic] += g.y;
			chamberGradZ_[ic] += g.z;
		}

		const float v0 = std::max( 1.e-7f, ch.restVolumeM3 );
		const float volNow = float( vol6 / 6.0 );
		ch.currentVolumeM3 = volNow;
		const float vSafe = std::max( volNow, 0.05f * v0 );
		const float fm = std::clamp( ch.remainingMassFrac01, 0.f, 10.f );

		float curP = ch.ambientPressurePa;
		float rhoEff = std::max( 0.05f, ch.fluidDensityKgM3 );
		float stiffnessDpDv = 0.f;
		if ( ch.medium == XpbdChamberMedium::PneumaticGas ) {
			const float ratio = ( fm * v0 ) / vSafe;
			curP = ( fm > 1.e-6f ) ? ( ch.restPressurePa * std::pow( ratio, ch.adiabaticGamma ) )
								   : ch.ambientPressurePa;
			rhoEff = std::max( 0.02f, ch.fluidDensityKgM3 * ratio );
			stiffnessDpDv = ( ch.adiabaticGamma * std::max( curP, ch.ambientPressurePa ) ) / vSafe;
		} else {
			const float vTarget = std::max( 0.05f * v0, fm * v0 );
			const float compStrain = ( vTarget - volNow ) / v0;
			curP = std::max( ch.ambientPressurePa, ch.restPressurePa + ch.bulkModulusPa * compStrain );
			rhoEff = std::max( 1.f, ch.fluidDensityKgM3 );
			stiffnessDpDv = ch.bulkModulusPa / v0;
		}
		if ( ch.volumeCompliance > 0.f ) {
			stiffnessDpDv = std::min( stiffnessDpDv, 1.f / ch.volumeCompliance );
		}
		ch.currentPressurePa = curP;
		const float overP = curP - ch.ambientPressurePa;

		// Thin-walled vessel hoop stress sigma = dP * R_eff / (2 * t_wall) & auto-rupture check.
		const float rEff = std::cbrt( ( 3.f * vSafe ) / ( 4.f * 3.14159265f ) );
		ch.wallStressPa = std::max( 0.f, overP ) * rEff / std::max( 1.e-5f, 2.f * ch.wallThicknessM );
		if ( !ch.ruptured && ch.ruptureStressPa > 0.f && ch.wallStressPa >= ch.ruptureStressPa ) {
			ch.ruptured = true;
			ch.orificeTriLocal = maxTriLocal;
			ch.orificeAreaM2 = std::max( 1.e-7f, ch.defaultOrificeAreaM2 );
		}

		// Implicit XPBD internal pressure projection: unconditionally stable for both gas & GPa liquids!
		float sumWGrad2 = 0.f;
		float totalDynMass = 0.f;
		for ( uint32_t k = 0u; k < ch.vertCount; ++k ) {
			const uint32_t vi = chamberUniqueVerts_[ch.vertOffset + k];
			const float w = invMass_[vi];
			if ( w > 0.f ) {
				const float gx = chamberGradX_[vi];
				const float gy = chamberGradY_[vi];
				const float gz = chamberGradZ_[vi];
				sumWGrad2 += w * ( gx * gx + gy * gy + gz * gz );
				totalDynMass += 1.f / w;
			}
		}
		const float h2 = h * h;
		if ( sumWGrad2 > 1.e-14f && std::fabs( overP ) > 1.e-3f ) {
			const float denom = 1.f + stiffnessDpDv * h2 * sumWGrad2;
			const float effLambda = ( overP * h2 ) / std::max( 1.e-12f, denom );
			// Cap single-substep displacement to avoid inverting folded membranes on sudden extreme spikes.
			const float maxStepM = std::max( 0.02f, 0.25f * rEff );
			for ( uint32_t k = 0u; k < ch.vertCount; ++k ) {
				const uint32_t vi = chamberUniqueVerts_[ch.vertOffset + k];
				const float w = invMass_[vi];
				if ( w <= 0.f ) {
					continue;
				}
				XpbdVec3 dp{ chamberGradX_[vi] * ( w * effLambda ), chamberGradY_[vi] * ( w * effLambda ),
							 chamberGradZ_[vi] * ( w * effLambda ) };
				const float dpLen = simd_length( dp );
				if ( dpLen > maxStepM ) {
					dp *= ( maxStepM / dpLen );
				}
				posX_[vi] += dp.x;
				posY_[vi] += dp.y;
				posZ_[vi] += dp.z;
			}
		}

		// Directional Bernoulli orifice jet discharge & momentum-conserving thrust recoil!
		ch.lastJetExitSpeedMps = 0.f;
		ch.lastJetMassFlowKgS = 0.f;
		ch.lastJetThrustN = 0.f;
		if ( ch.ruptured && ch.orificeAreaM2 > 0.f && overP > 1.f && ch.remainingMassFrac01 > 1.e-6f ) {
			const uint32_t oIdx = std::min( ch.orificeTriLocal, ch.triCount - 1u );
			const auto& oTri = chamberTris_[ch.triOffset + oIdx];
			const XpbdVec3 pa{ posX_[oTri[0]], posY_[oTri[0]], posZ_[oTri[0]] };
			const XpbdVec3 pb{ posX_[oTri[1]], posY_[oTri[1]], posZ_[oTri[1]] };
			const XpbdVec3 pc{ posX_[oTri[2]], posY_[oTri[2]], posZ_[oTri[2]] };
			const XpbdVec3 centroid = ( pa + pb + pc ) * ( 1.f / 3.f );
			const XpbdVec3 rawN = simd_cross( pb - pa, pc - pa );
			const float nLen = simd_length( rawN );
			const XpbdVec3 jetDir = ( nLen > 1.e-8f ) ? ( rawN / nLen ) : XpbdVec3{ 0.f, 0.f, 1.f };

			// Bernoulli orifice velocity v = Cd * sqrt(2 * dP / rho_eff), capped at exact isentropic throat
			// sonic speed c* = sqrt((2 * gamma / (gamma + 1)) * P / rho_eff) for choked pneumatic gas flow.
			const float cd = std::clamp( ch.dischargeCoeffCd, 0.05f, 0.99f );
			float vJet = cd * std::sqrt( ( 2.f * overP ) / rhoEff );
			if ( ch.medium == XpbdChamberMedium::PneumaticGas ) {
				const float gamma = std::max( 1.0f, ch.adiabaticGamma );
				const float cStar = std::sqrt( ( ( 2.f * gamma ) / ( gamma + 1.f ) ) * ( curP / rhoEff ) );
				vJet = std::min( vJet, cStar );
			}
			const float mDot = rhoEff * ch.orificeAreaM2 * vJet;
			const float thrustN = mDot * vJet; // == m_dot * v_exit (choked-limited for compressible gas)

			const float refMassKg = std::max( 1.e-6f, ch.fluidDensityKgM3 * v0 );
			const float dm = mDot * h;
			ch.remainingMassFrac01 = std::max( 0.f, ch.remainingMassFrac01 - dm / refMassKg );
			ch.lastJetOriginM = centroid;
			ch.lastJetDirUnit = jetDir;
			ch.lastJetExitSpeedMps = vJet;
			ch.lastJetMassFlowKgS = mDot;
			ch.lastJetThrustN = thrustN;

			// Apply exact Newton 3rd-law reaction recoil (-thrustN * jetDir) across dynamic chamber body!
			if ( totalDynMass > 1.e-7f && thrustN > 0.f ) {
				const XpbdVec3 recoilDp = ( -jetDir ) * ( ( thrustN / totalDynMass ) * h2 );
				for ( uint32_t k = 0u; k < ch.vertCount; ++k ) {
					const uint32_t vi = chamberUniqueVerts_[ch.vertOffset + k];
					if ( invMass_[vi] > 0.f ) {
						posX_[vi] += recoilDp.x;
						posY_[vi] += recoilDp.y;
						posZ_[vi] += recoilDp.z;
					}
				}
			}

			if ( recordJetSlot && slot < orificeJets_.size() ) {
				orificeJets_[slot] = XpbdOrificeJetEvent{
					slotToChamberId_[slot], centroid, jetDir, vJet, mDot, thrustN, overP, rhoEff,
				};
			}
		} else if ( recordJetSlot && slot < orificeJets_.size() ) {
			orificeJets_[slot] = XpbdOrificeJetEvent{};
		}
	}

public:
	XpbdSoftBodyClothSolver() = default;
	explicit XpbdSoftBodyClothSolver( const XpbdSoftBodyClothConfig& cfg ) : cfg_( cfg ) { reserve( cfg ); }

	void setConfig( const XpbdSoftBodyClothConfig& cfg ) {
		cfg_ = cfg;
		if ( cfg_.solverIterations > 1u ) {
			stretchLambda_.assign( stretch_.size(), 0.f );
			bendLambda_.assign( bend_.size(), 0.f );
		} else {
			stretchLambda_.clear();
			bendLambda_.clear();
		}
	}
	[[nodiscard]] const XpbdSoftBodyClothConfig& config() const noexcept { return cfg_; }

	void reserve( const XpbdSoftBodyClothConfig& cfg ) {
		const size_t pCap = cfg.maxParticles;
		posX_.reserve( pCap );
		posY_.reserve( pCap );
		posZ_.reserve( pCap );
		prevX_.reserve( pCap );
		prevY_.reserve( pCap );
		prevZ_.reserve( pCap );
		velX_.reserve( pCap );
		velY_.reserve( pCap );
		velZ_.reserve( pCap );
		invMass_.reserve( pCap );
		packedWetDry_.reserve( pCap );
		stretch_.reserve( cfg.maxStretchConstraints );
		bend_.reserve( cfg.maxBendConstraints );
		rodQuat_.reserve( cfg.maxRodElements );
		rodPrevQuat_.reserve( cfg.maxRodElements );
		rodAngVel_.reserve( cfg.maxRodElements );
		rodInvInertia_.reserve( cfg.maxRodElements );
		rodSS_.reserve( cfg.maxRodElements );
		rodBT_.reserve( cfg.maxRodElements );
		muscles_.reserve( cfg.maxHillMuscles );
		muscleIdToSlot_.reserve( cfg.maxHillMuscles );
		slotToMuscleId_.reserve( cfg.maxHillMuscles );
		colliders_.reserve( 64u );
	}

	void clear() noexcept {
		posX_.clear();
		posY_.clear();
		posZ_.clear();
		prevX_.clear();
		prevY_.clear();
		prevZ_.clear();
		velX_.clear();
		velY_.clear();
		velZ_.clear();
		invMass_.clear();
		packedWetDry_.clear();
		rodQuat_.clear();
		rodPrevQuat_.clear();
		rodAngVel_.clear();
		rodInvInertia_.clear();
		stretch_.clear();
		bend_.clear();
		rodSS_.clear();
		rodBT_.clear();
		muscles_.clear();
		muscleIdToSlot_.clear();
		slotToMuscleId_.clear();
		stretchLambda_.clear();
		bendLambda_.clear();
		colliders_.clear();
		stretchColors_ = {};
		bendColors_ = {};
		rodSSColors_ = {};
		rodBTColors_ = {};
		muscleColors_ = {};
		islands_.clear();
		islandParticleIds_.clear();
		islandElemIds_.clear();
		chambers_.clear();
		chamberTris_.clear();
		chamberUniqueVerts_.clear();
		chamberIdToSlot_.clear();
		slotToChamberId_.clear();
		chamberGradX_.clear();
		chamberGradY_.clear();
		chamberGradZ_.clear();
		orificeJets_.clear();
		useMultiIslandPath_ = false;
		tornEdgeCount_ = 0u;
		hasTearableStretch_ = false;
		topologyFinalized_ = false;
	}

	uint32_t addParticle( XpbdVec3 posM, float massKg, XpbdVec3 velMps = { 0.f, 0.f, 0.f },
						  float wetness01 = 0.f ) {
		const uint32_t id = static_cast<uint32_t>( posX_.size() );
		const float dryW = ( massKg > 0.f ) ? ( 1.f / massKg ) : 0.f;
		const float w01 = std::clamp( wetness01, 0.f, 1.f );
		const float effW = dryW / ( 1.f + w01 * wetMassUptakeRatio_ );
		posX_.push_back( posM.x );
		posY_.push_back( posM.y );
		posZ_.push_back( posM.z );
		prevX_.push_back( posM.x );
		prevY_.push_back( posM.y );
		prevZ_.push_back( posM.z );
		velX_.push_back( velMps.x );
		velY_.push_back( velMps.y );
		velZ_.push_back( velMps.z );
		invMass_.push_back( effW );
		const uint32_t wetU16 = static_cast<uint32_t>( std::lround( w01 * 65535.f ) ) & 0xFFFFu;
		const uint32_t dryH = static_cast<uint32_t>( xpbd_detail::f32ToHalf( dryW ) );
		packedWetDry_.push_back( wetU16 | ( dryH << 16u ) );
		topologyFinalized_ = false;
		return id;
	}

	void setWetMassUptakeRatio( float ratio ) noexcept { wetMassUptakeRatio_ = std::max( 0.f, ratio ); }

	void setParticleWetness( uint32_t i, float wetness01 ) noexcept {
		if ( i >= posX_.size() )
			return;
		const float w01 = std::clamp( wetness01, 0.f, 1.f );
		const uint32_t dryH = packedWetDry_[i] >> 16u;
		const float dryW = xpbd_detail::halfToF32( static_cast<uint16_t>( dryH ) );
		const uint32_t wetU16 = static_cast<uint32_t>( std::lround( w01 * 65535.f ) ) & 0xFFFFu;
		packedWetDry_[i] = wetU16 | ( dryH << 16u );
		invMass_[i] = dryW / ( 1.f + w01 * wetMassUptakeRatio_ );
	}

	void setAllWetness( float wetness01 ) noexcept {
		for ( uint32_t i = 0u; i < posX_.size(); ++i )
			setParticleWetness( i, wetness01 );
	}

	[[nodiscard]] float wetnessAt( uint32_t i ) const noexcept {
		return float( packedWetDry_[i] & 0xFFFFu ) * ( 1.f / 65535.f );
	}

	// tearStrain > 0: explicit tear strain; tearStrain == 0: untearable; tearStrain < 0: use
	// cfg_.defaultTearStrain.
	void addStretchConstraint( uint32_t i0, uint32_t i1, float restLengthM, float compliance,
							   XpbdStretchDirection dir = XpbdStretchDirection::Structural,
							   float tearStrain = 0.f, uint16_t groupId = 0u ) {
		const float resolvedTearStrain = ( tearStrain < 0.f ) ? cfg_.defaultTearStrain : tearStrain;
		XpbdStretchConstraint c{};
		c.i0 = i0;
		c.i1 = i1;
		c.restLengthM = std::max( 1.e-5f, restLengthM );
		c.compliance = std::max( 0.f, compliance );
		c.tearStrainFp16 = resolvedTearStrain > 0.f ? xpbd_detail::f32ToHalf( resolvedTearStrain ) : 0u;
		c.flagsAndDir = static_cast<uint16_t>( 1u | ( ( static_cast<uint32_t>( dir ) & 3u ) << 1u ) |
											   ( ( static_cast<uint32_t>( groupId ) & 0x1FFFu ) << 3u ) );
		stretch_.push_back( c );
		topologyFinalized_ = false;
	}

	// Convenience helper wiring config default_tear_strain automatically unless overridden (>= 0).
	void addTearableStretchConstraint( uint32_t i0, uint32_t i1, float restLengthM, float compliance,
									   XpbdStretchDirection dir = XpbdStretchDirection::Structural,
									   float tearStrainOverride = -1.f, uint16_t groupId = 0u ) {
		addStretchConstraint( i0, i1, restLengthM, compliance, dir, tearStrainOverride, groupId );
	}

	void addBendConstraint( uint32_t i0, uint32_t i1, uint32_t i2, uint32_t i3, float restAngleRad,
							float compliance ) {
		XpbdBendConstraint c{};
		c.i0 = i0;
		c.i1 = i1;
		c.i2 = i2;
		c.i3 = i3;
		c.compliance = std::max( 0.f, compliance );
		const float clamped = std::clamp( restAngleRad, -3.14159265f, 3.14159265f );
		c.restAngleSnorm = static_cast<int16_t>( std::lround( clamped * ( 32767.f / 3.14159265f ) ) );
		c.flags = 1u;
		bend_.push_back( c );
		topologyFinalized_ = false;
	}

	// Build an anisotropic woven textile sheet directly from Orra's TextileTrait!
	// Returns the starting particle index; vertices are laid out in row-major [r * cols + c].
	uint32_t addAnisotropicTextileGrid( uint32_t rows, uint32_t cols, float spacingUM, float spacingVM,
										XpbdVec3 originM, const engine::materials::TextileTrait& textile,
										bool pinTopEdge = true, float wetness01 = 0.f,
										float tearStrainOverride = -1.f ) {
		setWetMassUptakeRatio( textile.wetMassUptakeRatio );
		const uint32_t base = static_cast<uint32_t>( posX_.size() );
		const float cellArea = spacingUM * spacingVM;
		const float nodeMass = std::max( 1.e-4f, textile.arealMassKgM2 * cellArea );

		for ( uint32_t r = 0u; r < rows; ++r ) {
			for ( uint32_t c = 0u; c < cols; ++c ) {
				const XpbdVec3 pos = originM + XpbdVec3{ float( c ) * spacingUM, float( r ) * spacingVM, 0.f };
				const bool pinned = pinTopEdge && ( r == 0u );
				addParticle( pos, pinned ? 0.f : nodeMass, { 0.f, 0.f, 0.f }, wetness01 );
			}
		}

		// Exact physical compliances from TextileTrait (warp along U/cols, weft along V/rows, bias diagonals).
		const float kWarp =
			std::max( 1.f, textile.warpStiffnessNm * ( spacingVM / std::max( 1.e-4f, spacingUM ) ) );
		const float kWeft =
			std::max( 1.f, textile.weftStiffnessNm * ( spacingUM / std::max( 1.e-4f, spacingVM ) ) );
		const float kShear = std::max( 1.f, textile.biasStiffnessNm );
		const float aWarp = 1.f / kWarp;
		const float aWeft = 1.f / kWeft;
		const float aShear = 1.f / kShear;
		const float aBend = 1.f / std::max( 1.e-4f, textile.bendingRigidityNm );

		const float tearStrain =
			( tearStrainOverride >= 0.f )
				? tearStrainOverride
				: ( ( textile.tearThresholdJm2 > 0.f )
						? std::clamp( std::sqrt( 2.f * textile.tearThresholdJm2 /
												 std::max( 1.f, textile.warpStiffnessNm ) ),
									  0.08f, 2.f )
						: cfg_.defaultTearStrain );

		auto vid = [&]( uint32_t r, uint32_t c ) noexcept { return base + r * cols + c; };
		const float diagLen = std::sqrt( spacingUM * spacingUM + spacingVM * spacingVM );

		for ( uint32_t r = 0u; r < rows; ++r ) {
			for ( uint32_t c = 0u; c < cols; ++c ) {
				if ( c + 1u < cols )
					addStretchConstraint( vid( r, c ), vid( r, c + 1u ), spacingUM, aWarp,
										  XpbdStretchDirection::Warp, tearStrain );
				if ( r + 1u < rows )
					addStretchConstraint( vid( r, c ), vid( r + 1u, c ), spacingVM, aWeft,
										  XpbdStretchDirection::Weft, tearStrain );
				if ( r + 1u < rows && c + 1u < cols ) {
					addStretchConstraint( vid( r, c ), vid( r + 1u, c + 1u ), diagLen, aShear,
										  XpbdStretchDirection::Shear, tearStrain * 1.25f );
					addStretchConstraint( vid( r, c + 1u ), vid( r + 1u, c ), diagLen, aShear,
										  XpbdStretchDirection::Shear, tearStrain * 1.25f );
					// Internal diagonal hinge bending (triangles (00,11,01) and (00,11,10)).
					addBendConstraint( vid( r, c ), vid( r + 1u, c + 1u ), vid( r, c + 1u ), vid( r + 1u, c ),
									   0.f, aBend );
				}
			}
		}
		return base;
	}

	// Build a Cosserat Elastic Rod (hair strand, braid, rope, chain, weapon tassel) with
	// stretch, shear, bend AND torsional twist coupling!
	// Returns {firstParticleIdx, firstRodElementIdx}.
	std::pair<uint32_t, uint32_t> addCosseratRod( std::span<const XpbdVec3> positionsM, float radiusM,
												  float densityKgM3, float youngsModulusPa, float poissonRatio,
												  bool pinRoot = true,
												  XpbdVec3 restDarbouxRadPerM = { 0.f, 0.f, 0.f } ) {
		const uint32_t firstP = static_cast<uint32_t>( posX_.size() );
		const uint32_t firstE = static_cast<uint32_t>( rodQuat_.size() );
		if ( positionsM.size() < 2u )
			return { firstP, firstE };

		const float area = 3.14159265f * radiusM * radiusM;
		const float shearG = youngsModulusPa / ( 2.f * ( 1.f + std::clamp( poissonRatio, 0.05f, 0.48f ) ) );
		const float inertiaI = 0.25f * 3.14159265f * radiusM * radiusM * radiusM * radiusM;
		const float polarJ = 2.f * inertiaI;

		// Add centerline particles.
		const size_t nP = positionsM.size();
		for ( size_t i = 0u; i < nP; ++i ) {
			float segL = 0.f;
			if ( i > 0u )
				segL += 0.5f * simd_length( positionsM[i] - positionsM[i - 1u] );
			if ( i + 1u < nP )
				segL += 0.5f * simd_length( positionsM[i + 1u] - positionsM[i] );
			const float mass = std::max( 1.e-5f, densityKgM3 * area * segL );
			addParticle( positionsM[i], ( pinRoot && i == 0u ) ? 0.f : mass );
		}

		// Add rod orientation frames & stretch-shear constraints.
		const size_t nE = nP - 1u;
		for ( size_t j = 0u; j < nE; ++j ) {
			const XpbdVec3 seg = positionsM[j + 1u] - positionsM[j];
			const float len = std::max( 1.e-4f, simd_length( seg ) );
			const XpbdQuat q = xpbd_detail::quatFromDirZ( seg );
			const float segMass = std::max( 1.e-5f, densityKgM3 * area * len );
			// Rotational inertia of cylinder segment around axis/transverse: I_rot = m * (r^2 / 2 + L^2 / 12).
			const float rotI =
				std::max( 1.e-8f, segMass * ( 0.5f * radiusM * radiusM + ( len * len ) / 12.f ) );
			const float invI = ( pinRoot && j == 0u ) ? 0.f : ( 1.f / rotI );

			rodQuat_.push_back( q );
			rodPrevQuat_.push_back( q );
			rodAngVel_.push_back( XpbdVec3{ 0.f, 0.f, 0.f } );
			rodInvInertia_.push_back( invI );

			XpbdRodStretchShear ss{};
			ss.p0 = firstP + static_cast<uint32_t>( j );
			ss.p1 = firstP + static_cast<uint32_t>( j + 1u );
			ss.elemIdx = firstE + static_cast<uint32_t>( j );
			ss.restLengthM = len;
			ss.stretchCompliance = xpbdAxialCompliance( youngsModulusPa, area, len );
			ss.shearCompliance = xpbdAxialCompliance( shearG, area, len );
			rodSS_.push_back( ss );
		}

		// Add Darboux-vector bend-twist constraints between adjacent elements.
		for ( size_t j = 0u; j + 1u < nE; ++j ) {
			const float avgL = 0.5f * ( rodSS_[rodSS_.size() - nE + j].restLengthM +
										rodSS_[rodSS_.size() - nE + j + 1u].restLengthM );
			XpbdRodBendTwist bt{};
			bt.e0 = firstE + static_cast<uint32_t>( j );
			bt.e1 = firstE + static_cast<uint32_t>( j + 1u );
			// Exact Darboux compliance: U = 0.5 * (E*I*avgL) * |Omega - Omega0|^2 => alpha = 1 / (E*I*avgL).
			bt.bendCompliance = 1.f / std::max( 1.e-10f, youngsModulusPa * inertiaI * avgL );
			bt.twistCompliance = 1.f / std::max( 1.e-10f, shearG * polarJ * avgL );
			bt.avgLengthFp16 = xpbd_detail::f32ToHalf( avgL );
			bt.restDarbouxXFp16 = xpbd_detail::f32ToHalf( restDarbouxRadPerM.x );
			bt.restDarbouxYFp16 = xpbd_detail::f32ToHalf( restDarbouxRadPerM.y );
			bt.restDarbouxZFp16 = xpbd_detail::f32ToHalf( restDarbouxRadPerM.z );
			rodBT_.push_back( bt );
		}

		topologyFinalized_ = false;
		return { firstP, firstE };
	}

	uint32_t addHillMuscle( const XpbdHillMuscle& muscle ) {
		const uint32_t id = static_cast<uint32_t>( muscles_.size() );
		muscles_.push_back( muscle );
		muscleIdToSlot_.push_back( id );
		slotToMuscleId_.push_back( id );
		topologyFinalized_ = false;
		return id;
	}

	void setMuscleActivation( uint32_t muscleId, float activation01 ) noexcept {
		const uint32_t slot = ( muscleId < muscleIdToSlot_.size() ) ? muscleIdToSlot_[muscleId] : muscleId;
		if ( slot < muscles_.size() )
			muscles_[slot].activation01 = std::clamp( activation01, 0.f, 1.f );
	}

	void setColliders( std::span<const XpbdColliderSphere> cols ) {
		colliders_.assign( cols.begin(), cols.end() );
	}

	// Register an independent sealed pneumatic or hydraulic pressure chamber bounded by closed triangles.
	// Automatically canonicalizes outward triangle winding so signed rest volume V0 > 0 by construction.
	uint32_t addPressureChamber( std::span<const std::array<uint32_t, 3>> triangles,
								 const XpbdPressureChamberDesc& desc ) {
		const uint32_t id = static_cast<uint32_t>( chambers_.size() );
		XpbdPressureChamberState ch{};
		ch.triOffset = static_cast<uint32_t>( chamberTris_.size() );
		ch.triCount = static_cast<uint32_t>( triangles.size() );
		ch.medium = desc.medium;
		ch.ambientPressurePa = std::max( 100.f, desc.ambientPressurePa );
		ch.restPressurePa = std::max( 100.f, desc.initialPressurePa );
		ch.currentPressurePa = ch.restPressurePa;
		ch.adiabaticGamma = std::clamp( desc.adiabaticGamma, 1.05f, 2.0f );
		ch.bulkModulusPa = std::max( 1.e4f, desc.bulkModulusPa );
		ch.fluidDensityKgM3 = std::max( 0.05f, desc.fluidDensityKgM3 );
		ch.remainingMassFrac01 = 1.f;
		ch.wallThicknessM = std::max( 1.e-5f, desc.wallThicknessM );
		ch.ruptureStressPa = std::max( 0.f, desc.ruptureStressPa );
		ch.defaultOrificeAreaM2 = std::max( 1.e-7f, desc.defaultOrificeAreaM2 );
		ch.dischargeCoeffCd = std::clamp( desc.dischargeCoeffCd, 0.05f, 0.99f );
		ch.volumeCompliance = std::max( 0.f, desc.volumeCompliance );

		const size_t nP = posX_.size();
		for ( const auto& t : triangles ) {
			if ( t[0] < nP && t[1] < nP && t[2] < nP ) {
				chamberTris_.push_back( t );
			}
		}
		ch.triCount = static_cast<uint32_t>( chamberTris_.size() ) - ch.triOffset;

		if ( ch.triCount > 0u ) {
			double cx = 0.0, cy = 0.0, cz = 0.0;
			for ( uint32_t k = 0u; k < ch.triCount; ++k ) {
				const auto& t = chamberTris_[ch.triOffset + k];
				for ( int v = 0; v < 3; ++v ) {
					cx += double( posX_[t[v]] );
					cy += double( posY_[t[v]] );
					cz += double( posZ_[t[v]] );
				}
			}
			const double invN = 1.0 / double( ch.triCount * 3u );
			const XpbdVec3 c{ float( cx * invN ), float( cy * invN ), float( cz * invN ) };
			double vol6 = 0.0;
			for ( uint32_t k = 0u; k < ch.triCount; ++k ) {
				const auto& t = chamberTris_[ch.triOffset + k];
				const XpbdVec3 a{ posX_[t[0]] - c.x, posY_[t[0]] - c.y, posZ_[t[0]] - c.z };
				const XpbdVec3 b{ posX_[t[1]] - c.x, posY_[t[1]] - c.y, posZ_[t[1]] - c.z };
				const XpbdVec3 d{ posX_[t[2]] - c.x, posY_[t[2]] - c.y, posZ_[t[2]] - c.z };
				vol6 += double( simd_dot( a, simd_cross( b, d ) ) );
			}
			if ( vol6 < 0.0 ) {
				for ( uint32_t k = 0u; k < ch.triCount; ++k ) {
					std::swap( chamberTris_[ch.triOffset + k][1], chamberTris_[ch.triOffset + k][2] );
				}
				vol6 = -vol6;
			}
			ch.restVolumeM3 = std::max( 1.e-7f, float( vol6 / 6.0 ) );
			ch.currentVolumeM3 = ch.restVolumeM3;
		}

		chambers_.push_back( ch );
		chamberIdToSlot_.push_back( id );
		slotToChamberId_.push_back( id );
		topologyFinalized_ = false;
		return id;
	}

	// Convenience builder: watertight pressurized geodesic icosahedron shell (12 vertices, 20 triangles, 30
	// edges). Returns {chamberId, firstParticleIndex}.
	std::pair<uint32_t, uint32_t> addPressurizedIcosahedronChamber( XpbdVec3 centerM, float radiusM,
																	float totalShellMassKg,
																	float edgeCompliance,
																	const XpbdPressureChamberDesc& desc ) {
		const uint32_t base = static_cast<uint32_t>( posX_.size() );
		const float phi = 1.61803398875f;
		const float invNorm = radiusM / std::sqrt( 1.f + phi * phi );
		const std::array<XpbdVec3, 12> verts = {
			XpbdVec3{ -1.f, phi, 0.f },	 XpbdVec3{ 1.f, phi, 0.f },	  XpbdVec3{ -1.f, -phi, 0.f },
			XpbdVec3{ 1.f, -phi, 0.f },	 XpbdVec3{ 0.f, -1.f, phi },  XpbdVec3{ 0.f, 1.f, phi },
			XpbdVec3{ 0.f, -1.f, -phi }, XpbdVec3{ 0.f, 1.f, -phi },  XpbdVec3{ phi, 0.f, -1.f },
			XpbdVec3{ phi, 0.f, 1.f },	 XpbdVec3{ -phi, 0.f, -1.f }, XpbdVec3{ -phi, 0.f, 1.f },
		};
		const float nodeMass = std::max( 1.e-4f, totalShellMassKg / 12.f );
		for ( const auto& v : verts ) {
			addParticle( centerM + v * invNorm, nodeMass );
		}
		static constexpr std::array<std::array<uint32_t, 3>, 20> kFaces = { {
			{ 0, 11, 5 },  { 0, 5, 1 },	 { 0, 1, 7 },  { 0, 7, 10 }, { 0, 10, 11 }, { 1, 5, 9 }, { 5, 11, 4 },
			{ 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },  { 3, 9, 4 },	 { 3, 4, 2 },	{ 3, 2, 6 }, { 3, 6, 8 },
			{ 3, 8, 9 },   { 4, 9, 5 },	 { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 },	{ 9, 8, 1 },
		} };
		std::array<std::array<uint32_t, 3>, 20> tris{};
		for ( size_t f = 0u; f < 20u; ++f ) {
			tris[f] = { base + kFaces[f][0], base + kFaces[f][1], base + kFaces[f][2] };
		}
		// Add unique icosahedron structural membrane edges (30 edges) with physical stretch compliance.
		for ( uint32_t i = 0u; i < 12u; ++i ) {
			for ( uint32_t j = i + 1u; j < 12u; ++j ) {
				const float d = simd_length( position( base + j ) - position( base + i ) );
				if ( d < radiusM * 1.25f ) {
					addStretchConstraint( base + i, base + j, d, edgeCompliance,
										  XpbdStretchDirection::Structural, 0.f );
				}
			}
		}
		const uint32_t chId = addPressureChamber( tris, desc );
		return { chId, base };
	}

	void setChamberPressure( uint32_t chamberId, float pressurePa ) noexcept {
		const uint32_t slot = ( chamberId < chamberIdToSlot_.size() ) ? chamberIdToSlot_[chamberId] : chamberId;
		if ( slot < chambers_.size() ) {
			chambers_[slot].restPressurePa = std::max( 100.f, pressurePa );
			chambers_[slot].currentPressurePa = chambers_[slot].restPressurePa;
		}
	}

	void inflateChamber( uint32_t chamberId, float deltaMassFrac ) noexcept {
		const uint32_t slot = ( chamberId < chamberIdToSlot_.size() ) ? chamberIdToSlot_[chamberId] : chamberId;
		if ( slot < chambers_.size() ) {
			chambers_[slot].remainingMassFrac01 =
				std::clamp( chambers_[slot].remainingMassFrac01 + deltaMassFrac, 0.f, 10.f );
		}
	}

	void punctureChamber( uint32_t chamberId, uint32_t localTriIdx, float orificeAreaM2,
						  float dischargeCoeffCd = 0.62f ) noexcept {
		const uint32_t slot = ( chamberId < chamberIdToSlot_.size() ) ? chamberIdToSlot_[chamberId] : chamberId;
		if ( slot < chambers_.size() && chambers_[slot].triCount > 0u ) {
			auto& ch = chambers_[slot];
			ch.ruptured = true;
			ch.orificeTriLocal = std::min( localTriIdx, ch.triCount - 1u );
			ch.orificeAreaM2 = std::max( 1.e-7f, orificeAreaM2 );
			ch.dischargeCoeffCd = std::clamp( dischargeCoeffCd, 0.05f, 0.99f );
		}
	}

	[[nodiscard]] const XpbdPressureChamberState& chamberState( uint32_t chamberId ) const noexcept {
		const uint32_t slot = ( chamberId < chamberIdToSlot_.size() ) ? chamberIdToSlot_[chamberId] : chamberId;
		return chambers_[slot];
	}

	[[nodiscard]] size_t chamberCount() const noexcept { return chambers_.size(); }
	[[nodiscard]] std::span<const XpbdOrificeJetEvent> orificeJets() const noexcept { return orificeJets_; }
	[[nodiscard]] uint32_t activeOrificeJetCount() const noexcept {
		uint32_t n = 0u;
		for ( const auto& j : orificeJets_ ) {
			if ( j.exitSpeedMps > 1.e-4f && j.overpressurePa > 0.f ) {
				++n;
			}
		}
		return n;
	}

	// Publish active ruptured orifice jets to PhysicalFieldBus (overpressure recoil + liquid jet deposit).
	uint32_t emitOrificeJetsToFieldBus(
		engine::core::fields::PhysicalFieldBus& bus, float frameDtS,
		uint32_t liquidSpeciesId = engine::core::fields::kLiquidSpeciesFreshWater ) const noexcept {
		uint32_t count = 0u;
		for ( size_t s = 0u; s < orificeJets_.size(); ++s ) {
			const auto& j = orificeJets_[s];
			if ( j.exitSpeedMps <= 1.e-4f || j.overpressurePa <= 0.f ) {
				continue;
			}
			engine::core::fields::PressureImpulseEventGpu pev{};
			pev.worldX = j.originM.x;
			pev.worldY = j.originM.y;
			pev.worldZ = j.originM.z;
			pev.overpressurePa = j.overpressurePa;
			pev.impulseDirX = j.jetDirUnit.x;
			pev.impulseDirY = j.jetDirUnit.y;
			pev.impulseDirZ = j.jetDirUnit.z;
			pev.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
				engine::core::fields::kPressureSourcePneumaticRupture,
				engine::core::fields::kPressureFlagNone );
			if ( bus.velocityPressure().pushPressureImpulse( pev ) ) {
				++count;
			}
			if ( s < chambers_.size() && chambers_[s].medium == XpbdChamberMedium::HydraulicLiquid &&
				 frameDtS > 0.f && j.fluidDensityKgM3 > 1.f ) {
				engine::core::fields::SurfaceDepositEventGpu dev{};
				dev.worldX = j.originM.x;
				dev.worldY = j.originM.y;
				dev.worldZ = j.originM.z;
				dev.volumeMl = ( ( j.massFlowKgS * frameDtS ) / j.fluidDensityKgM3 ) * 1.0e6f;
				dev.speciesAndFlags = engine::core::fields::packSurfaceDepositMeta(
					liquidSpeciesId, engine::core::fields::kDepositSourceXpbdJet,
					engine::core::fields::kDepositFlagPressurized );
				dev.impactSpeedMps = j.exitSpeedMps;
				dev.tempC = 20.f;
				dev.soluteConcentration01 = 0.f;
				(void)bus.surfaceLiquid().pushSurfaceDeposit( dev );
			}
		}
		return count;
	}

	// Build Union-Find simulation islands + deterministic graph coloring once after topology edits.
	// - When multiple independent islands exist with no single dominant island (e.g. multi-character
	//   garments, hair strands, muscles), each island executes ALL substeps completely barrier-free
	//   in its own core's private L1D/L2 cache across all 18 M5 Max cores!
	// - When a single large island dominates, its constraints are graph-colored for single-launch fused
	//   multi-core Gauss-Seidel execution.
	// Both paths guarantee 100% bitwise 1T == 6T == 18T determinism and ZERO heap allocations in step()!
	void finalizeTopology() {
		const size_t nP = posX_.size();
		const size_t nE = rodQuat_.size();
		const size_t totalNodes = nP + nE;

		islands_.clear();
		islandParticleIds_.clear();
		islandElemIds_.clear();
		useMultiIslandPath_ = false;

		// 1. Disjoint-set (Union-Find) connected component discovery over particles + rod elements.
		if ( totalNodes > 0u ) {
			std::vector<uint32_t> parent( totalNodes );
			std::vector<uint8_t> rank( totalNodes, 0u );
			for ( size_t i = 0u; i < totalNodes; ++i )
				parent[i] = static_cast<uint32_t>( i );

			auto ufFind = [&]( uint32_t x ) noexcept {
				uint32_t r = x;
				while ( parent[r] != r )
					r = parent[r];
				while ( parent[x] != r ) {
					const uint32_t nxt = parent[x];
					parent[x] = r;
					x = nxt;
				}
				return r;
			};
			auto ufUnion = [&]( uint32_t a, uint32_t b ) noexcept {
				if ( a >= totalNodes || b >= totalNodes )
					return;
				a = ufFind( a );
				b = ufFind( b );
				if ( a == b )
					return;
				if ( rank[a] < rank[b] )
					std::swap( a, b );
				parent[b] = a;
				if ( rank[a] == rank[b] )
					++rank[a];
			};

			for ( const auto& c : stretch_ )
				ufUnion( c.i0, c.i1 );
			for ( const auto& c : bend_ ) {
				ufUnion( c.i0, c.i1 );
				ufUnion( c.i0, c.i2 );
				ufUnion( c.i0, c.i3 );
			}
			for ( const auto& c : rodSS_ ) {
				ufUnion( c.p0, c.p1 );
				ufUnion( c.p0, static_cast<uint32_t>( nP ) + c.elemIdx );
			}
			for ( const auto& c : rodBT_ )
				ufUnion( static_cast<uint32_t>( nP ) + c.e0, static_cast<uint32_t>( nP ) + c.e1 );
			for ( const auto& m : muscles_ ) {
				ufUnion( m.i0, m.i1 );
				if ( m.bellyParticle < nP )
					ufUnion( m.i0, m.bellyParticle );
				if ( m.bellyAxisRef < nP )
					ufUnion( m.i0, m.bellyAxisRef );
			}
			// Build deterministic unique vertex slices per pressure chamber & union each chamber's vertices.
			chamberUniqueVerts_.clear();
			for ( auto& ch : chambers_ ) {
				ch.vertOffset = static_cast<uint32_t>( chamberUniqueVerts_.size() );
				ch.vertCount = 0u;
				if ( ch.triCount == 0u ) {
					continue;
				}
				std::vector<uint32_t> tmp;
				tmp.reserve( size_t( ch.triCount ) * 3u );
				for ( uint32_t t = 0u; t < ch.triCount; ++t ) {
					const auto& tri = chamberTris_[ch.triOffset + t];
					tmp.push_back( tri[0] );
					tmp.push_back( tri[1] );
					tmp.push_back( tri[2] );
				}
				std::sort( tmp.begin(), tmp.end() );
				tmp.erase( std::unique( tmp.begin(), tmp.end() ), tmp.end() );
				for ( size_t k = 1u; k < tmp.size(); ++k ) {
					ufUnion( tmp[0], tmp[k] );
				}
				chamberUniqueVerts_.insert( chamberUniqueVerts_.end(), tmp.begin(), tmp.end() );
				ch.vertCount = static_cast<uint32_t>( tmp.size() );
			}

			// Map roots -> compact island indices, merging all constraint-free isolated nodes into one island.
			std::vector<uint32_t> rootWork( totalNodes, 0u );
			for ( const auto& c : stretch_ )
				rootWork[ufFind( c.i0 )] += 1u;
			for ( const auto& c : bend_ )
				rootWork[ufFind( c.i0 )] += 2u;
			for ( const auto& c : rodSS_ )
				rootWork[ufFind( c.p0 )] += 2u;
			for ( const auto& c : rodBT_ )
				rootWork[ufFind( static_cast<uint32_t>( nP ) + c.e0 )] += 2u;
			for ( const auto& m : muscles_ )
				rootWork[ufFind( m.i0 )] += 2u;
			for ( const auto& ch : chambers_ ) {
				if ( ch.vertCount > 0u ) {
					rootWork[ufFind( chamberUniqueVerts_[ch.vertOffset] )] += ch.triCount;
				}
			}

			uint32_t maxIslandWork = 0u;
			uint32_t sumWork = 0u;
			uint32_t nonEmptyIslands = 0u;
			for ( size_t i = 0u; i < totalNodes; ++i ) {
				if ( rootWork[i] > 0u ) {
					maxIslandWork = std::max( maxIslandWork, rootWork[i] );
					sumWork += rootWork[i];
					++nonEmptyIslands;
				}
			}

			// Activate barrier-free multi-island 18-core path when >= 2 active islands exist and no single
			// island exceeds 55% of total constraint work (e.g., multi-character cloth/hair/muscle scenes!).
			if ( nonEmptyIslands >= 2u && sumWork > 0u && maxIslandWork * 100u <= sumWork * 55u ) {
				useMultiIslandPath_ = true;
				std::vector<uint32_t> rootToIsland( totalNodes, 0xFFFFFFFFu );
				std::vector<std::pair<uint32_t, uint32_t>> workAndRoot;
				workAndRoot.reserve( nonEmptyIslands );
				for ( uint32_t i = 0u; i < totalNodes; ++i ) {
					if ( rootWork[i] > 0u )
						workAndRoot.emplace_back( rootWork[i], i );
				}
				// Sort islands largest-work-first (Longest Processing Time scheduling for zero straggler
				// tail!).
				std::sort( workAndRoot.begin(), workAndRoot.end(), []( const auto& a, const auto& b ) {
					return ( a.first != b.first ) ? ( a.first > b.first ) : ( a.second < b.second );
				} );
				const uint32_t numActive = static_cast<uint32_t>( workAndRoot.size() );
				for ( uint32_t idx = 0u; idx < numActive; ++idx )
					rootToIsland[workAndRoot[idx].second] = idx;

				// Check if any unconstrained particles/elements exist -> bucket into trailing island.
				bool hasFree = false;
				for ( uint32_t i = 0u; i < totalNodes; ++i ) {
					if ( rootToIsland[ufFind( i )] == 0xFFFFFFFFu ) {
						hasFree = true;
						break;
					}
				}
				const uint32_t numIslands = numActive + ( hasFree ? 1u : 0u );
				islands_.resize( numIslands );
				for ( uint32_t idx = 0u; idx < numActive; ++idx )
					islands_[idx].workScore = workAndRoot[idx].first;

				auto islandOfNode = [&]( uint32_t node ) noexcept {
					const uint32_t id = rootToIsland[ufFind( node )];
					return id != 0xFFFFFFFFu ? id : numActive;
				};

				for ( uint32_t p = 0u; p < nP; ++p )
					++islands_[islandOfNode( p )].pCount;
				for ( uint32_t e = 0u; e < nE; ++e )
					++islands_[islandOfNode( static_cast<uint32_t>( nP ) + e )].eCount;
				for ( const auto& c : stretch_ )
					++islands_[islandOfNode( c.i0 )].sCount;
				for ( const auto& c : bend_ )
					++islands_[islandOfNode( c.i0 )].bCount;
				for ( const auto& c : rodSS_ )
					++islands_[islandOfNode( c.p0 )].rsCount;
				for ( const auto& c : rodBT_ )
					++islands_[islandOfNode( static_cast<uint32_t>( nP ) + c.e0 )].rbCount;
				for ( const auto& m : muscles_ )
					++islands_[islandOfNode( m.i0 )].mCount;
				for ( const auto& ch : chambers_ ) {
					const uint32_t anchor = ( ch.vertCount > 0u ) ? chamberUniqueVerts_[ch.vertOffset] : 0u;
					++islands_[islandOfNode( anchor )].cCount;
				}

				uint32_t pAcc = 0u, eAcc = 0u, sAcc = 0u, bAcc = 0u, rsAcc = 0u, rbAcc = 0u, mAcc = 0u,
						 cAcc = 0u;
				for ( auto& isl : islands_ ) {
					isl.pOffset = pAcc;
					pAcc += isl.pCount;
					isl.eOffset = eAcc;
					eAcc += isl.eCount;
					isl.sOffset = sAcc;
					sAcc += isl.sCount;
					isl.bOffset = bAcc;
					bAcc += isl.bCount;
					isl.rsOffset = rsAcc;
					rsAcc += isl.rsCount;
					isl.rbOffset = rbAcc;
					rbAcc += isl.rbCount;
					isl.mOffset = mAcc;
					mAcc += isl.mCount;
					isl.cOffset = cAcc;
					cAcc += isl.cCount;
				}

				islandParticleIds_.resize( nP );
				islandElemIds_.resize( nE );
				std::vector<uint32_t> curP( numIslands ), curE( numIslands ), curS( numIslands ),
					curB( numIslands ), curRS( numIslands ), curRB( numIslands ), curM( numIslands ),
					curC( numIslands );
				for ( uint32_t i = 0u; i < numIslands; ++i ) {
					curP[i] = islands_[i].pOffset;
					curE[i] = islands_[i].eOffset;
					curS[i] = islands_[i].sOffset;
					curB[i] = islands_[i].bOffset;
					curRS[i] = islands_[i].rsOffset;
					curRB[i] = islands_[i].rbOffset;
					curM[i] = islands_[i].mOffset;
					curC[i] = islands_[i].cOffset;
				}

				for ( uint32_t p = 0u; p < nP; ++p )
					islandParticleIds_[curP[islandOfNode( p )]++] = p;
				for ( uint32_t e = 0u; e < nE; ++e )
					islandElemIds_[curE[islandOfNode( static_cast<uint32_t>( nP ) + e )]++] = e;

				auto reorderByIsland = [&]( auto& vec, auto& cur, auto&& nodeFn ) {
					std::decay_t<decltype( vec )> out( vec.size() );
					for ( const auto& item : vec )
						out[cur[islandOfNode( nodeFn( item ) )]++] = item;
					vec.swap( out );
				};
				reorderByIsland( stretch_, curS, []( const XpbdStretchConstraint& c ) { return c.i0; } );
				reorderByIsland( bend_, curB, []( const XpbdBendConstraint& c ) { return c.i0; } );
				reorderByIsland( rodSS_, curRS, []( const XpbdRodStretchShear& c ) { return c.p0; } );
				reorderByIsland( rodBT_, curRB, [nP]( const XpbdRodBendTwist& c ) {
					return static_cast<uint32_t>( nP ) + c.e0;
				} );

				if ( !muscles_.empty() ) {
					std::vector<XpbdHillMuscle> outM( muscles_.size() );
					std::vector<uint32_t> outSlotToId( muscles_.size() );
					muscleIdToSlot_.resize( muscles_.size() );
					for ( uint32_t curSlot = 0u; curSlot < muscles_.size(); ++curSlot ) {
						const uint32_t dst = curM[islandOfNode( muscles_[curSlot].i0 )]++;
						const uint32_t stableId = slotToMuscleId_[curSlot];
						outM[dst] = muscles_[curSlot];
						outSlotToId[dst] = stableId;
						muscleIdToSlot_[stableId] = dst;
					}
					muscles_.swap( outM );
					slotToMuscleId_.swap( outSlotToId );
				} else {
					muscleIdToSlot_.clear();
					slotToMuscleId_.clear();
				}

				if ( !chambers_.empty() ) {
					std::vector<XpbdPressureChamberState> outC( chambers_.size() );
					std::vector<uint32_t> outCSlotToId( chambers_.size() );
					chamberIdToSlot_.resize( chambers_.size() );
					for ( uint32_t curSlot = 0u; curSlot < chambers_.size(); ++curSlot ) {
						const uint32_t anchor = ( chambers_[curSlot].vertCount > 0u )
													? chamberUniqueVerts_[chambers_[curSlot].vertOffset]
													: 0u;
						const uint32_t dst = curC[islandOfNode( anchor )]++;
						const uint32_t stableId = slotToChamberId_[curSlot];
						outC[dst] = chambers_[curSlot];
						outCSlotToId[dst] = stableId;
						chamberIdToSlot_[stableId] = dst;
					}
					chambers_.swap( outC );
					slotToChamberId_.swap( outCSlotToId );
				}
			}
		}

		// 2. Graph-coloring path when a single dominant island controls the workload.
		if ( !useMultiIslandPath_ ) {
			colorAndReorder( stretch_, nP, stretchColors_,
							 []( const XpbdStretchConstraint& c, uint32_t out[4] ) {
								 out[0] = c.i0;
								 out[1] = c.i1;
								 return 2u;
							 } );
			colorAndReorder( bend_, nP, bendColors_, []( const XpbdBendConstraint& c, uint32_t out[4] ) {
				out[0] = c.i0;
				out[1] = c.i1;
				out[2] = c.i2;
				out[3] = c.i3;
				return 4u;
			} );
			colorAndReorder( rodSS_, nP + nE, rodSSColors_,
							 [nP]( const XpbdRodStretchShear& c, uint32_t out[4] ) {
								 out[0] = c.p0;
								 out[1] = c.p1;
								 out[2] = static_cast<uint32_t>( nP ) + c.elemIdx;
								 return 3u;
							 } );
			colorAndReorder( rodBT_, nE, rodBTColors_, []( const XpbdRodBendTwist& c, uint32_t out[4] ) {
				out[0] = c.e0;
				out[1] = c.e1;
				return 2u;
			} );
			// Track stable muscle IDs across color-wave reordering.
			std::vector<uint32_t> muscleOrder( muscles_.size() );
			for ( size_t i = 0u; i < muscles_.size(); ++i )
				muscleOrder[i] = static_cast<uint32_t>( i );
			colorAndReorder( muscleOrder, nP, muscleColors_, [&]( uint32_t origIdx, uint32_t out[4] ) {
				const auto& m = muscles_[origIdx];
				uint32_t k = 2u;
				out[0] = m.i0;
				out[1] = m.i1;
				if ( m.bellyParticle < nP )
					out[k++] = m.bellyParticle;
				if ( m.bellyAxisRef < nP && k < 4u )
					out[k++] = m.bellyAxisRef;
				return k;
			} );
			if ( !muscles_.empty() ) {
				std::vector<XpbdHillMuscle> sortedMuscles( muscles_.size() );
				std::vector<uint32_t> outSlotToId( muscles_.size() );
				muscleIdToSlot_.resize( muscles_.size() );
				for ( size_t dst = 0u; dst < muscleOrder.size(); ++dst ) {
					const uint32_t oldSlot = muscleOrder[dst];
					const uint32_t stableId = slotToMuscleId_[oldSlot];
					sortedMuscles[dst] = muscles_[oldSlot];
					outSlotToId[dst] = stableId;
					muscleIdToSlot_[stableId] = static_cast<uint32_t>( dst );
				}
				muscles_.swap( sortedMuscles );
				slotToMuscleId_.swap( outSlotToId );
			} else {
				muscleIdToSlot_.clear();
				slotToMuscleId_.clear();
			}
		}

		if ( cfg_.solverIterations > 1u ) {
			stretchLambda_.resize( stretch_.size(), 0.f );
			bendLambda_.resize( bend_.size(), 0.f );
		} else {
			stretchLambda_.clear();
			bendLambda_.clear();
		}
		if ( !chambers_.empty() ) {
			chamberGradX_.assign( nP, 0.f );
			chamberGradY_.assign( nP, 0.f );
			chamberGradZ_.assign( nP, 0.f );
			orificeJets_.assign( chambers_.size(), XpbdOrificeJetEvent{} );
		} else {
			chamberGradX_.clear();
			chamberGradY_.clear();
			chamberGradZ_.clear();
			orificeJets_.clear();
		}
		hasTearableStretch_ = false;
		for ( const auto& c : stretch_ ) {
			if ( c.tearStrainFp16 != 0u ) {
				hasTearableStretch_ = true;
				break;
			}
		}
		topologyFinalized_ = true;
	}

	// Advance simulation by frameDtS with zero steady-state heap allocations and exact 1T == 6T == 18T
	// determinism! Uses ONE fused AllCoreTeam::runWithBarrier() across all substeps & graph-colored waves with
	// 128B cache-line-aligned static partitioning (zero atomic cursor contention, zero inter-substep thread
	// park/wake, zero false sharing). Optional `extAccel` provides per-particle aerodynamic/shockwave
	// accelerations (m/s^2) from AeroVortexField.
	void step( float frameDtS, std::span<const XpbdVec3> extAccel = {}, uint32_t requestedThreads = 0u ) {
		if ( posX_.empty() || frameDtS <= 0.f )
			return;
		if ( !topologyFinalized_ )
			finalizeTopology();

		auto& team = engine::core::allCoreTeam();
		const uint32_t baseSubsteps = std::max( 1u, cfg_.substepsPerFrame );
		// Keep substep duration h <= (1/60)/substepsPerFrame on lower frame rates (e.g. 30 Hz) so
		// single-iteration XPBD wave propagation and post-solve tensile strain stay step-rate consistent.
		const float nominalMaxSubstepH = ( 1.f / 60.f ) / float( baseSubsteps );
		const float requiredSubstepsF =
			std::ceil( std::max( 1.f, ( frameDtS / nominalMaxSubstepH ) - 1.e-4f ) );
		const uint32_t substeps = std::max( baseSubsteps, static_cast<uint32_t>( requiredSubstepsF ) );
		const uint32_t iters = std::max( 1u, cfg_.solverIterations );
		if ( iters > 1u ) {
			if ( stretchLambda_.size() != stretch_.size() )
				stretchLambda_.assign( stretch_.size(), 0.f );
			if ( bendLambda_.size() != bend_.size() )
				bendLambda_.assign( bend_.size(), 0.f );
		}
		const float h = frameDtS / float( substeps );
		const float invH = 1.f / h;
		const float invH2 = invH * invH;
		const size_t nP = posX_.size();
		const size_t nE = rodQuat_.size();
		const bool hasExt = extAccel.size() >= nP;
		const float flutterGain = cfg_.stylizeClothFlutterGain;
		const float angDamp = std::max( 0.f, 1.f - cfg_.angularDampingPerS * h );
		const bool hasSpheres = !colliders_.empty();
		const float floorZ = cfg_.floorZM;
		const float floorFric = std::clamp( cfg_.floorFriction, 0.f, 1.f );
		float* const sLam = ( iters > 1u ) ? stretchLambda_.data() : nullptr;
		float* const bLam = ( iters > 1u ) ? bendLambda_.data() : nullptr;

		// Fast Path A: Barrier-Free 18-Core LPT Island Execution (0 barriers across all substeps, 100% L1/L2
		// local!).
		if ( useMultiIslandPath_ && !islands_.empty() ) {
			team.parallelForDeterministic(
				islands_.size(),
				[&]( size_t islIdx ) {
					const SimIsland& isl = islands_[islIdx];
					for ( uint32_t sub = 0u; sub < substeps; ++sub ) {
						// Predict particles in this island.
						for ( uint32_t k = 0u; k < isl.pCount; ++k ) {
							const uint32_t i = islandParticleIds_[isl.pOffset + k];
							prevX_[i] = posX_[i];
							prevY_[i] = posY_[i];
							prevZ_[i] = posZ_[i];
							if ( invMass_[i] <= 0.f ) {
								velX_[i] = 0.f;
								velY_[i] = 0.f;
								velZ_[i] = 0.f;
								continue;
							}
							const float wet01 = wetnessAt( i );
							const float damp = std::max( 0.f, 1.f - cfg_.globalDampingPerS * h *
																		( 1.f + cfg_.wetDampingGain * wet01 ) );
							float ax = 0.f;
							float ay = 0.f;
							float az = cfg_.gravityMps2;
							if ( hasExt ) {
								ax += extAccel[i].x * flutterGain;
								ay += extAccel[i].y * flutterGain;
								az += extAccel[i].z * flutterGain;
							}
							velX_[i] = ( velX_[i] + ax * h ) * damp;
							velY_[i] = ( velY_[i] + ay * h ) * damp;
							velZ_[i] = ( velZ_[i] + az * h ) * damp;
							posX_[i] += velX_[i] * h;
							posY_[i] += velY_[i] * h;
							posZ_[i] += velZ_[i] * h;
						}
						// Predict rod elements in this island.
						for ( uint32_t k = 0u; k < isl.eCount; ++k ) {
							const uint32_t j = islandElemIds_[isl.eOffset + k];
							rodPrevQuat_[j] = rodQuat_[j];
							if ( rodInvInertia_[j] <= 0.f ) {
								rodAngVel_[j] = XpbdVec3{ 0.f, 0.f, 0.f };
								continue;
							}
							const XpbdVec3 w = rodAngVel_[j] * angDamp;
							rodAngVel_[j] = w;
							const XpbdQuat dq =
								xpbd_detail::quatMul( XpbdQuat{ w.x, w.y, w.z, 0.f }, rodQuat_[j] ) *
								( 0.5f * h );
							rodQuat_[j] = xpbd_detail::quatNormalize( rodQuat_[j] + dq );
						}
						if ( iters > 1u ) {
							for ( uint32_t k = 0u; k < isl.sCount; ++k )
								sLam[isl.sOffset + k] = 0.f;
							for ( uint32_t k = 0u; k < isl.bCount; ++k )
								bLam[isl.bOffset + k] = 0.f;
						}
						// Solve all island constraints serially inside private L1D/L2 cache (zero barriers!).
						for ( uint32_t it = 0u; it < iters; ++it ) {
							for ( uint32_t k = 0u; k < isl.mCount; ++k )
								solveHillMuscleOne( isl.mOffset + k, h );
							for ( uint32_t k = 0u; k < isl.sCount; ++k )
								solveStretchOne( isl.sOffset + k, invH2, sLam );
							for ( uint32_t k = 0u; k < isl.bCount; ++k )
								solveBendOne( isl.bOffset + k, invH2, bLam );
							for ( uint32_t k = 0u; k < isl.rsCount; ++k )
								solveRodStretchShearOne( isl.rsOffset + k, invH2 );
							for ( uint32_t k = 0u; k < isl.rbCount; ++k )
								solveRodBendTwistOne( isl.rbOffset + k, invH2 );
						}
						for ( uint32_t k = 0u; k < isl.cCount; ++k ) {
							solvePressureChamberOne( isl.cOffset + k, h, ( sub + 1u ) == substeps );
						}
						if ( hasTearableStretch_ ) {
							for ( uint32_t k = 0u; k < isl.sCount; ++k )
								evaluateStretchTearOne( isl.sOffset + k );
						}
						// Colliders + Velocity update.
						for ( uint32_t k = 0u; k < isl.pCount; ++k ) {
							const uint32_t i = islandParticleIds_[isl.pOffset + k];
							if ( invMass_[i] <= 0.f )
								continue;
							if ( posZ_[i] < floorZ ) {
								posZ_[i] = floorZ;
								posX_[i] = prevX_[i] + ( posX_[i] - prevX_[i] ) * ( 1.f - floorFric );
								posY_[i] = prevY_[i] + ( posY_[i] - prevY_[i] ) * ( 1.f - floorFric );
							}
							if ( hasSpheres ) {
								XpbdVec3 p{ posX_[i], posY_[i], posZ_[i] };
								for ( const auto& col : colliders_ ) {
									const XpbdVec3 d = p - col.centerM;
									const float dist2 = simd_dot( d, d );
									if ( dist2 < col.radiusM * col.radiusM ) {
										const float dist = std::sqrt( std::max( 1.e-12f, dist2 ) );
										const XpbdVec3 n =
											dist > 1.e-6f ? ( d / dist ) : XpbdVec3{ 0.f, 0.f, 1.f };
										p = col.centerM + n * col.radiusM;
										const float slip = std::clamp( 1.f - col.friction, 0.f, 1.f );
										const XpbdVec3 prevP{ prevX_[i], prevY_[i], prevZ_[i] };
										const XpbdVec3 disp = p - prevP;
										const XpbdVec3 dispN = n * simd_dot( disp, n );
										p = prevP + dispN + ( disp - dispN ) * slip;
									}
								}
								posX_[i] = p.x;
								posY_[i] = p.y;
								posZ_[i] = p.z;
							}
							velX_[i] = ( posX_[i] - prevX_[i] ) * invH;
							velY_[i] = ( posY_[i] - prevY_[i] ) * invH;
							velZ_[i] = ( posZ_[i] - prevZ_[i] ) * invH;
						}
						for ( uint32_t k = 0u; k < isl.eCount; ++k ) {
							const uint32_t j = islandElemIds_[isl.eOffset + k];
							if ( rodInvInertia_[j] <= 0.f )
								continue;
							const XpbdQuat dq =
								xpbd_detail::quatMul( rodQuat_[j], xpbd_detail::quatConj( rodPrevQuat_[j] ) );
							const float sign = ( dq.w >= 0.f ) ? 2.f : -2.f;
							rodAngVel_[j] = XpbdVec3{ dq.x, dq.y, dq.z } * ( sign * invH );
						}
					}
				},
				::engine::jobs::workerCeiling( requestedThreads ) );

			uint32_t torn = 0u;
			for ( const auto& c : stretch_ )
				torn += ( ( c.flagsAndDir & 1u ) == 0u ) ? 1u : 0u;
			tornEdgeCount_ = torn;
			return;
		}

		// Roofline-derived worker selection when Auto (0): stay in the shared 16 MiB L2 Super cluster
		// for single-character meshes and expand across all 18 cores for multi-character workloads.
		uint32_t nw = 1u;
		if ( requestedThreads > 0u || team.defaultExecutionTier() != engine::core::ExecutionTier::Auto ) {
			nw = team.resolveThreads( requestedThreads );
		} else {
			const size_t totalOps =
				stretch_.size() + 2u * bend_.size() + 2u * rodSS_.size() + 2u * rodBT_.size() + muscles_.size();
			if ( totalOps < 2048u ) {
				nw = 1u;
			} else if ( totalOps < 40960u ) {
				nw = team.superThreads();
			} else {
				nw = team.maxThreads();
			}
		}

		nw = ::engine::jobs::workerCeiling( nw );
		// Use the granted width for every slice and stop the entire phase on error.
		team.runWithBarrier( nw, [&]( uint32_t workerId, uint32_t active,
									  engine::core::FutexBarrier& barrier ) {
			uint32_t localEpoch = 0u;
			auto syncWave = [&]() noexcept { return barrier.wait( localEpoch ); };

			// 128-byte cache-line-aligned particle slice (32 floats = 128 B -> zero false sharing!).
			const size_t pBlocks = ( nP + 31u ) >> 5u;
			const size_t pStart = std::min( nP, ( ( pBlocks * workerId ) / active ) << 5u );
			const size_t pEnd = std::min( nP, ( ( pBlocks * ( workerId + 1u ) ) / active ) << 5u );

			const size_t eStart = ( nE * workerId ) / active;
			const size_t eEnd = ( nE * ( workerId + 1u ) ) / active;

			const size_t sLamStart = ( stretchLambda_.size() * workerId ) / active;
			const size_t sLamEnd = ( stretchLambda_.size() * ( workerId + 1u ) ) / active;
			const size_t bLamStart = ( bendLambda_.size() * workerId ) / active;
			const size_t bLamEnd = ( bendLambda_.size() * ( workerId + 1u ) ) / active;

			auto runColorPartition = [&]( const ColorPartition& part, auto&& solveFn ) noexcept -> bool {
				bool serialDirty = false;
				for ( uint32_t w = 0u; w < part.numColors; ++w ) {
					const uint32_t count = part.counts[w];
					if ( count == 0u )
						continue;
					const uint32_t base = part.offsets[w];
					if ( count < 64u || active == 1u ) {
						if ( workerId == 0u ) {
							for ( uint32_t k = 0u; k < count; ++k )
								solveFn( base + k );
						}
						serialDirty = true;
					} else {
						if ( serialDirty ) {
							if ( !syncWave() )
								return false;
							serialDirty = false;
						}
						const uint32_t s = static_cast<uint32_t>( ( size_t( count ) * workerId ) / active );
						const uint32_t e =
							static_cast<uint32_t>( ( size_t( count ) * ( workerId + 1u ) ) / active );
						for ( uint32_t k = s; k < e; ++k )
							solveFn( base + k );
						if ( !syncWave() )
							return false;
					}
				}
				if ( serialDirty && active > 1u ) {
					if ( !syncWave() )
						return false;
				}
				return true;
			};

			for ( uint32_t sub = 0u; sub < substeps; ++sub ) {
				// 1. Fused Predict: Particles (ARM64 NEON 4-wide) + Cosserat Rod Quaternions + Lambda Zero.
				{
					size_t i = pStart;
#if defined( __aarch64__ )
					if ( !hasExt ) {
						const float32x4_t vH = vdupq_n_f32( h );
						const float32x4_t vGrav = vdupq_n_f32( cfg_.gravityMps2 );
						const float32x4_t vZero = vdupq_n_f32( 0.f );
						const float32x4_t vOne = vdupq_n_f32( 1.f );
						const float32x4_t vBaseDamp = vdupq_n_f32( cfg_.globalDampingPerS * h );
						const float32x4_t vWetGain = vdupq_n_f32( cfg_.wetDampingGain );
						const float32x4_t vInv65535 = vdupq_n_f32( 1.f / 65535.f );
						const uint32x4_t vMask16 = vdupq_n_u32( 0xFFFFu );
						for ( ; i + 4u <= pEnd; i += 4u ) {
							const float32x4_t w = vld1q_f32( &invMass_[i] );
							const uint32x4_t dynMask = vcgtq_f32( w, vZero );

							const float32x4_t px = vld1q_f32( &posX_[i] );
							const float32x4_t py = vld1q_f32( &posY_[i] );
							const float32x4_t pz = vld1q_f32( &posZ_[i] );
							vst1q_f32( &prevX_[i], px );
							vst1q_f32( &prevY_[i], py );
							vst1q_f32( &prevZ_[i], pz );

							const uint32x4_t wetRaw = vandq_u32( vld1q_u32( &packedWetDry_[i] ), vMask16 );
							const float32x4_t wet01 = vmulq_f32( vcvtq_f32_u32( wetRaw ), vInv65535 );
							const float32x4_t dampRate =
								vmulq_f32( vBaseDamp, vfmaq_f32( vOne, wet01, vWetGain ) );
							const float32x4_t damp = vmaxq_f32( vZero, vsubq_f32( vOne, dampRate ) );

							const float32x4_t vx = vmulq_f32( vld1q_f32( &velX_[i] ), damp );
							const float32x4_t vy = vmulq_f32( vld1q_f32( &velY_[i] ), damp );
							const float32x4_t vz =
								vmulq_f32( vfmaq_f32( vld1q_f32( &velZ_[i] ), vGrav, vH ), damp );

							const float32x4_t npx = vbslq_f32( dynMask, vfmaq_f32( px, vx, vH ), px );
							const float32x4_t npy = vbslq_f32( dynMask, vfmaq_f32( py, vy, vH ), py );
							const float32x4_t npz = vbslq_f32( dynMask, vfmaq_f32( pz, vz, vH ), pz );

							vst1q_f32( &velX_[i], vbslq_f32( dynMask, vx, vZero ) );
							vst1q_f32( &velY_[i], vbslq_f32( dynMask, vy, vZero ) );
							vst1q_f32( &velZ_[i], vbslq_f32( dynMask, vz, vZero ) );
							vst1q_f32( &posX_[i], npx );
							vst1q_f32( &posY_[i], npy );
							vst1q_f32( &posZ_[i], npz );
						}
					}
#endif
					for ( ; i < pEnd; ++i ) {
						prevX_[i] = posX_[i];
						prevY_[i] = posY_[i];
						prevZ_[i] = posZ_[i];
						if ( invMass_[i] <= 0.f ) {
							velX_[i] = 0.f;
							velY_[i] = 0.f;
							velZ_[i] = 0.f;
							continue;
						}
						const float wet01 = wetnessAt( static_cast<uint32_t>( i ) );
						const float damp = std::max( 0.f, 1.f - cfg_.globalDampingPerS * h *
																	( 1.f + cfg_.wetDampingGain * wet01 ) );
						float ax = 0.f;
						float ay = 0.f;
						float az = cfg_.gravityMps2;
						if ( hasExt ) {
							ax += extAccel[i].x * flutterGain;
							ay += extAccel[i].y * flutterGain;
							az += extAccel[i].z * flutterGain;
						}
						velX_[i] = ( velX_[i] + ax * h ) * damp;
						velY_[i] = ( velY_[i] + ay * h ) * damp;
						velZ_[i] = ( velZ_[i] + az * h ) * damp;
						posX_[i] += velX_[i] * h;
						posY_[i] += velY_[i] * h;
						posZ_[i] += velZ_[i] * h;
					}

					for ( size_t j = eStart; j < eEnd; ++j ) {
						rodPrevQuat_[j] = rodQuat_[j];
						if ( rodInvInertia_[j] <= 0.f ) {
							rodAngVel_[j] = XpbdVec3{ 0.f, 0.f, 0.f };
							continue;
						}
						const XpbdVec3 w = rodAngVel_[j] * angDamp;
						rodAngVel_[j] = w;
						const XpbdQuat dq =
							xpbd_detail::quatMul( XpbdQuat{ w.x, w.y, w.z, 0.f }, rodQuat_[j] ) * ( 0.5f * h );
						rodQuat_[j] = xpbd_detail::quatNormalize( rodQuat_[j] + dq );
					}

					if ( iters > 1u ) {
						for ( size_t k = sLamStart; k < sLamEnd; ++k )
							sLam[k] = 0.f;
						for ( size_t k = bLamStart; k < bLamEnd; ++k )
							bLam[k] = 0.f;
					}
				}
				if ( !syncWave() )
					return;

				// 2. Graph-Colored Parallel Gauss-Seidel Constraint Projection (1T == 6T == 18T exact!).
				for ( uint32_t it = 0u; it < iters; ++it ) {
					if ( !runColorPartition( muscleColors_,
											 [&]( uint32_t idx ) { solveHillMuscleOne( idx, h ); } ) )
						return;
					if ( !runColorPartition( stretchColors_,
											 [&]( uint32_t idx ) { solveStretchOne( idx, invH2, sLam ); } ) )
						return;
					if ( !runColorPartition( bendColors_,
											 [&]( uint32_t idx ) { solveBendOne( idx, invH2, bLam ); } ) )
						return;
					if ( !runColorPartition( rodSSColors_,
											 [&]( uint32_t idx ) { solveRodStretchShearOne( idx, invH2 ); } ) )
						return;
					if ( !runColorPartition( rodBTColors_,
											 [&]( uint32_t idx ) { solveRodBendTwistOne( idx, invH2 ); } ) )
						return;
				}
				if ( !chambers_.empty() ) {
					if ( !syncWave() ) {
						return;
					}
					if ( workerId == 0u ) {
						for ( uint32_t c = 0u; c < chambers_.size(); ++c ) {
							solvePressureChamberOne( c, h, ( sub + 1u ) == substeps );
						}
					}
					if ( !syncWave() ) {
						return;
					}
				}
				if ( hasTearableStretch_ ) {
					const size_t sTearStart = ( stretch_.size() * workerId ) / active;
					const size_t sTearEnd = ( stretch_.size() * ( workerId + 1u ) ) / active;
					for ( size_t k = sTearStart; k < sTearEnd; ++k ) {
						evaluateStretchTearOne( static_cast<uint32_t>( k ) );
					}
					if ( active > 1u && !syncWave() ) {
						return;
					}
				}

				// 3. Fused Colliders + Velocity Update (NEON 4-wide) + Rod Angular Velocity Update.
				{
					size_t i = pStart;
#if defined( __aarch64__ )
					if ( !hasSpheres ) {
						const float32x4_t vInvH = vdupq_n_f32( invH );
						const float32x4_t vFloorZ = vdupq_n_f32( floorZ );
						const float32x4_t vSlip = vdupq_n_f32( 1.f - floorFric );
						const float32x4_t vZero = vdupq_n_f32( 0.f );
						for ( ; i + 4u <= pEnd; i += 4u ) {
							const float32x4_t w = vld1q_f32( &invMass_[i] );
							const uint32x4_t dynMask = vcgtq_f32( w, vZero );
							float32x4_t px = vld1q_f32( &posX_[i] );
							float32x4_t py = vld1q_f32( &posY_[i] );
							float32x4_t pz = vld1q_f32( &posZ_[i] );
							const float32x4_t ox = vld1q_f32( &prevX_[i] );
							const float32x4_t oy = vld1q_f32( &prevY_[i] );
							const float32x4_t oz = vld1q_f32( &prevZ_[i] );

							const uint32x4_t hitFloor = vandq_u32( dynMask, vcltq_f32( pz, vFloorZ ) );
							pz = vbslq_f32( hitFloor, vFloorZ, pz );
							px = vbslq_f32( hitFloor, vfmaq_f32( ox, vsubq_f32( px, ox ), vSlip ), px );
							py = vbslq_f32( hitFloor, vfmaq_f32( oy, vsubq_f32( py, oy ), vSlip ), py );

							vst1q_f32( &posX_[i], px );
							vst1q_f32( &posY_[i], py );
							vst1q_f32( &posZ_[i], pz );
							vst1q_f32( &velX_[i],
									   vbslq_f32( dynMask, vmulq_f32( vsubq_f32( px, ox ), vInvH ), vZero ) );
							vst1q_f32( &velY_[i],
									   vbslq_f32( dynMask, vmulq_f32( vsubq_f32( py, oy ), vInvH ), vZero ) );
							vst1q_f32( &velZ_[i],
									   vbslq_f32( dynMask, vmulq_f32( vsubq_f32( pz, oz ), vInvH ), vZero ) );
						}
					}
#endif
					for ( ; i < pEnd; ++i ) {
						if ( invMass_[i] <= 0.f )
							continue;
						if ( posZ_[i] < floorZ ) {
							posZ_[i] = floorZ;
							posX_[i] = prevX_[i] + ( posX_[i] - prevX_[i] ) * ( 1.f - floorFric );
							posY_[i] = prevY_[i] + ( posY_[i] - prevY_[i] ) * ( 1.f - floorFric );
						}
						if ( hasSpheres ) {
							XpbdVec3 p{ posX_[i], posY_[i], posZ_[i] };
							for ( const auto& col : colliders_ ) {
								const XpbdVec3 d = p - col.centerM;
								const float dist2 = simd_dot( d, d );
								if ( dist2 < col.radiusM * col.radiusM ) {
									const float dist = std::sqrt( std::max( 1.e-12f, dist2 ) );
									const XpbdVec3 n = dist > 1.e-6f ? ( d / dist ) : XpbdVec3{ 0.f, 0.f, 1.f };
									p = col.centerM + n * col.radiusM;
									const float slip = std::clamp( 1.f - col.friction, 0.f, 1.f );
									const XpbdVec3 prevP{ prevX_[i], prevY_[i], prevZ_[i] };
									const XpbdVec3 disp = p - prevP;
									const XpbdVec3 dispN = n * simd_dot( disp, n );
									p = prevP + dispN + ( disp - dispN ) * slip;
								}
							}
							posX_[i] = p.x;
							posY_[i] = p.y;
							posZ_[i] = p.z;
						}
						velX_[i] = ( posX_[i] - prevX_[i] ) * invH;
						velY_[i] = ( posY_[i] - prevY_[i] ) * invH;
						velZ_[i] = ( posZ_[i] - prevZ_[i] ) * invH;
					}

					for ( size_t j = eStart; j < eEnd; ++j ) {
						if ( rodInvInertia_[j] <= 0.f )
							continue;
						const XpbdQuat dq =
							xpbd_detail::quatMul( rodQuat_[j], xpbd_detail::quatConj( rodPrevQuat_[j] ) );
						const float sign = ( dq.w >= 0.f ) ? 2.f : -2.f;
						rodAngVel_[j] = XpbdVec3{ dq.x, dq.y, dq.z } * ( sign * invH );
					}
				}
				if ( sub + 1u < substeps && !syncWave() )
					return;
			}
		} );

		// Update torn-edge count cheaply outside parallel waves (0 allocs).
		uint32_t torn = 0u;
		for ( const auto& c : stretch_ )
			torn += ( ( c.flagsAndDir & 1u ) == 0u ) ? 1u : 0u;
		tornEdgeCount_ = torn;
	}

	// Accessors & Telemetry.
	[[nodiscard]] size_t particleCount() const noexcept { return posX_.size(); }
	[[nodiscard]] size_t stretchCount() const noexcept { return stretch_.size(); }
	[[nodiscard]] size_t bendCount() const noexcept { return bend_.size(); }
	[[nodiscard]] size_t rodElementCount() const noexcept { return rodQuat_.size(); }
	[[nodiscard]] size_t rodStretchShearCount() const noexcept { return rodSS_.size(); }
	[[nodiscard]] size_t rodBendTwistCount() const noexcept { return rodBT_.size(); }
	[[nodiscard]] size_t hillMuscleCount() const noexcept { return muscles_.size(); }
	[[nodiscard]] uint32_t tornEdgeCount() const noexcept { return tornEdgeCount_; }
	[[nodiscard]] uint32_t stretchColorWaves() const noexcept { return stretchColors_.numColors; }

	[[nodiscard]] XpbdVec3 position( uint32_t i ) const noexcept { return { posX_[i], posY_[i], posZ_[i] }; }
	[[nodiscard]] XpbdVec3 velocity( uint32_t i ) const noexcept { return { velX_[i], velY_[i], velZ_[i] }; }
	[[nodiscard]] float invMass( uint32_t i ) const noexcept { return invMass_[i]; }
	[[nodiscard]] XpbdQuat rodOrientation( uint32_t e ) const noexcept { return rodQuat_[e]; }
	[[nodiscard]] XpbdVec3 rodAngularVelocity( uint32_t e ) const noexcept { return rodAngVel_[e]; }

	void setPosition( uint32_t i, XpbdVec3 p ) noexcept {
		posX_[i] = p.x;
		posY_[i] = p.y;
		posZ_[i] = p.z;
		prevX_[i] = p.x;
		prevY_[i] = p.y;
		prevZ_[i] = p.z;
	}

	void setVelocity( uint32_t i, XpbdVec3 v ) noexcept {
		velX_[i] = v.x;
		velY_[i] = v.y;
		velZ_[i] = v.z;
	}

	void setRodOrientation( uint32_t e, XpbdQuat q ) noexcept {
		const XpbdQuat nq = xpbd_detail::quatNormalize( q );
		rodQuat_[e] = nq;
		rodPrevQuat_[e] = nq;
		rodAngVel_[e] = XpbdVec3{ 0.f, 0.f, 0.f };
	}

	void pinRodOrientation( uint32_t e, XpbdQuat q ) noexcept {
		setRodOrientation( e, q );
		rodInvInertia_[e] = 0.f;
	}

	[[nodiscard]] std::span<const float> posXSpan() const noexcept { return posX_; }
	[[nodiscard]] std::span<const float> posYSpan() const noexcept { return posY_; }
	[[nodiscard]] std::span<const float> posZSpan() const noexcept { return posZ_; }
	[[nodiscard]] std::span<const float> velXSpan() const noexcept { return velX_; }
	[[nodiscard]] std::span<const float> velYSpan() const noexcept { return velY_; }
	[[nodiscard]] std::span<const float> velZSpan() const noexcept { return velZ_; }

	[[nodiscard]] XpbdMemoryFootprint memoryFootprint() const noexcept {
		XpbdMemoryFootprint m{};
		const size_t nP = posX_.size();
		// 10 float arrays (40 B) + 1 uint32 packedWetDry (4 B) = 44 B/particle!
		m.particleBytes = nP * ( 10u * sizeof( float ) + sizeof( uint32_t ) );
		m.stretchBytes = stretch_.size() * sizeof( XpbdStretchConstraint );
		m.bendBytes = bend_.size() * sizeof( XpbdBendConstraint );
		m.rodElementBytes =
			rodQuat_.size() * ( 2u * sizeof( XpbdQuat ) + sizeof( XpbdVec3 ) + sizeof( float ) );
		m.rodConstraintBytes =
			rodSS_.size() * sizeof( XpbdRodStretchShear ) + rodBT_.size() * sizeof( XpbdRodBendTwist );
		m.muscleBytes = muscles_.size() * sizeof( XpbdHillMuscle );
		const auto colorBytes = []( const ColorPartition& p ) noexcept {
			return ( p.offsets.size() + p.counts.size() ) * sizeof( uint32_t );
		};
		m.colorMetadataBytes = colorBytes( stretchColors_ ) + colorBytes( bendColors_ ) +
							   colorBytes( rodSSColors_ ) + colorBytes( rodBTColors_ ) +
							   colorBytes( muscleColors_ ) +
							   ( muscleIdToSlot_.size() + slotToMuscleId_.size() ) * sizeof( uint32_t ) +
							   ( stretchLambda_.size() + bendLambda_.size() ) * sizeof( float ) +
							   islands_.size() * sizeof( SimIsland ) +
							   ( islandParticleIds_.size() + islandElemIds_.size() ) * sizeof( uint32_t );
		m.totalBytes = m.particleBytes + m.stretchBytes + m.bendBytes + m.rodElementBytes +
					   m.rodConstraintBytes + m.muscleBytes + m.colorMetadataBytes;
		m.bytesPerParticle = nP > 0u ? ( float( m.particleBytes ) / float( nP ) ) : 44.f;
		const size_t totalConstraints =
			stretch_.size() + bend_.size() + rodSS_.size() + rodBT_.size() + muscles_.size();
		const size_t constraintBytes = m.stretchBytes + m.bendBytes + m.rodConstraintBytes + m.muscleBytes;
		m.bytesPerConstraint =
			totalConstraints > 0u ? ( float( constraintBytes ) / float( totalConstraints ) ) : 20.f;
		return m;
	}
};

} // namespace engine::physics::frontier
