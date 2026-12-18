#pragma once
// Host C++20 Modal Vibro-Acoustics Engine:
//   - Strict Engine JSON Config Schema
//   - Analytical & Generalized FEM (M, K) Eigenmode Modal Banks (up to 64 modes/body)
//   - 6 Physically Grounded Material Presets:
//       TemperedSteelBlade, CastBronzeBell, PlateArmor, TemperedGlassPane,
//       TimberPlank, TautAcousticString
//   - Strike-Position Sensitivity (Nodal Line vs Antinode Excitation)
//   - Forced Sympathetic Resonance & Acoustic Shatter Trigger
//   - Zero Steady-State Allocations + Optional Metal 3.1 GPU Runner

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/ModalVibroAcoustics.h"

#ifdef __OBJC__
#import <Metal/Metal.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace engine::physics::frontier {

// ============================================================================
// Strict Engine Config Schema
// ============================================================================
struct ModalVibroAcousticsConfig {
	bool enabled = true;
	float sampleRateHz = 48000.0f;
	uint32_t maxBodies = 64u;
	uint32_t maxModesPerBody = 64u;
	uint32_t blockSamples = 256u;
	float minAudibleHz = 20.0f;
	float maxAudibleHz = 20000.0f;
	float defaultRayleighAlpha = 1.2f;
	float defaultRayleighBeta = 2.5e-7f;
	bool enableAcousticShatter = true;
	float defaultPressureGain = 1.0f;
	float masterOutputGain = 1.0f;

	[[nodiscard]] static engine::core::ConfigResult<ModalVibroAcousticsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ModalVibroAcousticsConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.sampleRateHz = r.requireFloat( "sample_rate_hz", 8000.0f, 192000.0f );
		c.maxBodies = r.requireUint( "max_bodies", 1u, 4096u );
		c.maxModesPerBody = r.requireUint( "max_modes_per_body", 1u, kModalMaxModesPerBody );
		c.blockSamples = r.requireUint( "block_samples", 16u, 8192u );
		c.minAudibleHz = r.requireFloat( "min_audible_hz", 5.0f, 1000.0f );
		c.maxAudibleHz = r.requireFloat( "max_audible_hz", 2000.0f, 48000.0f );
		c.defaultRayleighAlpha = r.requireFloat( "default_rayleigh_alpha", 0.0f, 200.0f );
		c.defaultRayleighBeta = r.requireFloat( "default_rayleigh_beta", 0.0f, 1.0e-2f );
		c.enableAcousticShatter = r.requireBool( "enable_acoustic_shatter" );
		c.defaultPressureGain = r.requireFloat( "default_pressure_gain", 0.0f, 100.0f );
		c.masterOutputGain = r.requireFloat( "master_output_gain", 0.0f, 100.0f );
		if ( r.ok() && c.minAudibleHz >= c.maxAudibleHz ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_audible_hz",
					"min_audible_hz must be strictly less than max_audible_hz" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ModalVibroAcousticsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ModalVibroAcousticsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ModalVibroAcousticsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ModalVibroAcousticsConfig>( "Physics/FrontierNext/ModalVibroAcoustics" );
	}
};

// ============================================================================
// Acoustic Unit Conversions & Spectral Analysis Utilities
// ============================================================================
[[nodiscard]] inline float splDbToPeakPressurePa( float splDb ) noexcept {
	const double rmsPa = static_cast<double>( kModalRefPressurePa ) * std::pow( 10.0, static_cast<double>( splDb ) / 20.0 );
	return static_cast<float>( rmsPa * 1.4142135623730951 );
}

[[nodiscard]] inline float peakPressurePaToSplDb( float peakPa ) noexcept {
	const double rmsPa = std::max( 1.0e-12, static_cast<double>( std::fabs( peakPa ) ) * 0.7071067811865476 );
	return static_cast<float>( 20.0 * std::log10( rmsPa / static_cast<double>( kModalRefPressurePa ) ) );
}

// Zero-allocation Hann-windowed single-frequency DFT magnitude probe (Hz).
[[nodiscard]] inline double measureSpectralAmplitudeAtHz( std::span<const float> audio, float sampleRateHz,
														  float targetFreqHz ) noexcept {
	if ( audio.empty() || sampleRateHz <= 0.0f ) {
		return 0.0;
	}
	const size_t N = audio.size();
	const double omega = 2.0 * 3.14159265358979323846 * static_cast<double>( targetFreqHz ) /
						 static_cast<double>( sampleRateHz );
	const double invNm1 = ( N > 1u ) ? ( 1.0 / static_cast<double>( N - 1u ) ) : 0.0;
	double re = 0.0;
	double im = 0.0;
	double winSum = 0.0;
	for ( size_t n = 0u; n < N; ++n ) {
		const double w = 0.5 * ( 1.0 - std::cos( 2.0 * 3.14159265358979323846 * static_cast<double>( n ) * invNm1 ) );
		const double x = static_cast<double>( audio[n] ) * w;
		const double phase = omega * static_cast<double>( n );
		re += x * std::cos( phase );
		im -= x * std::sin( phase );
		winSum += w;
	}
	const double norm = ( winSum > 1.0e-12 ) ? ( 2.0 / winSum ) : 0.0;
	return norm * std::sqrt( re * re + im * im );
}

// ============================================================================
// Modal Mode & Bank Builders (Analytical Presets + Generalized FEM Eigenmodes)
// ============================================================================
[[nodiscard]] inline ModalModeGpu buildModalMode( float freqHz, float effectiveMassKg, float rayleighAlpha,
												  float rayleighBeta, float minDampingRatio, float sampleRateHz,
												  float acousticCouplingAreaM2, float radiationGain,
												  ModalShapeKind shapeKind, uint32_t nx, uint32_t ny, uint32_t nz,
												  float spatialGainScale = 1.0f ) noexcept {
	const double fs = std::max( 1000.0, static_cast<double>( sampleRateHz ) );
	const double dt = 1.0 / fs;
	const double nyquistSafeHz = std::clamp( static_cast<double>( freqHz ), 5.0, 0.46 * fs );
	const double omega = 2.0 * 3.14159265358979323846 * nyquistSafeHz;
	const double rayleighZeta = 0.5 * ( static_cast<double>( rayleighAlpha ) / omega +
										static_cast<double>( rayleighBeta ) * omega );
	const double zeta = std::clamp( std::max( static_cast<double>( minDampingRatio ), rayleighZeta ), 1.0e-5, 0.95 );
	const double sigma = zeta * omega;
	const double omegaD = omega * std::sqrt( std::max( 1.0e-8, 1.0 - zeta * zeta ) );
	const double mass = std::max( 1.0e-6, static_cast<double>( effectiveMassKg ) );
	const double stiffness = mass * omega * omega;
	const double r = std::exp( -sigma * dt );
	const double poleCos = r * std::cos( omegaD * dt );
	const double poleSin = r * std::sin( omegaD * dt );
	const double forceToIm = ( static_cast<double>( acousticCouplingAreaM2 ) * dt ) / ( mass * omegaD );

	ModalModeGpu m{};
	m.omegaRadS = static_cast<float>( omega );
	m.omegaDampedRadS = static_cast<float>( omegaD );
	m.dampingRatio = static_cast<float>( zeta );
	m.decaySigmaPerS = static_cast<float>( sigma );
	m.effectiveMassKg = static_cast<float>( mass );
	m.stiffnessNPerM = static_cast<float>( stiffness );
	m.poleCos = static_cast<float>( poleCos );
	m.poleSin = static_cast<float>( poleSin );
	m.forceToImScale = static_cast<float>( forceToIm );
	m.radiationGain = radiationGain;
	m.spatialGainScale = spatialGainScale;
	m.acousticCouplingAreaM2 = acousticCouplingAreaM2;
	m.shapeKind = static_cast<uint32_t>( shapeKind );
	m.modeNx = std::max( 1u, nx );
	m.modeNy = std::max( 1u, ny );
	m.modeNz = std::max( 1u, nz );
	return m;
}

struct ModalBodyBank {
	ModalBodyDescGpu desc{};
	std::array<ModalModeGpu, kModalMaxModesPerBody> modes{};
	uint32_t modeCount = 0u;
	// Optional host generalized-FEM mass-normalized eigenvectors Phi[mode * dofCount + dof].
	uint32_t femDofCount = 0u;
	std::vector<float> femEigenvectors{};

	[[nodiscard]] float modeFrequencyHz( uint32_t modeIdx ) const noexcept {
		if ( modeIdx >= modeCount ) {
			return 0.0f;
		}
		return modes[modeIdx].omegaRadS / kModalTwoPi;
	}
};

[[nodiscard]] inline ModalBodyBank makePresetModalBank( ModalMaterialPreset preset, float sampleRateHz = 48000.0f,
														uint32_t requestedModes = 16u ) {
	ModalBodyBank bank{};
	const uint32_t count = std::clamp( requestedModes, 1u, kModalMaxModesPerBody );
	bank.desc.presetId = static_cast<uint32_t>( preset );
	bank.desc.masterGain = 1.0f;
	bank.desc.pressureGain = 1.0f;
	bank.desc.flags = ModalBodyFlagPressureCoupled;

	if ( preset == ModalPresetTemperedSteelBlade ) {
		// Cantilever Euler-Bernoulli tempered steel blade (L=0.85m, bright metallic ring).
		bank.desc.fractureStrainEnergyJ = 25.0f;
		bank.desc.surfaceAreaM2 = 0.042f;
		bank.desc.rayleighAlpha = 1.6f;
		bank.desc.rayleighBeta = 1.8e-7f;
		bank.desc.flags = ModalBodyFlagPressureCoupled | ModalBodyFlagShatterEnabled;

		// Exact Euler-Bernoulli cantilever beam eigenfrequency ratios: (beta_n / beta_1)^2.
		constexpr std::array<float, 6> kBeamRatios = { 1.0f, 6.2669f, 17.5475f, 34.386f, 56.842f, 84.913f };
		constexpr float kBaseHz = 210.0f;
		for ( uint32_t k = 0u; k < count; ++k ) {
			const float ratio = ( k < kBeamRatios.size() )
									? kBeamRatios[k]
									: std::pow( ( static_cast<float>( k ) + 0.5f ) / 0.59686f, 2.0f );
			const float fHz = kBaseHz * ratio;
			if ( fHz > 0.44f * sampleRateHz ) {
				break;
			}
			const float mEff = 0.38f / ( 1.0f + 0.25f * static_cast<float>( k ) );
			const float aEff = bank.desc.surfaceAreaM2 / static_cast<float>( 2u * k + 1u );
			const float radGain = 1.0f / std::sqrt( 1.0f + 0.35f * static_cast<float>( k ) );
			bank.modes[bank.modeCount++] =
				buildModalMode( fHz, mEff, bank.desc.rayleighAlpha, bank.desc.rayleighBeta, 0.0005f, sampleRateHz,
								aEff, radGain, ModalShapeBeamCantilever, k + 1u, 1u, 1u );
		}
	} else if ( preset == ModalPresetCastBronzeBell ) {
		// Classic bronze bell partials (hum, prime, minor third, fifth, nominal, superquint, octave).
		bank.desc.fractureStrainEnergyJ = 45.0f;
		bank.desc.surfaceAreaM2 = 0.35f;
		bank.desc.rayleighAlpha = 0.85f;
		bank.desc.rayleighBeta = 1.2e-7f;
		bank.desc.flags = ModalBodyFlagPressureCoupled;

		constexpr std::array<float, 12> kBellPartials = { 0.500f, 1.000f, 1.189f, 1.498f, 2.000f, 2.515f,
														  2.997f, 3.490f, 4.000f, 4.650f, 5.420f, 6.280f };
		constexpr float kPrimeHz = 261.63f;
		for ( uint32_t k = 0u; k < count; ++k ) {
			const float mult =
				( k < kBellPartials.size() ) ? kBellPartials[k] : ( 6.280f + 0.92f * static_cast<float>( k - 11u ) );
			const float fHz = kPrimeHz * mult;
			if ( fHz > 0.44f * sampleRateHz ) {
				break;
			}
			const uint32_t nx = ( k % 6u ) + 2u;
			const uint32_t ny = ( k / 6u ) + 1u;
			const float mEff = 2.4f / ( 1.0f + 0.3f * static_cast<float>( k ) );
			const float aEff = ( k < 4u ) ? ( 0.12f / static_cast<float>( k + 1u ) ) : 0.015f;
			const float radGain = 1.15f / ( 1.0f + 0.22f * static_cast<float>( k ) );
			bank.modes[bank.modeCount++] =
				buildModalMode( fHz, mEff, bank.desc.rayleighAlpha, bank.desc.rayleighBeta, 0.00035f, sampleRateHz,
								aEff, radGain, ModalShapeCylindricalBell, nx, ny, 1u );
		}
	} else if ( preset == ModalPresetPlateArmor ) {
		// Curved steel armor plate with leather damping backing (Kirchhoff 2D plate modes).
		bank.desc.fractureStrainEnergyJ = 60.0f;
		bank.desc.surfaceAreaM2 = 0.22f;
		bank.desc.rayleighAlpha = 7.5f;
		bank.desc.rayleighBeta = 1.2e-6f;
		bank.desc.flags = ModalBodyFlagPressureCoupled;

		struct ModePair {
			uint32_t nx;
			uint32_t ny;
			float freqHz;
		};
		std::array<ModePair, 64> pairs{};
		uint32_t nPairs = 0u;
		constexpr float kLx = 0.42f;
		constexpr float kLy = 0.36f;
		constexpr float kFundHz = 185.0f;
		const float baseInv = ( 1.0f / ( kLx * kLx ) ) + ( 1.0f / ( kLy * kLy ) );
		for ( uint32_t nx = 1u; nx <= 8u && nPairs < 64u; ++nx ) {
			for ( uint32_t ny = 1u; ny <= 8u && nPairs < 64u; ++ny ) {
				const float f =
					kFundHz * ( ( static_cast<float>( nx * nx ) / ( kLx * kLx ) ) +
								( static_cast<float>( ny * ny ) / ( kLy * kLy ) ) ) /
					baseInv;
				pairs[nPairs++] = ModePair{ nx, ny, f };
			}
		}
		std::sort( pairs.begin(), pairs.begin() + static_cast<std::ptrdiff_t>( nPairs ),
				   []( const ModePair& a, const ModePair& b ) { return a.freqHz < b.freqHz; } );
		for ( uint32_t k = 0u; k < std::min( count, nPairs ); ++k ) {
			if ( pairs[k].freqHz > 0.44f * sampleRateHz ) {
				break;
			}
			const bool oddOdd = ( ( pairs[k].nx & 1u ) != 0u ) && ( ( pairs[k].ny & 1u ) != 0u );
			const float cRad = oddOdd ? ( 4.0f / ( kModalPi * kModalPi * static_cast<float>( pairs[k].nx * pairs[k].ny ) ) )
									  : 0.0f;
			const float mEff = 1.45f;
			const float radGain = 0.9f / std::sqrt( 1.0f + 0.25f * static_cast<float>( k ) );
			bank.modes[bank.modeCount++] =
				buildModalMode( pairs[k].freqHz, mEff, bank.desc.rayleighAlpha, bank.desc.rayleighBeta, 0.0035f,
								sampleRateHz, bank.desc.surfaceAreaM2 * cRad, radGain, ModalShapePlate2D,
								pairs[k].nx, pairs[k].ny, 1u );
		}
	} else if ( preset == ModalPresetTemperedGlassPane ) {
		// Tempered architectural glass pane (0.60m x 0.45m x 4mm): high-Q fundamental 520 Hz,
		// realistic flexural fracture threshold 0.12 J for sympathetic acoustic shatter!
		bank.desc.fractureStrainEnergyJ = 0.12f;
		bank.desc.surfaceAreaM2 = 0.27f; // 0.60 * 0.45 m^2
		bank.desc.rayleighAlpha = 4.9f;
		bank.desc.rayleighBeta = 4.6e-7f;
		bank.desc.flags = ModalBodyFlagPressureCoupled | ModalBodyFlagShatterEnabled;

		struct ModePair {
			uint32_t nx;
			uint32_t ny;
			float freqHz;
		};
		std::array<ModePair, 64> pairs{};
		uint32_t nPairs = 0u;
		constexpr float kLx = 0.60f;
		constexpr float kLy = 0.45f;
		constexpr float kFundHz = 520.0f;
		const float baseInv = ( 1.0f / ( kLx * kLx ) ) + ( 1.0f / ( kLy * kLy ) );
		for ( uint32_t nx = 1u; nx <= 8u && nPairs < 64u; ++nx ) {
			for ( uint32_t ny = 1u; ny <= 8u && nPairs < 64u; ++ny ) {
				const float f =
					kFundHz * ( ( static_cast<float>( nx * nx ) / ( kLx * kLx ) ) +
								( static_cast<float>( ny * ny ) / ( kLy * kLy ) ) ) /
					baseInv;
				pairs[nPairs++] = ModePair{ nx, ny, f };
			}
		}
		std::sort( pairs.begin(), pairs.begin() + static_cast<std::ptrdiff_t>( nPairs ),
				   []( const ModePair& a, const ModePair& b ) { return a.freqHz < b.freqHz; } );
		for ( uint32_t k = 0u; k < std::min( count, nPairs ); ++k ) {
			if ( pairs[k].freqHz > 0.44f * sampleRateHz ) {
				break;
			}
			const bool oddOdd = ( ( pairs[k].nx & 1u ) != 0u ) && ( ( pairs[k].ny & 1u ) != 0u );
			const float cRad =
				oddOdd ? ( 4.0f / ( kModalPi * kModalPi * static_cast<float>( pairs[k].nx * pairs[k].ny ) ) ) : 0.0f;
			// Modal mass of simply-supported plate = 0.25 * totalMass (2.7 kg -> 0.675 kg).
			const float mEff = 0.675f;
			const float radGain = 1.0f / std::sqrt( 1.0f + 0.15f * static_cast<float>( k ) );
			bank.modes[bank.modeCount++] =
				buildModalMode( pairs[k].freqHz, mEff, bank.desc.rayleighAlpha, bank.desc.rayleighBeta, 0.0012f,
								sampleRateHz, bank.desc.surfaceAreaM2 * cRad, radGain, ModalShapePlate2D,
								pairs[k].nx, pairs[k].ny, 1u );
		}
	} else if ( preset == ModalPresetTimberPlank ) {
		// Seasoned oak/timber plank: warm woody thud with higher internal damping.
		bank.desc.fractureStrainEnergyJ = 8.0f;
		bank.desc.surfaceAreaM2 = 0.30f;
		bank.desc.rayleighAlpha = 26.0f;
		bank.desc.rayleighBeta = 8.5e-6f;
		bank.desc.flags = ModalBodyFlagPressureCoupled;

		struct ModePair {
			uint32_t nx;
			uint32_t ny;
			float freqHz;
		};
		std::array<ModePair, 64> pairs{};
		uint32_t nPairs = 0u;
		constexpr float kLx = 1.20f;
		constexpr float kLy = 0.25f;
		constexpr float kFundHz = 160.0f;
		// Orthotropic wood stiffness ratio along grain vs across grain (~12:1).
		const float baseInv = ( 12.0f / ( kLx * kLx ) ) + ( 1.0f / ( kLy * kLy ) );
		for ( uint32_t nx = 1u; nx <= 8u && nPairs < 64u; ++nx ) {
			for ( uint32_t ny = 1u; ny <= 8u && nPairs < 64u; ++ny ) {
				const float f =
					kFundHz * ( ( 12.0f * static_cast<float>( nx * nx ) / ( kLx * kLx ) ) +
								( static_cast<float>( ny * ny ) / ( kLy * kLy ) ) ) /
					baseInv;
				pairs[nPairs++] = ModePair{ nx, ny, f };
			}
		}
		std::sort( pairs.begin(), pairs.begin() + static_cast<std::ptrdiff_t>( nPairs ),
				   []( const ModePair& a, const ModePair& b ) { return a.freqHz < b.freqHz; } );
		for ( uint32_t k = 0u; k < std::min( count, nPairs ); ++k ) {
			if ( pairs[k].freqHz > 0.44f * sampleRateHz ) {
				break;
			}
			const bool oddOdd = ( ( pairs[k].nx & 1u ) != 0u ) && ( ( pairs[k].ny & 1u ) != 0u );
			const float cRad =
				oddOdd ? ( 4.0f / ( kModalPi * kModalPi * static_cast<float>( pairs[k].nx * pairs[k].ny ) ) ) : 0.0f;
			const float mEff = 1.8f;
			const float radGain = 0.85f / ( 1.0f + 0.3f * static_cast<float>( k ) );
			bank.modes[bank.modeCount++] =
				buildModalMode( pairs[k].freqHz, mEff, bank.desc.rayleighAlpha, bank.desc.rayleighBeta, 0.015f,
								sampleRateHz, bank.desc.surfaceAreaM2 * cRad, radGain, ModalShapePlate2D,
								pairs[k].nx, pairs[k].ny, 1u );
		}
	} else {
		// ModalPresetTautAcousticString: exact harmonic overtones f_n = n * 220 Hz, phi_n(u) = sin(n*pi*u).
		bank.desc.fractureStrainEnergyJ = 2.5f;
		bank.desc.surfaceAreaM2 = 0.004f;
		bank.desc.rayleighAlpha = 1.1f;
		bank.desc.rayleighBeta = 1.5e-7f;
		bank.desc.flags = ModalBodyFlagPressureCoupled;

		constexpr float kFundHz = 220.0f;
		for ( uint32_t k = 0u; k < count; ++k ) {
			const uint32_t harmonic = k + 1u;
			const float fHz = kFundHz * static_cast<float>( harmonic );
			if ( fHz > 0.44f * sampleRateHz ) {
				break;
			}
			const float mEff = 0.012f;
			const float aEff =
				( ( harmonic & 1u ) != 0u ) ? ( bank.desc.surfaceAreaM2 * ( 2.0f / ( kModalPi * static_cast<float>( harmonic ) ) ) )
											: 0.0f;
			const float radGain = 1.0f / std::sqrt( static_cast<float>( harmonic ) );
			bank.modes[bank.modeCount++] =
				buildModalMode( fHz, mEff, bank.desc.rayleighAlpha, bank.desc.rayleighBeta, 0.0006f, sampleRateHz,
								aEff, radGain, ModalShapeString1D, harmonic, 1u, 1u );
		}
	}

	bank.desc.modeCount = bank.modeCount;
	return bank;
}

// ============================================================================
// Generalized FEM Eigenmode Solver: K * Phi = omega^2 * M * Phi
// Uses cyclic Jacobi eigendecomposition on mass-normalized A = M^{-1/2} K M^{-1/2}.
// ============================================================================
[[nodiscard]] inline ModalBodyBank
makeFemGeneralizedEigenmodeBank( std::span<const double> lumpedMassesKg,
								 std::span<const double> stiffnessRowMajor, uint32_t dofCount, float sampleRateHz,
								 float rayleighAlpha, float rayleighBeta, float fractureStrainEnergyJ,
								 float surfaceAreaM2, uint32_t maxModes = 32u ) {
	ModalBodyBank bank{};
	bank.desc.presetId = ModalPresetPlateArmor;
	bank.desc.fractureStrainEnergyJ = fractureStrainEnergyJ;
	bank.desc.surfaceAreaM2 = surfaceAreaM2;
	bank.desc.masterGain = 1.0f;
	bank.desc.pressureGain = 1.0f;
	bank.desc.rayleighAlpha = rayleighAlpha;
	bank.desc.rayleighBeta = rayleighBeta;
	bank.desc.flags = ModalBodyFlagPressureCoupled | ModalBodyFlagShatterEnabled;

	if ( dofCount == 0u || dofCount > kModalMaxModesPerBody || lumpedMassesKg.size() < dofCount ||
		 stiffnessRowMajor.size() < static_cast<size_t>( dofCount ) * dofCount ) {
		return bank;
	}

	const uint32_t D = dofCount;
	std::vector<double> invSqrtM( D, 1.0 );
	for ( uint32_t i = 0u; i < D; ++i ) {
		invSqrtM[i] = 1.0 / std::sqrt( std::max( 1.0e-12, lumpedMassesKg[i] ) );
	}

	// Build symmetric A = M^{-1/2} K M^{-1/2} and eigenvector matrix V = I.
	std::vector<double> A( static_cast<size_t>( D ) * D, 0.0 );
	std::vector<double> V( static_cast<size_t>( D ) * D, 0.0 );
	for ( uint32_t i = 0u; i < D; ++i ) {
		V[static_cast<size_t>( i ) * D + i] = 1.0;
		for ( uint32_t j = 0u; j < D; ++j ) {
			const double kij = 0.5 * ( stiffnessRowMajor[static_cast<size_t>( i ) * D + j] +
									   stiffnessRowMajor[static_cast<size_t>( j ) * D + i] );
			A[static_cast<size_t>( i ) * D + j] = kij * invSqrtM[i] * invSqrtM[j];
		}
	}

	// Cyclic Jacobi symmetric eigendecomposition (up to 40 sweeps for full double precision).
	for ( uint32_t sweep = 0u; sweep < 40u; ++sweep ) {
		double offMax = 0.0;
		for ( uint32_t p = 0u; p < D; ++p ) {
			for ( uint32_t q = p + 1u; q < D; ++q ) {
				const double apq = A[static_cast<size_t>( p ) * D + q];
				offMax = std::max( offMax, std::fabs( apq ) );
				if ( std::fabs( apq ) <= 1.0e-13 ) {
					continue;
				}
				const double app = A[static_cast<size_t>( p ) * D + p];
				const double aqq = A[static_cast<size_t>( q ) * D + q];
				const double tau = ( aqq - app ) / ( 2.0 * apq );
				const double t = ( tau >= 0.0 ? 1.0 : -1.0 ) / ( std::fabs( tau ) + std::sqrt( 1.0 + tau * tau ) );
				const double c = 1.0 / std::sqrt( 1.0 + t * t );
				const double s = t * c;

				A[static_cast<size_t>( p ) * D + p] = app - t * apq;
				A[static_cast<size_t>( q ) * D + q] = aqq + t * apq;
				A[static_cast<size_t>( p ) * D + q] = 0.0;
				A[static_cast<size_t>( q ) * D + p] = 0.0;

				for ( uint32_t r = 0u; r < D; ++r ) {
					if ( r == p || r == q ) {
						continue;
					}
					const double arp = A[static_cast<size_t>( r ) * D + p];
					const double arq = A[static_cast<size_t>( r ) * D + q];
					const double newArp = c * arp - s * arq;
					const double newArq = s * arp + c * arq;
					A[static_cast<size_t>( r ) * D + p] = newArp;
					A[static_cast<size_t>( p ) * D + r] = newArp;
					A[static_cast<size_t>( r ) * D + q] = newArq;
					A[static_cast<size_t>( q ) * D + r] = newArq;
				}
				for ( uint32_t r = 0u; r < D; ++r ) {
					const double vrp = V[static_cast<size_t>( r ) * D + p];
					const double vrq = V[static_cast<size_t>( r ) * D + q];
					V[static_cast<size_t>( r ) * D + p] = c * vrp - s * vrq;
					V[static_cast<size_t>( r ) * D + q] = s * vrp + c * vrq;
				}
			}
		}
		if ( offMax <= 1.0e-12 ) {
			break;
		}
	}

	// Sort positive eigenvalues ascending (filtering rigid-body zero modes lambda <= 1e-6).
	std::vector<uint32_t> order( D );
	for ( uint32_t i = 0u; i < D; ++i ) {
		order[i] = i;
	}
	std::sort( order.begin(), order.end(), [&]( uint32_t a, uint32_t b ) {
		return A[static_cast<size_t>( a ) * D + a] < A[static_cast<size_t>( b ) * D + b];
	} );

	bank.femDofCount = D;
	const uint32_t cap = std::min( maxModes, kModalMaxModesPerBody );
	bank.femEigenvectors.reserve( static_cast<size_t>( cap ) * D );

	for ( uint32_t idx : order ) {
		if ( bank.modeCount >= cap ) {
			break;
		}
		const double lam = A[static_cast<size_t>( idx ) * D + idx];
		if ( lam <= 1.0e-6 ) {
			continue;
		}
		const float freqHz = static_cast<float>( std::sqrt( lam ) / ( 2.0 * 3.14159265358979323846 ) );
		if ( freqHz < 5.0f || freqHz > 0.44f * sampleRateHz ) {
			continue;
		}
		// Physical mass-normalized eigenvector Phi_k = M^{-1/2} * v_k (modal effective mass = 1.0 kg).
		double phiSum = 0.0;
		for ( uint32_t r = 0u; r < D; ++r ) {
			const float phiR = static_cast<float>( invSqrtM[r] * V[static_cast<size_t>( r ) * D + idx] );
			bank.femEigenvectors.push_back( phiR );
			phiSum += static_cast<double>( phiR );
		}
		const float aEff = static_cast<float>( std::fabs( phiSum ) ) * ( surfaceAreaM2 / static_cast<float>( D ) );
		const uint32_t mIdx = bank.modeCount;
		bank.modes[mIdx] =
			buildModalMode( freqHz, 1.0f, rayleighAlpha, rayleighBeta, 0.001f, sampleRateHz, aEff, 1.0f,
							ModalShapeDirectTable, mIdx + 1u, 1u, 1u, 1.0f );
		++bank.modeCount;
	}
	bank.desc.modeCount = bank.modeCount;
	return bank;
}

// ============================================================================
// ModalVibroAcousticsEngine — Zero-Steady-State-Alloc CPU Reference Solver
// ============================================================================
class ModalVibroAcousticsEngine {
	ModalVibroAcousticsConfig cfg_{};
	bool initialized_ = false;
	uint32_t sampleCursor_ = 0u;

	std::vector<ModalBodyDescGpu> bodies_{};
	std::vector<ModalModeGpu> modes_{};
	std::vector<ModalOscillatorStateGpu> states_{};
	std::vector<ModalBodyStatusGpu> statuses_{};

	// Optional per-body FEM eigenvector tables (setup-only storage).
	std::vector<uint32_t> bodyFemDofCounts_{};
	std::vector<std::vector<float>> bodyFemEigenvectors_{};

	// Pre-allocated block I/O & intermediate scratch buffers (0 runtime allocs).
	std::vector<float> pressureWavePa_{};
	std::vector<float> modeAudioScratch_{};
	std::vector<float> modeEnergyScratch_{};
	std::vector<float> bodyAudioOut_{};
	std::vector<float> bodyEnergyOut_{};

public:
	ModalVibroAcousticsEngine() = default;

	void initialize( const ModalVibroAcousticsConfig& cfg ) {
		cfg_ = cfg;
		sampleCursor_ = 0u;
		bodies_.clear();
		modes_.clear();
		states_.clear();
		statuses_.clear();
		bodyFemDofCounts_.clear();
		bodyFemEigenvectors_.clear();

		if ( !cfg_.enabled ) {
			pressureWavePa_.clear();
			modeAudioScratch_.clear();
			modeEnergyScratch_.clear();
			bodyAudioOut_.clear();
			bodyEnergyOut_.clear();
			initialized_ = true;
			return;
		}

		const size_t maxTotalModes = static_cast<size_t>( cfg_.maxBodies ) * cfg_.maxModesPerBody;
		bodies_.reserve( cfg_.maxBodies );
		modes_.reserve( maxTotalModes );
		states_.reserve( maxTotalModes );
		statuses_.reserve( cfg_.maxBodies );
		bodyFemDofCounts_.reserve( cfg_.maxBodies );
		bodyFemEigenvectors_.reserve( cfg_.maxBodies );

		pressureWavePa_.assign( static_cast<size_t>( cfg_.maxBodies ) * cfg_.blockSamples, 0.0f );
		modeAudioScratch_.assign( maxTotalModes * cfg_.blockSamples, 0.0f );
		modeEnergyScratch_.assign( maxTotalModes * cfg_.blockSamples, 0.0f );
		bodyAudioOut_.assign( static_cast<size_t>( cfg_.maxBodies ) * cfg_.blockSamples, 0.0f );
		bodyEnergyOut_.assign( static_cast<size_t>( cfg_.maxBodies ) * cfg_.blockSamples, 0.0f );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const ModalVibroAcousticsConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] uint32_t registerBody( const ModalBodyBank& bank ) {
		if ( !isEnabled() || bodies_.size() >= cfg_.maxBodies || bank.modeCount == 0u ) {
			return UINT32_MAX;
		}
		const uint32_t activeModes = std::min( bank.modeCount, cfg_.maxModesPerBody );
		const uint32_t bodyId = static_cast<uint32_t>( bodies_.size() );

		ModalBodyDescGpu desc = bank.desc;
		desc.modeOffset = static_cast<uint32_t>( modes_.size() );
		desc.modeCount = activeModes;
		desc.masterGain *= cfg_.masterOutputGain;
		desc.pressureGain *= cfg_.defaultPressureGain;
		if ( !cfg_.enableAcousticShatter ) {
			desc.flags &= ~ModalBodyFlagShatterEnabled;
		}
		bodies_.push_back( desc );

		for ( uint32_t k = 0u; k < activeModes; ++k ) {
			modes_.push_back( bank.modes[k] );
			ModalOscillatorStateGpu st{};
			st.qRe = 0.0f;
			st.qIm = 0.0f;
			st.peakEnergyJ = 0.0f;
			st.active = 1.0f;
			states_.push_back( st );
		}

		ModalBodyStatusGpu status{};
		statuses_.push_back( status );
		bodyFemDofCounts_.push_back( bank.femDofCount );
		bodyFemEigenvectors_.push_back( bank.femEigenvectors );
		return bodyId;
	}

	void resetAllStates() noexcept {
		sampleCursor_ = 0u;
		for ( ModalOscillatorStateGpu& st : states_ ) {
			st.qRe = 0.0f;
			st.qIm = 0.0f;
			st.peakEnergyJ = 0.0f;
			st.active = 1.0f;
		}
		for ( ModalBodyStatusGpu& status : statuses_ ) {
			status = ModalBodyStatusGpu{};
		}
	}

	void resetBodyState( uint32_t bodyId ) noexcept {
		if ( bodyId >= bodies_.size() ) {
			return;
		}
		const ModalBodyDescGpu& b = bodies_[bodyId];
		for ( uint32_t k = 0u; k < b.modeCount; ++k ) {
			ModalOscillatorStateGpu& st = states_[b.modeOffset + k];
			st.qRe = 0.0f;
			st.qIm = 0.0f;
			st.peakEnergyJ = 0.0f;
			st.active = 1.0f;
		}
		statuses_[bodyId] = ModalBodyStatusGpu{};
	}

	// Excites all modes of `bodyId` according to their 3D spatial mode shape phi_k(u, v, w) (0 allocs).
	void applyStrikeImpulse( uint32_t bodyId, float impulseNs, float normU, float normV = 0.5f,
							 float normW = 0.5f ) noexcept {
		if ( !isEnabled() || bodyId >= bodies_.size() ) {
			return;
		}
		const ModalBodyDescGpu& b = bodies_[bodyId];
		for ( uint32_t k = 0u; k < b.modeCount; ++k ) {
			const uint32_t flat = b.modeOffset + k;
			const ModalModeGpu& m = modes_[flat];
			const float phi = modal_detail::evaluateModeShape3D( m, normU, normV, normW );
			const float dVel = ( phi * impulseNs ) / std::max( 1.0e-8f, m.effectiveMassKg );
			states_[flat].qIm -= dVel / std::max( 1.0e-6f, m.omegaDampedRadS );
		}
	}

	// Excites generalized FEM eigenmodes by projecting an impulse at DOF index `dofIdx` (0 allocs).
	void applyFemDofStrikeImpulse( uint32_t bodyId, uint32_t dofIdx, float impulseNs ) noexcept {
		if ( !isEnabled() || bodyId >= bodies_.size() ) {
			return;
		}
		const uint32_t D = bodyFemDofCounts_[bodyId];
		if ( D == 0u || dofIdx >= D ) {
			return;
		}
		const ModalBodyDescGpu& b = bodies_[bodyId];
		const std::vector<float>& eigVecs = bodyFemEigenvectors_[bodyId];
		for ( uint32_t k = 0u; k < b.modeCount; ++k ) {
			const size_t idx = static_cast<size_t>( k ) * D + dofIdx;
			if ( idx >= eigVecs.size() ) {
				break;
			}
			const uint32_t flat = b.modeOffset + k;
			const ModalModeGpu& m = modes_[flat];
			const float phi = eigVecs[idx];
			const float dVel = ( phi * impulseNs ) / std::max( 1.0e-8f, m.effectiveMassKg );
			states_[flat].qIm -= dVel / std::max( 1.0e-6f, m.omegaDampedRadS );
		}
	}

	void clearPressureWave( uint32_t count ) noexcept {
		const size_t n = std::min<size_t>( count, pressureWavePa_.size() );
		std::fill_n( pressureWavePa_.data(), n, 0.0f );
	}

	void fillSinePressureWave( float peakPressurePa, float freqHz, uint32_t sampleBase, uint32_t count ) noexcept {
		const size_t n = std::min<size_t>( count, pressureWavePa_.size() );
		const double w = 2.0 * 3.14159265358979323846 * static_cast<double>( freqHz ) /
						 static_cast<double>( cfg_.sampleRateHz );
		for ( size_t s = 0u; s < n; ++s ) {
			pressureWavePa_[s] =
				peakPressurePa * static_cast<float>( std::sin( w * static_cast<double>( sampleBase + s ) ) );
		}
	}

	void fillBlastOverpressureWave( float peakPa, float positivePhaseDurationS, uint32_t sampleBase,
									uint32_t count ) noexcept {
		const size_t n = std::min<size_t>( count, pressureWavePa_.size() );
		const double invFs = 1.0 / static_cast<double>( cfg_.sampleRateHz );
		const double tPos = std::max( 1.0e-5, static_cast<double>( positivePhaseDurationS ) );
		for ( size_t s = 0u; s < n; ++s ) {
			const double t = static_cast<double>( sampleBase + s ) * invFs;
			const double ratio = t / tPos;
			pressureWavePa_[s] = static_cast<float>( peakPa * ( 1.0 - ratio ) * std::exp( -ratio ) );
		}
	}

	[[nodiscard]] ModalDispatchParamsGpu makeDispatchParams( uint32_t blockSamples,
															 bool usePerBodyPressure = false ) const noexcept {
		ModalDispatchParamsGpu p{};
		p.bodyCount = static_cast<uint32_t>( bodies_.size() );
		p.totalModeCount = static_cast<uint32_t>( modes_.size() );
		p.blockSamples = std::min( blockSamples, cfg_.blockSamples );
		p.maxModesPerBody = cfg_.maxModesPerBody;
		p.sampleBaseIndex = sampleCursor_;
		p.sampleRateHz = cfg_.sampleRateHz;
		p.invSampleRateS = 1.0f / std::max( 1.0f, cfg_.sampleRateHz );
		p.usePerBodyPressure = usePerBodyPressure ? 1u : 0u;
		return p;
	}

	// Zero-allocation CPU block synthesis matching Metal 3.1 compute kernels bit-for-bit.
	void processBlockCpu( uint32_t blockSamples, bool usePerBodyPressure = false ) noexcept {
		if ( !isEnabled() || bodies_.empty() ) {
			return;
		}
		const ModalDispatchParamsGpu p = makeDispatchParams( blockSamples, usePerBodyPressure );
		if ( p.blockSamples == 0u ) {
			return;
		}
		for ( uint32_t b = 0u; b < p.bodyCount; ++b ) {
			const uint32_t mCount = bodies_[b].modeCount;
			for ( uint32_t k = 0u; k < mCount; ++k ) {
				modal_detail::modalAdvanceSingleModeBlock( b, k, p, bodies_.data(), modes_.data(), states_.data(),
														   pressureWavePa_.data(), modeAudioScratch_.data(),
														   modeEnergyScratch_.data() );
			}
		}
		for ( uint32_t b = 0u; b < p.bodyCount; ++b ) {
			modal_detail::modalReduceSingleBodyBlock( b, p, bodies_.data(), states_.data(), modeAudioScratch_.data(),
													  modeEnergyScratch_.data(), bodyAudioOut_.data(),
													  bodyEnergyOut_.data(), statuses_.data() );
		}
		sampleCursor_ += p.blockSamples;
	}

	void advanceSampleCursor( uint32_t deltaSamples ) noexcept { sampleCursor_ += deltaSamples; }

	[[nodiscard]] std::span<const float> bodyAudioSpan( uint32_t bodyId, uint32_t blockSamples ) const noexcept {
		if ( bodyId >= bodies_.size() ) {
			return {};
		}
		const uint32_t n = std::min( blockSamples, cfg_.blockSamples );
		return std::span<const float>( bodyAudioOut_.data() + static_cast<size_t>( bodyId ) * n, n );
	}

	[[nodiscard]] std::span<const float> bodyEnergySpan( uint32_t bodyId, uint32_t blockSamples ) const noexcept {
		if ( bodyId >= bodies_.size() ) {
			return {};
		}
		const uint32_t n = std::min( blockSamples, cfg_.blockSamples );
		return std::span<const float>( bodyEnergyOut_.data() + static_cast<size_t>( bodyId ) * n, n );
	}

	[[nodiscard]] const ModalBodyStatusGpu& bodyStatus( uint32_t bodyId ) const noexcept {
		return statuses_[bodyId];
	}
	[[nodiscard]] uint32_t sampleCursor() const noexcept { return sampleCursor_; }
	[[nodiscard]] const std::vector<ModalBodyDescGpu>& bodies() const noexcept { return bodies_; }
	[[nodiscard]] const std::vector<ModalModeGpu>& modes() const noexcept { return modes_; }
	[[nodiscard]] std::vector<ModalOscillatorStateGpu>& states() noexcept { return states_; }
	[[nodiscard]] const std::vector<ModalOscillatorStateGpu>& states() const noexcept { return states_; }
	[[nodiscard]] std::vector<ModalBodyStatusGpu>& statuses() noexcept { return statuses_; }
	[[nodiscard]] const std::vector<ModalBodyStatusGpu>& statuses() const noexcept { return statuses_; }
	[[nodiscard]] std::vector<float>& pressureWavePa() noexcept { return pressureWavePa_; }
	[[nodiscard]] const std::vector<float>& pressureWavePa() const noexcept { return pressureWavePa_; }
	[[nodiscard]] std::vector<float>& bodyAudioOut() noexcept { return bodyAudioOut_; }
	[[nodiscard]] const std::vector<float>& bodyAudioOut() const noexcept { return bodyAudioOut_; }
	[[nodiscard]] std::vector<float>& bodyEnergyOut() noexcept { return bodyEnergyOut_; }
	[[nodiscard]] const std::vector<float>& bodyEnergyOut() const noexcept { return bodyEnergyOut_; }
};

// ============================================================================
// Merged Metal 3.1 Source Loader & Optional Objective-C++ GPU Runner
// ============================================================================
[[nodiscard]] inline std::string loadMergedModalAcousticsMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) -> std::string {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "ModalVibroAcoustics: missing Metal source " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	std::string merged;
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/ModalVibroAcoustics.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/ModalVibroAcoustics.metal" );
	return merged;
}

#ifdef __OBJC__
class ModalVibroAcousticsGpuRunner {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pAdvanceModes_ = nil;
	id<MTLComputePipelineState> pReduceBodies_ = nil;

	id<MTLBuffer> bufBodies_ = nil;
	id<MTLBuffer> bufModes_ = nil;
	id<MTLBuffer> bufStates_ = nil;
	id<MTLBuffer> bufPressure_ = nil;
	id<MTLBuffer> bufModeAudio_ = nil;
	id<MTLBuffer> bufModeEnergy_ = nil;
	id<MTLBuffer> bufBodyAudio_ = nil;
	id<MTLBuffer> bufBodyEnergy_ = nil;
	id<MTLBuffer> bufStatuses_ = nil;

	ModalVibroAcousticsConfig cfg_{};
	bool initialized_ = false;

public:
	ModalVibroAcousticsGpuRunner() = default;

	bool initialize( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
					 const ModalVibroAcousticsConfig& cfg ) {
		cfg_ = cfg;
		initialized_ = false;
		if ( !cfg_.enabled || gpu == nil || queue == nil || lib == nil ) {
			return !cfg_.enabled;
		}
		gpu_ = gpu;
		queue_ = queue;

		NSError* err = nil;
		id<MTLFunction> fnAdv = [lib newFunctionWithName:@"modalAdvanceModesBlockKernel"];
		id<MTLFunction> fnRed = [lib newFunctionWithName:@"modalReduceBodiesBlockKernel"];
		if ( fnAdv == nil || fnRed == nil ) {
			return false;
		}
		pAdvanceModes_ = [gpu_ newComputePipelineStateWithFunction:fnAdv error:&err];
		pReduceBodies_ = [gpu_ newComputePipelineStateWithFunction:fnRed error:&err];
		if ( pAdvanceModes_ == nil || pReduceBodies_ == nil ) {
			return false;
		}

		const MTLResourceOptions opts = MTLResourceStorageModeShared;
		const size_t maxTotalModes = static_cast<size_t>( cfg_.maxBodies ) * cfg_.maxModesPerBody;
		bufBodies_ = [gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxBodies ) * sizeof( ModalBodyDescGpu )
									   options:opts];
		bufModes_ = [gpu_ newBufferWithLength:maxTotalModes * sizeof( ModalModeGpu ) options:opts];
		bufStates_ = [gpu_ newBufferWithLength:maxTotalModes * sizeof( ModalOscillatorStateGpu ) options:opts];
		bufPressure_ =
			[gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxBodies ) * cfg_.blockSamples * sizeof( float )
							  options:opts];
		bufModeAudio_ = [gpu_ newBufferWithLength:maxTotalModes * cfg_.blockSamples * sizeof( float ) options:opts];
		bufModeEnergy_ = [gpu_ newBufferWithLength:maxTotalModes * cfg_.blockSamples * sizeof( float ) options:opts];
		bufBodyAudio_ =
			[gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxBodies ) * cfg_.blockSamples * sizeof( float )
							  options:opts];
		bufBodyEnergy_ =
			[gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxBodies ) * cfg_.blockSamples * sizeof( float )
							  options:opts];
		bufStatuses_ = [gpu_ newBufferWithLength:static_cast<size_t>( cfg_.maxBodies ) * sizeof( ModalBodyStatusGpu )
										 options:opts];

		initialized_ = ( bufBodies_ != nil && bufModes_ != nil && bufStates_ != nil && bufPressure_ != nil &&
						 bufModeAudio_ != nil && bufModeEnergy_ != nil && bufBodyAudio_ != nil &&
						 bufBodyEnergy_ != nil && bufStatuses_ != nil );
		return initialized_;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	void uploadFromEngine( const ModalVibroAcousticsEngine& eng ) noexcept {
		if ( !initialized_ ) {
			return;
		}
		if ( !eng.bodies().empty() ) {
			std::memcpy( bufBodies_.contents, eng.bodies().data(),
						 eng.bodies().size() * sizeof( ModalBodyDescGpu ) );
		}
		if ( !eng.modes().empty() ) {
			std::memcpy( bufModes_.contents, eng.modes().data(), eng.modes().size() * sizeof( ModalModeGpu ) );
		}
		if ( !eng.states().empty() ) {
			std::memcpy( bufStates_.contents, eng.states().data(),
						 eng.states().size() * sizeof( ModalOscillatorStateGpu ) );
		}
		if ( !eng.statuses().empty() ) {
			std::memcpy( bufStatuses_.contents, eng.statuses().data(),
						 eng.statuses().size() * sizeof( ModalBodyStatusGpu ) );
		}
		if ( !eng.pressureWavePa().empty() ) {
			std::memcpy( bufPressure_.contents, eng.pressureWavePa().data(),
						 eng.pressureWavePa().size() * sizeof( float ) );
		}
	}

	void uploadPressureOnly( const ModalVibroAcousticsEngine& eng, uint32_t sampleCount ) noexcept {
		if ( !initialized_ || sampleCount == 0u ) {
			return;
		}
		const size_t n = std::min<size_t>( sampleCount, eng.pressureWavePa().size() );
		std::memcpy( bufPressure_.contents, eng.pressureWavePa().data(), n * sizeof( float ) );
	}

	// Non-blocking fused single-encoder GPU modal block step (1 MTLComputeCommandEncoder, 32-multiple TGs).
	bool encodeStepGpu( id<MTLCommandBuffer> cmd, const ModalDispatchParamsGpu& params ) const noexcept {
		if ( !initialized_ || cmd == nil || params.bodyCount == 0u || params.blockSamples == 0u ) {
			return false;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		if ( params.maxModesPerBody > 0u ) {
			[enc setComputePipelineState:pAdvanceModes_];
			[enc setBuffer:bufBodies_ offset:0u atIndex:0u];
			[enc setBuffer:bufModes_ offset:0u atIndex:1u];
			[enc setBuffer:bufStates_ offset:0u atIndex:2u];
			[enc setBuffer:bufPressure_ offset:0u atIndex:3u];
			[enc setBuffer:bufModeAudio_ offset:0u atIndex:4u];
			[enc setBuffer:bufModeEnergy_ offset:0u atIndex:5u];
			[enc setBytes:&params length:sizeof( params ) atIndex:6u];
			const NSUInteger maxTg = std::max<NSUInteger>( 32u, pAdvanceModes_.maxTotalThreadsPerThreadgroup );
			NSUInteger tgX = 32u;
			if ( params.maxModesPerBody < 32u ) {
				tgX = ( params.maxModesPerBody >= 16u ) ? 16u : ( ( params.maxModesPerBody >= 8u ) ? 8u : 4u );
			}
			if ( tgX > maxTg ) {
				tgX = 32u;
			}
			const NSUInteger minTgY = std::max<NSUInteger>( 1u, 32u / tgX );
			const NSUInteger wantTgY = std::min<NSUInteger>(
				8u, ( ( static_cast<NSUInteger>( params.bodyCount ) + minTgY - 1u ) / minTgY ) * minTgY );
			const NSUInteger maxTgY = std::max<NSUInteger>( minTgY, ( ( maxTg / tgX ) / minTgY ) * minTgY );
			const NSUInteger tgY = std::clamp<NSUInteger>( wantTgY, minTgY, maxTgY );
			const NSUInteger groupsX = ( static_cast<NSUInteger>( params.maxModesPerBody ) + tgX - 1u ) / tgX;
			const NSUInteger groupsY = ( static_cast<NSUInteger>( params.bodyCount ) + tgY - 1u ) / tgY;
			[enc dispatchThreadgroups:MTLSizeMake( groupsX, groupsY, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgX, tgY, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		}
		{
			[enc setComputePipelineState:pReduceBodies_];
			[enc setBuffer:bufBodies_ offset:0u atIndex:0u];
			[enc setBuffer:bufStates_ offset:0u atIndex:1u];
			[enc setBuffer:bufModeAudio_ offset:0u atIndex:2u];
			[enc setBuffer:bufModeEnergy_ offset:0u atIndex:3u];
			[enc setBuffer:bufBodyAudio_ offset:0u atIndex:4u];
			[enc setBuffer:bufBodyEnergy_ offset:0u atIndex:5u];
			[enc setBuffer:bufStatuses_ offset:0u atIndex:6u];
			[enc setBytes:&params length:sizeof( params ) atIndex:7u];
			const NSUInteger rawTg = std::min<NSUInteger>( 64u, pReduceBodies_.maxTotalThreadsPerThreadgroup );
			const NSUInteger tg = std::max<NSUInteger>( 32u, ( rawTg / 32u ) * 32u );
			const NSUInteger groups = ( static_cast<NSUInteger>( params.bodyCount ) + tg - 1u ) / tg;
			[enc dispatchThreadgroups:MTLSizeMake( groups, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		}
		[enc endEncoding];
		return true;
	}

	bool dispatchBlock( const ModalDispatchParamsGpu& params ) noexcept {
		if ( !initialized_ || params.bodyCount == 0u || params.blockSamples == 0u ) {
			return false;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		if ( cmd == nil || !encodeStepGpu( cmd, params ) ) {
			return false;
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		return cmd.status == MTLCommandBufferStatusCompleted;
	}

	bool stepGpu( const ModalDispatchParamsGpu& params ) noexcept { return dispatchBlock( params ); }

	void downloadToEngine( ModalVibroAcousticsEngine& eng, uint32_t blockSamples ) const noexcept {
		if ( !initialized_ ) {
			return;
		}
		if ( !eng.states().empty() ) {
			std::memcpy( eng.states().data(), bufStates_.contents,
						 eng.states().size() * sizeof( ModalOscillatorStateGpu ) );
		}
		if ( !eng.statuses().empty() ) {
			std::memcpy( eng.statuses().data(), bufStatuses_.contents,
						 eng.statuses().size() * sizeof( ModalBodyStatusGpu ) );
		}
		const size_t nSamples = static_cast<size_t>( eng.bodies().size() ) * blockSamples;
		if ( nSamples > 0u && nSamples <= eng.bodyAudioOut().size() ) {
			std::memcpy( eng.bodyAudioOut().data(), bufBodyAudio_.contents, nSamples * sizeof( float ) );
			std::memcpy( eng.bodyEnergyOut().data(), bufBodyEnergy_.contents, nSamples * sizeof( float ) );
		}
	}
};
#endif // __OBJC__

} // namespace engine::physics::frontier
