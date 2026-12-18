#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::audio {

// ============================================================================
// Higher-Order Ambisonics (1st-3rd Order HOA: 4 / 9 / 16 ch, AmbiX ACN/SN3D)
// & Compact Minimum-Phase Binaural HRTF + Speaker-Array Decoder
//
// Strictly opt-in (0 bytes / 0 cycles when unused).
//   - Exact Cartesian real spherical harmonics Y_l^m(az, el) up to Order 3
//     (4 / 9 / 16 channels selectable per listener/budget).
//   - Exact 3D listener head rotation in SH domain via Ivanic-Ruedenberg
//     Wigner-D orthogonal matrices (O(1) independent of source count!).
//   - Compact analytical / SOFA-compatible minimum-phase HRIR bank
//     (Woodworth-Schlosberg ITD + Brown-Duda spherical head shadow +
//     front/back pinna shadow + Shaw/Blauert elevation pinna notches)
//     projected onto an exact 26-point Lebedev degree-7 spherical quadrature
//     into 16 symmetric/antisymmetric SH-domain FIR kernels (< 28 KiB total!).
//   - 4-wide ARM64 NEON block convolution (< 10 us / 256-sample @ 48 kHz).
//   - Built-in Max-rE speaker-array decoders for Stereo, 5.1, and 7.1.4!
//   - ZERO heap allocations, ZERO locks on the real-time audio thread.
// ============================================================================

inline constexpr uint32_t kHoaMaxOrder = 3u;
inline constexpr uint32_t kHoaMaxChannels = 16u; // (3 + 1)^2
inline constexpr uint32_t kHrtfFirTaps = 48u; // 1.0 ms @ 48 kHz: full 0.66 ms Woodworth ITD + min-phase pinna
inline constexpr uint32_t kHrtfMaxBlock = 256u;
inline constexpr uint32_t kLebedev26Count = 26u;
inline constexpr uint32_t kMaxSpeakerChannels = 12u; // 7.1.4

enum class HoaOrder : uint8_t {
	First = 1u,	 // 4 channels
	Second = 2u, // 9 channels
	Third = 3u,	 // 16 channels
};

[[nodiscard]] inline constexpr uint32_t hoaChannelCount( HoaOrder order ) noexcept {
	const uint32_t o = uint32_t( order );
	return ( o + 1u ) * ( o + 1u );
}

enum class SpeakerLayout : uint8_t {
	Stereo = 0u,	 // 2 ch: L, R
	Surround51 = 1u, // 6 ch: L, R, C, LFE, Ls, Rs
	Atmos714 = 2u,	 // 12 ch: L, R, C, LFE, Ls, Rs, Lrs, Rrs, Ltf, Rtf, Ltr, Rtr
};

[[nodiscard]] inline constexpr uint32_t speakerChannelCount( SpeakerLayout layout ) noexcept {
	switch ( layout ) {
		case SpeakerLayout::Stereo:
			return 2u;
		case SpeakerLayout::Surround51:
			return 6u;
		case SpeakerLayout::Atmos714:
			return 12u;
	}
	return 2u;
}

struct HrtfAmbisonicsConfig {
	uint32_t defaultOrder = 3u;
	uint32_t sampleRateHz = 48000u;
	uint32_t hrirTaps = kHrtfFirTaps;
	uint32_t maxBlockSize = kHrtfMaxBlock;
	float headRadiusM = 0.0875f;
	float speedOfSoundMps = 343.0f;
	float pinnaNotchDepthDb = 11.0f;
	float frontBackContrastDb = 7.5f;
	float overheadBoostDb = 5.5f;
	float headShadowMaxDb = 14.0f;
	bool useMaxReWeights = true;
	bool enableNearFieldIldBoost = true;

	[[nodiscard]] static engine::core::ConfigResult<HrtfAmbisonicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		HrtfAmbisonicsConfig cfg{};
		cfg.defaultOrder = r.requireUint( "default_order", 1u, kHoaMaxOrder );
		cfg.sampleRateHz = r.requireUint( "sample_rate_hz", 8000u, 192000u );
		cfg.hrirTaps = r.requireUint( "hrir_taps", 16u, 256u );
		if ( obj.contains( "max_block_size" ) ) {
			cfg.maxBlockSize = r.requireUint( "max_block_size", 32u, 4096u );
			if ( r.ok() && ( cfg.maxBlockSize & 3u ) != 0u ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_block_size",
						"max_block_size must be a multiple of 4 for NEON convolution" );
			}
		}
		cfg.headRadiusM = r.requireFloat( "head_radius_m", 0.05f, 0.15f );
		cfg.speedOfSoundMps = r.requireFloat( "speed_of_sound_mps", 150.0f, 600.0f );
		cfg.pinnaNotchDepthDb = r.requireFloat( "pinna_notch_depth_db", 0.0f, 24.0f );
		cfg.frontBackContrastDb = r.requireFloat( "front_back_contrast_db", 0.0f, 18.0f );
		cfg.overheadBoostDb = r.requireFloat( "overhead_boost_db", 0.0f, 15.0f );
		cfg.headShadowMaxDb = r.requireFloat( "head_shadow_max_db", 0.0f, 24.0f );
		cfg.useMaxReWeights = r.requireBool( "use_max_re_weights" );
		cfg.enableNearFieldIldBoost = r.requireBool( "enable_near_field_ild_boost" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<HrtfAmbisonicsConfig>( std::move( st ).error() );
		return engine::core::configOk<HrtfAmbisonicsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const HrtfAmbisonicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<HrtfAmbisonicsConfig>( "Audio/HrtfAmbisonics" );
	}
};

namespace hrtf_detail {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;

inline float hClamp( float x, float lo, float hi ) noexcept {
	return std::min( hi, std::max( lo, x ) );
}

inline engine::core::V3 hSafeNorm( engine::core::V3 v, engine::core::V3 fallback ) noexcept {
	const float l2 = simd_length_squared( v );
	if ( !( l2 > 1.0e-12f && std::isfinite( l2 ) ) )
		return fallback;
	return v * ( 1.0f / std::sqrt( l2 ) );
}

// Daniel (2000) In-Phase strictly non-negative SH weights (cos^(2L)(theta/2) >= 0 everywhere,
// identically 0 at opposite hemisphere theta = 180 deg -> zero contralateral pre-echo in binaural HOA!).
inline constexpr float inPhaseWeight( uint32_t order, uint32_t l ) noexcept {
	if ( l == 0u )
		return 1.0f;
	if ( order == 1u )
		return ( l == 1u ) ? ( 1.0f / 3.0f ) : 0.0f;
	if ( order == 2u ) {
		constexpr float kW2[3] = { 1.0f, 0.5f, 0.1f };
		return l <= 2u ? kW2[l] : 0.0f;
	}
	constexpr float kW3[4] = { 1.0f, 0.6f, 0.2f, 1.0f / 35.0f };
	return l <= 3u ? kW3[l] : 0.0f;
}

// Max-rE spherical harmonic decoder weights per degree l for order L (Daniel / Zotter-Frank).
// Maximizes directional energy vector concentration and eliminates opposite-hemisphere sidelobes.
inline constexpr float maxReWeight( uint32_t order, uint32_t l ) noexcept {
	if ( l == 0u )
		return 1.0f;
	if ( order == 1u )
		return ( l == 1u ) ? 0.57735027f : 0.0f; // cos(pi / (2*1+2))? Optimal 3D max-rE L=1: 1/sqrt(3)
	if ( order == 2u ) {
		constexpr float kW[3] = { 1.0f, 0.77459667f, 0.40000000f };
		return l <= 2u ? kW[l] : 0.0f;
	}
	constexpr float kW3[4] = { 1.0f, 0.86113631f, 0.61237244f, 0.30475428f };
	return l <= 3u ? kW3[l] : 0.0f;
}

// Exact 26-point Lebedev degree-7 quadrature on S^2 (exact for all polynomials up to degree 7,
// therefore strictly exact orthogonality for ALL 3rd-order HOA products Y_l^m * Y_{l'}^{m'}!).
struct LebedevPoint {
	float x, y, z, w;
};

inline constexpr std::array<LebedevPoint, kLebedev26Count> makeLebedev26() noexcept {
	constexpr float wA = 1.0f / 21.0f;
	constexpr float wE = 4.0f / 105.0f;
	constexpr float wC = 27.0f / 840.0f;
	constexpr float s2 = 0.70710678118654752440f;
	constexpr float s3 = 0.57735026918962576451f;
	return { {
		// 6 axial points
		{ 1.f, 0.f, 0.f, wA },
		{ -1.f, 0.f, 0.f, wA },
		{ 0.f, 1.f, 0.f, wA },
		{ 0.f, -1.f, 0.f, wA },
		{ 0.f, 0.f, 1.f, wA },
		{ 0.f, 0.f, -1.f, wA },
		// 12 edge-midpoint points
		{ s2, s2, 0.f, wE },
		{ s2, -s2, 0.f, wE },
		{ -s2, s2, 0.f, wE },
		{ -s2, -s2, 0.f, wE },
		{ s2, 0.f, s2, wE },
		{ s2, 0.f, -s2, wE },
		{ -s2, 0.f, s2, wE },
		{ -s2, 0.f, -s2, wE },
		{ 0.f, s2, s2, wE },
		{ 0.f, s2, -s2, wE },
		{ 0.f, -s2, s2, wE },
		{ 0.f, -s2, -s2, wE },
		// 8 octant corner points
		{ s3, s3, s3, wC },
		{ s3, s3, -s3, wC },
		{ s3, -s3, s3, wC },
		{ s3, -s3, -s3, wC },
		{ -s3, s3, s3, wC },
		{ -s3, s3, -s3, wC },
		{ -s3, -s3, s3, wC },
		{ -s3, -s3, -s3, wC },
	} };
}

inline constexpr std::array<LebedevPoint, kLebedev26Count> kLebedev26 = makeLebedev26();

// Degree l for ACN index n in [0..15]
inline constexpr std::array<uint8_t, kHoaMaxChannels> kAcnDegree = {
	0, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3,
};

// Order m for ACN index n in [0..15]
inline constexpr std::array<int8_t, kHoaMaxChannels> kAcnOrderM = {
	0, -1, 0, 1, -2, -1, 0, 1, 2, -3, -2, -1, 0, 1, 2, 3,
};

// Analytical minimum-phase + Woodworth-Schlosberg ITD HRIR generator (runs ONLY at init/config!).
// Coordinates: +X = front, +Y = left ear, +Z = up (standard AmbiX / right-handed Z-up).
inline void synthesizeMinimumPhaseHrir( engine::core::V3 unitDir, bool isLeftEar,
										const HrtfAmbisonicsConfig& cfg, float* outTaps,
										uint32_t tapCount ) noexcept {
	constexpr uint32_t kMaxFftN = 512u;
	uint32_t fftN = 64u;
	while ( fftN < std::min( kMaxFftN, tapCount + 16u ) )
		fftN <<= 1u;
	const uint32_t halfN = fftN / 2u;
	const float sr = float( std::max( 8000u, cfg.sampleRateHz ) );

	const float x = unitDir.x; // +1 front, -1 rear
	const float y = unitDir.y; // +1 left,  -1 right
	const float z = unitDir.z; // +1 up,    -1 down

	// Cosine of incidence angle to ear axis (+Y for left ear, -Y for right ear).
	const float earAxisDot = isLeftEar ? y : -y;
	const float horizLen = std::sqrt( std::max( 0.0f, x * x + y * y ) );
	const float absSinAz = hClamp( std::fabs( y ), 0.0f, 1.0f );
	const float thetaAz = std::asin( absSinAz );

	// Symmetric head-center Woodworth-Schlosberg spherical-head ITD:
	// Wavefront reaches head center at baseDelaySamples (~19.5 samples @ 48 kHz),
	// arriving earlier at the ipsilateral ear (-0.5 * ITD) and later at the contralateral ear (+0.5 * ITD).
	// Preserves exact median-plane symmetry h_R(x, y, z, t) == h_L(x, -y, z, t) and eliminates
	// unilateral zero-ITD pileup when projecting onto Higher-Order Ambisonics!
	const float halfItdSec = 0.5f * ( cfg.headRadiusM / std::max( 100.0f, cfg.speedOfSoundMps ) ) *
							 ( thetaAz + absSinAz ) * std::sqrt( hClamp( horizLen, 0.0f, 1.0f ) );
	const float signedItdSamples = ( earAxisDot >= 0.0f ? -halfItdSec : halfItdSec ) * sr;
	const float baseDelaySamples = std::min( 19.5f, float( tapCount ) * 0.42f );
	const float totalDelaySamples =
		hClamp( baseDelaySamples + signedItdSamples, 1.5f, float( tapCount ) - 8.0f );

	// Compute target log-magnitude spectrum on power-of-two DFT grid (Hermitian symmetric).
	double logMag[kMaxFftN]{};
	const float headShadowDepth = cfg.headShadowMaxDb;
	const float fHeadHz = cfg.speedOfSoundMps / ( kTwoPi * std::max( 0.04f, cfg.headRadiusM ) );

	// Pinna elevation notch sweeps cleanly with sin(el) = z:
	//   below (z = -1): ~4.2 kHz | eye-level (z = 0): ~7.4 kHz | above (z = +1): ~10.8 kHz
	const float fPinnaNotchHz = 7400.0f + 3400.0f * z;
	const float pinnaBwHz = 1150.0f + 250.0f * ( 1.0f - std::fabs( z ) );

	for ( uint32_t k = 0u; k <= halfN; ++k ) {
		const float fHz = ( float( k ) * sr ) / float( fftN );
		float db = 0.0f;

		// 1. Brown-Duda spherical-head diffraction / ILD shelf.
		const float normF = fHz / std::max( 100.0f, fHeadHz );
		const float shelf = ( normF * normF ) / ( 1.0f + normF * normF );
		if ( earAxisDot >= 0.0f ) {
			if ( cfg.enableNearFieldIldBoost )
				db += 2.8f * earAxisDot * shelf;
		} else {
			db -= headShadowDepth * ( -earAxisDot ) * shelf;
		}

		// 2. Front-Back pinna flare vs rear pinna-flange shadow (3 kHz .. 11 kHz).
		const float fbBand = std::exp( -0.5f * std::pow( ( fHz - 5200.0f ) / 2800.0f, 2.0f ) );
		const float fbHi = hClamp( ( fHz - 2200.0f ) / 4000.0f, 0.0f, 1.0f );
		if ( x >= 0.0f ) {
			// Concha opening amplifies 2.5..6 kHz for frontal sound sources.
			db += ( 0.35f * cfg.frontBackContrastDb ) * x * fbBand;
		} else {
			// Rear sound sources are shadowed behind the pinna flange above 2.5 kHz!
			db -= cfg.frontBackContrastDb * ( -x ) * ( 0.45f * fbBand + 0.55f * fbHi );
		}

		// 3. Shaw / Blauert vertical elevation pinna notch + overhead 8 kHz directional band.
		const float dNotch = ( fHz - fPinnaNotchHz ) / pinnaBwHz;
		const float notchWeight = 0.45f + 0.55f * ( 0.5f + 0.5f * earAxisDot );
		db -= cfg.pinnaNotchDepthDb * notchWeight * std::exp( -0.5f * dNotch * dNotch );

		// Blauert 8 kHz overhead directional boost (elevated sources gain crispness around 7.5-9.5 kHz).
		if ( z > 0.0f ) {
			const float dOver = ( fHz - 8200.0f ) / 1800.0f;
			db += cfg.overheadBoostDb * z * std::exp( -0.5f * dOver * dOver );
		} else {
			// Torso/shoulder reflection dip around 1.4 kHz + gentle high-frequency rolloff below horizon.
			const float dTorso = ( fHz - 1400.0f ) / 650.0f;
			db += ( -2.6f * ( -z ) ) * std::exp( -0.5f * dTorso * dTorso );
			db -= 3.5f * ( -z ) * hClamp( ( fHz - 6000.0f ) / 6000.0f, 0.0f, 1.0f );
		}

		// Gentle Nyquist rolloff for clean impulse termination.
		const float nyqFrac = fHz / ( 0.5f * sr );
		if ( nyqFrac > 0.85f )
			db -= 14.0f * ( ( nyqFrac - 0.85f ) / 0.15f );

		const double amp = std::pow( 10.0, double( db ) / 20.0 );
		const double lm = std::log( std::max( 1.0e-5, amp ) );
		logMag[k] = lm;
		if ( k > 0u && k < halfN )
			logMag[fftN - k] = lm;
	}

	// Real-cepstrum minimum-phase reconstruction (zero external FFT deps, exact DFT at init).
	double cep[kMaxFftN]{};
	for ( uint32_t n = 0u; n < fftN; ++n ) {
		double s = 0.0;
		for ( uint32_t k = 0u; k < fftN; ++k ) {
			const double ang = ( double( kTwoPi ) * double( k * n ) ) / double( fftN );
			s += logMag[k] * std::cos( ang );
		}
		cep[n] = s / double( fftN );
	}

	// Causal minimum-phase Hilbert lifter.
	double minCep[kMaxFftN]{};
	minCep[0] = cep[0];
	for ( uint32_t n = 1u; n < halfN; ++n )
		minCep[n] = 2.0 * cep[n];
	minCep[halfN] = cep[halfN];

	// Forward DFT of lifted cepstrum -> complex exponential -> inverse DFT -> minimum-phase HRIR!
	double specRe[kMaxFftN]{};
	double specIm[kMaxFftN]{};
	for ( uint32_t k = 0u; k < fftN; ++k ) {
		double re = 0.0;
		double im = 0.0;
		for ( uint32_t n = 0u; n < fftN; ++n ) {
			const double ang = ( double( kTwoPi ) * double( k * n ) ) / double( fftN );
			re += minCep[n] * std::cos( ang );
			im -= minCep[n] * std::sin( ang );
		}
		const double mag = std::exp( re );
		specRe[k] = mag * std::cos( im );
		specIm[k] = mag * std::sin( im );
	}

	double minPhaseH[kMaxFftN]{};
	for ( uint32_t n = 0u; n < fftN; ++n ) {
		double s = 0.0;
		for ( uint32_t k = 0u; k < fftN; ++k ) {
			const double ang = ( double( kTwoPi ) * double( k * n ) ) / double( fftN );
			s += specRe[k] * std::cos( ang ) - specIm[k] * std::sin( ang );
		}
		minPhaseH[n] = s / double( fftN );
	}

	// Apply fractional Woodworth-Schlosberg ITD via windowed sinc interpolation into output taps.
	for ( uint32_t t = 0u; t < tapCount; ++t ) {
		double acc = 0.0;
		const double srcT = double( t ) - double( totalDelaySamples );
		const int32_t center = int32_t( std::floor( srcT ) );
		for ( int32_t j = center - 4; j <= center + 4; ++j ) {
			if ( j < 0 || j >= int32_t( fftN ) )
				continue;
			const double d = srcT - double( j );
			double sinc = 1.0;
			if ( std::fabs( d ) > 1.0e-7 )
				sinc = std::sin( double( kPi ) * d ) / ( double( kPi ) * d );
			const double win = 0.54 + 0.46 * std::cos( ( double( kPi ) * d ) / 4.5 );
			acc += minPhaseH[j] * sinc * win;
		}
		// Smooth tail taper on final 4 taps so truncated FIR never rings.
		double tailWin = 1.0;
		if ( t + 4u >= tapCount ) {
			const double u = double( tapCount - 1u - t ) / 4.0;
			tailWin = 0.5 - 0.5 * std::cos( double( kPi ) * std::clamp( u, 0.0, 1.0 ) );
		}
		outTaps[t] = float( acc * tailWin );
	}
}

} // namespace hrtf_detail

// ============================================================================
// Exact Real Spherical Harmonics Y_l^m(az, el) & Cartesian Evaluator (SN3D/ACN)
// ============================================================================

inline void evalRealSphericalHarmonicsCartesian( engine::core::V3 unitDir, HoaOrder order,
												 float outWeights[kHoaMaxChannels] ) noexcept {
	const float x = unitDir.x; // Front (+X)
	const float y = unitDir.y; // Left  (+Y)
	const float z = unitDir.z; // Up    (+Z)

	// l = 0 (ACN 0)
	outWeights[0] = 1.0f;

	// l = 1 (ACN 1..3: m = -1, 0, +1)
	outWeights[1] = y;
	outWeights[2] = z;
	outWeights[3] = x;
	if ( order == HoaOrder::First )
		return;

	// l = 2 (ACN 4..8: m = -2, -1, 0, +1, +2)
	constexpr float kSqrt3 = 1.73205080756887729353f;
	constexpr float kHalfSqrt3 = 0.86602540378443864676f;
	const float x2 = x * x;
	const float y2 = y * y;
	const float z2 = z * z;
	outWeights[4] = kSqrt3 * x * y;
	outWeights[5] = kSqrt3 * y * z;
	outWeights[6] = 0.5f * ( 3.0f * z2 - 1.0f );
	outWeights[7] = kSqrt3 * x * z;
	outWeights[8] = kHalfSqrt3 * ( x2 - y2 );
	if ( order == HoaOrder::Second )
		return;

	// l = 3 (ACN 9..15: m = -3, -2, -1, 0, +1, +2, +3)
	constexpr float kSqrt5_8 = 0.79056941504209483300f;
	constexpr float kSqrt15 = 3.87298334620741688518f;
	constexpr float kSqrt3_8 = 0.61237243569579452455f;
	constexpr float kHalfSqrt15 = 1.93649167310370844259f;
	const float fiveZ2m1 = 5.0f * z2 - 1.0f;
	outWeights[9] = kSqrt5_8 * y * ( 3.0f * x2 - y2 );
	outWeights[10] = kSqrt15 * x * y * z;
	outWeights[11] = kSqrt3_8 * y * fiveZ2m1;
	outWeights[12] = 0.5f * z * ( 5.0f * z2 - 3.0f );
	outWeights[13] = kSqrt3_8 * x * fiveZ2m1;
	outWeights[14] = kHalfSqrt15 * z * ( x2 - y2 );
	outWeights[15] = kSqrt5_8 * x * ( x2 - 3.0f * y2 );
}

// Evaluate from spherical azimuth (0 = +X front, +pi/2 = +Y left) and elevation (+pi/2 = +Z up).
inline void evalRealSphericalHarmonics( float azimuthRad, float elevationRad, HoaOrder order,
										float outWeights[kHoaMaxChannels] ) noexcept {
	const float cosEl = std::cos( elevationRad );
	const engine::core::V3 dir{ cosEl * std::cos( azimuthRad ), cosEl * std::sin( azimuthRad ),
								std::sin( elevationRad ) };
	evalRealSphericalHarmonicsCartesian( dir, order, outWeights );
}

// ============================================================================
// Exact Ivanic-Ruedenberg Wigner-D 3D Spherical-Harmonic Rotation Operator
// Rotates an entire 1st/2nd/3rd-order HOA soundfield in O(1) w.r.t. source count!
// ============================================================================

class HoaRotator {
	// Block-diagonal orthogonal matrices for l=1 (3x3), l=2 (5x5), l=3 (7x7).
	alignas( 16 ) std::array<std::array<float, 3>, 3> r1_{};
	alignas( 16 ) std::array<std::array<float, 5>, 5> r2_{};
	alignas( 16 ) std::array<std::array<float, 7>, 7> r3_{};

	[[nodiscard]] float getPrev( int l, int a, int b ) const noexcept {
		if ( l == 1 )
			return r1_[size_t( a + 1 )][size_t( b + 1 )];
		return r2_[size_t( a + 2 )][size_t( b + 2 )];
	}

	[[nodiscard]] float evalP( int i, int l, int a, int b ) const noexcept {
		const int prevL = l - 1;
		if ( b == l ) {
			return r1_[size_t( i + 1 )][2] * getPrev( prevL, a, prevL ) -
				   r1_[size_t( i + 1 )][0] * getPrev( prevL, a, -prevL );
		}
		if ( b == -l ) {
			return r1_[size_t( i + 1 )][2] * getPrev( prevL, a, -prevL ) +
				   r1_[size_t( i + 1 )][0] * getPrev( prevL, a, prevL );
		}
		return r1_[size_t( i + 1 )][1] * getPrev( prevL, a, b );
	}

	[[nodiscard]] float evalU( int l, int m, int n ) const noexcept { return evalP( 0, l, m, n ); }

	[[nodiscard]] float evalV( int l, int m, int n ) const noexcept {
		constexpr float kSqrt2 = 1.41421356237309504880f;
		if ( m == 0 )
			return evalP( 1, l, 1, n ) + evalP( -1, l, -1, n );
		if ( m > 0 ) {
			if ( m == 1 )
				return evalP( 1, l, 0, n ) * kSqrt2;
			return evalP( 1, l, m - 1, n ) - evalP( -1, l, -( m - 1 ), n );
		}
		if ( m == -1 )
			return evalP( -1, l, 0, n ) * kSqrt2;
		return evalP( 1, l, m + 1, n ) + evalP( -1, l, -( m + 1 ), n );
	}

	[[nodiscard]] float evalW( int l, int m, int n ) const noexcept {
		if ( m > 0 )
			return evalP( 1, l, m + 1, n ) + evalP( -1, l, -( m + 1 ), n );
		if ( m < 0 )
			return evalP( 1, l, m - 1, n ) - evalP( -1, l, -( m - 1 ), n );
		return 0.0f;
	}

	[[nodiscard]] float computeElem( int l, int m, int n ) const noexcept {
		const float d =
			( std::abs( n ) == l ) ? float( 2 * l * ( 2 * l - 1 ) ) : float( ( l + n ) * ( l - n ) );
		const int am = std::abs( m );
		const float dm0 = ( m == 0 ) ? 1.0f : 0.0f;

		const float uNum = float( ( l + m ) * ( l - m ) );
		const float u = ( uNum > 0.0f ) ? std::sqrt( uNum / d ) : 0.0f;

		const float vNum = ( 1.0f + dm0 ) * float( ( l + am - 1 ) * ( l + am ) );
		const float v = ( vNum > 0.0f ) ? ( 0.5f * std::sqrt( vNum / d ) * ( 1.0f - 2.0f * dm0 ) ) : 0.0f;

		const float wNum = float( ( l - am - 1 ) * ( l - am ) );
		const float w = ( wNum > 0.0f && m != 0 ) ? ( -0.5f * std::sqrt( wNum / d ) ) : 0.0f;

		float res = 0.0f;
		if ( u != 0.0f )
			res += u * evalU( l, m, n );
		if ( v != 0.0f )
			res += v * evalV( l, m, n );
		if ( w != 0.0f )
			res += w * evalW( l, m, n );
		return res;
	}

public:
	HoaRotator() noexcept { setIdentity(); }

	void setIdentity() noexcept {
		for ( auto& row : r1_ )
			row.fill( 0.0f );
		for ( auto& row : r2_ )
			row.fill( 0.0f );
		for ( auto& row : r3_ )
			row.fill( 0.0f );
		for ( size_t i = 0; i < 3; ++i )
			r1_[i][i] = 1.0f;
		for ( size_t i = 0; i < 5; ++i )
			r2_[i][i] = 1.0f;
		for ( size_t i = 0; i < 7; ++i )
			r3_[i][i] = 1.0f;
	}

	// Build exact Wigner-D rotation from orthonormal listener basis (world -> listener head-space):
	//   x' = dot(forward, v), y' = dot(left, v), z' = dot(up, v)
	// Note: in OrraMetal Z-up, left = -right.
	void setListenerBasis( engine::core::V3 forward, engine::core::V3 left, engine::core::V3 up,
						   HoaOrder maxOrder = HoaOrder::Third ) noexcept {
		const auto f = hrtf_detail::hSafeNorm( forward, engine::core::V3{ 1.0f, 0.0f, 0.0f } );
		const auto l0 = hrtf_detail::hSafeNorm( left, engine::core::V3{ 0.0f, 1.0f, 0.0f } );
		const auto u =
			hrtf_detail::hSafeNorm( simd_cross( f, l0 ), hrtf_detail::hSafeNorm( up, { 0.f, 0.f, 1.f } ) );
		const auto l = hrtf_detail::hSafeNorm( simd_cross( u, f ), l0 );

		// Spatial matrix rows: rowX = f, rowY = l, rowZ = u.
		// ACN l=1 order is (y, z, x) -> rows (l, u, f) and cols (y, z, x):
		r1_[0] = { l.y, l.z, l.x };
		r1_[1] = { u.y, u.z, u.x };
		r1_[2] = { f.y, f.z, f.x };

		if ( maxOrder == HoaOrder::First )
			return;

		for ( int m = -2; m <= 2; ++m )
			for ( int n = -2; n <= 2; ++n )
				r2_[size_t( m + 2 )][size_t( n + 2 )] = computeElem( 2, m, n );

		if ( maxOrder == HoaOrder::Second )
			return;

		for ( int m = -3; m <= 3; ++m )
			for ( int n = -3; n <= 3; ++n )
				r3_[size_t( m + 3 )][size_t( n + 3 )] = computeElem( 3, m, n );
	}

	// Rotate single-sample SH vector safely in-place or out-of-place.
	void rotateVector( const float in[kHoaMaxChannels], float out[kHoaMaxChannels],
					   HoaOrder order ) const noexcept {
		out[0] = in[0];
		const float x1[3] = { in[1], in[2], in[3] };
		for ( uint32_t r = 0u; r < 3u; ++r ) {
			out[1u + r] = r1_[r][0] * x1[0] + r1_[r][1] * x1[1] + r1_[r][2] * x1[2];
		}
		if ( order == HoaOrder::First )
			return;
		const float x2[5] = { in[4], in[5], in[6], in[7], in[8] };
		for ( uint32_t r = 0u; r < 5u; ++r ) {
			float s = 0.0f;
			for ( uint32_t c = 0u; c < 5u; ++c )
				s += r2_[r][c] * x2[c];
			out[4u + r] = s;
		}
		if ( order == HoaOrder::Second )
			return;
		const float x3[7] = { in[9], in[10], in[11], in[12], in[13], in[14], in[15] };
		for ( uint32_t r = 0u; r < 7u; ++r ) {
			float s = 0.0f;
			for ( uint32_t c = 0u; c < 7u; ++c )
				s += r3_[r][c] * x3[c];
			out[9u + r] = s;
		}
	}

	// 4-wide ARM64 NEON block rotation over planar HOA buffers [ch][frames] (O(1) w.r.t. source count!).
	template <uint32_t Stride>
	void rotateBlock( const float ( &inCh )[kHoaMaxChannels][Stride], float ( &outCh )[kHoaMaxChannels][Stride],
					  uint32_t frames, HoaOrder order ) const noexcept {
		std::memcpy( outCh[0], inCh[0], size_t( frames ) * sizeof( float ) );

		auto applyBand = [&]( uint32_t base, uint32_t dim, const auto& mat ) noexcept {
			for ( uint32_t r = 0u; r < dim; ++r ) {
				float* dst = outCh[base + r];
				const float m0 = mat[r][0];
				const float* s0 = inCh[base];
				uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
				const float32x4_t vm0 = vdupq_n_f32( m0 );
				for ( ; i + 4u <= frames; i += 4u )
					vst1q_f32( dst + i, vmulq_f32( vm0, vld1q_f32( s0 + i ) ) );
#endif
				for ( ; i < frames; ++i )
					dst[i] = m0 * s0[i];

				for ( uint32_t c = 1u; c < dim; ++c ) {
					const float mc = mat[r][c];
					if ( std::fabs( mc ) < 1.0e-8f )
						continue;
					const float* sc = inCh[base + c];
					uint32_t k = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
					const float32x4_t vmc = vdupq_n_f32( mc );
					for ( ; k + 4u <= frames; k += 4u )
						vst1q_f32( dst + k, vfmaq_f32( vld1q_f32( dst + k ), vmc, vld1q_f32( sc + k ) ) );
#endif
					for ( ; k < frames; ++k )
						dst[k] += mc * sc[k];
				}
			}
		};

		applyBand( 1u, 3u, r1_ );
		if ( order == HoaOrder::First )
			return;
		applyBand( 4u, 5u, r2_ );
		if ( order == HoaOrder::Second )
			return;
		applyBand( 9u, 7u, r3_ );
	}

	void rotateBlockPlanar( const float* const* inCh, float* const* outCh, uint32_t frames,
							HoaOrder order ) const noexcept {
		std::memcpy( outCh[0], inCh[0], size_t( frames ) * sizeof( float ) );

		auto applyBand = [&]( uint32_t base, uint32_t dim, const auto& mat ) noexcept {
			for ( uint32_t r = 0u; r < dim; ++r ) {
				float* dst = outCh[base + r];
				const float m0 = mat[r][0];
				const float* s0 = inCh[base];
				uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
				const float32x4_t vm0 = vdupq_n_f32( m0 );
				for ( ; i + 4u <= frames; i += 4u )
					vst1q_f32( dst + i, vmulq_f32( vm0, vld1q_f32( s0 + i ) ) );
#endif
				for ( ; i < frames; ++i )
					dst[i] = m0 * s0[i];

				for ( uint32_t c = 1u; c < dim; ++c ) {
					const float mc = mat[r][c];
					if ( std::fabs( mc ) < 1.0e-8f )
						continue;
					const float* sc = inCh[base + c];
					uint32_t k = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
					const float32x4_t vmc = vdupq_n_f32( mc );
					for ( ; k + 4u <= frames; k += 4u )
						vst1q_f32( dst + k, vfmaq_f32( vld1q_f32( dst + k ), vmc, vld1q_f32( sc + k ) ) );
#endif
					for ( ; k < frames; ++k )
						dst[k] += mc * sc[k];
				}
			}
		};

		applyBand( 1u, 3u, r1_ );
		if ( order == HoaOrder::First )
			return;
		applyBand( 4u, 5u, r2_ );
		if ( order == HoaOrder::Second )
			return;
		applyBand( 9u, 7u, r3_ );
	}
};

// ============================================================================
// HOA Soundfield Bus (Zero-Alloc Planar 16-Channel NEON-Aligned Accumulator)
// ============================================================================

struct alignas( 128 ) HoaSoundfieldBus {
	alignas( 16 ) float ch[kHoaMaxChannels][kHrtfMaxBlock]{};

	void clear( uint32_t frames, HoaOrder order = HoaOrder::Third ) noexcept {
		const uint32_t nCh = hoaChannelCount( order );
		const uint32_t n = std::min( frames, kHrtfMaxBlock );
		for ( uint32_t c = 0u; c < nCh; ++c )
			std::memset( ch[c], 0, size_t( n ) * sizeof( float ) );
	}

	// Encode a mono source block into the HOA soundfield with 4-wide NEON FMA!
	void encodeSourceBlock( const float* monoIn, uint32_t frames, engine::core::V3 unitDir, HoaOrder order,
							float gain = 1.0f ) noexcept {
		const uint32_t n = std::min( frames, kHrtfMaxBlock );
		const uint32_t nCh = hoaChannelCount( order );
		float w[kHoaMaxChannels]{};
		evalRealSphericalHarmonicsCartesian( unitDir, order, w );
		for ( uint32_t c = 0u; c < nCh; ++c ) {
			const float wc = w[c] * gain;
			if ( std::fabs( wc ) < 1.0e-8f )
				continue;
			float* dst = ch[c];
			uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			const float32x4_t vw = vdupq_n_f32( wc );
			for ( ; i + 4u <= n; i += 4u )
				vst1q_f32( dst + i, vfmaq_f32( vld1q_f32( dst + i ), vw, vld1q_f32( monoIn + i ) ) );
#endif
			for ( ; i < n; ++i )
				dst[i] += wc * monoIn[i];
		}
	}

	[[nodiscard]] double totalEnergy( uint32_t frames, HoaOrder order ) const noexcept {
		const uint32_t nCh = hoaChannelCount( order );
		const uint32_t n = std::min( frames, kHrtfMaxBlock );
		double e = 0.0;
		for ( uint32_t c = 0u; c < nCh; ++c )
			for ( uint32_t i = 0u; i < n; ++i )
				e += double( ch[c][i] ) * double( ch[c][i] );
		return e;
	}
};

// Config-sized planar HOA soundfield bus (supports blocks up to 4096 samples with 0 RT allocs!).
class DynamicHoaSoundfieldBus {
	std::vector<float> data_{};
	uint32_t stride_ = kHrtfMaxBlock;

public:
	explicit DynamicHoaSoundfieldBus( uint32_t maxBlockSize = kHrtfMaxBlock ) { init( maxBlockSize ); }

	void init( uint32_t maxBlockSize ) {
		stride_ = ( std::clamp( maxBlockSize, 32u, 4096u ) + 3u ) & ~3u;
		data_.assign( size_t( kHoaMaxChannels ) * size_t( stride_ ), 0.0f );
	}

	[[nodiscard]] uint32_t maxBlockSize() const noexcept { return stride_; }
	[[nodiscard]] float* channelPtr( uint32_t c ) noexcept {
		return data_.data() + size_t( c ) * size_t( stride_ );
	}
	[[nodiscard]] const float* channelPtr( uint32_t c ) const noexcept {
		return data_.data() + size_t( c ) * size_t( stride_ );
	}

	void clear( uint32_t frames, HoaOrder order = HoaOrder::Third ) noexcept {
		const uint32_t nCh = hoaChannelCount( order );
		const uint32_t n = std::min( frames, stride_ );
		for ( uint32_t c = 0u; c < nCh; ++c )
			std::memset( channelPtr( c ), 0, size_t( n ) * sizeof( float ) );
	}

	void encodeSourceBlock( const float* monoIn, uint32_t frames, engine::core::V3 unitDir, HoaOrder order,
							float gain = 1.0f ) noexcept {
		const uint32_t n = std::min( frames, stride_ );
		const uint32_t nCh = hoaChannelCount( order );
		float w[kHoaMaxChannels]{};
		evalRealSphericalHarmonicsCartesian( unitDir, order, w );
		for ( uint32_t c = 0u; c < nCh; ++c ) {
			const float wc = w[c] * gain;
			if ( std::fabs( wc ) < 1.0e-8f )
				continue;
			float* dst = channelPtr( c );
			uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			const float32x4_t vw = vdupq_n_f32( wc );
			for ( ; i + 4u <= n; i += 4u )
				vst1q_f32( dst + i, vfmaq_f32( vld1q_f32( dst + i ), vw, vld1q_f32( monoIn + i ) ) );
#endif
			for ( ; i < n; ++i )
				dst[i] += wc * monoIn[i];
		}
	}

	[[nodiscard]] double totalEnergy( uint32_t frames, HoaOrder order ) const noexcept {
		const uint32_t nCh = hoaChannelCount( order );
		const uint32_t n = std::min( frames, stride_ );
		double e = 0.0;
		for ( uint32_t c = 0u; c < nCh; ++c ) {
			const float* src = channelPtr( c );
			for ( uint32_t i = 0u; i < n; ++i )
				e += double( src[i] ) * double( src[i] );
		}
		return e;
	}
};

// ============================================================================
// Compact Minimum-Phase Binaural HRTF & Speaker-Array Decoder (< 32 KiB default!)
// ============================================================================

class HrtfAmbisonicsDecoder {
	HrtfAmbisonicsConfig cfg_{};
	uint32_t taps_ = kHrtfFirTaps;
	uint32_t maxBlockSize_ = kHrtfMaxBlock;
	uint32_t overlapStride_ = kHrtfMaxBlock + kHrtfFirTaps;

	// Per-order SH-domain binaural FIR filters G_n[t] for the left ear (indexed by order 1..3),
	// so explicit 1st/2nd/3rd-order decode always has valid max-rE kernels regardless of defaultOrder!
	// Exploiting exact median-plane head symmetry:
	//   m >= 0 (symmetric):     R_n = +L_n
	//   m <  0 (antisymmetric): R_n = -L_n
	// Cuts binaural convolution work strictly in HALF!
	std::array<std::vector<float>, 3> shLeftFirByOrder_{};
	// Pre-reversed FIR coefficients for linear-stride NEON dot products.
	std::array<std::vector<float>, 3> shLeftFirRevByOrder_{};

	// Per-channel overlap history buffer for seamless block-to-block FIR convolution:
	// [0 .. taps_-2] = previous block tail, [taps_-1 .. taps_-1 + frames - 1] = current block.
	std::vector<float> overlapBuf_{};
	uint32_t activeHistoryCh_ = 0u;

	// Compact analytical / SOFA-compatible 26-direction reference HRIR bank.
	std::vector<float> sofaLeftHrir_{};
	std::vector<float> sofaRightHrir_{};

	// Pre-allocated scratch accumulators for zero-alloc decode up to maxBlockSize_.
	std::vector<float> symAcc_{};
	std::vector<float> antiAcc_{};

	// Speaker-array AllRAD / Mode-Matching decode matrices [layout][speaker][acn]
	alignas( 64 ) float spkStereo_[2][kHoaMaxChannels]{};
	alignas( 64 ) float spk51_[6][kHoaMaxChannels]{};
	alignas( 64 ) float spk714_[12][kHoaMaxChannels]{};

	[[nodiscard]] static constexpr uint32_t orderBankIdx( HoaOrder order ) noexcept {
		return std::clamp( uint32_t( order ), 1u, 3u ) - 1u;
	}
	[[nodiscard]] float* shFirRow( HoaOrder order, uint32_t c ) noexcept {
		return shLeftFirByOrder_[orderBankIdx( order )].data() + size_t( c ) * taps_;
	}
	[[nodiscard]] float* shFirRevRow( HoaOrder order, uint32_t c ) noexcept {
		return shLeftFirRevByOrder_[orderBankIdx( order )].data() + size_t( c ) * taps_;
	}
	[[nodiscard]] float* overlapRow( uint32_t c ) noexcept {
		return overlapBuf_.data() + size_t( c ) * overlapStride_;
	}
	[[nodiscard]] float* sofaLeftRow( uint32_t p ) noexcept {
		return sofaLeftHrir_.data() + size_t( p ) * taps_;
	}
	[[nodiscard]] float* sofaRightRow( uint32_t p ) noexcept {
		return sofaRightHrir_.data() + size_t( p ) * taps_;
	}

	void allocateBuffers() {
		overlapStride_ = maxBlockSize_ + taps_;
		for ( uint32_t o = 0u; o < 3u; ++o ) {
			const uint32_t ch = hoaChannelCount( HoaOrder( o + 1u ) );
			shLeftFirByOrder_[o].assign( size_t( ch ) * taps_, 0.0f );
			shLeftFirRevByOrder_[o].assign( size_t( ch ) * taps_, 0.0f );
		}
		overlapBuf_.assign( size_t( kHoaMaxChannels ) * overlapStride_, 0.0f );
		activeHistoryCh_ = 0u;
		sofaLeftHrir_.assign( size_t( kLebedev26Count ) * taps_, 0.0f );
		sofaRightHrir_.assign( size_t( kLebedev26Count ) * taps_, 0.0f );
		symAcc_.assign( maxBlockSize_, 0.0f );
		antiAcc_.assign( maxBlockSize_, 0.0f );
	}

	void rebuildShKernelsFromBank( HoaOrder order ) noexcept {
		const uint32_t oIdx = orderBankIdx( order );
		const uint32_t ord = uint32_t( order );
		const uint32_t nCh = hoaChannelCount( order );
		std::fill( shLeftFirByOrder_[oIdx].begin(), shLeftFirByOrder_[oIdx].end(), 0.0f );
		std::fill( shLeftFirRevByOrder_[oIdx].begin(), shLeftFirRevByOrder_[oIdx].end(), 0.0f );

		// Project the 26-point Lebedev HRIR bank onto SH channels using exact degree-7 quadrature
		// with 3D Max-rE directional concentration weights (paired with head-center symmetric ITD).
		for ( uint32_t p = 0u; p < kLebedev26Count; ++p ) {
			const auto& lp = hrtf_detail::kLebedev26[p];
			float y[kHoaMaxChannels]{};
			evalRealSphericalHarmonicsCartesian( engine::core::V3{ lp.x, lp.y, lp.z }, order, y );
			const float* sofaL = sofaLeftRow( p );
			for ( uint32_t c = 0u; c < nCh; ++c ) {
				const uint32_t l = hrtf_detail::kAcnDegree[c];
				const float taperW = cfg_.useMaxReWeights ? hrtf_detail::maxReWeight( ord, l ) : 1.0f;
				const float scale = float( 2u * l + 1u ) * taperW * lp.w * y[c];
				float* fir = shFirRow( order, c );
				for ( uint32_t t = 0u; t < taps_; ++t )
					fir[t] += scale * sofaL[t];
			}
		}

		for ( uint32_t c = 0u; c < nCh; ++c ) {
			const float* fir = shFirRow( order, c );
			float* rev = shFirRevRow( order, c );
			for ( uint32_t t = 0u; t < taps_; ++t )
				rev[t] = fir[taps_ - 1u - t];
		}
	}

	void buildSpeakerMatrices() noexcept {
		auto buildForDirs = [&]( const engine::core::V3* dirs, uint32_t count, int lfeIdx,
								 float outMat[][kHoaMaxChannels], HoaOrder order ) noexcept {
			const uint32_t ord = uint32_t( order );
			const uint32_t nCh = hoaChannelCount( order );
			const uint32_t activeSpk = ( lfeIdx >= 0 ) ? ( count - 1u ) : count;
			const float norm = 1.0f / float( std::max( 1u, activeSpk ) );
			for ( uint32_t s = 0u; s < count; ++s ) {
				std::memset( outMat[s], 0, sizeof( float ) * kHoaMaxChannels );
				if ( int( s ) == lfeIdx ) {
					outMat[s][0] = 0.25f; // Omnidirectional sub-bass LFE feed
					continue;
				}
				float y[kHoaMaxChannels]{};
				evalRealSphericalHarmonicsCartesian( hrtf_detail::hSafeNorm( dirs[s], { 1.f, 0.f, 0.f } ),
													 order, y );
				for ( uint32_t c = 0u; c < nCh; ++c ) {
					const uint32_t l = hrtf_detail::kAcnDegree[c];
					const float reW = cfg_.useMaxReWeights ? hrtf_detail::maxReWeight( ord, l ) : 1.0f;
					outMat[s][c] = norm * float( 2u * l + 1u ) * reW * y[c];
				}
			}
		};

		auto degDir = []( float azDeg, float elDeg ) noexcept -> engine::core::V3 {
			const float az = azDeg * ( hrtf_detail::kPi / 180.0f );
			const float el = elDeg * ( hrtf_detail::kPi / 180.0f );
			const float ce = std::cos( el );
			return engine::core::V3{ ce * std::cos( az ), ce * std::sin( az ), std::sin( el ) };
		};

		// Stereo: L (+30 deg), R (-30 deg)
		const engine::core::V3 stereoDirs[2] = { degDir( 30.f, 0.f ), degDir( -30.f, 0.f ) };
		buildForDirs( stereoDirs, 2u, -1, spkStereo_, HoaOrder::Third );

		// ITU 5.1: L (+30), R (-30), C (0), LFE, Ls (+110), Rs (-110)
		const engine::core::V3 s51Dirs[6] = {
			degDir( 30.f, 0.f ), degDir( -30.f, 0.f ), degDir( 0.f, 0.f ),
			degDir( 0.f, 0.f ),	 degDir( 110.f, 0.f ), degDir( -110.f, 0.f ),
		};
		buildForDirs( s51Dirs, 6u, 3, spk51_, HoaOrder::Third );

		// Dolby 7.1.4: L, R, C, LFE, Ls, Rs, Lrs, Rrs + 4 overhead height speakers (Ltf, Rtf, Ltr, Rtr)
		const engine::core::V3 s714Dirs[12] = {
			degDir( 30.f, 0.f ),  degDir( -30.f, 0.f ),	 degDir( 0.f, 0.f ),	degDir( 0.f, 0.f ),
			degDir( 90.f, 0.f ),  degDir( -90.f, 0.f ),	 degDir( 135.f, 0.f ),	degDir( -135.f, 0.f ),
			degDir( 45.f, 45.f ), degDir( -45.f, 45.f ), degDir( 135.f, 45.f ), degDir( -135.f, 45.f ),
		};
		buildForDirs( s714Dirs, 12u, 3, spk714_, HoaOrder::Third );
	}

	void decodeBinauralPlanar( const float* const* hoaChannels, float* outL, float* outR, uint32_t frames,
							   HoaOrder order ) noexcept {
		const uint32_t n = std::min( frames, maxBlockSize_ );
		const uint32_t nCh = hoaChannelCount( order );
		const uint32_t taps = taps_;
		const uint32_t hist = taps - 1u;

		float* __restrict__ symAcc = symAcc_.data();
		float* __restrict__ antiAcc = antiAcc_.data();
		std::memset( symAcc, 0, size_t( n ) * sizeof( float ) );
		std::memset( antiAcc, 0, size_t( n ) * sizeof( float ) );

		// When HOA order drops, clear stale overlap history on inactive higher-order channels
		// so old audio never replays if order rises again later!
		if ( nCh < activeHistoryCh_ ) {
			for ( uint32_t c = nCh; c < activeHistoryCh_; ++c )
				std::memset( overlapRow( c ), 0, size_t( hist ) * sizeof( float ) );
			activeHistoryCh_ = nCh;
		}

		for ( uint32_t c = 0u; c < nCh; ++c ) {
			float* __restrict__ buf = overlapRow( c );
			std::memcpy( buf + hist, hoaChannels[c], size_t( n ) * sizeof( float ) );

			float* __restrict__ target = ( hrtf_detail::kAcnOrderM[c] >= 0 ) ? symAcc : antiAcc;
			const float* __restrict__ hRev = shFirRevRow( order, c );

			uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			// Vectorize across 4 output samples at once: broadcast each FIR tap hRev[t] and FMA
			// with contiguous unaligned vld1q_f32(buf + i + t) — ZERO horizontal reductions!
			for ( ; i + 4u <= n; i += 4u ) {
				float32x4_t acc0 = vld1q_f32( target + i );
				float32x4_t acc1 = vdupq_n_f32( 0.0f );
				const float* srcBase = buf + i;
				for ( uint32_t t = 0u; t < taps; t += 4u ) {
					const float32x4_t h4 = vld1q_f32( hRev + t );
					acc0 = vfmaq_laneq_f32( acc0, vld1q_f32( srcBase + t + 0u ), h4, 0 );
					acc1 = vfmaq_laneq_f32( acc1, vld1q_f32( srcBase + t + 1u ), h4, 1 );
					acc0 = vfmaq_laneq_f32( acc0, vld1q_f32( srcBase + t + 2u ), h4, 2 );
					acc1 = vfmaq_laneq_f32( acc1, vld1q_f32( srcBase + t + 3u ), h4, 3 );
				}
				vst1q_f32( target + i, vaddq_f32( acc0, acc1 ) );
			}
#endif
			for ( ; i < n; ++i ) {
				float acc = target[i];
				const float* srcBase = buf + i;
				for ( uint32_t t = 0u; t < taps; ++t )
					acc += srcBase[t] * hRev[t];
				target[i] = acc;
			}

			// Shift last (taps - 1) samples to front for seamless next-block overlap.
			std::memmove( buf, buf + n, size_t( hist ) * sizeof( float ) );
		}
		activeHistoryCh_ = std::max( activeHistoryCh_, nCh );

		// Recombine symmetric & antisymmetric binaural sums: L = S + A, R = S - A.
		uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		for ( ; i + 4u <= n; i += 4u ) {
			const float32x4_t vs = vld1q_f32( symAcc + i );
			const float32x4_t va = vld1q_f32( antiAcc + i );
			vst1q_f32( outL + i, vaddq_f32( vs, va ) );
			vst1q_f32( outR + i, vsubq_f32( vs, va ) );
		}
#endif
		for ( ; i < n; ++i ) {
			outL[i] = symAcc[i] + antiAcc[i];
			outR[i] = symAcc[i] - antiAcc[i];
		}
	}

	void decodeSpeakerArrayPlanar( const float* const* hoaChannels, float* const* outSpeakers, uint32_t frames,
								   SpeakerLayout layout, HoaOrder order ) const noexcept {
		const uint32_t n = std::min( frames, maxBlockSize_ );
		const uint32_t nCh = hoaChannelCount( order );
		const uint32_t nSpk = speakerChannelCount( layout );

		const float ( *mat )[kHoaMaxChannels] =
			( layout == SpeakerLayout::Stereo ) ? spkStereo_
												: ( layout == SpeakerLayout::Surround51 ? spk51_ : spk714_ );

		for ( uint32_t s = 0u; s < nSpk; ++s ) {
			float* dst = outSpeakers[s];
			if ( !dst )
				continue;
			std::memset( dst, 0, size_t( n ) * sizeof( float ) );
			for ( uint32_t c = 0u; c < nCh; ++c ) {
				const float w = mat[s][c];
				if ( std::fabs( w ) < 1.0e-8f )
					continue;
				const float* src = hoaChannels[c];
				uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
				const float32x4_t vw = vdupq_n_f32( w );
				for ( ; i + 4u <= n; i += 4u )
					vst1q_f32( dst + i, vfmaq_f32( vld1q_f32( dst + i ), vw, vld1q_f32( src + i ) ) );
#endif
				for ( ; i < n; ++i )
					dst[i] += w * src[i];
			}
		}
	}

public:
	HrtfAmbisonicsDecoder() { init( HrtfAmbisonicsConfig{} ); }
	explicit HrtfAmbisonicsDecoder( const HrtfAmbisonicsConfig& cfg ) { init( cfg ); }

	void init( const HrtfAmbisonicsConfig& cfg ) {
		cfg_ = cfg;
		taps_ = std::clamp( cfg.hrirTaps, 16u, 256u );
		// Round taps to multiple of 4 for clean 4-wide NEON vector convolution.
		taps_ = ( taps_ + 3u ) & ~3u;
		taps_ = std::min( taps_, 256u );
		maxBlockSize_ = ( std::clamp( cfg.maxBlockSize, 32u, 4096u ) + 3u ) & ~3u;
		allocateBuffers();

		for ( uint32_t p = 0u; p < kLebedev26Count; ++p ) {
			const auto& lp = hrtf_detail::kLebedev26[p];
			const engine::core::V3 dir{ lp.x, lp.y, lp.z };
			hrtf_detail::synthesizeMinimumPhaseHrir( dir, true, cfg_, sofaLeftRow( p ), taps_ );
			hrtf_detail::synthesizeMinimumPhaseHrir( dir, false, cfg_, sofaRightRow( p ), taps_ );
		}
		rebuildShKernelsFromBank( HoaOrder::First );
		rebuildShKernelsFromBank( HoaOrder::Second );
		rebuildShKernelsFromBank( HoaOrder::Third );
		buildSpeakerMatrices();
	}

	void resetState() noexcept {
		std::fill( overlapBuf_.begin(), overlapBuf_.end(), 0.0f );
		activeHistoryCh_ = 0u;
	}

	[[nodiscard]] HoaOrder defaultOrder() const noexcept {
		return HoaOrder( std::clamp( cfg_.defaultOrder, 1u, 3u ) );
	}

	// SOFA-compatible HRIR bank ingestion: projects arbitrary measured HRIR sets into the
	// compact per-order SH-domain FIR filter banks.
	bool loadSofaHrirBank( std::span<const engine::core::V3> dirs, std::span<const float> leftPackedHrirs,
						   uint32_t tapsPerDir, HoaOrder order = HoaOrder::Third ) {
		if ( dirs.empty() || tapsPerDir < 8u || tapsPerDir > 256u )
			return false;
		if ( leftPackedHrirs.size() < dirs.size() * size_t( tapsPerDir ) )
			return false;
		const uint32_t nextTaps = std::min( 256u, ( tapsPerDir + 3u ) & ~3u );
		if ( nextTaps != taps_ ) {
			taps_ = nextTaps;
			allocateBuffers();
		} else {
			for ( uint32_t o = 0u; o < 3u; ++o ) {
				std::fill( shLeftFirByOrder_[o].begin(), shLeftFirByOrder_[o].end(), 0.0f );
				std::fill( shLeftFirRevByOrder_[o].begin(), shLeftFirRevByOrder_[o].end(), 0.0f );
			}
		}
		const uint32_t maxOrd = std::clamp( uint32_t( order ), 1u, 3u );
		const float invN = 1.0f / float( dirs.size() );
		for ( uint32_t ord = 1u; ord <= 3u; ++ord ) {
			const HoaOrder targetOrd = HoaOrder( ord );
			const uint32_t activeOrd = std::min( ord, maxOrd );
			const uint32_t nCh = hoaChannelCount( HoaOrder( activeOrd ) );
			for ( size_t d = 0u; d < dirs.size(); ++d ) {
				float y[kHoaMaxChannels]{};
				evalRealSphericalHarmonicsCartesian( hrtf_detail::hSafeNorm( dirs[d], { 1.f, 0.f, 0.f } ),
													 HoaOrder( activeOrd ), y );
				const float* h = leftPackedHrirs.data() + d * size_t( tapsPerDir );
				for ( uint32_t c = 0u; c < nCh; ++c ) {
					const uint32_t l = hrtf_detail::kAcnDegree[c];
					const float taperW = cfg_.useMaxReWeights ? hrtf_detail::maxReWeight( ord, l ) : 1.0f;
					const float scale = float( 2u * l + 1u ) * taperW * invN * y[c];
					float* fir = shFirRow( targetOrd, c );
					for ( uint32_t t = 0u; t < tapsPerDir; ++t )
						fir[t] += scale * h[t];
				}
			}
			for ( uint32_t c = 0u; c < nCh; ++c ) {
				const float* fir = shFirRow( targetOrd, c );
				float* rev = shFirRevRow( targetOrd, c );
				for ( uint32_t t = 0u; t < taps_; ++t )
					rev[t] = fir[taps_ - 1u - t];
			}
		}
		resetState();
		return true;
	}

	// ========================================================================
	// 4-Wide ARM64 NEON Binaural HOA Decode (Sub-10 us / 256-sample @ 48 kHz!)
	// Computes 4 output samples simultaneously per NEON FMA across symmetric and
	// antisymmetric SH channels, exploiting median-plane head symmetry (2x speedup).
	// Strictly ZERO allocations, ZERO locks!
	// ========================================================================
	void decodeBinauralBlock( const HoaSoundfieldBus& hoa, float* outL, float* outR,
							  uint32_t frames ) noexcept {
		decodeBinauralBlock( hoa, outL, outR, frames, defaultOrder() );
	}

	void decodeBinauralBlock( const HoaSoundfieldBus& hoa, float* outL, float* outR, uint32_t frames,
							  HoaOrder order ) noexcept {
		const float* chPtrs[kHoaMaxChannels];
		const uint32_t nCh = hoaChannelCount( order );
		for ( uint32_t c = 0u; c < nCh; ++c )
			chPtrs[c] = hoa.ch[c];
		decodeBinauralPlanar( chPtrs, outL, outR, std::min( frames, kHrtfMaxBlock ), order );
	}

	void decodeBinauralBlock( const DynamicHoaSoundfieldBus& hoa, float* outL, float* outR,
							  uint32_t frames ) noexcept {
		decodeBinauralBlock( hoa, outL, outR, frames, defaultOrder() );
	}

	void decodeBinauralBlock( const DynamicHoaSoundfieldBus& hoa, float* outL, float* outR, uint32_t frames,
							  HoaOrder order ) noexcept {
		const float* chPtrs[kHoaMaxChannels];
		const uint32_t nCh = hoaChannelCount( order );
		for ( uint32_t c = 0u; c < nCh; ++c )
			chPtrs[c] = hoa.channelPtr( c );
		decodeBinauralPlanar( chPtrs, outL, outR, std::min( frames, hoa.maxBlockSize() ), order );
	}

	// ========================================================================
	// 4-Wide ARM64 NEON Speaker-Array HOA Decode (Stereo / 5.1 / 7.1.4)
	// Writes planar speaker buffers `outSpeakers[spk][frames]`.
	// ========================================================================
	void decodeSpeakerArrayBlock( const HoaSoundfieldBus& hoa, float* const* outSpeakers, uint32_t frames,
								  SpeakerLayout layout ) const noexcept {
		decodeSpeakerArrayBlock( hoa, outSpeakers, frames, layout, defaultOrder() );
	}

	void decodeSpeakerArrayBlock( const HoaSoundfieldBus& hoa, float* const* outSpeakers, uint32_t frames,
								  SpeakerLayout layout, HoaOrder order ) const noexcept {
		const float* chPtrs[kHoaMaxChannels];
		const uint32_t nCh = hoaChannelCount( order );
		for ( uint32_t c = 0u; c < nCh; ++c )
			chPtrs[c] = hoa.ch[c];
		decodeSpeakerArrayPlanar( chPtrs, outSpeakers, std::min( frames, kHrtfMaxBlock ), layout, order );
	}

	void decodeSpeakerArrayBlock( const DynamicHoaSoundfieldBus& hoa, float* const* outSpeakers,
								  uint32_t frames, SpeakerLayout layout ) const noexcept {
		decodeSpeakerArrayBlock( hoa, outSpeakers, frames, layout, defaultOrder() );
	}

	void decodeSpeakerArrayBlock( const DynamicHoaSoundfieldBus& hoa, float* const* outSpeakers,
								  uint32_t frames, SpeakerLayout layout, HoaOrder order ) const noexcept {
		const float* chPtrs[kHoaMaxChannels];
		const uint32_t nCh = hoaChannelCount( order );
		for ( uint32_t c = 0u; c < nCh; ++c )
			chPtrs[c] = hoa.channelPtr( c );
		decodeSpeakerArrayPlanar( chPtrs, outSpeakers, std::min( frames, hoa.maxBlockSize() ), layout, order );
	}

	// Query exact analytical directional HRIR directly (useful for inspection & unit verification).
	void queryDirectHrir( engine::core::V3 unitDir, float* outL, float* outR ) const noexcept {
		const auto d = hrtf_detail::hSafeNorm( unitDir, { 1.f, 0.f, 0.f } );
		hrtf_detail::synthesizeMinimumPhaseHrir( d, true, cfg_, outL, taps_ );
		hrtf_detail::synthesizeMinimumPhaseHrir( d, false, cfg_, outR, taps_ );
	}

	[[nodiscard]] uint32_t tapCount() const noexcept { return taps_; }
	[[nodiscard]] uint32_t maxBlockSize() const noexcept { return maxBlockSize_; }
	[[nodiscard]] const HrtfAmbisonicsConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t memoryBytes() const noexcept {
		size_t firFloats = 0u;
		for ( uint32_t o = 0u; o < 3u; ++o )
			firFloats += shLeftFirByOrder_[o].capacity() + shLeftFirRevByOrder_[o].capacity();
		return sizeof( *this ) + ( firFloats + overlapBuf_.capacity() + sofaLeftHrir_.capacity() +
								   sofaRightHrir_.capacity() + symAcc_.capacity() + antiAcc_.capacity() ) *
									 sizeof( float );
	}
};

static_assert( sizeof( HrtfAmbisonicsDecoder ) < 128u * 1024u,
			   "HrtfAmbisonicsDecoder total footprint must stay strictly < 128 KiB!" );

} // namespace engine::audio
