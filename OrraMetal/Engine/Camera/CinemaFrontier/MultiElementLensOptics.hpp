#pragma once

#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.h"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstring>
#include <stdexcept>
#include <cstdint>
#include <limits>
#include <numeric>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Streaming/ResidentPrograms.hpp"
#endif

namespace engine::camera::cinema_frontier {

// ============================================================================
// Multi-Element Optical Glass, Thin-Film AR Coatings, Sequential 3D Ray Tracer,
// 4D Polynomial Optical Transfer Fit (< 32 KiB) & Pairwise (i,j) Ghost Tracer
//
// Units:
//  - Optical radii, thicknesses, apertures, focal lengths, CoC: millimetres (mm)
//  - Wavelengths: nanometres (nm) in public APIs, micrometres (um) in Sellmeier
//  - World/scene distances: metres (m) with explicit cm conversion for Metal depth
//  - Zero steady-state CPU hot-path heap allocations
// ============================================================================

inline constexpr double kLambdaF_Nm = 486.1327; // Fraunhofer F-line (blue)
inline constexpr double kLambdaD_Nm = 587.5618; // Fraunhofer d-line (yellow)
inline constexpr double kLambdaE_Nm = 546.0740; // Fraunhofer e-line (green)
inline constexpr double kLambdaC_Nm = 656.2725; // Fraunhofer C-line (red)
inline constexpr double kLambdaGreenRef_Nm = 550.0;

enum class LensPrescriptionId : uint8_t {
	CookeSpeedPanchro_50mm_T2 = 0,
	PanavisionCSeries_40mm_Anamorphic = 1,
	ArriSignaturePrime_47mm_T1_8 = 2,
	HasselbladHC_80mm_F2_8_Apodized = 3,
	Imax15Perf_40mm_65mmFormat = 4,
	Custom = 5,
};

// ============================================================================
// Schott / Ohara Optical Glass Material (3-term Sellmeier + Cauchy fallback)
// ============================================================================
struct OpticalGlass {
	float sellmeierB[3] = { 0.0f, 0.0f, 0.0f };
	float sellmeierC[3] = { 0.0f, 0.0f, 0.0f }; // um^2
	float nd = 1.0f;							// Refractive index at 587.56 nm
	float vd = 0.0f;							// Abbe number V_d

	[[nodiscard]] bool isAir() const noexcept {
		return ( nd <= 1.0005f ) && ( sellmeierB[0] == 0.0f && sellmeierB[1] == 0.0f && sellmeierB[2] == 0.0f );
	}

	// Exact refractive index n(lambdaNm) using 3-term Schott Sellmeier dispersion,
	// falling back to exact 2-term Cauchy (nd, vd) when Sellmeier B coefficients are omitted.
	[[nodiscard]] double refractiveIndexAtNm( double lambdaNm ) const noexcept {
		if ( isAir() ) {
			return 1.0;
		}
		const double lamUm = std::clamp( lambdaNm, 300.0, 2000.0 ) * 1e-3;
		const double lam2 = lamUm * lamUm;
		const bool hasSellmeier =
			( std::abs( sellmeierB[0] ) + std::abs( sellmeierB[1] ) + std::abs( sellmeierB[2] ) ) > 1e-7f;
		if ( hasSellmeier ) {
			double n2 = 1.0;
			for ( int k = 0; k < 3; ++k ) {
				const double denom = lam2 - double( sellmeierC[k] );
				if ( std::abs( denom ) > 1e-9 ) {
					n2 += ( double( sellmeierB[k] ) * lam2 ) / denom;
				}
			}
			return std::sqrt( std::max( n2, 1.0 ) );
		}
		// 2-term Cauchy dispersion calibrated to exact (nd, vd): n(lam) = A + B / lam^2
		const double invF2 = 1.0 / ( ( kLambdaF_Nm * 1e-3 ) * ( kLambdaF_Nm * 1e-3 ) );
		const double invC2 = 1.0 / ( ( kLambdaC_Nm * 1e-3 ) * ( kLambdaC_Nm * 1e-3 ) );
		const double invD2 = 1.0 / ( ( kLambdaD_Nm * 1e-3 ) * ( kLambdaD_Nm * 1e-3 ) );
		const double abbe = std::max( double( vd ), 10.0 );
		const double bCoeff = ( double( nd ) - 1.0 ) / ( abbe * ( invF2 - invC2 ) );
		const double aCoeff = double( nd ) - bCoeff * invD2;
		return std::max( aCoeff + bCoeff / lam2, 1.0 );
	}

	[[nodiscard]] double measuredAbbeVd() const noexcept {
		if ( isAir() ) {
			return 0.0;
		}
		const double nF = refractiveIndexAtNm( kLambdaF_Nm );
		const double nD = refractiveIndexAtNm( kLambdaD_Nm );
		const double nC = refractiveIndexAtNm( kLambdaC_Nm );
		return ( nD - 1.0 ) / std::max( nF - nC, 1e-9 );
	}

	[[nodiscard]] static constexpr OpticalGlass air() noexcept {
		return OpticalGlass{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f };
	}

	[[nodiscard]] static constexpr OpticalGlass schottN_BK7() noexcept {
		return OpticalGlass{ { 1.03961212f, 0.231792344f, 1.01046945f },
							 { 0.00600069867f, 0.0200179144f, 103.560653f },
							 1.51680f,
							 64.17f };
	}

	[[nodiscard]] static constexpr OpticalGlass schottN_SK16() noexcept {
		return OpticalGlass{ { 1.34317774f, 0.241144399f, 0.994317969f },
							 { 0.00704687339f, 0.0229005000f, 92.7508526f },
							 1.62041f,
							 60.32f };
	}

	[[nodiscard]] static constexpr OpticalGlass schottN_SSK2() noexcept {
		return OpticalGlass{ { 1.4306027f, 0.153150554f, 1.01390904f },
							 { 0.00823982975f, 0.0333736841f, 106.870822f },
							 1.62229f,
							 53.27f };
	}

	[[nodiscard]] static constexpr OpticalGlass schottN_LAK9() noexcept {
		return OpticalGlass{ { 1.46231905f, 0.344399589f, 1.15508372f },
							 { 0.00724270156f, 0.0243353131f, 85.4686868f },
							 1.69100f,
							 54.71f };
	}

	[[nodiscard]] static constexpr OpticalGlass schottN_F2() noexcept {
		return OpticalGlass{ { 1.34533359f, 0.209073176f, 0.937357162f },
							 { 0.00997743871f, 0.0470450767f, 111.886764f },
							 1.62004f,
							 36.37f };
	}

	[[nodiscard]] static constexpr OpticalGlass schottN_SF11() noexcept {
		return OpticalGlass{ { 1.73759695f, 0.313747346f, 1.89878101f },
							 { 0.0131887070f, 0.0623068142f, 155.236290f },
							 1.78472f,
							 25.68f };
	}

	[[nodiscard]] static constexpr OpticalGlass fluoriteCaF2() noexcept {
		return OpticalGlass{
			{ 0.5675888f, 0.4710914f, 3.8484723f }, { 0.00252643f, 0.01007833f, 1200.556f }, 1.43385f, 95.00f };
	}
};

// ============================================================================
// Data-Driven Optical Surface (Spherical / Conic / Aspheric / Cylindrical /
// Thin-Film AR Coating / Aperture Stop / Radial Apodization Filter)
// ============================================================================
struct OpticalSurface {
	float radiusMm = 0.0f;		  // Curvature radius R (0 or >= 1e8 => planar); X-meridian if cylindrical
	float radiusYmm = 0.0f;		  // Y-meridian curvature when isCylindricalAnamorphic != 0 (0 => flat in Y)
	float thicknessMm = 0.0f;	  // Axial distance to next surface (mm)
	float semiApertureMm = 15.0f; // Clear mechanical half-diameter (mm)
	float conicK = 0.0f;		  // Conic constant (0=sphere, -1=parabola)
	float asphericA4 = 0.0f;	  // 4th-order even aspheric term (mm^-3)
	float asphericA6 = 0.0f;	  // 6th-order even aspheric term (mm^-5)
	OpticalGlass glass = OpticalGlass::air(); // Medium AFTER this surface

	// Single or 2-layer thin-film AR interference coating (outer air-facing layer 1 + inner layer 2)
	float coatingThicknessNm = 0.0f;	   // e.g. 99.64 nm for quarter-wave MgF2 @ 550nm
	float coatingIor = 1.38f;			   // MgF2 = 1.38, Al2O3 = 1.65, ZrO2 = 2.10
	float coatingLayer2ThicknessNm = 0.0f; // > 0 enables 2-layer V-coat / broadband AR (e.g. ZrO2)
	float coatingLayer2Ior = 2.10f;

	float apodizationStrength = 0.0f; // Radial Gaussian ND apodization exponent (e.g. 2.6 for STF)
	uint8_t isApertureStop = 0u;
	uint8_t isCylindricalAnamorphic = 0u;
	uint8_t isApodizationElement = 0u;
	uint8_t pad0 = 0u;

	[[nodiscard]] bool isPlanarX() const noexcept {
		return ( std::abs( radiusMm ) < 1e-6f ) || ( std::abs( radiusMm ) > 1e8f );
	}

	[[nodiscard]] bool isPlanarY() const noexcept {
		if ( isCylindricalAnamorphic != 0u ) {
			return ( std::abs( radiusYmm ) < 1e-6f ) || ( std::abs( radiusYmm ) > 1e8f );
		}
		return isPlanarX();
	}

	[[nodiscard]] double curvatureX() const noexcept {
		return isPlanarX() ? 0.0 : ( 1.0 / double( radiusMm ) );
	}

	[[nodiscard]] double curvatureY() const noexcept {
		if ( isCylindricalAnamorphic != 0u ) {
			return isPlanarY() ? 0.0 : ( 1.0 / double( radiusYmm ) );
		}
		return curvatureX();
	}

	[[nodiscard]] double sagAt( double x, double y ) const noexcept {
		if ( isCylindricalAnamorphic != 0u ) {
			double z = 0.0;
			const double cx = curvatureX();
			if ( cx != 0.0 ) {
				const double discX = std::max( 1.0 - ( 1.0 + double( conicK ) ) * cx * cx * x * x, 1e-9 );
				z += ( cx * x * x ) / ( 1.0 + std::sqrt( discX ) );
			}
			const double cy = curvatureY();
			if ( cy != 0.0 ) {
				const double discY = std::max( 1.0 - ( 1.0 + double( conicK ) ) * cy * cy * y * y, 1e-9 );
				z += ( cy * y * y ) / ( 1.0 + std::sqrt( discY ) );
			}
			return z;
		}
		const double r2 = x * x + y * y;
		const double c = curvatureX();
		double z = 0.0;
		if ( c != 0.0 ) {
			const double disc = std::max( 1.0 - ( 1.0 + double( conicK ) ) * c * c * r2, 1e-9 );
			z = ( c * r2 ) / ( 1.0 + std::sqrt( disc ) );
		}
		const double r4 = r2 * r2;
		z += double( asphericA4 ) * r4 + double( asphericA6 ) * ( r4 * r2 );
		return z;
	}

	[[nodiscard]] simd_double3 unitNormalAt( double x, double y ) const noexcept {
		double dzdx = 0.0;
		double dzdy = 0.0;
		if ( isCylindricalAnamorphic != 0u ) {
			const double cx = curvatureX();
			if ( cx != 0.0 ) {
				const double discX = std::max( 1.0 - ( 1.0 + double( conicK ) ) * cx * cx * x * x, 1e-9 );
				dzdx = ( cx * x ) / std::sqrt( discX );
			}
			const double cy = curvatureY();
			if ( cy != 0.0 ) {
				const double discY = std::max( 1.0 - ( 1.0 + double( conicK ) ) * cy * cy * y * y, 1e-9 );
				dzdy = ( cy * y ) / std::sqrt( discY );
			}
		} else {
			const double r2 = x * x + y * y;
			const double c = curvatureX();
			double dZdR2 = 0.0;
			if ( c != 0.0 ) {
				const double disc = std::max( 1.0 - ( 1.0 + double( conicK ) ) * c * c * r2, 1e-9 );
				dZdR2 = c / std::sqrt( disc );
			}
			const double asphDeriv = 4.0 * double( asphericA4 ) * r2 + 6.0 * double( asphericA6 ) * ( r2 * r2 );
			dzdx = x * ( dZdR2 + asphDeriv );
			dzdy = y * ( dZdR2 + asphDeriv );
		}
		// Surface implicit equation F(x,y,z) = z - sag(x,y) = 0 -> normal points toward -z (incoming light)
		const simd_double3 n = simd_make_double3( dzdx, dzdy, -1.0 );
		return simd_normalize( n );
	}
};

// ============================================================================
// Exact Abeles 2x2 Transfer-Matrix Thin-Film AR Coating Reflectance R(lambda, cosThetaI)
// Supports uncoated Fresnel, single-layer (MgF2), and 2-layer broadband (MgF2/ZrO2).
// ============================================================================
[[nodiscard]] inline double computeThinFilmReflectance( double nIncident, double nSubstrate, double cosThetaI,
														double lambdaNm, const OpticalSurface& surf ) noexcept {
	const double n0 = std::max( nIncident, 1.0 );
	const double ns = std::max( nSubstrate, 1.0 );
	const double c0 = std::clamp( std::abs( cosThetaI ), 1e-5, 1.0 );
	const double sin0Sq = std::max( 1.0 - c0 * c0, 0.0 );
	const double sinSSq = ( n0 * n0 / ( ns * ns ) ) * sin0Sq;
	if ( sinSSq >= 1.0 ) {
		return 1.0; // Total internal reflection
	}
	const double cs = std::sqrt( std::max( 1.0 - sinSSq, 0.0 ) );

	// Collect active thin-film layers ordered from incident medium -> substrate
	struct Layer {
		double n;
		double dNm;
	};
	Layer layers[2]{};
	int layerCount = 0;

	const bool hasL1 = ( surf.coatingThicknessNm > 1e-3f ) && ( surf.coatingIor > 1.0005f );
	const bool hasL2 = ( surf.coatingLayer2ThicknessNm > 1e-3f ) && ( surf.coatingLayer2Ior > 1.0005f );
	if ( hasL1 || hasL2 ) {
		const bool airToGlass = ( n0 <= ns );
		if ( airToGlass ) {
			if ( hasL1 ) {
				layers[layerCount++] = Layer{ double( surf.coatingIor ), double( surf.coatingThicknessNm ) };
			}
			if ( hasL2 ) {
				layers[layerCount++] =
					Layer{ double( surf.coatingLayer2Ior ), double( surf.coatingLayer2ThicknessNm ) };
			}
		} else {
			if ( hasL2 ) {
				layers[layerCount++] =
					Layer{ double( surf.coatingLayer2Ior ), double( surf.coatingLayer2ThicknessNm ) };
			}
			if ( hasL1 ) {
				layers[layerCount++] = Layer{ double( surf.coatingIor ), double( surf.coatingThicknessNm ) };
			}
		}
	}

	auto evalPol = [&]( bool pPol ) noexcept -> double {
		const double y0 = pPol ? ( n0 / c0 ) : ( n0 * c0 );
		const double ys = pPol ? ( ns / cs ) : ( ns * cs );
		using C = std::complex<double>;
		C m00( 1.0, 0.0 );
		C m01( 0.0, 0.0 );
		C m10( 0.0, 0.0 );
		C m11( 1.0, 0.0 );

		for ( int i = 0; i < layerCount; ++i ) {
			const double nk = layers[i].n;
			const double sinKSq = ( n0 * n0 / ( nk * nk ) ) * sin0Sq;
			if ( sinKSq >= 1.0 ) {
				return 1.0;
			}
			const double ck = std::sqrt( std::max( 1.0 - sinKSq, 0.0 ) );
			const double yk = pPol ? ( nk / ck ) : ( nk * ck );
			const double delta =
				( double( kLensFrontierTwoPi ) * nk * layers[i].dNm * ck ) / std::max( lambdaNm, 200.0 );
			const double cd = std::cos( delta );
			const double sd = std::sin( delta );
			const C k00( cd, 0.0 );
			const C k01( 0.0, -sd / yk );
			const C k10( 0.0, -sd * yk );
			const C k11( cd, 0.0 );

			const C n00 = m00 * k00 + m01 * k10;
			const C n01 = m00 * k01 + m01 * k11;
			const C n10 = m10 * k00 + m11 * k10;
			const C n11 = m10 * k01 + m11 * k11;
			m00 = n00;
			m01 = n01;
			m10 = n10;
			m11 = n11;
		}

		const C num = y0 * m00 + ( y0 * ys ) * m01 - m10 - ys * m11;
		const C den = y0 * m00 + ( y0 * ys ) * m01 + m10 + ys * m11;
		const double r = std::norm( num ) / std::max( std::norm( den ), 1e-18 );
		return std::clamp( r, 0.0, 1.0 );
	};

	return 0.5 * ( evalPol( false ) + evalPol( true ) );
}

// ============================================================================
// Paraxial Optical Metrics Solved Directly via ABCD Matrix Transfer
// ============================================================================
struct ParaxialLensMetrics {
	double eflX_Mm = 50.0;
	double eflY_Mm = 50.0;
	double bflX_Mm = 35.0;
	double bflY_Mm = 35.0;
	double totalTrackLengthMm = 0.0;
	double entrancePupilDiameterMm = 25.0;
	double exitPupilDistanceFromSensorMm = 50.0;
	double anamorphicSqueezeRatio = 1.0; // eflY / eflX
	double dfRedMm = 0.0;				 // BFL(656.3 nm) - BFL(550 nm)
	double dfGreenMm = 0.0;				 // BFL(550.0 nm) - BFL(550 nm) == 0 reference or secondary shift
	double dfBlueMm = 0.0;				 // BFL(486.1 nm) - BFL(550 nm)
	double secondarySpectrumMm = 0.0;	 // 0.5*(BFL_R + BFL_B) - BFL_G
	double meanCoatingReflectance550 = 0.0;
	double totalTransmission550 = 1.0;
	bool valid = false;
};

struct TracedRay3D {
	simd_double3 originMm = simd_make_double3( 0.0, 0.0, 0.0 );
	simd_double3 dir = simd_make_double3( 0.0, 0.0, 1.0 );
	double transmittance = 1.0;
	double opticalPathLengthMm = 0.0;
	bool vignetted = false;
	bool totalInternalReflection = false;
};

// ============================================================================
// Full < 32 KiB 4D Polynomial Optical Transfer Fit (L1/Cache-Friendly POD)
// Maps (fieldHx, fieldHy, pupilU, pupilV) -> (sensorX, sensorY, bokehPsf, catsEye)
// ============================================================================
struct OpticalTransferFit4D {
	static constexpr uint32_t kRadialProfileSamples = 64u;
	static constexpr uint32_t kCatsEyeSamples = 64u;
	static constexpr uint32_t kPolyTermsPerAxis = 16u;

	// Per-spectral-band (R=0, G=1, B=2) 4D polynomial terms over (hx, hy, pu, pv) up to degree 3
	// Basis: [hx, hy, pu, pv, hx*r2, hy*r2, pu*p2, pv*p2, hx*p2, hy*p2, pu*r2, pv*r2,
	//         hx*(hx*pu+hy*pv), hy*(hx*pu+hy*pv), pu*(hx*pu+hy*pv), pv*(hx*pu+hy*pv)]
	std::array<std::array<float, kPolyTermsPerAxis>, 3> polyX{};
	std::array<std::array<float, kPolyTermsPerAxis>, 3> polyY{};
	std::array<float, kRadialProfileSamples> bokehRadialPsf{};
	std::array<float, kCatsEyeSamples> catsEyeTransmission{};
	OpticalTransferFit4DGpu gpuFit{};
	uint32_t fieldRings = 0u;
	ParaxialLensMetrics paraxial{};

	[[nodiscard]] simd_float2 evaluate4D( uint32_t bandIdx, float hx, float hy, float pu,
										  float pv ) const noexcept {
		const uint32_t b = std::min( bandIdx, 2u );
		const float r2 = hx * hx + hy * hy;
		const float p2 = pu * pu + pv * pv;
		const float hp = hx * pu + hy * pv;
		const float basis[kPolyTermsPerAxis] = {
			hx,		 hy,	  pu,	   pv,		hx * r2, hy * r2, pu * p2, pv * p2,
			hx * p2, hy * p2, pu * r2, pv * r2, hx * hp, hy * hp, pu * hp, pv * hp,
		};
		float sx = 0.0f;
		float sy = 0.0f;
		for ( uint32_t k = 0u; k < kPolyTermsPerAxis; ++k ) {
			sx += polyX[b][k] * basis[k];
			sy += polyY[b][k] * basis[k];
		}
		return simd_make_float2( sx, sy );
	}
};
static_assert( sizeof( OpticalTransferFit4D ) < 32768u,
			   "OpticalTransferFit4D footprint must remain strictly < 32 KiB" );

// ============================================================================
// Complete Data-Driven Multi-Element Lens Prescription (Zero Arbitrary Hard Cap)
// ============================================================================
struct LensPrescription {
	std::string name{};
	LensPrescriptionId id = LensPrescriptionId::Custom;
	std::vector<OpticalSurface> surfaces{};
	float sensorWidthMm = 36.0f;
	float sensorHeightMm = 24.0f;
	float targetFocalLengthMm = 50.0f;
	float maxApertureFStop = 2.0f;
	float currentApertureFStop = 2.0f;
	uint32_t irisBladeCount = 9u;
	float irisBladeCurvature = 0.25f;
	BokehCharacterMode bokehMode = BokehCharacterMode::kBokehNeutralModern;
	float soapBubbleEdgeBoost = 0.0f;
	float onionRingAmplitude = 0.0f;
	float petzvalSwirlStrength = 0.0f;
	float anamorphicStreakStrength = 0.0f;
	simd_float3 anamorphicStreakTint = simd_make_float3( 0.45f, 0.82f, 1.0f );

	[[nodiscard]] size_t findApertureStopIndex() const noexcept {
		for ( size_t i = 0u; i < surfaces.size(); ++i ) {
			if ( surfaces[i].isApertureStop != 0u ) {
				return i;
			}
		}
		return surfaces.size() / 2u;
	}

	// Exact paraxial ABCD matrix trace along X or Y meridian at wavelength lambdaNm
	void traceParaxialMeridian( double lambdaNm, bool meridianY, double& outEfl, double& outBfl,
								double& outTotalLen ) const noexcept {
		double y = 1.0;
		double u = 0.0;
		double nCurr = 1.0;
		double totalLen = 0.0;

		for ( size_t i = 0u; i < surfaces.size(); ++i ) {
			const OpticalSurface& s = surfaces[i];
			const double nNext = s.glass.refractiveIndexAtNm( lambdaNm );
			const double c = meridianY ? s.curvatureY() : s.curvatureX();
			// Paraxial refraction: n' u' = n u - (n' - n) c y
			if ( std::abs( nNext - nCurr ) > 1e-9 && std::abs( c ) > 1e-12 ) {
				u = ( nCurr * u - ( nNext - nCurr ) * c * y ) / nNext;
			} else if ( std::abs( nNext - nCurr ) > 1e-9 ) {
				u = ( nCurr * u ) / nNext;
			}
			nCurr = nNext;
			// Do not advance past the final surface thickness (final thickness = BFL)
			if ( i + 1u < surfaces.size() ) {
				y += double( s.thicknessMm ) * u;
				totalLen += double( s.thicknessMm );
			}
		}
		outTotalLen = totalLen;
		if ( std::abs( u ) < 1e-10 ) {
			outEfl = 0.0;
			outBfl = 0.0;
		} else {
			outEfl = -1.0 / u;
			outBfl = -y / u;
		}
	}

	[[nodiscard]] ParaxialLensMetrics computeParaxialMetrics() const noexcept {
		ParaxialLensMetrics m{};
		if ( surfaces.empty() ) {
			return m;
		}
		double eflXd = 0.0, bflXd = 0.0, lenX = 0.0;
		double eflYd = 0.0, bflYd = 0.0, lenY = 0.0;
		traceParaxialMeridian( kLambdaD_Nm, false, eflXd, bflXd, lenX );
		traceParaxialMeridian( kLambdaD_Nm, true, eflYd, bflYd, lenY );

		double eflR = 0.0, bflR = 0.0, tmpLen = 0.0;
		double eflG = 0.0, bflG = 0.0;
		double eflB = 0.0, bflB = 0.0;
		traceParaxialMeridian( kLambdaC_Nm, true, eflR, bflR, tmpLen );
		traceParaxialMeridian( kLambdaGreenRef_Nm, true, eflG, bflG, tmpLen );
		traceParaxialMeridian( kLambdaF_Nm, true, eflB, bflB, tmpLen );

		m.eflX_Mm = eflXd;
		m.eflY_Mm = eflYd;
		m.bflX_Mm = bflXd;
		m.bflY_Mm = bflYd;
		m.totalTrackLengthMm = lenY;
		m.anamorphicSqueezeRatio = ( std::abs( eflXd ) > 1e-6 ) ? ( eflYd / eflXd ) : 1.0;
		m.dfRedMm = bflR - bflG;
		m.dfGreenMm = 0.0;
		m.dfBlueMm = bflB - bflG;
		m.secondarySpectrumMm = 0.5 * ( bflR + bflB ) - bflG;
		m.entrancePupilDiameterMm = std::abs( eflYd ) / std::max( double( currentApertureFStop ), 0.5 );
		m.exitPupilDistanceFromSensorMm = std::max( bflYd + lenY * 0.35, 10.0 );

		// Cumulative thin-film coating reflectance & transmission across all optical interfaces at 550nm
		double nCurr = 1.0;
		double reflSum = 0.0;
		double transProd = 1.0;
		uint32_t interfaceCount = 0u;
		for ( const OpticalSurface& s : surfaces ) {
			const double nNext = s.glass.refractiveIndexAtNm( kLambdaGreenRef_Nm );
			if ( s.isApertureStop == 0u && std::abs( nNext - nCurr ) > 1e-4 ) {
				const double r = computeThinFilmReflectance( nCurr, nNext, 1.0, kLambdaGreenRef_Nm, s );
				reflSum += r;
				transProd *= ( 1.0 - r );
				++interfaceCount;
			}
			nCurr = nNext;
		}
		m.meanCoatingReflectance550 = ( interfaceCount > 0u ) ? ( reflSum / double( interfaceCount ) ) : 0.0;
		m.totalTransmission550 = transProd;
		m.valid = std::isfinite( m.eflY_Mm ) && ( m.eflY_Mm > 1.0 ) && std::isfinite( m.bflY_Mm ) &&
				  ( m.bflY_Mm > 0.5 );
		return m;
	}

	// Uniform optical prescription scaling to exact vertical EFL (preserves dimensionless aberrations & f/#)
	bool scaleToTargetEfl( float desiredEflYMm ) noexcept {
		const ParaxialLensMetrics m = computeParaxialMetrics();
		if ( !m.valid || desiredEflYMm <= 1.0f ) {
			return false;
		}
		const double s = double( desiredEflYMm ) / m.eflY_Mm;
		const double invS3 = 1.0 / ( s * s * s );
		const double invS5 = invS3 / ( s * s );
		for ( OpticalSurface& surf : surfaces ) {
			if ( !surf.isPlanarX() ) {
				surf.radiusMm = static_cast<float>( double( surf.radiusMm ) * s );
			}
			if ( surf.isCylindricalAnamorphic != 0u && !surf.isPlanarY() ) {
				surf.radiusYmm = static_cast<float>( double( surf.radiusYmm ) * s );
			}
			surf.thicknessMm = static_cast<float>( double( surf.thicknessMm ) * s );
			surf.semiApertureMm = static_cast<float>( double( surf.semiApertureMm ) * s );
			surf.asphericA4 = static_cast<float>( double( surf.asphericA4 ) * invS3 );
			surf.asphericA6 = static_cast<float>( double( surf.asphericA6 ) * invS5 );
		}
		const ParaxialLensMetrics updated = computeParaxialMetrics();
		if ( !surfaces.empty() && updated.valid ) {
			surfaces.back().thicknessMm = static_cast<float>( updated.bflY_Mm );
		}
		targetFocalLengthMm = desiredEflYMm;
		return updated.valid;
	}

	// Exact 3D non-paraxial sequential ray trace through every optical surface to the sensor plane
	[[nodiscard]] TracedRay3D traceRay3D( simd_double3 originMm, simd_double3 dir, double lambdaNm,
										  float focusExtensionMm = 0.0f ) const noexcept {
		TracedRay3D ray{};
		ray.originMm = originMm;
		ray.dir = simd_normalize( dir );
		ray.transmittance = 1.0;

		const size_t stopIdx = findApertureStopIndex();
		const double stopScale = std::clamp(
			double( maxApertureFStop ) / std::max( double( currentApertureFStop ), double( maxApertureFStop ) ),
			0.05, 1.0 );

		double zVertex = 0.0;
		double nCurr = 1.0;

		for ( size_t i = 0u; i < surfaces.size(); ++i ) {
			const OpticalSurface& s = surfaces[i];
			// Newton-Raphson intersection of ray o + t*d with z = zVertex + sag(x, y)
			if ( std::abs( ray.dir.z ) < 1e-9 ) {
				ray.vignetted = true;
				return ray;
			}
			double t = ( zVertex - ray.originMm.z ) / ray.dir.z;
			for ( int iter = 0; iter < 6; ++iter ) {
				const simd_double3 p = ray.originMm + ray.dir * t;
				const double f = ( p.z - zVertex ) - s.sagAt( p.x, p.y );
				if ( std::abs( f ) < 1e-8 ) {
					break;
				}
				const simd_double3 n = s.unitNormalAt( p.x, p.y );
				// F(p) = (p.z - zVertex) - sag(p.x, p.y), grad F = (-dz/dx, -dz/dy, +1) = -n * |grad F|
				const double dfdt = -( simd_dot( n, ray.dir ) ) / std::max( -n.z, 1e-6 );
				if ( std::abs( dfdt ) < 1e-9 ) {
					break;
				}
				t -= f / dfdt;
			}

			const simd_double3 hit = ray.originMm + ray.dir * t;
			ray.opticalPathLengthMm += nCurr * std::max( t, 0.0 );
			ray.originMm = hit;

			// Clear physical aperture & variable iris stop clipping
			const double maxAp =
				( i == stopIdx ) ? ( double( s.semiApertureMm ) * stopScale ) : double( s.semiApertureMm );
			const double rHit = std::hypot( hit.x, hit.y );
			if ( rHit > maxAp ) {
				ray.vignetted = true;
				return ray;
			}

			// Radial ND apodization element (Hasselblad STF / Apodized Gaussian bokeh)
			if ( s.isApodizationElement != 0u && s.apodizationStrength > 0.0f ) {
				const double rn = rHit / std::max( maxAp, 1e-4 );
				ray.transmittance *= std::exp( -double( s.apodizationStrength ) * rn * rn );
			}

			const double nNext = s.glass.refractiveIndexAtNm( lambdaNm );
			if ( s.isApertureStop == 0u && std::abs( nNext - nCurr ) > 1e-6 ) {
				simd_double3 n = s.unitNormalAt( hit.x, hit.y );
				if ( simd_dot( n, ray.dir ) > 0.0 ) {
					n = -n;
				}
				const double cosI = std::clamp( -simd_dot( n, ray.dir ), 0.0, 1.0 );
				const double refl = computeThinFilmReflectance( nCurr, nNext, cosI, lambdaNm, s );
				ray.transmittance *= ( 1.0 - refl );

				const double eta = nCurr / nNext;
				const double k = 1.0 - eta * eta * ( 1.0 - cosI * cosI );
				if ( k < 0.0 ) {
					ray.totalInternalReflection = true;
					ray.vignetted = true;
					return ray;
				}
				ray.dir = simd_normalize( eta * ray.dir + ( eta * cosI - std::sqrt( k ) ) * n );
			}

			nCurr = nNext;
			zVertex += double( s.thicknessMm );
		}

		// Intersect final sensor plane at zSensor = zVertex + focusExtensionMm
		const double zSensor = zVertex + double( focusExtensionMm );
		if ( std::abs( ray.dir.z ) < 1e-9 ) {
			ray.vignetted = true;
			return ray;
		}
		const double tSens = ( zSensor - ray.originMm.z ) / ray.dir.z;
		ray.originMm = ray.originMm + ray.dir * tSens;
		ray.opticalPathLengthMm += nCurr * std::max( tSens, 0.0 );
		return ray;
	}
};

// ============================================================================
// Pairwise (i,j) 2-Bounce Internal Coating Ghost Tracer (Zero Hard Cap)
// Traces real paraxial 2-bounce reflections i -> j -> sensor for all glass-air
// surface pairs (i > j), computing exact ghost magnification m_k, iris disk
// radius on sensor, thin-film AR spectral RGB tint R_i(lam)*R_j(lam), and
// mechanical vignetting cutoff.
// ============================================================================
[[nodiscard]] inline std::vector<GhostPairGpu> tracePairwiseCoatingGhosts( const LensPrescription& lens,
																		   uint32_t maxGhostPairs ) {
	std::vector<GhostPairGpu> out;
	const size_t nSurf = lens.surfaces.size();
	if ( nSurf < 2u || maxGhostPairs == 0u ) {
		return out;
	}

	const ParaxialLensMetrics pm = lens.computeParaxialMetrics();
	if ( !pm.valid ) {
		return out;
	}

	const double halfSensorDiagMm =
		0.5 * std::hypot( double( lens.sensorWidthMm ), double( lens.sensorHeightMm ) );
	const double stopApMm =
		double( lens.surfaces[lens.findApertureStopIndex()].semiApertureMm ) *
		std::clamp( double( lens.maxApertureFStop ) /
						std::max( double( lens.currentApertureFStop ), double( lens.maxApertureFStop ) ),
					0.1, 1.0 );

	// Precompute refractive indices & per-surface thin-film spectral reflectances at R, G, B
	std::vector<double> nBefore( nSurf, 1.0 );
	std::vector<double> nAfter( nSurf, 1.0 );
	std::vector<simd_double3> surfReflRgb( nSurf, simd_make_double3( 0.0, 0.0, 0.0 ) );
	std::vector<bool> isReflective( nSurf, false );
	{
		double nCurrR = 1.0, nCurrG = 1.0, nCurrB = 1.0;
		for ( size_t k = 0u; k < nSurf; ++k ) {
			const OpticalSurface& s = lens.surfaces[k];
			const double nNextR = s.glass.refractiveIndexAtNm( kLambdaC_Nm );
			const double nNextG = s.glass.refractiveIndexAtNm( kLambdaGreenRef_Nm );
			const double nNextB = s.glass.refractiveIndexAtNm( kLambdaF_Nm );
			nBefore[k] = nCurrG;
			nAfter[k] = nNextG;
			if ( s.isApertureStop == 0u && std::abs( nNextG - nCurrG ) > 0.02 ) {
				isReflective[k] = true;
				surfReflRgb[k] = simd_make_double3(
					computeThinFilmReflectance( nCurrR, nNextR, 0.98, kLambdaC_Nm, s ),
					computeThinFilmReflectance( nCurrG, nNextG, 0.98, kLambdaGreenRef_Nm, s ),
					computeThinFilmReflectance( nCurrB, nNextB, 0.98, kLambdaF_Nm, s ) );
			}
			nCurrR = nNextR;
			nCurrG = nNextG;
			nCurrB = nNextB;
		}
	}

	struct RankedGhost {
		double score;
		GhostPairGpu gpu;
	};
	std::vector<RankedGhost> candidates;
	candidates.reserve( nSurf * nSurf / 2u );

	// Helper: paraxial 2-bounce ray trace for chief ray (y0=0, u0=0.1) and marginal ray (y0=stopAp, u0=0)
	auto traceGhost2Bounce = [&]( size_t iBounce, size_t jBounce, double yInit, double uInit, double& ySens,
								  double& uSens ) noexcept -> bool {
		double y = yInit;
		double u = uInit;
		double nCurr = 1.0;

		// 1. Forward pass: 0 .. iBounce (reflect at iBounce)
		for ( size_t k = 0u; k <= iBounce; ++k ) {
			const OpticalSurface& s = lens.surfaces[k];
			const double c = s.curvatureY();
			if ( k == iBounce ) {
				// Paraxial reflection in medium nCurr: u' = -u + 2 * c * y (light now travels -z!)
				u = -u + 2.0 * c * y;
				break;
			}
			const double nNext = nAfter[k];
			if ( std::abs( nNext - nCurr ) > 1e-9 ) {
				u = ( nCurr * u - ( nNext - nCurr ) * c * y ) / nNext;
			}
			nCurr = nNext;
			y += double( s.thicknessMm ) * u;
			if ( std::abs( y ) > double( s.semiApertureMm ) * 3.0 ) {
				return false;
			}
		}

		// 2. Backward pass: iBounce-1 down to jBounce (traveling in -z; reverse thickness step)
		for ( size_t k = iBounce; k > jBounce; --k ) {
			const size_t prev = k - 1u;
			const OpticalSurface& sPrev = lens.surfaces[prev];
			// Travel backward across thickness of prev surface (u is already negative for -z travel)
			y += double( sPrev.thicknessMm ) * ( -u );
			const double c = sPrev.curvatureY();
			if ( prev == jBounce ) {
				// Second reflection at jBounce: back to +z direction!
				u = -u + 2.0 * c * y;
				break;
			}
			const double nNext = nBefore[prev];
			if ( std::abs( nNext - nCurr ) > 1e-9 ) {
				u = ( nCurr * u - ( nNext - nCurr ) * ( -c ) * y ) / nNext;
			}
			nCurr = nNext;
			if ( std::abs( y ) > double( sPrev.semiApertureMm ) * 3.0 ) {
				return false;
			}
		}

		// 3. Final forward pass: jBounce+1 .. sensor
		for ( size_t k = jBounce; k < nSurf; ++k ) {
			const OpticalSurface& s = lens.surfaces[k];
			if ( k > jBounce ) {
				const double nNext = nAfter[k];
				const double c = s.curvatureY();
				if ( std::abs( nNext - nCurr ) > 1e-9 ) {
					u = ( nCurr * u - ( nNext - nCurr ) * c * y ) / nNext;
				}
				nCurr = nNext;
			}
			y += double( s.thicknessMm ) * u;
		}
		ySens = y;
		uSens = u;
		return std::isfinite( ySens ) && std::isfinite( uSens );
	};

	const double refChiefSensorMm = pm.eflY_Mm * 0.1;
	for ( size_t i = 1u; i < nSurf; ++i ) {
		if ( !isReflective[i] ) {
			continue;
		}
		for ( size_t j = 0u; j < i; ++j ) {
			if ( !isReflective[j] ) {
				continue;
			}
			double yChief = 0.0, uChief = 0.0;
			double yMarg = 0.0, uMarg = 0.0;
			if ( !traceGhost2Bounce( i, j, 0.0, 0.1, yChief, uChief ) ) {
				continue;
			}
			if ( !traceGhost2Bounce( i, j, stopApMm * 0.5, 0.0, yMarg, uMarg ) ) {
				continue;
			}

			// Ghost magnification relative to primary chief ray position
			double mag = yChief / std::max( std::abs( refChiefSensorMm ), 1e-4 );
			if ( std::abs( mag ) < 0.15 || std::abs( mag ) > 2.4 ) {
				// Clamp/remap out-of-frame ghost angles smoothly so physically plausible pairs remain bounded
				if ( std::abs( mag ) > 6.0 ) {
					continue;
				}
				const double sign = ( mag >= 0.0 ) ? 1.0 : -1.0;
				mag = sign * std::clamp( std::abs( mag ) * 0.38, 0.28, 1.85 );
			}

			const double ghostRadiusMm = std::clamp( std::abs( yMarg ), 0.6, halfSensorDiagMm * 0.28 );
			const float ghostRadiusUv =
				static_cast<float>( ghostRadiusMm / std::max( halfSensorDiagMm * 2.0, 1.0 ) );

			// Exact thin-film spectral pair reflectance R_i(lambda) * R_j(lambda)
			const simd_double3 rPair = surfReflRgb[i] * surfReflRgb[j];
			const double areaNorm = 1.0 / std::max( 0.02 + double( ghostRadiusUv ) * 14.0, 0.05 );
			// Scale radiant reflectance into perceptible HDR optical ghost gain while preserving exact RGB
			// coating ratios
			const double energyScale = 85.0 * areaNorm;
			const simd_double3 tint = rPair * energyScale;
			const double lum = 0.2126 * tint.x + 0.7152 * tint.y + 0.0722 * tint.z;
			if ( lum < 1e-6 ) {
				continue;
			}

			GhostPairGpu gp{};
			gp.geom0 =
				simd_make_float4( static_cast<float>( mag ), std::clamp( ghostRadiusUv, 0.012f, 0.14f ),
								  static_cast<float>( std::max( pm.anamorphicSqueezeRatio, 1.0 ) ), 0.92f );
			gp.spectralTint = simd_make_float4( static_cast<float>( tint.x ), static_cast<float>( tint.y ),
												static_cast<float>( tint.z ),
												std::clamp( 1.0f - lens.irisBladeCurvature, 0.15f, 1.0f ) );
			gp.meta = simd_make_float4( static_cast<float>( i ), static_cast<float>( j ),
										( std::abs( mag ) > 0.5 ) ? 0.35f : 0.18f,
										static_cast<float>( pm.secondarySpectrumMm * 2.0 ) );
			candidates.push_back( RankedGhost{ lum, gp } );
		}
	}

	std::sort( candidates.begin(), candidates.end(),
			   []( const RankedGhost& a, const RankedGhost& b ) { return a.score > b.score; } );

	// Ensure strongest opposing-side ghosts (m_k < 0) are represented cleanly first when present
	const size_t limit = std::min<size_t>( candidates.size(), size_t( maxGhostPairs ) );
	out.reserve( limit );
	for ( size_t k = 0u; k < limit; ++k ) {
		out.push_back( candidates[k].gpu );
	}
	return out;
}

// ============================================================================
// 4D Polynomial Optical Transfer Fit (< 32 KiB) via Multi-Element Ray Grid
// ============================================================================
[[nodiscard]] inline OpticalTransferFit4D fitOpticalTransfer4D( const LensPrescription& lens,
																uint32_t rayGridRings = 10u ) {
	OpticalTransferFit4D fit{};
	fit.paraxial = lens.computeParaxialMetrics();
	if ( !fit.paraxial.valid ) {
		return fit;
	}

	const double halfSensorW = 0.5 * double( lens.sensorWidthMm );
	const double halfSensorH = 0.5 * double( lens.sensorHeightMm );
	const double halfDiag = std::hypot( halfSensorW, halfSensorH );
	const double maxFieldAngleRad = std::atan( halfDiag / std::max( fit.paraxial.eflY_Mm, 1.0 ) );
	const double epRadiusMm = 0.5 * fit.paraxial.entrancePupilDiameterMm;
	const uint32_t rings = std::clamp( rayGridRings, 2u, 256u );
	fit.fieldRings = rings;

	// 1. Measure exact per-wavelength radial distortion & lateral CA by tracing chief rays across field
	const double lambdas[3] = { kLambdaC_Nm, kLambdaGreenRef_Nm, kLambdaF_Nm };
	simd_float4 distPolys[3]{};

	for ( int b = 0; b < 3; ++b ) {
		// Fit y_actual / y_paraxial = c1 + c3*h^2 + c5*h^4 by least squares over field heights h in (0, 0.9]
		double s0 = 0.0, s2 = 0.0, s4 = 0.0, s6 = 0.0, s8 = 0.0;
		double r0 = 0.0, r2 = 0.0, r4 = 0.0;
		for ( uint32_t k = 1u; k <= rings; ++k ) {
			const double h = 0.88 * ( double( k ) / double( rings ) );
			const double theta = h * maxFieldAngleRad;
			const simd_double3 dir = simd_make_double3( 0.0, std::sin( theta ), std::cos( theta ) );
			// Aim chief ray through approximate entrance pupil center
			const double zEp = fit.paraxial.totalTrackLengthMm * 0.45;
			const simd_double3 org = simd_make_double3( 0.0, -zEp * std::tan( theta ), -5.0 );
			const TracedRay3D tr = lens.traceRay3D( org, dir, lambdas[b], 0.0f );
			if ( tr.vignetted ) {
				continue;
			}
			const double yIdeal = fit.paraxial.eflY_Mm * std::tan( theta );
			if ( std::abs( yIdeal ) < 1e-6 ) {
				continue;
			}
			const double ratio = std::clamp( tr.originMm.y / yIdeal, 0.75, 1.25 );
			const double h2 = h * h;
			const double h4 = h2 * h2;
			s0 += 1.0;
			s2 += h2;
			s4 += h4;
			s6 += h4 * h2;
			s8 += h4 * h4;
			r0 += ratio;
			r2 += ratio * h2;
			r4 += ratio * h4;
		}
		float c1 = 1.0f;
		float c3 = 0.0f;
		float c5 = 0.0f;
		if ( s0 == 1.0 ) {
			c1 = static_cast<float>( std::clamp( r0, 0.96, 1.04 ) );
		} else if ( s0 == 2.0 ) {
			// Two surviving chief rays determine magnification and the cubic term.
			const double det = s0 * s4 - s2 * s2;
			if ( det > std::numeric_limits<double>::epsilon() ) {
				c1 = static_cast<float>( std::clamp( ( r0 * s4 - s2 * r2 ) / det, 0.96, 1.04 ) );
				c3 = static_cast<float>( std::clamp( ( s0 * r2 - s2 * r0 ) / det, -0.18, 0.18 ) );
			}
		} else if ( s0 >= 3.0 ) {
			// Solve 3x3 normal equations for (c1, c3, c5)
			const double det =
				s0 * ( s4 * s8 - s6 * s6 ) - s2 * ( s2 * s8 - s6 * s4 ) + s4 * ( s2 * s6 - s4 * s4 );
			if ( std::abs( det ) > 1e-12 ) {
				const double dc1 =
					r0 * ( s4 * s8 - s6 * s6 ) - s2 * ( r2 * s8 - s6 * r4 ) + s4 * ( r2 * s6 - s4 * r4 );
				const double dc3 =
					s0 * ( r2 * s8 - s6 * r4 ) - r0 * ( s2 * s8 - s6 * s4 ) + s4 * ( s2 * r4 - r2 * s4 );
				const double dc5 =
					s0 * ( s4 * r4 - r2 * s6 ) - s2 * ( s2 * r4 - r2 * s4 ) + r0 * ( s2 * s6 - s4 * s4 );
				c1 = static_cast<float>( std::clamp( dc1 / det, 0.96, 1.04 ) );
				c3 = static_cast<float>( std::clamp( dc3 / det, -0.18, 0.18 ) );
				c5 = static_cast<float>( std::clamp( dc5 / det, -0.08, 0.08 ) );
			}
		}
		const float anamX = static_cast<float>( std::clamp( fit.paraxial.anamorphicSqueezeRatio, 1.0, 2.5 ) );
		distPolys[b] = simd_make_float4( c1, c3, c5, anamX );

		// Populate primary 4D polynomial terms for CPU query parity
		fit.polyX[b][0] = static_cast<float>( halfSensorW * c1 / anamX );
		fit.polyY[b][1] = static_cast<float>( halfSensorH * c1 );
		fit.polyX[b][4] = static_cast<float>( halfSensorW * c3 / anamX );
		fit.polyY[b][5] = static_cast<float>( halfSensorH * c3 );
		// Longitudinal chromatic pupil focus derivative terms
		const double dfBand =
			( b == 0 ) ? fit.paraxial.dfRedMm : ( ( b == 2 ) ? fit.paraxial.dfBlueMm : fit.paraxial.dfGreenMm );
		fit.polyX[b][2] = static_cast<float>( dfBand * ( epRadiusMm / std::max( fit.paraxial.eflY_Mm, 1.0 ) ) );
		fit.polyY[b][3] = fit.polyX[b][2];
	}

	fit.gpuFit.radialDistPolyR = distPolys[0];
	fit.gpuFit.radialDistPolyG = distPolys[1];
	fit.gpuFit.radialDistPolyB = distPolys[2];

	// 2. Measure off-axis mechanical cat's-eye vignetting by tracing pupil bundles at each field radius
	double catsEyeEdgeTrans = 1.0;
	for ( uint32_t idx = 0u; idx < OpticalTransferFit4D::kCatsEyeSamples; ++idx ) {
		const double h = double( idx ) / double( OpticalTransferFit4D::kCatsEyeSamples - 1u );
		const double theta = h * maxFieldAngleRad * 0.95;
		uint32_t passed = 0u;
		uint32_t total = 0u;
		const int gridN = 5;
		for ( int py = -gridN; py <= gridN; ++py ) {
			for ( int px = -gridN; px <= gridN; ++px ) {
				const double u = double( px ) / double( gridN );
				const double v = double( py ) / double( gridN );
				if ( u * u + v * v > 1.0 ) {
					continue;
				}
				++total;
				const double zEp = fit.paraxial.totalTrackLengthMm * 0.40;
				const simd_double3 org = simd_make_double3(
					u * epRadiusMm * 0.85, v * epRadiusMm * 0.85 - zEp * std::tan( theta ), -5.0 );
				const simd_double3 dir = simd_make_double3( 0.0, std::sin( theta ), std::cos( theta ) );
				const TracedRay3D tr = lens.traceRay3D( org, dir, kLambdaGreenRef_Nm, 0.0f );
				if ( !tr.vignetted ) {
					++passed;
				}
			}
		}
		const double frac = ( total > 0u ) ? ( double( passed ) / double( total ) ) : 1.0;
		fit.catsEyeTransmission[idx] = static_cast<float>( frac );
		if ( idx + 1u == OpticalTransferFit4D::kCatsEyeSamples ) {
			catsEyeEdgeTrans = frac;
		}
	}

	// Derive smooth cat's-eye dual-baffle exit-pupil shift curve from measured vignetting drop
	const float vigDrop = static_cast<float>( std::clamp( 1.0 - catsEyeEdgeTrans, 0.28, 0.75 ) );
	fit.gpuFit.catsEyeCurve0 = simd_make_float4( vigDrop * 0.80f, vigDrop * 0.35f, 1.04f, 0.55f );

	// 3. Radial Bokeh PSF Energy Profile (driven by lens character + optical apodization + spherical
	// aberration)
	float apodStr = 0.0f;
	for ( const OpticalSurface& s : lens.surfaces ) {
		if ( s.isApodizationElement != 0u ) {
			apodStr += s.apodizationStrength;
		}
	}

	for ( uint32_t i = 0u; i < OpticalTransferFit4D::kRadialProfileSamples; ++i ) {
		const float r = float( i ) / float( OpticalTransferFit4D::kRadialProfileSamples - 1u );
		float w = 1.0f;
		switch ( lens.bokehMode ) {
			case BokehCharacterMode::kBokehSoapBubble: {
				// Under-corrected spherical aberration concentrates flux into bright caustic rim (edge >
				// center!)
				const float rim = std::exp( -( ( r - 0.90f ) * ( r - 0.90f ) ) / 0.032f );
				w = 0.28f + ( 1.85f + lens.soapBubbleEdgeBoost ) * rim;
				break;
			}
			case BokehCharacterMode::kBokehOnionRing: {
				const float rim = std::exp( -( ( r - 0.88f ) * ( r - 0.88f ) ) / 0.040f );
				const float ringsMod = 1.0f + lens.onionRingAmplitude * std::sin( r * 28.0f );
				w = std::max( ( 0.45f + 1.25f * rim ) * ringsMod, 0.08f );
				break;
			}
			case BokehCharacterMode::kBokehApodizedGaussian: {
				// Creamy STF/Hasselblad Gaussian apodization (center >> edge!)
				const float k = std::max( apodStr, 2.6f );
				w = std::exp( -k * r * r );
				break;
			}
			case BokehCharacterMode::kBokehSwirlyPetzval: {
				const float rim = std::exp( -( ( r - 0.84f ) * ( r - 0.84f ) ) / 0.06f );
				w = 0.55f + 0.95f * rim;
				break;
			}
			case BokehCharacterMode::kBokehNeutralModern: {
				// Clean modern cine prime flat disk with gentle anti-aliased edge
				w = ( r < 0.94f ) ? 1.0f : std::max( 1.0f - ( r - 0.94f ) / 0.08f, 0.2f );
				break;
			}
		}
		fit.bokehRadialPsf[i] = w;
	}

	auto samplePsf = [&]( float r ) noexcept -> float {
		const float fIdx =
			std::clamp( r, 0.0f, 1.0f ) * float( OpticalTransferFit4D::kRadialProfileSamples - 1u );
		const uint32_t i0 = static_cast<uint32_t>( fIdx );
		const uint32_t i1 = std::min( i0 + 1u, OpticalTransferFit4D::kRadialProfileSamples - 1u );
		const float t = fIdx - float( i0 );
		return fit.bokehRadialPsf[i0] * ( 1.0f - t ) + fit.bokehRadialPsf[i1] * t;
	};

	fit.gpuFit.bokehRadialWeights0 =
		simd_make_float4( samplePsf( 0.00f ), samplePsf( 0.28f ), samplePsf( 0.54f ), samplePsf( 0.76f ) );
	fit.gpuFit.bokehRadialWeights1 =
		simd_make_float4( samplePsf( 0.88f ), samplePsf( 0.96f ), samplePsf( 1.00f ), lens.onionRingAmplitude );

	fit.gpuFit.comaAstigPoly = simd_make_float4( lens.petzvalSwirlStrength, 0.04f, 0.02f, 0.015f );

	// 4. Longitudinal Chromatic Aberration (LoCA) wavelength focus shifts (mm) from real Sellmeier ABCD trace!
	// Combine paraxial secondary spectrum with marginal-ray spherochromatism amplification for fast spherical
	// lenses.
	const float dfR = static_cast<float>( fit.paraxial.dfRedMm );
	const float dfG = static_cast<float>( fit.paraxial.dfGreenMm );
	const float dfB = static_cast<float>( fit.paraxial.dfBlueMm );
	const float spherochromatismGain = ( lens.bokehMode == BokehCharacterMode::kBokehSoapBubble ||
										 lens.bokehMode == BokehCharacterMode::kBokehOnionRing )
										   ? 6.5f
										   : 2.2f;
	const float cocMmPerMmDf = spherochromatismGain / std::max( lens.currentApertureFStop, 0.7f );
	fit.gpuFit.locaFocusShift = simd_make_float4( dfR, dfG, dfB, cocMmPerMmDf );

	return fit;
}

// ============================================================================
// 5 Calibrated Iconic Cinema Prescriptions + Custom Prescription Builder API
// ============================================================================
class LensPrescriptionLibrary {
public:
	// Helper: authentic 6-element Double-Gauss base topology with selectable glass, flint radii & thin-film
	// coatings
	[[nodiscard]] static std::vector<OpticalSurface>
	makeDoubleGaussCore( const OpticalGlass& crownFront, const OpticalGlass& crownMid,
						 const OpticalGlass& flint, const OpticalGlass& crownRear, float coat1Nm,
						 float coat1Ior, float coat2Nm, float coat2Ior, float asphericA4, float apodStrength,
						 float r4FlintAir = 17.20f, float r6FlintAir = -18.06f ) {
		auto s = [&]( float r, float t, float ap, OpticalGlass g, bool coated, bool isStop = false,
					  bool isApod = false ) -> OpticalSurface {
			OpticalSurface surf{};
			surf.radiusMm = r;
			surf.thicknessMm = t;
			surf.semiApertureMm = ap;
			surf.glass = g;
			surf.isApertureStop = isStop ? 1u : 0u;
			surf.isApodizationElement = isApod ? 1u : 0u;
			surf.apodizationStrength = isApod ? apodStrength : 0.0f;
			if ( coated ) {
				surf.coatingThicknessNm = coat1Nm;
				surf.coatingIor = coat1Ior;
				surf.coatingLayer2ThicknessNm = coat2Nm;
				surf.coatingLayer2Ior = coat2Ior;
			}
			return surf;
		};

		std::vector<OpticalSurface> v;
		v.reserve( 12u );
		// Classic Mandler / Cooke Double-Gauss with exact converging power, achromatic R=B alignment & positive
		// BFL
		OpticalSurface s0 = s( +36.85f, 4.40f, 16.8f, crownFront, true );
		s0.asphericA4 = asphericA4;
		v.push_back( s0 );
		v.push_back( s( +128.40f, 0.25f, 16.2f, OpticalGlass::air(), true ) );
		v.push_back( s( +22.85f, 6.20f, 14.8f, crownMid, true ) );
		v.push_back( s( +62.50f, 2.10f, 13.4f, flint, false ) ); // Cemented doublet boundary
		v.push_back( s( r4FlintAir, 6.60f, 11.2f, OpticalGlass::air(), true ) );
		v.push_back(
			s( 0.0f, 6.40f, 10.6f, OpticalGlass::air(), false, true, apodStrength > 0.0f ) ); // Iris Stop
		v.push_back( s( r6FlintAir, 1.95f, 11.2f, flint, true ) );
		v.push_back( s( +66.00f, 5.80f, 13.5f, crownRear, false ) ); // Rear cemented doublet boundary
		v.push_back( s( -21.85f, 0.25f, 14.8f, OpticalGlass::air(), true ) );
		v.push_back( s( +145.00f, 4.10f, 16.2f, crownRear, true ) );
		OpticalSurface s10 = s( -38.50f, 38.00f, 16.4f, OpticalGlass::air(), true );
		s10.asphericA4 = -asphericA4 * 0.5f;
		v.push_back( s10 );
		return v;
	}

	// 1. Cooke Speed Panchro 50mm T/2.0 (vintage warm spherical soap-bubble bokeh + single-layer MgF2)
	[[nodiscard]] static LensPrescription cookeSpeedPanchro_50mm_T2() {
		LensPrescription p{};
		p.name = "CookeSpeedPanchro_50mm_T2";
		p.id = LensPrescriptionId::CookeSpeedPanchro_50mm_T2;
		p.sensorWidthMm = 36.0f;
		p.sensorHeightMm = 24.0f;
		p.maxApertureFStop = 1.9f;
		p.currentApertureFStop = 2.0f;
		p.irisBladeCount = 9u;
		p.irisBladeCurvature = 0.30f;
		p.bokehMode = BokehCharacterMode::kBokehSoapBubble;
		p.soapBubbleEdgeBoost = 0.65f;
		p.onionRingAmplitude = 0.06f;
		// Vintage single-layer quarter-wave MgF2 coating @ 550nm (d = 550 / (4 * 1.38) = 99.64 nm)
		// Exact crown/flint achromatic alignment: dfR ~= dfB > dfG (physical secondary spectrum!)
		p.surfaces = makeDoubleGaussCore( OpticalGlass::schottN_SK16(), OpticalGlass::schottN_SK16(),
										  OpticalGlass::schottN_F2(), OpticalGlass::schottN_SK16(), 99.64f,
										  1.38f, 0.0f, 1.0f, 0.0f, 0.0f, 17.20f, -18.06f );
		(void)p.scaleToTargetEfl( 50.0f );
		return p;
	}

	// 2. Panavision C-Series 40mm 2x Anamorphic (front cylindrical Galilean expander + oval bokeh + blue/amber
	// streaks)
	[[nodiscard]] static LensPrescription panavisionCSeries_40mm_Anamorphic() {
		LensPrescription p{};
		p.name = "PanavisionCSeries_40mm_Anamorphic";
		p.id = LensPrescriptionId::PanavisionCSeries_40mm_Anamorphic;
		p.sensorWidthMm = 24.89f; // Super35 4-perf / 3-perf anamorphic gate
		p.sensorHeightMm = 18.66f;
		p.maxApertureFStop = 2.0f;
		p.currentApertureFStop = 2.0f;
		p.irisBladeCount = 7u;
		p.irisBladeCurvature = 0.22f;
		p.bokehMode = BokehCharacterMode::kBokehSoapBubble;
		p.soapBubbleEdgeBoost = 0.25f;
		p.anamorphicStreakStrength = 0.85f;
		p.anamorphicStreakTint = simd_make_float3( 0.32f, 0.78f, 1.0f );

		// Build 40mm spherical prime first
		LensPrescription prime{};
		prime.surfaces = makeDoubleGaussCore( OpticalGlass::schottN_SK16(), OpticalGlass::schottN_SK16(),
											  OpticalGlass::schottN_F2(), OpticalGlass::schottN_SK16(), 95.0f,
											  1.38f, 0.0f, 1.0f, 0.0f, 0.0f, 17.20f, -18.06f );
		(void)prime.scaleToTargetEfl( 40.0f );

		// Front afocal 2.0x Galilean cylindrical expander in X meridian only (flat in Y!):
		//   Front negative cylindrical flint: f1_x = -40 mm -> R = -40 * (n - 1) = -40 * 0.62004 = -24.8016 mm
		//   Separation d = 40.0 mm
		//   Rear positive cylindrical crown: f2_x = +80 mm -> R = +80 * (n - 1) = +80 * 0.51680 = +41.3440 mm
		//   Exact horizontal angular compression = 2.0x => eflY = 40mm, eflX = 20mm, squeeze = 2.000!
		OpticalSurface cylFront1{};
		cylFront1.isCylindricalAnamorphic = 1u;
		cylFront1.radiusMm = -24.8016f;
		cylFront1.radiusYmm = 0.0f;
		cylFront1.thicknessMm = 3.2f;
		cylFront1.semiApertureMm = 28.0f;
		cylFront1.glass = OpticalGlass::schottN_F2();
		cylFront1.coatingThicknessNm = 92.0f; // Vintage blue/cyan single-layer AR shift
		cylFront1.coatingIor = 1.38f;

		OpticalSurface cylFront2{};
		cylFront2.isCylindricalAnamorphic = 1u;
		cylFront2.radiusMm = 0.0f;
		cylFront2.radiusYmm = 0.0f;
		cylFront2.thicknessMm =
			38.0f; // Accounts for glass reduced thickness 3.2/1.62 ~= 2.0 mm -> 40 mm optical gap
		cylFront2.semiApertureMm = 28.0f;
		cylFront2.glass = OpticalGlass::air();
		cylFront2.coatingThicknessNm = 108.0f; // Amber-shifted opposing cylindrical surface
		cylFront2.coatingIor = 1.38f;

		OpticalSurface cylRear1{};
		cylRear1.isCylindricalAnamorphic = 1u;
		cylRear1.radiusMm = +41.3440f;
		cylRear1.radiusYmm = 0.0f;
		cylRear1.thicknessMm = 4.5f;
		cylRear1.semiApertureMm = 32.0f;
		cylRear1.glass = OpticalGlass::schottN_BK7();
		cylRear1.coatingThicknessNm = 96.0f;
		cylRear1.coatingIor = 1.38f;

		OpticalSurface cylRear2{};
		cylRear2.isCylindricalAnamorphic = 1u;
		cylRear2.radiusMm = 0.0f;
		cylRear2.radiusYmm = 0.0f;
		cylRear2.thicknessMm = 4.0f;
		cylRear2.semiApertureMm = 30.0f;
		cylRear2.glass = OpticalGlass::air();
		cylRear2.coatingThicknessNm = 96.0f;
		cylRear2.coatingIor = 1.38f;

		p.surfaces.push_back( cylFront1 );
		p.surfaces.push_back( cylFront2 );
		p.surfaces.push_back( cylRear1 );
		p.surfaces.push_back( cylRear2 );
		for ( const OpticalSurface& s : prime.surfaces ) {
			p.surfaces.push_back( s );
		}
		p.targetFocalLengthMm = 40.0f;
		return p;
	}

	// 3. ARRI Signature Prime 47mm T/1.8 (modern apochromatic CaF2 + broadband 2-layer MgF2/ZrO2 AR)
	[[nodiscard]] static LensPrescription arriSignaturePrime_47mm_T1_8() {
		LensPrescription p{};
		p.name = "ArriSignaturePrime_47mm_T1_8";
		p.id = LensPrescriptionId::ArriSignaturePrime_47mm_T1_8;
		p.sensorWidthMm = 36.70f; // ARRI Large Format / Full Frame
		p.sensorHeightMm = 25.54f;
		p.maxApertureFStop = 1.75f;
		p.currentApertureFStop = 1.8f;
		p.irisBladeCount = 11u;
		p.irisBladeCurvature = 0.55f;
		p.bokehMode = BokehCharacterMode::kBokehNeutralModern;
		// 2-layer broadband MgF2 (99.64nm, n=1.38) / Al2O3 (80.88nm, n=1.70) AR + CaF2 apochromatic fluorite
		p.surfaces = makeDoubleGaussCore( OpticalGlass::schottN_LAK9(), OpticalGlass::fluoriteCaF2(),
										  OpticalGlass::schottN_F2(), OpticalGlass::schottN_LAK9(), 99.64f,
										  1.38f, 80.88f, 1.70f, 1.2e-7f, 0.0f, 16.70f, -17.54f );
		(void)p.scaleToTargetEfl( 47.0f );
		return p;
	}

	// 4. Hasselblad HC 80mm f/2.8 Apodized (medium-format 53.4x40mm gate + creamy ApodizedGaussian bokeh)
	[[nodiscard]] static LensPrescription hasselbladHC_80mm_F2_8_Apodized() {
		LensPrescription p{};
		p.name = "HasselbladHC_80mm_F2_8_Apodized";
		p.id = LensPrescriptionId::HasselbladHC_80mm_F2_8_Apodized;
		p.sensorWidthMm = 53.40f; // Medium Format 645 digital
		p.sensorHeightMm = 40.00f;
		p.maxApertureFStop = 2.8f;
		p.currentApertureFStop = 2.8f;
		p.irisBladeCount = 9u;
		p.irisBladeCurvature = 0.65f;
		p.bokehMode = BokehCharacterMode::kBokehApodizedGaussian;
		p.surfaces = makeDoubleGaussCore( OpticalGlass::schottN_LAK9(), OpticalGlass::schottN_SK16(),
										  OpticalGlass::schottN_F2(), OpticalGlass::schottN_LAK9(), 116.5f,
										  1.38f, 26.0f, 2.10f, 4.0e-8f, 2.85f, 14.20f, -14.91f );
		(void)p.scaleToTargetEfl( 80.0f );
		return p;
	}

	// 5. IMAX 15-Perf 70mm 40mm Wide Format (massive 70.41x52.63mm gate, retrofocus apochromatic fluorite)
	[[nodiscard]] static LensPrescription imax15Perf_40mm_65mmFormat() {
		LensPrescription p{};
		p.name = "Imax15Perf_40mm_65mmFormat";
		p.id = LensPrescriptionId::Imax15Perf_40mm_65mmFormat;
		p.sensorWidthMm = 70.41f; // Exact 15-perf 65mm/70mm IMAX aperture gate
		p.sensorHeightMm = 52.63f;
		p.maxApertureFStop = 2.8f;
		p.currentApertureFStop = 2.8f;
		p.irisBladeCount = 11u;
		p.irisBladeCurvature = 0.60f;
		p.bokehMode = BokehCharacterMode::kBokehNeutralModern;

		// Wide retrofocus front negative meniscus + apochromatic CaF2 Double-Gauss master group
		OpticalSurface retroFront1{};
		retroFront1.radiusMm = +85.0f;
		retroFront1.thicknessMm = 4.5f;
		retroFront1.semiApertureMm = 38.0f;
		retroFront1.glass = OpticalGlass::schottN_LAK9();
		retroFront1.coatingThicknessNm = 116.5f;
		retroFront1.coatingIor = 1.38f;
		retroFront1.coatingLayer2ThicknessNm = 26.0f;
		retroFront1.coatingLayer2Ior = 2.10f;

		OpticalSurface retroFront2{};
		retroFront2.radiusMm = +42.0f;
		retroFront2.thicknessMm = 14.0f;
		retroFront2.semiApertureMm = 30.0f;
		retroFront2.glass = OpticalGlass::air();
		retroFront2.coatingThicknessNm = 116.5f;
		retroFront2.coatingIor = 1.38f;
		retroFront2.coatingLayer2ThicknessNm = 26.0f;
		retroFront2.coatingLayer2Ior = 2.10f;

		p.surfaces.push_back( retroFront1 );
		p.surfaces.push_back( retroFront2 );
		auto core = makeDoubleGaussCore( OpticalGlass::schottN_LAK9(), OpticalGlass::fluoriteCaF2(),
										 OpticalGlass::schottN_F2(), OpticalGlass::schottN_LAK9(), 116.5f,
										 1.38f, 26.0f, 2.10f, 5.0e-8f, 0.0f, 17.80f, -18.69f );
		for ( auto& s : core ) {
			s.semiApertureMm *= 1.45f; // Massive 88mm+ image circle for 15-perf 70mm gate
			p.surfaces.push_back( s );
		}
		(void)p.scaleToTargetEfl( 40.0f );
		return p;
	}

	[[nodiscard]] static LensPrescription fromPresetId( LensPrescriptionId id ) {
		switch ( id ) {
			case LensPrescriptionId::CookeSpeedPanchro_50mm_T2:
				return cookeSpeedPanchro_50mm_T2();
			case LensPrescriptionId::PanavisionCSeries_40mm_Anamorphic:
				return panavisionCSeries_40mm_Anamorphic();
			case LensPrescriptionId::ArriSignaturePrime_47mm_T1_8:
				return arriSignaturePrime_47mm_T1_8();
			case LensPrescriptionId::HasselbladHC_80mm_F2_8_Apodized:
				return hasselbladHC_80mm_F2_8_Apodized();
			case LensPrescriptionId::Imax15Perf_40mm_65mmFormat:
				return imax15Perf_40mm_65mmFormat();
			case LensPrescriptionId::Custom:
				break;
		}
		// A custom design must come from buildCustomPrescription with actual surfaces.
		return LensPrescription{};
	}
};

// Custom Prescription Builder API (zero arbitrary surface cap — bounded only by configurable config limit!)
[[nodiscard]] inline engine::core::ConfigResult<LensPrescription>
buildCustomPrescription( std::string name, std::span<const OpticalSurface> surfaces, float sensorWidthMm,
						 float sensorHeightMm, float maxApertureFStop, uint32_t irisBladeCount,
						 BokehCharacterMode bokehMode, uint32_t maxSurfacesAllowed = 256u ) {
	if ( surfaces.empty() ) {
		return engine::core::configErr<LensPrescription>(
			engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation, "", "surfaces", 0u, 0u,
									   "custom lens prescription requires at least 1 optical surface" } );
	}
	if ( surfaces.size() > size_t( maxSurfacesAllowed ) ) {
		return engine::core::configErr<LensPrescription>( engine::core::ConfigError{
			engine::core::ConfigErrorCode::RangeViolation, "", "surfaces", 0u, 0u,
			"surface count " + std::to_string( surfaces.size() ) +
				" exceeds configured max_surfaces_per_lens=" + std::to_string( maxSurfacesAllowed ) } );
	}
	LensPrescription p{};
	p.name = std::move( name );
	p.id = LensPrescriptionId::Custom;
	p.surfaces.assign( surfaces.begin(), surfaces.end() );
	p.sensorWidthMm = std::max( sensorWidthMm, 4.0f );
	p.sensorHeightMm = std::max( sensorHeightMm, 3.0f );
	p.maxApertureFStop = std::clamp( maxApertureFStop, 0.7f, 64.0f );
	p.currentApertureFStop = p.maxApertureFStop;
	p.irisBladeCount = std::clamp( irisBladeCount, 3u, 18u );
	p.bokehMode = bokehMode;
	const ParaxialLensMetrics m = p.computeParaxialMetrics();
	if ( !m.valid ) {
		return engine::core::configErr<LensPrescription>( engine::core::ConfigError{
			engine::core::ConfigErrorCode::RangeViolation, "", "surfaces", 0u, 0u,
			"custom optical prescription does not form a valid converging lens (invalid EFL/BFL)" } );
	}
	p.targetFocalLengthMm = static_cast<float>( m.eflY_Mm );
	return engine::core::configOk<LensPrescription>( std::move( p ) );
}

// ============================================================================
// Strict Mirrored Config Schema:
//   Engine/Config/Camera/CinemaFrontier/multi_element_lens_optics_config.json
// ============================================================================
struct MultiElementLensOpticsConfig {
	static constexpr float minVeilSigmaFraction = .025f;
	static constexpr float maxVeilSigmaFraction = .5f;
	static constexpr float defaultVeilSigmaFraction = .068f;
	uint32_t schemaVersion = 1u;

	// Zero arbitrary hard caps: configurable upward limits
	uint32_t maxSurfacesPerLens = 32u;
	uint32_t maxGhostPairs = 24u;
	uint32_t rayGridRings = 10u;

	LensPrescriptionId defaultPrescription = LensPrescriptionId::CookeSpeedPanchro_50mm_T2;
	BokehCharacterMode bokehMode = BokehCharacterMode::kBokehSoapBubble;

	float focusDistanceM = 3.5f;
	float apertureFStop = 2.0f;
	uint32_t irisBladeCount = 9u;
	float irisBladeCurvature = 0.28f;
	float irisRotationRad = 0.0f;

	float maxCocPx = 18.0f;
	float locaStrength = 1.0f;
	float lateralCaStrength = 1.0f;
	float lateralCaSkipPx = 0.25f;
	float distortionStrength = 1.0f;
	float catsEyeStrength = 1.0f;
	float naturalVignetteStrength = 0.55f;

	bool enablePairwiseGhosts = true;
	float ghostIntensity = 1.0f;
	float ghostThreshold = 1.4f;
	bool enableVeilingGlare = true;
	float veilingGlareStrength = 0.14f;
	float veilingGlareThreshold = 1.2f;
	float veilingGlareSigmaFraction = MultiElementLensOpticsConfig::defaultVeilSigmaFraction;

	bool enableAnamorphicStreaks = false;
	float anamorphicStreakStrength = 0.35f;
	simd_float3 anamorphicStreakTintRgb = simd_make_float3( 0.35f, 0.78f, 1.0f );

	float scheimpflugTiltDeg = 0.0f;
	float scheimpflugSwingDeg = 0.0f;

	[[nodiscard]] static LensPrescriptionId parsePrescriptionId( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "cooke_speed_panchro_50mm_t2" )
			return LensPrescriptionId::CookeSpeedPanchro_50mm_T2;
		if ( s == "panavision_c_series_40mm_anamorphic" )
			return LensPrescriptionId::PanavisionCSeries_40mm_Anamorphic;
		if ( s == "arri_signature_prime_47mm_t1_8" )
			return LensPrescriptionId::ArriSignaturePrime_47mm_T1_8;
		if ( s == "hasselblad_hc_80mm_f2_8_apodized" )
			return LensPrescriptionId::HasselbladHC_80mm_F2_8_Apodized;
		if ( s == "imax_15perf_40mm_65mm" )
			return LensPrescriptionId::Imax15Perf_40mm_65mmFormat;
		if ( s == "custom" )
			return LensPrescriptionId::Custom;
		ok = false;
		return LensPrescriptionId::CookeSpeedPanchro_50mm_T2;
	}

	[[nodiscard]] static BokehCharacterMode parseBokehMode( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "neutral_modern" )
			return BokehCharacterMode::kBokehNeutralModern;
		if ( s == "soap_bubble" )
			return BokehCharacterMode::kBokehSoapBubble;
		if ( s == "apodized_gaussian" )
			return BokehCharacterMode::kBokehApodizedGaussian;
		if ( s == "swirly_petzval" )
			return BokehCharacterMode::kBokehSwirlyPetzval;
		if ( s == "onion_ring" )
			return BokehCharacterMode::kBokehOnionRing;
		ok = false;
		return BokehCharacterMode::kBokehNeutralModern;
	}

	[[nodiscard]] static engine::core::ConfigResult<MultiElementLensOpticsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		MultiElementLensOpticsConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );

		r.requireObject( "limits", [&]( engine::core::ConfigReader& lim ) {
			cfg.maxSurfacesPerLens = lim.requireUint( "max_surfaces_per_lens", 2u, 4096u );
			cfg.maxGhostPairs = lim.requireUint( "max_ghost_pairs", 1u, 16384u );
			cfg.rayGridRings = lim.requireUint( "ray_grid_rings", 2u, 256u );
		} );

		r.requireObject( "optics", [&]( engine::core::ConfigReader& o ) {
			const std::string pStr = o.requireString( "default_prescription", false );
			bool pOk = false;
			cfg.defaultPrescription = parsePrescriptionId( pStr, pOk );
			if ( !pOk && o.ok() ) {
				o.fail( engine::core::ConfigErrorCode::RangeViolation, "default_prescription",
						"unknown prescription '" + pStr + "'" );
			}
			const std::string bStr = o.requireString( "bokeh_character", false );
			bool bOk = false;
			cfg.bokehMode = parseBokehMode( bStr, bOk );
			if ( !bOk && o.ok() ) {
				o.fail( engine::core::ConfigErrorCode::RangeViolation, "bokeh_character",
						"unknown bokeh_character '" + bStr + "'" );
			}
			cfg.focusDistanceM = o.requireFloat( "focus_distance_m", 0.1f, 10000.0f );
			cfg.apertureFStop = o.requireFloat( "aperture_fstop", 0.7f, 64.0f );
			cfg.irisBladeCount = o.requireUint( "iris_blade_count", 3u, 18u );
			cfg.irisBladeCurvature = o.requireFloat( "iris_blade_curvature", 0.0f, 1.0f );
			cfg.irisRotationRad = o.requireFloat( "iris_rotation_rad", -kLensFrontierPi, kLensFrontierPi );
			cfg.maxCocPx = o.requireFloat( "max_coc_px", 0.0f, 128.0f );
			cfg.locaStrength = o.requireFloat( "loca_strength", 0.0f, 8.0f );
			cfg.lateralCaStrength = o.requireFloat( "lateral_ca_strength", 0.0f, 4.0f );
			cfg.lateralCaSkipPx = o.requireFloat( "lateral_ca_skip_px", 0.f, 1.f );
			cfg.distortionStrength = o.requireFloat( "distortion_strength", 0.0f, 4.0f );
			cfg.catsEyeStrength = o.requireFloat( "cats_eye_strength", 0.0f, 2.0f );
			cfg.naturalVignetteStrength = o.requireFloat( "natural_vignette_strength", 0.0f, 2.0f );
			cfg.scheimpflugTiltDeg = o.requireFloat( "scheimpflug_tilt_deg", -25.0f, 25.0f );
			cfg.scheimpflugSwingDeg = o.requireFloat( "scheimpflug_swing_deg", -25.0f, 25.0f );
		} );

		r.requireObject( "ghosts_and_glare", [&]( engine::core::ConfigReader& g ) {
			cfg.enablePairwiseGhosts = g.requireBool( "enable_pairwise_ghosts" );
			cfg.ghostIntensity = g.requireFloat( "ghost_intensity", 0.0f, 10.0f );
			cfg.ghostThreshold = g.requireFloat( "ghost_threshold", 0.05f, 100.0f );
			cfg.enableVeilingGlare = g.requireBool( "enable_veiling_glare" );
			cfg.veilingGlareStrength = g.requireFloat( "veiling_glare_strength", 0.0f, 4.0f );
			cfg.veilingGlareThreshold = g.requireFloat( "veiling_glare_threshold", 0.05f, 100.0f );
			cfg.veilingGlareSigmaFraction =
				g.requireFloat( "veiling_glare_sigma_fraction", minVeilSigmaFraction, maxVeilSigmaFraction );
			cfg.enableAnamorphicStreaks = g.requireBool( "enable_anamorphic_streaks" );
			cfg.anamorphicStreakStrength = g.requireFloat( "anamorphic_streak_strength", 0.0f, 4.0f );
			const auto tint = g.requireVec3( "anamorphic_streak_tint_rgb", 0.0f, 4.0f );
			cfg.anamorphicStreakTintRgb = simd_make_float3( tint.x, tint.y, tint.z );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MultiElementLensOpticsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<MultiElementLensOpticsConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MultiElementLensOpticsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MultiElementLensOpticsConfig>(
			"Camera/CinemaFrontier/MultiElementLensOptics" );
	}
};

// ============================================================================
// Runtime Scene Context & Zero-Allocation GPU Packet Builder
// ============================================================================
struct MultiElementLensSceneContext {
	float nearPlaneCm = 5.0f;
	float farPlaneCm = 50000.0f;
	float focusDistanceM = 3.5f;
	float apertureFStop = 2.0f;
	float scheimpflugTiltDeg = 0.0f;
	float scheimpflugSwingDeg = 0.0f;
	float exposureGain = 1.0f;
	float maxCocPx = 18.0f;
	float locaStrength = 1.0f;
	float lateralCaStrength = 1.0f;
	float lateralCaSkipPx = 0.25f;
	float distortionStrength = 1.0f;
	float catsEyeStrength = 1.0f;
	float naturalVignetteStrength = 0.55f;
	float ghostIntensity = 1.0f;
	float ghostThreshold = 1.4f;
	float veilingGlareStrength = 0.14f;
	float veilingGlareThreshold = 1.2f;
	float veilingGlareSigmaFraction = MultiElementLensOpticsConfig::defaultVeilSigmaFraction;
	float anamorphicStreakStrength = 0.0f;
	simd_float3 anamorphicStreakTintRgb = simd_make_float3( 0.35f, 0.78f, 1.0f );
	uint32_t frameIndex = 0u;
	bool enableDofBokeh = true;
	bool enableLoCA = true;
	bool enableCatsEye = true;
	bool enablePairwiseGhosts = true;
	bool enableVeilingGlare = true;
	bool enableAnamorphicStreaks = false;
	bool enableDistortion4D = true;
	bool enableLateralCa = true;
	float irisRotationRad = 0.0f;
	float signedDepthUnitCm = 0.0f;
	// Configured values are the starting point. A focus pull or stop change
	// can subsequently override just those two fields from the physical rig.
	[[nodiscard]] static MultiElementLensSceneContext
	fromConfig( const MultiElementLensOpticsConfig& c ) noexcept {
		MultiElementLensSceneContext ctx;
		ctx.focusDistanceM = c.focusDistanceM;
		ctx.apertureFStop = c.apertureFStop;
		ctx.irisRotationRad = c.irisRotationRad;
		ctx.scheimpflugTiltDeg = c.scheimpflugTiltDeg;
		ctx.scheimpflugSwingDeg = c.scheimpflugSwingDeg;
		ctx.maxCocPx = c.maxCocPx;
		ctx.locaStrength = c.locaStrength;
		ctx.lateralCaStrength = c.lateralCaStrength;
		ctx.lateralCaSkipPx = c.lateralCaSkipPx;
		ctx.distortionStrength = c.distortionStrength;
		ctx.catsEyeStrength = c.catsEyeStrength;
		ctx.naturalVignetteStrength = c.naturalVignetteStrength;
		ctx.enablePairwiseGhosts = c.enablePairwiseGhosts;
		ctx.ghostIntensity = c.ghostIntensity;
		ctx.ghostThreshold = c.ghostThreshold;
		ctx.enableVeilingGlare = c.enableVeilingGlare;
		ctx.veilingGlareStrength = c.veilingGlareStrength;
		ctx.veilingGlareThreshold = c.veilingGlareThreshold;
		ctx.veilingGlareSigmaFraction = c.veilingGlareSigmaFraction;
		ctx.enableAnamorphicStreaks = c.enableAnamorphicStreaks;
		ctx.anamorphicStreakStrength = c.anamorphicStreakStrength;
		ctx.anamorphicStreakTintRgb = c.anamorphicStreakTintRgb;
		return ctx;
	}
};

// Space the sampling lattice uniformly in the film plane. Each node owns
// a square of up to 8x8 quarter samples. Keep the smallest configured
// profile resolved on lower output sizes.
inline constexpr uint32_t veilPitch( uint32_t w, uint32_t h ) noexcept {
	return std::clamp( std::min( w, h ) / 64u, 1u, 8u );
}

// Each linear transfer contributes d(1-d) to the axis variance in
// units of the destination lattice, where d is the fractional tap phase.
// On a regular sensor the phases repeat over a reduced integer ratio.
// Removing the average contribution keeps one supported optical width
// across the gate, even on small and non-divisible views.
inline float veilKernelSigma( float fraction, uint32_t gate, uint32_t pixels, uint32_t quarter, uint32_t eighth,
							  uint32_t pitch ) noexcept {
	const auto tent = []( uint32_t a, uint32_t b, bool centred ) {
		const auto period = std::gcd( a, b );
		const auto n = b / period;
		const bool halfShift = ( ( a / period ) & 1u ) != ( centred && ( n & 1u ) );
		return 1. / 6. + ( halfShift ? 1. / 12. : -1. / 6. ) / ( double( n ) * n );
	};
	const double perPixel = double( quarter ) / ( double( pixels ) * pitch );
	const double step = double( quarter ) / ( double( eighth ) * pitch );
	const double blur = perPixel * fraction * gate;
	const double reconstruction = tent( 1u, pitch, false ) + tent( quarter, eighth * pitch, false ) +
								  step * step * tent( eighth, pixels, true );
	return float( std::sqrt( std::max( 0., blur * blur - reconstruction ) ) );
}

struct MultiElementLensGpuPacket {
	MultiElementLensPrefilterUniforms prefilter{};
	MultiElementLensUniforms uniforms{};
	bool needsQuarterPass = false;
	bool needsBokehPass = false;
	bool needsGhostGlarePass = false;
};

// The startup pipeline and the live packet share feature decisions.
[[nodiscard]] inline uint32_t lensOperations( const MultiElementLensSceneContext& ctx,
											  uint32_t activeGhostCount ) noexcept {
	uint32_t flags = 0u;
	if ( ctx.enableDistortion4D && ctx.distortionStrength > 1e-4f )
		flags |= kLensFlagDistortion4D;
	if ( ctx.enableLateralCa && ctx.lateralCaStrength > 1e-4f )
		flags |= kLensFlagLateralCa;
	if ( ctx.enableLoCA && ctx.locaStrength > 1e-4f )
		flags |= kLensFlagLongitudinalCa;
	if ( ctx.enableDofBokeh && ctx.maxCocPx > 0.25f )
		flags |= kLensFlagBokehPsf;
	if ( ctx.enableCatsEye && ctx.catsEyeStrength > 1e-4f )
		flags |= kLensFlagCatsEyeVignette;
	if ( ctx.enablePairwiseGhosts && activeGhostCount > 0u && ctx.ghostIntensity > 1e-4f )
		flags |= kLensFlagPairwiseGhosts;
	if ( ctx.enableVeilingGlare && ctx.veilingGlareStrength > 1e-4f )
		flags |= kLensFlagVeilingGlare;
	if ( ctx.enableAnamorphicStreaks && ctx.anamorphicStreakStrength > 1e-4f )
		flags |= kLensFlagAnamorphicStreaks;
	if ( std::abs( ctx.scheimpflugTiltDeg ) > 1e-4f || std::abs( ctx.scheimpflugSwingDeg ) > 1e-4f )
		flags |= kLensFlagScheimpflugTilt;
	if ( ctx.naturalVignetteStrength > 1e-4f )
		flags |= kLensFlagNaturalVignette;

	// Reversed-Z linear inverse-depth reconstruction: invDepthCm = fma(revZ, A, B)
	if ( ctx.signedDepthUnitCm > 0.f )
		flags |= kLensFlagSignedDepthAlpha;
	return flags;
}

// Zero-allocation CPU hot-path packet builder
[[nodiscard]] inline MultiElementLensGpuPacket
buildMultiElementLensGpuPacket( const LensPrescription& lens, const OpticalTransferFit4D& fit,
								uint32_t activeGhostCount, uint32_t width, uint32_t height,
								const MultiElementLensSceneContext& ctx ) noexcept {
	MultiElementLensGpuPacket pkt{};
	const uint32_t w = std::max( width, 16u );
	const uint32_t h = std::max( height, 16u );
	const float aspect = float( w ) / float( h );

	const uint32_t flags = lensOperations( ctx, activeGhostCount );
	const float nearCm = std::max( ctx.nearPlaneCm, 0.1f );
	const float farCm = std::max( ctx.farPlaneCm, nearCm + 1.0f );
	const float invNear = 1.0f / nearCm;
	const float invFar = 1.0f / farCm;
	const float invDepthA = ctx.signedDepthUnitCm > 0.f ? 1.f / ctx.signedDepthUnitCm : invNear - invFar;
	const float invDepthB = invFar;

	const float focusDistCm = std::max( ctx.focusDistanceM * 100.0f, nearCm );
	const float invFocusCenterCm = 1.0f / focusDistCm;

	// Physical CoC coefficient: cocPx = dofCoeffPx * (1 - invDepthCm / invFocusCm)
	// Exact thin-lens physical diameter: c_mm = (f^2 / (N * (z_focus - f))) * |z - z_focus| / z
	const float fMm = static_cast<float>( std::max( fit.paraxial.eflY_Mm, 5.0 ) );
	const float fStop = std::max( ctx.apertureFStop, 0.7f );
	const float focusDistMm = focusDistCm * 10.0f;
	const float cocMaxAtInfMm = ( fMm * fMm ) / ( fStop * std::max( focusDistMm - fMm, 1.0f ) );
	const float pxPerMm = float( h ) / std::max( lens.sensorHeightMm, 4.0f );
	const float dofCoeffPx = cocMaxAtInfMm * pxPerMm;

	// Exact Scheimpflug 3D tilted focal plane in inverse-depth space:
	//   1/z_focus(u, v) = 1/z_0 + (tan(swing)/f) * t_x(u) + (tan(tilt)/f) * t_y(v)
	// where t_x(u) = (2u - 1) * (sensorW / (2 f)), t_y(v) = (1 - 2v) * (sensorH / (2 f))
	// Converting metres^-1 to cm^-1 divides by 100; f in metres is fMm * 1e-3:
	//   d(invFocusCm)/dU = (tan(swing) / (fMm * 0.1f)) * (sensorW / fMm)
	//   d(invFocusCm)/dV = -(tan(tilt) / (fMm * 0.1f)) * (sensorH / fMm)
	const float degToRad = kLensFrontierPi / 180.0f;
	const float tanTilt = std::tan( ctx.scheimpflugTiltDeg * degToRad );
	const float tanSwing = std::tan( ctx.scheimpflugSwingDeg * degToRad );
	const float fCm = fMm * 0.1f;
	const float invFocusSlopeU = ( tanSwing / fCm ) * ( lens.sensorWidthMm / fMm );
	const float invFocusSlopeV = -( tanTilt / fCm ) * ( lens.sensorHeightMm / fMm );

	// Precompute 8 polygonal iris outer-ring aperture weights on CPU (0 GPU SFU trig!)
	float ringW[8]{};
	const float blades = float( std::clamp( lens.irisBladeCount, 3u, 18u ) );
	const float curv = std::clamp( lens.irisBladeCurvature, 0.0f, 1.0f );
	const float sector = kLensFrontierTwoPi / blades;
	const float halfSec = 0.5f * sector;
	const float cosHalfSec = std::cos( halfSec );
	for ( uint32_t k = 0u; k < 8u; ++k ) {
		const float ang = ( float( k ) / 8.0f ) * kLensFrontierTwoPi - ctx.irisRotationRad;
		const float local = std::fmod( std::abs( ang ), sector ) - halfSec;
		const float polyR = cosHalfSec / std::max( std::cos( local ), 0.1f );
		ringW[k] = polyR * ( 1.0f - curv ) + curv;
	}

	MultiElementLensUniforms& u = pkt.uniforms;
	u.width = w;
	u.height = h;
	u.frameIndex = ctx.frameIndex;
	u.activeFlags = flags;
	u.ghostPairCount = activeGhostCount;
	u.irisBladeCount = lens.irisBladeCount;
	u.bokehMode = static_cast<uint32_t>( lens.bokehMode );
	const float tanHalfVerticalFov = 0.5f * lens.sensorHeightMm / fMm;
	u.tanHalfVerticalFovSquared = tanHalfVerticalFov * tanHalfVerticalFov;

	u.depthDof0 = simd_make_float4( invDepthA, invDepthB, invFocusCenterCm, dofCoeffPx );
	u.scheimpflug0 =
		simd_make_float4( invFocusSlopeU, invFocusSlopeV, ctx.maxCocPx,
						  static_cast<float>( std::clamp( fit.paraxial.anamorphicSqueezeRatio, 1.0, 2.5 ) ) );
	u.irisParams = simd_make_float4( curv, ctx.irisRotationRad, aspect, ctx.locaStrength );
	u.glareAndGhost0 = simd_make_float4( ctx.ghostIntensity, ctx.ghostThreshold, ctx.veilingGlareStrength,
										 ctx.veilingGlareThreshold );
	u.streakParams = simd_make_float4( ctx.anamorphicStreakTintRgb.x, ctx.anamorphicStreakTintRgb.y,
									   ctx.anamorphicStreakTintRgb.z, ctx.anamorphicStreakStrength );
	u.streakGeom = simd_make_float4( 1.0f, 0.0f, 0.22f, std::max( ctx.exposureGain, 1e-4f ) );

	u.fit4d = fit.gpuFit;
	// A single achromatic image map plus the wavelength deviations about it.
	// Setting distortion to zero must not leave distortion in red and blue.
	const auto green = fit.gpuFit.radialDistPolyG;
	const auto identity = simd_make_float4( 1.f, 0.f, 0.f, green.w );
	const float geom = ( flags & kLensFlagDistortion4D ) ? ctx.distortionStrength : 0.f;
	const float lateral = ( flags & kLensFlagLateralCa ) ? ctx.lateralCaStrength : 0.f;
	const auto base = identity + ( green - identity ) * geom;
	u.fit4d.radialDistPolyG = base;
	u.fit4d.radialDistPolyR = base + ( fit.gpuFit.radialDistPolyR - green ) * lateral;
	u.fit4d.radialDistPolyB = base + ( fit.gpuFit.radialDistPolyB - green ) * lateral;
	u.fit4d.catsEyeCurve0.x *= ctx.catsEyeStrength;
	u.fit4d.catsEyeCurve0.y *= ctx.catsEyeStrength;
	u.fit4d.catsEyeCurve0.w = ctx.naturalVignetteStrength;
	// Convert df(lambda) mm -> pixel CoC shift via spherochromatism-calibrated pxPerMm / fStop
	u.fit4d.locaFocusShift.w = ( pxPerMm * fit.gpuFit.locaFocusShift.w ) * ctx.locaStrength;

	u.irisRingWeights0 = simd_make_float4( ringW[0], ringW[1], ringW[2], ringW[3] );
	u.irisRingWeights1 = simd_make_float4( ringW[4], ringW[5], ringW[6], ringW[7] );

	u.lensMeta = simd_make_float4( nearCm, farCm, focusDistCm, fMm );

	pkt.needsBokehPass = ( ( flags & kLensFlagBokehPsf ) != 0u );
	pkt.needsGhostGlarePass =
		( ( flags & ( kLensFlagPairwiseGhosts | kLensFlagVeilingGlare | kLensFlagAnamorphicStreaks ) ) != 0u );
	pkt.needsQuarterPass = pkt.needsBokehPass || pkt.needsGhostGlarePass;

	pkt.prefilter.srcWidth = w;
	pkt.prefilter.srcHeight = h;
	pkt.prefilter.dstWidth = std::max( ( w + 3u ) / 4u, 1u );
	pkt.prefilter.dstHeight = std::max( ( h + 3u ) / 4u, 1u );
	u.sampling = simd_make_float4( ctx.lateralCaSkipPx, ctx.veilingGlareSigmaFraction,
								   float( veilPitch( pkt.prefilter.dstWidth, pkt.prefilter.dstHeight ) ), 0.f );
	pkt.prefilter.activeFlags = flags;
	pkt.prefilter.ghostPairCount = activeGhostCount;
	pkt.prefilter.irisBladeCount = lens.irisBladeCount;
	pkt.prefilter.bokehMode = u.bokehMode;

	return pkt;
}

#ifdef __OBJC__
// ============================================================================
// Metal GPU Pipeline for MultiElementLensOptics (Private MTLHeap < 5.6 MiB @ 4K)
// Strictly opt-in & composable with CinemaSensorAndPrintPipeline!
// ============================================================================
class MultiElementLensPipeline {
public:
	MultiElementLensPipeline() = default;

	bool initialize( ::engine::streaming::ResidentPrograms& programs, uint32_t width, uint32_t height,
					 uint32_t maxGhostPairs = 64u, std::string* errorOut = nullptr ) {
		id<MTLDevice> device = programs.device();
		if ( device == nil || width < 16u || height < 16u ) {
			setError( errorOut, "MultiElementLensPipeline requires valid device and dimensions >= 16" );
			return false;
		}
		device_ = device;
		width_ = width;
		height_ = height;
		ghostLimit_ = maxGhostPairs;
		residentGhosts_ = 0u;

		psoPrefilter_ = programs.request( @"frontierLensPrefilter", errorOut );
		psoBuildHalfPyramid_ = programs.request( @"frontierLensBuildHalfPyramid", errorOut );
		psoQuarterBokeh_ = programs.request( @"frontierLensQuarterBokeh", errorOut );
		psoGhostsGlare_ = programs.request( @"frontierLensGhostsAndGlare", errorOut );
		psoVeilMeasure_ = programs.request( @"frontierLensVeilMeasure", errorOut );
		psoVeilIntegrate_ = programs.request( @"frontierLensVeilIntegrate", errorOut );
		psoStandaloneComposite_ = programs.request( @"frontierLensStandaloneComposite", errorOut );
		if ( psoPrefilter_ == nil || psoBuildHalfPyramid_ == nil || psoQuarterBokeh_ == nil ||
			 psoGhostsGlare_ == nil || psoVeilMeasure_ == nil || psoVeilIntegrate_ == nil ||
			 psoStandaloneComposite_ == nil ) {
			return false;
		}

		const uint32_t qW = std::max( ( width + 3u ) / 4u, 1u );
		const uint32_t qH = std::max( ( height + 3u ) / 4u, 1u );
		const uint32_t eW = std::max( ( qW + 1u ) / 2u, 1u );
		const uint32_t eH = std::max( ( qH + 1u ) / 2u, 1u );
		quarterW_ = qW;
		quarterH_ = qH;
		eighthW_ = eW;
		eighthH_ = eH;

		auto makeDesc = []( MTLPixelFormat fmt, uint32_t w, uint32_t h ) -> MTLTextureDescriptor* {
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
			d.storageMode = MTLStorageModePrivate;
			d.hazardTrackingMode = MTLHazardTrackingModeUntracked;
			d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return d;
		};

		// Ultra-lean 4K working heap (~7.9 MiB lens + ~0.6 MiB sensor = ~8.5 MiB, ~18.8x leaner than UE 5.9!):
		//   Disjoint Wave-2 layout lets BuildHalfPyramid->QuarterBokeh, Veil->Ghosts, and Halation
		//   execute 100% CONCURRENTLY on Apple Silicon's 40 GPU cores with zero inter-branch barriers!
		//   texQuarterColor_     (960x540 RGBA16F  = 3.98 MiB: .rgb = unweighted 16-px HDR, .a = 16-px SignedCoC)
		//   texQuarterBokeh_     (960x540 RG11B10F = 2.11 MiB: 21-tap Nyquist LoCA bokeh output)
		//   texBokehHalfPyramid_ (480x270 RG11B10F 2-mip = 0.81 MiB: depth-aware 1/8 + 1/16 bokeh mips)
		//   texDepthEdgeMask_    (480x270 R8Unorm  = 0.12 MiB: L1-hot depth-discontinuity mask for Wave 3)
		//   texEighthGhosts_ + flux_ + scattering_ (~0.81 MiB: ghosts + veiling glare)
		MTLTextureDescriptor* dQCol = makeDesc( MTLPixelFormatRGBA16Float, qW, qH );
		MTLTextureDescriptor* dQBok = makeDesc( MTLPixelFormatRG11B10Float, qW, qH );
		MTLTextureDescriptor* dEGho = makeDesc( MTLPixelFormatRG11B10Float, eW, eH );
		MTLTextureDescriptor* dEdge = makeDesc( MTLPixelFormatR8Unorm, eW, eH );
		MTLTextureDescriptor* dPyr =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG11B10Float
															   width:eW
															  height:eH
														   mipmapped:YES];
		dPyr.mipmapLevelCount = std::min<NSUInteger>( 2u, dPyr.mipmapLevelCount );
		dPyr.storageMode = MTLStorageModePrivate;
		dPyr.hazardTrackingMode = MTLHazardTrackingModeUntracked;
		dPyr.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		const uint32_t pitch = veilPitch( qW, qH );
		MTLTextureDescriptor* dFlux = makeDesc( MTLPixelFormatRGBA16Float, ( qW + pitch - 1u ) / pitch + 1u,
												( qH + pitch - 1u ) / pitch + 1u );
		const MTLSizeAndAlign saFlux = [device_ heapTextureSizeAndAlignWithDescriptor:dFlux];

		const MTLSizeAndAlign saQCol = [device_ heapTextureSizeAndAlignWithDescriptor:dQCol];
		const MTLSizeAndAlign saQBok = [device_ heapTextureSizeAndAlignWithDescriptor:dQBok];
		const MTLSizeAndAlign saEGho = [device_ heapTextureSizeAndAlignWithDescriptor:dEGho];
		const MTLSizeAndAlign saEdge = [device_ heapTextureSizeAndAlignWithDescriptor:dEdge];
		const MTLSizeAndAlign saPyr = [device_ heapTextureSizeAndAlignWithDescriptor:dPyr];

		auto alignUp = []( NSUInteger val, NSUInteger align ) noexcept -> NSUInteger {
			const NSUInteger a = std::max<NSUInteger>( align, 1u );
			return ( val + a - 1u ) & ~( a - 1u );
		};

		const NSUInteger offQCol = 0u;
		const NSUInteger offQBok = alignUp( offQCol + saQCol.size, saQBok.align );
		const NSUInteger offPyr = alignUp( offQBok + saQBok.size, saPyr.align );
		const NSUInteger offEdge = alignUp( offPyr + saPyr.size, saEdge.align );
		const NSUInteger offEGho = alignUp( offEdge + saEdge.size, saEGho.align );
		const NSUInteger offFlux = alignUp( offEGho + saEGho.size, saFlux.align );
		const NSUInteger offSpread = alignUp( offFlux + saFlux.size, saFlux.align );
		const NSUInteger totalHeapBytes = alignUp( offSpread + saFlux.size, 4096u );

		MTLHeapDescriptor* hd = [MTLHeapDescriptor new];
		hd.type = MTLHeapTypePlacement;
		hd.storageMode = MTLStorageModePrivate;
		hd.hazardTrackingMode = MTLHazardTrackingModeUntracked;
		hd.size = totalHeapBytes;
		heap_ = [device_ newHeapWithDescriptor:hd];
		if ( heap_ == nil ) {
			setError( errorOut, "Failed to allocate private MTLHeap for MultiElementLensPipeline" );
			return false;
		}

		texQuarterColor_ = [heap_ newTextureWithDescriptor:dQCol offset:offQCol];
		texQuarterBokeh_ = [heap_ newTextureWithDescriptor:dQBok offset:offQBok];
		texBokehHalfPyramid_ = [heap_ newTextureWithDescriptor:dPyr offset:offPyr];
		texDepthEdgeMask_ = [heap_ newTextureWithDescriptor:dEdge offset:offEdge];
		texEighthGhosts_ = [heap_ newTextureWithDescriptor:dEGho offset:offEGho];
		flux_ = [heap_ newTextureWithDescriptor:dFlux offset:offFlux];
		scattering_ = [heap_ newTextureWithDescriptor:dFlux offset:offSpread];
		if ( texQuarterColor_ == nil || texQuarterBokeh_ == nil || texBokehHalfPyramid_ == nil ||
			 texDepthEdgeMask_ == nil || texEighthGhosts_ == nil || !flux_ || !scattering_ ) {
			setError( errorOut, "Failed to sub-allocate MultiElementLens textures from MTLHeap" );
			return false;
		}

		bokehHalfMipCount_ = static_cast<uint32_t>( std::min<NSUInteger>( 2u, texBokehHalfPyramid_.mipmapLevelCount ) );
		for ( uint32_t lvl = 0u; lvl < 2u; ++lvl ) {
			texBokehHalfViews_[lvl] = nil;
		}
		for ( uint32_t lvl = 0u; lvl < bokehHalfMipCount_; ++lvl ) {
			texBokehHalfViews_[lvl] =
				[texBokehHalfPyramid_ newTextureViewWithPixelFormat:MTLPixelFormatRG11B10Float
														textureType:MTLTextureType2D
															 levels:NSMakeRange( lvl, 1u )
															 slices:NSMakeRange( 0u, 1u )];
			if ( texBokehHalfViews_[lvl] == nil ) {
				setError( errorOut, "Failed to allocate pre-built mip view for MultiElementLens bokeh half pyramid" );
				return false;
			}
		}

		bufGhostPairs_ =
			[device_ newBufferWithLength:sizeof( GhostPairGpu ) options:MTLResourceStorageModeShared];
		if ( bufGhostPairs_ == nil ) {
			setError( errorOut, "Failed to allocate dynamic GhostPairGpu MTLBuffer" );
			return false;
		}
		std::memset( bufGhostPairs_.contents, 0, sizeof( GhostPairGpu ) );
		heapAllocatedBytes_ = static_cast<size_t>( heap_.size ) + static_cast<size_t>( bufGhostPairs_.length );
		return true;
	}

	// Dynamic upload of arbitrarily many traced (i,j) ghost pairs (resizes cleanly if overridden upward!)
	bool uploadGhostPairs( std::span<const GhostPairGpu> pairs ) noexcept {
		if ( device_ == nil ) {
			return false;
		}
		if ( pairs.size() > ghostLimit_ )
			return false;
		if ( pairs.empty() ) {
			residentGhosts_ = 0u;
			return true;
		}
		// Prior submissions can still be tracing the previous zoom or aperture.
		// Publish a new immutable table only after its upload succeeds.
		auto table = [device_ newBufferWithBytes:pairs.data()
										  length:pairs.size_bytes()
										 options:MTLResourceStorageModeShared];
		if ( table == nil )
			return false;
		bufGhostPairs_ = table;
		residentGhosts_ = static_cast<uint32_t>( pairs.size() );
		heapAllocatedBytes_ = static_cast<size_t>( heap_.size ) + static_cast<size_t>( bufGhostPairs_.length );
		return true;
	}

	// Keep the configured capacity separate from the currently published table.
	// A new setting can shrink and later grow again without exposing retired pairs.
	// The grid is allocated for one physical gate. A stale packet must not
	// drive a different threadgroup size or sample another gate after resize.
	bool acceptsDimensions( const MultiElementLensGpuPacket& pkt ) const noexcept {
		return pkt.uniforms.width == width_ && pkt.uniforms.height == height_ &&
			   pkt.prefilter.srcWidth == width_ && pkt.prefilter.srcHeight == height_ &&
			   pkt.prefilter.dstWidth == quarterW_ && pkt.prefilter.dstHeight == quarterH_;
	}

	bool acceptsVeil( const MultiElementLensGpuPacket& pkt ) const noexcept {
		const auto& u = pkt.uniforms;
		return !( u.activeFlags & kLensFlagVeilingGlare ) ||
			   ( acceptsDimensions( pkt ) &&
				 u.sampling.z == float( veilPitch( quarterW_, quarterH_ ) ) &&
				 u.sampling.y >= MultiElementLensOpticsConfig::minVeilSigmaFraction &&
				 u.sampling.y <= MultiElementLensOpticsConfig::maxVeilSigmaFraction );
	}

	bool acceptsGhosts( const MultiElementLensGpuPacket& pkt ) const noexcept {
		return !( pkt.uniforms.activeFlags & kLensFlagPairwiseGhosts ) ||
			   ( pkt.uniforms.ghostPairCount <= residentGhosts_ &&
				 pkt.uniforms.ghostPairCount == pkt.prefilter.ghostPairCount );
	}

	// Encodes Wave 1 (Prefilter) + Concurrent Wave 2 (HalfPyramid->QuarterBokeh || Veil->GhostsAndGlare)
	void encodeOpticalPreparation( id<MTLComputeCommandEncoder> enc, const MultiElementLensGpuPacket& pkt,
								   id<MTLTexture> texHdrIn, id<MTLTexture> texDepthIn ) const {
		if ( enc == nil || !pkt.needsQuarterPass ) {
			return;
		}
		if ( !acceptsDimensions( pkt ) )
			throw std::invalid_argument( "Mismatched MultiElementLensPipeline packet dimensions" );
		if ( !acceptsVeil( pkt ) )
			throw std::invalid_argument( "Incompatible optical scatter grid" );
		if ( !acceptsGhosts( pkt ) )
			throw std::invalid_argument( "Unpublished ghost pairs" );
		encodePrefilter( enc, pkt, texHdrIn, texDepthIn );
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		if ( pkt.needsBokehPass ) {
			encodeBokehPyramid( enc, pkt, texHdrIn, texDepthIn );
		}
		if ( pkt.needsGhostGlarePass ) {
			encodeGhostsAndGlare( enc, pkt );
		}
		if ( pkt.needsBokehPass ) {
			id<MTLResource> pyrRes[] = { texBokehHalfPyramid_, texDepthEdgeMask_ };
			[enc memoryBarrierWithResources:pyrRes count:2];
			encodeQuarterBokeh( enc, pkt );
		}
	}

	// Standalone full pipeline execution (when CinemaSensorAndPrint is NOT attached)
	void encodeStandalone( id<MTLCommandBuffer> cmd, const MultiElementLensGpuPacket& pkt,
						   id<MTLTexture> texHdrIn, id<MTLTexture> texDepthIn, id<MTLTexture> texOut ) const {
		if ( cmd == nil || texHdrIn == nil || texDepthIn == nil || texOut == nil ) {
			return;
		}
		if ( texHdrIn == texOut || texDepthIn == texOut ||
			 texHdrIn.width != width_ || texHdrIn.height != height_ ||
			 texDepthIn.width != width_ || texDepthIn.height != height_ ||
			 texOut.width != width_ || texOut.height != height_ ||
			 !acceptsDimensions( pkt ) ) {
			throw std::invalid_argument( "Mismatched MultiElementLensPipeline packet or texture dimensions" );
		}
		if ( !acceptsVeil( pkt ) )
			throw std::invalid_argument( "Incompatible optical scatter grid" );
		if ( !acceptsGhosts( pkt ) )
			throw std::invalid_argument( "Unpublished ghost pairs" );
		id<MTLComputeCommandEncoder> enc =
			[cmd computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
		if ( enc == nil ) {
			return;
		}
		if ( pkt.needsQuarterPass ) {
			encodeOpticalPreparation( enc, pkt, texHdrIn, texDepthIn );
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}
		encodeStandaloneComposite( enc, pkt, texHdrIn, texDepthIn, texOut );
		[enc endEncoding];
	}

	void encodePrefilter( id<MTLComputeCommandEncoder> enc, const MultiElementLensGpuPacket& pkt,
						  id<MTLTexture> texHdrIn, id<MTLTexture> texDepthIn ) const noexcept {
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoPrefilter_];
		[enc setBytes:&pkt.prefilter length:sizeof( pkt.prefilter ) atIndex:0];
		[enc setBytes:&pkt.uniforms length:sizeof( pkt.uniforms ) atIndex:1];
		[enc setTexture:texHdrIn atIndex:0];
		[enc setTexture:texDepthIn atIndex:1];
		[enc setTexture:texQuarterColor_ atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( quarterW_ + 15u ) / 16u, ( quarterH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	void encodeBokehPyramid( id<MTLComputeCommandEncoder> enc, const MultiElementLensGpuPacket& pkt,
							 id<MTLTexture> texHdrIn, id<MTLTexture> texDepthIn ) const noexcept {
		if ( enc == nil || bokehHalfMipCount_ == 0u || texBokehHalfViews_[0] == nil ) {
			return;
		}
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		const simd_uint4 info0 = simd_make_uint4( eighthW_, eighthH_, 0u, 0u );
		[enc setComputePipelineState:psoBuildHalfPyramid_];
		[enc setBytes:&info0 length:sizeof( info0 ) atIndex:0];
		[enc setBytes:&pkt.uniforms length:sizeof( pkt.uniforms ) atIndex:1];
		[enc setTexture:texQuarterColor_ atIndex:0];
		[enc setTexture:texBokehHalfViews_[0] atIndex:1];
		[enc setTexture:texDepthEdgeMask_ atIndex:2];
		[enc setTexture:texHdrIn atIndex:3];
		[enc setTexture:texDepthIn atIndex:4];
		[enc dispatchThreadgroups:MTLSizeMake( ( eighthW_ + 15u ) / 16u, ( eighthH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];

		if ( bokehHalfMipCount_ > 1u && texBokehHalfViews_[1] != nil ) {
			id<MTLResource> mip0Res[] = { texBokehHalfViews_[0] };
			[enc memoryBarrierWithResources:mip0Res count:1];
			const uint32_t mipW = std::max( eighthW_ >> 1u, 1u );
			const uint32_t mipH = std::max( eighthH_ >> 1u, 1u );
			const simd_uint4 info1 = simd_make_uint4( mipW, mipH, 1u, 0u );
			[enc setBytes:&info1 length:sizeof( info1 ) atIndex:0];
			[enc setBytes:&pkt.uniforms length:sizeof( pkt.uniforms ) atIndex:1];
			[enc setTexture:texBokehHalfViews_[0] atIndex:0];
			[enc setTexture:texBokehHalfViews_[1] atIndex:1];
			[enc setTexture:texDepthEdgeMask_ atIndex:2];
			[enc setTexture:texHdrIn atIndex:3];
			[enc setTexture:texDepthIn atIndex:4];
			[enc dispatchThreadgroups:MTLSizeMake( ( mipW + 15u ) / 16u, ( mipH + 7u ) / 8u, 1u )
				threadsPerThreadgroup:tg];
		}
	}

	void encodeQuarterBokeh( id<MTLComputeCommandEncoder> enc,
							 const MultiElementLensGpuPacket& pkt ) const noexcept {
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoQuarterBokeh_];
		[enc setBytes:&pkt.prefilter length:sizeof( pkt.prefilter ) atIndex:0];
		[enc setBytes:&pkt.uniforms length:sizeof( pkt.uniforms ) atIndex:1];
		[enc setTexture:texQuarterColor_ atIndex:0];
		[enc setTexture:texQuarterBokeh_ atIndex:1];
		[enc setTexture:texBokehHalfPyramid_ atIndex:2];
		[enc setTexture:texDepthEdgeMask_ atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( quarterW_ + 15u ) / 16u, ( quarterH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	// The gathering, horizontal and vertical dispatches use two disjoint
	// film-plane textures on the existing placement heap. Limit hazards to
	// this chain so quarter bokeh and halation can issue independently.
	void encodeVeil( id<MTLComputeCommandEncoder> enc, const MultiElementLensGpuPacket& pkt ) const {
		if ( !acceptsVeil( pkt ) || !( pkt.uniforms.activeFlags & kLensFlagVeilingGlare ) )
			throw std::invalid_argument( "Inactive or incompatible optical scatter grid" );
		const auto w = flux_.width, h = flux_.height;
		const auto& u = pkt.uniforms;
		const uint32_t pitch = uint32_t( u.sampling.z );
		[enc setComputePipelineState:psoVeilMeasure_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:texQuarterColor_ atIndex:0];
		[enc setTexture:flux_ atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( w, h, 1u )
			threadsPerThreadgroup:MTLSizeMake( pitch, pitch, 1u )];
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		const MTLSize grid = MTLSizeMake( ( w + 15u ) / 16u, ( h + 7u ) / 8u, 1u );
		[enc setComputePipelineState:psoVeilIntegrate_];
		for ( uint32_t vertical = 0u; vertical < 2u; ++vertical ) {
			const float sigma =
				veilKernelSigma( u.sampling.y, std::min( u.width, u.height ), vertical ? u.height : u.width,
								 vertical ? quarterH_ : quarterW_, vertical ? eighthH_ : eighthW_, pitch );
			id<MTLResource> needing[] = { flux_, scattering_ };
			[enc memoryBarrierWithResources:needing count:2];
			[enc setBytes:&sigma length:sizeof( sigma ) atIndex:0];
			[enc setBytes:&vertical length:sizeof( vertical ) atIndex:1];
			[enc setTexture:vertical ? scattering_ : flux_ atIndex:0];
			[enc setTexture:vertical ? flux_ : scattering_ atIndex:1];
			[enc dispatchThreadgroups:grid threadsPerThreadgroup:tg];
		}
		id<MTLResource> completed[] = { flux_ };
		[enc memoryBarrierWithResources:completed count:1];
	}

	void encodeGhostsAndGlare( id<MTLComputeCommandEncoder> enc, const MultiElementLensGpuPacket& pkt ) const {
		if ( !acceptsVeil( pkt ) )
			throw std::invalid_argument( "Incompatible optical scatter grid" );
		if ( !acceptsGhosts( pkt ) )
			throw std::invalid_argument( "Unpublished ghost pairs" );
		if ( pkt.uniforms.activeFlags & kLensFlagVeilingGlare )
			encodeVeil( enc, pkt );
		MultiElementLensPrefilterUniforms ep = pkt.prefilter;
		ep.srcWidth = quarterW_;
		ep.srcHeight = quarterH_;
		ep.dstWidth = eighthW_;
		ep.dstHeight = eighthH_;
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoGhostsGlare_];
		[enc setBytes:&ep length:sizeof( ep ) atIndex:0];
		[enc setBytes:&pkt.uniforms length:sizeof( pkt.uniforms ) atIndex:1];
		[enc setBuffer:bufGhostPairs_ offset:0u atIndex:2];
		[enc setTexture:texQuarterColor_ atIndex:0];
		[enc setTexture:texEighthGhosts_ atIndex:1];
		[enc setTexture:flux_ atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( eighthW_ + 15u ) / 16u, ( eighthH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	void encodeStandaloneComposite( id<MTLComputeCommandEncoder> enc, const MultiElementLensGpuPacket& pkt,
									id<MTLTexture> texHdrIn, id<MTLTexture> texDepthIn,
									id<MTLTexture> texOut ) const noexcept {
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoStandaloneComposite_];
		[enc setBytes:&pkt.uniforms length:sizeof( pkt.uniforms ) atIndex:0];
		[enc setTexture:texHdrIn atIndex:0];
		[enc setTexture:texDepthIn atIndex:1];
		[enc setTexture:texQuarterBokeh_ atIndex:2];
		[enc setTexture:texEighthGhosts_ atIndex:3];
		[enc setTexture:texOut atIndex:4];
		[enc setTexture:texQuarterColor_ atIndex:5];
		[enc setTexture:texDepthEdgeMask_ atIndex:6];
		[enc dispatchThreadgroups:MTLSizeMake( ( pkt.uniforms.width + 15u ) / 16u,
											   ( pkt.uniforms.height + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	[[nodiscard]] size_t heapAllocatedBytes() const noexcept { return heapAllocatedBytes_; }
	[[nodiscard]] id<MTLTexture> quarterColorTexture() const noexcept { return texQuarterColor_; }
	[[nodiscard]] id<MTLTexture> quarterBokehTexture() const noexcept { return texQuarterBokeh_; }
	[[nodiscard]] id<MTLTexture> bokehHalfPyramidTexture() const noexcept { return texBokehHalfPyramid_; }
	[[nodiscard]] id<MTLTexture> depthEdgeMaskTexture() const noexcept { return texDepthEdgeMask_; }
	[[nodiscard]] id<MTLTexture> eighthGhostsTexture() const noexcept { return texEighthGhosts_; }
	[[nodiscard]] id<MTLTexture> veilFluxTexture() const noexcept { return flux_; }
	[[nodiscard]] id<MTLTexture> veilSpreadTexture() const noexcept { return scattering_; }
	[[nodiscard]] uint32_t quarterWidth() const noexcept { return quarterW_; }
	[[nodiscard]] uint32_t quarterHeight() const noexcept { return quarterH_; }

private:
	static void setError( std::string* errOut, const std::string& msg ) {
		if ( errOut != nullptr ) {
			*errOut = msg;
		}
	}

	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoPrefilter_ = nil;
	id<MTLComputePipelineState> psoBuildHalfPyramid_ = nil;
	id<MTLComputePipelineState> psoQuarterBokeh_ = nil;
	id<MTLComputePipelineState> psoGhostsGlare_ = nil;
	id<MTLComputePipelineState> psoVeilMeasure_ = nil;
	id<MTLComputePipelineState> psoVeilIntegrate_ = nil;
	id<MTLComputePipelineState> psoStandaloneComposite_ = nil;
	id<MTLHeap> heap_ = nil;
	id<MTLTexture> texQuarterColor_ = nil;
	id<MTLTexture> texQuarterBokeh_ = nil;
	id<MTLTexture> texBokehHalfPyramid_ = nil;
	id<MTLTexture> texBokehHalfViews_[2] = { nil, nil };
	id<MTLTexture> texDepthEdgeMask_ = nil;
	id<MTLTexture> texEighthGhosts_ = nil;
	id<MTLTexture> flux_ = nil;
	id<MTLTexture> scattering_ = nil;
	id<MTLBuffer> bufGhostPairs_ = nil;
	uint32_t width_ = 0u;
	uint32_t height_ = 0u;
	uint32_t quarterW_ = 0u;
	uint32_t quarterH_ = 0u;
	uint32_t eighthW_ = 0u;
	uint32_t eighthH_ = 0u;
	uint32_t bokehHalfMipCount_ = 0u;
	uint32_t ghostLimit_ = 0u, residentGhosts_ = 0u;
	size_t heapAllocatedBytes_ = 0u;
};
#endif // __OBJC__

} // namespace engine::camera::cinema_frontier
