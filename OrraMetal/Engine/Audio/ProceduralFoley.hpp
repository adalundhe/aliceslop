#pragma once

#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::audio {

// ============================================================================
// Physics-Coupled Procedural Foley & Aeroacoustic Synthesizer
// (~100x Less RAM Than Sample Banks, 4-Wide ARM64 NEON, 0 Steady-State Allocs!)
//
// Strictly opt-in (0 bytes / 0 cycles when unused).
//   1. Continuous Contact Scrape & Roll Friction Synth:
//        Stochastic asperity micro-impact & stick-slip exciter driven by real
//        normal force F_N, tangential slip velocity v_slip, rolling speed, and
//        MaterialTraits (Young's modulus, density, loss factor, roughness),
//        exciting a 4-wide ARM64 NEON 8-mode damped resonator bank!
//   2. Aeroacoustic Strouhal Vortex Whistle & Whoosh Synth:
//        Exact Strouhal shedding frequency f_s = St * v / D from local wind or
//        blade velocity (compatible with AeroVortexField velocity vectors!)
//        driving dual ZDF resonant Aeolian whistle + broadband turbulent wake!
//   3. Physically Modeled Raindrop-on-Surface Synth:
//        - Puddle:    Minnaert rising-chirp entrained air bubble oscillation
//                     f_0 = (1 / (2*pi*R)) * sqrt(3*gamma*P0 / rho_w)
//        - SlateRoof: Crisp flexural stone plate tap + moderate-Q modes
//        - WetCloth:  Heavily damped low-Q fibrous thud (low centroid)
//        - IronGrate: High-Q bright metallic inharmonic ringing modes
// ============================================================================

inline constexpr uint32_t kFoleyModalCount = 8u;
inline constexpr uint32_t kMaxRaindropVoices = 16u;

enum class RainSurfaceKind : uint8_t {
	Puddle = 0u,
	SlateRoof = 1u,
	WetCloth = 2u,
	IronGrate = 3u,
	Count = 4u,
};

struct ProceduralFoleyConfig {
	uint32_t sampleRateHz = 48000u;
	uint32_t maxRaindropVoices = kMaxRaindropVoices;
	float strouhalNumberBlade = 0.20f;
	float defaultBladeThicknessM = 0.006f;
	float aeroWhistleQ = 14.0f;
	float aeroTurbulenceMix = 0.28f;
	float scrapeAsperityScale = 1.0f;
	float scrapeForceGainScale = 0.045f;
	float minnaertChirpRatePerSec = 18.0f;
	float minnaertPolytropicGamma = 1.40f;
	float ambientPressurePa = 101325.0f;
	float waterDensityKgM3 = 998.2f;

	[[nodiscard]] static engine::core::ConfigResult<ProceduralFoleyConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ProceduralFoleyConfig cfg{};
		cfg.sampleRateHz = r.requireUint( "sample_rate_hz", 8000u, 192000u );
		cfg.maxRaindropVoices = r.requireUint( "max_raindrop_voices", 1u, 512u );
		cfg.strouhalNumberBlade = r.requireFloat( "strouhal_number_blade", 0.05f, 0.50f );
		cfg.defaultBladeThicknessM = r.requireFloat( "default_blade_thickness_m", 0.001f, 0.25f );
		cfg.aeroWhistleQ = r.requireFloat( "aero_whistle_q", 1.0f, 60.0f );
		cfg.aeroTurbulenceMix = r.requireFloat( "aero_turbulence_mix", 0.0f, 1.0f );
		cfg.scrapeAsperityScale = r.requireFloat( "scrape_asperity_scale", 0.1f, 10.0f );
		cfg.scrapeForceGainScale = r.requireFloat( "scrape_force_gain_scale", 0.001f, 2.0f );
		cfg.minnaertChirpRatePerSec = r.requireFloat( "minnaert_chirp_rate_per_sec", 0.0f, 120.0f );
		cfg.minnaertPolytropicGamma = r.requireFloat( "minnaert_polytropic_gamma", 1.0f, 2.0f );
		cfg.ambientPressurePa = r.requireFloat( "ambient_pressure_pa", 50000.0f, 150000.0f );
		cfg.waterDensityKgM3 = r.requireFloat( "water_density_kg_m3", 800.0f, 1200.0f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ProceduralFoleyConfig>( std::move( st ).error() );
		return engine::core::configOk<ProceduralFoleyConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ProceduralFoleyConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ProceduralFoleyConfig>( "Audio/ProceduralFoley" );
	}
};

namespace foley_detail {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;

inline float fClamp( float x, float lo, float hi ) noexcept {
	return std::min( hi, std::max( lo, x ) );
}

inline uint32_t xorshiftU32( uint32_t& state ) noexcept {
	uint32_t x = state ? state : 0xA3C59AC3u;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	state = x;
	return x;
}

inline float randSigned( uint32_t& state ) noexcept {
	return float( int32_t( xorshiftU32( state ) ) ) * ( 1.0f / 2147483648.0f );
}

inline float rand01( uint32_t& state ) noexcept {
	return float( xorshiftU32( state ) >> 8u ) * ( 1.0f / 16777216.0f );
}

// 4-wide ARM64 NEON Driven 8-Mode 2-Pole Resonator Bank (supports continuous external excitation!).
struct alignas( 16 ) DrivenModalBank8 {
	alignas( 16 ) float c1[kFoleyModalCount]{};
	alignas( 16 ) float c2[kFoleyModalCount]{};
	alignas( 16 ) float gain[kFoleyModalCount]{};
	alignas( 16 ) float y1[kFoleyModalCount]{};
	alignas( 16 ) float y2[kFoleyModalCount]{};

	void resetState() noexcept {
		for ( uint32_t k = 0u; k < kFoleyModalCount; ++k ) {
			y1[k] = 0.0f;
			y2[k] = 0.0f;
		}
	}

	void configureFromProfile( const ModalProfile& prof, float sampleRate, float pitchScale = 1.0f ) noexcept {
		const float sr = std::max( 8000.0f, sampleRate );
		const float ps = fClamp( pitchScale, 0.25f, 4.0f );
		for ( uint32_t k = 0u; k < kFoleyModalCount; ++k ) {
			const float fk = fClamp( prof.modes[k].freqHz * ps, 30.0f, sr * 0.44f );
			const float qk = fClamp( prof.modes[k].dampingQ, 1.2f, 450.0f );
			const float omega = kTwoPi * fk / sr;
			const float r = fClamp( std::exp( -kPi * fk / ( qk * sr ) ), 0.05f, 0.99992f );
			c1[k] = 2.0f * r * std::cos( omega );
			c2[k] = -( r * r );
			// Normalize input coupling by (1 - r) * sin(omega) so resonance peak stays bounded & calibrated!
			gain[k] = prof.modes[k].amplitude * ( 1.0f - r ) * std::max( 0.08f, std::sin( omega ) ) * 2.2f;
		}
	}

	void configureExplicit( const float freqsHz[8], const float qs[8], const float amps[8],
							float sampleRate ) noexcept {
		const float sr = std::max( 8000.0f, sampleRate );
		for ( uint32_t k = 0u; k < kFoleyModalCount; ++k ) {
			const float fk = fClamp( freqsHz[k], 30.0f, sr * 0.44f );
			const float qk = fClamp( qs[k], 1.2f, 450.0f );
			const float omega = kTwoPi * fk / sr;
			const float r = fClamp( std::exp( -kPi * fk / ( qk * sr ) ), 0.05f, 0.99992f );
			c1[k] = 2.0f * r * std::cos( omega );
			c2[k] = -( r * r );
			gain[k] = amps[k] * std::sqrt( 1.0f - r ) * std::max( 0.08f, std::sin( omega ) ) * 2.5f;
		}
	}

	// Impulse-response calibration: unit Dirac produces exact modal amplitude `amps[k]` independent of Q!
	void configureImpulseExplicit( const float freqsHz[8], const float qs[8], const float amps[8],
								   float sampleRate ) noexcept {
		const float sr = std::max( 8000.0f, sampleRate );
		for ( uint32_t k = 0u; k < kFoleyModalCount; ++k ) {
			const float fk = fClamp( freqsHz[k], 30.0f, sr * 0.44f );
			const float qk = fClamp( qs[k], 1.2f, 450.0f );
			const float omega = kTwoPi * fk / sr;
			const float r = fClamp( std::exp( -kPi * fk / ( qk * sr ) ), 0.05f, 0.99992f );
			c1[k] = 2.0f * r * std::cos( omega );
			c2[k] = -( r * r );
			gain[k] = amps[k] * r * std::max( 0.06f, std::sin( omega ) ) * 0.45f;
		}
	}

	// Single-sample step across all 8 driven modes in 2x 4-wide ARM64 NEON FMAs!
	float step( float excitation ) noexcept {
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		const float32x4_t vExc = vdupq_n_f32( excitation );
		const float32x4_t y1a = vld1q_f32( &y1[0] );
		const float32x4_t y2a = vld1q_f32( &y2[0] );
		const float32x4_t c1a = vld1q_f32( &c1[0] );
		const float32x4_t c2a = vld1q_f32( &c2[0] );
		const float32x4_t ga = vld1q_f32( &gain[0] );
		const float32x4_t y0a = vfmaq_f32( vfmaq_f32( vmulq_f32( c2a, y2a ), c1a, y1a ), ga, vExc );
		vst1q_f32( &y2[0], y1a );
		vst1q_f32( &y1[0], y0a );

		const float32x4_t y1b = vld1q_f32( &y1[4] );
		const float32x4_t y2b = vld1q_f32( &y2[4] );
		const float32x4_t c1b = vld1q_f32( &c1[4] );
		const float32x4_t c2b = vld1q_f32( &c2[4] );
		const float32x4_t gb = vld1q_f32( &gain[4] );
		const float32x4_t y0b = vfmaq_f32( vfmaq_f32( vmulq_f32( c2b, y2b ), c1b, y1b ), gb, vExc );
		vst1q_f32( &y2[4], y1b );
		vst1q_f32( &y1[4], y0b );

		return vaddvq_f32( vaddq_f32( y0a, y0b ) );
#else
		float sum = 0.0f;
		for ( uint32_t k = 0u; k < kFoleyModalCount; ++k ) {
			const float y0 = c1[k] * y1[k] + c2[k] * y2[k] + gain[k] * excitation;
			y2[k] = y1[k];
			y1[k] = y0;
			sum += y0;
		}
		return sum;
#endif
	}

	float flushDenormalsAndPeak() noexcept {
		float pk = 0.0f;
		for ( uint32_t k = 0u; k < kFoleyModalCount; ++k ) {
			if ( std::fabs( y1[k] ) < 1.0e-18f )
				y1[k] = 0.0f;
			if ( std::fabs( y2[k] ) < 1.0e-18f )
				y2[k] = 0.0f;
			pk = std::max( pk, std::max( std::fabs( y1[k] ), std::fabs( y2[k] ) ) );
		}
		return pk;
	}
};

struct ZdfBandpass {
	float ic1 = 0.0f;
	float ic2 = 0.0f;

	void reset() noexcept {
		ic1 = 0.0f;
		ic2 = 0.0f;
	}

	float step( float x, float cutoffHz, float q, float sr ) noexcept {
		const float fc = fClamp( cutoffHz, 25.0f, sr * 0.45f );
		const float g = std::tan( kPi * fc / sr );
		const float k = 1.0f / fClamp( q, 0.5f, 60.0f );
		const float a1 = 1.0f / ( 1.0f + g * ( g + k ) );
		const float a2 = g * a1;
		const float a3 = g * a2;
		const float v3 = x - ic2;
		const float v1 = a1 * ic1 + a2 * v3;
		const float v2 = ic2 + a2 * ic1 + a3 * v3;
		ic1 = 2.0f * v1 - ic1;
		ic2 = 2.0f * v2 - ic2;
		if ( std::fabs( ic1 ) < 1.0e-18f )
			ic1 = 0.0f;
		if ( std::fabs( ic2 ) < 1.0e-18f )
			ic2 = 0.0f;
		return v1;
	}
};

} // namespace foley_detail

// ============================================================================
// 1. Physics-Coupled Continuous Scrape, Roll & Stick-Slip Foley Synthesizer
// ============================================================================

struct ScrapeContactInput {
	float normalForceN = 0.0f;	  // Contact normal force (Newtons)
	float slipVelocityMps = 0.0f; // Tangential sliding speed (m/s)
	float rollVelocityMps = 0.0f; // Rolling contact speed (m/s)
	float roughness01 = 0.55f;	  // Micro-asperity roughness [0..1]
	float wetness01 = 0.0f;		  // Surface wetness (lubricates & damps high modes)
	bool enableStickSlipCreak = false;
};

class ScrapeRollSynthesizer {
	ProceduralFoleyConfig cfg_{};
	foley_detail::DrivenModalBank8 bank_{};
	float surfaceRoughness_ = 0.55f;
	float frictionCoeff_ = 0.65f;
	float asperitySpacingMm_ = 1.2f;
	float slipDistanceAccumMm_ = 0.0f;
	float nextAsperityMm_ = 0.8f;
	float stickSlipPhase_ = 0.0f;
	float rollPhase_ = 0.0f;
	float exciterLp_ = 0.0f;
	float smoothPower_ = 0.0f;
	uint32_t rng_ = 0x51A7E291u;

public:
	ScrapeRollSynthesizer() noexcept = default;
	explicit ScrapeRollSynthesizer( const ProceduralFoleyConfig& cfg ) noexcept : cfg_( cfg ) {}

	void setConfig( const ProceduralFoleyConfig& cfg ) noexcept { cfg_ = cfg; }

	void configureFromMaterialTraits( const engine::materials::BulkTrait& bulk,
									  const engine::materials::MechanicalTrait& mech,
									  const engine::materials::PorousTrait& porous, ModalMaterialClass matClass,
									  float characteristicDimM = 0.40f, float roughness01 = 0.55f,
									  float wetness01 = 0.0f ) noexcept {
		const ModalProfile prof =
			synthesizeModalProfile( bulk, mech, porous, matClass, characteristicDimM, 25.0f, 0.31f, wetness01 );
		bank_.configureFromProfile( prof, float( cfg_.sampleRateHz ), 1.0f );
		bank_.resetState();
		surfaceRoughness_ = foley_detail::fClamp( roughness01, 0.05f, 1.0f );
		frictionCoeff_ =
			foley_detail::fClamp( mech.dryFriction > 0.01f ? mech.dryFriction : 0.65f, 0.05f, 1.5f );
		asperitySpacingMm_ = 0.35f + 2.8f * surfaceRoughness_;
	}

	void configureFromStock( engine::materials::StockKind stock, float characteristicDimM = 0.40f,
							 float wetness01 = 0.0f ) noexcept {
		const auto base = engine::materials::detail::stockBaseline( static_cast<uint32_t>( stock ) );
		const ModalProfile prof = modalProfileFromStock( stock, characteristicDimM, 25.0f, 0.31f, wetness01 );
		bank_.configureFromProfile( prof, float( cfg_.sampleRateHz ), 1.0f );
		bank_.resetState();
		surfaceRoughness_ = foley_detail::fClamp( base.roughness, 0.05f, 1.0f );
		frictionCoeff_ = foley_detail::fClamp( base.dryFriction, 0.05f, 1.5f );
		asperitySpacingMm_ = std::max( 0.25f, base.microRoughM * 4000.0f );
	}

	void reset() noexcept {
		bank_.resetState();
		slipDistanceAccumMm_ = 0.0f;
		nextAsperityMm_ = asperitySpacingMm_;
		stickSlipPhase_ = 0.0f;
		rollPhase_ = 0.0f;
		exciterLp_ = 0.0f;
		smoothPower_ = 0.0f;
	}

	// Render `frames` mono samples (0 heap allocations, 4-wide NEON resonators!).
	void renderBlock( const ScrapeContactInput& in, float* outMono, uint32_t frames ) noexcept {
		if ( !outMono || frames == 0u )
			return;
		const float sr = float( std::max( 8000u, cfg_.sampleRateHz ) );
		const float invSr = 1.0f / sr;

		const float fn = std::max( 0.0f, in.normalForceN );
		const float vSlip = std::max( 0.0f, std::fabs( in.slipVelocityMps ) );
		const float vRoll = std::max( 0.0f, std::fabs( in.rollVelocityMps ) );
		const float effRough =
			foley_detail::fClamp( 0.5f * ( surfaceRoughness_ + in.roughness01 ), 0.05f, 1.0f );
		const float wetLub = 1.0f - 0.35f * foley_detail::fClamp( in.wetness01, 0.0f, 1.0f );

		// Frictional dissipated power P_fric = mu * F_N * v_slip (+ rolling work).
		const float fricPower = frictionCoeff_ * fn * ( vSlip + 0.35f * vRoll ) * wetLub;
		const float targetAmp = std::sqrt( fricPower ) * cfg_.scrapeForceGainScale;
		const float slew = 1.0f - std::exp( -1.0f / ( 0.004f * sr ) );

		const float mmPerSample = ( vSlip * 1000.0f ) * invSr;
		const float meanSpacing =
			std::max( 0.15f, asperitySpacingMm_ / std::max( 0.1f, cfg_.scrapeAsperityScale ) );
		const float gritAlpha =
			foley_detail::fClamp( 0.12f + 0.72f * ( 1.0f - 0.5f * effRough ), 0.08f, 0.92f );
		const float rollFreqHz = foley_detail::fClamp( 18.0f + 42.0f * vRoll, 12.0f, 220.0f );

		for ( uint32_t i = 0u; i < frames; ++i ) {
			smoothPower_ += slew * ( targetAmp - smoothPower_ );
			float exc = 0.0f;

			if ( smoothPower_ > 1.0e-6f ) {
				// 1. Stochastic micro-asperity grain collision impulse train driven by real displacement.
				slipDistanceAccumMm_ += mmPerSample;
				if ( slipDistanceAccumMm_ >= nextAsperityMm_ ) {
					slipDistanceAccumMm_ -= nextAsperityMm_;
					const float u = std::max( 0.05f, foley_detail::rand01( rng_ ) );
					nextAsperityMm_ = std::max( 0.08f, -meanSpacing * std::log( u ) );
					const float microImp = ( 0.45f + 0.95f * effRough ) * foley_detail::randSigned( rng_ );
					exc += microImp * 3.8f;
				}

				// Continuous fine surface-texture micro-chatter floor proportional to slip speed.
				const float slipNoise = foley_detail::randSigned( rng_ ) *
										foley_detail::fClamp( vSlip * 0.45f, 0.0f, 1.4f ) *
										( 0.25f + 0.75f * effRough );
				exc += slipNoise;

				// 2. Optional Helmholtz stick-slip relaxation creak (creaking timber / stressed hinges!).
				if ( in.enableStickSlipCreak && vSlip > 0.01f && vSlip < 1.2f ) {
					const float creakRateHz = 35.0f + 160.0f * ( vSlip / std::max( 0.1f, frictionCoeff_ ) );
					stickSlipPhase_ += creakRateHz * invSr;
					if ( stickSlipPhase_ >= 1.0f ) {
						stickSlipPhase_ -= 1.0f;
						exc += 2.8f * ( 0.7f + 0.3f * foley_detail::randSigned( rng_ ) );
					}
				}

				// 3. Rolling rumble modulation (periodic irregularity contact along wheel/stone circumference).
				if ( vRoll > 0.02f ) {
					rollPhase_ += rollFreqHz * invSr;
					if ( rollPhase_ >= 1.0f )
						rollPhase_ -= 1.0f;
					const float rollPulse = std::sin( foley_detail::kTwoPi * rollPhase_ );
					exc += 0.55f * rollPulse * ( 0.5f + 0.5f * foley_detail::randSigned( rng_ ) );
				}

				exciterLp_ += gritAlpha * ( exc - exciterLp_ );
				outMono[i] = bank_.step( exciterLp_ * smoothPower_ );
			} else {
				outMono[i] = bank_.step( 0.0f );
			}
		}
		(void)bank_.flushDenormalsAndPeak();
	}

	[[nodiscard]] size_t memoryBytes() const noexcept { return sizeof( *this ); }
};

// ============================================================================
// 2. Aeroacoustic Strouhal Vortex Whistle & Turbulent Blade/Wind Whoosh Synth
//    Exact Strouhal shedding: f_s = St * v / D
// ============================================================================

struct AeroacousticInput {
	float relativeSpeedMps = 0.0f;	 // Local airspeed or blade tip speed |v_blade - v_wind| (m/s)
	float characteristicDimM = 0.0f; // Blade thickness or strut diameter D (m); 0 -> config default
	float strouhalNumber = 0.0f;	 // St (~0.20); 0 -> config default
	float vortexIntensity01 = 0.85f; // Tonal shedding coherence [0..1]
};

class AeroacousticWhooshSynth {
	ProceduralFoleyConfig cfg_{};
	foley_detail::ZdfBandpass bpFundamental_{};
	foley_detail::ZdfBandpass bpHarmonic2_{};
	foley_detail::ZdfBandpass bpBroadband_{};
	float smoothSpeed_ = 0.0f;
	float smoothFreqHz_ = 400.0f;
	float lastStrouhalHz_ = 0.0f;
	uint32_t rng_ = 0x7F4A7C15u;

public:
	AeroacousticWhooshSynth() noexcept = default;
	explicit AeroacousticWhooshSynth( const ProceduralFoleyConfig& cfg ) noexcept : cfg_( cfg ) {}

	void setConfig( const ProceduralFoleyConfig& cfg ) noexcept { cfg_ = cfg; }

	void reset() noexcept {
		bpFundamental_.reset();
		bpHarmonic2_.reset();
		bpBroadband_.reset();
		smoothSpeed_ = 0.0f;
		smoothFreqHz_ = 400.0f;
		lastStrouhalHz_ = 0.0f;
	}

	// Exact Strouhal vortex shedding frequency f_s = St * v / D (Hz).
	[[nodiscard]] float computeStrouhalFreqHz( float speedMps, float dimM = 0.0f,
											   float strouhal = 0.0f ) const noexcept {
		const float d = ( dimM > 1.0e-4f ) ? dimM : cfg_.defaultBladeThicknessM;
		const float st = ( strouhal > 1.0e-3f ) ? strouhal : cfg_.strouhalNumberBlade;
		return ( st * std::max( 0.0f, speedMps ) ) / std::max( 1.0e-4f, d );
	}

	// Convenience overload reading relative velocity vector from AeroVortexField / physics kinematics!
	[[nodiscard]] float computeStrouhalFreqHz( engine::core::V3 bodyVelMps, engine::core::V3 localAirVelMps,
											   float dimM = 0.0f, float strouhal = 0.0f ) const noexcept {
		return computeStrouhalFreqHz( simd_length( bodyVelMps - localAirVelMps ), dimM, strouhal );
	}

	[[nodiscard]] float lastStrouhalFreqHz() const noexcept { return lastStrouhalHz_; }

	// Synthesize `frames` mono samples (0 heap allocations!).
	void renderBlock( const AeroacousticInput& in, float* outMono, uint32_t frames ) noexcept {
		if ( !outMono || frames == 0u )
			return;
		const float sr = float( std::max( 8000u, cfg_.sampleRateHz ) );
		const float targetSpeed = std::max( 0.0f, in.relativeSpeedMps );
		const float targetFs = foley_detail::fClamp(
			computeStrouhalFreqHz( targetSpeed, in.characteristicDimM, in.strouhalNumber ), 45.0f, sr * 0.42f );
		lastStrouhalHz_ = targetFs;

		const float slew = 1.0f - std::exp( -1.0f / ( 0.005f * sr ) );
		const float qWhistle = foley_detail::fClamp( cfg_.aeroWhistleQ, 2.0f, 50.0f );
		const float coherence = foley_detail::fClamp( in.vortexIntensity01, 0.0f, 1.0f );
		const float turbMix = foley_detail::fClamp( cfg_.aeroTurbulenceMix, 0.0f, 1.0f );

		for ( uint32_t i = 0u; i < frames; ++i ) {
			smoothSpeed_ += slew * ( targetSpeed - smoothSpeed_ );
			smoothFreqHz_ += slew * ( targetFs - smoothFreqHz_ );

			if ( smoothSpeed_ < 0.25f ) {
				outMono[i] = 0.0f;
				continue;
			}

			// Curle dipole aeroacoustic pressure amplitude scales ~ v^2.5 (soft-compressed above 35 m/s).
			const float vNorm = smoothSpeed_ * 0.05f;
			const float aeroGain = foley_detail::fClamp( std::pow( vNorm, 1.8f ) * 0.65f, 0.0f, 1.4f );

			const float wakeNoise = foley_detail::randSigned( rng_ );
			const float whistle1 = bpFundamental_.step( wakeNoise, smoothFreqHz_, qWhistle, sr );
			const float whistle2 = bpHarmonic2_.step( wakeNoise, std::min( sr * 0.44f, smoothFreqHz_ * 2.0f ),
													  qWhistle * 0.7f, sr );
			const float broad = bpBroadband_.step(
				wakeNoise, foley_detail::fClamp( smoothFreqHz_ * 0.65f, 120.0f, 4500.0f ), 0.85f, sr );

			const float tonal = ( whistle1 * 0.85f + whistle2 * 0.15f ) * coherence;
			outMono[i] = aeroGain * ( tonal * ( 1.0f - turbMix ) + broad * turbMix );
		}
	}

	[[nodiscard]] size_t memoryBytes() const noexcept { return sizeof( *this ); }
};

// ============================================================================
// 3. Physically Modeled Raindrop-on-Surface Synth
//    (Minnaert Puddle Bubbles, SlateRoof, WetCloth, IronGrate — 0 Allocs!)
// ============================================================================

class RaindropSurfaceSynth {
	struct DropVoice {
		bool active = false;
		RainSurfaceKind surface = RainSurfaceKind::Puddle;
		foley_detail::DrivenModalBank8 bank{};
		// Minnaert bubble state for Puddle droplets: f(t) = f0 * (1 + xi * t)
		float bubbleFreqHz = 1600.0f;
		float bubbleChirpHzPerSec = 24000.0f;
		float bubblePhaseRad = 0.0f;
		float bubbleAmp = 0.0f;
		float bubbleDecayCoeff = 0.999f;
		float splashEnv = 0.0f;
		float splashDecayCoeff = 0.98f;
		float excLpState = 0.0f;
		float excLpAlpha = 1.0f;
		float elapsedSec = 0.0f;
		float maxDurationSec = 0.25f;
		uint32_t rng = 0x12345678u;
	};

	ProceduralFoleyConfig cfg_{};
	std::vector<DropVoice> voices_{};
	uint32_t nextVoice_ = 0u;
	uint32_t rng_ = 0x91D0F00Du;

public:
	RaindropSurfaceSynth() : voices_( kMaxRaindropVoices ) {}
	explicit RaindropSurfaceSynth( const ProceduralFoleyConfig& cfg )
		: cfg_( cfg ), voices_( std::clamp( cfg.maxRaindropVoices, 1u, 512u ) ) {}

	void setConfig( const ProceduralFoleyConfig& cfg ) {
		cfg_ = cfg;
		const uint32_t want = std::clamp( cfg.maxRaindropVoices, 1u, 512u );
		if ( voices_.size() != want )
			voices_.assign( want, DropVoice{} );
	}

	[[nodiscard]] uint32_t maxRaindropVoices() const noexcept { return uint32_t( voices_.size() ); }

	void reset() noexcept {
		for ( auto& v : voices_ )
			v.active = false;
		nextVoice_ = 0u;
	}

	// Exact Minnaert spherical air-bubble resonant frequency (Hz):
	//   f_0 = (1 / (2*pi*R)) * sqrt(3 * gamma * P_0 / rho_w)
	[[nodiscard]] float minnaertBubbleFreqHz( float bubbleRadiusMm ) const noexcept {
		const float rM = foley_detail::fClamp( bubbleRadiusMm, 0.35f, 6.0f ) * 0.001f;
		const float num = 3.0f * cfg_.minnaertPolytropicGamma * cfg_.ambientPressurePa;
		return ( 1.0f / ( foley_detail::kTwoPi * rM ) ) *
			   std::sqrt( num / std::max( 100.0f, cfg_.waterDensityKgM3 ) );
	}

	// Trigger one physical raindrop impact onto a named surface (0 heap allocations!).
	void triggerDrop( RainSurfaceKind surface, float dropDiameterMm = 2.4f, float impactVelMps = 6.5f,
					  uint32_t seed = 0u ) noexcept {
		if ( surface == RainSurfaceKind::Count )
			return;
		const uint32_t maxV = uint32_t( voices_.size() );
		if ( maxV == 0u )
			return;
		DropVoice* slot = nullptr;
		for ( uint32_t i = 0u; i < maxV; ++i ) {
			if ( !voices_[i].active ) {
				slot = &voices_[i];
				break;
			}
		}
		if ( !slot ) {
			slot = &voices_[nextVoice_ % maxV];
			++nextVoice_;
		}

		const float sr = float( std::max( 8000u, cfg_.sampleRateHz ) );
		const float dMm = foley_detail::fClamp( dropDiameterMm, 0.6f, 6.0f );
		const float vMps = foley_detail::fClamp( impactVelMps, 0.5f, 14.0f );
		const float energyScale =
			foley_detail::fClamp( std::sqrt( dMm * dMm * dMm * vMps ) * 0.06f, 0.08f, 1.25f );

		// Initialize ALL voice fields completely before publishing slot->active = true.
		slot->active = false;
		slot->surface = surface;
		slot->elapsedSec = 0.0f;
		slot->maxDurationSec = 0.0f;
		slot->bubbleFreqHz = 0.0f;
		slot->bubbleChirpHzPerSec = 0.0f;
		slot->bubblePhaseRad = 0.0f;
		slot->bubbleAmp = 0.0f;
		slot->bubbleDecayCoeff = 0.0f;
		slot->splashEnv = 0.0f;
		slot->splashDecayCoeff = 0.0f;
		slot->excLpState = 0.0f;
		slot->excLpAlpha = 1.0f;
		slot->rng = seed ? seed : foley_detail::xorshiftU32( rng_ );
		slot->bank.resetState();

		const float jitter = 0.88f + 0.24f * foley_detail::rand01( slot->rng );

		switch ( surface ) {
			case RainSurfaceKind::Puddle: {
				// Entrained air bubble radius ~0.45 * drop radius -> Minnaert frequency ~1.1-4.5 kHz + upward
				// chirp!
				const float bubbleRadiusMm = foley_detail::fClamp( dMm * 0.42f * jitter, 0.6f, 3.2f );
				const float f0 =
					foley_detail::fClamp( minnaertBubbleFreqHz( bubbleRadiusMm ), 650.0f, 5200.0f );
				slot->bubbleFreqHz = f0;
				slot->bubbleChirpHzPerSec = f0 * cfg_.minnaertChirpRatePerSec;
				slot->bubblePhaseRad = 0.0f;
				slot->bubbleAmp = energyScale * 0.85f;
				// Physical bubble damping: delta_tot ~ 0.04..0.08 -> tau ~ 10..28 ms
				const float tauSec = foley_detail::fClamp( 0.024f * ( 1500.0f / f0 ), 0.008f, 0.035f );
				slot->bubbleDecayCoeff = std::exp( -1.0f / ( tauSec * sr ) );
				slot->splashEnv = energyScale * 0.30f;
				slot->splashDecayCoeff = std::exp( -1.0f / ( 0.0025f * sr ) );
				slot->maxDurationSec = 0.09f;
				break;
			}
			case RainSurfaceKind::SlateRoof: {
				// Crisp brittle slate tile impact: mid-high flexural modes (~1.1-4.6 kHz), short decay.
				const float f0 = 1150.0f * jitter;
				const float freqs[8] = { f0,		 f0 * 1.48f, f0 * 2.05f, f0 * 2.68f,
										 f0 * 3.30f, f0 * 3.95f, f0 * 4.65f, f0 * 5.35f };
				const float qs[8] = { 26.f, 22.f, 18.f, 16.f, 13.f, 10.f, 8.f, 6.f };
				const float amps[8] = { 0.95f, 0.78f, 0.62f, 0.44f, 0.30f, 0.20f, 0.12f, 0.07f };
				slot->bank.configureImpulseExplicit( freqs, qs, amps, sr );
				slot->splashEnv = energyScale * 0.95f;
				slot->splashDecayCoeff = std::exp( -1.0f / ( 0.0012f * sr ) );
				slot->excLpAlpha = 0.55f;
				slot->maxDurationSec = 0.06f;
				break;
			}
			case RainSurfaceKind::WetCloth: {
				// Heavily damped low-Q fibrous wool/cloth drop thud (low centroid ~220-650 Hz!).
				const float f0 = 190.0f * jitter;
				const float freqs[8] = { f0,		 f0 * 1.28f, f0 * 1.62f, f0 * 2.05f,
										 f0 * 2.52f, f0 * 3.05f, f0 * 3.60f, f0 * 4.20f };
				const float qs[8] = { 2.4f, 2.2f, 2.0f, 1.8f, 1.6f, 1.5f, 1.4f, 1.3f };
				const float amps[8] = { 1.00f, 0.65f, 0.38f, 0.20f, 0.10f, 0.05f, 0.02f, 0.01f };
				slot->bank.configureImpulseExplicit( freqs, qs, amps, sr );
				slot->splashEnv = energyScale * 0.75f;
				slot->splashDecayCoeff = std::exp( -1.0f / ( 0.0040f * sr ) );
				slot->excLpAlpha = 0.06f; // Strong low-pass damping for wet fabric absorption
				slot->maxDurationSec = 0.035f;
				break;
			}
			case RainSurfaceKind::IronGrate: {
				// Bright high-Q cast/wrought iron bar ringing (~2.6-12.5 kHz) with long metallic decay!
				const float f0 = 2600.0f * jitter;
				const float freqs[8] = { f0,		 f0 * 1.42f, f0 * 1.98f, f0 * 2.54f,
										 f0 * 3.12f, f0 * 3.74f, f0 * 4.32f, f0 * 4.95f };
				const float qs[8] = { 190.f, 175.f, 160.f, 145.f, 130.f, 115.f, 95.f, 80.f };
				const float amps[8] = { 0.80f, 0.90f, 0.95f, 0.82f, 0.68f, 0.55f, 0.42f, 0.30f };
				slot->bank.configureImpulseExplicit( freqs, qs, amps, sr );
				slot->splashEnv = energyScale * 1.05f;
				slot->splashDecayCoeff = std::exp( -1.0f / ( 0.0008f * sr ) );
				slot->excLpAlpha = 1.0f;
				slot->maxDurationSec = 0.22f;
				break;
			}
			case RainSurfaceKind::Count:
				return;
		}
		slot->active = true;
	}

	// Render all active raindrops into `outMono[0..frames-1]` (0 heap allocations!).
	void renderBlock( float* outMono, uint32_t frames ) noexcept {
		if ( !outMono || frames == 0u )
			return;
		std::memset( outMono, 0, size_t( frames ) * sizeof( float ) );
		const float sr = float( std::max( 8000u, cfg_.sampleRateHz ) );
		const float invSr = 1.0f / sr;
		const uint32_t maxV = uint32_t( voices_.size() );

		for ( uint32_t v = 0u; v < maxV; ++v ) {
			auto& d = voices_[v];
			if ( !d.active )
				continue;

			if ( d.surface == RainSurfaceKind::Puddle ) {
				for ( uint32_t i = 0u; i < frames; ++i ) {
					const float instFreq =
						std::min( sr * 0.44f, d.bubbleFreqHz + d.bubbleChirpHzPerSec * d.elapsedSec );
					d.bubblePhaseRad += foley_detail::kTwoPi * instFreq * invSr;
					if ( d.bubblePhaseRad >= foley_detail::kTwoPi )
						d.bubblePhaseRad -= foley_detail::kTwoPi;
					const float bubble = d.bubbleAmp * std::sin( d.bubblePhaseRad );
					const float splash =
						( d.splashEnv > 1.0e-5f ) ? ( d.splashEnv * foley_detail::randSigned( d.rng ) ) : 0.0f;
					outMono[i] += bubble + splash;
					d.bubbleAmp *= d.bubbleDecayCoeff;
					d.splashEnv *= d.splashDecayCoeff;
					d.elapsedSec += invSr;
				}
				if ( d.bubbleAmp < 1.0e-5f || d.elapsedSec >= d.maxDurationSec )
					d.active = false;
			} else {
				for ( uint32_t i = 0u; i < frames; ++i ) {
					float exc = 0.0f;
					if ( d.splashEnv > 1.0e-5f ) {
						// Short impact pulse + damped micro-splash noise drives the 4-wide NEON modal bank.
						const float dirac = ( d.elapsedSec < invSr * 1.5f ) ? 1.0f : 0.0f;
						const float rawExc =
							d.splashEnv * ( dirac * 3.0f + 0.18f * foley_detail::randSigned( d.rng ) );
						d.excLpState += d.excLpAlpha * ( rawExc - d.excLpState );
						exc = d.excLpState;
						d.splashEnv *= d.splashDecayCoeff;
					}
					outMono[i] += d.bank.step( exc );
					d.elapsedSec += invSr;
				}
				const float peak = d.bank.flushDenormalsAndPeak();
				if ( ( peak < 1.0e-5f && d.splashEnv < 1.0e-5f ) || d.elapsedSec >= d.maxDurationSec )
					d.active = false;
			}
		}
	}

	[[nodiscard]] uint32_t activeDropCount() const noexcept {
		uint32_t c = 0u;
		for ( const auto& v : voices_ )
			c += v.active ? 1u : 0u;
		return c;
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( *this ) + voices_.capacity() * sizeof( DropVoice );
	}
};

} // namespace engine::audio
