#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::audio {

using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// OrraMetal Spatial Audio Engine
//
// - Lock-free cache-line-aligned (128 B) SPSC command ring (game -> audio)
//   guaranteeing ZERO mutexes, ZERO malloc, ZERO exceptions in renderBlock().
// - Physics-driven 8-mode damped resonator banks (4-wide ARM64 NEON IIR 2-pole
//   modal synthesis) parameterized directly from MaterialTraits (density,
//   Young's modulus, damping Q, characteristic dimension, impact location).
// - Woodworth spherical-head ITD fractional delay lines, frequency-dependent
//   head-shadow ILD low-pass filtering, Doppler shift, air absorption, and
//   multi-ray QBVH4 / DestructionSystem occlusion & edge diffraction.
// - Orthogonal 4-channel Hadamard Feedback Delay Network (FDN) reverb with
//   Sabine RT60 stability guarantee + priority-based voice virtualization.
// ============================================================================

inline constexpr size_t kAudioCacheLine = 128;
inline constexpr uint32_t kMaxModalModes = 8;
inline constexpr uint32_t kMaxTotalVoices = 128;
inline constexpr uint32_t kDefaultPhysicalVoices = 32;
inline constexpr uint32_t kCommandRingCapacity = 256;
inline constexpr float kSpeedOfSoundMps = 343.0f;
inline constexpr float kHeadRadiusM = 0.0875f;
inline constexpr float kAudioPi = 3.14159265358979323846f;
inline constexpr float kAudioTwoPi = 6.28318530717958647692f;

enum class AudioError : uint8_t {
	None = 0,
	CommandQueueFull = 1,
	InvalidSampleRate = 2,
	InvalidVoiceHandle = 3,
	NonFiniteInput = 4,
};

enum class ModalMaterialClass : uint8_t {
	Stone = 0,
	Steel = 1,
	Wood = 2,
	Glass = 3,
	Water = 4,
	Fabric = 5,
	Count = 6,
};

enum class VoiceSourceKind : uint8_t {
	ModalImpact = 0,
	ContinuousTone = 1,
};

enum class VoiceState : uint8_t {
	Inactive = 0,
	Physical = 1,
	FadingToVirtual = 2,
	Virtual = 3,
	FadingOutStop = 4,
};

struct VoiceHandle {
	uint32_t id = 0;
	explicit operator bool() const noexcept { return id != 0; }
	bool operator==( const VoiceHandle& ) const = default;
};

struct ListenerState {
	V3 posCm{};
	V3 velMps{};
	V3 forward{ 1.f, 0.f, 0.f };
	V3 right{ 0.f, -1.f, 0.f }; // Right-handed Z-up: cross(+X forward, +Z up) = -Y right
	V3 up{ 0.f, 0.f, 1.f };
};

struct RoomAcoustics {
	float volumeM3 = 180.f;
	float absorption01 = 0.35f; // Sabine mean wall absorption [0.05..0.95]
	float wetSendGain = 0.25f;
	float preDelayMs = 8.f;
};

struct ModalMode {
	float freqHz = 440.f;
	float dampingQ = 20.f;
	float amplitude = 0.f;
};

struct ModalProfile {
	std::array<ModalMode, kMaxModalModes> modes{};
	float transientGain = 0.f;
	float transientDecayMs = 4.f;
	float impedanceRayl = 1.e6f;
	float fundamentalHz = 440.f;
	ModalMaterialClass materialClass = ModalMaterialClass::Stone;
};
static_assert( std::is_trivially_copyable_v<ModalProfile> );

struct AcousticOcclusionResult {
	float occlusion01 = 0.f;
	float diffraction01 = 1.f;
	uint32_t hitCount = 0;
	float totalWallThicknessM = 0.f;
};

namespace detail {

inline float aClamp( float x, float lo, float hi ) noexcept {
	return std::min( hi, std::max( lo, x ) );
}

inline bool aFinite3( V3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

inline V3 aSafeNorm( V3 v, V3 fallback ) noexcept {
	const float l2 = simd_length_squared( v );
	if ( !( l2 > 1.e-12f && std::isfinite( l2 ) ) )
		return fallback;
	return v * ( 1.f / std::sqrt( l2 ) );
}

inline float onePoleCoeff( float cutoffHz, float sampleRate ) noexcept {
	const float fc = aClamp( cutoffHz, 20.f, sampleRate * 0.45f );
	const float x = std::exp( -kAudioTwoPi * fc / sampleRate );
	return 1.f - x;
}

inline float xorshiftNoise( uint32_t& state ) noexcept {
	uint32_t x = state ? state : 0x6D2B79F5u;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	state = x;
	return float( int32_t( x ) ) * ( 1.f / 2147483648.f );
}

inline constexpr std::array<float, kMaxModalModes> modalRatiosForClass( ModalMaterialClass c ) noexcept {
	switch ( c ) {
		case ModalMaterialClass::Stone:
			return { 1.00f, 1.58f, 2.34f, 3.19f, 4.21f, 5.38f, 6.72f, 8.15f };
		case ModalMaterialClass::Steel:
			// Euler-Bernoulli free bar / plate overtones
			return { 1.00f, 2.756f, 5.404f, 8.933f, 13.34f, 18.64f, 24.80f, 31.90f };
		case ModalMaterialClass::Wood:
			// Orthotropic timber bar/panel modes
			return { 1.00f, 2.12f, 3.45f, 4.92f, 6.60f, 8.35f, 10.20f, 12.10f };
		case ModalMaterialClass::Glass:
			// Thin soda-lime glass pane flexural resonances
			return { 1.00f, 2.32f, 3.87f, 5.71f, 7.89f, 10.40f, 13.20f, 16.30f };
		case ModalMaterialClass::Water:
			// Minnaert bubble/cavity splash cluster
			return { 1.00f, 1.43f, 1.97f, 2.61f, 3.38f, 4.29f, 5.40f, 6.85f };
		case ModalMaterialClass::Fabric:
			// Heavily damped low-Q fibrous membrane thump
			return { 1.00f, 1.35f, 1.80f, 2.30f, 2.95f, 3.65f, 4.40f, 5.30f };
		case ModalMaterialClass::Count:
			break;
	}
	return { 1.00f, 1.58f, 2.34f, 3.19f, 4.21f, 5.38f, 6.72f, 8.15f };
}

} // namespace detail

// ============================================================================
// Physics-Driven Modal Parameterization from MaterialTraits
// ============================================================================

inline ModalProfile synthesizeModalProfile( const engine::materials::BulkTrait& bulk,
											const engine::materials::MechanicalTrait& mech,
											const engine::materials::PorousTrait& porous,
											ModalMaterialClass matClass, float characteristicDimM = 0.40f,
											float impactImpulseNs = 25.f, float impactPos01 = 0.29f,
											float wetness01 = 0.f ) noexcept {
	ModalProfile prof{};
	prof.materialClass = matClass;

	const float wet = detail::aClamp( wetness01, 0.f, 1.f );
	const float dimM = detail::aClamp( characteristicDimM, 0.04f, 4.0f );
	const float pos = detail::aClamp( impactPos01, 0.03f, 0.97f );
	const float impulse = std::max( 0.f, impactImpulseNs );

	const auto resp = engine::materials::synthesizeAcousticFracture( bulk, mech, porous, wet, 0.f );
	const float rho = std::max( 10.f, bulk.densityKgM3 );
	const float youngs = std::max( 1.e5f, mech.youngsModulusPa );
	const float waveSpeed = std::sqrt( youngs / rho );

	// Flexural-bending fundamental scales with longitudinal wave speed / characteristic length.
	// Class Q baselines reflect real physical structural loss factors zeta = 1 / (2*Q):
	//   Steel (~0.0014 -> Q ~360), Glass (~0.0022 -> Q ~230), Stone (~0.014 -> Q ~36),
	//   Wood (~0.025 -> Q ~20), Water (~0.055 -> Q ~9), Fabric (~0.25 -> Q ~2.0).
	float classPitchFactor = 0.055f;
	float classBaseQ = 30.0f;
	float transientFactor = 0.35f;
	float transientMs = 3.5f;
	switch ( matClass ) {
		case ModalMaterialClass::Stone:
			classPitchFactor = 0.050f;
			classBaseQ = 36.0f;
			transientFactor = 0.55f;
			transientMs = 2.8f;
			break;
		case ModalMaterialClass::Steel:
			classPitchFactor = 0.068f;
			classBaseQ = 360.0f;
			transientFactor = 0.45f;
			transientMs = 1.8f;
			break;
		case ModalMaterialClass::Wood:
			classPitchFactor = 0.038f;
			classBaseQ = 22.0f;
			transientFactor = 0.60f;
			transientMs = 4.2f;
			break;
		case ModalMaterialClass::Glass:
			classPitchFactor = 0.082f;
			classBaseQ = 240.0f;
			transientFactor = 0.65f;
			transientMs = 1.6f;
			break;
		case ModalMaterialClass::Water:
			classPitchFactor = 0.165f;
			classBaseQ = 9.0f;
			transientFactor = 0.85f;
			transientMs = 14.0f;
			break;
		case ModalMaterialClass::Fabric:
			classPitchFactor = 0.028f;
			classBaseQ = 2.0f;
			transientFactor = 0.40f;
			transientMs = 10.0f;
			break;
		case ModalMaterialClass::Count:
			break;
	}

	const float f0 = detail::aClamp( ( classPitchFactor * waveSpeed ) / dimM, 65.f, 2600.f );
	// Modulate class physical Q by material restitution/damping and Biot porous wet damping.
	const float dampingMod = detail::aClamp( 0.55f + 0.90f * ( 1.f - resp.dampingRatio ), 0.35f, 1.35f );
	const float baseQ =
		detail::aClamp( classBaseQ * dampingMod * ( 1.f - 0.55f * resp.wetMuteFactor ), 2.0f, 450.f );
	const float gainScale = detail::aClamp( std::sqrt( impulse * 0.04f ), 0.f, 1.5f ) *
							( 0.25f + 0.75f * std::max( 0.15f, resp.impactGain ) );

	const auto ratios = detail::modalRatiosForClass( matClass );
	prof.fundamentalHz = f0;
	prof.impedanceRayl = resp.impedanceRayl;
	prof.transientGain = gainScale * transientFactor;
	prof.transientDecayMs = transientMs;

	for ( uint32_t k = 0; k < kMaxModalModes; ++k ) {
		const float fk = detail::aClamp( f0 * ratios[k], 40.f, 18000.f );
		// Higher modes decay faster via viscoelastic internal friction.
		const float qk = detail::aClamp( baseQ / ( 1.f + 0.22f * float( k ) ), 1.8f, 400.f );
		// Spatial eigenfunction coupling |sin((k+1)*pi*x/L)| models striking node vs antinode!
		const float spatialCoupling = 0.02f + 0.98f * std::fabs( std::sin( float( k + 1u ) * kAudioPi * pos ) );
		const float spectralRolloff = 1.f / ( 1.f + 0.48f * float( k ) );
		const float wetRoll = 1.f - resp.wetMuteFactor * detail::aClamp( float( k ) * 0.12f, 0.f, 0.75f );
		prof.modes[k] = ModalMode{ fk, qk, gainScale * spectralRolloff * spatialCoupling * wetRoll };
	}
	return prof;
}

inline ModalProfile modalProfileFromClass( ModalMaterialClass matClass, float characteristicDimM = 0.40f,
										   float impactImpulseNs = 25.f, float impactPos01 = 0.29f,
										   float wetness01 = 0.f ) noexcept {
	engine::materials::BulkTrait bulk{};
	engine::materials::MechanicalTrait mech{};
	engine::materials::PorousTrait porous{};

	switch ( matClass ) {
		case ModalMaterialClass::Stone:
			bulk = { 2480.f, 3.2e10f, 8.9e6f, 3600.f };
			mech.youngsModulusPa = 4.4e10f;
			mech.restitution = 0.18f;
			mech.fractureToughnessJm2 = 82.f;
			porous.connectedPorosity = 0.05f;
			break;
		case ModalMaterialClass::Steel:
			bulk = { 7850.f, 1.6e11f, 4.0e7f, 5100.f };
			mech.youngsModulusPa = 2.05e11f;
			mech.restitution = 0.62f;
			mech.fractureToughnessJm2 = 4500.f;
			porous.connectedPorosity = 0.f;
			break;
		case ModalMaterialClass::Wood:
			bulk = { 660.f, 8.5e9f, 2.3e6f, 3550.f };
			mech.youngsModulusPa = 1.15e10f;
			mech.restitution = 0.24f;
			mech.fractureToughnessJm2 = 42.f;
			porous.connectedPorosity = 0.42f;
			break;
		case ModalMaterialClass::Glass:
			bulk = { 2510.f, 4.2e10f, 1.3e7f, 5200.f };
			mech.youngsModulusPa = 7.0e10f;
			mech.restitution = 0.55f;
			mech.fractureToughnessJm2 = 12.f;
			porous.connectedPorosity = 0.f;
			break;
		case ModalMaterialClass::Water:
			bulk = { 998.f, 2.15e9f, 1.48e6f, 1482.f };
			mech.youngsModulusPa = 2.15e9f;
			mech.restitution = 0.05f;
			mech.fractureToughnessJm2 = 1.f;
			porous.connectedPorosity = 0.f;
			break;
		case ModalMaterialClass::Fabric:
			bulk = { 320.f, 1.8e7f, 7.6e4f, 237.f };
			mech.youngsModulusPa = 4.5e7f;
			mech.restitution = 0.03f;
			mech.fractureToughnessJm2 = 8.f;
			porous.connectedPorosity = 0.72f;
			break;
		case ModalMaterialClass::Count:
			break;
	}
	return synthesizeModalProfile( bulk, mech, porous, matClass, characteristicDimM, impactImpulseNs,
								   impactPos01, wetness01 );
}

inline ModalProfile modalProfileFromStock( engine::materials::StockKind stock, float characteristicDimM = 0.40f,
										   float impactImpulseNs = 25.f, float impactPos01 = 0.29f,
										   float wetness01 = 0.f ) noexcept {
	const auto base = engine::materials::detail::stockBaseline( static_cast<uint32_t>( stock ) );
	engine::materials::BulkTrait bulk{};
	bulk.densityKgM3 = base.densityKgM3;
	bulk.bulkModulusPa = std::max( 1.e7f, base.youngsPa / 1.56f );
	bulk.soundSpeedMps = std::sqrt( bulk.bulkModulusPa / std::max( 1.f, bulk.densityKgM3 ) );
	bulk.acousticImpedanceRayl = bulk.densityKgM3 * bulk.soundSpeedMps;

	engine::materials::MechanicalTrait mech{};
	mech.youngsModulusPa = base.youngsPa;
	mech.restitution = base.restitution;
	mech.fractureToughnessJm2 = base.fractureJm2;

	engine::materials::PorousTrait porous{};
	porous.connectedPorosity = base.porosity;

	ModalMaterialClass cls = ModalMaterialClass::Stone;
	if ( base.groupId == 9u )
		cls = ModalMaterialClass::Steel;
	else if ( base.groupId == 3u )
		cls = ModalMaterialClass::Wood;
	else if ( base.groupId == 4u )
		cls = ModalMaterialClass::Fabric;
	return synthesizeModalProfile( bulk, mech, porous, cls, characteristicDimM, impactImpulseNs, impactPos01,
								   wetness01 );
}

// ============================================================================
// Lock-Free Cache-Line-Aligned (128 B) SPSC Audio Command Ring
// ============================================================================

template <class T, size_t Capacity = kCommandRingCapacity> class alignas( kAudioCacheLine ) SpscCommandRing {
	static_assert( Capacity >= 2 && ( ( Capacity & ( Capacity - 1 ) ) == 0 ),
				   "SpscCommandRing capacity must be a power of two >= 2" );
	static_assert( std::is_trivially_copyable_v<T>, "Audio commands must be trivially copyable" );

	static constexpr uint32_t kMask = uint32_t( Capacity - 1 );

	alignas( kAudioCacheLine ) std::atomic<uint32_t> writeIdx{ 0 };
	alignas( kAudioCacheLine ) std::atomic<uint32_t> readIdx{ 0 };
	alignas( kAudioCacheLine ) std::array<T, Capacity> slots{};

public:
	SpscCommandRing() noexcept = default;

	bool tryPush( const T& item ) noexcept {
		const uint32_t w = writeIdx.load( std::memory_order_relaxed );
		const uint32_t r = readIdx.load( std::memory_order_acquire );
		if ( ( w - r ) >= uint32_t( Capacity ) )
			return false;
		slots[w & kMask] = item;
		writeIdx.store( w + 1u, std::memory_order_release );
		return true;
	}

	bool tryPop( T& out ) noexcept {
		const uint32_t r = readIdx.load( std::memory_order_relaxed );
		const uint32_t w = writeIdx.load( std::memory_order_acquire );
		if ( r == w )
			return false;
		out = slots[r & kMask];
		readIdx.store( r + 1u, std::memory_order_release );
		return true;
	}

	uint32_t pendingApprox() const noexcept {
		const uint32_t r = readIdx.load( std::memory_order_acquire );
		const uint32_t w = writeIdx.load( std::memory_order_acquire );
		const uint32_t diff = w - r;
		return ( diff <= uint32_t( Capacity ) ) ? diff : 0u;
	}

	void reset() noexcept {
		writeIdx.store( 0u, std::memory_order_release );
		readIdx.store( 0u, std::memory_order_release );
	}
};

// Config-sized lock-free SPSC ring (pre-allocated once at init, 0 runtime allocations!).
template <class T> class alignas( kAudioCacheLine ) DynamicSpscCommandRing {
	static_assert( std::is_trivially_copyable_v<T>, "Audio commands must be trivially copyable" );

	alignas( kAudioCacheLine ) std::atomic<uint32_t> writeIdx{ 0 };
	alignas( kAudioCacheLine ) std::atomic<uint32_t> readIdx{ 0 };
	alignas( kAudioCacheLine ) std::vector<T> slots{};
	uint32_t cap = kCommandRingCapacity;
	uint32_t mask = kCommandRingCapacity - 1u;

	static uint32_t roundPow2( uint32_t n ) noexcept {
		uint32_t p = 16u;
		const uint32_t target = std::clamp( n, 16u, 65536u );
		while ( p < target )
			p <<= 1u;
		return p;
	}

public:
	explicit DynamicSpscCommandRing( uint32_t capacity = kCommandRingCapacity ) { init( capacity ); }

	void init( uint32_t capacity ) {
		cap = roundPow2( capacity );
		mask = cap - 1u;
		slots.assign( cap, T{} );
		reset();
	}

	bool tryPush( const T& item ) noexcept {
		const uint32_t w = writeIdx.load( std::memory_order_relaxed );
		const uint32_t r = readIdx.load( std::memory_order_acquire );
		if ( ( w - r ) >= cap )
			return false;
		slots[w & mask] = item;
		writeIdx.store( w + 1u, std::memory_order_release );
		return true;
	}

	bool tryPop( T& out ) noexcept {
		const uint32_t r = readIdx.load( std::memory_order_relaxed );
		const uint32_t w = writeIdx.load( std::memory_order_acquire );
		if ( r == w )
			return false;
		out = slots[r & mask];
		readIdx.store( r + 1u, std::memory_order_release );
		return true;
	}

	uint32_t pendingApprox() const noexcept {
		const uint32_t r = readIdx.load( std::memory_order_acquire );
		const uint32_t w = writeIdx.load( std::memory_order_acquire );
		const uint32_t diff = w - r;
		return ( diff <= cap ) ? diff : 0u;
	}

	uint32_t capacity() const noexcept { return cap; }

	void reset() noexcept {
		writeIdx.store( 0u, std::memory_order_release );
		readIdx.store( 0u, std::memory_order_release );
	}
};

// ============================================================================
// 4-Wide ARM64 NEON 8-Mode 2-Pole Resonant Modal Bank
// ============================================================================

struct alignas( 16 ) ModalBank8 {
	alignas( 16 ) float c1[kMaxModalModes]{};
	alignas( 16 ) float c2[kMaxModalModes]{};
	alignas( 16 ) float y1[kMaxModalModes]{};
	alignas( 16 ) float y2[kMaxModalModes]{};
	float transientEnv = 0.f;
	float transientDecayCoeff = 0.99f;
	uint32_t noiseState = 0x13579BDFu;
	bool active = false;

	void clear() noexcept {
		for ( uint32_t i = 0; i < kMaxModalModes; ++i ) {
			c1[i] = 0.f;
			c2[i] = 0.f;
			y1[i] = 0.f;
			y2[i] = 0.f;
		}
		transientEnv = 0.f;
		active = false;
	}

	void excite( const ModalProfile& prof, float sampleRate, float pitchScale, float gainScale,
				 uint32_t seed ) noexcept {
		const float sr = std::max( 8000.f, sampleRate );
		const float pScale = detail::aClamp( pitchScale, 0.25f, 4.0f );
		noiseState = seed ? seed : 0x2468ACE1u;

		for ( uint32_t k = 0; k < kMaxModalModes; ++k ) {
			const float fk = detail::aClamp( prof.modes[k].freqHz * pScale, 25.f, sr * 0.42f );
			const float qk = std::max( 1.5f, prof.modes[k].dampingQ );
			const float omega = kAudioTwoPi * fk / sr;
			// A finite, strictly sub-unit pole is the stability limit. A fixed
			// ceiling on Q shortens long resonances as the sample rate rises.
			const float r = std::min( std::exp( -kAudioPi * fk / ( qk * sr ) ), std::nextafter( 1.f, 0.f ) );
			c1[k] = 2.f * r * std::cos( omega );
			c2[k] = -( r * r );
			const float amp = prof.modes[k].amplitude * gainScale;
			y1[k] = amp * r * std::sin( omega );
			y2[k] = 0.f;
		}
		transientEnv = prof.transientGain * gainScale;
		const float tauSec = std::max( 0.0005f, prof.transientDecayMs * 0.001f );
		transientDecayCoeff = std::exp( -1.f / ( tauSec * sr ) );
		active = true;
	}

	// Single-sample step across all 8 resonant modes in 2x 4-wide NEON FMAs!
	float nextSample() noexcept {
		float sum = 0.f;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		const float32x4_t v_y1_a = vld1q_f32( &y1[0] );
		const float32x4_t v_y2_a = vld1q_f32( &y2[0] );
		const float32x4_t v_c1_a = vld1q_f32( &c1[0] );
		const float32x4_t v_c2_a = vld1q_f32( &c2[0] );
		const float32x4_t v_y0_a = vfmaq_f32( vmulq_f32( v_c2_a, v_y2_a ), v_c1_a, v_y1_a );
		vst1q_f32( &y2[0], v_y1_a );
		vst1q_f32( &y1[0], v_y0_a );

		const float32x4_t v_y1_b = vld1q_f32( &y1[4] );
		const float32x4_t v_y2_b = vld1q_f32( &y2[4] );
		const float32x4_t v_c1_b = vld1q_f32( &c1[4] );
		const float32x4_t v_c2_b = vld1q_f32( &c2[4] );
		const float32x4_t v_y0_b = vfmaq_f32( vmulq_f32( v_c2_b, v_y2_b ), v_c1_b, v_y1_b );
		vst1q_f32( &y2[4], v_y1_b );
		vst1q_f32( &y1[4], v_y0_b );

		sum = vaddvq_f32( vaddq_f32( v_y0_a, v_y0_b ) );
#else
		for ( uint32_t k = 0; k < kMaxModalModes; ++k ) {
			const float y0 = c1[k] * y1[k] + c2[k] * y2[k];
			y2[k] = y1[k];
			y1[k] = y0;
			sum += y0;
		}
#endif
		if ( transientEnv > 1.e-6f ) {
			sum += transientEnv * detail::xorshiftNoise( noiseState );
			transientEnv *= transientDecayCoeff;
		} else {
			transientEnv = 0.f;
		}
		return sum;
	}

	// Flush denormals and test whether all modes have decayed below audible floor.
	float flushAndPeak() noexcept {
		float peak = transientEnv;
		for ( uint32_t k = 0; k < kMaxModalModes; ++k ) {
			const float a1 = std::fabs( y1[k] );
			const float a2 = std::fabs( y2[k] );
			if ( a1 < 1.e-15f )
				y1[k] = 0.f;
			if ( a2 < 1.e-15f )
				y2[k] = 0.f;
			peak = std::max( peak, std::max( a1, a2 ) );
		}
		return peak;
	}
};

// ============================================================================
// Fractional Delay Line (for Woodworth ITD & Sub-Sample Doppler)
// ============================================================================

template <uint32_t Capacity = 128> class FracDelayLine {
	static_assert( Capacity >= 16 && ( ( Capacity & ( Capacity - 1 ) ) == 0 ),
				   "Delay line capacity must be power of two >= 16" );
	static constexpr uint32_t kMask = Capacity - 1u;

	std::array<float, Capacity> buf{};
	uint32_t writePos = 0;

public:
	void reset() noexcept {
		buf.fill( 0.f );
		writePos = 0;
	}

	void push( float sample ) noexcept {
		buf[writePos] = sample;
		writePos = ( writePos + 1u ) & kMask;
	}

	float readFrac( float delaySamples ) const noexcept {
		const float d = detail::aClamp( delaySamples, 0.f, float( Capacity - 2u ) );
		const uint32_t i0 = uint32_t( d );
		const float frac = d - float( i0 );
		// Most recently written sample sits at (writePos - 1).
		const uint32_t idx0 = ( writePos - 1u - i0 ) & kMask;
		const uint32_t idx1 = ( idx0 - 1u ) & kMask;
		return buf[idx0] + ( buf[idx1] - buf[idx0] ) * frac;
	}
};

// ============================================================================
// Lock-Free 4-Channel Orthogonal Hadamard FDN Reverb (Zero Allocations!)
// ============================================================================

class HadamardFdnReverb {
	static constexpr uint32_t kChannels = 4;
	static constexpr uint32_t kMaxDelaySamples = 4096;
	static constexpr uint32_t kDelayMask = kMaxDelaySamples - 1u;
	// The registry admits up to 100 ms at 192 kHz. Reserve the full
	// stereo delay before the render callback can receive room changes.
	static constexpr uint32_t kMaxPreDelayFrames = 192000u / 10u;
	std::array<std::array<float, 2>, kMaxPreDelayFrames> preDelay{};
	uint32_t preDelayWrite = 0, preDelayFrames = 0;

	std::array<std::array<float, kMaxDelaySamples>, kChannels> lines{};
	std::array<uint32_t, kChannels> writeIdx{};
	std::array<uint32_t, kChannels> delayLen{ 1499u, 1907u, 2351u, 2903u };
	std::array<float, kChannels> feedbackGain{ 0.72f, 0.70f, 0.68f, 0.66f };
	std::array<float, kChannels> lpState{};
	float dampAlpha = 0.35f;
	float wetGain = 0.25f;
	float configuredSr = 0.f;
	RoomAcoustics room{};

public:
	HadamardFdnReverb() noexcept { configure( RoomAcoustics{}, 48000.f ); }

	void reset() noexcept {
		preDelay.fill( {} );
		preDelayWrite = 0;
		for ( auto& line : lines )
			line.fill( 0.f );
		writeIdx.fill( 0u );
		lpState.fill( 0.f );
	}

	void configure( const RoomAcoustics& r, float sampleRate ) noexcept {
		room = r;
		const float sr = std::max( 8000.f, sampleRate );
		configuredSr = sr;
		wetGain = detail::aClamp( r.wetSendGain, 0.f, 1.f );
		preDelayFrames =
			uint32_t( detail::aClamp( r.preDelayMs * .001f * sr + .5f, 0.f, float( kMaxPreDelayFrames ) ) );

		const float vol = detail::aClamp( r.volumeM3, 12.f, 50000.f );
		const float abs01 = detail::aClamp( r.absorption01, 0.05f, 0.95f );
		// Sabine RT60 = 0.161 * V / (S * alpha), S ~= 6 * V^(2/3)
		const float surfaceArea = 6.f * std::pow( vol, 2.f / 3.f );
		const float rt60 =
			detail::aClamp( ( 0.161f * vol ) / std::max( 1.f, surfaceArea * abs01 ), 0.15f, 5.0f );

		// Scale mutually-prime base delays by cube-root of room dimension ratio and sample rate.
		static constexpr uint32_t kBasePrimes[kChannels] = { 1307u, 1721u, 2143u, 2677u };
		const float dimScale = detail::aClamp( std::cbrt( vol / 180.f ), 0.55f, 1.45f ) * ( sr / 48000.f );

		for ( uint32_t c = 0; c < kChannels; ++c ) {
			const uint32_t d = uint32_t(
				detail::aClamp( float( kBasePrimes[c] ) * dimScale, 256.f, float( kMaxDelaySamples - 4u ) ) );
			delayLen[c] = d;
			// Exact Sabine decay per delay pass: 10^(-3 * L / (fs * RT60)) < 0.988 guarantees BIBO stability!
			const float g = std::pow( 10.f, -3.f * float( d ) / ( sr * rt60 ) );
			feedbackGain[c] = detail::aClamp( g, 0.05f, 0.985f );
		}
		// Higher room absorption lowers high-frequency damping cutoff inside the feedback network.
		const float dampCutoff = detail::aClamp( 12000.f * ( 1.f - 0.75f * abs01 ), 1200.f, 14000.f );
		dampAlpha = detail::onePoleCoeff( dampCutoff, sr );
	}

	void processSample( float inL, float inR, float& outL, float& outR ) noexcept {
		float tap[kChannels];
		for ( uint32_t c = 0; c < kChannels; ++c ) {
			const uint32_t rPos = ( writeIdx[c] - delayLen[c] ) & kDelayMask;
			const float raw = lines[c][rPos];
			// 1-pole high-frequency air/wall damping inside feedback loop
			lpState[c] += dampAlpha * ( raw - lpState[c] );
			if ( std::fabs( lpState[c] ) < 1.e-18f )
				lpState[c] = 0.f;
			tap[c] = lpState[c] * feedbackGain[c];
		}

		// Orthogonal 4x4 Hadamard butterfly: ||H4 * x||_2 == ||x||_2 (strict energy preservation)
		const float a = tap[0] + tap[1];
		const float b = tap[0] - tap[1];
		const float c = tap[2] + tap[3];
		const float d = tap[2] - tap[3];
		const float m0 = 0.5f * ( a + c );
		const float m1 = 0.5f * ( b + d );
		const float m2 = 0.5f * ( a - c );
		const float m3 = 0.5f * ( b - d );

		// Delay only the initial send. Delaying the feedback would also
		// change the room's decay time and the direct signal's onset.
		const uint32_t read = preDelayWrite >= preDelayFrames
								  ? preDelayWrite - preDelayFrames
								  : preDelayWrite + kMaxPreDelayFrames - preDelayFrames;
		const float injL = ( preDelayFrames ? preDelay[read][0] : inL ) * 0.5f;
		const float injR = ( preDelayFrames ? preDelay[read][1] : inR ) * 0.5f;
		preDelay[preDelayWrite] = { inL, inR };
		if ( ++preDelayWrite == kMaxPreDelayFrames )
			preDelayWrite = 0;
		lines[0][writeIdx[0]] = m0 + injL;
		lines[1][writeIdx[1]] = m1 + injR;
		lines[2][writeIdx[2]] = m2 + injL;
		lines[3][writeIdx[3]] = m3 - injR;

		for ( uint32_t ch = 0; ch < kChannels; ++ch )
			writeIdx[ch] = ( writeIdx[ch] + 1u ) & kDelayMask;

		outL = ( tap[0] + tap[2] ) * 0.5f * wetGain;
		outR = ( tap[1] + tap[3] ) * 0.5f * wetGain;
	}

	float currentSampleRate() const noexcept { return configuredSr; }
	const RoomAcoustics& acoustics() const noexcept { return room; }
};

// ============================================================================
// Dynamic Acoustic Occlusion & Diffraction Coupled to QBVH4 / DestructionSystem
// ============================================================================

inline void appendStructureToAcousticBodies( const engine::world::destruction::DestructibleStructure& structure,
											 std::vector<engine::physics::collision::BroadphaseBody>& outBodies,
											 uint32_t layerMask = 1u ) {
	const float absCos = std::fabs( structure.cosYaw );
	const float absSin = std::fabs( structure.sinYaw );
	for ( uint32_t i = 0; i < structure.cellCount; ++i ) {
		const auto& cell = structure.cells[i];
		if ( !cell.intact() )
			continue;
		const V3 worldCenter = structure.toWorldPoint( cell.posCm() );
		const V3 h = cell.halfCm();
		const V3 worldHalf{
			absCos * h.x + absSin * h.y,
			absSin * h.x + absCos * h.y,
			h.z,
		};
		const uint64_t bodyId = ( uint64_t( structure.id + 1u ) << 16 ) | uint64_t( i + 1u );
		outBodies.push_back( engine::physics::collision::BroadphaseBody{
			bodyId,
			worldCenter - worldHalf,
			worldCenter + worldHalf,
			layerMask,
			i,
		} );
	}
}

inline void syncDestructionStructuresToAcousticBvh(
	std::span<const engine::world::destruction::DestructibleStructure* const> structures,
	engine::physics::collision::QBVH4& acousticBvh, uint32_t layerMask = 1u ) {
	std::vector<engine::physics::collision::BroadphaseBody> bodies;
	for ( const auto* s : structures ) {
		if ( s )
			appendStructureToAcousticBodies( *s, bodies, layerMask );
	}
	acousticBvh.buildStatic( bodies );
}

inline void
syncDestructionStructureToAcousticBvh( const engine::world::destruction::DestructibleStructure& structure,
									   engine::physics::collision::QBVH4& acousticBvh,
									   uint32_t layerMask = 1u ) {
	const engine::world::destruction::DestructibleStructure* ptrs[1] = { &structure };
	syncDestructionStructuresToAcousticBvh( ptrs, acousticBvh, layerMask );
}

// Multi-ray QBVH4 occlusion + 4-probe Fresnel edge diffraction estimator.
inline AcousticOcclusionResult computeAcousticOcclusion( const engine::physics::collision::QBVH4& bvh,
														 V3 listenerCm, V3 sourceCm, uint32_t layerMask = ~0u,
														 float diffractionProbeRadiusCm = 110.f ) noexcept {
	AcousticOcclusionResult res{};
	if ( !detail::aFinite3( listenerCm ) || !detail::aFinite3( sourceCm ) )
		return res;

	const V3 delta = sourceCm - listenerCm;
	const float distCm = simd_length( delta );
	if ( distCm < 1.f )
		return res;

	const V3 dir = delta * ( 1.f / distCm );

	// 1. Direct line-of-sight ray against QBVH4 walls/cells.
	uint32_t directHits = 0;
	float thicknessCm = 0.f;
	bvh.queryRay( listenerCm, dir, distCm, layerMask,
				  [&]( const engine::physics::collision::BroadphaseRayHit& hit ) {
					  const float t0 = std::max( 0.f, hit.tEnter );
					  const float t1 = std::min( distCm, hit.tExit );
					  if ( t1 > t0 ) {
						  ++directHits;
						  thicknessCm += ( t1 - t0 );
					  }
				  } );

	res.hitCount = directHits;
	res.totalWallThicknessM = thicknessCm * 0.01f;
	if ( directHits == 0u ) {
		res.occlusion01 = 0.f;
		res.diffraction01 = 1.f;
		return res;
	}

	// Base direct occlusion rises with hit count and accumulated masonry/wall thickness.
	const float thickTerm = 1.f - std::exp( -res.totalWallThicknessM * 2.2f );
	const float countTerm = detail::aClamp( float( directHits ) * 0.35f, 0.f, 0.95f );
	const float baseOcc = detail::aClamp( 0.45f * countTerm + 0.65f * thickTerm + 0.20f, 0.15f, 1.0f );

	// 2. Four flanking diffraction probe rays around midpoint to detect open breaches/edges.
	const V3 refUp = ( std::fabs( dir.z ) < 0.95f ) ? V3{ 0.f, 0.f, 1.f } : V3{ 1.f, 0.f, 0.f };
	const V3 tangent = detail::aSafeNorm( simd_cross( dir, refUp ), V3{ 1.f, 0.f, 0.f } );
	const V3 bitangent = detail::aSafeNorm( simd_cross( tangent, dir ), V3{ 0.f, 0.f, 1.f } );

	const V3 midCm = listenerCm + delta * 0.5f;
	const V3 offsets[4] = {
		tangent * diffractionProbeRadiusCm,
		tangent * ( -diffractionProbeRadiusCm ),
		bitangent * diffractionProbeRadiusCm,
		bitangent * ( -diffractionProbeRadiusCm ),
	};

	uint32_t openPaths = 0;
	for ( int p = 0; p < 4; ++p ) {
		const V3 via = midCm + offsets[p];
		const V3 leg1 = via - listenerCm;
		const float len1 = simd_length( leg1 );
		const V3 leg2 = sourceCm - via;
		const float len2 = simd_length( leg2 );
		bool blocked = false;
		if ( len1 > 1.f ) {
			bvh.queryRay( listenerCm, leg1 * ( 1.f / len1 ), len1, layerMask,
						  [&]( const engine::physics::collision::BroadphaseRayHit& h ) {
							  if ( h.tExit > std::max( 0.f, h.tEnter ) )
								  blocked = true;
						  } );
		}
		if ( !blocked && len2 > 1.f ) {
			bvh.queryRay( via, leg2 * ( 1.f / len2 ), len2, layerMask,
						  [&]( const engine::physics::collision::BroadphaseRayHit& h ) {
							  if ( h.tExit > std::max( 0.f, h.tEnter ) )
								  blocked = true;
						  } );
		}
		if ( !blocked )
			++openPaths;
	}

	res.diffraction01 = float( openPaths ) * 0.25f;
	// Open diffraction paths around wall edge reduce net perceived occlusion.
	res.occlusion01 = detail::aClamp( baseOcc * ( 1.f - 0.35f * res.diffraction01 ), 0.f, 1.f );
	return res;
}

// ============================================================================
// Audio Command Union & SpatialAudioEngine (Real-Time Audio Thread Safe)
// ============================================================================

enum class AudioCmdKind : uint8_t {
	PlayModal = 0,
	PlayContinuous = 1,
	UpdateVoice = 2,
	StopVoice = 3,
	UpdateListener = 4,
	SetRoomReverb = 5,
	StopAll = 6,
};

struct VoiceSpatialParams {
	V3 posCm{};
	V3 velMps{};
	float volume = 1.f;
	float priority = 1.f;
	float refDistanceM = 1.5f;
	float maxDistanceM = 80.f;
	float rolloff = 1.0f;
	float occlusion01 = 0.f;
	float diffraction01 = 1.f;
	float reverbSend = 0.35f;
};

struct AudioCommand {
	AudioCmdKind kind = AudioCmdKind::StopAll;
	uint32_t voiceId = 0;
	uint32_t seed = 0;
	VoiceSpatialParams spatial{};
	union {
		ModalProfile modal;
		struct {
			float freqHz;
			float durationSec;
		} continuous;
		ListenerState listener;
		RoomAcoustics room;
	} payload{};
};
static_assert( std::is_trivially_copyable_v<AudioCommand> );

struct AudioRenderTelemetry {
	uint32_t activePhysicalVoices = 0;
	uint32_t activeVirtualVoices = 0;
	uint32_t commandsProcessed = 0;
	uint32_t virtualizations = 0;
	uint32_t promotions = 0;
	float peakAbsSample = 0.f;
};

struct SpatialAudioEngineConfig {
	uint32_t maxPhysicalVoices = kDefaultPhysicalVoices;
	uint32_t maxTotalVoices = kMaxTotalVoices;
	uint32_t commandRingCapacity = kCommandRingCapacity;
	uint32_t defaultSampleRateHz = 48000u;
	float speedOfSoundMps = kSpeedOfSoundMps;
	float headRadiusM = kHeadRadiusM;
	float diffractionProbeRadiusCm = 110.0f;
	float defaultRoomVolumeM3 = 220.0f;
	float defaultRoomAbsorption = 0.35f;
	float defaultReverbWetMix = 0.25f;
	float defaultReverbPredelayMs = 8.0f;

	[[nodiscard]] static engine::core::ConfigResult<SpatialAudioEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		SpatialAudioEngineConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.maxPhysicalVoices = r.requireUint( "max_physical_voices", 1u, 4096u );
		if ( obj.contains( "max_total_voices" ) )
			cfg.maxTotalVoices = r.requireUint( "max_total_voices", 1u, 4096u );
		if ( obj.contains( "command_ring_capacity" ) ) {
			cfg.commandRingCapacity = r.requireUint( "command_ring_capacity", 16u, 65536u );
			if ( r.ok() && ( cfg.commandRingCapacity & ( cfg.commandRingCapacity - 1u ) ) != 0u ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "command_ring_capacity",
						"command_ring_capacity must be a power of two" );
			}
		}
		cfg.defaultSampleRateHz = r.requireUint( "default_sample_rate_hz", 8000u, 192000u );
		cfg.speedOfSoundMps = r.requireFloat( "speed_of_sound_mps", 100.f, 1000.f );
		cfg.headRadiusM = r.requireFloat( "head_radius_m", 0.04f, 0.2f );
		cfg.diffractionProbeRadiusCm = r.requireFloat( "diffraction_probe_radius_cm", 5.f, 1000.f );
		cfg.defaultRoomVolumeM3 = r.requireFloat( "default_room_volume_m3", 10.f, 1e6f );
		cfg.defaultRoomAbsorption = r.requireFloat( "default_room_absorption", 0.01f, 1.f );
		cfg.defaultReverbWetMix = r.requireFloat( "default_reverb_wet_mix", 0.f, 1.f );
		cfg.defaultReverbPredelayMs = r.requireFloat( "default_reverb_predelay_ms", 0.f, 100.f );
		if ( r.ok() && cfg.maxTotalVoices < cfg.maxPhysicalVoices )
			cfg.maxTotalVoices = cfg.maxPhysicalVoices;
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<SpatialAudioEngineConfig>( std::move( status ).error() );
		return engine::core::configOk<SpatialAudioEngineConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SpatialAudioEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SpatialAudioEngineConfig>( "Audio/SpatialAudioEngine" );
	}
};

class SpatialAudioEngine {
	struct VoiceSlot {
		uint32_t id = 0;
		VoiceSourceKind sourceKind = VoiceSourceKind::ModalImpact;
		VoiceState state = VoiceState::Inactive;
		VoiceSpatialParams spatial{};
		ModalProfile modalProfile{};
		ModalBank8 modalBank{};
		FracDelayLine<128> delayLine{};

		float continuousFreqHz = 220.f;
		float continuousDurationSec = 0.f;
		double elapsedSec = 0.0;
		double phaseRad = 0.0;

		// Smoothly slewed per-voice DSP parameters (zipper-free audio)
		float smoothOcclusion = 0.f;
		float smoothDiffraction = 1.f;
		float envGain = 1.f;
		float lpPreState = 0.f;
		float lpHeadL = 0.f;
		float lpHeadR = 0.f;
		float lastAudibility = 0.f;
		uint32_t seed = 1u;

		void reset() noexcept {
			id = 0;
			state = VoiceState::Inactive;
			modalBank.clear();
			delayLine.reset();
			elapsedSec = 0.0;
			phaseRad = 0.0;
			smoothOcclusion = 0.f;
			smoothDiffraction = 1.f;
			envGain = 1.f;
			lpPreState = 0.f;
			lpHeadL = 0.f;
			lpHeadR = 0.f;
			lastAudibility = 0.f;
		}
	};

	DynamicSpscCommandRing<AudioCommand> commandRing{ kCommandRingCapacity };
	std::vector<VoiceSlot> voices{};
	std::vector<uint16_t> activeIdxScratch{};
	HadamardFdnReverb reverb{};
	ListenerState listener{};
	V3 gameListenerPosCm{};
	std::atomic<uint32_t> nextVoiceId{ 1u };
	std::atomic<uint32_t> maxPhysicalVoices{ kDefaultPhysicalVoices };
	uint32_t activePhysicalCount = 0;
	uint32_t activeVirtualCount = 0;
	uint32_t totalVirtualizations = 0;
	uint32_t totalPromotions = 0;
	float lastSampleRate = 48000.f;
	uint32_t subBlockPosition = 0;
	float speedOfSoundMps = kSpeedOfSoundMps;
	float headRadiusM = kHeadRadiusM;
	float diffractionProbeRadiusCm_ = 110.0f;
	const engine::materials::MaterialLibrary* materialLib_ = nullptr;

	[[nodiscard]] static ModalMaterialClass
	classifyMaterialFromTraits( const engine::materials::MaterialLibrary& lib,
								engine::materials::MaterialId matId ) noexcept {
		if ( lib.textile( matId ) != nullptr )
			return ModalMaterialClass::Fabric;
		const auto* opt = lib.optical( matId );
		if ( opt && opt->metallic >= 0.5f )
			return ModalMaterialClass::Steel;
		const auto* bulk = lib.bulk( matId );
		if ( bulk ) {
			if ( opt && opt->coatingTintIor.w >= 1.25f ) {
				if ( bulk->densityKgM3 >= 2000.0f && opt->coatingTintIor.w >= 1.45f )
					return ModalMaterialClass::Glass;
				if ( bulk->densityKgM3 > 500.0f && bulk->densityKgM3 < 1300.0f )
					return ModalMaterialClass::Water;
			}
			const auto* porous = lib.porous( matId );
			if ( bulk->densityKgM3 < 1100.0f && porous && porous->connectedPorosity > 0.1f )
				return ModalMaterialClass::Wood;
			if ( bulk->densityKgM3 < 450.0f )
				return ModalMaterialClass::Fabric;
		}
		return ModalMaterialClass::Stone;
	}

	static float computeDistanceGain( float distM, const VoiceSpatialParams& sp ) noexcept {
		const float refD = std::max( 0.1f, sp.refDistanceM );
		const float maxD = std::max( refD + 0.1f, sp.maxDistanceM );
		if ( distM >= maxD )
			return 0.f;
		const float clampedD = std::max( refD, distM );
		const float roll = std::max( 0.f, sp.rolloff );
		const float invDist = refD / ( refD + roll * ( clampedD - refD ) );
		// Smooth cosine rolloff tail over final 15% of maxDistanceM to prevent hard cutoffs.
		const float fadeStart = maxD * 0.85f;
		if ( distM > fadeStart ) {
			const float t = ( distM - fadeStart ) / ( maxD - fadeStart );
			return invDist * ( 1.f - t );
		}
		return invDist;
	}

	float estimateAudibility( const VoiceSlot& v ) const noexcept {
		const float distM = simd_length( v.spatial.posCm - listener.posCm ) * 0.01f;
		const float dGain = computeDistanceGain( distM, v.spatial );
		const float occAtten = 1.f - 0.82f * detail::aClamp( v.spatial.occlusion01, 0.f, 1.f ) *
										 ( 1.f - 0.45f * detail::aClamp( v.spatial.diffraction01, 0.f, 1.f ) );
		const float hysteresis = ( v.state == VoiceState::Physical ) ? 1.05f : 1.0f;
		return std::max( 0.f, v.spatial.priority ) * std::max( 0.f, v.spatial.volume ) * dGain * occAtten *
			   hysteresis;
	}

	VoiceSlot* findVoiceById( uint32_t id ) noexcept {
		if ( !id )
			return nullptr;
		for ( auto& v : voices )
			if ( v.state != VoiceState::Inactive && v.id == id )
				return &v;
		return nullptr;
	}

	VoiceSlot* allocateVoiceSlot( float incomingScore ) noexcept {
		for ( auto& v : voices ) {
			if ( v.state == VoiceState::Inactive )
				return &v;
		}
		// Pool full: steal lowest-audibility voice if incoming is more audible.
		VoiceSlot* victim = nullptr;
		float worst = incomingScore;
		for ( auto& v : voices ) {
			const float score = estimateAudibility( v );
			if ( score < worst ) {
				worst = score;
				victim = &v;
			}
		}
		return victim;
	}

	void applyCommand( const AudioCommand& cmd, float sampleRate ) noexcept {
		switch ( cmd.kind ) {
			case AudioCmdKind::UpdateListener:
				if ( detail::aFinite3( cmd.payload.listener.posCm ) &&
					 detail::aFinite3( cmd.payload.listener.velMps ) ) {
					listener.posCm = cmd.payload.listener.posCm;
					listener.velMps = cmd.payload.listener.velMps;
					listener.forward = detail::aSafeNorm( cmd.payload.listener.forward, V3{ 1.f, 0.f, 0.f } );
					listener.up = detail::aSafeNorm( cmd.payload.listener.up, V3{ 0.f, 0.f, 1.f } );
					listener.right =
						detail::aSafeNorm( simd_cross( listener.forward, listener.up ), V3{ 0.f, -1.f, 0.f } );
					// Ensure orthonormal up vector
					listener.up = detail::aSafeNorm( simd_cross( listener.right, listener.forward ),
													 V3{ 0.f, 0.f, 1.f } );
				}
				break;

			case AudioCmdKind::SetRoomReverb:
				reverb.configure( cmd.payload.room, sampleRate );
				break;

			case AudioCmdKind::StopAll:
				for ( auto& v : voices )
					v.reset();
				reverb.reset();
				subBlockPosition = 0;
				break;

			case AudioCmdKind::StopVoice:
				if ( auto* v = findVoiceById( cmd.voiceId ) ) {
					if ( v->state == VoiceState::Virtual )
						v->reset();
					else
						v->state = VoiceState::FadingOutStop;
				}
				break;

			case AudioCmdKind::UpdateVoice:
				if ( auto* v = findVoiceById( cmd.voiceId ) ) {
					if ( detail::aFinite3( cmd.spatial.posCm ) && detail::aFinite3( cmd.spatial.velMps ) ) {
						v->spatial = cmd.spatial;
					}
				}
				break;

			case AudioCmdKind::PlayModal:
			case AudioCmdKind::PlayContinuous: {
				VoiceSlot tmp{};
				tmp.spatial = cmd.spatial;
				const float incomingScore = estimateAudibility( tmp );
				VoiceSlot* slot = allocateVoiceSlot( incomingScore );
				if ( !slot )
					break;
				slot->reset();
				slot->id = cmd.voiceId;
				slot->seed = cmd.seed;
				slot->spatial = cmd.spatial;
				slot->smoothOcclusion = detail::aClamp( cmd.spatial.occlusion01, 0.f, 1.f );
				slot->smoothDiffraction = detail::aClamp( cmd.spatial.diffraction01, 0.f, 1.f );
				slot->envGain = 1.f;
				slot->state = VoiceState::Physical;

				if ( cmd.kind == AudioCmdKind::PlayModal ) {
					slot->sourceKind = VoiceSourceKind::ModalImpact;
					slot->modalProfile = cmd.payload.modal;
					slot->modalBank.excite( cmd.payload.modal, sampleRate, 1.f, 1.f, cmd.seed );
				} else {
					slot->sourceKind = VoiceSourceKind::ContinuousTone;
					slot->continuousFreqHz =
						detail::aClamp( cmd.payload.continuous.freqHz, 20.f, sampleRate * 0.42f );
					slot->continuousDurationSec = std::max( 0.f, cmd.payload.continuous.durationSec );
				}
				break;
			}
		}
	}

	// Zero-allocation voice virtualization & stealing pass (runs once per audio block).
	void reconcileVoiceVirtualization( float sampleRate ) noexcept {
		const uint32_t totalCap = uint32_t( voices.size() );
		uint32_t count = 0;
		for ( uint32_t i = 0; i < totalCap; ++i ) {
			auto& v = voices[i];
			if ( v.state == VoiceState::Inactive || v.state == VoiceState::FadingOutStop )
				continue;
			v.lastAudibility = estimateAudibility( v );
			activeIdxScratch[count++] = uint16_t( i );
		}

		// Insertion sort active indices descending by audibility (zero allocs!).
		for ( uint32_t i = 1; i < count; ++i ) {
			const uint16_t key = activeIdxScratch[i];
			const float keyScore = voices[key].lastAudibility;
			uint32_t j = i;
			while ( j > 0 && voices[activeIdxScratch[j - 1]].lastAudibility < keyScore ) {
				activeIdxScratch[j] = activeIdxScratch[j - 1];
				--j;
			}
			activeIdxScratch[j] = key;
		}

		uint32_t phys = 0;
		uint32_t virt = 0;
		const uint32_t physLimit = maxPhysicalVoices.load( std::memory_order_acquire );
		for ( uint32_t rank = 0; rank < count; ++rank ) {
			auto& v = voices[activeIdxScratch[rank]];
			const bool shouldBePhysical = ( rank < physLimit );
			if ( shouldBePhysical ) {
				if ( v.state == VoiceState::Virtual || v.state == VoiceState::FadingToVirtual ) {
					const bool wasVirtual = ( v.state == VoiceState::Virtual );
					// Promote voice back to physical smoothly; preserve live envGain & DSP state
					// when rescuing a voice that was still FadingToVirtual (prevents 0.01 click!).
					v.state = VoiceState::Physical;
					++totalPromotions;
					if ( wasVirtual ) {
						v.envGain = 0.01f;
						if ( v.sourceKind == VoiceSourceKind::ModalImpact ) {
							// Re-excite attenuated modal tail matching elapsed time
							const float approxDecay = std::exp( -float( v.elapsedSec ) * 4.0f );
							if ( approxDecay > 1.e-4f )
								v.modalBank.excite( v.modalProfile, sampleRate, 1.f, approxDecay, v.seed );
							else
								v.reset();
						} else {
							v.phaseRad =
								std::fmod( double( kAudioTwoPi ) * double( v.continuousFreqHz ) * v.elapsedSec,
										   double( kAudioTwoPi ) );
						}
					}
				}
				if ( v.state == VoiceState::Physical )
					++phys;
			} else {
				if ( v.state == VoiceState::Physical ) {
					v.state = VoiceState::FadingToVirtual;
					++totalVirtualizations;
				}
				++virt;
			}
		}
		activePhysicalCount = phys;
		activeVirtualCount = virt;
	}

public:
	explicit SpatialAudioEngine( uint32_t physicalVoiceLimit = kDefaultPhysicalVoices )
		: commandRing( kCommandRingCapacity ),
		  voices( std::max( kMaxTotalVoices, std::clamp( physicalVoiceLimit, 1u, 4096u ) ) ),
		  activeIdxScratch( voices.size(), 0u ),
		  maxPhysicalVoices( std::clamp( physicalVoiceLimit, 1u, uint32_t( voices.size() ) ) ),
		  materialLib_( &engine::materials::MaterialLibrary::defaultTable() ) {}

	explicit SpatialAudioEngine( const SpatialAudioEngineConfig& cfg )
		: commandRing( cfg.commandRingCapacity ),
		  voices( std::clamp( std::max( cfg.maxTotalVoices, cfg.maxPhysicalVoices ), 1u, 4096u ) ),
		  activeIdxScratch( voices.size(), 0u ),
		  maxPhysicalVoices( std::clamp( cfg.maxPhysicalVoices, 1u, uint32_t( voices.size() ) ) ),
		  lastSampleRate( float( cfg.defaultSampleRateHz ) ), speedOfSoundMps( cfg.speedOfSoundMps ),
		  headRadiusM( cfg.headRadiusM ), diffractionProbeRadiusCm_( cfg.diffractionProbeRadiusCm ),
		  materialLib_( &engine::materials::MaterialLibrary::defaultTable() ) {
		RoomAcoustics ra{};
		ra.volumeM3 = cfg.defaultRoomVolumeM3;
		ra.absorption01 = cfg.defaultRoomAbsorption;
		ra.wetSendGain = cfg.defaultReverbWetMix;
		ra.preDelayMs = cfg.defaultReverbPredelayMs;
		reverb.configure( ra, lastSampleRate );
	}

	[[nodiscard]] float diffractionProbeRadiusCm() const noexcept { return diffractionProbeRadiusCm_; }

	void setMaxPhysicalVoices( uint32_t limit ) noexcept {
		maxPhysicalVoices.store( std::clamp( limit, 1u, uint32_t( std::max<size_t>( 1u, voices.size() ) ) ),
								 std::memory_order_release );
	}

	uint32_t physicalVoiceLimit() const noexcept { return maxPhysicalVoices.load( std::memory_order_acquire ); }
	uint32_t maxTotalVoices() const noexcept { return uint32_t( voices.size() ); }
	uint32_t commandRingCapacity() const noexcept { return commandRing.capacity(); }

	// ---- Game-Thread Lock-Free Enqueue APIs (Zero Mutexes, Zero Malloc!) ----

	fx::Result<fx::Unit, AudioError> setListener( const ListenerState& l ) noexcept {
		if ( !detail::aFinite3( l.posCm ) || !detail::aFinite3( l.velMps ) )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::NonFiniteInput );
		gameListenerPosCm = l.posCm;
		AudioCommand cmd{};
		cmd.kind = AudioCmdKind::UpdateListener;
		cmd.payload.listener = l;
		if ( !commandRing.tryPush( cmd ) )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::CommandQueueFull );
		return fx::Result<fx::Unit, AudioError>::success( fx::Unit{} );
	}

	fx::Result<fx::Unit, AudioError> setRoomAcoustics( const RoomAcoustics& r ) noexcept {
		AudioCommand cmd{};
		cmd.kind = AudioCmdKind::SetRoomReverb;
		cmd.payload.room = r;
		if ( !commandRing.tryPush( cmd ) )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::CommandQueueFull );
		return fx::Result<fx::Unit, AudioError>::success( fx::Unit{} );
	}

	fx::Result<VoiceHandle, AudioError> playModalImpact( const ModalProfile& profile,
														 const VoiceSpatialParams& spatial,
														 uint32_t seed = 0u ) noexcept {
		if ( !detail::aFinite3( spatial.posCm ) || !detail::aFinite3( spatial.velMps ) )
			return fx::Result<VoiceHandle, AudioError>::failure( AudioError::NonFiniteInput );
		uint32_t id = nextVoiceId.fetch_add( 1u, std::memory_order_relaxed );
		if ( id == 0u )
			id = nextVoiceId.fetch_add( 1u, std::memory_order_relaxed );
		AudioCommand cmd{};
		cmd.kind = AudioCmdKind::PlayModal;
		cmd.voiceId = id;
		cmd.seed = seed ? seed : ( id * 2654435761u );
		cmd.spatial = spatial;
		cmd.payload.modal = profile;
		if ( !commandRing.tryPush( cmd ) )
			return fx::Result<VoiceHandle, AudioError>::failure( AudioError::CommandQueueFull );
		return fx::Result<VoiceHandle, AudioError>::success( VoiceHandle{ id } );
	}

	fx::Result<VoiceHandle, AudioError> playContinuous( float freqHz, const VoiceSpatialParams& spatial,
														float durationSec = 0.f ) noexcept {
		if ( !detail::aFinite3( spatial.posCm ) || !detail::aFinite3( spatial.velMps ) ||
			 !std::isfinite( freqHz ) )
			return fx::Result<VoiceHandle, AudioError>::failure( AudioError::NonFiniteInput );
		uint32_t id = nextVoiceId.fetch_add( 1u, std::memory_order_relaxed );
		if ( id == 0u )
			id = nextVoiceId.fetch_add( 1u, std::memory_order_relaxed );
		AudioCommand cmd{};
		cmd.kind = AudioCmdKind::PlayContinuous;
		cmd.voiceId = id;
		cmd.spatial = spatial;
		cmd.payload.continuous.freqHz = freqHz;
		cmd.payload.continuous.durationSec = durationSec;
		if ( !commandRing.tryPush( cmd ) )
			return fx::Result<VoiceHandle, AudioError>::failure( AudioError::CommandQueueFull );
		return fx::Result<VoiceHandle, AudioError>::success( VoiceHandle{ id } );
	}

	fx::Result<fx::Unit, AudioError> updateVoice( VoiceHandle h, const VoiceSpatialParams& spatial ) noexcept {
		if ( !h )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::InvalidVoiceHandle );
		if ( !detail::aFinite3( spatial.posCm ) || !detail::aFinite3( spatial.velMps ) )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::NonFiniteInput );
		AudioCommand cmd{};
		cmd.kind = AudioCmdKind::UpdateVoice;
		cmd.voiceId = h.id;
		cmd.spatial = spatial;
		if ( !commandRing.tryPush( cmd ) )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::CommandQueueFull );
		return fx::Result<fx::Unit, AudioError>::success( fx::Unit{} );
	}

	fx::Result<fx::Unit, AudioError> stopVoice( VoiceHandle h ) noexcept {
		if ( !h )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::InvalidVoiceHandle );
		AudioCommand cmd{};
		cmd.kind = AudioCmdKind::StopVoice;
		cmd.voiceId = h.id;
		if ( !commandRing.tryPush( cmd ) )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::CommandQueueFull );
		return fx::Result<fx::Unit, AudioError>::success( fx::Unit{} );
	}

	fx::Result<fx::Unit, AudioError> stopAll() noexcept {
		AudioCommand cmd{};
		cmd.kind = AudioCmdKind::StopAll;
		if ( !commandRing.tryPush( cmd ) )
			return fx::Result<fx::Unit, AudioError>::failure( AudioError::CommandQueueFull );
		return fx::Result<fx::Unit, AudioError>::success( fx::Unit{} );
	}

	// ---- Real-Time Audio Callback (ZERO mutexes, ZERO malloc, ZERO exceptions!) ----

	// An optional stereo bed has already been projected by its producer.
	// Its dry samples and the spatial voices share one room and output stage.
	// Input and output may be the same buffer.
	AudioRenderTelemetry renderBlock( float* interleavedLR, uint32_t frames, uint32_t sampleRate,
									  const float* stereoBed = nullptr ) noexcept {
		AudioRenderTelemetry telem{};
		if ( !interleavedLR || frames == 0u )
			return telem;
		if ( sampleRate < 8000u || sampleRate > 192000u ) {
			std::memset( interleavedLR, 0, size_t( frames ) * 2u * sizeof( float ) );
			return telem;
		}

		const float sr = float( sampleRate );
		if ( std::fabs( sr - lastSampleRate ) > 1.f ) {
			reverb.configure( reverb.acoustics(), sr );
			lastSampleRate = sr;
			subBlockPosition = 0;
		}

		// 1. Drain lock-free SPSC command ring from game thread.
		AudioCommand cmd{};
		while ( commandRing.tryPop( cmd ) ) {
			applyCommand( cmd, sr );
			++telem.commandsProcessed;
		}

		// 2. Priority-based voice virtualization / promotion pass.
		reconcileVoiceVirtualization( sr );

		const size_t bytes = size_t( frames ) * 2u * sizeof( float );
		if ( !stereoBed )
			std::memset( interleavedLR, 0, bytes );
		else if ( stereoBed != interleavedLR )
			std::memmove( interleavedLR, stereoBed, bytes );

		// Fixed stack reverb send bus (processed in sub-blocks <= 256 frames -> ZERO heap allocs!).
		static constexpr uint32_t kSubBlock = 256;
		std::array<float, kSubBlock> revSendL{};
		std::array<float, kSubBlock> revSendR{};

		const float occSlew = 1.f - std::exp( -1.f / ( 0.015f * sr ) );
		const float fadeStep = 1.f / std::max( 16.f, 0.002f * sr ); // ~2 ms clickless fade
		const double invSr = 1.0 / double( sr );

		uint32_t offset = 0;
		while ( offset < frames ) {
			// The host can split a callback at any sample. Evaluate the
			// silence threshold on fixed DSP boundaries across those splits.
			const uint32_t chunk = std::min( kSubBlock - subBlockPosition, frames - offset );
			const bool complete = subBlockPosition + chunk == kSubBlock;
			if ( stereoBed ) {
				for ( uint32_t i = 0; i < chunk; ++i ) {
					revSendL[i] = interleavedLR[2u * ( offset + i )];
					revSendR[i] = interleavedLR[2u * ( offset + i ) + 1u];
				}
			} else {
				std::fill_n( revSendL.data(), chunk, 0.f );
				std::fill_n( revSendR.data(), chunk, 0.f );
			}

			for ( auto& v : voices ) {
				if ( v.state == VoiceState::Inactive )
					continue;

				// Virtual voice: ZERO DSP cost, advance playback cursor accurately!
				if ( v.state == VoiceState::Virtual ) {
					v.elapsedSec += double( chunk ) * invSr;
					if ( v.sourceKind == VoiceSourceKind::ContinuousTone && v.continuousDurationSec > 0.f &&
						 v.elapsedSec >= double( v.continuousDurationSec ) ) {
						v.reset();
					} else if ( v.sourceKind == VoiceSourceKind::ModalImpact && v.elapsedSec > 6.0 ) {
						v.reset();
					}
					continue;
				}

				// Spatial geometry relative to listener
				const V3 relCm = v.spatial.posCm - listener.posCm;
				const float distCm = simd_length( relCm );
				const float distM = distCm * 0.01f;
				const V3 dir = ( distCm > 1.e-3f ) ? ( relCm * ( 1.f / distCm ) ) : listener.forward;

				const float sinAz = detail::aClamp( simd_dot( dir, listener.right ), -1.f, 1.f );
				const float absAz = std::fabs( sinAz );
				const float theta = std::asin( sinAz );

				// Woodworth spherical-head ITD (in samples)
				const float itdSec = ( headRadiusM / speedOfSoundMps ) * ( std::fabs( theta ) + absAz );
				const float itdSamples = itdSec * sr;
				const float baseDelay = 2.0f;
				const float delayL = ( sinAz >= 0.f ) ? ( baseDelay + itdSamples ) : baseDelay;
				const float delayR = ( sinAz < 0.f ) ? ( baseDelay + itdSamples ) : baseDelay;

				// Radial Doppler frequency ratio: f_obs = f_src * (c + v_L . u) / (c + v_S . u)
				const float vLRad = detail::aClamp( simd_dot( listener.velMps, dir ), -120.f, 120.f );
				const float vSRad = detail::aClamp( simd_dot( v.spatial.velMps, dir ), -120.f, 120.f );
				const float doppler =
					detail::aClamp( ( speedOfSoundMps + vLRad ) / ( speedOfSoundMps + vSRad ), 0.5f, 2.0f );

				// Distance attenuation + head-shadow ILD gains & cutoffs
				const float distGain =
					computeDistanceGain( distM, v.spatial ) * std::max( 0.f, v.spatial.volume );
				const float ipsiGain = 1.0f + 0.14f * absAz;
				const float contraGain = std::exp( -0.95f * absAz );
				const float gainL = ( sinAz >= 0.f ) ? contraGain : ipsiGain;
				const float gainR = ( sinAz >= 0.f ) ? ipsiGain : contraGain;

				const float contraCut = 18000.f - 16600.f * absAz; // 18 kHz -> 1.4 kHz head shadow
				const float headAlphaL = detail::onePoleCoeff( ( sinAz >= 0.f ) ? contraCut : 18000.f, sr );
				const float headAlphaR = detail::onePoleCoeff( ( sinAz >= 0.f ) ? 18000.f : contraCut, sr );

				const float airCut = detail::aClamp( 20000.f * std::exp( -0.025f * distM ), 1200.f, 20000.f );
				const float targetOcc = detail::aClamp( v.spatial.occlusion01, 0.f, 1.f );
				const float targetDiff = detail::aClamp( v.spatial.diffraction01, 0.f, 1.f );
				const float revSend = detail::aClamp( v.spatial.reverbSend, 0.f, 1.f );

				const double phaseInc = double( kAudioTwoPi ) * double( v.continuousFreqHz * doppler ) * invSr;
				float preAlpha = 1.f;
				bool retiredMidChunk = false;

				for ( uint32_t i = 0; i < chunk; ++i ) {
					// Smooth occlusion / diffraction slewing
					v.smoothOcclusion += occSlew * ( targetOcc - v.smoothOcclusion );
					v.smoothDiffraction += occSlew * ( targetDiff - v.smoothDiffraction );

					// Refresh filter coefficient every 16 samples (~0.33 ms @ 48 kHz: zipper-free & fast)
					if ( ( i & 15u ) == 0u ) {
						const float occCut = 20000.f + ( ( 420.f + 1600.f * v.smoothDiffraction ) - 20000.f ) *
														   v.smoothOcclusion;
						preAlpha = detail::onePoleCoeff( std::min( airCut, occCut ), sr );
					}

					// Envelope transitions for virtualization / promotion / stop
					if ( v.state == VoiceState::Physical ) {
						v.envGain = std::min( 1.f, v.envGain + fadeStep );
					} else if ( v.state == VoiceState::FadingToVirtual ||
								v.state == VoiceState::FadingOutStop ) {
						v.envGain = std::max( 0.f, v.envGain - fadeStep );
					}

					float mono = 0.f;
					if ( v.sourceKind == VoiceSourceKind::ModalImpact ) {
						mono = v.modalBank.nextSample();
					} else {
						// Clean harmonic-rich continuous tone (fundamental + gentle 2nd/3rd harmonics)
						const float p = float( v.phaseRad );
						mono =
							0.70f * std::sin( p ) + 0.22f * std::sin( 2.f * p ) + 0.08f * std::sin( 3.f * p );
						v.phaseRad += phaseInc;
						if ( v.phaseRad >= double( kAudioTwoPi ) )
							v.phaseRad -= double( kAudioTwoPi );
					}

					// Apply distance, occlusion gain, and combined air + occlusion LPF
					const float occGain =
						1.f - 0.85f * v.smoothOcclusion * ( 1.f - 0.45f * v.smoothDiffraction );
					v.lpPreState += preAlpha * ( mono - v.lpPreState );
					const float filtered = v.lpPreState * distGain * occGain * v.envGain;

					// Binaural ITD fractional delay taps
					v.delayLine.push( filtered );
					const float tapL = v.delayLine.readFrac( delayL );
					const float tapR = v.delayLine.readFrac( delayR );

					// Frequency-dependent Head-Shadow ILD filter per ear
					v.lpHeadL += headAlphaL * ( tapL - v.lpHeadL );
					v.lpHeadR += headAlphaR * ( tapR - v.lpHeadR );

					const float earL = v.lpHeadL * gainL;
					const float earR = v.lpHeadR * gainR;

					const uint32_t outFrame = offset + i;
					interleavedLR[outFrame * 2u] += earL;
					interleavedLR[outFrame * 2u + 1u] += earR;

					revSendL[i] += earL * revSend;
					revSendR[i] += earR * revSend;

					// Enforce block-size-invariant sample-exact duration expiry for ContinuousTone.
					if ( v.sourceKind == VoiceSourceKind::ContinuousTone && v.continuousDurationSec > 0.f &&
						 ( v.elapsedSec + double( i + 1u ) * invSr ) >= double( v.continuousDurationSec ) ) {
						v.reset();
						retiredMidChunk = true;
						break;
					}
				}

				if ( retiredMidChunk )
					continue;

				v.elapsedSec += double( chunk ) * invSr;

				// End-of-chunk state cleanup & silent voice retirement
				if ( v.state == VoiceState::FadingToVirtual && v.envGain <= 1.e-5f ) {
					v.state = VoiceState::Virtual;
				} else if ( v.state == VoiceState::FadingOutStop && v.envGain <= 1.e-5f ) {
					v.reset();
				} else if ( v.sourceKind == VoiceSourceKind::ModalImpact ) {
					if ( complete && v.modalBank.flushAndPeak() < 1.e-6f && v.elapsedSec > 0.05 )
						v.reset();
				} else if ( v.sourceKind == VoiceSourceKind::ContinuousTone && v.continuousDurationSec > 0.f &&
							v.elapsedSec >= double( v.continuousDurationSec ) ) {
					v.reset();
				}
			}

			// 3. Process 4-channel orthogonal Hadamard FDN Reverb and soft-limit output.
			auto softLimit = []( float x ) noexcept -> float {
				const float ax = std::fabs( x );
				if ( ax <= 0.85f )
					return x;
				const float excess = ( ax - 0.85f ) / 0.15f;
				const float limited = 0.85f + 0.15f * std::tanh( excess );
				return ( x >= 0.f ) ? limited : -limited;
			};
			for ( uint32_t i = 0; i < chunk; ++i ) {
				float wetL = 0.f;
				float wetR = 0.f;
				reverb.processSample( revSendL[i], revSendR[i], wetL, wetR );
				const uint32_t outFrame = offset + i;
				const float outL = softLimit( interleavedLR[outFrame * 2u] + wetL );
				const float outR = softLimit( interleavedLR[outFrame * 2u + 1u] + wetR );
				interleavedLR[outFrame * 2u] = outL;
				interleavedLR[outFrame * 2u + 1u] = outR;
				telem.peakAbsSample =
					std::max( telem.peakAbsSample, std::max( std::fabs( outL ), std::fabs( outR ) ) );
			}

			subBlockPosition = complete ? 0 : subBlockPosition + chunk;
			offset += chunk;
		}

		telem.activePhysicalVoices = activePhysicalCount;
		telem.activeVirtualVoices = activeVirtualCount;
		telem.virtualizations = totalVirtualizations;
		telem.promotions = totalPromotions;
		return telem;
	}

	// Pure EventBus bridge: drains CombatImpactEvent and spawns physics modal voices!
	fx::Result<uint32_t, AudioError>
	consumeCombatImpacts( events::EventBus& bus, events::EventCursor<events::CombatImpactEvent>& cursor,
						  const engine::physics::collision::QBVH4* acousticBvh = nullptr,
						  const engine::materials::MaterialLibrary* materialLib = nullptr ) noexcept {
		auto drained = bus.tryDrain( cursor );
		if ( !drained )
			return fx::Result<uint32_t, AudioError>::success( 0u );
		const engine::materials::MaterialLibrary* lib = materialLib ? materialLib : materialLib_;
		uint32_t spawned = 0;
		const auto slice = drained.value();
		for ( size_t i = 0; i < slice.size(); ++i ) {
			const auto& ev = slice[i].payload;
			ModalMaterialClass cls = ModalMaterialClass::Stone;
			if ( ev.parried ) {
				cls = ModalMaterialClass::Steel;
			} else if ( lib ) {
				engine::materials::MaterialId matId = lib->findByLegacyMatterSlot( ev.materialId );
				if ( matId == engine::materials::InvalidMaterialId && ev.materialId < lib->count() )
					matId = ev.materialId;
				if ( matId != engine::materials::InvalidMaterialId )
					cls = classifyMaterialFromTraits( *lib, matId );
			}

			const V3 srcPos{ ev.worldPosCm[0], ev.worldPosCm[1], ev.worldPosCm[2] };
			VoiceSpatialParams sp{};
			sp.posCm = srcPos;
			sp.volume = detail::aClamp( 0.35f + ev.energyJ * 0.004f, 0.1f, 1.0f );
			sp.priority = ev.parried ? 3.0f : 1.5f;
			if ( acousticBvh ) {
				const auto occ = computeAcousticOcclusion( *acousticBvh, gameListenerPosCm, srcPos, ~0u,
														   diffractionProbeRadiusCm_ );
				sp.occlusion01 = occ.occlusion01;
				sp.diffraction01 = occ.diffraction01;
			}
			const auto prof = modalProfileFromClass( cls, 0.38f, std::max( 5.f, ev.impulseNs ), 0.31f, 0.f );
			auto r = playModalImpact( prof, sp, uint32_t( slice[i].sequence ) );
			if ( !r )
				return fx::Result<uint32_t, AudioError>::failure( r.error() );
			++spawned;
		}
		return fx::Result<uint32_t, AudioError>::success( spawned );
	}
};

} // namespace engine::audio
