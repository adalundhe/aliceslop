// ============================================================================
// Comprehensive Verification & M5 Max Telemetry Benchmark for OrraMetal
// CinemaLab: OpticalBenchAndMtfLab, PhotochemicalFilmAndFilterLab &
// Unified Fluent CinemaCameraController
// ============================================================================

#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/CinemaLab/CinemaCameraController.hpp"
#include "Engine/Camera/CinemaLab/OpticalBenchAndMtfLab.hpp"
#include "Engine/Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
std::atomic<bool> gCountAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gCountAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = std::malloc( sz == 0u ? 1u : sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::camera;
using namespace engine::camera::lab;
using namespace engine::core;

void need( bool ok, const std::string& msg ) {
	if ( !ok ) {
		throw std::runtime_error( "TEST FAILURE: " + msg );
	}
}

bool nearD( double a, double b, double tol ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::abs( a - b ) <= tol;
}

bool nearF( float a, float b, float tol ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::abs( a - b ) <= tol;
}

// ============================================================================
// 1. Schott/Ohara Sellmeier Glass Catalog & Abeles 2x2 Thin-Film Coatings
// ============================================================================
void testGlassCatalogAndAbelesCoatings() {
	std::printf( "[1/5] Verifying Schott/Ohara Sellmeier Glass Catalog & Abeles 2x2 Thin-Film Solver...\n" );
	OpticalGlassCatalog catalog{};

	// Exact Schott N-BK7 datasheet verification
	const double nbk7Nd = catalog.refractiveIndex( GlassId::N_BK7, kFraunhoferD_Nm );
	const double nbk7Vd = catalog.abbeNumberVd( GlassId::N_BK7 );
	need( nearD( nbk7Nd, 1.5168, 0.0005 ), "N_BK7 nd mismatch: got " + std::to_string( nbk7Nd ) );
	need( nearD( nbk7Vd, 64.17, 0.5 ), "N_BK7 Vd mismatch: got " + std::to_string( nbk7Vd ) );

	// Verify all built-in Schott / Ohara / Crystal dispersion ordering
	const double nsf11Nd = catalog.refractiveIndex( GlassId::N_SF11, kFraunhoferD_Nm );
	const double nsf11Vd = catalog.abbeNumberVd( GlassId::N_SF11 );
	const double caf2Vd = catalog.abbeNumberVd( GlassId::CaF2_Fluorite );
	const double fpl53Vd = catalog.abbeNumberVd( GlassId::S_FPL53 );
	const double laf2Nd = catalog.refractiveIndex( GlassId::N_LAF2, kFraunhoferD_Nm );
	need( nearD( nsf11Nd, 1.7847, 0.001 ) && nearD( nsf11Vd, 25.7, 0.5 ), "N_SF11 constants mismatch" );
	need( nearD( laf2Nd, 1.7440, 0.001 ), "N_LAF2 nd mismatch" );
	need( caf2Vd > 94.0 && fpl53Vd > 94.0, "ED/Fluorite ultra-low dispersion Abbe check failed" );
	need( nearD( catalog.refractiveIndex( GlassId::Air, 550.0 ), 1.0, 1e-6 ), "Air refractive index != 1.0" );

	// Zero-cap custom glass registration
	for ( uint32_t i = 0u; i < 32u; ++i ) {
		OpticalGlassData custom{};
		custom.name = "CustomGlass_" + std::to_string( i );
		custom.manufacturer = "Lab";
		custom.b1 = 1.2 + 0.01 * double( i );
		custom.c1 = 0.008;
		const uint32_t h = catalog.registerCustomGlass( custom );
		need( catalog.refractiveIndex( h, 587.5618 ) > 1.48, "Custom glass refractiveIndex failed" );
	}
	need( catalog.glassCount() == static_cast<uint32_t>( GlassId::BuiltinCount ) + 32u,
		  "Custom glass registration count mismatch" );

	// Abeles 2x2 Thin-Film Coating Verification on N-BK7
	const double nBk7_550 = catalog.refractiveIndex( GlassId::N_BK7, 550.0 );
	const CoatingStack uncoated = CoatingStack::preset( CoatingPresetId::Uncoated );
	const CoatingEvalResult rUncoated = uncoated.evaluate( 1.0, nBk7_550, 550.0, 0.0 );
	need( nearD( rUncoated.reflectanceUnpolarized, 0.04239, 0.0005 ),
		  "Uncoated N_BK7 @550nm reflectance expected ~4.24%, got " +
			  std::to_string( rUncoated.reflectanceUnpolarized * 100.0 ) + "%" );
	need( nearD( rUncoated.reflectanceUnpolarized + rUncoated.transmittanceUnpolarized, 1.0, 1e-12 ),
		  "Energy conservation R+T=1 violated for uncoated dielectric" );

	// Single-layer quarter-wave MgF2 on N-BK7 at 550 nm (~1.26% - 1.27%)
	const CoatingStack singleMgf2 = CoatingStack::preset( CoatingPresetId::SingleLayer_MgF2, 550.0 );
	const CoatingEvalResult rSingle = singleMgf2.evaluate( 1.0, nBk7_550, 550.0, 0.0 );
	need( nearD( rSingle.reflectanceUnpolarized, 0.01265, 0.0006 ),
		  "1-layer QW MgF2 @550nm expected ~1.26%, got " +
			  std::to_string( rSingle.reflectanceUnpolarized * 100.0 ) + "%" );
	need( nearD( rSingle.reflectanceUnpolarized + rSingle.transmittanceUnpolarized, 1.0, 1e-12 ),
		  "Energy conservation R+T=1 violated for 1-layer MgF2" );

	// 3-layer broadband Quarter-Half-Quarter AR (MgF2 / ZrO2 / Al2O3): < 0.5% across entire 450-650 nm!
	const CoatingStack ar3 = CoatingStack::preset( CoatingPresetId::BroadbandAR_3Layer_QHQ, 550.0 );
	double maxR3 = 0.0;
	for ( int lam = 450; lam <= 650; lam += 10 ) {
		const double nSub = catalog.refractiveIndex( GlassId::N_BK7, double( lam ) );
		const CoatingEvalResult ev = ar3.evaluate( 1.0, nSub, double( lam ), 0.0 );
		need( nearD( ev.reflectanceUnpolarized + ev.transmittanceUnpolarized, 1.0, 1e-12 ),
			  "Energy conservation violated in 3-layer AR" );
		maxR3 = std::max( maxR3, ev.reflectanceUnpolarized );
	}
	need( maxR3 < 0.005, "3-layer broadband AR max reflectance across 450-650 nm must be < 0.5%, got " +
							 std::to_string( maxR3 * 100.0 ) + "%" );

	// Oblique Brewster polarization check on uncoated N-BK7: R_p -> 0 at atan(n_sub)!
	const double brewsterRad = std::atan( nBk7_550 );
	const CoatingEvalResult rBrewster = uncoated.evaluate( 1.0, nBk7_550, 550.0, brewsterRad );
	need( rBrewster.reflectanceP < 1e-10 && rBrewster.reflectanceS > 0.14,
		  "Abeles oblique Brewster polarization verification failed" );

	// Spectral reflection tint RGB check
	const simd_float3 tintAr3 = ar3.spectralReflectionTintRgb( catalog.get( GlassId::N_BK7 ), 0.0 );
	need( std::isfinite( tintAr3.x ) && std::isfinite( tintAr3.y ) && std::isfinite( tintAr3.z ) &&
			  std::max( std::max( tintAr3.x, tintAr3.y ), tintAr3.z ) > 0.99f,
		  "Coating spectral reflection tint RGB invalid" );

	std::printf( "      PASS: N_BK7 nd=%.5f Vd=%.2f | Uncoated=%.2f%% -> 1L MgF2=%.2f%% -> 3L AR "
				 "max(450-650nm)=%.3f%%\n",
				 nbk7Nd, nbk7Vd, rUncoated.reflectanceUnpolarized * 100.0,
				 rSingle.reflectanceUnpolarized * 100.0, maxR3 * 100.0 );
}

// ============================================================================
// 2. Sequential 3D Skew-Ray Tracer, LoCA, Spot Diagram, Decentering & MTF
// ============================================================================
void testOpticalBenchRayTracingAndMtf() {
	std::printf( "[2/5] Verifying Sequential 3D Skew-Ray Tracer, LoCA, Decentering Coma & MTF...\n" );
	const OpticalBenchAnalyzer analyzer{};

	const BenchLensDesign singlet = BenchLensDesign::makeCrownSinglet( 50.0, 4.0f );
	const BenchLensDesign doublet = BenchLensDesign::makeAchromaticDoublet( 50.0, 4.0f );
	const BenchLensDesign doubleGauss = BenchLensDesign::makeDoubleGauss50mm( 2.0f );
	const BenchLensDesign petzval = BenchLensDesign::makePetzval85mm( 2.2f );
	const BenchLensDesign anamorphic = BenchLensDesign::makeAnamorphic40mm( 2.0f, 2.4f );

	const OpticalBenchReport repSinglet = analyzer.analyze( singlet );
	const OpticalBenchReport repDoublet = analyzer.analyze( doublet );
	const OpticalBenchReport repGauss = analyzer.analyze( doubleGauss );
	const OpticalBenchReport repPetzval = analyzer.analyze( petzval );
	const OpticalBenchReport repAnam = analyzer.analyze( anamorphic );

	need( repSinglet.raysTransmitted > 100u && repDoublet.raysTransmitted > 100u,
		  "Ray tracer failed to transmit sufficient pupil rays" );
	need( repGauss.raysTransmitted > 100u && repPetzval.raysTransmitted > 100u &&
			  repAnam.raysTransmitted > 100u,
		  "Multi-element lens families failed ray transmission" );

	// Achromatic cemented doublet reduces LoCA by > 4x vs single-element N-BK7 singlet!
	const double singletLoca = std::abs( repSinglet.longitudinalChromaticMm );
	const double doubletLoca = std::abs( repDoublet.longitudinalChromaticMm );
	const double locaReduction = singletLoca / std::max( doubletLoca, 1e-6 );
	need( locaReduction > 4.0, "Achromatic doublet LoCA reduction expected > 4x, got " +
								   std::to_string( locaReduction ) +
								   "x (singlet=" + std::to_string( singletLoca ) +
								   "mm, doublet=" + std::to_string( doubletLoca ) + "mm)" );

	// Doublet achieves strictly higher 30 lp/mm MTF and tighter on-axis spot than singlet!
	need( repDoublet.onAxisMtf.mtf30LpMm > repSinglet.onAxisMtf.mtf30LpMm + 0.15f,
		  "Achromatic doublet 30 lp/mm MTF (" + std::to_string( repDoublet.onAxisMtf.mtf30LpMm ) +
			  ") must clearly exceed singlet (" + std::to_string( repSinglet.onAxisMtf.mtf30LpMm ) + ")" );
	need( repDoublet.rmsSpotRadiusOnAxisUm < repSinglet.rmsSpotRadiusOnAxisUm * 0.5,
		  "Doublet RMS spot radius must be < 50% of singlet RMS spot radius" );

	// Cylindrical anamorphic assembly produces distinct horizontal vs vertical focal length!
	need( std::abs( repAnam.effectiveFocalLengthYMm - repAnam.effectiveFocalLengthMm ) > 5.0,
		  "Cylindrical anamorphic design must exhibit distinct X vs Y focal lengths" );

	// Element decentering introduces measurable off-axis coma asymmetry!
	need( repDoublet.comaAsymmetryUm < 1e-3, "Perfectly centered doublet should have ~0 coma asymmetry, got " +
												 std::to_string( repDoublet.comaAsymmetryUm ) );
	BenchLensDesign decenteredDoublet = doublet;
	decenteredDoublet.flaws.decenterXMm = 0.65f;
	decenteredDoublet.flaws.tiltYRad = 0.015f;
	decenteredDoublet.flaws.internalBalsamHaze = 0.25f;
	decenteredDoublet.flaws.microScratchFlare = 0.40f;
	decenteredDoublet.flaws.apertureBladeAsymmetry = 0.25f;
	const OpticalBenchReport repDecentered = analyzer.analyze( decenteredDoublet );
	need( repDecentered.comaAsymmetryUm > 15.0,
		  "Decentered lens must exhibit clear off-axis coma asymmetry (> 15 um), got " +
			  std::to_string( repDecentered.comaAsymmetryUm ) + " um" );
	need( repDecentered.meanCoatingTransmission < repDoublet.meanCoatingTransmission,
		  "Internal balsam haze must measurably reduce lens transmission" );

	// Export clean PhysicalLensState & BokehProfileSummary
	const PhysicalLensState exportedLens = OpticalBenchAnalyzer::exportPhysicalLensState( repDoublet, doublet );
	need( exportedLens.focalLengthMm > 40.0f && exportedLens.focalLengthMm < 60.0f,
		  "Exported doublet focal length out of expected range" );
	need( exportedLens.opticalTransmission > 0.93f && exportedLens.opticalTransmission <= 1.0f,
		  "Exported AR-coated doublet transmission out of expected range" );

	std::printf( "      PASS: Singlet LoCA=%.4fmm -> Doublet LoCA=%.4fmm (%.1fx reduction) | "
				 "MTF@30lp/mm: %.3f -> %.3f | Decenter Coma Asym=%.1f um\n",
				 singletLoca, doubletLoca, locaReduction, repSinglet.onAxisMtf.mtf30LpMm,
				 repDoublet.onAxisMtf.mtf30LpMm, repDecentered.comaAsymmetryUm );
}

// ============================================================================
// 3. Photochemical Film Emulsion Lab & Physical Optical Filter Catalog
// ============================================================================
void testPhotochemicalEmulsionAndFilterCatalog() {
	std::printf(
		"[3/5] Verifying 3-Layer CMY Film Emulsion Lab & 32-Band Physical Optical Filter Catalog...\n" );
	FilmEmulsionLab emulsionLab{};
	const PhysicalFilterCatalog& filters = PhysicalFilterCatalog::defaultCatalog();

	need( emulsionLab.stockCount() == static_cast<uint32_t>( EmulsionStockId::BuiltinCount ),
		  "Expected 8 calibrated built-in film laboratory stocks" );

	// Custom emulsion creation (zero cap)
	PhotochemicalEmulsion customStock = emulsionLab.get( EmulsionStockId::KodakVision3_250D_5207 );
	customStock.name = "CustomLabExperimental_800T";
	customStock.pushPullStops = 1.5f;
	const uint32_t customHandle = emulsionLab.createCustomEmulsion( customStock );
	need( emulsionLab.get( customHandle ).name == "CustomLabExperimental_800T",
		  "Custom emulsion registration failed" );

	// Didymium Red-Enhancer: > 80% transmission at 640 nm while attenuating 585 nm sodium line by > 75%!
	const PhysicalFilterSpec& didymium = filters.get( PhysicalFilterId::Didymium_RedEnhancer );
	const float t640 = didymium.transmissionAtNm( 640.0f );
	const float t585 = didymium.transmissionAtNm( 585.0f );
	const float atten585 = 1.0f - t585;
	need( t640 > 0.80f,
		  "Didymium transmission at 640 nm must be > 80%, got " + std::to_string( t640 * 100.0f ) );
	need( atten585 > 0.75f,
		  "Didymium must attenuate 585 nm sodium line by > 75%, got " + std::to_string( atten585 * 100.0f ) );

	// Black Pro-Mist preserves dark shadows strictly better than White Pro-Mist!
	const PhysicalFilterSpec& bpmHalf = filters.get( PhysicalFilterId::BlackProMist_1_2 );
	const PhysicalFilterSpec& wpmHalf = filters.get( PhysicalFilterId::WhiteProMist_1_2 );
	const float bpmDark = bpmHalf.simulateShadowLuma( 0.02f, 1.0f );
	const float wpmDark = wpmHalf.simulateShadowLuma( 0.02f, 1.0f );
	need( bpmHalf.psfShadowLift < wpmHalf.psfShadowLift * 0.25f && bpmDark < wpmDark - 0.05f,
		  "BlackProMist must preserve dark shadow black floor significantly better than WhiteProMist" );

	// Bleach-Bypass: strictly increases luminance contrast & lowers color chroma!
	const PhotochemicalEmulsion& v500t = emulsionLab.get( EmulsionStockId::KodakVision3_500T_5219 );
	LabProcessOverrides cleanLab{};
	cleanLab.useOverrides = true;
	cleanLab.bleachBypassMix = 0.0f;
	LabProcessOverrides bleachLab{};
	bleachLab.useOverrides = true;
	bleachLab.bleachBypassMix = 0.85f;

	const auto hiClean =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.75f, 0.75f, 0.75f }, v500t, cleanLab );
	const auto loClean =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.10f, 0.10f, 0.10f }, v500t, cleanLab );
	const auto hiBleach =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.75f, 0.75f, 0.75f }, v500t, bleachLab );
	const auto loBleach =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.10f, 0.10f, 0.10f }, v500t, bleachLab );
	const float contrastClean = hiClean.linearRgb.y / std::max( loClean.linearRgb.y, 1e-5f );
	const float contrastBleach = hiBleach.linearRgb.y / std::max( loBleach.linearRgb.y, 1e-5f );
	need( contrastBleach > contrastClean * 1.4f,
		  "BleachBypass must increase luminance contrast ratio (clean=" + std::to_string( contrastClean ) +
			  ", bleach=" + std::to_string( contrastBleach ) + ")" );

	auto chromaRatio = []( simd_float3 c ) noexcept -> float {
		const float mx = std::max( c.x, std::max( c.y, c.z ) );
		const float mn = std::min( c.x, std::min( c.y, c.z ) );
		const float l = std::max( 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z, 1e-5f );
		return ( mx - mn ) / l;
	};
	const simd_float3 vividColor{ 0.85f, 0.22f, 0.14f };
	const auto colClean = FilmEmulsionLab::evaluateSpectralFilmRgb( vividColor, v500t, cleanLab );
	const auto colBleach = FilmEmulsionLab::evaluateSpectralFilmRgb( vividColor, v500t, bleachLab );
	need( chromaRatio( colBleach.linearRgb ) < chromaRatio( colClean.linearRgb ) * 0.75f,
		  "BleachBypass must noticeably lower color chroma saturation" );

	// Technicolor 3-Strip yields rich crimson & cyan separation, and Wet-Gate heals scratch scatter!
	const PhotochemicalEmulsion& tech3 = emulsionLab.get( EmulsionStockId::Technicolor_3Strip_IV );
	const PhotochemicalEmulsion& portra = emulsionLab.get( EmulsionStockId::KodakPortra_400_C41 );
	const auto techCrimson =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.80f, 0.18f, 0.16f }, tech3 );
	const auto portraCrimson =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.80f, 0.18f, 0.16f }, portra );
	const auto techCyan = FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.12f, 0.65f, 0.78f }, tech3 );
	const auto portraCyan =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.12f, 0.65f, 0.78f }, portra );
	need( chromaRatio( techCrimson.linearRgb ) > chromaRatio( portraCrimson.linearRgb ) &&
			  chromaRatio( techCyan.linearRgb ) > chromaRatio( portraCyan.linearRgb ),
		  "Technicolor 3-Strip must yield richer crimson & cyan color separation than Portra 400" );

	LabProcessOverrides dryGate{};
	dryGate.useOverrides = true;
	dryGate.wetGateScratchHealing = 0.0f;
	LabProcessOverrides wetGate{};
	wetGate.useOverrides = true;
	wetGate.wetGateScratchHealing = 1.0f;
	const auto darkDry =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.005f, 0.005f, 0.005f }, tech3, dryGate );
	const auto darkWet =
		FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.005f, 0.005f, 0.005f }, tech3, wetGate );
	need( darkWet.residualScratchScatter < 1e-5f && darkWet.linearRgb.y < darkDry.linearRgb.y,
		  "Wet-gate immersion must eliminate residual scratch scatter and deepen shadow blacks" );

	// Silver-Gelatin B&W monochrome exactness & format-scaled grain check (Super35 > FullFrame > IMAX 70mm)
	const PhotochemicalEmulsion& doubleX = emulsionLab.get( EmulsionStockId::KodakDoubleX_5222_BW );
	const auto bwOut = FilmEmulsionLab::evaluateSpectralFilmRgb( simd_float3{ 0.9f, 0.2f, 0.1f }, doubleX );
	need( nearF( bwOut.linearRgb.x, bwOut.linearRgb.y, 1e-6f ) &&
			  nearF( bwOut.linearRgb.y, bwOut.linearRgb.z, 1e-6f ),
		  "SilverGelatin B&W output must be strictly monochrome" );
	const float grainS35 = doubleX.grain.formatScaledAmplitude(
		SensorGate::fromFormat( SensorFormatId::Super35_3Perf ), 250.0f, 250.0f, 0.0f );
	const float grainImax = doubleX.grain.formatScaledAmplitude(
		SensorGate::fromFormat( SensorFormatId::Imax70mm_15Perf ), 250.0f, 250.0f, 0.0f );
	need( grainImax < grainS35 * 0.65f, "IMAX 70mm gate must scale down silver grain amplitude vs Super35" );

	// Compile multi-filter matte-box tray (Didymium + BlackProMist 1/4 + Prism + CrossPolarizer)
	PhysicalFilterTray tray{};
	need( tray.mount( PhysicalFilterId::Didymium_RedEnhancer, 1.0f ), "Mount Didymium failed" );
	need( tray.mount( PhysicalFilterId::BlackProMist_1_4, 1.0f ), "Mount BPM 1/4 failed" );
	need( tray.mount( PhysicalFilterId::PrismKaleidoscope, 1.0f, 0.25f, 6.0f ), "Mount Prism failed" );
	need( tray.mount( PhysicalFilterId::Diopter_Plus2_0, 1.0f ), "Mount Diopter failed" );
	const CompiledFilterTray compiled = tray.compile( filters );
	need( compiled.totalStopLoss > 0.25f && compiled.totalStopLoss < 2.0f,
		  "Compiled filter tray stop loss out of physical range" );
	need( nearF( compiled.totalFullDiopterShift, 2.0f, 1e-5f ), "Diopter shift mismatch" );
	need( compiled.prism.facetCount == 6u && compiled.prism.refractionOffsetNdc > 0.05f,
		  "Prism kaleidoscope parameters not compiled" );
	need( compiled.stack.findFirst( FilterKind::DiffusionGlass ) != nullptr &&
			  compiled.stack.findFirst( FilterKind::ColorConversionGel ) != nullptr,
		  "Compiled OpticalFilterStack missing expected diffusion/spectral slots" );

	std::printf(
		"      PASS: Didymium 640nm=%.1f%% / 585nm atten=%.1f%% | BleachBypass contrast %.1fx -> %.1fx | "
		"BPM shadow=%.3f vs WPM=%.3f\n",
		t640 * 100.0f, atten585 * 100.0f, contrastClean, contrastBleach, bpmDark, wpmDark );
}

// ============================================================================
// 4. CinemaCameraController Fluent API, Exact Physics & 0-Alloc Telemetry
// ============================================================================
void testCinemaCameraControllerAndTelemetry() {
	std::printf( "[4/5] Verifying CinemaCameraController Verbs, AutoND, DollyZoom & 0-Alloc M5 Max Perf...\n" );

	// 4a. Shutter Fraction <-> Shutter Angle Exact Unity
	{
		CinemaCameraController cam = CinemaCameraBuilder()
										 .frameRateFps( 24.0f )
										 .shutterFraction( 1u, 48u )
										 .tStop( 2.8f )
										 .iso( 800.0f )
										 .build();
		const ShutterFraction sf48 = cam.effectiveShutterFraction();
		need( nearF( sf48.angleDeg, 180.0f, 1e-4f ) && nearF( sf48.denominator, 48.0f, 1e-3f ),
			  "shutterFraction(1, 48) @24fps must equal exact 180.0 deg, got " +
				  std::to_string( sf48.angleDeg ) );

		cam.snapShutterFraction( 1u, 500u );
		const ShutterFraction sf500 = cam.effectiveShutterFraction();
		need( nearF( sf500.angleDeg, 17.28f, 1e-4f ) && nearF( sf500.denominator, 500.0f, 1e-2f ),
			  "shutterFraction(1, 500) @24fps must equal exact 17.28 deg, got " +
				  std::to_string( sf500.angleDeg ) );

		cam.setFrameRateFps( 60.0f ).snapShutterSeconds( 1.0f / 120.0f );
		need( nearF( cam.effectiveShutterFraction().angleDeg, 180.0f, 1e-4f ),
			  "shutterSeconds(1/120) @60fps must equal exact 180.0 deg" );
		// Controller, exposure and motion must use the same physical interval.
		for ( float fps : { 24.f, 60.f, 120.f } ) {
			for ( float angle : { .1f, .5f, .99f, 1.f, 11.25f, 90.f, 180.f, 360.f } ) {
				cam.setFrameRateFps( fps ).snapShutterAngleDeg( angle );
				const auto& glass = cam.physicalLens();
				const auto interval = angle / ( 360.f * fps );
				need( nearF( cam.effectiveShutterSeconds(), interval, 1.e-8f ) &&
						  nearF( glass.shutterSpeedSec(), interval, 1.e-8f ) &&
						  nearF( glass.motionBlurShutterFraction(), angle / 360.f, 1.e-7f ),
					  "Controller, physical shutter and motion interval differ" );
			}
		}
	}

	// 4b. AperturePriority_AutoND Exact Exposure Invariance During Live T/4 -> T/1.4142 Pull!
	{
		CinemaCameraController cam = CinemaCameraBuilder()
										 .sensor( SensorFormatId::FullFrame_36x24 )
										 .focalMm( 50.0f )
										 .focusDistanceM( 2.5f )
										 .tStop( 4.0f )
										 .frameRateFps( 24.0f )
										 .shutterFraction( 1u, 48u )
										 .iso( 800.0f )
										 .exposureMode( ExposureTriangleMode::AperturePriority_AutoND )
										 .maxInternalNdStops( 10.0f )
										 .bokeh( BokehStyle::CookeSoapBubble, 9u, 0.55f, 0.30f )
										 .build();

		const float baseExp = cam.totalExposureMultiplier();
		const float baseCocMm = cam.physicalLens().absCocMm( 10.0f );
		const CameraOpticsGpuPacket basePkt = cam.buildGpuOpticsPacket( 3840u, 2160u );
		need( nearF( cam.internalNdStops(), 0.0f, 1e-5f ), "Initial internal ND should be 0.0" );

		constexpr float kSqrt2 = 1.41421356237f;
		cam.pullApertureTStop( kSqrt2, 1.0f );

		float maxRelExpErr = 0.0f;
		for ( uint32_t f = 0u; f < 60u; ++f ) {
			(void)cam.step( 1.0f / 60.0f );
			const float curExp = cam.totalExposureMultiplier();
			const float relErr = std::abs( curExp - baseExp ) / std::max( baseExp, 1e-12f );
			maxRelExpErr = std::max( maxRelExpErr, relErr );
		}

		const float finalNd = cam.internalNdStops();
		const float finalCocMm = cam.physicalLens().absCocMm( 10.0f );
		const float cocRatio = finalCocMm / std::max( baseCocMm, 1e-6f );
		const CameraOpticsGpuPacket finalPkt = cam.buildGpuOpticsPacket( 3840u, 2160u );
		const float gpuExpRelErr =
			std::abs( finalPkt.composite.exposureAndSplit0.x - basePkt.composite.exposureAndSplit0.x ) /
			std::max( basePkt.composite.exposureAndSplit0.x, 1e-12f );

		need( maxRelExpErr < 1e-4f,
			  "AutoND totalExposureMultiplier drifted during T/4 -> T/1.4142 pull: relErr=" +
				  std::to_string( maxRelExpErr ) );
		need( gpuExpRelErr < 1e-4f,
			  "GPU packet exposureGain drifted under AutoND: relErr=" + std::to_string( gpuExpRelErr ) );
		need( nearF( finalNd, 3.0f, 0.002f ),
			  "AutoND expected +3.000 stops internal ND, got " + std::to_string( finalNd ) );
		need( nearF( cocRatio, 2.8284f, 0.03f ),
			  "Bokeh CoC bloom expected ~2.83x, got " + std::to_string( cocRatio ) );

		std::printf(
			"      PASS: AutoND T/4->T/1.4142: internalND=+%.3f stops | maxExpErr=%.2e | bokehBloom=%.2fx\n",
			finalNd, maxRelExpErr, cocRatio );
	}

	// 4c. Hitchcock / Vertigo Dolly-Zoom (35mm -> 105mm over 2.0s): < 0.1% angular screen height error!
	{
		const simd_float3 subjectCm{ 0.0f, 0.0f, 160.0f };
		const simd_float3 startEyeCm{ -300.0f, 0.0f, 160.0f };
		CinemaCameraController cam = CinemaCameraBuilder()
										 .sensor( SensorFormatId::FullFrame_36x24 )
										 .focalMm( 35.0f )
										 .tStop( 2.8f )
										 .lookAtCm( startEyeCm, subjectCm )
										 .build();

		cam.dollyZoom( subjectCm, 35.0f, 105.0f, 2.0f );
		auto measureScreenHeight = [&]() noexcept -> float {
			const float distCm = simd_length( cam.currentPose().positionCm - subjectCm );
			const float tanHalfV = std::tan( 0.5f * cam.physicalLens().sensorVerticalFovRad() );
			return 180.0f / ( 2.0f * distCm * tanHalfV );
		};

		const float initHeight = measureScreenHeight();
		const float initDistCm = simd_length( cam.currentPose().positionCm - subjectCm );
		float maxScreenHeightRelErr = 0.0f;

		for ( uint32_t f = 0u; f < 120u; ++f ) {
			(void)cam.step( 1.0f / 60.0f );
			const float curHeight = measureScreenHeight();
			const float relErr = std::abs( curHeight - initHeight ) / std::max( initHeight, 1e-6f );
			maxScreenHeightRelErr = std::max( maxScreenHeightRelErr, relErr );
			const float distM = simd_length( cam.currentPose().positionCm - subjectCm ) * 0.01f;
			need( nearF( cam.currentFocusDistanceM(), distM, 0.02f ),
				  "Dolly-zoom failed to keep subject locked in sharp focus" );
		}

		const float finalDistCm = simd_length( cam.currentPose().positionCm - subjectCm );
		const float dollyRatio = finalDistCm / std::max( initDistCm, 1.0f );
		need( maxScreenHeightRelErr < 0.001f, "Dolly-zoom subject angular height error must be < 0.1%, got " +
												  std::to_string( maxScreenHeightRelErr * 100.0f ) + "%" );
		need( dollyRatio > 2.85f && dollyRatio < 3.15f,
			  "Dolly-zoom 35mm->105mm expected ~3x dolly-back distance, got " + std::to_string( dollyRatio ) +
				  "x" );
		need( nearF( cam.currentFocalMm(), 105.0f, 0.05f ), "Dolly-zoom did not reach 105mm target" );

		std::printf(
			"      PASS: DollyZoom 35->105mm (2.0s): dollyRatio=%.2fx | maxFramingErr=%.5f%% (< 0.1%%)\n",
			dollyRatio, maxScreenHeightRelErr * 100.0f );
	}

	// 4d. Hyperfocal, Rack Focus, Named Shot Transitions, AutoExposureMeter & CameraDirector Sync
	{
		CinemaCameraController cam =
			CinemaCameraBuilder()
				.focalMm( 35.0f )
				.tStop( 5.6f )
				.lookAtCm( simd_float3{ -400.0f, 0.0f, 160.0f }, simd_float3{ 0.0f, 0.0f, 160.0f } )
				.build();
		cam.focusAtHyperfocal();
		need( !std::isfinite( cam.farSharpM() ), "At hyperfocal distance, farSharpM() must be +infinity" );
		need( nearF( cam.nearSharpM(), 0.5f * cam.hyperfocalM(), 0.25f ),
			  "At hyperfocal distance, nearSharpM() must be ~H/2" );

		need( cam.saveShot( "WideEstablishing" ), "Failed to save WideEstablishing shot" );
		cam.zoomToMm( 85.0f, true )
			.setApertureTStop( 1.4f )
			.setBokehStyle( BokehStyle::AnamorphicOval, 7u, 0.25f, 0.45f )
			.mountFilter( PhysicalFilterId::BlackProMist_1_4, 1.0f )
			.loadEmulsion( EmulsionStockId::Technicolor_3Strip_IV, 0.0f, 0.0f, 1.0f );
		need( cam.saveShot( "CloseUp" ), "Failed to save CloseUp shot" );

		need( cam.transitionToShot( "WideEstablishing", 1.0f ), "transitionToShot failed" );
		for ( uint32_t f = 0u; f < 60u; ++f ) {
			(void)cam.step( 1.0f / 60.0f );
		}
		need( nearF( cam.currentFocalMm(), 35.0f, 0.05f ) && !cam.isShotTransitionActive(),
			  "Shot transition did not converge cleanly to WideEstablishing" );

		// AutoMeteredEV integration with 2D luminance grid:
		// 1) Bright daylight scene (L = 512 cd/m^2 -> EV100 = log2(512 * 8) = 12.0):
		//    At T/5.6, 1/48s, base ISO 800 (base EV = 7.56), AutoMeteredEV must engage ~+4.4 stops eND!
		cam.setExposureMode( ExposureTriangleMode::AutoMeteredEV, false );
		std::array<float, 64 * 36> brightGrid{};
		brightGrid.fill( 512.0f );
		for ( uint32_t f = 0u; f < 120u; ++f ) {
			(void)cam.stepWithLumaGrid( 1.0f / 60.0f, brightGrid, 64u, 36u );
		}
		need( nearF( cam.exposureMeter().adaptedEv100, 12.0f, 0.25f ) && cam.internalNdStops() > 3.5f &&
				  nearF( cam.currentEv100(), cam.exposureMeter().adaptedEv100, 0.05f ),
			  "AutoMeteredEV failed to adapt to bright daylight luminance grid via AutoExposureMeter + eND" );

		// 2) Low-light interior scene (L = 1.0 cd/m^2 -> EV100 = log2(8) = 3.0):
		//    AutoMeteredEV must clear internal eND to 0 and cleanly raise ISO above base 800!
		std::array<float, 64 * 36> darkGrid{};
		darkGrid.fill( 1.0f );
		for ( uint32_t f = 0u; f < 240u; ++f ) {
			(void)cam.stepWithLumaGrid( 1.0f / 60.0f, darkGrid, 64u, 36u );
		}
		need( cam.exposureMeter().adaptedEv100 < 4.0f && nearF( cam.internalNdStops(), 0.0f, 1e-4f ) &&
				  cam.currentIso() > 3200.0f,
			  "AutoMeteredEV failed to clear eND and raise ISO in low-light scene" );

		// CameraDirector integration
		CameraDirector director{};
		cam.syncToDirector( director, CameraLayerKind::CinematicRail );
		need( nearF( director.physicalLens().focalLengthMm, cam.currentFocalMm(), 1e-4f ),
			  "syncToDirector focal length mismatch" );
	}

	// 4e. Strict 0-Allocation Proof & M5 Max Per-Frame Latency Benchmark (< 2.0 us/frame!)
	{
		CinemaCameraController cam =
			CinemaCameraBuilder()
				.focalMm( 50.0f )
				.tStop( 2.8f )
				.frameRateFps( 24.0f )
				.shutterFraction( 1u, 48u )
				.exposureMode( ExposureTriangleMode::AperturePriority_AutoND )
				.mountFilter( PhysicalFilterId::BlackProMist_1_4, 1.0f )
				.emulsion( EmulsionStockId::KodakVision3_500T_5219 )
				.lookAtCm( simd_float3{ -350.0f, 0.0f, 160.0f }, simd_float3{ 0.0f, 0.0f, 160.0f } )
				.build();
		need( cam.saveShot( "A" ), "saveShot A failed" );
		cam.zoomToMm( 85.0f, true ).setApertureTStop( 1.4f );
		need( cam.saveShot( "B" ), "saveShot B failed" );

		constexpr uint32_t kIters = 20000u;
		volatile float sink = 0.0f;

		gAllocCount.store( 0u, std::memory_order_relaxed );
		gCountAllocs.store( true, std::memory_order_release );

		const auto t0 = std::chrono::steady_clock::now();
		for ( uint32_t i = 0u; i < kIters; ++i ) {
			if ( ( i & 255u ) == 0u ) {
				cam.pullApertureTStop( ( ( i & 256u ) == 0u ) ? 1.41421356f : 4.0f, 0.5f );
				cam.rackFocusTo( ( ( i & 256u ) == 0u ) ? 2.0f : 6.0f, 0.5f );
			}
			(void)cam.step( 1.0f / 60.0f );
			const CameraOpticsGpuPacket pkt = cam.buildGpuOpticsPacket( 3840u, 2160u );
			sink += pkt.composite.exposureAndSplit0.x + cam.nearSharpM();
		}
		const auto t1 = std::chrono::steady_clock::now();

		gCountAllocs.store( false, std::memory_order_release );
		const uint64_t allocs = gAllocCount.load( std::memory_order_acquire );
		const double elapsedUs =
			std::chrono::duration<double, std::micro>( t1 - t0 ).count() / double( kIters );

		need( allocs == 0u, "CinemaCameraController hot loop performed " + std::to_string( allocs ) +
								" heap allocations (expected exact 0)" );
		need( elapsedUs < 2.0, "CinemaCameraController frame cost exceeded 2.0 us budget: " +
								   std::to_string( elapsedUs ) + " us" );
		need( std::isfinite( sink ), "Telemetry sink produced non-finite value" );

		std::printf(
			"      PASS: Hot loop (%u frames): 0 heap allocs | %.3f us/frame (budget < 2.0 us/frame)\n", kIters,
			elapsedUs );
	}
}

// ============================================================================
// 5. Strict Mirrored Configs, Upward Overrides, 4 Curated Presets & Negative Controls
// ============================================================================
void testConfigsPresetsAndNegativeControls() {
	std::printf(
		"[5/5] Verifying Mirrored Configs, Upward Overrides, 4 Curated Presets & Negative Controls...\n" );

	// 5a. Load all 3 base engine configs cleanly via ConfigRegistry
	ConfigRegistry registry{};
	auto benchCfgRes = OpticalBenchAndMtfLabConfig::loadDefaultConfig( registry );
	need( bool( benchCfgRes ), "Failed to load OpticalBenchAndMtfLab config: " +
								   ( benchCfgRes ? std::string{} : benchCfgRes.error().format() ) );
	need( benchCfgRes.value()->pupilGridResolution == 17u, "Base bench config pupil_grid_resolution mismatch" );

	auto filmCfgRes = PhotochemicalFilmAndFilterLabConfig::loadDefaultConfig( registry );
	need( bool( filmCfgRes ), "Failed to load PhotochemicalFilmAndFilterLab config: " +
								  ( filmCfgRes ? std::string{} : filmCfgRes.error().format() ) );
	need( filmCfgRes.value()->defaultEmulsion == EmulsionStockId::KodakVision3_500T_5219,
		  "Base film lab config default_emulsion mismatch" );

	auto ctrlCfgRes = CinemaCameraControllerConfig::loadDefaultConfig( registry );
	need( bool( ctrlCfgRes ), "Failed to load CinemaCameraController config: " +
								  ( ctrlCfgRes ? std::string{} : ctrlCfgRes.error().format() ) );
	need( ctrlCfgRes.value()->exposureMode == ExposureTriangleMode::AperturePriority_AutoND,
		  "Base controller config exposure_triangle.mode mismatch" );

	// 5b. Upward deep-JSON override layer verification
	const std::filesystem::path tmpOverride =
		std::filesystem::temp_directory_path() / "orra_cinema_lab_override_test";
	std::filesystem::create_directories( tmpOverride / "Camera" / "CinemaLab" );
	{
		std::ofstream f( tmpOverride / "Camera" / "CinemaLab" / "cinema_camera_controller_config.json" );
		f << R"({
  "schema_version": 1,
  "camera": {
    "focal_length_mm": 85.0,
    "t_stop": 1.4
  }
})";
	}
	{
		ConfigRegistry overrideReg{};
		overrideReg.addOverrideSearchRoot( tmpOverride );
		auto overRes = CinemaCameraControllerConfig::loadDefaultConfig( overrideReg );
		need( bool( overRes ), "Upward override config failed to load" );
		need( nearF( overRes.value()->focalLengthMm, 85.0f, 1e-4f ) &&
				  nearF( overRes.value()->tStop, 1.4f, 1e-4f ),
			  "Upward override values did not take effect" );
		// Untouched fields must inherit intact from base config!
		need( nearF( overRes.value()->shutterAngleDeg, 180.0f, 1e-4f ) &&
				  overRes.value()->exposureMode == ExposureTriangleMode::AperturePriority_AutoND,
			  "Upward override clobbered untouched base config fields" );
	}
	std::filesystem::remove_all( tmpOverride );

	// 5c. Validate & Audit All 4 Curated CinemaLab Presets (Manifest + Strict Overlay Schema + Live Load!)
	const std::filesystem::path repoRoot = std::filesystem::exists( "OrraMetal/Engine/Presets" )
											   ? std::filesystem::path( "OrraMetal" )
											   : std::filesystem::path( "." );
	const std::filesystem::path cinemaLabPresetsDir =
		repoRoot / "Engine" / "Presets" / "Subsystems" / "CinemaLab";
	const std::filesystem::path baseEngineCfgDir = repoRoot / "Engine" / "Config";

	auto auditOverlaySubset = []( auto&& self, const ConfigObject& overlay, const ConfigObject& base,
								  const std::string& ctx ) -> void {
		for ( size_t i = 0u; i < overlay.size(); ++i ) {
			const auto& member = overlay.memberAt( i );
			const ConfigValue* baseVal = base.find( member.key );
			need( baseVal != nullptr, "Preset overlay has unknown key '" + member.key + "' in " + ctx );
			if ( member.value.isObject() ) {
				need( baseVal->isObject(), "Preset overlay key '" + member.key + "' kind mismatch in " + ctx );
				self( self, member.value.asObject(), baseVal->asObject(), ctx + "." + member.key );
			} else if ( member.value.isNumber() ) {
				need( baseVal->isNumber(),
					  "Preset overlay numeric key '" + member.key + "' kind mismatch in " + ctx );
			} else {
				need( member.value.kind() == baseVal->kind(),
					  "Preset overlay key '" + member.key + "' kind mismatch in " + ctx );
			}
		}
	};

	const std::array<std::string, 4> kPresetNames{
		"OpticalBench_VintageDecentered",
		"FilmLab_Technicolor_WetGate",
		"Controller_AutoND_AperturePriority",
		"Controller_CombatCrisp_1over500",
	};

	for ( const auto& presetName : kPresetNames ) {
		const std::filesystem::path presetDir = cinemaLabPresetsDir / presetName;
		const std::filesystem::path manifestPath = presetDir / "preset_manifest.json";
		need( std::filesystem::exists( manifestPath ), "Missing preset_manifest.json for " + presetName );

		auto manifestRes = parseConfigFile( manifestPath );
		need( bool( manifestRes ) && manifestRes.value().isObject(),
			  "Failed strict JSON parse on " + manifestPath.string() );
		const ConfigObject& mObj = manifestRes.value().asObject();
		need( mObj.find( "schema_version" ) != nullptr && mObj.find( "schema_version" )->asInt() == 1,
			  "Preset manifest schema_version != 1 for " + presetName );
		need( mObj.find( "id" ) != nullptr &&
				  mObj.find( "id" )->asString() == "Subsystems/CinemaLab/" + presetName,
			  "Preset manifest id mismatch for " + presetName );
		need( mObj.find( "overridden_modules" ) != nullptr && mObj.find( "overridden_modules" )->isArray() &&
				  !mObj.find( "overridden_modules" )->asArray().empty(),
			  "Preset manifest overridden_modules missing for " + presetName );

		for ( const auto& modVal : mObj.find( "overridden_modules" )->asArray().elements ) {
			const std::string relMod = modVal.asString();
			const std::filesystem::path overFile = presetDir / relMod;
			const std::filesystem::path baseFile = baseEngineCfgDir / relMod;
			need( std::filesystem::exists( overFile ) && std::filesystem::exists( baseFile ),
				  "Preset overlay or base file missing: " + relMod );
			auto overDoc = parseConfigFile( overFile );
			auto baseDoc = parseConfigFile( baseFile );
			need( bool( overDoc ) && bool( baseDoc ), "Strict parse failed for preset overlay " + relMod );
			auditOverlaySubset( auditOverlaySubset, overDoc.value().asObject(), baseDoc.value().asObject(),
								overFile.string() );
		}

		// Apply overlay cleanly onto a fresh ConfigRegistry and verify loaded behavior!
		ConfigRegistry pReg{};
		pReg.addOverrideSearchRoot( presetDir );
		if ( presetName == "OpticalBench_VintageDecentered" ) {
			auto r = OpticalBenchAndMtfLabConfig::loadDefaultConfig( pReg );
			need( bool( r ) && r.value()->defaultFlaws.decenterXMm > 0.3f &&
					  r.value()->defaultCoatingPreset == CoatingPresetId::VintageAmber_SingleCoat,
				  "Preset OpticalBench_VintageDecentered did not apply expected overrides" );
		} else if ( presetName == "FilmLab_Technicolor_WetGate" ) {
			auto r = PhotochemicalFilmAndFilterLabConfig::loadDefaultConfig( pReg );
			need( bool( r ) && r.value()->defaultEmulsion == EmulsionStockId::Technicolor_3Strip_IV &&
					  nearF( r.value()->defaultWetGateScratchHealing, 1.0f, 1e-4f ),
				  "Preset FilmLab_Technicolor_WetGate did not apply expected overrides" );
		} else if ( presetName == "Controller_AutoND_AperturePriority" ) {
			auto r = CinemaCameraControllerConfig::loadDefaultConfig( pReg );
			need( bool( r ) && r.value()->exposureMode == ExposureTriangleMode::AperturePriority_AutoND &&
					  nearF( r.value()->tStop, 4.0f, 1e-4f ) &&
					  r.value()->defaultBokehStyle == BokehStyle::CookeSoapBubble,
				  "Preset Controller_AutoND_AperturePriority did not apply expected overrides" );
		} else if ( presetName == "Controller_CombatCrisp_1over500" ) {
			auto r = CinemaCameraControllerConfig::loadDefaultConfig( pReg );
			need( bool( r ) && nearF( r.value()->shutterAngleDeg, 17.28f, 1e-3f ) &&
					  r.value()->exposureMode == ExposureTriangleMode::ShutterPriority_AutoND,
				  "Preset Controller_CombatCrisp_1over500 did not apply expected overrides" );
			CinemaCameraController crispCam( *r.value() );
			need( nearF( crispCam.effectiveShutterFraction().denominator, 500.0f, 0.1f ),
				  "Controller_CombatCrisp_1over500 preset did not produce exact 1/500 s shutter" );
		}
	}

	// 5d. Strict Negative Schema Controls (unknown key, wrong schema_version, bad enum, out-of-range)
	auto expectReject = []( std::string_view jsonText, ConfigErrorCode expectedCode, const char* label ) {
		auto parsed = parseConfigJson( jsonText, label );
		need( bool( parsed ), std::string( "Negative test JSON syntax error: " ) + label );
		auto res = CinemaCameraControllerConfig::fromConfig( parsed.value().asObject(), label );
		need( !res, std::string( "Negative control unexpectedly succeeded: " ) + label );
		need( res.error().code == expectedCode,
			  std::string( "Negative control wrong error code for " ) + label + ": " + res.error().format() );
	};

	// Wrong schema_version (2 instead of 1)
	expectReject( R"({
		"schema_version": 2,
		"camera": {
			"sensor_format": "full_frame_36x24", "focal_length_mm": 35.0, "min_focal_mm": 12.0,
			"max_focal_mm": 600.0, "t_stop": 2.0, "optical_transmission": 0.92,
			"focus_distance_m": 3.5, "focus_breathing_strength": 0.35, "frame_rate_fps": 24.0,
			"shutter_angle_deg": 180.0
		},
		"exposure_triangle": {
			"mode": "full_manual", "iso": 800.0, "exposure_bias_ev": 0.0,
			"max_internal_nd_stops": 10.0, "min_auto_iso": 100.0, "max_auto_iso": 12800.0
		},
		"look": {
			"bokeh_style": "neutral_round", "iris_blades": 9, "iris_blade_curvature": 0.45,
			"cats_eye_strength": 0.25, "default_emulsion": "kodak_vision3_500t_5219",
			"film_blend_weight": 0.0, "dof_max_coc_px": 14.0
		}
	})",
				  ConfigErrorCode::SchemaVersionMismatch, "wrong_schema_version" );

	// Unknown key
	expectReject( R"({
		"schema_version": 1,
		"unexpected_bogus_key": 42,
		"camera": {
			"sensor_format": "full_frame_36x24", "focal_length_mm": 35.0, "min_focal_mm": 12.0,
			"max_focal_mm": 600.0, "t_stop": 2.0, "optical_transmission": 0.92,
			"focus_distance_m": 3.5, "focus_breathing_strength": 0.35, "frame_rate_fps": 24.0,
			"shutter_angle_deg": 180.0
		},
		"exposure_triangle": {
			"mode": "full_manual", "iso": 800.0, "exposure_bias_ev": 0.0,
			"max_internal_nd_stops": 10.0, "min_auto_iso": 100.0, "max_auto_iso": 12800.0
		},
		"look": {
			"bokeh_style": "neutral_round", "iris_blades": 9, "iris_blade_curvature": 0.45,
			"cats_eye_strength": 0.25, "default_emulsion": "kodak_vision3_500t_5219",
			"film_blend_weight": 0.0, "dof_max_coc_px": 14.0
		}
	})",
				  ConfigErrorCode::UnknownKey, "unknown_key" );

	// Out-of-range shutter_angle_deg (540.0 > 360.0)
	expectReject( R"({
		"schema_version": 1,
		"camera": {
			"sensor_format": "full_frame_36x24", "focal_length_mm": 35.0, "min_focal_mm": 12.0,
			"max_focal_mm": 600.0, "t_stop": 2.0, "optical_transmission": 0.92,
			"focus_distance_m": 3.5, "focus_breathing_strength": 0.35, "frame_rate_fps": 24.0,
			"shutter_angle_deg": 540.0
		},
		"exposure_triangle": {
			"mode": "full_manual", "iso": 800.0, "exposure_bias_ev": 0.0,
			"max_internal_nd_stops": 10.0, "min_auto_iso": 100.0, "max_auto_iso": 12800.0
		},
		"look": {
			"bokeh_style": "neutral_round", "iris_blades": 9, "iris_blade_curvature": 0.45,
			"cats_eye_strength": 0.25, "default_emulsion": "kodak_vision3_500t_5219",
			"film_blend_weight": 0.0, "dof_max_coc_px": 14.0
		}
	})",
				  ConfigErrorCode::RangeViolation, "out_of_range_shutter" );

	// Unknown enum string
	expectReject( R"({
		"schema_version": 1,
		"camera": {
			"sensor_format": "full_frame_36x24", "focal_length_mm": 35.0, "min_focal_mm": 12.0,
			"max_focal_mm": 600.0, "t_stop": 2.0, "optical_transmission": 0.92,
			"focus_distance_m": 3.5, "focus_breathing_strength": 0.35, "frame_rate_fps": 24.0,
			"shutter_angle_deg": 180.0
		},
		"exposure_triangle": {
			"mode": "turbo_magic_mode", "iso": 800.0, "exposure_bias_ev": 0.0,
			"max_internal_nd_stops": 10.0, "min_auto_iso": 100.0, "max_auto_iso": 12800.0
		},
		"look": {
			"bokeh_style": "neutral_round", "iris_blades": 9, "iris_blade_curvature": 0.45,
			"cats_eye_strength": 0.25, "default_emulsion": "kodak_vision3_500t_5219",
			"film_blend_weight": 0.0, "dof_max_coc_px": 14.0
		}
	})",
				  ConfigErrorCode::RangeViolation, "unknown_enum" );

	std::printf( "      PASS: All 3 base configs, upward override, all 4 curated presets & 4 negative controls "
				 "verified!\n" );
}

} // namespace

int main() {
	try {
		std::printf( "=== OrraMetal CinemaLab & CinemaCameraController Verification Suite ===\n" );
		testGlassCatalogAndAbelesCoatings();
		testOpticalBenchRayTracingAndMtf();
		testPhotochemicalEmulsionAndFilterCatalog();
		testCinemaCameraControllerAndTelemetry();
		testConfigsPresetsAndNegativeControls();
		std::printf( "ALL CINEMA LAB & CONTROLLER TESTS PASSED!\n" );
		return 0;
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "FAIL: %s\n", ex.what() );
		return 1;
	}
}
