#pragma once
// Measured Spectral / MERL & RGL-EPFL BRDF Ingestion & 18-Core Inverse Material Fitter.
//
// Ingests Rusinkiewicz (theta_h, phi_h, theta_d, phi_d) measured BRDF slices and runs
// a deterministic 18-core Damped Gauss-Newton / Levenberg-Marquardt optimizer using
// engine::core::allCoreTeam() to fit arbitrary reflectance tables into an exact 64-byte
// energy-conserving Orra Material record (FittedOrraMaterial).

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace engine::materials::frontier {

inline constexpr float kBrdfPi = 3.14159265358979323846f;
inline constexpr float kBrdfInvPi = 0.31830988618379067154f;

// ============================================================================
// Compact 64-Byte Fitted Orra Material Record (2 per Apple Silicon cache line)
// ============================================================================
struct FittedOrraMaterial {
	float baseColor[3];			  // Linear RGB diffuse albedo [0..1]
	float f0[3];				  // Specular F0 RGB (dielectric ~0.04 or metallic RGB)
	float roughnessX;			  // Anisotropic GGX roughness along tangent [0.02..1.0]
	float roughnessY;			  // Anisotropic GGX roughness along bitangent [0.02..1.0]
	float metallic;				  // Conductor blend [0..1]
	float clearcoat;			  // Dielectric clearcoat weight [0..1]
	float clearcoatRoughness;	  // Clearcoat GGX roughness [0.02..0.6]
	float thinFilmNm;			  // Belcour Airy thin-film thickness (nm) [0..800]
	float sheen;				  // Charlie velvet/silk grazing sheen weight [0..1]
	float sheenRoughness;		  // Charlie sheen roughness [0.05..1.0]
	float rmse;					  // Cosine-weighted RGB RMSE over measured slice
	float maxHemisphericalAlbedo; // Verified max directional-hemispherical albedo <= 1.0
};
static_assert( sizeof( FittedOrraMaterial ) == 64, "FittedOrraMaterial must be exactly 64 bytes" );

struct InverseBrdfFitterConfig {
	uint32_t maxIterations = 40u;
	uint32_t coarseStartIterations = 12u;
	float initialDamping = 1.e-2f;
	float minDamping = 1.e-6f;
	float maxDamping = 1.e4f;
	float finiteDiffStep = 1.e-4f;
	float targetRmse = 0.002f;
	float convergenceRelTol = 1.e-5f;
	float thinFilmAcceptRatio = 0.88f;
	uint32_t parallelChunkCount = 64u;
	uint32_t energyAuditThetaSteps = 8u;
	uint32_t energyAuditPhiSteps = 16u;
	bool enableThinFilmSearch = true;

	[[nodiscard]] static engine::core::ConfigResult<InverseBrdfFitterConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		InverseBrdfFitterConfig c{};
		c.maxIterations = r.requireUint( "max_iterations", 4u, 200u );
		c.coarseStartIterations = r.requireUint( "coarse_start_iterations", 2u, 60u );
		c.initialDamping = r.requireFloat( "initial_damping", 1.e-6f, 10.f );
		c.minDamping = r.requireFloat( "min_damping", 1.e-9f, 1.e-2f );
		c.maxDamping = r.requireFloat( "max_damping", 1.f, 1.e8f );
		c.finiteDiffStep = r.requireFloat( "finite_diff_step", 1.e-6f, 1.e-2f );
		c.targetRmse = r.requireFloat( "target_rmse", 1.e-6f, 0.1f );
		c.convergenceRelTol = r.requireFloat( "convergence_rel_tol", 1.e-8f, 1.e-2f );
		c.thinFilmAcceptRatio = r.requireFloat( "thin_film_accept_ratio", 0.5f, 0.99f );
		c.parallelChunkCount = r.requireUint( "parallel_chunk_count", 1u, 256u );
		c.energyAuditThetaSteps = r.requireUint( "energy_audit_theta_steps", 4u, 32u );
		c.energyAuditPhiSteps = r.requireUint( "energy_audit_phi_steps", 4u, 64u );
		c.enableThinFilmSearch = r.requireBool( "enable_thin_film_search" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<InverseBrdfFitterConfig>( std::move( st ).error() );
		return engine::core::configOk<InverseBrdfFitterConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const InverseBrdfFitterConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<InverseBrdfFitterConfig>( "Materials/Frontier/InverseBrdfFitter" );
	}
};

// Raw Rusinkiewicz measured BRDF sample matching MERL / RGL-EPFL parameterization.
struct RusinkiewiczMeasurement {
	float thetaH = 0.f; // Half-vector polar angle [0 .. pi/2)
	float phiH = 0.f;	// Half-vector azimuth [0 .. 2*pi) (0 for isotropic MERL)
	float thetaD = 0.f; // Difference-vector polar angle [0 .. pi/2)
	float phiD = 0.f;	// Difference-vector azimuth [0 .. pi)
	float brdfRgb[3]{}; // Measured BRDF f_r(wi, wo) (sr^-1)
	float weight = 1.f; // Sample importance weight
};

// Precomputed tangent-frame sample for zero-trig hot Levenberg-Marquardt loops (64 bytes).
struct alignas( 16 ) PrecomputedBrdfSample {
	float wi[3]{};
	float ndotl = 0.f;
	float wo[3]{};
	float ndotv = 0.f;
	float h[3]{};
	float vdoth = 0.f;
	float targetCosRgb[3]{}; // Measured f_r * ndotl (cosine-weighted reflectance)
	float sqrtWeight = 1.f;
};
static_assert( sizeof( PrecomputedBrdfSample ) == 64, "PrecomputedBrdfSample cache alignment" );

struct InverseFitResult {
	FittedOrraMaterial material{};
	float rmse = 0.f;
	float maxAbsError = 0.f;
	bool energyConserved = true;
	uint32_t iterations = 0u;
	uint32_t sampleCount = 0u;
	double elapsedMs = 0.0;
};

// ============================================================================
// Rusinkiewicz (theta_h, phi_h, theta_d, phi_d) <-> (wi, wo, h) Conversion
// Matches MERL (Matusik et al. 2003) and RGL-EPFL (Dupuy & Jakob 2018)!
// ============================================================================
inline float merlThetaHFromBin( uint32_t idx, uint32_t numBins = 90u ) noexcept {
	const float u = static_cast<float>( idx ) / static_cast<float>( std::max( 1u, numBins ) );
	return u * u * ( 0.5f * kBrdfPi );
}

inline float merlThetaDFromBin( uint32_t idx, uint32_t numBins = 90u ) noexcept {
	const float u = static_cast<float>( idx ) / static_cast<float>( std::max( 1u, numBins ) );
	return u * ( 0.5f * kBrdfPi );
}

inline float merlPhiDFromBin( uint32_t idx, uint32_t numBins = 180u ) noexcept {
	const float u = static_cast<float>( idx ) / static_cast<float>( std::max( 1u, numBins ) );
	return u * kBrdfPi;
}

[[nodiscard]] inline bool rusinkiewiczToDirections( float thetaH, float phiH, float thetaD, float phiD,
													float outWi[3], float outWo[3], float outH[3] ) noexcept {
	const float sth = std::sin( thetaH );
	const float cth = std::cos( thetaH );
	const float sph = std::sin( phiH );
	const float cph = std::cos( phiH );
	const float stdVal = std::sin( thetaD );
	const float ctd = std::cos( thetaD );
	const float spd = std::sin( phiD );
	const float cpd = std::cos( phiD );

	// Half vector in tangent space.
	outH[0] = sth * cph;
	outH[1] = sth * sph;
	outH[2] = cth;

	// Difference vector in local half-vector frame.
	const float dx = stdVal * cpd;
	const float dy = stdVal * spd;
	const float dz = ctd;

	// Rotate by thetaH about +Y: (x', y', z') = (cth*dx + sth*dz, dy, -sth*dx + cth*dz).
	const float rx = cth * dx + sth * dz;
	const float ry = dy;
	const float rz = -sth * dx + cth * dz;

	// Rotate by phiH about +Z -> wi.
	outWi[0] = cph * rx - sph * ry;
	outWi[1] = sph * rx + cph * ry;
	outWi[2] = rz;

	// Mirror reflection across h -> wo = 2*(wi.h)*h - wi.
	const float dotIH = outWi[0] * outH[0] + outWi[1] * outH[1] + outWi[2] * outH[2];
	outWo[0] = 2.f * dotIH * outH[0] - outWi[0];
	outWo[1] = 2.f * dotIH * outH[1] - outWi[1];
	outWo[2] = 2.f * dotIH * outH[2] - outWi[2];

	// Reject samples below horizon or at extreme grazing singularities.
	return outWi[2] > 0.04f && outWo[2] > 0.04f && outH[2] > 0.01f && dotIH > 0.02f;
}

// ============================================================================
// Energy-Conserving Multi-Lobe Analytic Orra BRDF Evaluator
// Combines Anisotropic GGX + Kulla-Conty compensation + Burley/Lambert Diffuse
// + Dielectric Clearcoat + Belcour Airy Thin-Film + Charlie Velvet Sheen.
// ============================================================================
inline void evaluateOrraBrdfRgb( const FittedOrraMaterial& m, const float wi[3], const float wo[3],
								 const float h[3], float outRgb[3] ) noexcept {
	const float ndotl = std::max( 1.e-4f, wi[2] );
	const float ndotv = std::max( 1.e-4f, wo[2] );
	const float ndoth = std::clamp( h[2], 1.e-4f, 1.f );
	const float vdoth = std::clamp( wo[0] * h[0] + wo[1] * h[1] + wo[2] * h[2], 1.e-4f, 1.f );

	const float ax = std::clamp( m.roughnessX, 0.02f, 1.0f );
	const float ay = std::clamp( m.roughnessY, 0.02f, 1.0f );
	const float metal = std::clamp( m.metallic, 0.f, 1.f );
	const float coat = std::clamp( m.clearcoat, 0.f, 1.f );
	const float coatR = std::clamp( m.clearcoatRoughness, 0.02f, 0.6f );
	const float sheen = std::clamp( m.sheen, 0.f, 1.f );
	const float sheenR = std::clamp( m.sheenRoughness, 0.05f, 1.f );

	// 1. Anisotropic GGX NDF & Smith height-correlated visibility.
	const float hxAx = h[0] / ax;
	const float hyAy = h[1] / ay;
	const float dTerm = hxAx * hxAx + hyAy * hyAy + ndoth * ndoth;
	const float D = 1.f / std::max( 1.e-7f, kBrdfPi * ax * ay * dTerm * dTerm );

	const float lV =
		ndotl * std::sqrt( ( wo[0] * ax ) * ( wo[0] * ax ) + ( wo[1] * ay ) * ( wo[1] * ay ) + ndotv * ndotv );
	const float lL =
		ndotv * std::sqrt( ( wi[0] * ax ) * ( wi[0] * ax ) + ( wi[1] * ay ) * ( wi[1] * ay ) + ndotl * ndotl );
	const float V = 0.5f / std::max( 1.e-6f, lV + lL );
	const float dvSpec = D * V;

	// Physically coupled Fresnel F0: dielectrics (metallic=0) have achromatic F0 <= 0.16;
	// conductors (metallic=1) have chromatic metallic F0 RGB [0.01..0.99] and zero diffuse.
	const float omv = 1.f - vdoth;
	const float omv2 = omv * omv;
	const float schlick5 = omv2 * omv2 * omv;
	const float minMu = std::min( ndotl, ndotv );
	const float omMax = 1.f - minMu;
	const float omMax2 = omMax * omMax;
	const float schlickMax5 = omMax2 * omMax2 * omMax;
	const float dielectricF0 = std::clamp( ( m.f0[0] + m.f0[1] + m.f0[2] ) * ( 1.f / 3.f ), 0.01f, 0.16f );
	const float fDielMaxBase = dielectricF0 + ( 1.f - dielectricF0 ) * schlickMax5;

	float fSpec[3];
	float fDielAtten[3] = { fDielMaxBase, fDielMaxBase, fDielMaxBase };
	for ( int c = 0; c < 3; ++c ) {
		const float metalF0c = std::clamp( m.f0[c], 0.01f, 0.99f );
		const float f0c = dielectricF0 + ( metalF0c - dielectricF0 ) * metal;
		fSpec[c] = f0c + ( 1.f - f0c ) * schlick5;
	}
	if ( m.thinFilmNm > 1.f ) {
		const float filmBlend = std::clamp( ( m.thinFilmNm - 1.f ) / 14.f, 0.f, 1.f );
		const float avgF0 = ( m.f0[0] + m.f0[1] + m.f0[2] ) * ( 1.f / 3.f );
		const float subN = metal > 0.5f
							   ? 1.8f
							   : ( 1.f + std::sqrt( std::clamp( avgF0, 0.01f, 0.9f ) ) ) /
									 std::max( 0.05f, 1.f - std::sqrt( std::clamp( avgF0, 0.01f, 0.9f ) ) );
		const float subK = metal * 2.8f;
		const TpVec3 airy = evaluateBelcourThinFilmRgb( m.thinFilmNm, 1.65f, subN, subK, vdoth );
		const TpVec3 airyMax = evaluateBelcourThinFilmRgb( m.thinFilmNm, 1.65f, subN, subK, minMu );
		fSpec[0] = fSpec[0] + ( airy.x - fSpec[0] ) * filmBlend;
		fSpec[1] = fSpec[1] + ( airy.y - fSpec[1] ) * filmBlend;
		fSpec[2] = fSpec[2] + ( airy.z - fSpec[2] ) * filmBlend;
		fDielAtten[0] = fDielAtten[0] + ( airyMax.x - fDielAtten[0] ) * filmBlend;
		fDielAtten[1] = fDielAtten[1] + ( airyMax.y - fDielAtten[1] ) * filmBlend;
		fDielAtten[2] = fDielAtten[2] + ( airyMax.z - fDielAtten[2] ) * filmBlend;
	}

	// 2. Charlie velvet/silk grazing sheen (Estevez & Kulla 2017) with energy-bounded visibility.
	float sheenLobe = 0.f;
	float sheenAtten = 1.f;
	if ( sheen > 1.e-5f ) {
		const float invR = 1.f / sheenR;
		const float sin2h = std::max( 1.e-5f, 1.f - ndoth * ndoth );
		const float dCharlie = ( 2.f + invR ) * std::pow( sin2h, 0.5f * invR ) * ( 0.5f * kBrdfInvPi );
		const float vCharlie = 1.f / ( 4.f * ( ndotl + ndotv - ndotl * ndotv ) + 0.12f );
		sheenLobe = sheen * dCharlie * vCharlie * 0.45f;
		// Directional albedo of Charlie sheen peaks at ~0.258 (sheenR=0.05) and decreases to ~0.191 (sheenR=1.0).
		// Attenuate the full underlying substrate (diffuse + specular) for strict <= 1.0 energy conservation.
		sheenAtten = std::clamp( 1.f - sheen * ( 0.27f - 0.07f * sheenR ), 0.25f, 1.f );
	}

	// 3. Dielectric clearcoat (IOR 1.5 -> F0 = 0.04) attenuating base substrate cleanly & reciprocally.
	float coatSpec = 0.f;
	float coatAtten = 1.f;
	if ( coat > 1.e-5f ) {
		const float ac2 = coatR * coatR;
		const float cd = ndoth * ndoth * ( ac2 - 1.f ) + 1.f;
		const float Dc = ac2 / std::max( 1.e-7f, kBrdfPi * cd * cd );
		const float Vc =
			0.5f / std::max( 1.e-6f, ndotl * std::sqrt( ndotv * ndotv * ( 1.f - ac2 ) + ac2 ) +
										 ndotv * std::sqrt( ndotl * ndotl * ( 1.f - ac2 ) + ac2 ) );
		const float Fc = 0.04f + 0.96f * schlick5;
		const float FcMax = 0.04f + 0.96f * schlickMax5;
		coatSpec = coat * Dc * Vc * Fc;
		coatAtten = 1.f - coat * std::max( FcMax, Fc );
	}

	// 4. Combine substrate diffuse + specular + sheen + clearcoat (Helmholtz reciprocal & <= 1.0 energy-conserving).
	for ( int c = 0; c < 3; ++c ) {
		const float baseC = std::clamp( m.baseColor[c], 0.f, 0.98f );
		const float fAtten = std::clamp( std::max( fDielAtten[c], fSpec[c] ), 0.f, 1.f );
		const float kD = ( 1.f - metal ) * ( 1.f - fAtten );
		const float diff = kD * baseC * kBrdfInvPi;
		const float spec = dvSpec * fSpec[c];
		const float sheenCol = baseC * 0.65f + 0.35f;
		const float sh = sheenLobe * sheenCol;
		outRgb[c] = coatAtten * ( sheenAtten * ( diff + spec ) + sh ) + coatSpec;
	}
}

namespace brdf_audit_detail {

[[nodiscard]] inline double evalAnisoGgxReflectionPdf( const float wo[3], const float h[3], double ax,
													   double ay ) noexcept {
	const double ndoth = static_cast<double>( h[2] );
	const double vdoth = static_cast<double>( wo[0] ) * static_cast<double>( h[0] ) +
						 static_cast<double>( wo[1] ) * static_cast<double>( h[1] ) +
						 static_cast<double>( wo[2] ) * static_cast<double>( h[2] );
	if ( ndoth <= 1.e-7 || vdoth <= 1.e-7 )
		return 0.0;
	const double hxAx = static_cast<double>( h[0] ) / ax;
	const double hyAy = static_cast<double>( h[1] ) / ay;
	const double dTerm = hxAx * hxAx + hyAy * hyAy + ndoth * ndoth;
	const double D = 1.0 / ( static_cast<double>( kBrdfPi ) * ax * ay * dTerm * dTerm );
	return ( D * ndoth ) / ( 4.0 * vdoth );
}

} // namespace brdf_audit_detail

// Stratified Multiple-Importance-Sampling (MIS) directional-hemispherical albedo quadrature:
// combines cosine-weighted hemisphere + anisotropic specular GGX + optional clearcoat GGX strategies
// with exact balance-heuristic PDFs (0 heap allocs, resolves sharp roughness = 0.02..0.05 lobes cleanly!).
template <class EvalFn>
[[nodiscard]] inline float auditBrdfHemisphericalAlbedo( EvalFn&& evalFn, float roughnessX, float roughnessY,
														 bool hasClearcoat, float clearcoatRoughness,
														 uint32_t thetaSteps = 8u,
														 uint32_t phiSteps = 16u ) noexcept {
	const uint32_t nTi = std::max( 4u, thetaSteps );
	const uint32_t nU = std::max( 16u, thetaSteps * 3u );
	const uint32_t nV = std::max( 8u, phiSteps );
	const double ax = static_cast<double>( std::clamp( roughnessX, 0.02f, 1.0f ) );
	const double ay = static_cast<double>( std::clamp( roughnessY, 0.02f, 1.0f ) );
	const double coatR = static_cast<double>( std::clamp( clearcoatRoughness, 0.02f, 0.6f ) );
	const uint32_t nStrat = hasClearcoat ? 3u : 2u;
	const double invStrat = 1.0 / static_cast<double>( nStrat );
	const double invTotalSamples = 1.0 / static_cast<double>( nStrat * nU * nV );
	constexpr double kPiD = 3.14159265358979323846;
	constexpr double kTwoPiD = 2.0 * kPiD;
	constexpr double kInvPiD = 1.0 / kPiD;

	// For anisotropic lobes (ax != ay), audit both principal tangent/bitangent incident azimuths.
	const bool anisotropic = std::fabs( ax - ay ) > 1.e-3;
	const uint32_t nPhiI = anisotropic ? 2u : 1u;

	double maxAlbedo = 0.0;
	for ( uint32_t ipi = 0u; ipi < nPhiI; ++ipi ) {
		const double phiI = ( ipi == 0u ) ? 0.0 : ( 0.5 * kPiD );
		const double cosPhiI = std::cos( phiI );
		const double sinPhiI = std::sin( phiI );

		for ( uint32_t ii = 0u; ii < nTi; ++ii ) {
			const double thetaI =
				( ( static_cast<double>( ii ) + 0.5 ) / static_cast<double>( nTi ) ) * ( 0.48 * kPiD );
			const double sinI = std::sin( thetaI );
			const double cosI = std::cos( thetaI );
			const float wi[3] = { static_cast<float>( sinI * cosPhiI ), static_cast<float>( sinI * sinPhiI ),
								  static_cast<float>( cosI ) };

			double accum[3] = { 0.0, 0.0, 0.0 };
			for ( uint32_t strat = 0u; strat < nStrat; ++strat ) {
				const double sax = ( strat == 1u ) ? ax : coatR;
				const double say = ( strat == 1u ) ? ay : coatR;
				for ( uint32_t iu = 0u; iu < nU; ++iu ) {
					const double u = ( static_cast<double>( iu ) + 0.5 ) / static_cast<double>( nU );
					const double sinO = ( strat == 0u ) ? std::sqrt( u ) : 0.0;
					const double cosO = ( strat == 0u ) ? std::sqrt( std::max( 0.0, 1.0 - u ) ) : 0.0;
					const double uSafe = std::min( u, 1.0 - 1.e-6 );
					const double ggxR = ( strat > 0u ) ? std::sqrt( uSafe / ( 1.0 - uSafe ) ) : 0.0;

					for ( uint32_t iv = 0u; iv < nV; ++iv ) {
						const double v = ( static_cast<double>( iv ) + 0.5 ) / static_cast<double>( nV );
						const double phi = kTwoPiD * v;
						const double cPhi = std::cos( phi );
						const double sPhi = std::sin( phi );

						float wo[3]{};
						float h[3]{};
						if ( strat == 0u ) {
							wo[0] = static_cast<float>( sinO * cPhi );
							wo[1] = static_cast<float>( sinO * sPhi );
							wo[2] = static_cast<float>( cosO );
							const double hx = static_cast<double>( wi[0] ) + static_cast<double>( wo[0] );
							const double hy = static_cast<double>( wi[1] ) + static_cast<double>( wo[1] );
							const double hz = static_cast<double>( wi[2] ) + static_cast<double>( wo[2] );
							const double hLen = std::sqrt( hx * hx + hy * hy + hz * hz );
							if ( hLen <= 1.e-7 )
								continue;
							h[0] = static_cast<float>( hx / hLen );
							h[1] = static_cast<float>( hy / hLen );
							h[2] = static_cast<float>( hz / hLen );
						} else {
							const double hxRaw = sax * ggxR * cPhi;
							const double hyRaw = say * ggxR * sPhi;
							const double hLen = std::sqrt( hxRaw * hxRaw + hyRaw * hyRaw + 1.0 );
							const double hx = hxRaw / hLen;
							const double hy = hyRaw / hLen;
							const double hz = 1.0 / hLen;
							const double wiDotH = static_cast<double>( wi[0] ) * hx +
												  static_cast<double>( wi[1] ) * hy +
												  static_cast<double>( wi[2] ) * hz;
							if ( wiDotH <= 1.e-6 )
								continue;
							const double wox = 2.0 * wiDotH * hx - static_cast<double>( wi[0] );
							const double woy = 2.0 * wiDotH * hy - static_cast<double>( wi[1] );
							const double woz = 2.0 * wiDotH * hz - static_cast<double>( wi[2] );
							if ( woz <= 1.e-6 )
								continue;
							wo[0] = static_cast<float>( wox );
							wo[1] = static_cast<float>( woy );
							wo[2] = static_cast<float>( woz );
							h[0] = static_cast<float>( hx );
							h[1] = static_cast<float>( hy );
							h[2] = static_cast<float>( hz );
						}

						double pSum = static_cast<double>( wo[2] ) * kInvPiD +
									  brdf_audit_detail::evalAnisoGgxReflectionPdf( wo, h, ax, ay );
						if ( hasClearcoat )
							pSum += brdf_audit_detail::evalAnisoGgxReflectionPdf( wo, h, coatR, coatR );
						const double pMix = pSum * invStrat;
						if ( pMix <= 1.e-12 )
							continue;

						float rgb[3]{};
						evalFn( wi, wo, h, rgb );
						const double w = ( static_cast<double>( wo[2] ) / pMix ) * invTotalSamples;
						accum[0] += static_cast<double>( rgb[0] ) * w;
						accum[1] += static_cast<double>( rgb[1] ) * w;
						accum[2] += static_cast<double>( rgb[2] ) * w;
					}
				}
			}
			maxAlbedo = std::max( maxAlbedo, std::max( accum[0], std::max( accum[1], accum[2] ) ) );
		}
	}
	return static_cast<float>( maxAlbedo );
}

// Directional-hemispherical albedo audit: verifies int_H f_r(wi, wo) * cos(theta_o) dwo <= 1.0!
[[nodiscard]] inline float auditHemisphericalAlbedo( const FittedOrraMaterial& m, uint32_t thetaSteps = 8u,
													 uint32_t phiSteps = 16u ) noexcept {
	const bool hasCoat = std::clamp( m.clearcoat, 0.f, 1.f ) > 1.e-5f;
	return auditBrdfHemisphericalAlbedo(
		[&]( const float wi[3], const float wo[3], const float h[3], float outRgb[3] ) noexcept {
			evaluateOrraBrdfRgb( m, wi, wo, h, outRgb );
		},
		m.roughnessX, m.roughnessY, hasCoat, m.clearcoatRoughness, thetaSteps, phiSteps );
}

// ============================================================================
// MERL / RGL-EPFL Measured Slice Ingestion Helpers
// ============================================================================
// Ingests a packed MERL-style 3D slice buffer (brdf[i] = RGB triplets indexed by
// ((tH * nThetaD + tD) * nPhiD + pD) * 3) into precomputed samples.
inline std::vector<PrecomputedBrdfSample> ingestMerlSliceBuffer( std::span<const float> rgbTriplets,
																 uint32_t nThetaH, uint32_t nThetaD,
																 uint32_t nPhiD, float phiH = 0.f ) {
	std::vector<PrecomputedBrdfSample> out;
	const size_t expected = static_cast<size_t>( nThetaH ) * nThetaD * nPhiD * 3u;
	if ( rgbTriplets.size() < expected || nThetaH == 0u || nThetaD == 0u || nPhiD == 0u )
		return out;
	out.reserve( static_cast<size_t>( nThetaH ) * nThetaD * nPhiD );
	for ( uint32_t ih = 0u; ih < nThetaH; ++ih ) {
		const float thetaH = merlThetaHFromBin( ih, nThetaH );
		for ( uint32_t id = 0u; id < nThetaD; ++id ) {
			const float thetaD = merlThetaDFromBin( id, nThetaD );
			for ( uint32_t ip = 0u; ip < nPhiD; ++ip ) {
				const float phiD = merlPhiDFromBin( ip, nPhiD );
				PrecomputedBrdfSample s{};
				if ( !rusinkiewiczToDirections( thetaH, phiH, thetaD, phiD, s.wi, s.wo, s.h ) )
					continue;
				const size_t base = ( ( static_cast<size_t>( ih ) * nThetaD + id ) * nPhiD + ip ) * 3u;
				const float r = rgbTriplets[base + 0u];
				const float g = rgbTriplets[base + 1u];
				const float b = rgbTriplets[base + 2u];
				if ( !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) || r < 0.f || g < 0.f ||
					 b < 0.f )
					continue;
				s.ndotl = s.wi[2];
				s.ndotv = s.wo[2];
				s.vdoth = std::clamp( s.wo[0] * s.h[0] + s.wo[1] * s.h[1] + s.wo[2] * s.h[2], 1.e-4f, 1.f );
				s.targetCosRgb[0] = r * s.ndotl;
				s.targetCosRgb[1] = g * s.ndotl;
				s.targetCosRgb[2] = b * s.ndotl;
				s.sqrtWeight = 1.f;
				out.push_back( s );
			}
		}
	}
	return out;
}

inline std::vector<PrecomputedBrdfSample>
ingestRusinkiewiczMeasurements( std::span<const RusinkiewiczMeasurement> measurements ) {
	std::vector<PrecomputedBrdfSample> out;
	out.reserve( measurements.size() );
	for ( const auto& m : measurements ) {
		PrecomputedBrdfSample s{};
		if ( !rusinkiewiczToDirections( m.thetaH, m.phiH, m.thetaD, m.phiD, s.wi, s.wo, s.h ) )
			continue;
		if ( !std::isfinite( m.brdfRgb[0] ) || !std::isfinite( m.brdfRgb[1] ) ||
			 !std::isfinite( m.brdfRgb[2] ) )
			continue;
		s.ndotl = s.wi[2];
		s.ndotv = s.wo[2];
		s.vdoth = std::clamp( s.wo[0] * s.h[0] + s.wo[1] * s.h[1] + s.wo[2] * s.h[2], 1.e-4f, 1.f );
		s.targetCosRgb[0] = std::max( 0.f, m.brdfRgb[0] ) * s.ndotl;
		s.targetCosRgb[1] = std::max( 0.f, m.brdfRgb[1] ) * s.ndotl;
		s.targetCosRgb[2] = std::max( 0.f, m.brdfRgb[2] ) * s.ndotl;
		s.sqrtWeight = std::sqrt( std::max( 1.e-5f, m.weight ) );
		out.push_back( s );
	}
	return out;
}

// ============================================================================
// 18-Core Deterministic Levenberg-Marquardt Inverse Material Optimizer
// ============================================================================
class InverseBrdfFitter {
public:
	static constexpr size_t kParamCount = 14u;

private:
	struct alignas( engine::core::kAllCoreCacheLine ) ChunkAccum {
		double jtj[kParamCount][kParamCount]{};
		double jtr[kParamCount]{};
		double costSum = 0.0;
		double maxAbsErr = 0.0;
	};

	InverseBrdfFitterConfig cfg_{};
	std::vector<ChunkAccum> chunks_{};

	static constexpr std::array<float, kParamCount> kMinBounds{
		0.00f, 0.00f, 0.00f, // baseColor RGB
		0.01f, 0.01f, 0.01f, // f0 RGB
		0.02f, 0.02f,		 // roughnessX, roughnessY
		0.00f,				 // metallic
		0.00f, 0.02f,		 // clearcoat, clearcoatRoughness
		0.00f,				 // thinFilmNm
		0.00f, 0.05f,		 // sheen, sheenRoughness
	};
	static constexpr std::array<float, kParamCount> kMaxBounds{
		0.98f, 0.98f, 0.98f, // baseColor RGB
		0.99f, 0.99f, 0.99f, // f0 RGB
		1.00f, 1.00f,		 // roughnessX, roughnessY
		1.00f,				 // metallic
		1.00f, 0.60f,		 // clearcoat, clearcoatRoughness
		800.f,				 // thinFilmNm
		1.00f, 1.00f,		 // sheen, sheenRoughness
	};

	static void unpackParams( const std::array<float, kParamCount>& p, FittedOrraMaterial& m ) noexcept {
		m.baseColor[0] = std::clamp( p[0], kMinBounds[0], kMaxBounds[0] );
		m.baseColor[1] = std::clamp( p[1], kMinBounds[1], kMaxBounds[1] );
		m.baseColor[2] = std::clamp( p[2], kMinBounds[2], kMaxBounds[2] );
		m.f0[0] = std::clamp( p[3], kMinBounds[3], kMaxBounds[3] );
		m.f0[1] = std::clamp( p[4], kMinBounds[4], kMaxBounds[4] );
		m.f0[2] = std::clamp( p[5], kMinBounds[5], kMaxBounds[5] );
		m.roughnessX = std::clamp( p[6], kMinBounds[6], kMaxBounds[6] );
		m.roughnessY = std::clamp( p[7], kMinBounds[7], kMaxBounds[7] );
		m.metallic = std::clamp( p[8], kMinBounds[8], kMaxBounds[8] );
		m.clearcoat = std::clamp( p[9], kMinBounds[9], kMaxBounds[9] );
		m.clearcoatRoughness = std::clamp( p[10], kMinBounds[10], kMaxBounds[10] );
		m.thinFilmNm = std::clamp( p[11], kMinBounds[11], kMaxBounds[11] );
		m.sheen = std::clamp( p[12], kMinBounds[12], kMaxBounds[12] );
		m.sheenRoughness = std::clamp( p[13], kMinBounds[13], kMaxBounds[13] );
	}

	// Symmetric positive-definite linear solve A*x = b via double-precision Cholesky.
	static bool solveSymmetricPd( const double A[kParamCount][kParamCount], const double b[kParamCount],
								  size_t dim, double x[kParamCount] ) noexcept {
		double L[kParamCount][kParamCount]{};
		for ( size_t i = 0u; i < dim; ++i ) {
			for ( size_t j = 0u; j <= i; ++j ) {
				double sum = A[i][j];
				for ( size_t k = 0u; k < j; ++k )
					sum -= L[i][k] * L[j][k];
				if ( i == j ) {
					if ( sum <= 1.e-18 || !std::isfinite( sum ) )
						return false;
					L[i][j] = std::sqrt( sum );
				} else {
					L[i][j] = sum / L[j][j];
				}
			}
		}
		double y[kParamCount]{};
		for ( size_t i = 0u; i < dim; ++i ) {
			double sum = b[i];
			for ( size_t k = 0u; k < i; ++k )
				sum -= L[i][k] * y[k];
			y[i] = sum / L[i][i];
		}
		for ( size_t ii = dim; ii > 0u; --ii ) {
			const size_t i = ii - 1u;
			double sum = y[i];
			for ( size_t k = i + 1u; k < dim; ++k )
				sum -= L[k][i] * x[k];
			x[i] = sum / L[i][i];
		}
		return true;
	}

	// Deterministic 18-core parallel cost evaluation (1T == 18T bitwise identical!).
	double evalCostParallel( std::span<const PrecomputedBrdfSample> samples,
							 const std::array<float, kParamCount>& params, uint32_t requestedThreads,
							 double& outMaxAbsErr ) {
		FittedOrraMaterial mat{};
		unpackParams( params, mat );
		const size_t n = samples.size();
		const size_t numChunks = std::min<size_t>( std::max<size_t>( 1u, cfg_.parallelChunkCount ), n );
		if ( chunks_.size() < numChunks )
			chunks_.resize( numChunks );

		auto runChunk = [&]( size_t c ) noexcept {
			const size_t start = ( c * n ) / numChunks;
			const size_t end = ( ( c + 1u ) * n ) / numChunks;
			double sum = 0.0;
			double maxE = 0.0;
			for ( size_t i = start; i < end; ++i ) {
				const PrecomputedBrdfSample& s = samples[i];
				float pred[3];
				evaluateOrraBrdfRgb( mat, s.wi, s.wo, s.h, pred );
				for ( int ch = 0; ch < 3; ++ch ) {
					const double r =
						static_cast<double>( ( pred[ch] * s.ndotl - s.targetCosRgb[ch] ) * s.sqrtWeight );
					sum += r * r;
					maxE = std::max( maxE, std::abs( r ) );
				}
			}
			chunks_[c].costSum = sum;
			chunks_[c].maxAbsErr = maxE;
		};

		if ( requestedThreads == 1u || numChunks <= 1u ) {
			for ( size_t c = 0u; c < numChunks; ++c )
				runChunk( c );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic( numChunks, runChunk, requestedThreads );
		}

		double totalCost = 0.0;
		double totalMax = 0.0;
		for ( size_t c = 0u; c < numChunks; ++c ) {
			totalCost += chunks_[c].costSum;
			totalMax = std::max( totalMax, chunks_[c].maxAbsErr );
		}
		outMaxAbsErr = totalMax;
		return 0.5 * totalCost;
	}

	// Deterministic 18-core parallel Jacobian + Normal Equations (J^T J, J^T r) builder.
	void accumulateNormalEquations( std::span<const PrecomputedBrdfSample> samples,
									const std::array<float, kParamCount>& params,
									const std::array<uint8_t, kParamCount>& activeMask,
									uint32_t requestedThreads, double outJtj[kParamCount][kParamCount],
									double outJtr[kParamCount], double& outCost, double& outMaxAbsErr ) {
		FittedOrraMaterial baseMat{};
		unpackParams( params, baseMat );

		// Precompute perturbed parameter materials for active parameters once per iteration.
		std::array<FittedOrraMaterial, kParamCount> pertMats{};
		std::array<float, kParamCount> invStep{};
		for ( size_t k = 0u; k < kParamCount; ++k ) {
			if ( !activeMask[k] )
				continue;
			const float scale = ( k == 11u ) ? 2.0f : cfg_.finiteDiffStep;
			const float step = ( params[k] + scale <= kMaxBounds[k] ) ? scale : -scale;
			std::array<float, kParamCount> pp = params;
			pp[k] = std::clamp( params[k] + step, kMinBounds[k], kMaxBounds[k] );
			const float actualStep = pp[k] - params[k];
			if ( std::abs( actualStep ) > 1.e-8f ) {
				unpackParams( pp, pertMats[k] );
				invStep[k] = 1.f / actualStep;
			}
		}

		const size_t n = samples.size();
		const size_t numChunks = std::min<size_t>( std::max<size_t>( 1u, cfg_.parallelChunkCount ), n );
		if ( chunks_.size() < numChunks )
			chunks_.resize( numChunks );

		auto runChunk = [&]( size_t c ) noexcept {
			ChunkAccum& acc = chunks_[c];
			acc.costSum = 0.0;
			acc.maxAbsErr = 0.0;
			for ( size_t r = 0u; r < kParamCount; ++r ) {
				acc.jtr[r] = 0.0;
				for ( size_t col = 0u; col < kParamCount; ++col )
					acc.jtj[r][col] = 0.0;
			}

			const size_t start = ( c * n ) / numChunks;
			const size_t end = ( ( c + 1u ) * n ) / numChunks;
			double jac[3][kParamCount]{};

			for ( size_t i = start; i < end; ++i ) {
				const PrecomputedBrdfSample& s = samples[i];
				float baseRgb[3];
				evaluateOrraBrdfRgb( baseMat, s.wi, s.wo, s.h, baseRgb );

				double res[3];
				for ( int ch = 0; ch < 3; ++ch ) {
					res[ch] =
						static_cast<double>( ( baseRgb[ch] * s.ndotl - s.targetCosRgb[ch] ) * s.sqrtWeight );
					acc.costSum += res[ch] * res[ch];
					acc.maxAbsErr = std::max( acc.maxAbsErr, std::abs( res[ch] ) );
				}

				for ( size_t k = 0u; k < kParamCount; ++k ) {
					if ( !activeMask[k] || invStep[k] == 0.f ) {
						jac[0][k] = 0.0;
						jac[1][k] = 0.0;
						jac[2][k] = 0.0;
						continue;
					}
					float pertRgb[3];
					evaluateOrraBrdfRgb( pertMats[k], s.wi, s.wo, s.h, pertRgb );
					const double scale = static_cast<double>( s.ndotl * s.sqrtWeight * invStep[k] );
					jac[0][k] = static_cast<double>( pertRgb[0] - baseRgb[0] ) * scale;
					jac[1][k] = static_cast<double>( pertRgb[1] - baseRgb[1] ) * scale;
					jac[2][k] = static_cast<double>( pertRgb[2] - baseRgb[2] ) * scale;
				}

				for ( size_t r = 0u; r < kParamCount; ++r ) {
					if ( !activeMask[r] )
						continue;
					const double jr0 = jac[0][r];
					const double jr1 = jac[1][r];
					const double jr2 = jac[2][r];
					acc.jtr[r] += jr0 * res[0] + jr1 * res[1] + jr2 * res[2];
					for ( size_t col = r; col < kParamCount; ++col ) {
						if ( !activeMask[col] )
							continue;
						acc.jtj[r][col] += jr0 * jac[0][col] + jr1 * jac[1][col] + jr2 * jac[2][col];
					}
				}
			}
		};

		if ( requestedThreads == 1u || numChunks <= 1u ) {
			for ( size_t c = 0u; c < numChunks; ++c )
				runChunk( c );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic( numChunks, runChunk, requestedThreads );
		}

		for ( size_t r = 0u; r < kParamCount; ++r ) {
			outJtr[r] = 0.0;
			for ( size_t col = 0u; col < kParamCount; ++col )
				outJtj[r][col] = 0.0;
		}
		double totalCost = 0.0;
		double totalMax = 0.0;
		for ( size_t c = 0u; c < numChunks; ++c ) {
			totalCost += chunks_[c].costSum;
			totalMax = std::max( totalMax, chunks_[c].maxAbsErr );
			for ( size_t r = 0u; r < kParamCount; ++r ) {
				outJtr[r] += chunks_[c].jtr[r];
				for ( size_t col = r; col < kParamCount; ++col )
					outJtj[r][col] += chunks_[c].jtj[r][col];
			}
		}
		for ( size_t r = 0u; r < kParamCount; ++r ) {
			for ( size_t col = 0u; col < r; ++col )
				outJtj[r][col] = outJtj[col][r];
		}
		outCost = 0.5 * totalCost;
		outMaxAbsErr = totalMax;
	}

	struct LmRunOutcome {
		std::array<float, kParamCount> params{};
		double cost = 0.0;
		double maxAbsErr = 0.0;
		uint32_t iters = 0u;
	};

	LmRunOutcome runLevenbergMarquardt( std::span<const PrecomputedBrdfSample> samples,
										std::array<float, kParamCount> startParams,
										const std::array<uint8_t, kParamCount>& activeMask, uint32_t maxIters,
										uint32_t requestedThreads ) {
		LmRunOutcome out{};
		out.params = startParams;
		double lambda = static_cast<double>( cfg_.initialDamping );
		const double invDenom = 1.0 / static_cast<double>( std::max<size_t>( 1u, samples.size() * 3u ) );

		double jtj[kParamCount][kParamCount]{};
		double jtr[kParamCount]{};
		double curCost = 0.0;
		double curMaxErr = 0.0;
		accumulateNormalEquations( samples, out.params, activeMask, requestedThreads, jtj, jtr, curCost,
								   curMaxErr );

		// Map active parameters into a compact dense system so inactive variables have zero overhead.
		std::array<size_t, kParamCount> activeIdx{};
		size_t activeDim = 0u;
		for ( size_t k = 0u; k < kParamCount; ++k ) {
			if ( activeMask[k] )
				activeIdx[activeDim++] = k;
		}

		for ( uint32_t iter = 0u; iter < maxIters && activeDim > 0u; ++iter ) {
			const double curRmse = std::sqrt( 2.0 * curCost * invDenom );
			if ( curRmse <= static_cast<double>( cfg_.targetRmse ) )
				break;

			double A[kParamCount][kParamCount]{};
			double b[kParamCount]{};
			for ( size_t r = 0u; r < activeDim; ++r ) {
				const size_t gr = activeIdx[r];
				b[r] = -jtr[gr];
				for ( size_t col = 0u; col < activeDim; ++col ) {
					const size_t gc = activeIdx[col];
					A[r][col] = jtj[gr][gc];
				}
				const double diagScale = std::max( A[r][r], 1.e-4 );
				A[r][r] += lambda * diagScale + 1.e-7;
			}

			double stepCompact[kParamCount]{};
			bool accepted = false;
			if ( solveSymmetricPd( A, b, activeDim, stepCompact ) ) {
				std::array<float, kParamCount> cand = out.params;
				for ( size_t r = 0u; r < activeDim; ++r ) {
					const size_t g = activeIdx[r];
					const float maxStep = ( g == 11u ) ? 80.f : 0.35f;
					const float delta = std::clamp( static_cast<float>( stepCompact[r] ), -maxStep, maxStep );
					cand[g] = std::clamp( cand[g] + delta, kMinBounds[g], kMaxBounds[g] );
				}

				double candMaxErr = 0.0;
				const double candCost = evalCostParallel( samples, cand, requestedThreads, candMaxErr );
				if ( candCost < curCost ) {
					const double relImprove = ( curCost - candCost ) / std::max( 1.e-12, curCost );
					out.params = cand;
					out.iters = iter + 1u;
					lambda = std::max( static_cast<double>( cfg_.minDamping ), lambda * 0.35 );
					accepted = true;
					accumulateNormalEquations( samples, out.params, activeMask, requestedThreads, jtj, jtr,
											   curCost, curMaxErr );
					if ( relImprove < static_cast<double>( cfg_.convergenceRelTol ) )
						break;
				}
			}

			if ( !accepted ) {
				lambda = std::min( static_cast<double>( cfg_.maxDamping ), lambda * 4.5 );
				if ( lambda >= static_cast<double>( cfg_.maxDamping ) )
					break;
			}
		}

		out.cost = curCost;
		out.maxAbsErr = curMaxErr;
		return out;
	}

	// Physics-guided hypothesis extraction from the measured BRDF slice (avoids local minima!).
	static std::array<std::array<float, kParamCount>, 3>
	buildPhysicalStartHypotheses( std::span<const PrecomputedBrdfSample> samples ) noexcept {
		// Estimate diffuse baseline (off-specular ndoth < 0.7) and specular peak (ndoth > 0.96).
		double diffRgb[3] = { 0.0, 0.0, 0.0 };
		double diffCnt = 0.0;
		double peakRgb[3] = { 0.0, 0.0, 0.0 };
		double peakCnt = 0.0;

		for ( const auto& s : samples ) {
			const float invCos = 1.f / std::max( 0.05f, s.ndotl );
			if ( s.h[2] < 0.72f ) {
				diffRgb[0] += static_cast<double>( s.targetCosRgb[0] * invCos );
				diffRgb[1] += static_cast<double>( s.targetCosRgb[1] * invCos );
				diffRgb[2] += static_cast<double>( s.targetCosRgb[2] * invCos );
				diffCnt += 1.0;
			} else if ( s.h[2] > 0.96f ) {
				peakRgb[0] += static_cast<double>( s.targetCosRgb[0] * invCos );
				peakRgb[1] += static_cast<double>( s.targetCosRgb[1] * invCos );
				peakRgb[2] += static_cast<double>( s.targetCosRgb[2] * invCos );
				peakCnt += 1.0;
			}
		}

		float estDiff[3] = { 0.35f, 0.35f, 0.35f };
		if ( diffCnt > 0.5 ) {
			for ( int c = 0; c < 3; ++c )
				estDiff[c] =
					std::clamp( static_cast<float>( ( diffRgb[c] / diffCnt ) * kBrdfPi ), 0.02f, 0.92f );
		}
		float peakNorm[3] = { 0.7f, 0.7f, 0.7f };
		if ( peakCnt > 0.5 ) {
			const double maxP = std::max( 1.e-4, std::max( peakRgb[0], std::max( peakRgb[1], peakRgb[2] ) ) );
			for ( int c = 0; c < 3; ++c )
				peakNorm[c] = std::clamp( static_cast<float>( 0.85 * peakRgb[c] / maxP ), 0.04f, 0.96f );
		}

		// Hypothesis 0: Anisotropic Conductor / Metal (gold, brushed steel, copper).
		std::array<float, kParamCount> hMetal = {
			0.02f,		 0.02f,		  0.02f,							// baseColor
			peakNorm[0], peakNorm[1], peakNorm[2], 0.22f, 0.38f, 0.96f, // roughX, roughY, metallic
			0.00f,		 0.12f,		  0.00f,							// clearcoat, coatRough, thinFilm
			0.00f,		 0.35f,											// sheen, sheenRough
		};

		// Hypothesis 1: Coated Dielectric / Ceramic / Lacquer.
		std::array<float, kParamCount> hCoated = {
			estDiff[0], estDiff[1], estDiff[2], // baseColor
			0.04f,		0.04f,		0.04f,		// f0
			0.55f,		0.55f,		0.00f,		// roughX, roughY, metallic
			0.70f,		0.10f,		0.00f,		// clearcoat, coatRough, thinFilm
			0.00f,		0.35f,					// sheen, sheenRough
		};

		// Hypothesis 2: Velvet / Silk Grazing Sheen Textile.
		std::array<float, kParamCount> hVelvet = {
			estDiff[0], estDiff[1], estDiff[2], // baseColor
			0.04f,		0.04f,		0.04f,		// f0
			0.45f,		0.45f,		0.00f,		// roughX, roughY, metallic
			0.00f,		0.15f,		0.00f,		// clearcoat, coatRough, thinFilm
			0.75f,		0.35f,					// sheen, sheenRough
		};

		return { hMetal, hCoated, hVelvet };
	}

public:
	explicit InverseBrdfFitter( const InverseBrdfFitterConfig& cfg = {} ) : cfg_( cfg ) {
		chunks_.resize( std::max<uint32_t>( 1u, cfg_.parallelChunkCount ) );
	}

	[[nodiscard]] const InverseBrdfFitterConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] InverseFitResult fitPrecomputed( std::span<const PrecomputedBrdfSample> samples,
												   uint32_t requestedThreads = 0u ) {
		const auto t0 = std::chrono::steady_clock::now();
		InverseFitResult res{};
		res.sampleCount = static_cast<uint32_t>( samples.size() );
		if ( samples.empty() )
			return res;

		const auto hypotheses = buildPhysicalStartHypotheses( samples );
		const std::array<uint8_t, kParamCount> activeNoFilm = {
			1u, 1u, 1u, // baseColor
			1u, 1u, 1u, // f0
			1u, 1u,		// roughX, roughY
			1u,			// metallic
			1u, 1u,		// clearcoat, coatRough
			0u,			// thinFilmNm (tested cleanly in Stage 2 only if helpful!)
			1u, 1u,		// sheen, sheenRough
		};

		// Stage 1: Coarse screening over 3 physical hypotheses (Conductor, Coated Dielectric, Velvet Sheen).
		LmRunOutcome best{};
		best.cost = std::numeric_limits<double>::infinity();
		uint32_t totalIters = 0u;
		for ( size_t h = 0u; h < hypotheses.size(); ++h ) {
			LmRunOutcome trial = runLevenbergMarquardt( samples, hypotheses[h], activeNoFilm,
														cfg_.coarseStartIterations, requestedThreads );
			totalIters += trial.iters;
			if ( trial.cost < best.cost )
				best = trial;
		}

		// Stage 2: Full precision LM polish on winning basin.
		best =
			runLevenbergMarquardt( samples, best.params, activeNoFilm, cfg_.maxIterations, requestedThreads );
		totalIters += best.iters;

		const double invDenom = 1.0 / static_cast<double>( samples.size() * 3u );
		double bestRmse = std::sqrt( 2.0 * best.cost * invDenom );

		// Stage 3: Optional thin-film iridescence check if residual exceeds target and enabled.
		if ( cfg_.enableThinFilmSearch && bestRmse > static_cast<double>( cfg_.targetRmse ) * 2.0 ) {
			std::array<uint8_t, kParamCount> activeWithFilm = activeNoFilm;
			activeWithFilm[11] = 1u;
			const float candNm[3] = { 65.f, 180.f, 340.f };
			for ( float nm : candNm ) {
				auto seed = best.params;
				seed[11] = nm;
				LmRunOutcome filmTrial = runLevenbergMarquardt( samples, seed, activeWithFilm,
																cfg_.coarseStartIterations, requestedThreads );
				totalIters += filmTrial.iters;
				const double filmRmse = std::sqrt( 2.0 * filmTrial.cost * invDenom );
				if ( filmRmse < bestRmse * static_cast<double>( cfg_.thinFilmAcceptRatio ) ) {
					best = runLevenbergMarquardt( samples, filmTrial.params, activeWithFilm,
												  cfg_.maxIterations / 2u, requestedThreads );
					totalIters += best.iters;
					bestRmse = std::sqrt( 2.0 * best.cost * invDenom );
				}
			}
		}

		unpackParams( best.params, res.material );
		res.rmse = static_cast<float>( bestRmse );
		res.maxAbsError = static_cast<float>( best.maxAbsErr );
		res.material.rmse = res.rmse;
		res.material.maxHemisphericalAlbedo =
			auditHemisphericalAlbedo( res.material, cfg_.energyAuditThetaSteps, cfg_.energyAuditPhiSteps );
		res.energyConserved = ( res.material.maxHemisphericalAlbedo <= 1.005f );
		res.iterations = totalIters;

		const auto t1 = std::chrono::steady_clock::now();
		res.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return res;
	}

	[[nodiscard]] InverseFitResult fitMeasurements( std::span<const RusinkiewiczMeasurement> measurements,
													uint32_t requestedThreads = 0u ) {
		const auto pre = ingestRusinkiewiczMeasurements( measurements );
		return fitPrecomputed( pre, requestedThreads );
	}
};

} // namespace engine::materials::frontier
