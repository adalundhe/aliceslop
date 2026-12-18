#pragma once
// Coupled Lagrangian Vortex-Particle Aerodynamics & Acoustic-Pressure Shockwave Solver
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI & Pure Analytical Kernels.
//
// Physics Foundations:
//   - Regularized Biot-Savart Kernel (Rosenhead-Moore): analytically divergence-free
//     (div u == 0 everywhere in R^3) with zero dense 3D Eulerian wind grid waste!
//   - Analytic Vortex Stretching (omega . grad) u + Lamb-Oseen Viscous Core Expansion
//   - Analytical Bridson Curl-Noise (div u_curl == 0 to machine precision)
//   - Compressible Radial Friedlander Blast Shockwave at acoustic Mach speed (343 m/s):
//       dp(r, tau) = p_s(r) * (1 - tau / t_+) * exp(-b * tau / t_+)
//     with causal arrival, positive overpressure peak, and negative suction rarefaction!
//   - Full Aerodynamic Drag + Lift + Magnus Spin + Blast Overpressure Impulse!

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace physics {
namespace frontier {

#ifdef __METAL_VERSION__
using AeroVec3 = metal::float3;
using AeroVec4 = metal::float4;
#else
using AeroVec3 = simd_float3;
using AeroVec4 = simd_float4;
#endif

// Compact 48-byte Lagrangian vortex particle (only allocated where vorticity != 0!).
struct AeroVortexParticle {
	AeroVec4 posAndCoreRadiusM; // xyz = world position (m), w = smoothing core radius sigma (m)
	AeroVec4 strengthAndAgeS;	// xyz = integrated circulation strength alpha = omega*V (m^3/s), w = age (s)
	AeroVec4 velAndLifetimeS;	// xyz = advected velocity (m/s), w = max lifetime (s); <= 0 means inactive
};
static_assert( sizeof( AeroVortexParticle ) == 48, "AeroVortexParticle must be 48 bytes" );

// Compressible radial Friedlander shockwave front (48 bytes).
struct AeroShockwave {
	AeroVec4 originAndBirthTimeS;	// xyz = epicenter (m), w = birth simulation time (s)
	AeroVec4 peakPressureAndTiming; // x = peak overpressure p0 (Pa) at r_ref, y = positive phase t_+ (s),
									// z = Friedlander decay b, w = shock front speed c (m/s, default 343)
	AeroVec4 radiiAndActive;		// x = ref radius r_ref (m), y = max range (m), z = active (>0),
									// w = per-shock exaggeration multiplier
};
static_assert( sizeof( AeroShockwave ) == 48, "AeroShockwave ABI" );

// Per-target aerodynamic query point (cloth vertex, hair node, rain streak, rigid body — 64 bytes).
struct AeroQueryPoint {
	AeroVec4 posAndAreaM2;		 // xyz = world position (m), w = cross-sectional / panel area A (m^2)
	AeroVec4 velAndDragCoeff;	 // xyz = target velocity (m/s), w = drag coefficient C_D
	AeroVec4 normalAndLiftCoeff; // xyz = unit surface normal (cloth/blade), w = lift coefficient C_L
	AeroVec4 spinAndMagnusRad;	 // xyz = angular spin omega (rad/s), w = C_M * bodyRadius (m)
};
static_assert( sizeof( AeroQueryPoint ) == 64, "AeroQueryPoint ABI" );

// Per-target aerodynamic & shockwave evaluation output (32 bytes).
struct AeroSampleResult {
	AeroVec4 airVelAndOverpressurePa; // xyz = local air velocity u(x) (m/s), w = shock overpressure dp (Pa)
	AeroVec4 totalForceNAndSwirl;	  // xyz = total drag+lift+Magnus+blast force (N), w = induced swirl speed
};
static_assert( sizeof( AeroSampleResult ) == 32, "AeroSampleResult ABI" );

// GPU & CPU shared field uniforms (96 bytes).
struct AeroFieldParams {
	uint32_t vortexCount;
	uint32_t shockwaveCount;
	uint32_t queryCount;
	uint32_t flags;
	float simTimeS;
	float dtS;
	float airDensityKgM3;
	float speedOfSoundMps;
	float effectiveViscosityM2S;
	float minCoreRadiusM;
	float maxCoreRadiusM;
	float vortexStretchingScale;
	float vortexDecayRatePerS;
	float curlNoiseAmpMps;
	float curlNoiseFreqInvM;
	float curlNoiseTimeScale;
	float stylizeVortexGain; // Scales Biot-Savart vortex velocity & stretching consistently in query and
							 // self-advection
	float stylizeShockwaveExag;
	float stylizeCurlScale;
	float pad0;
	AeroVec4 ambientWindAndPad; // xyz = ambient background wind (m/s), w = pad
};
static_assert( sizeof( AeroFieldParams ) == 96, "AeroFieldParams ABI" );

namespace aero_detail {

#ifdef __METAL_VERSION__
constant float kInvFourPi = 0.07957747154594767f;
inline float aMax( float a, float b ) {
	return metal::max( a, b );
}
inline float aMin( float a, float b ) {
	return metal::min( a, b );
}
inline float aClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float aSqrt( float x ) {
	return metal::sqrt( metal::max( 0.f, x ) );
}
inline float aRsqrt( float x ) {
	return metal::rsqrt( metal::max( 1.e-20f, x ) );
}
inline float aExp( float x ) {
	return metal::exp( x );
}
inline float aSin( float x ) {
	return metal::sin( x );
}
inline float aCos( float x ) {
	return metal::cos( x );
}
inline float aDot( AeroVec3 a, AeroVec3 b ) {
	return metal::dot( a, b );
}
inline AeroVec3 aCross( AeroVec3 a, AeroVec3 b ) {
	return metal::cross( a, b );
}
#else
inline constexpr float kInvFourPi = 0.07957747154594767f;
inline float aMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float aMin( float a, float b ) noexcept {
	return std::min( a, b );
}
inline float aClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float aSqrt( float x ) noexcept {
	return std::sqrt( std::max( 0.f, x ) );
}
inline float aRsqrt( float x ) noexcept {
	return 1.f / std::sqrt( std::max( 1.e-20f, x ) );
}
inline float aExp( float x ) noexcept {
	return std::exp( x );
}
inline float aSin( float x ) noexcept {
	return std::sin( x );
}
inline float aCos( float x ) noexcept {
	return std::cos( x );
}
inline float aDot( AeroVec3 a, AeroVec3 b ) noexcept {
	return simd_dot( a, b );
}
inline AeroVec3 aCross( AeroVec3 a, AeroVec3 b ) noexcept {
	return simd_cross( a, b );
}
#endif

// Regularized Rosenhead-Moore Biot-Savart induced velocity:
//   u_j(x) = (1 / 4pi) * (alpha_j x r) / (|r|^2 + sigma_j^2)^(3/2)
// Exact divergence-free invariant: div(u_j) == 0 everywhere in R^3!
inline AeroVec3 biotSavartVelocity( AeroVec3 queryPos, AeroVec3 vortexPos, AeroVec3 alpha, float sigma ) {
	const AeroVec3 r = queryPos - vortexPos;
	const float s2 = aDot( r, r ) + sigma * sigma;
	const float invS = aRsqrt( s2 );
	const float invS3 = invS * invS * invS;
	return aCross( alpha, r ) * ( kInvFourPi * invS3 );
}

// Analytic vortex stretching contribution (alpha_i . grad) u_j(x_i):
//   = (1 / 4pi) * [ (alpha_j x alpha_i) / s^3 - 3 * (alpha_i . r) * (alpha_j x r) / s^5 ]
inline AeroVec3 biotSavartStretch( AeroVec3 r, AeroVec3 alphaI, AeroVec3 alphaJ, float sigma ) {
	const float s2 = aDot( r, r ) + sigma * sigma;
	const float invS = aRsqrt( s2 );
	const float invS2 = invS * invS;
	const float invS3 = invS * invS2;
	const float invS5 = invS3 * invS2;
	const AeroVec3 term1 = aCross( alphaJ, alphaI ) * invS3;
	const AeroVec3 term2 = aCross( alphaJ, r ) * ( 3.f * aDot( alphaI, r ) * invS5 );
	return ( term1 - term2 ) * kInvFourPi;
}

// Analytical Bridson Curl-Noise: u_curl = curl(Psi(x, t)) where Psi is a smooth 2-octave
// C^infinity 3D vector potential. Exact div(u_curl) == 0 analytically to float32 precision!
inline AeroVec3 bridsonCurlNoise( AeroVec3 pos, float timeS, float ampMps, float freqInvM, float timeScale ) {
	if ( ampMps <= 0.f || freqInvM <= 0.f )
		return AeroVec3{ 0.f, 0.f, 0.f };
	const float k1 = freqInvM;
	const float k2 = freqInvM * 2.07f;
	const float t1 = timeS * timeScale;
	const float t2 = timeS * timeScale * 1.63f;

	// Potential Psi = (psi_x, psi_y, psi_z) with independent irrational-ratio spatial modes.
	// psi_x = sin(k1*y + t1)*cos(k1*z - 0.7*t1) + 0.45*sin(k2*y - t2)*cos(k2*z + 0.5*t2)
	// psi_y = sin(k1*z + 0.9*t1)*cos(k1*x + 0.6*t1) + 0.45*sin(k2*z + 0.8*t2)*cos(k2*x - 0.4*t2)
	// psi_z = sin(k1*x - 0.8*t1)*cos(k1*y + 0.5*t1) + 0.45*sin(k2*x + 0.7*t2)*cos(k2*y - 0.9*t2)
	// Analytically compute partial derivatives:
	const float dPsiZ_dy = -k1 * aSin( k1 * pos.x - 0.8f * t1 ) * aSin( k1 * pos.y + 0.5f * t1 ) -
						   0.45f * k2 * aSin( k2 * pos.x + 0.7f * t2 ) * aSin( k2 * pos.y - 0.9f * t2 );
	const float dPsiY_dz = k1 * aCos( k1 * pos.z + 0.9f * t1 ) * aCos( k1 * pos.x + 0.6f * t1 ) +
						   0.45f * k2 * aCos( k2 * pos.z + 0.8f * t2 ) * aCos( k2 * pos.x - 0.4f * t2 );

	const float dPsiX_dz = -k1 * aSin( k1 * pos.y + t1 ) * aSin( k1 * pos.z - 0.7f * t1 ) -
						   0.45f * k2 * aSin( k2 * pos.y - t2 ) * aSin( k2 * pos.z + 0.5f * t2 );
	const float dPsiZ_dx = k1 * aCos( k1 * pos.x - 0.8f * t1 ) * aCos( k1 * pos.y + 0.5f * t1 ) +
						   0.45f * k2 * aCos( k2 * pos.x + 0.7f * t2 ) * aCos( k2 * pos.y - 0.9f * t2 );

	const float dPsiY_dx = -k1 * aSin( k1 * pos.z + 0.9f * t1 ) * aSin( k1 * pos.x + 0.6f * t1 ) -
						   0.45f * k2 * aSin( k2 * pos.z + 0.8f * t2 ) * aSin( k2 * pos.x - 0.4f * t2 );
	const float dPsiX_dy = k1 * aCos( k1 * pos.y + t1 ) * aCos( k1 * pos.z - 0.7f * t1 ) +
						   0.45f * k2 * aCos( k2 * pos.y - t2 ) * aCos( k2 * pos.z + 0.5f * t2 );

	// Normalize by exact 3D Euclidean peak bound 2 * sqrt(3) * (k1 + 0.45 * k2) so |u_curl| <= ampMps everywhere
	// while preserving exact analytical div(u_curl) == 0.
	const float norm = ampMps / aMax( 1.e-4f, 3.4641016f * ( k1 + 0.45f * k2 ) );
	return AeroVec3{ dPsiZ_dy - dPsiY_dz, dPsiX_dz - dPsiZ_dx, dPsiY_dx - dPsiX_dy } * norm;
}

// Friedlander Blast Shockwave evaluation:
//   dp(r, tau) = p_s(r) * (1 - tau / t_+) * exp(-b * tau / t_+) for tau = (t - t0) - r / c >= 0
// Returns radial overpressure (Pa) and writes induced acoustic blast velocity + radial unit dir.
inline float evalFriedlanderShockwave( AeroVec3 queryPos, float simTimeS, AeroShockwave sw,
									   float airDensityKgM3, float globalExag,
#ifdef __METAL_VERSION__
									   thread AeroVec3& outBlastVel, thread AeroVec3& outRadialDir
#else
									   AeroVec3& outBlastVel, AeroVec3& outRadialDir
#endif
) {
	outBlastVel = AeroVec3{ 0.f, 0.f, 0.f };
	outRadialDir = AeroVec3{ 0.f, 0.f, 0.f };
	if ( sw.radiiAndActive.z <= 0.f )
		return 0.f;

	const AeroVec3 d =
		queryPos - AeroVec3{ sw.originAndBirthTimeS.x, sw.originAndBirthTimeS.y, sw.originAndBirthTimeS.z };
	const float r2 = aDot( d, d );
	const float r = aSqrt( r2 );
	if ( r > sw.radiiAndActive.y )
		return 0.f;

	const float cShock = aMax( 10.f, sw.peakPressureAndTiming.w );
	const float elapsed = simTimeS - sw.originAndBirthTimeS.w;
	const float arrival = r / cShock;
	const float tau = elapsed - arrival;
	if ( tau < 0.f )
		return 0.f;

	const float tPos = aMax( 1.e-4f, sw.peakPressureAndTiming.y );
	const float u = tau / tPos;
	if ( u > 12.f )
		return 0.f;

	const float rRef = aMax( 0.05f, sw.radiiAndActive.x );
	const float pPeak =
		sw.peakPressureAndTiming.x * ( rRef / aMax( r, rRef ) ) * sw.radiiAndActive.w * globalExag;
	const float b = aMax( 0.1f, sw.peakPressureAndTiming.z );
	const float dp = pPeak * ( 1.f - u ) * aExp( -b * u );

	outRadialDir = ( r > 1.e-5f ) ? ( d / r ) : AeroVec3{ 0.f, 0.f, 1.f };
	const float acousticZ = aMax( 1.f, airDensityKgM3 * cShock );
	outBlastVel = outRadialDir * ( dp / acousticZ );
	return dp;
}

// Compute complete aerodynamic Drag + Lift + Magnus Spin + Shockwave Overpressure Force (Newtons).
inline AeroVec3 computeAeroForces( AeroQueryPoint q, AeroVec3 localAirVel, AeroVec3 blastForceN,
								   float airDensityKgM3 ) {
	const AeroVec3 qVel{ q.velAndDragCoeff.x, q.velAndDragCoeff.y, q.velAndDragCoeff.z };
	const AeroVec3 vRel = localAirVel - qVel;
	const float vRel2 = aDot( vRel, vRel );
	const float vRelMag = aSqrt( vRel2 );
	const float area = aMax( 0.f, q.posAndAreaM2.w );
	const float dynHalfRhoA = 0.5f * airDensityKgM3 * area;

	// 1. Quadratic aerodynamic drag: F_d = 0.5 * rho * C_D * A * |v_rel| * v_rel
	const float cd = aMax( 0.f, q.velAndDragCoeff.w );
	AeroVec3 force = vRel * ( dynHalfRhoA * cd * vRelMag );

	// 2. Aerodynamic lift (cloth panels, sails, feathers, blades):
	//    F_lift = 0.5 * rho * C_L * A * (v_rel . n) * |v_rel| * n_perp_to_vrel
	const float cl = q.normalAndLiftCoeff.w;
	if ( cl > 0.f && vRelMag > 1.e-5f ) {
		const AeroVec3 n{ q.normalAndLiftCoeff.x, q.normalAndLiftCoeff.y, q.normalAndLiftCoeff.z };
		const float n2 = aDot( n, n );
		if ( n2 > 1.e-6f ) {
			const AeroVec3 nHat = n * aRsqrt( n2 );
			const float vDotN = aDot( vRel, nHat );
			// Lift acts along component of normal perpendicular to flow direction (classical Kutta-Joukowski /
			// thin plate).
			const AeroVec3 vHat = vRel / vRelMag;
			const AeroVec3 liftDir = nHat - vHat * aDot( nHat, vHat );
			force += liftDir * ( dynHalfRhoA * cl * vDotN * vRelMag );
		}
	}

	// 3. Magnus spin force: F_M = 0.5 * rho * (C_M * r) * A * (omega_spin x v_rel)
	const float cmRad = q.spinAndMagnusRad.w;
	if ( cmRad != 0.f && vRelMag > 1.e-5f ) {
		const AeroVec3 spin{ q.spinAndMagnusRad.x, q.spinAndMagnusRad.y, q.spinAndMagnusRad.z };
		force += aCross( spin, vRel ) * ( dynHalfRhoA * cmRad );
	}

	// 4. Direct compressible blast overpressure force (dp * A * r_hat).
	force += blastForceN;
	return force;
}

} // namespace aero_detail
} // namespace frontier
} // namespace physics
} // namespace engine
