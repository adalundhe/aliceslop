#pragma once

#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Color/SpectralEngine.h"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::camera::lab {

// ============================================================================
// Optical Lens Bench, Schott/Ohara Sellmeier Dispersion Catalog,
// Exact Abeles 2x2 Multi-Layer Thin-Film Coating Solver, Vintage Lens Flaws,
// 3D Sequential Skew-Ray Tracer, Spot-Diagram & MTF Laboratory
//
// Units & Optical Sign Conventions:
//   - Optical bench ray-trace coordinates: millimetres (mm), +Z optical axis
//     from object (z = -inf) through lens elements toward sensor (+Z).
//   - Radius of curvature R > 0: center of curvature lies to the right (+Z).
//   - Wavelengths in nanometres (nm), Fraunhofer lines:
//       F = 486.1327 nm (blue), d = 587.5618 nm (yellow-green), C = 656.2725 nm (red).
//   - Spot radii reported in micrometres (um); MTF in cycles/mm (lp/mm).
// ============================================================================

inline constexpr double kBenchPi = 3.14159265358979323846;
inline constexpr double kBenchTwoPi = 2.0 * kBenchPi;
inline constexpr double kBenchDegToRad = kBenchPi / 180.0;
inline constexpr double kFraunhoferF_Nm = 486.1327;
inline constexpr double kFraunhoferD_Nm = 587.5618;
inline constexpr double kFraunhoferC_Nm = 656.2725;
inline constexpr double kFraunhoferG_Nm = 435.8343;
inline constexpr double kDesignGreenNm = 550.0;

// ============================================================================
// 1. Real Schott / Ohara Optical Glass Catalog (6-Coefficient Sellmeier)
//    n^2(lam) = 1 + B1*lam^2/(lam^2-C1) + B2*lam^2/(lam^2-C2) + B3*lam^2/(lam^2-C3)
//    where lam is wavelength in micrometres (relative to standard air n_air = 1.0).
// ============================================================================
enum class GlassId : uint32_t {
	Air = 0u,
	N_BK7 = 1u,
	N_SF11 = 2u,
	N_LAF2 = 3u,
	N_SK16 = 4u,
	N_FK51A_ED = 5u,
	CaF2_Fluorite = 6u,
	FusedSilica = 7u,
	N_LASF9 = 8u,
	S_FPL53 = 9u,
	BuiltinCount = 10u,
};

struct OpticalGlassData {
	std::string name{};
	std::string manufacturer{};
	double b1 = 0.0;
	double b2 = 0.0;
	double b3 = 0.0;
	double c1 = 0.0; // um^2
	double c2 = 0.0; // um^2
	double c3 = 0.0; // um^2
	double internalTransmittance10mm = 0.998;
	double densityGPerCm3 = 2.51;
	bool isAir = false;

	[[nodiscard]] double refractiveIndex( double wavelengthNm ) const noexcept {
		if ( isAir ) {
			return 1.0;
		}
		const double lamUm = std::clamp( wavelengthNm, 250.0, 2500.0 ) * 1e-3;
		const double l2 = lamUm * lamUm;
		auto term = [&]( double b, double c ) noexcept -> double {
			if ( b == 0.0 ) {
				return 0.0;
			}
			const double denom = l2 - c;
			return ( std::abs( denom ) > 1e-12 ) ? ( ( b * l2 ) / denom ) : 0.0;
		};
		const double n2 = 1.0 + term( b1, c1 ) + term( b2, c2 ) + term( b3, c3 );
		return std::sqrt( std::max( n2, 1.0 ) );
	}

	[[nodiscard]] double abbeNumberVd() const noexcept {
		if ( isAir ) {
			return 0.0;
		}
		const double nd = refractiveIndex( kFraunhoferD_Nm );
		const double nF = refractiveIndex( kFraunhoferF_Nm );
		const double nC = refractiveIndex( kFraunhoferC_Nm );
		const double denom = nF - nC;
		return ( std::abs( denom ) > 1e-9 ) ? ( ( nd - 1.0 ) / denom ) : 1000.0;
	}

	// Relative partial dispersion P_{g,F} = (n_g - n_F) / (n_F - n_C) for apochromat design.
	[[nodiscard]] double partialDispersionPgF() const noexcept {
		if ( isAir ) {
			return 0.0;
		}
		const double ng = refractiveIndex( kFraunhoferG_Nm );
		const double nF = refractiveIndex( kFraunhoferF_Nm );
		const double nC = refractiveIndex( kFraunhoferC_Nm );
		const double denom = nF - nC;
		return ( std::abs( denom ) > 1e-9 ) ? ( ( ng - nF ) / denom ) : 0.0;
	}
};

class OpticalGlassCatalog {
public:
	OpticalGlassCatalog() { initBuiltins(); }

	[[nodiscard]] static const OpticalGlassCatalog& defaultCatalog() {
		static const OpticalGlassCatalog kInstance{};
		return kInstance;
	}

	[[nodiscard]] uint32_t glassCount() const noexcept { return static_cast<uint32_t>( glasses_.size() ); }

	// Registers an arbitrary custom Sellmeier glass with zero artificial capacity cap.
	[[nodiscard]] uint32_t registerCustomGlass( OpticalGlassData glass ) {
		const uint32_t handle = static_cast<uint32_t>( glasses_.size() );
		glasses_.push_back( std::move( glass ) );
		return handle;
	}

	[[nodiscard]] const OpticalGlassData& get( uint32_t handle ) const noexcept {
		if ( handle < glasses_.size() ) {
			return glasses_[handle];
		}
		return glasses_[0];
	}

	[[nodiscard]] const OpticalGlassData& get( GlassId id ) const noexcept {
		return get( static_cast<uint32_t>( id ) );
	}

	[[nodiscard]] int32_t findByName( std::string_view name ) const noexcept {
		for ( size_t i = 0u; i < glasses_.size(); ++i ) {
			if ( glasses_[i].name == name ) {
				return static_cast<int32_t>( i );
			}
		}
		return -1;
	}

	[[nodiscard]] double refractiveIndex( uint32_t handle, double wavelengthNm ) const noexcept {
		return get( handle ).refractiveIndex( wavelengthNm );
	}

	[[nodiscard]] double refractiveIndex( GlassId id, double wavelengthNm ) const noexcept {
		return get( id ).refractiveIndex( wavelengthNm );
	}

	[[nodiscard]] double abbeNumberVd( uint32_t handle ) const noexcept { return get( handle ).abbeNumberVd(); }

	[[nodiscard]] double abbeNumberVd( GlassId id ) const noexcept { return get( id ).abbeNumberVd(); }

private:
	void initBuiltins() {
		glasses_.clear();
		glasses_.reserve( static_cast<size_t>( GlassId::BuiltinCount ) );

		// 0: Standard Air (Schott Sellmeier coefficients are defined relative to standard air = 1.0)
		glasses_.push_back(
			OpticalGlassData{ "Air", "Ambient", 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0012, true } );

		// 1: Schott N-BK7 (517642 — borosilicate crown)
		glasses_.push_back( OpticalGlassData{ "N_BK7", "Schott", 1.03961212, 0.231792344, 1.01046945,
											  0.00600069867, 0.0200179144, 103.560653, 0.999, 2.51, false } );

		// 2: Schott N-SF11 (785258 — dense flint)
		glasses_.push_back( OpticalGlassData{ "N_SF11", "Schott", 1.73759695, 0.313747346, 1.89878101,
											  0.0131887070, 0.0623068142, 155.236290, 0.996, 3.22, false } );

		// 3: Schott N-LAF2 (744449 — lanthanum flint)
		glasses_.push_back( OpticalGlassData{ "N_LAF2", "Schott", 1.80984227, 0.15729555, 1.0930037,
											  0.0101711622, 0.0442431765, 100.687748, 0.995, 4.30, false } );

		// 4: Schott N-SK16 (620603 — dense barium crown)
		glasses_.push_back( OpticalGlassData{ "N_SK16", "Schott", 1.34317774, 0.241144399, 0.994317969,
											  0.00704687339, 0.0229005000, 92.7508526, 0.998, 3.58, false } );

		// 5: Schott N-FK51A (487845 — extra-low-dispersion fluorophosphate crown)
		glasses_.push_back( OpticalGlassData{ "N_FK51A_ED", "Schott", 0.971247817, 0.216901417, 0.904651666,
											  0.00472301995, 0.0153575612, 168.681330, 0.999, 3.68, false } );

		// 6: CaF2 Fluorite (Malitson 1963 — apochromatic crystal, Vd ~ 95.0)
		glasses_.push_back( OpticalGlassData{ "CaF2_Fluorite", "Crystal", 0.5675888, 0.4710914, 3.8484723,
											  0.0025264300, 0.0100783328, 1200.55597, 0.9995, 3.18, false } );

		// 7: Fused Silica SiO2 (Malitson 1965 — UV/visible standard)
		glasses_.push_back( OpticalGlassData{ "FusedSilica", "Synthetic", 0.6961663, 0.4079426, 0.8974794,
											  0.00467914826, 0.0135120631, 97.9340025, 0.9998, 2.20, false } );

		// 8: Schott N-LASF9 (850322 — high-index lanthanum dense flint)
		glasses_.push_back( OpticalGlassData{ "N_LASF9", "Schott", 2.00029547, 0.298926886, 1.80691843,
											  0.0121426017, 0.0538736236, 156.530829, 0.992, 4.44, false } );

		// 9: Ohara S-FPL53 (439950 — ultra-low dispersion fluorophosphate ED)
		glasses_.push_back( OpticalGlassData{ "S_FPL53", "Ohara", 0.983532327, 0.0695688140, 1.11409238,
											  0.00492234955, 0.0193581091, 264.275294, 0.999, 3.62, false } );
	}

	std::vector<OpticalGlassData> glasses_{};
};

// ============================================================================
// 2. Exact Abeles 2x2 Characteristic Matrix Multi-Layer Thin-Film Coating Solver
//    Solves s-polarization (TE), p-polarization (TM), unpolarized reflectance R,
//    transmittance T = 1 - R (lossless), and perceptual reflection tint RGB!
// ============================================================================
enum class CoatingMaterialId : uint8_t {
	MgF2 = 0,  // Low-index fluoride (n ~ 1.38 @ 550 nm)
	SiO2 = 1,  // Low-index silica (n ~ 1.46 @ 550 nm)
	Al2O3 = 2, // Mid-index alumina (n ~ 1.67 @ 550 nm)
	ZrO2 = 3,  // High-index zirconia (n ~ 2.06 @ 550 nm)
	TiO2 = 4,  // Very-high-index titania (n ~ 2.38 @ 550 nm)
	Custom = 5,
};

enum class CoatingPresetId : uint8_t {
	Uncoated = 0,
	SingleLayer_MgF2 = 1,		// Classic 1950s single quarter-wave MgF2 (~1.26% @ 550nm on N-BK7)
	BroadbandAR_3Layer_QHQ = 2, // Classic Quarter-Half-Quarter MgF2/ZrO2/Al2O3 (< 0.5% across 450-650nm)
	CinemaMultiCoat_5Layer = 3, // Modern 5-layer broadband cinema AR (< 0.3% across 430-670nm)
	VintageAmber_SingleCoat = 4,
};

struct CoatingLayer {
	CoatingMaterialId material = CoatingMaterialId::MgF2;
	double thicknessNm = 99.64; // Physical film thickness d_j in nm
	double customN550 = 1.38;	// Used when material == Custom
	double customCauchyB = 0.0; // um^2 dispersion slope for Custom
	double extinctionK = 0.0;	// Imaginary part k >= 0 (0 = lossless dielectric)

	[[nodiscard]] std::complex<double> complexIndex( double wavelengthNm ) const noexcept {
		const double lamUm = std::clamp( wavelengthNm, 250.0, 2500.0 ) * 1e-3;
		const double invL2 = 1.0 / ( lamUm * lamUm );
		const double invRef2 = 1.0 / ( 0.55 * 0.55 );
		double n = customN550;
		switch ( material ) {
			case CoatingMaterialId::MgF2:
				// Weak Cauchy dispersion anchored at n(550 nm) = 1.3800
				n = 1.3800 + 0.0022 * ( invL2 - invRef2 );
				break;
			case CoatingMaterialId::SiO2:
				n = 1.4600 + 0.0035 * ( invL2 - invRef2 );
				break;
			case CoatingMaterialId::Al2O3:
				// Evaporated Al2O3 dense optical film anchored at n(550 nm) = 1.685
				n = 1.6850 + 0.0055 * ( invL2 - invRef2 );
				break;
			case CoatingMaterialId::ZrO2:
				// High-index evaporated ZrO2 anchored at n(550 nm) = 2.060
				n = 2.0600 + 0.0150 * ( invL2 - invRef2 );
				break;
			case CoatingMaterialId::TiO2:
				n = 2.3800 + 0.0320 * ( invL2 - invRef2 );
				break;
			case CoatingMaterialId::Custom:
				n = customN550 + customCauchyB * ( invL2 - invRef2 );
				break;
		}
		return std::complex<double>{ std::max( n, 1.0 ), -std::max( extinctionK, 0.0 ) };
	}

	[[nodiscard]] static CoatingLayer quarterWave( CoatingMaterialId mat,
												   double designLambdaNm = kDesignGreenNm,
												   double quarterWaveMultiple = 1.0 ) noexcept {
		CoatingLayer layer{};
		layer.material = mat;
		const double nDesign = layer.complexIndex( designLambdaNm ).real();
		layer.thicknessNm = ( quarterWaveMultiple * designLambdaNm ) / ( 4.0 * std::max( nDesign, 1.0 ) );
		return layer;
	}
};

struct CoatingEvalResult {
	double reflectanceS = 0.0;
	double reflectanceP = 0.0;
	double reflectanceUnpolarized = 0.0;
	double transmittanceS = 1.0;
	double transmittanceP = 1.0;
	double transmittanceUnpolarized = 1.0;
};

class CoatingStack {
public:
	CoatingStack() = default;

	void clear() noexcept { layers_.clear(); }

	void addLayer( const CoatingLayer& layer ) { layers_.push_back( layer ); }

	void addQuarterWave( CoatingMaterialId mat, double designLambdaNm = kDesignGreenNm,
						 double quarterWaveMultiple = 1.0 ) {
		layers_.push_back( CoatingLayer::quarterWave( mat, designLambdaNm, quarterWaveMultiple ) );
	}

	[[nodiscard]] std::span<const CoatingLayer> layers() const noexcept { return layers_; }
	[[nodiscard]] size_t layerCount() const noexcept { return layers_.size(); }

	// Zero-allocation Abeles 2x2 transfer-matrix evaluation for arbitrary 0..N layers.
	[[nodiscard]] static CoatingEvalResult evaluateSpan( std::span<const CoatingLayer> layers, double nIncident,
														 double nSubstrate, double wavelengthNm,
														 double incidenceAngleRad = 0.0 ) noexcept {
		const double n0 = std::max( nIncident, 1.0 );
		const double ns = std::max( nSubstrate, 1.0 );
		const double lam = std::max( wavelengthNm, 200.0 );
		const double theta0 = std::clamp( incidenceAngleRad, 0.0, 0.5 * kBenchPi - 1e-6 );
		const double sin0 = std::sin( theta0 );
		const double cos0 = std::cos( theta0 );
		const double alpha = n0 * sin0; // Snell invariant N_j * sin(theta_j)

		auto safeCos = []( std::complex<double> nComplex, double snellAlpha ) noexcept -> std::complex<double> {
			const std::complex<double> sinJ = snellAlpha / nComplex;
			std::complex<double> cosJ = std::sqrt( std::complex<double>( 1.0, 0.0 ) - sinJ * sinJ );
			// Choose physical branch: Re(cosJ) >= 0, and for evanescent waves Im(n*cosJ) <= 0
			if ( cosJ.real() < 0.0 || ( std::abs( cosJ.real() ) < 1e-12 && cosJ.imag() > 0.0 ) ) {
				cosJ = -cosJ;
			}
			return cosJ;
		};

		auto evalPolarization = [&]( bool isP, double& outR, double& outT ) noexcept {
			std::complex<double> m00( 1.0, 0.0 ), m01( 0.0, 0.0 );
			std::complex<double> m10( 0.0, 0.0 ), m11( 1.0, 0.0 );

			for ( const auto& layer : layers ) {
				const std::complex<double> nj = layer.complexIndex( lam );
				const std::complex<double> cosJ = safeCos( nj, alpha );
				const std::complex<double> etaJ = isP ? ( nj / cosJ ) : ( nj * cosJ );
				const std::complex<double> delta = ( kBenchTwoPi / lam ) * nj * layer.thicknessNm * cosJ;
				const std::complex<double> c = std::cos( delta );
				const std::complex<double> s = std::sin( delta );
				const std::complex<double> iUnit( 0.0, 1.0 );
				const std::complex<double> a00 = c;
				const std::complex<double> a01 = ( iUnit * s ) / etaJ;
				const std::complex<double> a10 = iUnit * etaJ * s;
				const std::complex<double> a11 = c;

				const std::complex<double> n00 = m00 * a00 + m01 * a10;
				const std::complex<double> n01 = m00 * a01 + m01 * a11;
				const std::complex<double> n10 = m10 * a00 + m11 * a10;
				const std::complex<double> n11 = m10 * a01 + m11 * a11;
				m00 = n00;
				m01 = n01;
				m10 = n10;
				m11 = n11;
			}

			const std::complex<double> nc0( n0, 0.0 );
			const std::complex<double> ncs( ns, 0.0 );
			const std::complex<double> cosS = safeCos( ncs, alpha );
			const std::complex<double> eta0 = isP ? ( nc0 / cos0 ) : ( nc0 * cos0 );
			const std::complex<double> etaS = isP ? ( ncs / cosS ) : ( ncs * cosS );

			const std::complex<double> num = eta0 * m00 + eta0 * etaS * m01 - m10 - etaS * m11;
			const std::complex<double> den = eta0 * m00 + eta0 * etaS * m01 + m10 + etaS * m11;
			const std::complex<double> r = num / den;
			const std::complex<double> t = ( 2.0 * eta0 ) / den;

			outR = std::clamp( std::norm( r ), 0.0, 1.0 );
			// Total internal reflection (cosS purely imaginary) -> zero transmitted flux
			if ( cosS.real() <= 1e-12 ) {
				outT = 0.0;
			} else {
				const double fluxFactor = etaS.real() / std::max( eta0.real(), 1e-12 );
				outT = std::clamp( fluxFactor * std::norm( t ), 0.0, 1.0 );
			}
		};

		CoatingEvalResult res{};
		evalPolarization( false, res.reflectanceS, res.transmittanceS );
		evalPolarization( true, res.reflectanceP, res.transmittanceP );
		res.reflectanceUnpolarized = 0.5 * ( res.reflectanceS + res.reflectanceP );
		res.transmittanceUnpolarized = 0.5 * ( res.transmittanceS + res.transmittanceP );
		return res;
	}

	[[nodiscard]] CoatingEvalResult evaluate( double nIncident, double nSubstrate, double wavelengthNm,
											  double incidenceAngleRad = 0.0 ) const noexcept {
		return evaluateSpan( layers_, nIncident, nSubstrate, wavelengthNm, incidenceAngleRad );
	}

	// Integrates spectral reflectance across 380..780 nm under D65 into linear Rec.709 reflection tint RGB!
	[[nodiscard]] simd_float3 spectralReflectionTintRgb( const OpticalGlassData& substrate,
														 double incidenceAngleRad = 0.0 ) const noexcept {
		double sumX = 0.0, sumY = 0.0, sumZ = 0.0;
		double whiteY = 0.0;
		for ( uint32_t i = 0u; i < engine::color::kSpectralBins32; ++i ) {
			const float lam = engine::color::kSpectralMinNm +
							  ( float( i ) + 0.5f ) *
								  ( engine::color::kSpectralSpanNm / float( engine::color::kSpectralBins32 ) );
			const auto cmf = engine::color::spectralCie1931Cmf( lam );
			const float d65 = engine::color::spectralPlanckBlackbodyRelative( lam, 6504.0f );
			const double ns = substrate.refractiveIndex( double( lam ) );
			const double refl = evaluate( 1.0, ns, double( lam ), incidenceAngleRad ).reflectanceUnpolarized;
			const double rad = refl * double( d65 );
			sumX += rad * double( cmf.x );
			sumY += rad * double( cmf.y );
			sumZ += rad * double( cmf.z );
			whiteY += double( d65 ) * double( cmf.y );
		}
		const double invNorm = ( whiteY > 1e-12 ) ? ( 1.0 / whiteY ) : 1.0;
		const double X = sumX * invNorm;
		const double Y = sumY * invNorm;
		const double Z = sumZ * invNorm;
		// CIE XYZ -> Linear Rec.709
		const float r = static_cast<float>( std::max( 3.2404542 * X - 1.5371385 * Y - 0.4985314 * Z, 0.0 ) );
		const float g = static_cast<float>( std::max( -0.9692660 * X + 1.8760108 * Y + 0.0415560 * Z, 0.0 ) );
		const float b = static_cast<float>( std::max( 0.0556434 * X - 0.2040259 * Y + 1.0572252 * Z, 0.0 ) );
		const float peak = std::max( std::max( r, g ), std::max( b, 1e-6f ) );
		return simd_float3{ r / peak, g / peak, b / peak };
	}

	[[nodiscard]] static CoatingStack preset( CoatingPresetId id, double designLambdaNm = kDesignGreenNm ) {
		CoatingStack s{};
		switch ( id ) {
			case CoatingPresetId::Uncoated:
				break;
			case CoatingPresetId::SingleLayer_MgF2:
				s.addQuarterWave( CoatingMaterialId::MgF2, designLambdaNm, 1.0 );
				break;
			case CoatingPresetId::BroadbandAR_3Layer_QHQ:
				// Classic Quarter-Half-Quarter broadband AR: Air | MgF2 (QW) | ZrO2 (HW) | Al2O3 (QW) | Glass
				s.addQuarterWave( CoatingMaterialId::MgF2, designLambdaNm, 1.0 );
				s.addQuarterWave( CoatingMaterialId::ZrO2, designLambdaNm, 2.0 );
				s.addQuarterWave( CoatingMaterialId::Al2O3, designLambdaNm, 1.0 );
				break;
			case CoatingPresetId::CinemaMultiCoat_5Layer:
				// 5-layer broadband cinema AR (very low reflection across 420..680 nm)
				s.addQuarterWave( CoatingMaterialId::MgF2, designLambdaNm, 1.00 );
				s.addQuarterWave( CoatingMaterialId::ZrO2, designLambdaNm, 1.92 );
				s.addQuarterWave( CoatingMaterialId::SiO2, designLambdaNm, 0.22 );
				s.addQuarterWave( CoatingMaterialId::ZrO2, designLambdaNm, 0.30 );
				s.addQuarterWave( CoatingMaterialId::Al2O3, designLambdaNm, 0.88 );
				break;
			case CoatingPresetId::VintageAmber_SingleCoat:
				// Tuned slightly blue (~475 nm) -> characteristic warm amber/gold vintage flare sheen
				s.addQuarterWave( CoatingMaterialId::MgF2, 475.0, 1.0 );
				break;
		}
		return s;
	}

private:
	std::vector<CoatingLayer> layers_{};
};

// ============================================================================
// 3. Bespoke Vintage Lens Imperfections (Decentering, Tilt, Balsam Haze,
//    Micro-Scratch Directional Flare & Mechanical Iris Asymmetry)
// ============================================================================
struct LensCharacterFlaws {
	float decenterXMm = 0.0f;			 // Element lateral decenter X (mm) -> directional coma asymmetry
	float decenterYMm = 0.0f;			 // Element lateral decenter Y (mm)
	float tiltXRad = 0.0f;				 // Element tilt about X axis (rad) -> focal-plane tilt & astigmatism
	float tiltYRad = 0.0f;				 // Element tilt about Y axis (rad)
	float internalBalsamHaze = 0.0f;	 // 0..1 Canadian balsam veiling glare scatter
	float microScratchFlare = 0.0f;		 // 0..1 directional cleaning-mark micro-scratch streak intensity
	float microScratchAngleRad = 0.0f;	 // Directional orientation of cleaning micro-scratches
	float apertureBladeAsymmetry = 0.0f; // 0..1 mechanical iris blade play/asymmetry
	float apertureAsymmetryAngleRad = 0.0f;
	uint32_t decenteredSurfaceIndex = 0u; // Which surface receives the bulk assembly decenter/tilt
};

// ============================================================================
// 4. Optical Surface & Custom Bench Lens Assembly Prescription
// ============================================================================
struct OpticalSurface {
	double radiusMm = 0.0;			   // 0 = flat plane; >0 center to +Z; <0 center to -Z
	double cylindricalRadiusYMm = 0.0; // 0 = rotationally symmetric; non-zero = toroidal/cylindrical anamorphic
	double conicK = 0.0;			   // Conic constant (0=sphere, -1=paraboloid)
	double asphericA4 = 0.0;		   // Even asphere r^4 term
	double asphericA6 = 0.0;		   // Even asphere r^6 term
	double thicknessMm = 5.0;		   // Axial spacing to next surface (mm)
	double semiDiameterMm = 15.0;	   // Clear aperture semi-diameter (mm)
	uint32_t glassAfter = static_cast<uint32_t>( GlassId::Air );
	CoatingPresetId coatingPreset = CoatingPresetId::BroadbandAR_3Layer_QHQ;
	bool isStop = false;
	double decenterXMm = 0.0;
	double decenterYMm = 0.0;
	double tiltXRad = 0.0;
	double tiltYRad = 0.0;
};

struct BenchLensDesign {
	std::string name = "CustomBenchLens";
	std::vector<OpticalSurface> surfaces{};
	SensorGate sensor = SensorGate::fromFormat( SensorFormatId::FullFrame_36x24 );
	LensCharacterFlaws flaws{};
	float nominalFNumber = 2.8f;
	float anamorphicSqueeze = 1.0f;
	uint8_t irisBladeCount = 9u;
	float irisBladeCurvature = 0.35f;

	// Classic N-BK7 biconvex singlet (high spherical + longitudinal chromatic aberration reference).
	[[nodiscard]] static BenchLensDesign
	makeCrownSinglet( double focalMm = 50.0, float fNumber = 4.0f,
					  CoatingPresetId coating = CoatingPresetId::Uncoated ) {
		BenchLensDesign d{};
		d.name = "N_BK7_Singlet";
		d.nominalFNumber = fNumber;
		const double scale = focalMm / 50.0;
		const double semi = std::max( ( focalMm / std::max( double( fNumber ), 1.4 ) ) * 0.55, 4.0 );
		// Best-form N-BK7 singlet for infinity focus (minimal spherical for a singlet)
		d.surfaces.push_back( OpticalSurface{ 30.8 * scale, 0.0, 0.0, 0.0, 0.0, 4.5 * scale, semi,
											  static_cast<uint32_t>( GlassId::N_BK7 ), coating, true, 0.0, 0.0,
											  0.0, 0.0 } );
		d.surfaces.push_back( OpticalSurface{ -180.0 * scale, 0.0, 0.0, 0.0, 0.0, 46.5 * scale, semi,
											  static_cast<uint32_t>( GlassId::Air ), coating, false, 0.0, 0.0,
											  0.0, 0.0 } );
		return d;
	}

	// Fraunhofer-form cemented achromatic doublet (N-BK7 crown + N-SF11 dense flint):
	// Cancels primary F-C chromatic aberration (> 6x lower LoCA than singlet) & controls spherical aberration!
	[[nodiscard]] static BenchLensDesign
	makeAchromaticDoublet( double focalMm = 50.0, float fNumber = 4.0f,
						   CoatingPresetId coating = CoatingPresetId::BroadbandAR_3Layer_QHQ ) {
		BenchLensDesign d{};
		d.name = "AchromaticDoublet_NBK7_NSF11";
		d.nominalFNumber = fNumber;
		const double scale = focalMm / 50.0;
		const double semi = std::max( ( focalMm / std::max( double( fNumber ), 1.4 ) ) * 0.55, 4.0 );
		// Thick-lens achromatized radii for f=50mm (N-BK7 + N-SF11):
		// c1 - c2 = +0.06465, c2 - c3 = -0.01709 -> Fraunhofer zero-spherical bending:
		// R1 = +31.8 mm, R2 = -29.8 mm (cemented), R3 = -61.5 mm (slightly refined for thick glass)
		d.surfaces.push_back( OpticalSurface{ 32.0 * scale, 0.0, 0.0, 0.0, 0.0, 4.2 * scale, semi,
											  static_cast<uint32_t>( GlassId::N_BK7 ), coating, true, 0.0, 0.0,
											  0.0, 0.0 } );
		d.surfaces.push_back( OpticalSurface{ -28.8 * scale, 0.0, 0.0, 0.0, 0.0, 2.2 * scale, semi,
											  static_cast<uint32_t>( GlassId::N_SF11 ),
											  CoatingPresetId::Uncoated, false, 0.0, 0.0, 0.0, 0.0 } );
		d.surfaces.push_back( OpticalSurface{ -59.5 * scale, 0.0, 0.0, 0.0, 0.0, 45.0 * scale, semi,
											  static_cast<uint32_t>( GlassId::Air ), coating, false, 0.0, 0.0,
											  0.0, 0.0 } );
		return d;
	}

	// Classic 6-element / 4-group Double-Gauss 50 mm cinema prime (N-SK16 / N-LAF2 / N-SF11).
	[[nodiscard]] static BenchLensDesign
	makeDoubleGauss50mm( float fNumber = 2.0f,
						 CoatingPresetId coating = CoatingPresetId::CinemaMultiCoat_5Layer ) {
		BenchLensDesign d{};
		d.name = "DoubleGauss_50mm";
		d.nominalFNumber = fNumber;
		d.irisBladeCount = 9u;
		d.irisBladeCurvature = 0.55f;
		const uint32_t air = static_cast<uint32_t>( GlassId::Air );
		const uint32_t sk16 = static_cast<uint32_t>( GlassId::N_SK16 );
		const uint32_t laf2 = static_cast<uint32_t>( GlassId::N_LAF2 );
		const uint32_t sf11 = static_cast<uint32_t>( GlassId::N_SF11 );
		d.surfaces = {
			OpticalSurface{ 36.2, 0.0, 0.0, 0.0, 0.0, 4.4, 16.5, sk16, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 112.0, 0.0, 0.0, 0.0, 0.0, 0.6, 16.0, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 22.8, 0.0, 0.0, 0.0, 0.0, 5.2, 14.2, laf2, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ -95.0, 0.0, 0.0, 0.0, 0.0, 1.8, 12.6, sf11, CoatingPresetId::Uncoated, false, 0.0,
							0.0, 0.0, 0.0 },
			OpticalSurface{ 16.4, 0.0, 0.0, 0.0, 0.0, 5.5, 10.8, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 0.0, 0.0, 0.0, 0.0, 0.0, 5.8, 10.2, air, CoatingPresetId::Uncoated, true, 0.0, 0.0,
							0.0, 0.0 },
			OpticalSurface{ -17.5, 0.0, 0.0, 0.0, 0.0, 1.8, 11.2, sf11, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 85.0, 0.0, 0.0, 0.0, 0.0, 5.4, 13.5, laf2, CoatingPresetId::Uncoated, false, 0.0,
							0.0, 0.0, 0.0 },
			OpticalSurface{ -24.5, 0.0, 0.0, 0.0, 0.0, 0.6, 14.5, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 95.0, 0.0, 0.0, 0.0, 0.0, 4.0, 15.5, sk16, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ -42.0, 0.0, 0.0, 0.0, 0.0, 35.0, 15.5, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
		};
		return d;
	}

	// Classic Petzval 85 mm portrait assembly (strong positive field curvature -> swirly off-axis bokeh!).
	[[nodiscard]] static BenchLensDesign
	makePetzval85mm( float fNumber = 2.2f,
					 CoatingPresetId coating = CoatingPresetId::VintageAmber_SingleCoat ) {
		BenchLensDesign d{};
		d.name = "Petzval_85mm";
		d.nominalFNumber = fNumber;
		d.irisBladeCount = 12u;
		d.irisBladeCurvature = 0.70f;
		const uint32_t air = static_cast<uint32_t>( GlassId::Air );
		const uint32_t bk7 = static_cast<uint32_t>( GlassId::N_BK7 );
		const uint32_t sf11 = static_cast<uint32_t>( GlassId::N_SF11 );
		d.surfaces = {
			OpticalSurface{ 58.0, 0.0, 0.0, 0.0, 0.0, 6.5, 22.0, bk7, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ -52.0, 0.0, 0.0, 0.0, 0.0, 3.0, 22.0, sf11, CoatingPresetId::Uncoated, false, 0.0,
							0.0, 0.0, 0.0 },
			OpticalSurface{ -180.0, 0.0, 0.0, 0.0, 0.0, 24.0, 21.0, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 0.0, 0.0, 0.0, 0.0, 0.0, 22.0, 18.0, air, CoatingPresetId::Uncoated, true, 0.0, 0.0,
							0.0, 0.0 },
			OpticalSurface{ 68.0, 0.0, 0.0, 0.0, 0.0, 5.5, 19.5, bk7, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ -75.0, 0.0, 0.0, 0.0, 0.0, 2.0, 19.0, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ -62.0, 0.0, 0.0, 0.0, 0.0, 2.8, 18.5, sf11, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 220.0, 0.0, 0.0, 0.0, 0.0, 52.0, 18.5, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
		};
		return d;
	}

	// Front cylindrical-anamorphic attachment paired with spherical taking doublet (exact Galilean afocal
	// squeeze!).
	[[nodiscard]] static BenchLensDesign
	makeAnamorphic40mm( float squeeze = 2.0f, float fNumber = 2.4f,
						CoatingPresetId coating = CoatingPresetId::SingleLayer_MgF2 ) {
		BenchLensDesign d{};
		d.name = "Anamorphic_40mm_Cylindrical";
		d.nominalFNumber = fNumber;
		d.anamorphicSqueeze = std::clamp( squeeze, 1.1f, 2.5f );
		d.irisBladeCount = 7u;
		d.irisBladeCurvature = 0.20f;
		const uint32_t air = static_cast<uint32_t>( GlassId::Air );
		const uint32_t bk7 = static_cast<uint32_t>( GlassId::N_BK7 );
		const uint32_t sf11 = static_cast<uint32_t>( GlassId::N_SF11 );
		// Exact thick-lens Galilean cylindrical afocal attachment for arbitrary squeeze S:
		//   f1 = -40 mm, f2 = +40*S mm, gap = (f2 + f1) - t1 / n_d -> exact Sx horizontal magnification!
		const double s = double( d.anamorphicSqueeze );
		const double nBk7D = 1.516800;
		const double f1 = -40.0;
		const double f2 = 40.0 * s;
		const double r1 = f1 * ( nBk7D - 1.0 );
		const double r3 = f2 * ( nBk7D - 1.0 );
		const double t1 = 2.5;
		const double t2 = 4.0;
		const double gap = std::max( ( f2 + f1 ) - ( t1 / nBk7D ), 2.0 );
		const double flatY = 1e9; // Curves in X only; flat in Y!
		d.surfaces = {
			OpticalSurface{ r1, flatY, 0.0, 0.0, 0.0, t1, 8.5, bk7, coating, true, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 0.0, flatY, 0.0, 0.0, 0.0, gap, 18.0, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ r3, flatY, 0.0, 0.0, 0.0, t2, 24.0, bk7, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ 0.0, flatY, 0.0, 0.0, 0.0, 6.0, 24.0, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
			// Rear spherical taking achromat (40 mm nominal Y-EFL -> 40/S mm X-EFL!)
			OpticalSurface{ 25.6, 0.0, 0.0, 0.0, 0.0, 3.8, 20.0, bk7, coating, false, 0.0, 0.0, 0.0, 0.0 },
			OpticalSurface{ -23.0, 0.0, 0.0, 0.0, 0.0, 2.0, 20.0, sf11, CoatingPresetId::Uncoated, false, 0.0,
							0.0, 0.0, 0.0 },
			OpticalSurface{ -47.6, 0.0, 0.0, 0.0, 0.0, 36.0, 20.0, air, coating, false, 0.0, 0.0, 0.0, 0.0 },
		};
		return d;
	}
};

// ============================================================================
// 5. Spot-Diagram, MTF & Bokeh Export Telemetry Structures
// ============================================================================
struct MtfBandMetrics {
	float mtf10LpMm = 0.0f;
	float mtf30LpMm = 0.0f;
	float mtf50LpMm = 0.0f;
	float mtf100LpMm = 0.0f;
};

struct BokehProfileSummary {
	float opticalTransmission = 0.92f;
	float effectiveTStop = 2.0f;
	float ringIntensity = 0.15f;   // Spherical aberration bright rim ("soap bubble" vs creamy)
	float swirlStrength = 0.0f;	   // Sagittal/tangential off-axis astigmatic swirl
	float catsEyeVignette = 0.25f; // Mechanical exit-pupil clipping
	float bladeAsymmetry = 0.0f;   // Mechanical blade irregularity
	float anamorphicRatio = 1.0f;  // Vertical oval bokeh elongation
	float hazeVeil = 0.0f;		   // Internal balsam veiling scatter
	float scratchFlareIntensity = 0.0f;
	float scratchFlareAngleRad = 0.0f;
	simd_float3 coatingTintRgb{ 0.35f, 0.95f, 0.55f };
	uint8_t irisBladeCount = 9u;
	float irisBladeCurvature = 0.35f;
};

struct OpticalBenchReport {
	double effectiveFocalLengthMm = 50.0;
	double effectiveFocalLengthYMm = 50.0; // Distinct from X for cylindrical anamorphic optics!
	double backFocalLengthMm = 45.0;
	double bestFocusImageZMm = 50.0;
	double effectiveFNumber = 4.0;
	double effectiveTStop = 4.2;
	double meanCoatingTransmission = 0.92;
	double longitudinalSphericalMm = 0.0; // Marginal focus Z - paraxial focus Z
	double longitudinalChromaticMm = 0.0; // Focus Z(486.1nm F) - Focus Z(656.3nm C)
	double rmsSpotRadiusOnAxisUm = 0.0;
	double geoSpotRadiusOnAxisUm = 0.0;
	double rmsSpotRadiusSagittalUm = 0.0;
	double rmsSpotRadiusTangentialUm = 0.0;
	double offAxisPlusFieldRmsUm = 0.0;
	double offAxisMinusFieldRmsUm = 0.0;
	double comaAsymmetryUm = 0.0; // |RMS(+field) - RMS(-field)| + centroid asymmetry
	MtfBandMetrics onAxisMtf{};
	MtfBandMetrics offAxisSagittalMtf{};
	MtfBandMetrics offAxisTangentialMtf{};
	simd_float3 coatingReflectionTintRgb{ 0.4f, 0.9f, 0.5f };
	uint32_t raysTraced = 0u;
	uint32_t raysTransmitted = 0u;
	BokehProfileSummary bokehSummary{};
};

// ============================================================================
// 6. Strict Mirrored Config:
//    Engine/Config/Camera/CinemaLab/optical_bench_and_mtf_lab_config.json
// ============================================================================
struct OpticalBenchAndMtfLabConfig {
	uint32_t pupilGridResolution = 17u;
	uint32_t psfHistogramBins = 128u;
	float offAxisFieldAngleDeg = 7.5f;
	float designWavelengthNm = 550.0f;
	CoatingPresetId defaultCoatingPreset = CoatingPresetId::BroadbandAR_3Layer_QHQ;
	LensCharacterFlaws defaultFlaws{};
	bool includeDiffractionEnvelope = true;

	[[nodiscard]] static CoatingPresetId parseCoatingPreset( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "uncoated" )
			return CoatingPresetId::Uncoated;
		if ( s == "single_layer_mgf2" )
			return CoatingPresetId::SingleLayer_MgF2;
		if ( s == "broadband_ar_3layer_qhq" )
			return CoatingPresetId::BroadbandAR_3Layer_QHQ;
		if ( s == "cinema_multicoat_5layer" )
			return CoatingPresetId::CinemaMultiCoat_5Layer;
		if ( s == "vintage_amber_single_coat" )
			return CoatingPresetId::VintageAmber_SingleCoat;
		ok = false;
		return CoatingPresetId::BroadbandAR_3Layer_QHQ;
	}

	[[nodiscard]] static engine::core::ConfigResult<OpticalBenchAndMtfLabConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		OpticalBenchAndMtfLabConfig cfg{};

		r.requireObject( "analyzer", [&]( engine::core::ConfigReader& a ) {
			cfg.pupilGridResolution = a.requireUint( "pupil_grid_resolution", 5u, 65u );
			cfg.psfHistogramBins = a.requirePowerOfTwoUint( "psf_histogram_bins", 32u, 1024u );
			cfg.offAxisFieldAngleDeg = a.requireFloat( "off_axis_field_angle_deg", 0.5f, 35.0f );
			cfg.designWavelengthNm = a.requireFloat( "design_wavelength_nm", 400.0f, 700.0f );
			cfg.includeDiffractionEnvelope = a.requireBool( "include_diffraction_envelope" );
			const std::string coatStr = a.requireString( "default_coating_preset" );
			bool coatOk = false;
			cfg.defaultCoatingPreset = parseCoatingPreset( coatStr, coatOk );
			if ( !coatOk && a.ok() ) {
				a.fail( engine::core::ConfigErrorCode::RangeViolation, "default_coating_preset",
						"unknown coating preset '" + coatStr + "'" );
			}
		} );

		r.requireObject( "vintage_flaws", [&]( engine::core::ConfigReader& f ) {
			cfg.defaultFlaws.decenterXMm = f.requireFloat( "decenter_x_mm", -5.0f, 5.0f );
			cfg.defaultFlaws.decenterYMm = f.requireFloat( "decenter_y_mm", -5.0f, 5.0f );
			cfg.defaultFlaws.tiltXRad = f.requireFloat( "tilt_x_rad", -0.2f, 0.2f );
			cfg.defaultFlaws.tiltYRad = f.requireFloat( "tilt_y_rad", -0.2f, 0.2f );
			cfg.defaultFlaws.internalBalsamHaze = f.requireFloat( "internal_balsam_haze", 0.0f, 1.0f );
			cfg.defaultFlaws.microScratchFlare = f.requireFloat( "micro_scratch_flare", 0.0f, 1.0f );
			cfg.defaultFlaws.microScratchAngleRad =
				f.requireFloat( "micro_scratch_angle_rad", -3.1415927f, 3.1415927f );
			cfg.defaultFlaws.apertureBladeAsymmetry = f.requireFloat( "aperture_blade_asymmetry", 0.0f, 1.0f );
			cfg.defaultFlaws.apertureAsymmetryAngleRad =
				f.requireFloat( "aperture_asymmetry_angle_rad", -3.1415927f, 3.1415927f );
			cfg.defaultFlaws.decenteredSurfaceIndex = f.requireUint( "decentered_surface_index", 0u, 64u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OpticalBenchAndMtfLabConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OpticalBenchAndMtfLabConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OpticalBenchAndMtfLabConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OpticalBenchAndMtfLabConfig>( "Camera/CinemaLab/OpticalBenchAndMtfLab" );
	}
};

// ============================================================================
// 7. Sequential 3D Skew-Ray Tracer, Spot-Diagram & MTF Analyzer
// ============================================================================
class OpticalBenchAnalyzer {
public:
	struct Vec3d {
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;

		[[nodiscard]] Vec3d operator+( const Vec3d& o ) const noexcept {
			return Vec3d{ x + o.x, y + o.y, z + o.z };
		}
		[[nodiscard]] Vec3d operator-( const Vec3d& o ) const noexcept {
			return Vec3d{ x - o.x, y - o.y, z - o.z };
		}
		[[nodiscard]] Vec3d operator*( double s ) const noexcept { return Vec3d{ x * s, y * s, z * s }; }
	};

	struct Ray3d {
		Vec3d origin{};
		Vec3d dir{ 0.0, 0.0, 1.0 };
		double transmission = 1.0;
		bool valid = true;
	};

	struct SpotSample {
		double xMm = 0.0;
		double yMm = 0.0;
		double weight = 1.0;
	};

	explicit OpticalBenchAnalyzer( const OpticalBenchAndMtfLabConfig& cfg = {} ) noexcept : config_( cfg ) {}

	[[nodiscard]] const OpticalBenchAndMtfLabConfig& config() const noexcept { return config_; }
	void setConfig( const OpticalBenchAndMtfLabConfig& cfg ) noexcept { config_ = cfg; }

	// Traces one 3D skew ray through all surfaces of `design`, applying Snell refraction,
	// cylindrical/aspheric sag, per-surface decenter+tilt, and Abeles thin-film transmittance!
	[[nodiscard]] Ray3d traceSkewRay( const BenchLensDesign& design, const OpticalGlassCatalog& catalog,
									  Vec3d startOriginMm, Vec3d startDir, double wavelengthNm,
									  double& outLastVertexZMm ) const noexcept {
		Ray3d ray{};
		ray.origin = startOriginMm;
		ray.dir = normalize3( startDir );
		ray.transmission = 1.0;
		ray.valid = true;

		double zVertex = 0.0;
		double nCurrent = 1.0; // Incident medium: Air

		// Precompute coating presets lazily via small stack lookup (zero heap alloc during trace!)
		for ( size_t sIdx = 0u; sIdx < design.surfaces.size(); ++sIdx ) {
			const OpticalSurface& surf = design.surfaces[sIdx];
			double decX = surf.decenterXMm;
			double decY = surf.decenterYMm;
			double tiltX = surf.tiltXRad;
			double tiltY = surf.tiltYRad;
			if ( sIdx == static_cast<size_t>( design.flaws.decenteredSurfaceIndex ) ) {
				decX += double( design.flaws.decenterXMm );
				decY += double( design.flaws.decenterYMm );
				tiltX += double( design.flaws.tiltXRad );
				tiltY += double( design.flaws.tiltYRad );
			}

			// Transform ray into surface-local coordinates (centered at vertex + decenter, rotated by tilt)
			const Vec3d vertexWorld{ decX, decY, zVertex };
			const Vec3d relO = ray.origin - vertexWorld;
			const Vec3d locO = rotateInverseXY( relO, tiltX, tiltY );
			const Vec3d locD = normalize3( rotateInverseXY( ray.dir, tiltX, tiltY ) );

			double tHit = 0.0;
			if ( !intersectSurfaceLocal( surf, locO, locD, tHit ) ) {
				ray.valid = false;
				outLastVertexZMm = zVertex;
				return ray;
			}
			const Vec3d hitLoc = locO + locD * tHit;

			// Mechanical clear-aperture clipping (including subtle vintage aperture blade asymmetry at stop)
			double rLimit = surf.semiDiameterMm;
			if ( surf.isStop && design.flaws.apertureBladeAsymmetry > 1e-5f ) {
				const double phi = std::atan2( hitLoc.y, hitLoc.x );
				const double asym =
					1.0 - 0.18 * double( design.flaws.apertureBladeAsymmetry ) *
							  std::cos( phi - double( design.flaws.apertureAsymmetryAngleRad ) );
				rLimit *= std::max( asym, 0.5 );
			}
			if ( hitLoc.x * hitLoc.x + hitLoc.y * hitLoc.y > rLimit * rLimit ) {
				ray.valid = false;
				outLastVertexZMm = zVertex;
				return ray;
			}

			const Vec3d normalLoc = surfaceNormalLocal( surf, hitLoc.x, hitLoc.y );
			const double nNext = catalog.refractiveIndex( surf.glassAfter, wavelengthNm );

			// Evaluate Abeles thin-film transmittance along the true 3D ray incidence angle!
			if ( std::abs( nNext - nCurrent ) > 1e-6 ) {
				double cosI = dot3( locD, normalLoc );
				Vec3d nEff = normalLoc;
				if ( cosI < 0.0 ) {
					cosI = -cosI;
					nEff = normalLoc * -1.0;
				}
				const double thetaI = std::acos( std::clamp( cosI, 0.0, 1.0 ) );
				const double surfTrans =
					evalPresetCoatingTransmittance( surf.coatingPreset, nCurrent, nNext, wavelengthNm, thetaI );
				ray.transmission *= surfTrans;

				// Exact 3D vector Snell refraction
				const double eta = nCurrent / std::max( nNext, 1.0 );
				const double sin2T = eta * eta * std::max( 1.0 - cosI * cosI, 0.0 );
				if ( sin2T >= 1.0 ) {
					ray.valid = false; // Total internal reflection
					outLastVertexZMm = zVertex;
					return ray;
				}
				const double cosT = std::sqrt( 1.0 - sin2T );
				const Vec3d refractedLoc = normalize3( locD * eta + nEff * ( cosT - eta * cosI ) );

				ray.origin = vertexWorld + rotateForwardXY( hitLoc, tiltX, tiltY );
				ray.dir = normalize3( rotateForwardXY( refractedLoc, tiltX, tiltY ) );
			} else {
				ray.origin = vertexWorld + rotateForwardXY( hitLoc, tiltX, tiltY );
			}

			// Bulk internal glass absorption (Beer-Lambert from 10mm datasheet transmission)
			if ( surf.glassAfter != static_cast<uint32_t>( GlassId::Air ) && surf.thicknessMm > 0.0 ) {
				const double t10 =
					std::clamp( catalog.get( surf.glassAfter ).internalTransmittance10mm, 0.5, 1.0 );
				ray.transmission *= std::pow( t10, surf.thicknessMm / 10.0 );
			}

			nCurrent = nNext;
			outLastVertexZMm = zVertex;
			if ( sIdx + 1u < design.surfaces.size() ) {
				zVertex += surf.thicknessMm;
			}
		}

		// Balsam haze veiling transmission modulation
		if ( design.flaws.internalBalsamHaze > 1e-5f ) {
			ray.transmission *=
				( 1.0 - 0.12 * double( std::clamp( design.flaws.internalBalsamHaze, 0.0f, 1.0f ) ) );
		}
		return ray;
	}

	// Full optical bench analysis: EFL, BFL, LSA, LoCA, Spot Diagram, Coma Asymmetry & MTF (10/30/50/100
	// lp/mm)!
	[[nodiscard]] OpticalBenchReport
	analyze( const BenchLensDesign& design,
			 const OpticalGlassCatalog& catalog = OpticalGlassCatalog::defaultCatalog() ) const {
		OpticalBenchReport rep{};
		if ( design.surfaces.empty() ) {
			return rep;
		}

		const double entranceRadiusMm = estimateEntrancePupilRadiusMm( design );
		double lastVertexZ = 0.0;

		// 1. Paraxial focus & Effective Focal Length (X and Y separately to detect anamorphic squeeze!)
		const double hParax = std::max( entranceRadiusMm * 0.04, 0.15 );
		const Ray3d rParaxX = traceSkewRay( design, catalog, Vec3d{ hParax, 0.0, -10.0 },
											Vec3d{ 0.0, 0.0, 1.0 }, kFraunhoferD_Nm, lastVertexZ );
		const Ray3d rParaxY = traceSkewRay( design, catalog, Vec3d{ 0.0, hParax, -10.0 },
											Vec3d{ 0.0, 0.0, 1.0 }, kFraunhoferD_Nm, lastVertexZ );

		double zParaxD = lastVertexZ + 50.0;
		if ( rParaxX.valid && std::abs( rParaxX.dir.x ) > 1e-9 ) {
			zParaxD = rParaxX.origin.z - rParaxX.origin.x * ( rParaxX.dir.z / rParaxX.dir.x );
			rep.effectiveFocalLengthMm = std::abs( hParax / ( rParaxX.dir.x / rParaxX.dir.z ) );
		}
		if ( rParaxY.valid && std::abs( rParaxY.dir.y ) > 1e-9 ) {
			rep.effectiveFocalLengthYMm = std::abs( hParax / ( rParaxY.dir.y / rParaxY.dir.z ) );
		} else {
			rep.effectiveFocalLengthYMm = rep.effectiveFocalLengthMm;
		}
		rep.backFocalLengthMm = zParaxD - lastVertexZ;

		// 2. Longitudinal Spherical Aberration (LSA = z_marginal - z_paraxial)
		const double hMarg = entranceRadiusMm * 0.85;
		const Ray3d rMargD = traceSkewRay( design, catalog, Vec3d{ hMarg, 0.0, -10.0 }, Vec3d{ 0.0, 0.0, 1.0 },
										   kFraunhoferD_Nm, lastVertexZ );
		double zMargD = zParaxD;
		if ( rMargD.valid && std::abs( rMargD.dir.x ) > 1e-9 ) {
			zMargD = rMargD.origin.z - rMargD.origin.x * ( rMargD.dir.z / rMargD.dir.x );
		}
		rep.longitudinalSphericalMm = zMargD - zParaxD;

		// 3. Longitudinal Chromatic Aberration (LoCA = focus_Z(F 486.1nm) - focus_Z(C 656.3nm))
		const Ray3d rParaxF = traceSkewRay( design, catalog, Vec3d{ hParax, 0.0, -10.0 },
											Vec3d{ 0.0, 0.0, 1.0 }, kFraunhoferF_Nm, lastVertexZ );
		const Ray3d rParaxC = traceSkewRay( design, catalog, Vec3d{ hParax, 0.0, -10.0 },
											Vec3d{ 0.0, 0.0, 1.0 }, kFraunhoferC_Nm, lastVertexZ );
		double zFocusF = zParaxD;
		double zFocusC = zParaxD;
		if ( rParaxF.valid && std::abs( rParaxF.dir.x ) > 1e-9 ) {
			zFocusF = rParaxF.origin.z - rParaxF.origin.x * ( rParaxF.dir.z / rParaxF.dir.x );
		}
		if ( rParaxC.valid && std::abs( rParaxC.dir.x ) > 1e-9 ) {
			zFocusC = rParaxC.origin.z - rParaxC.origin.x * ( rParaxC.dir.z / rParaxC.dir.x );
		}
		rep.longitudinalChromaticMm = zFocusF - zFocusC;

		// 4. Polychromatic pupil ray bundle on-axis to locate exact minimum-RMS image plane
		static constexpr std::array<double, 3> kWavesNm{ kFraunhoferF_Nm, kFraunhoferD_Nm, kFraunhoferC_Nm };
		static constexpr std::array<double, 3> kWaveWeights{ 0.25, 0.50, 0.25 };

		const uint32_t gridN = std::clamp( config_.pupilGridResolution, 5u, 65u );
		std::vector<Ray3d> onAxisRays;
		std::vector<double> onAxisWeights;
		onAxisRays.reserve( size_t( gridN ) * size_t( gridN ) * 3u );
		onAxisWeights.reserve( size_t( gridN ) * size_t( gridN ) * 3u );

		double transSum = 0.0;
		uint32_t transCount = 0u;

		for ( uint32_t wIdx = 0u; wIdx < 3u; ++wIdx ) {
			for ( uint32_t iy = 0u; iy < gridN; ++iy ) {
				const double py = ( ( double( iy ) + 0.5 ) / double( gridN ) * 2.0 - 1.0 ) * entranceRadiusMm;
				for ( uint32_t ix = 0u; ix < gridN; ++ix ) {
					const double px =
						( ( double( ix ) + 0.5 ) / double( gridN ) * 2.0 - 1.0 ) * entranceRadiusMm;
					if ( px * px + py * py > entranceRadiusMm * entranceRadiusMm ) {
						continue;
					}
					++rep.raysTraced;
					const Ray3d r = traceSkewRay( design, catalog, Vec3d{ px, py, -10.0 },
												  Vec3d{ 0.0, 0.0, 1.0 }, kWavesNm[wIdx], lastVertexZ );
					if ( r.valid && std::abs( r.dir.z ) > 1e-6 ) {
						++rep.raysTransmitted;
						onAxisRays.push_back( r );
						onAxisWeights.push_back( kWaveWeights[wIdx] * r.transmission );
						transSum += r.transmission;
						++transCount;
					}
				}
			}
		}

		// Closed-form optimal image plane z* minimizing weighted sum of squared ray distances!
		double bestZ = zParaxD;
		if ( !onAxisRays.empty() ) {
			// Compute mean ray slope & intercept, then solve d/dz sum w_i [(x_i(z)-xbar(z))^2 +
			// (y_i(z)-ybar(z))^2] = 0
			double wSum = 0.0;
			double mxBar = 0.0, myBar = 0.0, bxBar = 0.0, byBar = 0.0;
			for ( size_t i = 0u; i < onAxisRays.size(); ++i ) {
				const auto& r = onAxisRays[i];
				const double w = onAxisWeights[i];
				const double mx = r.dir.x / r.dir.z;
				const double my = r.dir.y / r.dir.z;
				const double bx = r.origin.x - mx * r.origin.z;
				const double by = r.origin.y - my * r.origin.z;
				wSum += w;
				mxBar += w * mx;
				myBar += w * my;
				bxBar += w * bx;
				byBar += w * by;
			}
			if ( wSum > 1e-12 ) {
				mxBar /= wSum;
				myBar /= wSum;
				bxBar /= wSum;
				byBar /= wSum;
				double num = 0.0;
				double den = 0.0;
				for ( size_t i = 0u; i < onAxisRays.size(); ++i ) {
					const auto& r = onAxisRays[i];
					const double w = onAxisWeights[i];
					const double dmx = ( r.dir.x / r.dir.z ) - mxBar;
					const double dmy = ( r.dir.y / r.dir.z ) - myBar;
					const double dbx = ( r.origin.x - ( r.dir.x / r.dir.z ) * r.origin.z ) - bxBar;
					const double dby = ( r.origin.y - ( r.dir.y / r.dir.z ) * r.origin.z ) - byBar;
					num -= w * ( dmx * dbx + dmy * dby );
					den += w * ( dmx * dmx + dmy * dmy );
				}
				if ( den > 1e-12 ) {
					const double candidateZ = num / den;
					if ( std::isfinite( candidateZ ) && candidateZ > lastVertexZ + 1.0 &&
						 std::abs( candidateZ - zParaxD ) <
							 std::max( rep.effectiveFocalLengthMm * 0.35, 10.0 ) ) {
						bestZ = candidateZ;
					}
				}
			}
		}
		rep.bestFocusImageZMm = bestZ;
		rep.meanCoatingTransmission =
			( transCount > 0u ) ? std::clamp( transSum / double( transCount ), 0.1, 1.0 ) : 0.92;
		rep.effectiveFNumber =
			std::max( rep.effectiveFocalLengthMm / std::max( 2.0 * entranceRadiusMm, 0.5 ), 0.7 );
		rep.effectiveTStop = rep.effectiveFNumber / std::sqrt( std::max( rep.meanCoatingTransmission, 0.1 ) );

		// 5. Evaluate on-axis spot diagram & MTF at bestFocusImageZMm
		std::vector<SpotSample> onAxisSpots = projectRaysToPlane( onAxisRays, onAxisWeights, bestZ );
		double onAxisRmsX = 0.0, onAxisRmsY = 0.0, onAxisMaxR = 0.0;
		computeSpotStats( onAxisSpots, onAxisRmsX, onAxisRmsY, rep.rmsSpotRadiusOnAxisUm, onAxisMaxR );
		rep.geoSpotRadiusOnAxisUm = onAxisMaxR;
		rep.onAxisMtf = computeMtfFromSpot( onAxisSpots, true, rep.effectiveFNumber );

		// 6. Off-axis +field and -field bundles (along +X and -X field angles to expose decenter coma!)
		const double fieldRad = double( config_.offAxisFieldAngleDeg ) * kBenchDegToRad;
		auto traceFieldSpots = [&]( double angleXRad ) -> std::vector<SpotSample> {
			std::vector<Ray3d> fRays;
			std::vector<double> fWeights;
			fRays.reserve( size_t( gridN ) * size_t( gridN ) * 3u );
			fWeights.reserve( size_t( gridN ) * size_t( gridN ) * 3u );
			const Vec3d dir = normalize3( Vec3d{ std::sin( angleXRad ), 0.0, std::cos( angleXRad ) } );
			const double zStart = -10.0;
			const double shiftX = ( dir.x / dir.z ) * ( -zStart );
			for ( uint32_t wIdx = 0u; wIdx < 3u; ++wIdx ) {
				for ( uint32_t iy = 0u; iy < gridN; ++iy ) {
					const double py =
						( ( double( iy ) + 0.5 ) / double( gridN ) * 2.0 - 1.0 ) * entranceRadiusMm;
					for ( uint32_t ix = 0u; ix < gridN; ++ix ) {
						const double px =
							( ( double( ix ) + 0.5 ) / double( gridN ) * 2.0 - 1.0 ) * entranceRadiusMm;
						if ( px * px + py * py > entranceRadiusMm * entranceRadiusMm ) {
							continue;
						}
						const Ray3d r = traceSkewRay( design, catalog, Vec3d{ px - shiftX, py, zStart }, dir,
													  kWavesNm[wIdx], lastVertexZ );
						if ( r.valid && std::abs( r.dir.z ) > 1e-6 ) {
							fRays.push_back( r );
							fWeights.push_back( kWaveWeights[wIdx] * r.transmission );
						}
					}
				}
			}
			return projectRaysToPlane( fRays, fWeights, bestZ );
		};

		const std::vector<SpotSample> plusSpots = traceFieldSpots( +fieldRad );
		const std::vector<SpotSample> minusSpots = traceFieldSpots( -fieldRad );

		double rmsTanPlus = 0.0, rmsSagPlus = 0.0, rmsTotPlus = 0.0, maxPlus = 0.0;
		double rmsTanMinus = 0.0, rmsSagMinus = 0.0, rmsTotMinus = 0.0, maxMinus = 0.0;
		computeSpotStats( plusSpots, rmsTanPlus, rmsSagPlus, rmsTotPlus, maxPlus );
		computeSpotStats( minusSpots, rmsTanMinus, rmsSagMinus, rmsTotMinus, maxMinus );

		rep.rmsSpotRadiusTangentialUm = rmsTanPlus;
		rep.rmsSpotRadiusSagittalUm = rmsSagPlus;
		rep.offAxisPlusFieldRmsUm = rmsTotPlus;
		rep.offAxisMinusFieldRmsUm = rmsTotMinus;

		// Measure true asymmetric coma from decentering: difference between +field and -field RMS + skewness!
		const double centroidPlusX = computeCentroidX( plusSpots );
		const double centroidMinusX = computeCentroidX( minusSpots );
		const double centroidAsymUm = std::abs( centroidPlusX + centroidMinusX ) * 1000.0;
		rep.comaAsymmetryUm = std::abs( rmsTotPlus - rmsTotMinus ) + 0.5 * centroidAsymUm;

		rep.offAxisTangentialMtf = computeMtfFromSpot( plusSpots, true, rep.effectiveFNumber );
		rep.offAxisSagittalMtf = computeMtfFromSpot( plusSpots, false, rep.effectiveFNumber );

		// 7. Front-element coating reflection tint RGB & BokehProfileSummary export
		const OpticalSurface& front = design.surfaces.front();
		const CoatingStack frontCoat =
			CoatingStack::preset( front.coatingPreset, double( config_.designWavelengthNm ) );
		rep.coatingReflectionTintRgb =
			frontCoat.spectralReflectionTintRgb( catalog.get( front.glassAfter ), 0.0 );

		rep.bokehSummary.opticalTransmission = static_cast<float>( rep.meanCoatingTransmission );
		rep.bokehSummary.effectiveTStop = static_cast<float>( rep.effectiveTStop );
		rep.bokehSummary.ringIntensity =
			static_cast<float>( std::clamp( std::abs( rep.longitudinalSphericalMm ) * 0.45, 0.05, 1.0 ) );
		const double astRatio = std::abs( rep.rmsSpotRadiusTangentialUm - rep.rmsSpotRadiusSagittalUm ) /
								std::max( rep.rmsSpotRadiusTangentialUm + rep.rmsSpotRadiusSagittalUm, 1.0 );
		rep.bokehSummary.swirlStrength = static_cast<float>( std::clamp( astRatio * 1.5, 0.0, 1.0 ) );
		rep.bokehSummary.catsEyeVignette = static_cast<float>(
			std::clamp( 0.20 + 0.35 * ( 2.0 / std::max( rep.effectiveFNumber, 1.0 ) ), 0.0, 1.0 ) );
		rep.bokehSummary.bladeAsymmetry = std::clamp( design.flaws.apertureBladeAsymmetry, 0.0f, 1.0f );
		const double measuredSqueeze =
			( rep.effectiveFocalLengthMm > 1.0 && rep.effectiveFocalLengthYMm > 1.0 )
				? std::max( rep.effectiveFocalLengthYMm / rep.effectiveFocalLengthMm, 1.0 )
				: double( design.anamorphicSqueeze );
		rep.bokehSummary.anamorphicRatio =
			static_cast<float>( std::max( double( design.anamorphicSqueeze ), measuredSqueeze ) );
		rep.bokehSummary.hazeVeil = std::clamp( design.flaws.internalBalsamHaze, 0.0f, 1.0f );
		rep.bokehSummary.scratchFlareIntensity = std::clamp( design.flaws.microScratchFlare, 0.0f, 1.0f );
		rep.bokehSummary.scratchFlareAngleRad = design.flaws.microScratchAngleRad;
		rep.bokehSummary.coatingTintRgb = rep.coatingReflectionTintRgb;
		rep.bokehSummary.irisBladeCount = design.irisBladeCount;
		rep.bokehSummary.irisBladeCurvature = design.irisBladeCurvature;
		return rep;
	}

	// Exports a bench-analyzed optical prescription directly into OrraMetal's zero-alloc PhysicalLensState!
	[[nodiscard]] static PhysicalLensState exportPhysicalLensState(
		const OpticalBenchReport& rep, const BenchLensDesign& design,
		const OpticalGlassCatalog& catalog = OpticalGlassCatalog::defaultCatalog() ) noexcept {
		PhysicalLensState lens{};
		lens.sensor = design.sensor;
		const float efl = static_cast<float>(
			std::clamp( rep.effectiveFocalLengthMm, double( kLensMinFocalMm ), double( kLensMaxFocalMm ) ) );
		lens.focalLengthMm = efl;
		lens.minFocalMm = efl;
		lens.maxFocalMm = efl;
		lens.targetFocalMm = efl;
		lens.apertureFStop = static_cast<float>( std::clamp( rep.effectiveFNumber, 0.7, 64.0 ) );
		lens.opticalTransmission = static_cast<float>( std::clamp( rep.meanCoatingTransmission, 0.2, 1.0 ) );
		lens.irisBladeCount = design.irisBladeCount;
		lens.irisBladeCurvature = std::clamp( design.irisBladeCurvature, 0.0f, 1.0f );
		lens.anamorphicSqueeze = std::clamp( rep.bokehSummary.anamorphicRatio, 1.0f, 3.0f );
		lens.mechanicalVignetteStrength = std::clamp( rep.bokehSummary.catsEyeVignette, 0.0f, 1.5f );

		// Derive effective Abbe number & CA strengths directly from measured LoCA & dominant crown glass
		double sumVd = 0.0;
		uint32_t glassCount = 0u;
		for ( const auto& s : design.surfaces ) {
			if ( s.glassAfter != static_cast<uint32_t>( GlassId::Air ) ) {
				sumVd += catalog.abbeNumberVd( s.glassAfter );
				++glassCount;
			}
		}
		lens.abbeNumberVd = ( glassCount > 0u )
								? static_cast<float>( std::clamp( sumVd / double( glassCount ), 20.0, 100.0 ) )
								: 64.17f;
		const float locaFrac = static_cast<float>( std::abs( rep.longitudinalChromaticMm ) /
												   std::max( rep.effectiveFocalLengthMm, 1.0 ) );
		lens.longitudinalCaStrength = std::clamp( locaFrac * 25.0f, 0.02f, 2.5f );
		lens.lateralCaStrength = std::clamp( locaFrac * 18.0f + 0.05f, 0.02f, 2.5f );
		return lens;
	}

private:
	static double dot3( Vec3d a, Vec3d b ) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }

	static Vec3d normalize3( Vec3d v ) noexcept {
		const double len = std::sqrt( v.x * v.x + v.y * v.y + v.z * v.z );
		return ( len > 1e-15 ) ? ( v * ( 1.0 / len ) ) : Vec3d{ 0.0, 0.0, 1.0 };
	}

	static Vec3d rotateForwardXY( Vec3d v, double rx, double ry ) noexcept {
		if ( std::abs( rx ) < 1e-12 && std::abs( ry ) < 1e-12 ) {
			return v;
		}
		const double cx = std::cos( rx ), sx = std::sin( rx );
		const double y1 = v.y * cx - v.z * sx;
		const double z1 = v.y * sx + v.z * cx;
		const double cy = std::cos( ry ), sy = std::sin( ry );
		return Vec3d{ v.x * cy + z1 * sy, y1, -v.x * sy + z1 * cy };
	}

	static Vec3d rotateInverseXY( Vec3d v, double rx, double ry ) noexcept {
		if ( std::abs( rx ) < 1e-12 && std::abs( ry ) < 1e-12 ) {
			return v;
		}
		const double cy = std::cos( -ry ), sy = std::sin( -ry );
		const double x1 = v.x * cy + v.z * sy;
		const double z1 = -v.x * sy + v.z * cy;
		const double cx = std::cos( -rx ), sx = std::sin( -rx );
		return Vec3d{ x1, v.y * cx - z1 * sx, v.y * sx + z1 * cx };
	}

	// Exact sag z(x, y) supporting flat planes, spheres, conics, even aspheres, and cylindrical toroids!
	static double surfaceSag( const OpticalSurface& s, double x, double y ) noexcept {
		if ( std::abs( s.cylindricalRadiusYMm ) > 1e-9 ) {
			const double cx = ( std::abs( s.radiusMm ) > 1e-9 ) ? ( 1.0 / s.radiusMm ) : 0.0;
			const double cy =
				( std::abs( s.cylindricalRadiusYMm ) < 1e8 ) ? ( 1.0 / s.cylindricalRadiusYMm ) : 0.0;
			const double discX = std::max( 1.0 - cx * cx * x * x, 1e-9 );
			const double discY = std::max( 1.0 - cy * cy * y * y, 1e-9 );
			const double sx = ( cx * x * x ) / ( 1.0 + std::sqrt( discX ) );
			const double sy = ( cy * y * y ) / ( 1.0 + std::sqrt( discY ) );
			return sx + sy;
		}
		const double c = ( std::abs( s.radiusMm ) > 1e-9 ) ? ( 1.0 / s.radiusMm ) : 0.0;
		const double r2 = x * x + y * y;
		const double disc = 1.0 - ( 1.0 + s.conicK ) * c * c * r2;
		if ( disc <= 0.0 ) {
			return std::numeric_limits<double>::quiet_NaN();
		}
		const double conicSag = ( c * r2 ) / ( 1.0 + std::sqrt( disc ) );
		return conicSag + s.asphericA4 * r2 * r2 + s.asphericA6 * r2 * r2 * r2;
	}

	static Vec3d surfaceNormalLocal( const OpticalSurface& s, double x, double y ) noexcept {
		double dzdx = 0.0;
		double dzdy = 0.0;
		if ( std::abs( s.cylindricalRadiusYMm ) > 1e-9 ) {
			const double cx = ( std::abs( s.radiusMm ) > 1e-9 ) ? ( 1.0 / s.radiusMm ) : 0.0;
			const double cy =
				( std::abs( s.cylindricalRadiusYMm ) < 1e8 ) ? ( 1.0 / s.cylindricalRadiusYMm ) : 0.0;
			dzdx = ( cx * x ) / std::sqrt( std::max( 1.0 - cx * cx * x * x, 1e-9 ) );
			dzdy = ( cy * y ) / std::sqrt( std::max( 1.0 - cy * cy * y * y, 1e-9 ) );
		} else {
			const double c = ( std::abs( s.radiusMm ) > 1e-9 ) ? ( 1.0 / s.radiusMm ) : 0.0;
			const double r2 = x * x + y * y;
			const double root = std::sqrt( std::max( 1.0 - ( 1.0 + s.conicK ) * c * c * r2, 1e-9 ) );
			const double dConicDr2 = c / root;
			const double dSagDr2 = dConicDr2 + 4.0 * s.asphericA4 * r2 + 6.0 * s.asphericA6 * r2 * r2;
			dzdx = dSagDr2 * x;
			dzdy = dSagDr2 * y;
		}
		return normalize3( Vec3d{ -dzdx, -dzdy, 1.0 } );
	}

	static bool intersectSurfaceLocal( const OpticalSurface& s, Vec3d o, Vec3d d, double& outT ) noexcept {
		if ( std::abs( d.z ) < 1e-12 ) {
			return false;
		}
		// Initial intercept at tangent plane z = 0
		double t = -o.z / d.z;
		if ( std::abs( s.radiusMm ) < 1e-9 && std::abs( s.cylindricalRadiusYMm ) < 1e-9 &&
			 std::abs( s.asphericA4 ) < 1e-15 && std::abs( s.asphericA6 ) < 1e-15 ) {
			outT = t;
			return std::isfinite( t );
		}

		// Newton-Raphson convergence on f(t) = o.z + t*d.z - sag(o.x + t*d.x, o.y + t*d.y) = 0
		for ( uint32_t it = 0u; it < 16u; ++it ) {
			const double x = o.x + t * d.x;
			const double y = o.y + t * d.y;
			const double z = o.z + t * d.z;
			const double sag = surfaceSag( s, x, y );
			if ( !std::isfinite( sag ) ) {
				return false;
			}
			const double f = z - sag;
			if ( std::abs( f ) < 1e-11 ) {
				outT = t;
				return true;
			}
			const Vec3d n = surfaceNormalLocal( s, x, y );
			// df/dt = d.z - (dz/dx * d.x + dz/dy * d.y) = dot(n, d) / n.z
			const double dfdt = dot3( n, d ) / std::max( n.z, 1e-9 );
			if ( std::abs( dfdt ) < 1e-12 ) {
				return false;
			}
			t -= f / dfdt;
		}
		outT = t;
		return std::isfinite( t );
	}

	static double estimateEntrancePupilRadiusMm( const BenchLensDesign& design ) noexcept {
		double minSemi = 1e9;
		for ( const auto& s : design.surfaces ) {
			if ( s.isStop ) {
				minSemi = std::min( minSemi, s.semiDiameterMm );
			}
		}
		if ( minSemi > 1e8 ) {
			minSemi = design.surfaces.front().semiDiameterMm;
		}
		const double nominalHalf = ( 50.0 / std::max( double( design.nominalFNumber ), 1.0 ) ) * 0.5;
		return std::clamp( std::min( minSemi * 0.92, nominalHalf * 1.35 ), 1.0, minSemi * 0.95 );
	}

	static double evalPresetCoatingTransmittance( CoatingPresetId preset, double nInc, double nSub,
												  double wavelengthNm, double thetaRad ) noexcept {
		if ( preset == CoatingPresetId::Uncoated ) {
			return CoatingStack::evaluateSpan( {}, nInc, nSub, wavelengthNm, thetaRad )
				.transmittanceUnpolarized;
		}
		// Cache built-in stacks statically (zero alloc per ray!)
		static const std::array<CoatingStack, 5> kPresets{
			CoatingStack::preset( CoatingPresetId::Uncoated ),
			CoatingStack::preset( CoatingPresetId::SingleLayer_MgF2 ),
			CoatingStack::preset( CoatingPresetId::BroadbandAR_3Layer_QHQ ),
			CoatingStack::preset( CoatingPresetId::CinemaMultiCoat_5Layer ),
			CoatingStack::preset( CoatingPresetId::VintageAmber_SingleCoat ),
		};
		const size_t idx = std::min<size_t>( static_cast<size_t>( preset ), kPresets.size() - 1u );
		// Thin films are deposited on air-facing side; if exiting glass->air reverse layer order cleanly.
		if ( nInc <= nSub ) {
			return kPresets[idx].evaluate( nInc, nSub, wavelengthNm, thetaRad ).transmittanceUnpolarized;
		}
		std::array<CoatingLayer, 8> rev{};
		const auto sp = kPresets[idx].layers();
		const size_t n = std::min<size_t>( sp.size(), rev.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			rev[i] = sp[n - 1u - i];
		}
		return CoatingStack::evaluateSpan( std::span<const CoatingLayer>( rev.data(), n ), nInc, nSub,
										   wavelengthNm, thetaRad )
			.transmittanceUnpolarized;
	}

	static std::vector<SpotSample> projectRaysToPlane( const std::vector<Ray3d>& rays,
													   const std::vector<double>& weights, double zPlaneMm ) {
		std::vector<SpotSample> spots;
		spots.reserve( rays.size() );
		for ( size_t i = 0u; i < rays.size(); ++i ) {
			const auto& r = rays[i];
			const double t = ( zPlaneMm - r.origin.z ) / r.dir.z;
			spots.push_back( SpotSample{ r.origin.x + t * r.dir.x, r.origin.y + t * r.dir.y, weights[i] } );
		}
		return spots;
	}

	static double computeCentroidX( const std::vector<SpotSample>& spots ) noexcept {
		double wx = 0.0, wSum = 0.0;
		for ( const auto& s : spots ) {
			wx += s.weight * s.xMm;
			wSum += s.weight;
		}
		return ( wSum > 1e-12 ) ? ( wx / wSum ) : 0.0;
	}

	static void computeSpotStats( const std::vector<SpotSample>& spots, double& outRmsXUm, double& outRmsYUm,
								  double& outRmsTotalUm, double& outMaxRadiusUm ) noexcept {
		if ( spots.empty() ) {
			outRmsXUm = outRmsYUm = outRmsTotalUm = outMaxRadiusUm = 0.0;
			return;
		}
		double cx = 0.0, cy = 0.0, wSum = 0.0;
		for ( const auto& s : spots ) {
			cx += s.weight * s.xMm;
			cy += s.weight * s.yMm;
			wSum += s.weight;
		}
		cx /= std::max( wSum, 1e-12 );
		cy /= std::max( wSum, 1e-12 );

		double varX = 0.0, varY = 0.0, maxR2 = 0.0;
		for ( const auto& s : spots ) {
			const double dx = s.xMm - cx;
			const double dy = s.yMm - cy;
			const double r2 = dx * dx + dy * dy;
			varX += s.weight * dx * dx;
			varY += s.weight * dy * dy;
			maxR2 = std::max( maxR2, r2 );
		}
		const double invW = 1.0 / std::max( wSum, 1e-12 );
		outRmsXUm = std::sqrt( varX * invW ) * 1000.0;
		outRmsYUm = std::sqrt( varY * invW ) * 1000.0;
		outRmsTotalUm = std::sqrt( ( varX + varY ) * invW ) * 1000.0;
		outMaxRadiusUm = std::sqrt( maxR2 ) * 1000.0;
	}

	// Exact diffraction-limited circular aperture MTF: (2/pi) * (acos(u) - u*sqrt(1-u^2)), u = nu / nu_c
	[[nodiscard]] double diffractionMtf( double freqLpMm, double fNumber ) const noexcept {
		if ( !config_.includeDiffractionEnvelope ) {
			return 1.0;
		}
		const double lamMm = double( config_.designWavelengthNm ) * 1e-6;
		const double cutoffLpMm = 1.0 / std::max( lamMm * std::max( fNumber, 0.5 ), 1e-6 );
		const double u = freqLpMm / cutoffLpMm;
		if ( u <= 0.0 ) {
			return 1.0;
		}
		if ( u >= 1.0 ) {
			return 0.0;
		}
		return ( 2.0 / kBenchPi ) * ( std::acos( u ) - u * std::sqrt( std::max( 1.0 - u * u, 0.0 ) ) );
	}

	// Computes 1D Line-Spread Function (binned PSF) -> exact DFT MTF convolved with diffraction envelope
	// at 10, 30, 50, and 100 lp/mm!
	[[nodiscard]] MtfBandMetrics computeMtfFromSpot( const std::vector<SpotSample>& spots, bool alongX,
													 double fNumber ) const noexcept {
		MtfBandMetrics out{};
		if ( spots.empty() ) {
			return out;
		}
		double mean = 0.0, wSum = 0.0;
		for ( const auto& s : spots ) {
			mean += s.weight * ( alongX ? s.xMm : s.yMm );
			wSum += s.weight;
		}
		if ( wSum <= 1e-12 ) {
			return out;
		}
		mean /= wSum;

		double maxAbsMm = 1e-4;
		for ( const auto& s : spots ) {
			maxAbsMm = std::max( maxAbsMm, std::abs( ( alongX ? s.xMm : s.yMm ) - mean ) );
		}
		// Bin 1D Line-Spread Function onto a fine PSF histogram with smooth linear splatting
		const uint32_t bins = std::clamp( config_.psfHistogramBins, 32u, 1024u );
		const double halfSpanMm = std::max( maxAbsMm * 1.15, 0.002 );
		const double binWidthMm = ( 2.0 * halfSpanMm ) / double( bins );
		std::array<double, 1024> lsf{};
		for ( const auto& s : spots ) {
			const double coord = ( alongX ? s.xMm : s.yMm ) - mean;
			const double fBin = ( coord + halfSpanMm ) / binWidthMm - 0.5;
			const int32_t b0 = std::clamp( static_cast<int32_t>( std::floor( fBin ) ), 0, int32_t( bins ) - 1 );
			const int32_t b1 = std::min( b0 + 1, int32_t( bins ) - 1 );
			const double frac = std::clamp( fBin - double( b0 ), 0.0, 1.0 );
			lsf[static_cast<size_t>( b0 )] += s.weight * ( 1.0 - frac );
			lsf[static_cast<size_t>( b1 )] += s.weight * frac;
		}

		auto evalFreq = [&]( double nuLpMm ) noexcept -> float {
			double re = 0.0, im = 0.0;
			for ( uint32_t b = 0u; b < bins; ++b ) {
				const double val = lsf[b];
				if ( val <= 0.0 ) {
					continue;
				}
				const double xMm = -halfSpanMm + ( double( b ) + 0.5 ) * binWidthMm;
				const double phase = -kBenchTwoPi * nuLpMm * xMm;
				re += val * std::cos( phase );
				im += val * std::sin( phase );
			}
			const double geoMtf = std::clamp( std::hypot( re, im ) / wSum, 0.0, 1.0 );
			const double diffMtf = diffractionMtf( nuLpMm, fNumber );
			return static_cast<float>( std::clamp( geoMtf * diffMtf, 0.0, 1.0 ) );
		};

		out.mtf10LpMm = evalFreq( 10.0 );
		out.mtf30LpMm = evalFreq( 30.0 );
		out.mtf50LpMm = evalFreq( 50.0 );
		out.mtf100LpMm = evalFreq( 100.0 );
		return out;
	}

	OpticalBenchAndMtfLabConfig config_{};
};

} // namespace engine::camera::lab
